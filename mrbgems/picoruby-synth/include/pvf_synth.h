/* SPDX-License-Identifier: MIT - Copyright (c) 2026 youchan. picoruby-vibe-fm. */
#ifndef PVF_SYNTH_H
#define PVF_SYNTH_H
enum { PVF_SYNTH_WAVE, PVF_SYNTH_ATTACK, PVF_SYNTH_DECAY, PVF_SYNTH_SUSTAIN, PVF_SYNTH_RELEASE, PVF_SYNTH_CUTOFF,
       PVF_SYNTH_RESO, PVF_SYNTH_DETUNE, PVF_SYNTH_LEVEL, PVF_SYNTH_RESET };
void pvf_synth_init(void);                 /* vibe_on_init, after require "vibe": registers the node type */
#endif
