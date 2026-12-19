/* SPDX-License-Identifier: MIT - Copyright (c) 2026 youchan. picoruby-vibe-fm. */
/* picoruby-psg on VIBE FM (ports/vibe/psg_port.c). */
#ifndef PVF_PSG_H
#define PVF_PSG_H
void pvf_psg_init(float sample_rate);     /* vibe_on_init */
int  pvf_psg_render(float *out, int n);   /* vibe_on_audio: 0 = not started (out untouched), 1 = n samples written */
void pvf_psg_register(void);              /* vibe_on_init: the "psg" node type (PSG::Source) */
#endif
