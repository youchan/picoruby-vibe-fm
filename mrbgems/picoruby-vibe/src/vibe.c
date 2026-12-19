/* SPDX-License-Identifier: MIT - Copyright (c) 2026 youchan. picoruby-vibe-fm. */
/*
 * require "vibe": the VIBE FM's controls, lights, display and DAW parameters for Ruby (mruby/c).
 *
 * Everything here belongs to the control flow (vibe_on_init / vibe_on_event / vibe_on_draw and the VM, which
 * runs inside them): no atomics are needed, and vibe_on_audio never touches it.
 *
 *   events   vibe_on_event -> pvf_vibe_event() -> a ring -> Vibe._poll in Ruby (Vibe.run dispatches them)
 *   waiting  Vibe._wait suspends the Ruby task until an event or the next frame (pvf_vibe_frame) arrives
 *   display  Ruby records draw commands (Vibe::Screen) into a back list; Screen.show swaps it to the front,
 *            and vibe_on_draw replays the front list every frame (pvf_vibe_draw)
 *   params   Vibe.param declares DAW parameters while the app boots (inside vibe_on_init), then
 *            pvf_vibe_boot_done() hands the list to vibe_params()
 */
#include <stdint.h>
#include <string.h>
#include "mrubyc.h"
#include "vibe.h"
#include "vibe_gfx.h"
#include "pvf_vibe.h"

/* ---- events ---- */

#define EVQ_SIZE 128
typedef struct { uint8_t type, down; uint16_t id; float value; uint8_t midi[3]; } pvf_ev;
static pvf_ev evq[EVQ_SIZE];
static unsigned evq_w, evq_r;
static int frame_pending;
static unsigned frame_count;
static mrbc_tcb *waiter;
static float vibe_sr = 48000.0f;

static void wake(void) {
  if (waiter) { mrbc_tcb *t = waiter; waiter = NULL; mrbc_resume_task(t); }
}

int pvf_vibe_event(const vibe_event *e) {
  if (evq_w - evq_r >= EVQ_SIZE) return 0;          /* full: drop (Ruby is far behind) */
  pvf_ev *q = &evq[evq_w % EVQ_SIZE];
  q->type = (uint8_t)e->type; q->id = (uint16_t)e->id; q->down = (uint8_t)e->down; q->value = e->value;
  q->midi[0] = e->midi[0]; q->midi[1] = e->midi[1]; q->midi[2] = e->midi[2];
  if (e->type == VIBE_EV_SYSEX) q->id = (uint16_t)pvf_vibe_sysex_capture((int)e->value);   /* its bytes, kept */
  evq_w++;
  wake();
  return 1;
}

void pvf_vibe_frame(void) {
  frame_pending = 1;
  frame_count++;
  wake();
}

/* Vibe._poll -> [type, id, down, value, midi0, midi1, midi2] or nil */
static void c_poll(mrbc_vm *vm, mrbc_value v[], int argc) {
  (void)argc;
  if (evq_r == evq_w) { SET_NIL_RETURN(); return; }
  pvf_ev *q = &evq[evq_r++ % EVQ_SIZE];
  mrbc_value a = mrbc_array_new(vm, 7);
  mrbc_value x;
  x = mrbc_integer_value(q->type); mrbc_array_push(&a, &x);
  x = mrbc_integer_value(q->id); mrbc_array_push(&a, &x);
  x = mrbc_bool_value(q->down); mrbc_array_push(&a, &x);
  x = mrbc_float_value(vm, q->value); mrbc_array_push(&a, &x);
  for (int i = 0; i < 3; i++) { x = mrbc_integer_value(q->midi[i]); mrbc_array_push(&a, &x); }
  SET_RETURN(a);
}

/* Vibe._frame? -> true once per drawn frame */
static void c_frame_p(mrbc_vm *vm, mrbc_value v[], int argc) {
  (void)vm; (void)argc;
  int f = frame_pending;
  frame_pending = 0;
  SET_BOOL_RETURN(f);
}

/* Vibe._wait: sleep until an event or a frame (returns at once if one is there) */
static void c_wait(mrbc_vm *vm, mrbc_value v[], int argc) {
  (void)v; (void)argc;
  if (evq_r != evq_w || frame_pending) return;
  waiter = mrbc_get_tcb(vm);
  mrbc_suspend_task(waiter);
}

static void c_frames(mrbc_vm *vm, mrbc_value v[], int argc) { (void)argc; SET_INT_RETURN((mrbc_int_t)vibe_frames()); }
static void c_frame_count(mrbc_vm *vm, mrbc_value v[], int argc) { (void)argc; SET_INT_RETURN((mrbc_int_t)frame_count); }
static void c_sample_rate(mrbc_vm *vm, mrbc_value v[], int argc) { (void)argc; SET_FLOAT_RETURN(vibe_sr); }

