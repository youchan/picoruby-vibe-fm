/* SPDX-License-Identifier: MIT - Copyright (c) 2026 youchan. picoruby-vibe-fm. */
/*
 * The MIDI router (require "vibe": top-level MIDI.route ...). Its Ruby API follows MIDoRI / picoruby-midi
 * (Toshio Maki, MIT) – MIDI.route(from, to, channel:), unroute, a route's filter, MIDI::Device#trigger with a
 * duration – so scripts read alike; the code is this project's own.
 *
 * Sources: :keys (the keys and pads), :midi_in (USB / DIN MIDI), :host (the DAW's notes), :clock (the firmware's own
 * MIDI clock). Destinations: nodes of the audio graph (Synth, PSG::Source ...) and :midi_out.
 *
 * Everything runs in the control flow, in vibe_on_event, without Ruby: what comes in goes straight to its routes.
 * MIDI OUT is sent from the control flow only (vibe_midi_send_sysex may not be called from vibe_on_audio, and the
 * SDK's queue has one writer). A route with a filter hands its messages to Ruby instead (the filter's block may
 * change, multiply or drop them, then sends them on). Notes triggered with a duration are switched off by a small
 * scheduler on the audio timeline (vibe_frames), checked whenever the control flow runs (pvf_router_poll).
 */
#include <stdint.h>
#include <string.h>
#include "mrubyc.h"
#include "vibe.h"
#include "pvf_vibe.h"
#include "pvf_audio.h"

enum { SRC_KEYS = 1, SRC_MIDI_IN = 2, SRC_HOST = 4, SRC_CLOCK = 8 };
enum { DST_NODE, DST_MIDI_OUT };
/* message types (bit n): what a route passes */
enum { T_NOTE = 1, T_POLY_AT = 2, T_CC = 4, T_PROGRAM = 8, T_AT = 16, T_BEND = 32, T_ALL = 63 };

#define ROUTES 32
typedef struct {
  uint8_t used, src, dst, filter;     /* filter: 1 = to Ruby (MIDI::Route#filter) */
  int8_t node, to_channel;            /* to_channel -1 = keep */
  uint8_t types;
  uint16_t channels;                  /* bit c = channel c + 1 */
} route;

static route R[ROUTES];
static int clock_routes;

static int type_bit(uint8_t st) {
  switch (st & 0xF0) {
  case 0x80: case 0x90: return T_NOTE;
  case 0xA0: return T_POLY_AT;
  case 0xB0: return T_CC;
  case 0xC0: return T_PROGRAM;
  case 0xD0: return T_AT;
  case 0xE0: return T_BEND;
  }
  return 0;
}

/* to one route's destination (no filter) */
static void deliver(const route *r, uint8_t st, uint8_t d1, uint8_t d2) {
  if (r->to_channel >= 0) st = (uint8_t)((st & 0xF0) | r->to_channel);
  if (r->dst == DST_MIDI_OUT) {
    int n = (st & 0xF0) == 0xC0 || (st & 0xF0) == 0xD0 ? 2 : 3;
    vibe_midi_send(st, d1, n == 3 ? d2 : 0);
    return;
  }
  switch (st & 0xF0) {
  case 0x90:
    if (d2) { pvf_audio_node_cmd(r->node, PVF_CMD_NOTE_ON, d1, d2 / 127.0f); break; }
    /* fall through: velocity 0 = off */
  case 0x80: pvf_audio_node_cmd(r->node, PVF_CMD_NOTE_OFF, d1, 0); break;
  case 0xE0: pvf_audio_node_cmd(r->node, PVF_CMD_BEND, 0, (float)(((d2 << 7) | d1) - 8192) / 8192.0f * 2.0f); break;
  case 0xB0: if (d1 == 123 || d1 == 120) pvf_audio_node_cmd(r->node, PVF_CMD_ALL_OFF, 0, 0); break;
  }
}

