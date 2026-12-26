/* SPDX-License-Identifier: MIT - Copyright (c) 2026 youchan. picoruby-vibe-fm. */
/* require "vocoder": the C side of the Vocoder node class (mrblib/vocoder.rb). Control flow only. */
#include "mrubyc.h"
#include "vibe.h"
#include "vocoder.h"
#include "pvf_audio.h"
#include "pvf_vocoder.h"

/* Vocoder._levels(node) -> [0.0..1.0, ...] one per band (as the audio flow last left them) */
static void c_levels(mrbc_vm *vm, mrbc_value v[], int argc) {
  float lv[VOCODER_MAX_BANDS];
  int n = pvf_vocoder_levels(pvf_audio_node_inst(MRBC_ARG_I(1)), lv, VOCODER_MAX_BANDS);
  mrbc_value a = mrbc_array_new(vm, n);
  for (int i = 0; i < n; i++) { mrbc_value x = mrbc_float_value(vm, lv[i]); mrbc_array_push(&a, &x); }
  SET_RETURN(a);
}

static void c_synth_mode(mrbc_vm *vm, mrbc_value v[], int argc) {
  SET_BOOL_RETURN(pvf_vocoder_synth_mode(pvf_audio_node_inst(MRBC_ARG_I(1))));
}

static void c_gate_open(mrbc_vm *vm, mrbc_value v[], int argc) {
  SET_BOOL_RETURN(pvf_vocoder_gate_open(pvf_audio_node_inst(MRBC_ARG_I(1))));
}

/* Vocoder.request_input: switch the audio inputs on (IN 1 / IN 2; the browser asks the user) */
static void c_request_input(mrbc_vm *vm, mrbc_value v[], int argc) {
  (void)argc;
  vibe_request(VIBE_REQ_AUDIO_INPUT);
  SET_NIL_RETURN();
}

extern const uint8_t pvf_mrblib_vocoder[];

void pvf_vocoder_rb_init(void) {
  mrbc_run_mrblib(pvf_mrblib_vocoder);        /* class Vocoder < Vibe::Node */
  mrbc_class *k = mrbc_get_class_by_name("Vocoder");
  mrbc_define_method(0, k, "_levels", c_levels);
  mrbc_define_method(0, k, "_synth_mode", c_synth_mode);
  mrbc_define_method(0, k, "_gate_open", c_gate_open);
  mrbc_define_method(0, k, "request_input", c_request_input);
}
