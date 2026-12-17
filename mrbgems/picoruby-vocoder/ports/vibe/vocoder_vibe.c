/* SPDX-License-Identifier: MIT - Copyright (c) 2026 youchan. picoruby-vibe-fm. */
/*
 * The vocoder on VIBE FM: modulator = the audio input (IN 1), carrier = a small polyphonic synth played by notes.
 *
 * Two flows (VIBE_PARALLEL_AUDIO, README "Two flows"):
 *   control -> audio  every change (notes, parameters, band count) is a command in a single-writer/single-reader
 *                     ring: the control flow writes the command, VIBE_RELEASE(), then the write counter; the audio
 *                     flow reads the counter, VIBE_ACQUIRE(), then the commands, and counts them off itself.
 *   audio -> control  32-bit values only the audio flow writes: the band levels, the band count, "input on".
 * The control flow never waits for the audio flow: when the ring is full a command is dropped (and counted).
 */
#include <stdint.h>
#include "vibe.h"
#include "vibe_dsp.h"
#include "vocoder.h"
#include "pvf_vocoder.h"

/* ---- the command ring ---- */

enum { CMD_NOTE_ON, CMD_NOTE_OFF, CMD_ALL_OFF, CMD_PARAM, CMD_BANDS };
typedef struct { uint8_t kind, a; uint16_t pad; float x; } vcmd;

#define RING 256
static vcmd ring[RING];
static volatile uint32_t ring_w;          /* written by control only */
static volatile uint32_t ring_r;          /* written by audio only */
static uint32_t dropped;                  /* control only */

static int push(int kind, int a, float x) {
  uint32_t w = ring_w;
  if (w - ring_r >= RING) { dropped++; return 0; }
  vcmd *c = &ring[w % RING];
  c->kind = (uint8_t)kind; c->a = (uint8_t)a; c->x = x;
  VIBE_RELEASE();
  ring_w = w + 1;
  return 1;
}

void pvf_vocoder_note_on(int note, float velocity) { push(CMD_NOTE_ON, note & 127, velocity); }
void pvf_vocoder_note_off(int note) { push(CMD_NOTE_OFF, note & 127, 0); }
void pvf_vocoder_all_off(void) { push(CMD_ALL_OFF, 0, 0); }
void pvf_vocoder_param(int id, float value) { push(CMD_PARAM, id, value); }
void pvf_vocoder_bands(int n) { push(CMD_BANDS, n, 0); }
uint32_t pvf_vocoder_dropped(void) { return dropped; }

/* ---- audio -> control ---- */

static volatile int32_t lv[VOCODER_MAX_BANDS];   /* band envelopes, Q15 */
static volatile int32_t lv_bands;
static volatile int32_t input_on;
static volatile int32_t synth_mode;           /* 1 = no voice on the input: the carrier plays on its own */

int pvf_vocoder_levels(float *out, int max) {
  int n = lv_bands;
  if (n > max) n = max;
  for (int i = 0; i < n; i++) out[i] = (float)lv[i] * (1.0f / VOCODER_Q15_ONE);
  return n;
}
int pvf_vocoder_input_on(void) { return input_on; }
int pvf_vocoder_synth_mode(void) { return synth_mode; }

/* ---- the audio flow's own state ---- */

#define VOICES 8
typedef struct { int note; float phase, dt, amp, target; uint32_t age; } voice;

static float sr;
static vocoder_t vc;
static vocoder_params_t vp;
static voice V[VOICES];
static uint32_t age;
static vd_noise noise = { 0x12345678u };
static int carrier = PVF_CARRIER_SAW;
static float carrier_mix = 0.0f, noise_mix = 0.08f, input_gain = 1.0f, level = 2.0f;
static float amp_coef;

/* the fallback: without a voice on IN 1 (off, or quieter than about -40 dB for 300 ms) the keys still sound –
 * the carrier, through a gentle low-pass, fades in; a voice coming back fades the vocoder in again */
static int fallback = 1;
static float in_pow, pow_coef, fb_amt, fb_coef;
static uint32_t quiet;
static vd_svf fb_svf;
static vd_svf_c fb_svf_c;
#define FB_QUIET_POW 1e-4f                         /* rms 0.01 */
void pvf_vocoder_init(float sample_rate) {
  sr = sample_rate;
  vocoder_init(&vc, sr, 16);
  vocoder_params_default(&vp);
  vocoder_set_params(&vc, &vp);
  lv_bands = vc.num_bands;
  amp_coef = 1.0f - vd_coef(0.004f, sr);          /* ~4 ms glide of each voice's level: no clicks */
  for (int i = 0; i < VOICES; i++) V[i].note = -1;
  pow_coef = 1.0f - vd_coef(0.05f, sr);
  fb_coef = 1.0f - vd_coef(0.08f, sr);
  vd_svf_set(&fb_svf_c, 2800.0f, 0.7f, sr);
  quiet = (uint32_t)(0.3f * sr);                  /* no voice yet: the keys play the synth from the start */
}

int pvf_vocoder_carrier_ext(void) { return carrier == PVF_CARRIER_EXT; }   /* the audio flow's own */

