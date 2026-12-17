/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 youchan. From fm1-vocoder (dsp/), part of picoruby-vibe-fm; see LICENSE. */

/* Minimal 16-bit PCM WAV reader/writer for host-side DSP testing only.
 * Not part of the portable dsp/ module. */
#ifndef FM1_VOCODER_HOST_TEST_WAV_H
#define FM1_VOCODER_HOST_TEST_WAV_H

#include <stddef.h>

typedef struct {
    float *samples;   /* mono, normalized to [-1, 1] */
    size_t count;
    int sample_rate;
} wav_mono_t;

/* Reads a PCM WAV file (16-bit, mono or stereo; stereo is downmixed
 * by averaging channels). Returns 0 on success, -1 on failure.
 * Caller must free(out->samples). */
int wav_read_mono(const char *path, wav_mono_t *out);

/* Writes mono float samples ([-1, 1], clipped) as 16-bit PCM WAV.
 * Returns 0 on success, -1 on failure. */
int wav_write_mono(const char *path, const float *samples, size_t count, int sample_rate);

#endif /* FM1_VOCODER_HOST_TEST_WAV_H */