static void c_log(mrbc_vm *vm, mrbc_value v[], int argc) {
  if (argc >= 1 && mrbc_type(v[1]) == MRBC_TT_STRING) vibe_log(mrbc_string_cstr(&v[1]));
  SET_NIL_RETURN();
}

/* ---- lights ---- */

/* Vibe._led_pad(pad, rgb, level) */
static void c_led_pad(mrbc_vm *vm, mrbc_value v[], int argc) {
  vibe_led_pad(MRBC_ARG_I(1), (uint32_t)MRBC_ARG_I(2), (float)MRBC_ARG_F(3, 1.0));
  SET_NIL_RETURN();
}
/* Vibe._led_ring(encoder, value01, bipolar) */
static void c_led_ring(mrbc_vm *vm, mrbc_value v[], int argc) {
  vibe_led_ring(MRBC_ARG_I(1), (float)MRBC_ARG_F(2), MRBC_ARG_B(3, 0));
  SET_NIL_RETURN();
}
/* Vibe._label(button, text) – F1-F6 / K1-K6 captions */
static void c_label(mrbc_vm *vm, mrbc_value v[], int argc) {
  vibe_label(MRBC_ARG_I(1), MRBC_ARG_S(2, ""));
  SET_NIL_RETURN();
}

/* ---- display list ---- */

enum { DC_CLEAR, DC_RECT, DC_ROUND, DC_FRAME, DC_LINE, DC_CIRCLE, DC_TEXT };
typedef struct { uint8_t op, font, align; int16_t a, b, c, d, e; uint32_t rgb; uint16_t str; } pvf_dc;

#define DL_CMDS 512
#define DL_TEXT 8192
typedef struct { pvf_dc cmd[DL_CMDS]; char text[DL_TEXT]; int ncmd, ntext; } pvf_dl;
static pvf_dl dl[2];
static int dl_front = -1, dl_back;      /* -1: Ruby has drawn nothing yet (the console shows) */
static int show_console;

static pvf_dc *dc_add(int op) {
  pvf_dl *b = &dl[dl_back];
  if (b->ncmd >= DL_CMDS) return NULL;
  pvf_dc *c = &b->cmd[b->ncmd++];
  memset(c, 0, sizeof *c);
  c->op = (uint8_t)op;
  return c;
}

/* Screen._clear(rgb): starts a new picture */
static void c_scr_clear(mrbc_vm *vm, mrbc_value v[], int argc) {
  pvf_dl *b = &dl[dl_back];
  b->ncmd = 0; b->ntext = 0;
  pvf_dc *c = dc_add(DC_CLEAR);
  if (c) c->rgb = (uint32_t)MRBC_ARG_I(1, 0);
  SET_NIL_RETURN();
}

/* Screen._shape(op, a, b, c, d, e, rgb) */
static void c_scr_shape(mrbc_vm *vm, mrbc_value v[], int argc) {
  pvf_dc *c = dc_add(MRBC_ARG_I(1));
  if (c) {
    c->a = (int16_t)MRBC_ARG_I(2); c->b = (int16_t)MRBC_ARG_I(3); c->c = (int16_t)MRBC_ARG_I(4);
    c->d = (int16_t)MRBC_ARG_I(5); c->e = (int16_t)MRBC_ARG_I(6); c->rgb = (uint32_t)MRBC_ARG_I(7);
  }
  SET_NIL_RETURN();
}

/* Screen._text(str, x, y, font, rgb, align) -> width */
static void c_scr_text(mrbc_vm *vm, mrbc_value v[], int argc) {
  const char *s = MRBC_ARG_S(1, "");
  int font = MRBC_ARG_I(4, VG_SMALL);
  pvf_dl *b = &dl[dl_back];
  int n = (int)strlen(s);
  if (b->ntext + n + 1 <= DL_TEXT) {
    pvf_dc *c = dc_add(DC_TEXT);
    if (c) {
      memcpy(b->text + b->ntext, s, (size_t)n + 1);
      c->str = (uint16_t)b->ntext; b->ntext += n + 1;
      c->a = (int16_t)MRBC_ARG_I(2); c->b = (int16_t)MRBC_ARG_I(3);
      c->font = (uint8_t)font; c->rgb = (uint32_t)MRBC_ARG_I(5, 0xE6EAF2); c->align = (uint8_t)MRBC_ARG_I(6, VG_LEFT);
    }
  }
  SET_INT_RETURN(vg_text_width(s, font));
}

