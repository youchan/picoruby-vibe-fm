/* SPDX-License-Identifier: MIT - Copyright (c) 2026 youchan. picoruby-vibe-fm. */
/* The C side of require "vibe" (src/vibe.c), called from port/vibe/main.c. Control flow only. */
#ifndef PVF_VIBE_H
#define PVF_VIBE_H
#include "vibe.h"
void pvf_vibe_init(float sample_rate);      /* in vibe_on_init, after mrbc_init: defines Vibe, runs its mrblib */
void pvf_vibe_boot_done(void);              /* in vibe_on_init, after the app's first run: declares its parameters */
int  pvf_vibe_event(const vibe_event *e);   /* queue an event for Ruby; 0 = queue full */
void pvf_vibe_frame(void);                  /* a frame is about to be drawn */
int  pvf_vibe_draw(void);                   /* 0 = Ruby drew nothing yet; 1 = drawn; 2 = drawn, console wanted on top */
#endif
