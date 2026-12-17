/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 youchan. From fm1-vocoder (dsp/), part of picoruby-vibe-fm; see LICENSE. */

#include "wav.h"

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int read_u32le(FILE *f, uint32_t *v) {
    unsigned char b[4];
    if (fread(b, 1, 4, f) != 4) return -1;
    *v = (uint32_t)b[0] | ((uint32_t)b[1] << 8) | ((uint32_t)b[2] << 16) | ((uint32_t)b[3] << 24);
    return 0;
}

static int read_u16le(FILE *f, uint16_t *v) {
    unsigned char b[2];
    if (fread(b, 1, 2, f) != 2) return -1;
    *v = (uint16_t)b[0] | ((uint16_t)b[1] << 8);
    return 0;
}

int wav_read_mono(const char *path, wav_mono_t *out) {
    FILE *f = fopen(path, "rb");
    if (!f) return -1;

    char riff[4], wave[4];
    uint32_t chunk_size;
    uint16_t format, channels, block_align, bits_per_sample;
    uint32_t sample_rate, byte_rate;
    uint16_t fmt_extra;

    if (fread(riff, 1, 4, f) != 4 || memcmp(riff, "RIFF", 4) != 0) goto fail;
    if (read_u32le(f, &chunk_size) != 0) goto fail;
    if (fread(wave, 1, 4, f) != 4 || memcmp(wave, "WAVE", 4) != 0) goto fail;

    format = channels = block_align = bits_per_sample = 0;
    sample_rate = byte_rate = 0;
    (void)fmt_extra;

    int have_fmt = 0;
    long data_offset = -1;
    uint32_t data_size = 0;

    for (;;) {
        char id[4];
        uint32_t size;
        if (fread(id, 1, 4, f) != 4) break;
        if (read_u32le(f, &size) != 0) break;

        if (memcmp(id, "fmt ", 4) == 0) {
            long chunk_start = ftell(f);
            if (read_u16le(f, &format) != 0) goto fail;
            if (read_u16le(f, &channels) != 0) goto fail;
            if (read_u32le(f, &sample_rate) != 0) goto fail;
            if (read_u32le(f, &byte_rate) != 0) goto fail;
            if (read_u16le(f, &block_align) != 0) goto fail;
            if (read_u16le(f, &bits_per_sample) != 0) goto fail;
            have_fmt = 1;
            fseek(f, chunk_start + (long)size, SEEK_SET);
        } else if (memcmp(id, "data", 4) == 0) {
            data_offset = ftell(f);
            data_size = size;
            fseek(f, (long)size, SEEK_CUR);
        } else {
            fseek(f, (long)size, SEEK_CUR);
        }
        if (size % 2 == 1) fseek(f, 1, SEEK_CUR); /* chunk padding */
    }

    if (!have_fmt || data_offset < 0 || format != 1 /* PCM */ || bits_per_sample != 16) {
        goto fail;
    }

    fseek(f, data_offset, SEEK_SET);
    size_t frame_count = data_size / (size_t)block_align;
    int16_t *raw = (int16_t *)malloc(data_size);
    if (!raw) goto fail;
    if (fread(raw, 1, data_size, f) != data_size) {
        free(raw);
        goto fail;
    }

    float *mono = (float *)malloc(frame_count * sizeof(float));
    if (!mono) {
        free(raw);
        goto fail;
    }

    size_t i;
    for (i = 0; i < frame_count; i++) {
        int32_t sum = 0;
        int ch;
        for (ch = 0; ch < channels; ch++) {
            sum += raw[i * channels + ch];
        }
        mono[i] = (float)(sum / (float)channels) / 32768.0f;
    }
    free(raw);

    out->samples = mono;
    out->count = frame_count;
    out->sample_rate = (int)sample_rate;

    fclose(f);
    return 0;

fail:
    fclose(f);
    return -1;
}

static void write_u32le(FILE *f, uint32_t v) {
    unsigned char b[4] = {(unsigned char)(v & 0xFF), (unsigned char)((v >> 8) & 0xFF),
                           (unsigned char)((v >> 16) & 0xFF), (unsigned char)((v >> 24) & 0xFF)};
    fwrite(b, 1, 4, f);
}

static void write_u16le(FILE *f, uint16_t v) {
    unsigned char b[2] = {(unsigned char)(v & 0xFF), (unsigned char)((v >> 8) & 0xFF)};
    fwrite(b, 1, 2, f);
}

int wav_write_mono(const char *path, const float *samples, size_t count, int sample_rate) {
    FILE *f = fopen(path, "wb");
    if (!f) return -1;

    uint16_t channels = 1, bits_per_sample = 16;
    uint32_t byte_rate = (uint32_t)sample_rate * channels * bits_per_sample / 8;
    uint16_t block_align = (uint16_t)(channels * bits_per_sample / 8);
    uint32_t data_size = (uint32_t)(count * sizeof(int16_t));

    fwrite("RIFF", 1, 4, f);
    write_u32le(f, 36 + data_size);
    fwrite("WAVE", 1, 4, f);

    fwrite("fmt ", 1, 4, f);
    write_u32le(f, 16);
    write_u16le(f, 1); /* PCM */
    write_u16le(f, channels);
    write_u32le(f, (uint32_t)sample_rate);
    write_u32le(f, byte_rate);
    write_u16le(f, block_align);
    write_u16le(f, bits_per_sample);

    fwrite("data", 1, 4, f);
    write_u32le(f, data_size);

    size_t i;
    for (i = 0; i < count; i++) {
        float s = samples[i];
        if (s > 1.0f) s = 1.0f;
        if (s < -1.0f) s = -1.0f;
        int16_t pcm = (int16_t)(s * 32767.0f);
        write_u16le(f, (uint16_t)pcm);
    }

    fclose(f);
    return 0;
}
