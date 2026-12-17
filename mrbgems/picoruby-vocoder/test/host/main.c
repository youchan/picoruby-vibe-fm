/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 youchan. From fm1-vocoder (dsp/), part of picoruby-vibe-fm; see LICENSE. */

/* Host-side smoke test for dsp/vocoder.{h,c}.
 *
 * Usage:
 *   vocoder_test                                  generate synthetic
 *                                                  modulator+carrier, vocode,
 *                                                  write them all out as WAV
 *   vocoder_test mod.wav carrier.wav out.wav [n]   vocode real WAV files
 *                                                  (n = band count, default 16)
 */
#include "vocoder.h"
#include "wav.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

static float randf(unsigned int *state) {
    /* xorshift32, deterministic across runs */
    unsigned int x = *state;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    *state = x;
    return ((float)(x & 0xFFFFFF) / (float)0xFFFFFF) * 2.0f - 1.0f;
}

static void generate_synthetic(float sr, size_t n, float *modulator, float *carrier) {
    float phase_voice = 0.0f, phase_c1 = 0.0f, phase_c2 = 0.0f;
    const float f0 = 130.0f;
    const float carrier_f1 = 220.0f;  /* A3 */
    const float carrier_f2 = 329.63f; /* E4 */
    unsigned int noise_state = 12345u;
    size_t i;

    for (i = 0; i < n; i++) {
        float t = (float)i / sr;

        float gate_phase = fmodf(t, 0.9f);
        float gate = (gate_phase < 0.65f) ? 1.0f : 0.0f;
        float syllable = 0.5f + 0.5f * sinf(2.0f * (float)M_PI * 3.0f * t);
        float voiced_env = gate * syllable;
        float consonant_env = (gate_phase < 0.05f) ? (1.0f - gate_phase / 0.05f) : 0.0f;

        float vibrato = 1.0f + 0.01f * sinf(2.0f * (float)M_PI * 5.0f * t);
        phase_voice += f0 * vibrato / sr;
        if (phase_voice >= 1.0f) phase_voice -= 1.0f;
        float saw_voice = 2.0f * phase_voice - 1.0f;

        float noise = randf(&noise_state);

        modulator[i] = 0.55f * saw_voice * voiced_env + 0.35f * noise * consonant_env;

        phase_c1 += carrier_f1 / sr;
        if (phase_c1 >= 1.0f) phase_c1 -= 1.0f;
        phase_c2 += carrier_f2 / sr;
        if (phase_c2 >= 1.0f) phase_c2 -= 1.0f;

        float saw_c1 = 2.0f * phase_c1 - 1.0f;
        float saw_c2 = 2.0f * phase_c2 - 1.0f;
        carrier[i] = 0.5f * saw_c1 + 0.3f * saw_c2;
    }
}

static float rms(const float *buf, size_t n) {
    double sum = 0.0;
    size_t i;
    for (i = 0; i < n; i++) sum += (double)buf[i] * (double)buf[i];
    return (float)sqrt(sum / (double)(n ? n : 1));
}

static float peak(const float *buf, size_t n) {
    float m = 0.0f;
    size_t i;
    for (i = 0; i < n; i++) {
        float a = fabsf(buf[i]);
        if (a > m) m = a;
    }
    return m;
}

int main(int argc, char **argv) {
    float sample_rate;
    size_t n;
    float *modulator = NULL, *carrier = NULL, *output = NULL;
    int num_bands = 16;
    const char *out_path = "vocoded_output.wav";
    int generated = 0;

    if (argc >= 4) {
        wav_mono_t mod_wav, car_wav;
        if (wav_read_mono(argv[1], &mod_wav) != 0) {
            fprintf(stderr, "failed to read modulator WAV: %s\n", argv[1]);
            return 1;
        }
        if (wav_read_mono(argv[2], &car_wav) != 0) {
            fprintf(stderr, "failed to read carrier WAV: %s\n", argv[2]);
            free(mod_wav.samples);
            return 1;
        }
        if (mod_wav.sample_rate != car_wav.sample_rate) {
            fprintf(stderr, "sample rate mismatch: modulator=%d carrier=%d\n",
                    mod_wav.sample_rate, car_wav.sample_rate);
            free(mod_wav.samples);
            free(car_wav.samples);
            return 1;
        }
        sample_rate = (float)mod_wav.sample_rate;
        n = mod_wav.count < car_wav.count ? mod_wav.count : car_wav.count;
        modulator = mod_wav.samples;
        carrier = car_wav.samples;
        out_path = argv[3];
        if (argc >= 5) num_bands = atoi(argv[4]);
    } else {
        sample_rate = 44100.0f; /* matches FM-1's internal rate (fm1_open fm1_block.h) */
        n = (size_t)(sample_rate * 3.0f); /* 3 seconds */
        modulator = (float *)malloc(n * sizeof(float));
        carrier = (float *)malloc(n * sizeof(float));
        generate_synthetic(sample_rate, n, modulator, carrier);
        generated = 1;

        wav_write_mono("synthetic_modulator.wav", modulator, n, (int)sample_rate);
        wav_write_mono("synthetic_carrier.wav", carrier, n, (int)sample_rate);
        printf("generated synthetic_modulator.wav / synthetic_carrier.wav (%.1fs @ %.0f Hz)\n",
               (float)n / sample_rate, sample_rate);
    }

    output = (float *)malloc(n * sizeof(float));

    vocoder_t vc;
    vocoder_init(&vc, sample_rate, num_bands);

    vocoder_params_t params;
    vocoder_params_default(&params);
    vocoder_set_params(&vc, &params);

    /* vocoder_process_block is Q15 fixed point (see dsp/vocoder.h): the firmware's own domain,
     * matched here so this harness exercises the exact code path the firmware runs. */
    {
        int32_t *mod_q15 = (int32_t *)malloc(n * sizeof(int32_t));
        int32_t *car_q15 = (int32_t *)malloc(n * sizeof(int32_t));
        int32_t *out_q15 = (int32_t *)malloc(n * sizeof(int32_t));
        size_t i;
        for (i = 0; i < n; i++) {
            mod_q15[i] = (int32_t)(modulator[i] * 32768.0f);
            car_q15[i] = (int32_t)(carrier[i] * 32768.0f);
        }
        vocoder_process_block(&vc, mod_q15, car_q15, out_q15, (int)n);
        for (i = 0; i < n; i++)
            output[i] = (float)out_q15[i] * (1.0f / 32768.0f);
        free(mod_q15);
        free(car_q15);
        free(out_q15);
    }

    if (wav_write_mono(out_path, output, n, (int)sample_rate) != 0) {
        fprintf(stderr, "failed to write output WAV: %s\n", out_path);
        return 1;
    }

    printf("bands=%d sample_rate=%.0f frames=%zu\n", vc.num_bands, sample_rate, n);
    printf("modulator: rms=%.4f peak=%.4f\n", rms(modulator, n), peak(modulator, n));
    printf("carrier:   rms=%.4f peak=%.4f\n", rms(carrier, n), peak(carrier, n));
    printf("output:    rms=%.4f peak=%.4f -> %s\n", rms(output, n), peak(output, n), out_path);

    free(modulator);
    free(carrier);
    free(output);
    (void)generated;
    return 0;
}
