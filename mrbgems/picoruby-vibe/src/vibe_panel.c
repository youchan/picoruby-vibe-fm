/* SPDX-License-Identifier: MIT - Copyright (c) 2026 youchan. picoruby-vibe-fm. */
/*
 * The panel's C side for require "vibe": button lights, PLAY KEYS and the key / scale, extra buttons, areas, the
 * device's description, and CV / Gate.
 *
 * CV OUT / GATE OUT are written in the audio flow (README "Two flows", rule 4): Ruby sets 32-bit values only the
 * control flow writes, pvf_vibe_cv_audio() in vibe_on_audio passes them on. CV IN is read there too and handed back
 * as a 32-bit value only the audio flow writes.
 */
#include <stdint.h>
#include <string.h>
#include "mrubyc.h"
#include "vibe.h"
#include "pvf_vibe.h"

static volatile float cv_out = 0.0f;       /* control writes */
static volatile int32_t gate_out = 0;      /* control writes */
static volatile int32_t cv_used = 0;       /* control writes: 1 once Ruby touched CV/Gate */
static volatile float cv_in = 0.0f;        /* audio writes */

void pvf_vibe_cv_audio(void) {
  if (!cv_used) return;
  vibe_cv_out(cv_out);
  vibe_gate_out(gate_out);
  cv_in = vibe_cv_in();
}

static void c_cv_set(mrbc_vm *vm, mrbc_value v[], int argc) {
  float x = (float)MRBC_ARG_F(1);
  if (x < 0) x = 0;
  if (x > 5) x = 5;
  cv_out = x; cv_used = 1;
  SET_NIL_RETURN();
}
static void c_cv_get(mrbc_vm *vm, mrbc_value v[], int argc) { (void)argc; SET_FLOAT_RETURN(cv_out); }
static void c_gate_set(mrbc_vm *vm, mrbc_value v[], int argc) { gate_out = MRBC_ARG_B(1); cv_used = 1; SET_NIL_RETURN(); }
static void c_gate_get(mrbc_vm *vm, mrbc_value v[], int argc) { (void)argc; SET_BOOL_RETURN(gate_out); }
static void c_cv_in(mrbc_vm *vm, mrbc_value v[], int argc) { (void)argc; cv_used = 1; SET_FLOAT_RETURN(cv_in); }

/* Vibe._input_mode(input 0/1, mode 0 line / 1 mic / 2 guitar) */
static void c_input_mode(mrbc_vm *vm, mrbc_value v[], int argc) {
  int in = MRBC_ARG_I(1), mode = MRBC_ARG_I(2, VIBE_IN_LINE);
  if (in >= 0 && in < VIBE_INPUTS && mode >= VIBE_IN_LINE && mode <= VIBE_IN_HIZ) vibe_input_mode(in, mode);
  SET_NIL_RETURN();
}

static void c_led_button(mrbc_vm *vm, mrbc_value v[], int argc) {
  vibe_led_button(MRBC_ARG_I(1), (uint32_t)MRBC_ARG_I(2), (float)MRBC_ARG_F(3, 1.0));
  SET_NIL_RETURN();
}

static void c_play_keys(mrbc_vm *vm, mrbc_value v[], int argc) { vibe_play_keys(MRBC_ARG_B(1)); SET_NIL_RETURN(); }
static void c_extras_own(mrbc_vm *vm, mrbc_value v[], int argc) { vibe_extras_own(MRBC_ARG_B(1)); SET_NIL_RETURN(); }
static void c_areas(mrbc_vm *vm, mrbc_value v[], int argc) { vibe_areas(MRBC_ARG_I(1)); SET_NIL_RETURN(); }

/* Vibe._scale -> [key, scale, chords, locked, own, [intervals...]] */
static void c_scale(mrbc_vm *vm, mrbc_value v[], int argc) {
  (void)argc;
  vibe_scale_info s;
  memset(&s, 0, sizeof s);
  vibe_scale(&s);
  mrbc_value a = mrbc_array_new(vm, 6), x, iv = mrbc_array_new(vm, s.steps);
  x = mrbc_integer_value(s.key); mrbc_array_push(&a, &x);
  x = mrbc_integer_value(s.scale); mrbc_array_push(&a, &x);
  x = mrbc_bool_value(s.chords); mrbc_array_push(&a, &x);
  x = mrbc_bool_value(s.locked); mrbc_array_push(&a, &x);
  x = mrbc_bool_value(s.own); mrbc_array_push(&a, &x);
  for (int i = 0; i < s.steps && i < 12; i++) { x = mrbc_integer_value(s.interval[i]); mrbc_array_push(&iv, &x); }
  mrbc_array_push(&a, &iv);
  SET_RETURN(a);
}

/* Vibe.scale_set(key, scale, chords = false); key -1 = back to the VIBE's */
static void c_scale_set(mrbc_vm *vm, mrbc_value v[], int argc) {
  vibe_scale_set(MRBC_ARG_I(1), MRBC_ARG_I(2, 0), MRBC_ARG_B(3, 0));
  SET_NIL_RETURN();
}

/* Vibe.scale_note(degree, base = 60) */
static void c_scale_note(mrbc_vm *vm, mrbc_value v[], int argc) {
  vibe_scale_info s;
  memset(&s, 0, sizeof s);
  vibe_scale(&s);
  SET_INT_RETURN(vibe_scale_note(&s, MRBC_ARG_I(1), MRBC_ARG_I(2, 60)));
}

/* Vibe._device -> [keys, pads, encoders_extra, faders, buttons_extra, touch, pad_cols, pad_rows, w, h, name] */
static void c_device(mrbc_vm *vm, mrbc_value v[], int argc) {
  (void)argc;
  vibe_device_info d;
  memset(&d, 0, sizeof d);
  int got = vibe_device(&d);
  if (!got) { d.keys = 25; d.pads = 16; d.display_w = 480; d.display_h = 320; strcpy(d.name, "VIBE FM"); }
  d.name[sizeof d.name - 1] = 0;
  mrbc_value a = mrbc_array_new(vm, 11), x;
  const uint8_t *u = &d.keys;
  for (int i = 0; i < 8; i++) { x = mrbc_integer_value(u[i]); mrbc_array_push(&a, &x); }
  x = mrbc_integer_value(d.display_w); mrbc_array_push(&a, &x);
  x = mrbc_integer_value(d.display_h); mrbc_array_push(&a, &x);
  x = mrbc_string_new_cstr(vm, d.name); mrbc_array_push(&a, &x);
  SET_RETURN(a);
}

void pvf_vibe_panel_init(struct RClass *vibe) {
  mrbc_define_method(0, vibe, "_led_button", c_led_button);
  mrbc_define_method(0, vibe, "_input_mode", c_input_mode);
  mrbc_define_method(0, vibe, "play_keys=", c_play_keys);
  mrbc_define_method(0, vibe, "extras_own=", c_extras_own);
  mrbc_define_method(0, vibe, "areas=", c_areas);
  mrbc_define_method(0, vibe, "_scale", c_scale);
  mrbc_define_method(0, vibe, "scale_set", c_scale_set);
  mrbc_define_method(0, vibe, "scale_note", c_scale_note);
  mrbc_define_method(0, vibe, "_device", c_device);
  mrbc_class *cv = mrbc_define_module_under(0, vibe, "CV");
  mrbc_define_method(0, cv, "out=", c_cv_set);
  mrbc_define_method(0, cv, "out", c_cv_get);
  mrbc_define_method(0, cv, "gate=", c_gate_set);
  mrbc_define_method(0, cv, "gate", c_gate_get);
  mrbc_define_method(0, cv, "in", c_cv_in);
}
