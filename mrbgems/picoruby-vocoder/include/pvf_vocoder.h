/* SPDX-License-Identifier: MIT - Copyright (c) 2026 youchan. picoruby-vibe-fm. */
/* The vocoder node on VIBE FM (ports/vibe/vocoder_vibe.c) and its Ruby side (src/vocoder_rb.c). */
#ifndef PVF_VOCODER_H
#define PVF_VOCODER_H
#include <stdint.h>

/* parameter ids (PVF_CMD_PARAM) */
enum { PVF_VP_DRY_WET, PVF_VP_ATTACK, PVF_VP_RELEASE, PVF_VP_HF, PVF_VP_FORMANT, PVF_VP_FREEZE,
       PVF_VP_LEVEL, PVF_VP_FALLBACK, PVF_VP_BANDS, PVF_VP_GATE };

void pvf_vocoder_init(float sample_rate);                 /* vibe_on_init: registers the node type */
int  pvf_vocoder_levels(int inst, float *out, int max);   /* control flow: band envelopes 0..1; returns how many */
int  pvf_vocoder_synth_mode(int inst);                    /* control flow: 1 = no voice, the carrier plays itself */
int  pvf_vocoder_gate_open(int inst);                     /* control flow: 1 = the gate lets the voice through */
void pvf_vocoder_rb_init(void);                           /* defines Vocoder's C side */
#endif