/* Screen.show: the picture drawn since Screen.clear goes on the display */
static void c_scr_show(mrbc_vm *vm, mrbc_value v[], int argc) {
  (void)argc;
  dl_front = dl_back;
  dl_back ^= 1;
  dl[dl_back] = dl[dl_front];     /* the next picture starts as a copy: drawing more without clear adds to it */
  SET_NIL_RETURN();
}

static void c_scr_console(mrbc_vm *vm, mrbc_value v[], int argc) {
  show_console = MRBC_ARG_B(1);
  SET_NIL_RETURN();
}

int pvf_vibe_draw(void) {
  if (dl_front < 0) return 0;
  pvf_dl *f = &dl[dl_front];
  for (int i = 0; i < f->ncmd; i++) {
    pvf_dc *c = &f->cmd[i];
    switch (c->op) {
    case DC_CLEAR:  vg_clear(c->rgb); break;
    case DC_RECT:   vg_rect(c->a, c->b, c->c, c->d, c->rgb); break;
    case DC_ROUND:  vg_round(c->a, c->b, c->c, c->d, c->e, c->rgb); break;
    case DC_FRAME:  vg_frame(c->a, c->b, c->c, c->d, c->e, c->rgb); break;
    case DC_LINE:   vg_line(c->a, c->b, c->c, c->d, c->e > 0 ? c->e : 1, c->rgb); break;
    case DC_CIRCLE: vg_circle(c->a, c->b, c->c, c->rgb); break;
    case DC_TEXT:   vg_text(f->text + c->str, c->a, c->b, c->font, c->rgb, c->align); break;
    }
  }
  return show_console ? 2 : 1;
}

/* ---- parameters (declared while booting) ---- */

#define MAX_PARAMS 32
#define PARAM_TEXT 2048
static vibe_param params[MAX_PARAMS];
static int nparams, booting = 1, params_live;
static char ptext[PARAM_TEXT];
static int nptext;

static const char *pstr(const char *s) {
  int n = (int)strlen(s);
  if (nptext + n + 1 > PARAM_TEXT) return "";
  char *d = ptext + nptext;
  memcpy(d, s, (size_t)n + 1);
  nptext += n + 1;
  return d;
}

/* Vibe._param_def(id, name, min, max, default, unit, steps) -> index */
static void c_param_def(mrbc_vm *vm, mrbc_value v[], int argc) {
  if (!booting) { mrbc_raise(vm, MRBC_CLASS(RuntimeError), "Vibe.param: declare parameters before Vibe.run"); return; }
  if (nparams >= MAX_PARAMS) { mrbc_raise(vm, MRBC_CLASS(RuntimeError), "Vibe.param: too many parameters"); return; }
  vibe_param *p = &params[nparams];
  p->id = pstr(MRBC_ARG_S(1));
  p->name = pstr(MRBC_ARG_S(2));
  p->min = (float)MRBC_ARG_F(3, 0.0); p->max = (float)MRBC_ARG_F(4, 1.0); p->def = (float)MRBC_ARG_F(5, 0.0);
  p->unit = pstr(MRBC_ARG_S(6, ""));
  p->steps = MRBC_ARG_I(7, 0);
  p->choices = 0;
  SET_INT_RETURN(nparams++);
}


static void c_param_get(mrbc_vm *vm, mrbc_value v[], int argc) {
  int i = MRBC_ARG_I(1);
  if (i < 0 || i >= nparams) { SET_NIL_RETURN(); return; }
  SET_FLOAT_RETURN(params_live ? vibe_param_get(i) : params[i].def);
}

static void c_param_set(mrbc_vm *vm, mrbc_value v[], int argc) {
  int i = MRBC_ARG_I(1);
  float x = (float)MRBC_ARG_F(2);
  if (i >= 0 && i < nparams) {
    if (x < params[i].min) x = params[i].min;
    if (x > params[i].max) x = params[i].max;
    if (params_live) vibe_param_set(i, x); else params[i].def = x;
  }
  SET_NIL_RETURN();
}

void pvf_vibe_boot_done(void) {
  booting = 0;
  if (nparams > 0) { vibe_params(params, nparams); params_live = 1; }
}

/* ---- HOME: what every control does (vg_controls), declared by Ruby ---- */

#define HELP_ROWS 22
#define HELP_TEXT 2048
static char help_text[HELP_TEXT];
static int help_ntext;
static const char *help_title = "PICORUBY VIBE FM";
static const char *help_rows[HELP_ROWS * 2];
static int help_n, help_open;
static const char *const HELP_DEFAULT[] = { "KEYS", "notes to the Ruby app (Vibe.on_note)", "HOME", "this overview" };

static const char *help_str(const char *s) {
  int n = (int)strlen(s);
  if (help_ntext + n + 1 > HELP_TEXT) return "";
  char *d = help_text + help_ntext;
  memcpy(d, s, (size_t)n + 1);
  help_ntext += n + 1;
  return d;
}

