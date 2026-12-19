/* SPDX-License-Identifier: MIT - Copyright (c) 2026 youchan. picoruby-vibe-fm. */
/*
 * Vibe::MIDI's C side: sending (vibe_midi_send, SysEx), the clock out and tempo, the host's transport, the keyboard's
 * octave, and the SysEx that came in. All from the control flow – the only flow that sends MIDI here, as the SDK asks
 * with VIBE_PARALLEL_AUDIO (one writer for the MIDI queue).
 */
#include <stdint.h>
#include <string.h>
#include "mrubyc.h"
#include "vibe.h"
#include "pvf_vibe.h"

/* ---- SysEx in: the bytes are valid during the event only, so they are copied into a few slots ---- */

#define SYSEX_SLOTS 4
#define SYSEX_MAX 4096
static uint8_t sysex[SYSEX_SLOTS][SYSEX_MAX];
static int sysex_len[SYSEX_SLOTS];
static unsigned sysex_next;

int pvf_vibe_sysex_capture(int len) {
  const uint8_t *b = vibe_sysex_in();
  int slot = (int)(sysex_next++ % SYSEX_SLOTS);
  if (!b || len < 0) len = 0;
  if (len > SYSEX_MAX) len = SYSEX_MAX;
  if (len) memcpy(sysex[slot], b, (size_t)len);
  sysex_len[slot] = len;
  return slot;
}

/* MIDI._sysex_in(slot) -> String (binary, F0 ... F7) */
static void c_sysex_in(mrbc_vm *vm, mrbc_value v[], int argc) {
  int slot = MRBC_ARG_I(1);
  if (slot < 0 || slot >= SYSEX_SLOTS) { SET_NIL_RETURN(); return; }
  mrbc_value str = mrbc_string_new(vm, sysex[slot], sysex_len[slot]);
  SET_RETURN(str);
}

/* MIDI._send(status, d1, d2) -> true (queued) / false (full or bad bytes) */
static void c_send(mrbc_vm *vm, mrbc_value v[], int argc) {
  int st = MRBC_ARG_I(1), d1 = MRBC_ARG_I(2, 0), d2 = MRBC_ARG_I(3, 0);
  if (st < 0x80 || st > 0xFF || d1 < 0 || d1 > 127 || d2 < 0 || d2 > 127) { SET_FALSE_RETURN(); return; }
  SET_BOOL_RETURN(vibe_midi_send((uint8_t)st, (uint8_t)d1, (uint8_t)d2) == 0);
}

/* MIDI._send_sysex(String or Array of bytes) -> true / false */
static void c_send_sysex(mrbc_vm *vm, mrbc_value v[], int argc) {
  uint8_t buf[256];
  int n = 0;
  if (argc >= 1 && mrbc_type(v[1]) == MRBC_TT_STRING) {
    n = mrbc_string_size(&v[1]);
    if (n > 256) { SET_FALSE_RETURN(); return; }
    memcpy(buf, mrbc_string_cstr(&v[1]), (size_t)n);
  } else if (argc >= 1 && mrbc_type(v[1]) == MRBC_TT_ARRAY) {
    n = mrbc_array_size(&v[1]);
    if (n > 256) { SET_FALSE_RETURN(); return; }
    for (int i = 0; i < n; i++) {
      mrbc_value x = mrbc_array_get(&v[1], i);
      buf[i] = (uint8_t)(mrbc_type(x) == MRBC_TT_INTEGER ? mrbc_integer(x) : 0);
    }
  }
  if (n < 2 || buf[0] != 0xF0 || buf[n - 1] != 0xF7) { SET_FALSE_RETURN(); return; }
  SET_BOOL_RETURN(vibe_midi_send_sysex(buf, n) == 0);
}

static void c_clock_out(mrbc_vm *vm, mrbc_value v[], int argc) { vibe_clock_out(MRBC_ARG_B(1)); SET_NIL_RETURN(); }
static void c_tempo_set(mrbc_vm *vm, mrbc_value v[], int argc) { vibe_tempo_set((float)MRBC_ARG_F(1)); SET_NIL_RETURN(); }
static void c_tempo_get(mrbc_vm *vm, mrbc_value v[], int argc) { (void)argc; SET_FLOAT_RETURN(vibe_tempo_get()); }
static void c_transport_out(mrbc_vm *vm, mrbc_value v[], int argc) { vibe_transport_out(MRBC_ARG_B(1)); SET_NIL_RETURN(); }
static void c_ask_tempo(mrbc_vm *vm, mrbc_value v[], int argc) { vibe_transport_ask_tempo((float)MRBC_ARG_F(1)); SET_NIL_RETURN(); }
static void c_ask_play(mrbc_vm *vm, mrbc_value v[], int argc) { vibe_transport_ask_play(MRBC_ARG_B(1)); SET_NIL_RETURN(); }

/* Vibe._transport -> [has, playing, bpm, sig_num, sig_den, beat, bar_start, loop, loop_start, loop_end] */
static void c_transport(mrbc_vm *vm, mrbc_value v[], int argc) {
  (void)argc;
  const vibe_transport_info *t = vibe_transport();
  mrbc_value a = mrbc_array_new(vm, 10), x;
  int has = t ? t->has : 0;
  x = mrbc_bool_value(has); mrbc_array_push(&a, &x);
  x = mrbc_bool_value(t && t->playing); mrbc_array_push(&a, &x);
  x = mrbc_float_value(vm, t ? t->bpm : 0); mrbc_array_push(&a, &x);
  x = mrbc_integer_value(t ? t->sig_num : 4); mrbc_array_push(&a, &x);
  x = mrbc_integer_value(t ? t->sig_den : 4); mrbc_array_push(&a, &x);
  x = mrbc_float_value(vm, t ? t->beat : 0); mrbc_array_push(&a, &x);
  x = mrbc_float_value(vm, t ? t->bar_start : 0); mrbc_array_push(&a, &x);
  x = mrbc_bool_value(t && t->loop); mrbc_array_push(&a, &x);
  x = mrbc_float_value(vm, t ? t->loop_start : 0); mrbc_array_push(&a, &x);
  x = mrbc_float_value(vm, t ? t->loop_end : 0); mrbc_array_push(&a, &x);
  SET_RETURN(a);
}

static void c_octave_set(mrbc_vm *vm, mrbc_value v[], int argc) { vibe_keys_octave(MRBC_ARG_I(1)); SET_NIL_RETURN(); }
static void c_octave_get(mrbc_vm *vm, mrbc_value v[], int argc) { (void)argc; SET_INT_RETURN(vibe_keys_octave_get()); }

void pvf_vibe_midi_init(struct RClass *vibe) {
  mrbc_class *m = mrbc_define_module_under(0, vibe, "MIDI");
  mrbc_define_method(0, m, "_send", c_send);
  mrbc_define_method(0, m, "_send_sysex", c_send_sysex);
  mrbc_define_method(0, m, "_sysex_in", c_sysex_in);
  mrbc_define_method(0, m, "clock_out=", c_clock_out);
  mrbc_define_method(0, m, "tempo=", c_tempo_set);
  mrbc_define_method(0, m, "tempo", c_tempo_get);
  mrbc_define_method(0, m, "transport_out", c_transport_out);
  mrbc_define_method(0, vibe, "_transport", c_transport);
  mrbc_define_method(0, vibe, "ask_tempo", c_ask_tempo);
  mrbc_define_method(0, vibe, "ask_play", c_ask_play);
  mrbc_define_method(0, vibe, "octave=", c_octave_set);
  mrbc_define_method(0, vibe, "octave", c_octave_get);
}
