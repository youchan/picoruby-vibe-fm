/* SPDX-License-Identifier: MIT - Copyright (c) 2026 youchan. picoruby-vibe-fm. */
/*
 * require "synth": a polyphonic virtual-analog synth as a node of the audio graph (Vibe::Audio). Up to 4 of them.
 *
 * Per voice (8): two oscillators (saw, pulse with a width, triangle, sine, noise; band-limited saw and pulse), the
 * second one transposed (semitones) and detuned (cents), a sub oscillator (square, an octave below oscillator 1) and
 * noise, mixed into a state-variable filter (low-, band- or high-pass) whose cutoff follows its own ADSR envelope,
 * the key and the LFO, then the amp ADSR. One LFO for all voices (triangle, saw, square, sample & hold, sine) moves
 * the pitch, the cutoff and the pulse width. Pitch bend for all voices.
 *
 * The modulation (filter envelope, LFO, pitch) is worked out every SUB samples; the oscillators and the filter run
 * per sample. Notes and parameters come as commands at the start of a block (pvf_audio.h); everything here belongs
 * to the audio flow.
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
#define SUB 16                              /* samples between two modulation steps */

enum { W_SAW, W_SQUARE, W_TRI, W_SINE, W_NOISE };
enum { F_LP, F_BP, F_HP };
enum { L_TRI, L_SAW, L_SQUARE, L_SH, L_SINE };

typedef struct {
  int note;
  float vel, p1, p2, ps;                    /* oscillator 1, 2 and the sub's phases (turns) */
  uint32_t age;
  vd_env env, fenv;                         /* amp, filter */
  vd_svf f;
  vd_svf_c fc;
} voice;

typedef struct {
  voice v[VOICES];
  uint32_t age;
  int wave, wave2, ftype, lshape;
  float a, d, s, r, fa, fd, fs, fr;
  float cutoff, reso, env_amt, key_trk;
  float detune, pitch2, osc2, sub, noise_lvl, pw;
  float lrate, lpitch, lfilter, lpw;
  float level, bend;
  float lphase, lsh;                        /* the LFO */
  int env_dirty;
  vd_noise noise;
} synth;

static synth S[INSTANCES];

static void defaults(synth *s) {
  memset(s, 0, sizeof *s);
  for (int i = 0; i < VOICES; i++) s->v[i].note = -1;
  s->wave = W_SAW; s->wave2 = W_SAW; s->ftype = F_LP; s->lshape = L_TRI;
  s->a = 0.005f; s->d = 0.2f; s->s = 0.8f; s->r = 0.25f;
  s->fa = 0.005f; s->fd = 0.3f; s->fs = 0.0f; s->fr = 0.3f;
  s->cutoff = 6000.0f; s->reso = 0.7f; s->env_amt = 0.0f; s->key_trk = 0.5f;
  s->detune = 0.0f; s->pitch2 = 0.0f; s->osc2 = 0.0f; s->sub = 0.0f; s->noise_lvl = 0.0f; s->pw = 0.5f;
  s->lrate = 5.0f; s->lpitch = 0.0f; s->lfilter = 0.0f; s->lpw = 0.0f;
  s->level = 0.3f;
  s->env_dirty = 1;
  s->noise.s = 0x2468ACE1u;
}

static void note_on(synth *s, int note, float vel) {
  voice *v = 0;
  float sr = pvf_audio_sample_rate();
  for (int i = 0; i < VOICES; i++) if (s->v[i].note == note) v = &s->v[i];
  if (!v) for (int i = 0; i < VOICES; i++) if (s->v[i].env.stage == 0) { v = &s->v[i]; break; }
  if (!v) { v = &s->v[0]; for (int i = 1; i < VOICES; i++) if (s->v[i].age < v->age) v = &s->v[i]; }
  if (v->env.stage == 0) {
    v->p1 = 0; v->p2 = 0.37f; v->ps = 0; v->f.ic1 = v->f.ic2 = 0;
    v->env.level = 0; v->fenv.level = 0;
  }
  v->note = note; v->vel = 0.3f + 0.7f * vel; v->age = ++s->age;
  vd_env_set(&v->env, s->a, s->d, s->s, s->r, sr);
  vd_env_set(&v->fenv, s->fa, s->fd, s->fs, s->fr, sr);
  vd_env_gate(&v->env, 1);
  vd_env_gate(&v->fenv, 1);
}

static void note_off(synth *s, int note) {
  for (int i = 0; i < VOICES; i++) {
    voice *v = &s->v[i];
    if (v->note == note && v->env.stage && v->env.stage != 3) { vd_env_gate(&v->env, 0); vd_env_gate(&v->fenv, 0); }
  }
}

