/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 youchan. From fm1-vocoder (dsp/), part of picoruby-vibe-fm; see LICENSE. */

#include "vocoder.h"

/* No <math.h>/libm: some targets (the JieLi pi32v2 toolchain this firmware ships for) are
 * freestanding and don't have one. These approximations are used only by the filter-design code
 * below (vocoder_init, vocoder_set_params on a changed formant_shift/attack/release) -- never per
 * sample -- so being plain and unoptimized is fine; the actual per-sample hot path
 * (vocoder_process_sample/_block, biquad_process) is pure fixed-point integer math further down
 * and never calls any of this. */
#define VDR_PI 3.14159265358979323846f
#define VDR_LN2 0.69314718055994530942f
#define VDR_LOG2E 1.4426950408889634f

static float vdr_floorf(float x) {
    long i = (long)x;
    float fi = (float)i;
    return (fi > x) ? fi - 1.0f : fi;
}

static float vdr_sinf(float x) {
    float x2;
    while (x > VDR_PI) x -= 2.0f * VDR_PI;
    while (x < -VDR_PI) x += 2.0f * VDR_PI;
    x2 = x * x;
    return x * (1.0f + x2 * (-1.0f / 6.0f + x2 * (1.0f / 120.0f + x2 * (-1.0f / 5040.0f + x2 * (1.0f / 362880.0f)))));
}

static float vdr_cosf(float x) {
    float x2;
    while (x > VDR_PI) x -= 2.0f * VDR_PI;
    while (x < -VDR_PI) x += 2.0f * VDR_PI;
    x2 = x * x;
    return 1.0f + x2 * (-0.5f + x2 * (1.0f / 24.0f + x2 * (-1.0f / 720.0f + x2 * (1.0f / 40320.0f))));
}

/* 2^x via IEEE-754 exponent-field manipulation (exact for the integer part) and a 5th-order
 * Taylor polynomial (of e^(x ln2)) for the fractional part, x in [0, 1). */
static float vdr_exp2f(float x) {
    float xi = vdr_floorf(x);
    float xf = x - xi;
    float p = 1.0f + xf * (0.6931471805599453f + xf * (0.2402265069591007f +
              xf * (0.05550410866482158f + xf * (0.009618129107628477f + xf * 0.0013333558146428443f))));
    union { float f; uint32_t u; } v;
    v.f = p;
    v.u += ((uint32_t)(int32_t)xi) << 23;
    return v.f;
}

static float vdr_expf(float x) { return vdr_exp2f(x * VDR_LOG2E); }

static float vdr_sinhf(float x) { return (vdr_expf(x) - vdr_expf(-x)) * 0.5f; }

/* ln via IEEE-754 exponent/mantissa split and the arctanh series (converges fast: the mantissa
 * is in [1, 2), so z = (m-1)/(m+1) is in [0, 1/3)). */
static float vdr_logf(float x) {
    union { float f; uint32_t u; } v;
    int32_t e;
    float m, z, z2;
    v.f = x;
    e = (int32_t)((v.u >> 23) & 0xFFu) - 127;
    v.u = (v.u & 0x007FFFFFu) | 0x3F800000u;
    m = v.f;
    z = (m - 1.0f) / (m + 1.0f);
    z2 = z * z;
    return z * (2.0f + z2 * (2.0f / 3.0f + z2 * (2.0f / 5.0f + z2 * (2.0f / 7.0f)))) + (float)e * VDR_LN2;
}

static float vdr_log2f(float x) { return vdr_logf(x) * VDR_LOG2E; }
static float vdr_powf(float base, float exp) { return vdr_expf(exp * vdr_logf(base)); }

/* ---- fixed-point hot path (Q15 samples/envelopes, Q28 biquad coefficients) ---- */

/* Q28 (was Q14 in fm1-vocoder): at 96 kHz the lowest bands' a1 is about -1.998, and Q14 moved their centres by
 * up to 8 %. Q28 keeps them within float's own precision; the products still fit the int64 accumulator. */
#define Q28_ONE 268435456.0f

