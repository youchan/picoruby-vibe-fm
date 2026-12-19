/* SPDX-License-Identifier: MIT - Copyright (c) 2026 youchan. picoruby-vibe-fm. */
/*
 * require "synth": a small polyphonic synth as a node of the audio graph (Vibe::Audio). Up to 4 of them.
 *
 * Per voice: two oscillators (the second detuned, mixed in by "detune" > 0) of one wave – band-limited saw and
 * square, triangle, sine, noise – an ADSR envelope and a state-variable low-pass (cutoff, resonance; the filter's
 * coefficients are worked out once a block when they change). Pitch bend for all voices. Notes and parameters come
 * as commands at the start of a block (pvf_audio.h); everything here belongs to the audio flow.
 */
#include <stdint.h>
#include <string.h>
#include "vibe.h"
#include "vibe_dsp.h"
#include "mrubyc.h"
#include "pvf_audio.h"
#include "pvf_synth.h"

#define INSTANCES 4
#define VOICES 8

enum { W_SAW, W_SQUARE, W_TRI, W_SINE, W_NOISE };

typedef struct { int note; float vel, p1, p2; uint32_t age; vd_env env; vd_svf f; } voice;
typedef struct {
  voice v[VOICES];
  uint32_t age;
  int wave;
  float a, d, s, r, cutoff, reso, detune, level, bend;
  int env_dirty, filt_dirty;
  vd_svf_c fc;
  vd_noise noise;
} synth;

static synth S[INSTANCES];

static void defaults(synth *s) {
  memset(s, 0, sizeof *s);
  for (int i = 0; i < VOICES; i++) s->v[i].note = -1;
  s->wave = W_SAW; s->a = 0.005f; s->d = 0.2f; s->s = 0.8f; s->r = 0.25f;
  s->cutoff = 6000.0f; s->reso = 0.7f; s->detune = 0.0f; s->level = 0.3f;
  s->env_dirty = s->filt_dirty = 1;
  s->noise.s = 0x2468ACE1u;
}

static void note_on(synth *s, int note, float vel) {
  voice *v = 0;
  for (int i = 0; i < VOICES; i++) if (s->v[i].note == note) v = &s->v[i];
  if (!v) for (int i = 0; i < VOICES; i++) if (s->v[i].env.stage == 0) { v = &s->v[i]; break; }
  if (!v) { v = &s->v[0]; for (int i = 1; i < VOICES; i++) if (s->v[i].age < v->age) v = &s->v[i]; }
  if (v->env.stage == 0) { v->p1 = 0; v->p2 = 0.37f; v->f.ic1 = v->f.ic2 = 0; }
  v->note = note; v->vel = 0.3f + 0.7f * vel; v->age = ++s->age;
  vd_env_set(&v->env, s->a, s->d, s->s, s->r, pvf_audio_sample_rate());
  vd_env_gate(&v->env, 1);
}

static void note_off(synth *s, int note) {
  for (int i = 0; i < VOICES; i++) if (s->v[i].note == note && s->v[i].env.stage && s->v[i].env.stage != 3) vd_env_gate(&s->v[i].env, 0);
}

static void cmd(int inst, int kind, int a, float x) {
  if (inst < 0 || inst >= INSTANCES) return;
  synth *s = &S[inst];
  switch (kind) {
  case PVF_CMD_NOTE_ON:  note_on(s, a, x); break;
  case PVF_CMD_NOTE_OFF: note_off(s, a); break;
  case PVF_CMD_BEND:     s->bend = x; break;
  case PVF_CMD_ALL_OFF:  for (int i = 0; i < VOICES; i++) if (s->v[i].env.stage) vd_env_gate(&s->v[i].env, 0); break;
  case PVF_CMD_PARAM:
    switch (a) {
    case PVF_SYNTH_WAVE:    s->wave = (int)x; break;
    case PVF_SYNTH_ATTACK:  s->a = x; s->env_dirty = 1; break;
    case PVF_SYNTH_DECAY:   s->d = x; s->env_dirty = 1; break;
    case PVF_SYNTH_SUSTAIN: s->s = x; s->env_dirty = 1; break;
    case PVF_SYNTH_RELEASE: s->r = x; s->env_dirty = 1; break;
    case PVF_SYNTH_CUTOFF:  s->cutoff = x; s->filt_dirty = 1; break;
    case PVF_SYNTH_RESO:    s->reso = x; s->filt_dirty = 1; break;
    case PVF_SYNTH_DETUNE:  s->detune = x; break;
    case PVF_SYNTH_LEVEL:   s->level = x; break;
    case PVF_SYNTH_RESET:   defaults(s); break;
    }
    break;
  }
}