/* Vibe._controls_clear(title) / Vibe._controls_add(name, what) */
static void c_controls_clear(mrbc_vm *vm, mrbc_value v[], int argc) {
  help_ntext = 0; help_n = 0;
  help_title = help_str(MRBC_ARG_S(1, "PICORUBY VIBE FM"));
  SET_NIL_RETURN();
}
static void c_controls_add(mrbc_vm *vm, mrbc_value v[], int argc) {
  if (help_n < HELP_ROWS) {
    help_rows[help_n * 2] = help_str(MRBC_ARG_S(1, ""));
    help_rows[help_n * 2 + 1] = help_str(MRBC_ARG_S(2, ""));
    help_n++;
  }
  SET_NIL_RETURN();
}

int pvf_vibe_home_event(const vibe_event *e) {
  if (e->type != VIBE_EV_BUTTON || !e->down) return help_open && e->type == VIBE_EV_BUTTON;
  if (e->id == VB_HOME) { help_open = !help_open; return 1; }
  if (e->id == VB_RETURN && help_open) { help_open = 0; return 1; }
  return 0;
}

int pvf_vibe_home_draw(void) {
  if (!help_open) return 0;
  if (help_n) vg_controls(help_title, help_rows, help_n);
  else vg_controls(help_title, HELP_DEFAULT, 2);
  return 1;
}

/* ---- Float#round(digits = 0): mruby/c's Float has none ---- */

static void c_float_round(mrbc_vm *vm, mrbc_value v[], int argc) {
  double x = mrbc_float(v[0]);
  int digits = argc >= 1 ? MRBC_ARG_I(1) : 0;
  if (digits <= 0) {
    double r = x < 0 ? -__builtin_floor(-x + 0.5) : __builtin_floor(x + 0.5);
    SET_INT_RETURN((mrbc_int_t)r);
    return;
  }
  double m = 1;
  for (int i = 0; i < digits && i < 15; i++) m *= 10;
  double r = (x < 0 ? -__builtin_floor(-x * m + 0.5) : __builtin_floor(x * m + 0.5)) / m;
  SET_FLOAT_RETURN(r);
}

/* ---- require ---- */

static void c_require(mrbc_vm *vm, mrbc_value v[], int argc) {
  const char *name = MRBC_ARG_S(1, "");
  if (strcmp(name, "vibe") && strcmp(name, "vocoder") && strcmp(name, "psg")) {
    mrbc_raise(vm, MRBC_CLASS(RuntimeError), "require: only the built-in libraries (vibe, vocoder, psg)");
    return;
  }
  SET_TRUE_RETURN();
}

/* ---- setup ---- */

extern const uint8_t pvf_mrblib_vibe[];

void pvf_vibe_init(float sample_rate) {
  vibe_sr = sample_rate;
  vibe_notes(VIBE_NOTES);                       /* keys, MIDI and the DAW's notes arrive as VIBE_EV_NOTE */

  mrbc_define_method(0, mrbc_class_object, "require", c_require);
  mrbc_define_method(0, MRBC_CLASS(Float), "round", c_float_round);
  mrbc_class *m = mrbc_define_module(0, "Vibe");
  mrbc_define_method(0, m, "_poll", c_poll);
  mrbc_define_method(0, m, "_frame?", c_frame_p);
  mrbc_define_method(0, m, "_wait", c_wait);
  mrbc_define_method(0, m, "frames", c_frames);
  mrbc_define_method(0, m, "frame_count", c_frame_count);
  mrbc_define_method(0, m, "sample_rate", c_sample_rate);
  mrbc_define_method(0, m, "log", c_log);
  mrbc_define_method(0, m, "_led_pad", c_led_pad);
  mrbc_define_method(0, m, "_led_ring", c_led_ring);
  mrbc_define_method(0, m, "_label", c_label);
  mrbc_define_method(0, m, "_controls_clear", c_controls_clear);
  mrbc_define_method(0, m, "_controls_add", c_controls_add);
  mrbc_define_method(0, m, "_param_def", c_param_def);
  mrbc_define_method(0, m, "_param_get", c_param_get);
  mrbc_define_method(0, m, "_param_set", c_param_set);
  mrbc_class *s = mrbc_define_module_under(0, m, "Screen");
  mrbc_define_method(0, s, "_clear", c_scr_clear);
  mrbc_define_method(0, s, "_shape", c_scr_shape);
  mrbc_define_method(0, s, "_text", c_scr_text);
  mrbc_define_method(0, s, "show", c_scr_show);
  mrbc_define_method(0, s, "console=", c_scr_console);
  pvf_vibe_midi_init(m);
  mrbc_run_mrblib(pvf_mrblib_vibe);
}