static void dispatch(int src, uint8_t st, uint8_t d1, uint8_t d2) {
  int t = type_bit(st), ch = st & 15;
  for (int i = 0; i < ROUTES; i++) {
    route *r = &R[i];
    if (!r->used || !(r->src & src) || !(r->types & t) || !(r->channels & (1u << ch))) continue;
    if (r->filter) {                                   /* to Ruby: MIDI::Route#filter's block */
      vibe_event f = { 0 };
      f.type = PVF_EV_MIDI_FILTER; f.id = (uint8_t)i; f.midi[0] = st; f.midi[1] = d1; f.midi[2] = d2;
      pvf_vibe_event(&f);
    } else {
      deliver(r, st, d1, d2);
    }
  }
}

int pvf_router_event(const vibe_event *e) {
  if (e->type == VIBE_EV_NOTE) {
    int src = e->midi[1] == VIBE_NOTE_MIDI ? SRC_MIDI_IN : e->midi[1] == VIBE_NOTE_HOST ? SRC_HOST : SRC_KEYS;
    int vel = (int)(e->value * 127.0f + 0.5f);
    if (e->down && vel < 1) vel = 1;
    if (vel > 127) vel = 127;
    dispatch(src, (uint8_t)((e->down ? 0x90 : 0x80) | (e->midi[0] & 15)), (uint8_t)(e->id & 127), (uint8_t)(e->down ? vel : 0));
  } else if (e->type == VIBE_EV_MIDI && e->midi[0] >= 0x80 && e->midi[0] < 0xF0) {
    dispatch(SRC_MIDI_IN, e->midi[0], e->midi[1], e->midi[2]);
  }
  return 0;                                            /* Ruby hears it all the same (on_note, on_midi) */
}

/* ---- note-offs on the audio timeline (MIDI::Device#trigger) ---- */

#define PENDING 64
typedef struct { uint64_t due; int8_t node, dst; uint8_t st, d1; } pending;
static pending P[PENDING];
static int npending;

static void schedule_off(int dst, int node, uint8_t st, uint8_t note, float ms) {
  if (npending >= PENDING) {                           /* full: the oldest goes off now */
    pending *p = &P[0];
    if (p->dst == DST_MIDI_OUT) vibe_midi_send((uint8_t)(0x80 | (p->st & 15)), p->d1, 0);
    else pvf_audio_node_cmd(p->node, PVF_CMD_NOTE_OFF, p->d1, 0);
    memmove(P, P + 1, sizeof(pending) * (PENDING - 1));
    npending--;
  }
  pending *p = &P[npending++];
  p->due = vibe_frames() + (uint64_t)(ms * 0.001f * pvf_audio_sample_rate());
  p->dst = (int8_t)dst; p->node = (int8_t)node; p->st = st; p->d1 = note;
}

void pvf_router_poll(void) {
  if (!npending) return;
  uint64_t now = vibe_frames();
  for (int i = 0; i < npending;) {
    pending *p = &P[i];
    if (p->due > now) { i++; continue; }
    if (p->dst == DST_MIDI_OUT) vibe_midi_send((uint8_t)(0x80 | (p->st & 15)), p->d1, 0);
    else pvf_audio_node_cmd(p->node, PVF_CMD_NOTE_OFF, p->d1, 0);
    P[i] = P[--npending];
  }
}

/* ---- Ruby: MIDI ---- */