static void note_on(int note, float vel) {
  voice *v = 0;
  for (int i = 0; i < VOICES; i++) if (V[i].note == note) v = &V[i];
  if (!v) for (int i = 0; i < VOICES; i++) if (V[i].target == 0 && V[i].amp < 0.001f) { v = &V[i]; break; }
  if (!v) { v = &V[0]; for (int i = 1; i < VOICES; i++) if (V[i].age < v->age) v = &V[i]; }   /* the oldest */
  if (v->note != note) v->phase = 0;
  v->note = note;
  v->dt = vd_mtof((float)note) / sr;
  v->target = 0.25f + 0.75f * vel;
  v->age = ++age;
}

static void note_off(int note) {
  for (int i = 0; i < VOICES; i++) if (V[i].note == note) V[i].target = 0;
}

static void set_param(int id, float x) {
  switch (id) {
  case PVF_VP_DRY_WET:   vp.dry_wet = x; break;
  case PVF_VP_ATTACK:    vp.attack_ms = x; break;
  case PVF_VP_RELEASE:   vp.release_ms = x; break;
  case PVF_VP_HF:        vp.hf_passthrough = x; break;
  case PVF_VP_FORMANT:   vp.formant_shift = x; break;
  case PVF_VP_FREEZE:    vp.freeze = x != 0; break;
  case PVF_VP_CARRIER:   carrier = (int)x; break;
  case PVF_VP_CARRIER_MIX: carrier_mix = x; break;
  case PVF_VP_NOISE:     noise_mix = x; break;
  case PVF_VP_INPUT_GAIN: input_gain = x; break;
  case PVF_VP_LEVEL:     level = x; break;
  case PVF_VP_FALLBACK:  fallback = x != 0; break;
  }
}

static void take_commands(void) {
  uint32_t w = ring_w, r = ring_r;
  if (r == w) return;
  VIBE_ACQUIRE();
  int params_changed = 0;
  for (; r != w; r++) {
    vcmd *c = &ring[r % RING];
    switch (c->kind) {
    case CMD_NOTE_ON:  note_on(c->a, c->x); break;
    case CMD_NOTE_OFF: note_off(c->a); break;
    case CMD_ALL_OFF:  for (int i = 0; i < VOICES; i++) V[i].target = 0; break;
    case CMD_PARAM:    set_param(c->a, c->x); params_changed = 1; break;
    case CMD_BANDS:
      vocoder_init(&vc, sr, c->a);                 /* resets the params to their defaults ... */
      params_changed = 1;                          /* ... so they are applied again below */
      lv_bands = vc.num_bands;
      break;
    }
  }
  ring_r = r;
  if (params_changed) vocoder_set_params(&vc, &vp);
}

static inline int32_t to_q15(float x) {
  if (x > 0.9999f) x = 0.9999f;
  if (x < -0.9999f) x = -0.9999f;
  return (int32_t)(x * 32767.0f);
}

void pvf_vocoder_audio(const float *in, const float *ext, float *l, float *r, int n) {
  take_commands();
  input_on = in != 0;
  uint32_t quiet_limit = (uint32_t)(0.3f * sr);
  for (int i = 0; i < n; i++) {
    float c = 0, gate = 0;
    if (carrier == PVF_CARRIER_EXT) {              /* another engine's sound (PSG) as the carrier */
      c = ext ? ext[i] : 0.0f;
      gate = 1.0f;
    } else for (int k = 0; k < VOICES; k++) {
      voice *v = &V[k];
      v->amp += (v->target - v->amp) * amp_coef;
      if (v->amp < 1e-5f && v->target == 0) { v->amp = 0; continue; }
      float s = carrier == PVF_CARRIER_SQUARE ? vd_square(v->phase, v->dt) : vd_saw(v->phase, v->dt);
      v->phase += v->dt;
      if (v->phase >= 1.0f) v->phase -= 1.0f;
      c += s * v->amp;
      gate += v->amp;
    }
    if (carrier != PVF_CARRIER_EXT) {
      c *= 0.3f;
      if (gate > 1.0f) gate = 1.0f;                /* noise (the unvoiced part) only while a note sounds */
      c += vd_noise_next(&noise) * gate * (carrier == PVF_CARRIER_SAW_NOISE ? 0.25f : noise_mix);
    }
    float m = in ? in[i] * input_gain : 0.0f;
    in_pow += (m * m - in_pow) * pow_coef;
    if (in && in_pow > FB_QUIET_POW) quiet = 0; else if (quiet < quiet_limit) quiet++;
    float fb_target = fallback && quiet >= quiet_limit ? 1.0f : 0.0f;
    fb_amt += (fb_target - fb_amt) * fb_coef;
    int32_t y = vocoder_process_sample(&vc, to_q15(m), to_q15(c));
    float o = (float)y * (1.0f / 32768.0f) * level * (1.0f - fb_amt) + c * carrier_mix;
    if (fb_amt > 1e-4f) o += vd_svf_tick(&fb_svf, &fb_svf_c, c).lp * 1.5f * fb_amt;
    o = vd_tanh(o);
    l[i] = r[i] = o;
  }
  for (int b = 0; b < vc.num_bands; b++) lv[b] = vc.bands[b].envelope;
  synth_mode = fb_amt > 0.5f;
  if (in_pow < 1e-20f) in_pow = 0;                 /* no denormals */
}