static int32_t to_q28(float v) {
    if (v > 7.99f) v = 7.99f;
    if (v < -7.99f) v = -7.99f;
    return (int32_t)(v * Q28_ONE + (v < 0 ? -0.5f : 0.5f));
}

static int32_t to_q15(float v) {       /* for the 0..1 ratio knobs and envelope coefficients */
    int32_t q;
    if (v > 1.0f) v = 1.0f;
    if (v < 0.0f) v = 0.0f;
    q = (int32_t)(v * (float)VOCODER_Q15_ONE);
    if (q < 1 && v > 0.0f) q = 1;        /* never truncate a nonzero rate to a frozen 0 */
    return q;
}

static int32_t biquad_process(vocoder_biquad_t *f, int32_t in) {
    int64_t acc = (int64_t)f->b0 * in + (int64_t)f->b1 * f->x1 + (int64_t)f->b2 * f->x2
                - (int64_t)f->a1 * f->y1 - (int64_t)f->a2 * f->y2;
    int32_t out = (int32_t)(acc >> 28);  /* Q28 coeff * Q15 sample = Q43 -> Q15 */
    f->x2 = f->x1;
    f->x1 = in;
    f->y2 = f->y1;
    f->y1 = out;
    return out;
}

static void biquad_copy_coeffs(vocoder_biquad_t *to, const vocoder_biquad_t *from) {
    to->b0 = from->b0; to->b1 = from->b1; to->b2 = from->b2; to->a1 = from->a1; to->a2 = from->a2;
}

static void biquad_reset_state(vocoder_biquad_t *f) {
    f->x1 = f->x2 = f->y1 = f->y2 = 0;
}

/* RBJ cookbook band-pass (constant skirt gain), bandwidth given in octaves, centered at
 * center_hz. Designed in float (rare: a filter rebuild, not per sample), coefficients stored
 * as Q28 fixed point for the hot path. */
static void biquad_set_bandpass(vocoder_biquad_t *f, float sample_rate,
                                 float center_hz, float bw_octaves) {
    float w0 = 2.0f * VDR_PI * center_hz / sample_rate;
    float sin_w0 = vdr_sinf(w0);
    float cos_w0 = vdr_cosf(w0);
    float alpha = sin_w0 * vdr_sinhf(VDR_LN2 / 2.0f * bw_octaves * w0 / sin_w0);

    float b0 = alpha;
    float b1 = 0.0f;
    float b2 = -alpha;
    float a0 = 1.0f + alpha;
    float a1 = -2.0f * cos_w0;
    float a2 = 1.0f - alpha;

    f->b0 = to_q28(b0 / a0);
    f->b1 = to_q28(b1 / a0);
    f->b2 = to_q28(b2 / a0);
    f->a1 = to_q28(a1 / a0);
    f->a2 = to_q28(a2 / a0);
}

/* RBJ cookbook high-pass, Q = 0.707 (Butterworth). Same design-in-float, store-as-Q28 approach. */
static void biquad_set_highpass(vocoder_biquad_t *f, float sample_rate,
                                 float cutoff_hz, float q) {
    float w0 = 2.0f * VDR_PI * cutoff_hz / sample_rate;
    float sin_w0 = vdr_sinf(w0);
    float cos_w0 = vdr_cosf(w0);
    float alpha = sin_w0 / (2.0f * q);

    float b0 = (1.0f + cos_w0) / 2.0f;
    float b1 = -(1.0f + cos_w0);
    float b2 = (1.0f + cos_w0) / 2.0f;
    float a0 = 1.0f + alpha;
    float a1 = -2.0f * cos_w0;
    float a2 = 1.0f - alpha;

    f->b0 = to_q28(b0 / a0);
    f->b1 = to_q28(b1 / a0);
    f->b2 = to_q28(b2 / a0);
    f->a1 = to_q28(a1 / a0);
    f->a2 = to_q28(a2 / a0);
}

