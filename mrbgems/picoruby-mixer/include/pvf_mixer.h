/* SPDX-License-Identifier: MIT - Copyright (c) 2026 youchan. picoruby-vibe-fm. */
#ifndef PVF_MIXER_H
#define PVF_MIXER_H
/* parameter id = what << 4 | channel */
enum { PVF_MIX_LEVEL, PVF_MIX_PAN, PVF_MIX_MUTE, PVF_MIX_SOLO, PVF_MIX_MASTER, PVF_MIX_CLIP };
void pvf_mixer_init(void);                 /* vibe_on_init, after require "vibe": registers the node type */
#endif
