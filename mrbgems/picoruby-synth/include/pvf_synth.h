/* SPDX-License-Identifier: MIT - Copyright (c) 2026 youchan. picoruby-vibe-fm. */
#ifndef PVF_SYNTH_H
#define PVF_SYNTH_H
/* the synth's parameter ids (Synth#param): 0..9 as before, the virtual-analog ones from 10 (mrblib/synth.rb PARAMS) */
enum { PVF_SYNTH_WAVE, PVF_SYNTH_ATTACK, PVF_SYNTH_DECAY, PVF_SYNTH_SUSTAIN, PVF_SYNTH_RELEASE, PVF_SYNTH_CUTOFF,
       PVF_SYNTH_RESO, PVF_SYNTH_DETUNE, PVF_SYNTH_LEVEL, PVF_SYNTH_RESET,
       PVF_SYNTH_WAVE2, PVF_SYNTH_PITCH2, PVF_SYNTH_OSC2, PVF_SYNTH_SUB, PVF_SYNTH_NOISE, PVF_SYNTH_PW,
       PVF_SYNTH_FTYPE, PVF_SYNTH_ENV_AMT, PVF_SYNTH_KEY_TRK,
       PVF_SYNTH_F_ATTACK, PVF_SYNTH_F_DECAY, PVF_SYNTH_F_SUSTAIN, PVF_SYNTH_F_RELEASE,
       PVF_SYNTH_LFO_RATE, PVF_SYNTH_LFO_SHAPE, PVF_SYNTH_LFO_PITCH, PVF_SYNTH_LFO_FILTER, PVF_SYNTH_LFO_PW };
void pvf_synth_init(void);                 /* vibe_on_init, after require "vibe": registers the node type */
#endif