#define VOCODER_BAND_LOW_HZ 100.0f
#define VOCODER_BAND_HIGH_HZ 8000.0f
#define VOCODER_HF_CUTOFF_HZ 4000.0f
#define VOCODER_BW_SERIES 1.5f          /* two sections in series are narrower: each one this much wider */
#define VOCODER_SMOOTH_S 0.006f           /* the second envelope stage: takes the voice's pitch out of the envelope */
#define VOCODER_CARRIER_ATTACK_S 0.005f   /* the carrier's band levels (flatten) */
#define VOCODER_CARRIER_RELEASE_S 0.05f
#define VOCODER_FLATTEN_MAX_GAIN 16       /* flatten lifts a quiet carrier band 24 dB at most */
#define VOCODER_FLATTEN_FLOOR 16          /* Q15: below this (-66 dBFS) a carrier band counts as silent */

void vocoder_params_default(vocoder_params_t *params) {
    params->dry_wet = 1.0f;
    params->attack_ms = 5.0f;
    params->release_ms = 80.0f;
    params->hf_passthrough = 0.0f;
    params->formant_shift = 1.0f;
    params->freeze = 0;
    params->flatten = 1.0f;
}

static void vocoder_update_time_constants(vocoder_t *vc) {
    float sr = vc->sample_rate;
    float attack_coeff = 1.0f - vdr_expf(-1.0f / (sr * (vc->params.attack_ms * 0.001f)));
    float release_coeff = 1.0f - vdr_expf(-1.0f / (sr * (vc->params.release_ms * 0.001f)));
    vc->attack_coeff_q15 = to_q15(attack_coeff);
    vc->release_coeff_q15 = to_q15(release_coeff);
    vc->smooth_coeff_q15 = to_q15(1.0f - vdr_expf(-1.0f / (sr * VOCODER_SMOOTH_S)));
    vc->carrier_attack_q15 = to_q15(1.0f - vdr_expf(-1.0f / (sr * VOCODER_CARRIER_ATTACK_S)));
    vc->carrier_release_q15 = to_q15(1.0f - vdr_expf(-1.0f / (sr * VOCODER_CARRIER_RELEASE_S)));
}

static void vocoder_rebuild_filters(vocoder_t *vc) {
    float ratio = vdr_powf(VOCODER_BAND_HIGH_HZ / VOCODER_BAND_LOW_HZ, 1.0f / (float)vc->num_bands);
    float bw_octaves = vdr_log2f(ratio);
    int i;

    for (i = 0; i < vc->num_bands; i++) {
        vocoder_band_t *band = &vc->bands[i];
        band->center_hz = VOCODER_BAND_LOW_HZ * vdr_powf(ratio, (float)i + 0.5f);
        biquad_set_bandpass(&band->analysis, vc->sample_rate, band->center_hz, bw_octaves * VOCODER_BW_SERIES);
        biquad_copy_coeffs(&band->analysis2, &band->analysis);

        float synth_hz = band->center_hz * vc->params.formant_shift;
        float nyquist_guard = vc->sample_rate * 0.45f;
        if (synth_hz > nyquist_guard) synth_hz = nyquist_guard;
        if (synth_hz < 20.0f) synth_hz = 20.0f;
        biquad_set_bandpass(&band->synthesis, vc->sample_rate, synth_hz, bw_octaves * VOCODER_BW_SERIES);
        biquad_copy_coeffs(&band->synthesis2, &band->synthesis);
    }

    biquad_set_highpass(&vc->hf_hpf, vc->sample_rate, VOCODER_HF_CUTOFF_HZ, 0.707f);
}

void vocoder_init(vocoder_t *vc, float sample_rate, int num_bands) {
    int i;

    if (num_bands < 1) num_bands = 1;
    if (num_bands > VOCODER_MAX_BANDS) num_bands = VOCODER_MAX_BANDS;

    vc->sample_rate = sample_rate;
    vc->num_bands = num_bands;

    for (i = 0; i < num_bands; i++) {
        biquad_reset_state(&vc->bands[i].analysis);
        biquad_reset_state(&vc->bands[i].analysis2);
        biquad_reset_state(&vc->bands[i].synthesis);
        biquad_reset_state(&vc->bands[i].synthesis2);
        vc->bands[i].envelope = 0;
        vc->bands[i].smooth = 0;
        vc->bands[i].carrier_env = 0;
    }
    biquad_reset_state(&vc->hf_hpf);

    vocoder_params_default(&vc->params);
    vc->dry_wet_q15 = to_q15(vc->params.dry_wet);
    vc->hf_passthrough_q15 = to_q15(vc->params.hf_passthrough);
    vc->flatten_q15 = to_q15(vc->params.flatten);
    vocoder_update_time_constants(vc);
    vocoder_rebuild_filters(vc);
}

