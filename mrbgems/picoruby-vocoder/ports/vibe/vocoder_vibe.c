/* SPDX-License-Identifier: MIT - Copyright (c) 2026 youchan. picoruby-vibe-fm. */
/*
 * The vocoder as a node of the audio graph (picoruby-vibe's Vibe::Audio): input 0 = the modulator (a voice:
 * Vibe::Input[1]), input 1 = the carrier (a Synth, PSG::Source, Vibe::Input[2] with an external synth, a Mixer of
 * several). Up to 2 of them.
 *
 * The fallback (synth mode, off unless Vocoder#fallback = true): when the host gives no audio input at all (the input switched off – a browser before
 * "Audio input", a plugin without a sidechain) for 2 s, the carrier itself fades in through a 2.8 kHz low-pass, so the
 * keys still sound. While an input is there the carrier is never heard directly – a real vocoder's behaviour: only
 * the vocoded sound (and the voice's highs, hf) come out, silence between words stays silence.
 *
 * Commands (parameters) come at the start of a block (pvf_audio.h). Band levels and the synth-mode flag go back to
 * the control flow as 32-bit values only the audio flow writes.
 */
#include <stdint.h>
#include <string.h>
#include "vibe.h"
#include "vibe_dsp.h"
#include "vocoder.h"
#include "pvf_audio.h"
#include "pvf_vocoder.h"

#define INSTANCES 2
#define FB_GRACE_S 2.0f                   /* input gone this long: synth mode */

typedef struct {
  vocoder_t vc;
  vocoder_params_t vp;
  float level, in_pow, fb_amt;
  int fallback;
  uint32_t quiet;
  vd_svf fb_svf;
  vd_svf_c fb_c;
  float pow_coef, fb_coef;
} voc;

static voc V[INSTANCES];
static volatile int32_t lv[INSTANCES][VOCODER_MAX_BANDS];   /* audio writes: band envelopes, Q15 */
static volatile int32_t lv_bands[INSTANCES];
static volatile int32_t synth_mode[INSTANCES];

static void setup(voc *v, float sr) {
  vocoder_init(&v->vc, sr, 16);
  vocoder_params_default(&v->vp);
  vocoder_set_params(&v->vc, &v->vp);
  v->level = 2.0f; v->fallback = 0; v->in_pow = 0; v->fb_amt = 0;   /* fallback: opt-in (Vocoder#fallback = true) */
  v->quiet = (uint32_t)(FB_GRACE_S * sr); /* no input yet: synth mode from the start */
  v->pow_coef = 1.0f - vd_coef(0.05f, sr);
  v->fb_coef = 1.0f - vd_coef(0.08f, sr);
  vd_svf_set(&v->fb_c, 2800.0f, 0.7f, sr);
  memset(&v->fb_svf, 0, sizeof v->fb_svf);
}

static void cmd(int inst, int kind, int a, float x) {
  if (inst < 0 || inst >= INSTANCES || kind != PVF_CMD_PARAM) return;
  voc *v = &V[inst];
  switch (a) {
  case PVF_VP_DRY_WET:  v->vp.dry_wet = x; break;
  case PVF_VP_ATTACK:   v->vp.attack_ms = x; break;
  case PVF_VP_RELEASE:  v->vp.release_ms = x; break;
  case PVF_VP_HF:       v->vp.hf_passthrough = x; break;
  case PVF_VP_FORMANT:  v->vp.formant_shift = x; break;
  case PVF_VP_FREEZE:   v->vp.freeze = x != 0; break;
  case PVF_VP_LEVEL:    v->level = x; return;
  case PVF_VP_FALLBACK: v->fallback = x != 0; return;
  case PVF_VP_BANDS:
    vocoder_init(&v->vc, pvf_audio_sample_rate(), (int)x);   /* resets the params to their defaults ... */
    lv_bands[inst] = v->vc.num_bands;
    break;                                                  /* ... so they are applied again below */
  default: return;
  }
  vocoder_set_params(&v->vc, &v->vp);
}

static inline int32_t q15(float x) {
  if (x > 0.9999f) x = 0.9999f;
  if (x < -0.9999f) x = -0.9999f;
  return (int32_t)(x * 32767.0f);
}

static void process(int inst, const float *const *il, const float *const *ir, int nin, float *ol, float *orr, int n) {
  (void)ir;
  voc *v = &V[inst];
  const float *mod = nin > 0 ? il[0] : NULL, *car = nin > 1 ? il[1] : NULL;
  uint32_t quiet_limit = (uint32_t)(FB_GRACE_S * pvf_audio_sample_rate());
  int input = pvf_audio_input_on(0) || pvf_audio_input_on(1);
  for (int i = 0; i < n; i++) {
    float m = mod ? mod[i] : 0.0f, c = car ? car[i] : 0.0f;
    v->in_pow += (m * m - v->in_pow) * v->pow_coef;
    if (input) v->quiet = 0; else if (v->quiet < quiet_limit) v->quiet++;
    float target = v->fallback && v->quiet >= quiet_limit ? 1.0f : 0.0f;
    v->fb_amt += (target - v->fb_amt) * v->fb_coef;
    int32_t y = vocoder_process_sample(&v->vc, q15(m), q15(c));
    float o = (float)y * (1.0f / 32768.0f) * v->level * (1.0f - v->fb_amt);
    if (v->fb_amt > 1e-4f) o += vd_svf_tick(&v->fb_svf, &v->fb_c, c).lp * 1.5f * v->fb_amt;
    o = vd_tanh(o);
    ol[i] = orr[i] = o;
  }
  for (int b = 0; b < v->vc.num_bands; b++) lv[inst][b] = v->vc.bands[b].envelope;
  synth_mode[inst] = v->fb_amt > 0.5f;
  if (v->in_pow < 1e-20f) v->in_pow = 0;   /* no denormals */
}

static const pvf_node_type vocoder_type = { "vocoder", INSTANCES, cmd, process };

/* ---- the control flow ---- */

int pvf_vocoder_levels(int inst, float *out, int max) {
  if (inst < 0 || inst >= INSTANCES) return 0;
  int n = lv_bands[inst];
  if (n > max) n = max;
  for (int i = 0; i < n; i++) out[i] = (float)lv[inst][i] * (1.0f / VOCODER_Q15_ONE);
  return n;
}

int pvf_vocoder_synth_mode(int inst) { return inst >= 0 && inst < INSTANCES ? synth_mode[inst] : 0; }

void pvf_vocoder_init(float sample_rate) {
  for (int i = 0; i < INSTANCES; i++) { setup(&V[i], sample_rate); lv_bands[i] = V[i].vc.num_bands; synth_mode[i] = 0; }
  pvf_audio_register(&vocoder_type);
}
