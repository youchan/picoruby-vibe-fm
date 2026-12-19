/* SPDX-License-Identifier: MIT - Copyright (c) 2026 youchan. picoruby-vibe-fm. */
/* The C side of require "vibe" (src/vibe.c), called from port/vibe/main.c. Control flow only. */
#ifndef PVF_VIBE_H
#define PVF_VIBE_H
#include <stdint.h>
#include "vibe.h"
void pvf_vibe_init(float sample_rate);      /* in vibe_on_init, after mrbc_init: defines Vibe, runs its mrblib */
void pvf_vibe_boot_done(void);              /* in vibe_on_init, after the app's first run: declares its parameters */
int  pvf_vibe_event(const vibe_event *e);   /* queue an event for Ruby; 0 = queue full */
void pvf_vibe_frame(void);                  /* a frame is about to be drawn */
int  pvf_vibe_draw(uint16_t *fb);          /* 0 = Ruby drew nothing yet; 1 = drawn; 2 = drawn, console wanted on top */
int  pvf_vibe_home_event(const vibe_event *e);   /* HOME / RETURN for the overview: 1 = taken (not for Ruby) */
int  pvf_vibe_home_draw(void);                  /* 1 = the overview is open and drawn */

struct RClass;

/* src/vibe_screen.c */
#define PVF_EV_FOCUS 100                           /* a FOCUS press / changed value, queued for Ruby */
void pvf_vibe_screen_init(struct RClass *vibe);
int  pvf_vibe_focus_event(const vibe_event *e);    /* vibe_on_event, first: 1 = FOCUS took it */

/* src/vibe_midi.c */
void pvf_vibe_midi_init(struct RClass *vibe);      /* defines Vibe::MIDI's C side */
int  pvf_vibe_sysex_capture(int len);              /* in vibe_on_event (VIBE_EV_SYSEX): keeps the bytes, returns a slot */

/* src/vibe_panel.c */
void pvf_vibe_panel_init(struct RClass *vibe);
void pvf_vibe_cv_audio(void);                      /* vibe_on_audio: CV / Gate out, CV in */

/* src/vibe_router.c: the MIDI router (control flow) */
#define PVF_EV_MIDI_FILTER 101                     /* a message for a route's Ruby filter */
int  pvf_router_event(const vibe_event *e);        /* vibe_on_event, first: notes / MIDI to their routes */
void pvf_router_poll(void);                        /* scheduled note-offs that are due */
void pvf_router_rb_init(void);
#endif