static inline float osc(synth *s, float p, float dt) {
  switch (s->wave) {
  case W_SQUARE: return vd_square(p, dt);
  case W_TRI:    return 4.0f * (p < 0.5f ? p : 1.0f - p) - 1.0f;
  case W_SINE:   return vd_sin(p);
  case W_NOISE:  return vd_noise_next(&s->noise);
  default:       return vd_saw(p, dt);
  }
}

static void process(int inst, const float *const *il, const float *const *ir, int nin, float *ol, float *orr, int n) {
  (void)il; (void)ir; (void)nin;
  synth *s = &S[inst];
  float sr = pvf_audio_sample_rate();
  if (s->filt_dirty) {
    float c = s->cutoff;
    if (c < 20) c = 20;
    if (c > sr * 0.45f) c = sr * 0.45f;
    vd_svf_set(&s->fc, c, s->reso < 0.5f ? 0.5f : s->reso, sr);
    s->filt_dirty = 0;
  }
  if (s->env_dirty) {                      /* new times for the voices that sound (their stage stays) */
    for (int i = 0; i < VOICES; i++) {
      vd_env *e = &s->v[i].env;
      float lvl = e->level; int st = e->stage;
      vd_env_set(e, s->a, s->d, s->s, s->r, sr);
      e->level = lvl; e->stage = st;
    }
    s->env_dirty = 0;
  }
  memset(ol, 0, sizeof(float) * n);
  float bend = vd_exp2(s->bend / 12.0f), det = vd_exp2(s->detune / 1200.0f), mix2 = s->detune > 0 ? 0.5f : 0.0f;
  for (int k = 0; k < VOICES; k++) {
    voice *v = &s->v[k];
    if (v->env.stage == 0) continue;
    float dt = vd_mtof((float)v->note) * bend / sr, dt2 = dt * det;
    for (int i = 0; i < n; i++) {
      float e = vd_env_next(&v->env);
      float x = osc(s, v->p1, dt);
      if (mix2 > 0) x = (x + osc(s, v->p2, dt2)) * 0.5f;
      v->p1 += dt; if (v->p1 >= 1.0f) v->p1 -= 1.0f;
      v->p2 += dt2; if (v->p2 >= 1.0f) v->p2 -= 1.0f;
      ol[i] += vd_svf_tick(&v->f, &s->fc, x).lp * e * v->vel;
    }
    if (v->env.stage == 0) v->note = -1;
    if (v->f.ic1 > -1e-20f && v->f.ic1 < 1e-20f) v->f.ic1 = 0;   /* no denormals */
    if (v->f.ic2 > -1e-20f && v->f.ic2 < 1e-20f) v->f.ic2 = 0;
  }
  for (int i = 0; i < n; i++) { ol[i] *= s->level; orr[i] = ol[i]; }
}

static const pvf_node_type synth_type = { "synth", INSTANCES, cmd, process };

extern const uint8_t pvf_mrblib_synth[];

void pvf_synth_init(void) {
  for (int i = 0; i < INSTANCES; i++) defaults(&S[i]);
  pvf_audio_register(&synth_type);
  mrbc_run_mrblib(pvf_mrblib_synth);
}
