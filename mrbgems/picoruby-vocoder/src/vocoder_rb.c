/* SPDX-License-Identifier: MIT - Copyright (c) 2026 youchan. picoruby-vibe-fm. */
/* require "vocoder": the Ruby side (mruby/c) of ports/vibe/vocoder_vibe.c. Control flow only. */
#include "mrubyc.h"
#include "vibe.h"
#include "vocoder.h"
#include "pvf_vocoder.h"

static void c_note_on(mrbc_vm *vm, mrbc_value v[], int argc) {
  pvf_vocoder_note_on(MRBC_ARG_I(1), (float)MRBC_ARG_F(2, 0.8));
  SET_NIL_RETURN();
}
static void c_note_off(mrbc_vm *vm, mrbc_value v[], int argc) { pvf_vocoder_note_off(MRBC_ARG_I(1)); SET_NIL_RETURN(); }
static void c_all_off(mrbc_vm *vm, mrbc_value v[], int argc) { (void)argc; pvf_vocoder_all_off(); SET_NIL_RETURN(); }

/* Vocoder._param(id, value) */
static void c_param(mrbc_vm *vm, mrbc_value v[], int argc) {
  pvf_vocoder_param(MRBC_ARG_I(1), (float)MRBC_ARG_F(2));
  SET_NIL_RETURN();
}

static void c_bands_set(mrbc_vm *vm, mrbc_value v[], int argc) {
  int n = MRBC_ARG_I(1);
  if (n < 1) n = 1;
  if (n > VOCODER_MAX_BANDS) n = VOCODER_MAX_BANDS;
  pvf_vocoder_bands(n);
  SET_INT_RETURN(n);
}

/* Vocoder.levels -> [0.0..1.0, ...] one per band (as the audio flow last left them) */
static void c_levels(mrbc_vm *vm, mrbc_value v[], int argc) {
  (void)argc;
  float lv[VOCODER_MAX_BANDS];
  int n = pvf_vocoder_levels(lv, VOCODER_MAX_BANDS);
  mrbc_value a = mrbc_array_new(vm, n);
  for (int i = 0; i < n; i++) { mrbc_value x = mrbc_float_value(vm, lv[i]); mrbc_array_push(&a, &x); }
  SET_RETURN(a);
}

static void c_synth_mode_p(mrbc_vm *vm, mrbc_value v[], int argc) { (void)argc; SET_BOOL_RETURN(pvf_vocoder_synth_mode()); }
static void c_input_p(mrbc_vm *vm, mrbc_value v[], int argc) { (void)argc; SET_BOOL_RETURN(pvf_vocoder_input_on()); }

/* Vocoder.start: switch the audio input on (IN 1; the browser asks the user) */
static void c_start(mrbc_vm *vm, mrbc_value v[], int argc) {
  (void)argc;
  vibe_request(VIBE_REQ_AUDIO_INPUT);
  SET_NIL_RETURN();
}

static void c_dropped(mrbc_vm *vm, mrbc_value v[], int argc) { (void)argc; SET_INT_RETURN((mrbc_int_t)pvf_vocoder_dropped()); }

extern const uint8_t pvf_mrblib_vocoder[];

void pvf_vocoder_rb_init(void) {
  mrbc_class *m = mrbc_define_module(0, "Vocoder");
  mrbc_define_method(0, m, "note_on", c_note_on);
  mrbc_define_method(0, m, "note_off", c_note_off);
  mrbc_define_method(0, m, "all_off", c_all_off);
  mrbc_define_method(0, m, "_param", c_param);
  mrbc_define_method(0, m, "_bands", c_bands_set);
  mrbc_define_method(0, m, "levels", c_levels);
  mrbc_define_method(0, m, "input?", c_input_p);
  mrbc_define_method(0, m, "synth_mode?", c_synth_mode_p);
  mrbc_define_method(0, m, "start", c_start);
  mrbc_define_method(0, m, "dropped", c_dropped);
  mrbc_run_mrblib(pvf_mrblib_vocoder);
}
