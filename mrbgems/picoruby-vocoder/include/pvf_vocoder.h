/* SPDX-License-Identifier: MIT - Copyright (c) 2026 youchan. picoruby-vibe-fm. */
/* The vocoder on VIBE FM (ports/vibe/vocoder_vibe.c). pvf_vocoder_audio: the audio flow only; everything else: the
 * control flow only (vibe_on_init / _event / _draw and the Ruby VM). */
#ifndef PVF_VOCODER_H
#define PVF_VOCODER_H
#include <stdint.h>

enum { PVF_CARRIER_SAW, PVF_CARRIER_SQUARE, PVF_CARRIER_SAW_NOISE, PVF_CARRIER_EXT };
enum { PVF_VP_DRY_WET, PVF_VP_ATTACK, PVF_VP_RELEASE, PVF_VP_HF, PVF_VP_FORMANT, PVF_VP_FREEZE,
       PVF_VP_CARRIER, PVF_VP_CARRIER_MIX, PVF_VP_NOISE, PVF_VP_INPUT_GAIN, PVF_VP_LEVEL, PVF_VP_FALLBACK };

void pvf_vocoder_init(float sample_rate);                 /* vibe_on_init, before the audio starts */
/* vibe_on_audio: in = IN 1 (NULL while off), ext = another engine's block for the :psg carrier (or NULL) */
void pvf_vocoder_audio(const float *in, const float *ext, float *l, float *r, int n);
int  pvf_vocoder_carrier_ext(void);                       /* audio flow: the carrier is :psg */

void pvf_vocoder_note_on(int note, float velocity);
void pvf_vocoder_note_off(int note);
void pvf_vocoder_all_off(void);
void pvf_vocoder_param(int id, float value);
void pvf_vocoder_bands(int n);
int  pvf_vocoder_levels(float *out, int max);             /* the bands' envelopes 0..1; returns how many */
int  pvf_vocoder_input_on(void);
int  pvf_vocoder_synth_mode(void);                       /* 1 = no voice: the carrier plays on its own */
uint32_t pvf_vocoder_dropped(void);

void pvf_vocoder_rb_init(void);                           /* defines module Vocoder (src/vocoder_rb.c) */
#endif