/* MIDI._route(src_mask, dst (-1 = MIDI OUT, else a node), channels, to_channel, types) -> id */
static void c_route(mrbc_vm *vm, mrbc_value v[], int argc) {
  int src = MRBC_ARG_I(1), dst = MRBC_ARG_I(2);
  for (int i = 0; i < ROUTES; i++) {
    if (R[i].used) continue;
    route *r = &R[i];
    memset(r, 0, sizeof *r);
    r->used = 1; r->src = (uint8_t)src;
    r->dst = dst < 0 ? DST_MIDI_OUT : DST_NODE; r->node = (int8_t)(dst < 0 ? -1 : dst);
    r->channels = (uint16_t)MRBC_ARG_I(3, 0xFFFF);
    int tc = MRBC_ARG_I(4, -1);
    r->to_channel = (int8_t)(tc >= 0 && tc < 16 ? tc : -1);
    r->types = (uint8_t)MRBC_ARG_I(5, T_ALL);
    if (src & SRC_CLOCK) { if (r->dst == DST_MIDI_OUT && clock_routes++ == 0) vibe_clock_out(1); }
    SET_INT_RETURN(i);
    return;
  }
  mrbc_raise(vm, MRBC_CLASS(RuntimeError), "MIDI.route: 32 routes at most");
}

static void c_unroute(mrbc_vm *vm, mrbc_value v[], int argc) {
  int i = MRBC_ARG_I(1);
  if (i >= 0 && i < ROUTES && R[i].used) {
    if ((R[i].src & SRC_CLOCK) && R[i].dst == DST_MIDI_OUT && --clock_routes == 0) vibe_clock_out(0);
    R[i].used = 0;
  }
  SET_NIL_RETURN();
}

static void c_filter(mrbc_vm *vm, mrbc_value v[], int argc) {
  int i = MRBC_ARG_I(1);
  if (i >= 0 && i < ROUTES) R[i].filter = (uint8_t)MRBC_ARG_B(2);
  SET_NIL_RETURN();
}

/* MIDI._deliver(id, st, d1, d2): what a filter's block sends on, to that route's destination */
static void c_deliver(mrbc_vm *vm, mrbc_value v[], int argc) {
  int i = MRBC_ARG_I(1), st = MRBC_ARG_I(2), d1 = MRBC_ARG_I(3, 0), d2 = MRBC_ARG_I(4, 0);
  if (i >= 0 && i < ROUTES && R[i].used && st >= 0x80 && st < 0xF0 && d1 >= 0 && d1 < 128 && d2 >= 0 && d2 < 128)
    deliver(&R[i], (uint8_t)st, (uint8_t)d1, (uint8_t)d2);
  SET_NIL_RETURN();
}

/* MIDI._send_to(dst, st, d1, d2, off_ms): to a node (dst >= 0) or MIDI OUT (-1); a note on with off_ms > 0 is
 * switched off that much later */
static void c_send_to(mrbc_vm *vm, mrbc_value v[], int argc) {
  int dst = MRBC_ARG_I(1), st = MRBC_ARG_I(2), d1 = MRBC_ARG_I(3, 0), d2 = MRBC_ARG_I(4, 0);
  float off = argc >= 5 ? (float)(mrbc_type(v[5]) == MRBC_TT_FLOAT ? mrbc_float(v[5]) : mrbc_integer(v[5])) : 0;
  if (st < 0x80 || st >= 0xF0 || d1 < 0 || d1 > 127 || d2 < 0 || d2 > 127) { SET_FALSE_RETURN(); return; }
  route r = { 1, 0, (uint8_t)(dst < 0 ? DST_MIDI_OUT : DST_NODE), 0, (int8_t)dst, -1, T_ALL, 0xFFFF };
  deliver(&r, (uint8_t)st, (uint8_t)d1, (uint8_t)d2);
  if (off > 0 && (st & 0xF0) == 0x90 && d2) schedule_off(r.dst, dst, (uint8_t)st, (uint8_t)d1, off);
  SET_TRUE_RETURN();
}

void pvf_router_rb_init(void) {
  mrbc_class *m = mrbc_define_module(0, "MIDI");
  mrbc_define_method(0, m, "_route", c_route);
  mrbc_define_method(0, m, "_unroute", c_unroute);
  mrbc_define_method(0, m, "_filter", c_filter);
  mrbc_define_method(0, m, "_deliver", c_deliver);
  mrbc_define_method(0, m, "_send_to", c_send_to);
}