static float clampf(float x, float a, float b) { return x < a ? a : (x > b ? b : x); }

static void cmd(int inst, int kind, int a, float x) {
  if (inst < 0 || inst >= INSTANCES) return;
  synth *s = &S[inst];
  switch (kind) {
  case PVF_CMD_NOTE_ON:  note_on(s, a, x); break;
  case PVF_CMD_NOTE_OFF: note_off(s, a); break;
  case PVF_CMD_BEND:     s->bend = x; break;
  case PVF_CMD_ALL_OFF:
    for (int i = 0; i < VOICES; i++) if (s->v[i].env.stage) { vd_env_gate(&s->v[i].env, 0); vd_env_gate(&s->v[i].fenv, 0); }
    break;
  case PVF_CMD_PARAM:
    switch (a) {
    case PVF_SYNTH_WAVE:       s->wave = (int)clampf(x, 0, 4); break;
    case PVF_SYNTH_ATTACK:     s->a = x; s->env_dirty = 1; break;
    case PVF_SYNTH_DECAY:      s->d = x; s->env_dirty = 1; break;
    case PVF_SYNTH_SUSTAIN:    s->s = x; s->env_dirty = 1; break;
    case PVF_SYNTH_RELEASE:    s->r = x; s->env_dirty = 1; break;
    case PVF_SYNTH_CUTOFF:     s->cutoff = x; break;
    case PVF_SYNTH_RESO:       s->reso = x; break;
    case PVF_SYNTH_DETUNE:     s->detune = x; break;
    case PVF_SYNTH_LEVEL:      s->level = x; break;
    case PVF_SYNTH_RESET:      defaults(s); break;
    case PVF_SYNTH_WAVE2:      s->wave2 = (int)clampf(x, 0, 4); break;
    case PVF_SYNTH_PITCH2:     s->pitch2 = x; break;
    case PVF_SYNTH_OSC2:       s->osc2 = clampf(x, 0, 1); break;
    case PVF_SYNTH_SUB:        s->sub = clampf(x, 0, 1); break;
    case PVF_SYNTH_NOISE:      s->noise_lvl = clampf(x, 0, 1); break;
    case PVF_SYNTH_PW:         s->pw = clampf(x, 0.05f, 0.95f); break;
    case PVF_SYNTH_FTYPE:      s->ftype = (int)clampf(x, 0, 2); break;
    case PVF_SYNTH_ENV_AMT:    s->env_amt = clampf(x, -1, 1); break;
    case PVF_SYNTH_KEY_TRK:    s->key_trk = clampf(x, 0, 1); break;
    case PVF_SYNTH_F_ATTACK:   s->fa = x; s->env_dirty = 1; break;
    case PVF_SYNTH_F_DECAY:    s->fd = x; s->env_dirty = 1; break;
    case PVF_SYNTH_F_SUSTAIN:  s->fs = x; s->env_dirty = 1; break;
    case PVF_SYNTH_F_RELEASE:  s->fr = x; s->env_dirty = 1; break;
    case PVF_SYNTH_LFO_RATE:   s->lrate = clampf(x, 0.01f, 50); break;
    case PVF_SYNTH_LFO_SHAPE:  s->lshape = (int)clampf(x, 0, 4); break;
    case PVF_SYNTH_LFO_PITCH:  s->lpitch = x; break;
    case PVF_SYNTH_LFO_FILTER: s->lfilter = x; break;
    case PVF_SYNTH_LFO_PW:     s->lpw = clampf(x, 0, 0.45f); break;
    }
    break;
  }
}

static inline float wrap1(float p) { return p >= 1.0f ? p - 1.0f : (p < 0.0f ? p + 1.0f : p); }

/* band-limited pulse, width w (0..1), without its DC */
static inline float pulse(float p, float dt, float w) {
  float v = p < w ? 1.0f : -1.0f;
  v += vd_blep(p, dt) - vd_blep(wrap1(p + 1.0f - w), dt);
  return v - (2.0f * w - 1.0f);
}

static inline float osc(synth *s, int wave, float p, float dt, float w) {
  switch (wave) {
  case W_SQUARE: return pulse(p, dt, w);
  case W_TRI:    return 4.0f * (p < 0.5f ? p : 1.0f - p) - 1.0f;
  case W_SINE:   return vd_sin(p);
  case W_NOISE:  return vd_noise_next(&s->noise);
  default:       return vd_saw(p, dt);
  }
}

