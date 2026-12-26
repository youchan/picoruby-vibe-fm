/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 youchan. From fm1-vocoder (dsp/), part of picoruby-vibe-fm; see LICENSE. */

/*
 * Portable channel vocoder core.
 *
 * Hardware-independent: no I/O, no malloc. The per-sample hot path
 * (vocoder_process_sample/_block, and the biquad it calls) is pure
 * fixed-point (Q15 for samples and envelopes, Q28 for biquad coefficients)
 * and needs nothing beyond <stdint.h>: some targets this runs on (the
 * JieLi pi32v2 toolchain this project's firmware ships for) are
 * freestanding, with no hardware float and no libm, so no float appears
 * anywhere a real-time budget would see it. Filter *design* -- vocoder_init
 * and vocoder_set_params, called rarely (startup, a knob moved) rather than
 * per sample -- still uses float/<math.h>-equivalents internally (see
 * vocoder.c); that is fine on the host (real libm) and fine on firmware
 * too, as long as the firmware's build links a small soft-float shim for
 * it (see firmware/felucca's FELUCCA_VOCODER wiring).
 *
 * Usable from both the firmware and the host test harness under
 * tools/host_test.
 */
#ifndef FM1_VOCODER_DSP_VOCODER_H
#define FM1_VOCODER_DSP_VOCODER_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define VOCODER_MAX_BANDS 20

/* Q15: signal samples and envelopes (32768 = 1.0 full scale). */
#define VOCODER_Q15_ONE 32768

/* A single second-order IIR section (RBJ cookbook form), normalized so
 * a0 == 1. Coefficients are Q28 fixed point (268435456 = 1.0; clamped to
 * +-7.99 so they always fit); x1/x2/y1/y2 are Q15 sample state. */
typedef struct {
    int32_t b0, b1, b2, a1, a2;
    int32_t x1, x2, y1, y2;
} vocoder_biquad_t;

typedef struct {
    vocoder_biquad_t analysis;   /* band-pass on the modulator (voice) */
    vocoder_biquad_t analysis2;  /* ... a second one in series: 4th order, the bands overlap less (clearer words) */
    vocoder_biquad_t synthesis;  /* band-pass on the carrier (synth) */
    vocoder_biquad_t synthesis2; /* ... and its second section */
    float center_hz;             /* analysis center frequency (design time only) */
    int32_t envelope;            /* Q15: smoothed rectified analysis output (the attack / release follower) */
    int32_t smooth;              /* Q15: the envelope through a second, fixed one-pole (less of the voice's buzz) */
    int32_t carrier_env;         /* Q15: the carrier's own level in this band (for flatten) */
} vocoder_band_t;

/* UI/knob-facing parameters: plain float, set rarely (not per sample).
 * vocoder_set_params converts these to the fixed-point form the hot path
 * actually uses. */
typedef struct {
    float dry_wet;          /* 0 = dry modulator only, 1 = fully vocoded */
    float attack_ms;        /* envelope attack time constant */
    float release_ms;       /* envelope release time constant */
    float hf_passthrough;   /* 0..1, amount of raw high-frequency voice mixed in */
    float formant_shift;    /* ratio applied to synthesis center freqs, 1.0 = none */
    int freeze;             /* non-zero: hold envelopes, stop updating */
    float flatten;          /* 0..1: each band of the carrier brought to the same level first, so the voice's
                               spectrum (its formants) is what the output gets – 1 = fully, 0 = the carrier as is */
} vocoder_params_t;

typedef struct {
    float sample_rate;
    int num_bands;

    vocoder_band_t bands[VOCODER_MAX_BANDS];
    vocoder_biquad_t hf_hpf; /* sibilance/unvoiced pass-through filter on modulator */

    vocoder_params_t params; /* the float params as last set, for change detection */

    int32_t attack_coeff_q15;
    int32_t release_coeff_q15;
    int32_t dry_wet_q15;
    int32_t hf_passthrough_q15;
    int32_t smooth_coeff_q15;     /* the second envelope stage */
    int32_t carrier_attack_q15, carrier_release_q15;
    int32_t flatten_q15;
} vocoder_t;

/* Fills vc->params with sensible defaults (see vocoder.c for values). */
void vocoder_params_default(vocoder_params_t *params);

/* Initializes vc for the given sample rate and band count
 * (clamped to [1, VOCODER_MAX_BANDS]). Resets all filter state and
 * applies default parameters. Centers are log-spaced 100 Hz..8 kHz. */
void vocoder_init(vocoder_t *vc, float sample_rate, int num_bands);

/* Applies new parameters (e.g. from UI/knobs). Safe to call every block;
 * only recomputes what changed (filters on a formant_shift change, time
 * constants on an attack/release change). */
void vocoder_set_params(vocoder_t *vc, const vocoder_params_t *params);

/* Processes one sample, Q15 fixed point (32768 = 1.0 full scale).
 * modulator_in = voice (mic), carrier_in = synth engine output. Returns
 * the vocoded output sample, Q15. */
int32_t vocoder_process_sample(vocoder_t *vc, int32_t modulator_in, int32_t carrier_in);

/* Convenience block version, Q15 throughout. in/out buffers may alias
 * carrier_in with out is NOT supported; use distinct buffers. */
void vocoder_process_block(vocoder_t *vc, const int32_t *modulator_in,
                            const int32_t *carrier_in, int32_t *out, int n);

#ifdef __cplusplus
}
#endif

#endif /* FM1_VOCODER_DSP_VOCODER_H */