void vocoder_set_params(vocoder_t *vc, const vocoder_params_t *params) {
    int formant_changed = (params->formant_shift != vc->params.formant_shift);
    int times_changed = (params->attack_ms != vc->params.attack_ms) ||
                         (params->release_ms != vc->params.release_ms);

    vc->params = *params;
    vc->dry_wet_q15 = to_q15(params->dry_wet);
    vc->hf_passthrough_q15 = to_q15(params->hf_passthrough);
    vc->flatten_q15 = to_q15(params->flatten);

    if (times_changed) vocoder_update_time_constants(vc);
    if (formant_changed) vocoder_rebuild_filters(vc);
}

int32_t vocoder_process_sample(vocoder_t *vc, int32_t modulator_in, int32_t carrier_in) {
    int64_t wet_sum = 0;
    int i;

    for (i = 0; i < vc->num_bands; i++) {
        vocoder_band_t *band = &vc->bands[i];

        int32_t analysis_out = biquad_process(&band->analysis2, biquad_process(&band->analysis, modulator_in));
        int32_t rectified = analysis_out < 0 ? -analysis_out : analysis_out;

        if (!vc->params.freeze) {
            int32_t coeff = (rectified > band->envelope) ? vc->attack_coeff_q15 : vc->release_coeff_q15;
            band->envelope += (int32_t)(((int64_t)coeff * (rectified - band->envelope)) >> 15);
            band->smooth += (int32_t)(((int64_t)vc->smooth_coeff_q15 * (band->envelope - band->smooth)) >> 15);
        }

        {
            int32_t synthesis_out = biquad_process(&band->synthesis2, biquad_process(&band->synthesis, carrier_in));
            int32_t crect = synthesis_out < 0 ? -synthesis_out : synthesis_out;
            int32_t ccoef = (crect > band->carrier_env) ? vc->carrier_attack_q15 : vc->carrier_release_q15;
            band->carrier_env += (int32_t)(((int64_t)ccoef * (crect - band->carrier_env)) >> 15);
            int32_t env = band->smooth;
            int32_t plain = (int32_t)(((int64_t)synthesis_out * env) >> 15);
            if (vc->flatten_q15 > 0) {
                /* flatten: the carrier band at the voice band's level (env / the carrier's own level), capped */
                int32_t den = band->carrier_env;
                if (den < env / VOCODER_FLATTEN_MAX_GAIN) den = env / VOCODER_FLATTEN_MAX_GAIN;
                if (den < VOCODER_FLATTEN_FLOOR) den = VOCODER_FLATTEN_FLOOR;
                int32_t flat = (int32_t)((((int64_t)synthesis_out * env) / den) >> 2);
                wet_sum += plain + (((int64_t)vc->flatten_q15 * (flat - plain)) >> 15);
            } else {
                wet_sum += plain;
            }
        }
    }

    {
        int32_t hf = biquad_process(&vc->hf_hpf, modulator_in);
        wet_sum += ((int64_t)hf * vc->hf_passthrough_q15) >> 15;
    }

    {
        int32_t wet = (int32_t)wet_sum;
        int32_t wet_part = (int32_t)(((int64_t)vc->dry_wet_q15 * wet) >> 15);
        int32_t dry_part = (int32_t)(((int64_t)(VOCODER_Q15_ONE - vc->dry_wet_q15) * modulator_in) >> 15);
        return wet_part + dry_part;
    }
}

void vocoder_process_block(vocoder_t *vc, const int32_t *modulator_in,
                            const int32_t *carrier_in, int32_t *out, int n) {
    int i;
    for (i = 0; i < n; i++) {
        out[i] = vocoder_process_sample(vc, modulator_in[i], carrier_in[i]);
    }
}