/* the LFO, -1..1, one step of SUB samples */
static float lfo_step(synth *s, float sr) {
  float p = s->lphase + s->lrate * SUB / sr;
  if (p >= 1.0f) { p -= (float)(int)p; s->lsh = vd_noise_next(&s->noise); }
  s->lphase = p;
  switch (s->lshape) {
  case L_SAW:    return 1.0f - 2.0f * p;
  case L_SQUARE: return p < 0.5f ? 1.0f : -1.0f;
  case L_SH:     return s->lsh;
  case L_SINE:   return vd_sin(p);
  default:       return 4.0f * (p < 0.5f ? p : 1.0f - p) - 1.0f;
  }
}

static void process(int inst, const float *const *il, const float *const *ir, int nin, float *ol, float *orr, int n) {
  (void)il; (void)ir; (void)nin;
  synth *s = &S[inst];
  float sr = pvf_audio_sample_rate();
  if (s->env_dirty) {                      /* new times for the voices that sound (their stage and level stay) */
    for (int i = 0; i < VOICES; i++) {
      vd_env *e = &s->v[i].env, *f = &s->v[i].fenv;
      float l1 = e->level, l2 = f->level; int s1 = e->stage, s2 = f->stage;
      vd_env_set(e, s->a, s->d, s->s, s->r, sr);
      vd_env_set(f, s->fa, s->fd, s->fs, s->fr, sr);
      e->level = l1; e->stage = s1; f->level = l2; f->stage = s2;
    }
    s->env_dirty = 0;
  }
  memset(ol, 0, sizeof(float) * n);
  float q = s->reso < 0.5f ? 0.5f : s->reso;
  float g1 = 1.0f - s->osc2, g2 = s->osc2;  /* oscillator 1 / 2 balance, then sub and noise on top */
  float sum = g1 + g2 + s->sub + s->noise_lvl, norm = sum > 1.0f ? 1.0f / sum : 1.0f;
  float gs = s->sub * norm, gn = s->noise_lvl * norm;
  g1 *= norm; g2 *= norm;
  float maxc = sr * 0.45f;

  for (int o = 0; o < n; o += SUB) {
    int m = n - o < SUB ? n - o : SUB;
    float lfo = lfo_step(s, sr);
    float pmod = s->bend + lfo * s->lpitch / 100.0f;                 /* semitones */
    float w = clampf(s->pw + lfo * s->lpw, 0.05f, 0.95f);
    float r1 = vd_exp2(pmod / 12.0f), r2 = r1 * vd_exp2((s->pitch2 + s->detune / 100.0f) / 12.0f);
    for (int k = 0; k < VOICES; k++) {
      voice *v = &s->v[k];
      if (v->env.stage == 0) continue;
      float base = vd_mtof((float)v->note);
      float dt = base * r1 / sr, dt2 = base * r2 / sr, dts = dt * 0.5f;
      if (dt > 0.49f) dt = 0.49f;
      if (dt2 > 0.49f) dt2 = 0.49f;
      /* the cutoff in octaves: the filter envelope (up to 6), the key (from C4) and the LFO */
      float oct = s->env_amt * v->fenv.level * 6.0f + s->key_trk * ((float)v->note - 60.0f) / 12.0f + lfo * s->lfilter;
      float c = clampf(s->cutoff * vd_exp2(clampf(oct, -10.0f, 10.0f)), 20.0f, maxc);
      vd_svf_set(&v->fc, c, q, sr);
      for (int i = 0; i < m; i++) {
        float e = vd_env_next(&v->env);
        vd_env_next(&v->fenv);
        float x = g1 * osc(s, s->wave, v->p1, dt, w);
        if (g2 > 0) x += g2 * osc(s, s->wave2, v->p2, dt2, w);
        if (gs > 0) x += gs * (v->ps < 0.5f ? 1.0f : -1.0f);
        if (gn > 0) x += gn * vd_noise_next(&s->noise);
        v->p1 += dt; if (v->p1 >= 1.0f) v->p1 -= 1.0f;
        v->p2 += dt2; if (v->p2 >= 1.0f) v->p2 -= 1.0f;
        v->ps += dts; if (v->ps >= 1.0f) v->ps -= 1.0f;
        vd_svf_out fo = vd_svf_tick(&v->f, &v->fc, x);
        float y = s->ftype == F_HP ? fo.hp : (s->ftype == F_BP ? fo.bp : fo.lp);
        ol[o + i] += y * e * v->vel;
      }
      if (v->env.stage == 0) v->note = -1;
      if (v->f.ic1 > -1e-20f && v->f.ic1 < 1e-20f) v->f.ic1 = 0;   /* no denormals */
      if (v->f.ic2 > -1e-20f && v->f.ic2 < 1e-20f) v->f.ic2 = 0;
    }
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
