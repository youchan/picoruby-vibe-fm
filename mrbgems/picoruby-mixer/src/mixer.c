/* SPDX-License-Identifier: MIT - Copyright (c) 2026 youchan. picoruby-vibe-fm. */
/*
 * require "mixer": a stereo mixer as a node of the audio graph – up to 8 channels (its inputs), each with level,
 * pan, mute and solo, a master level and a soft clip. Up to 4 mixers (one may be the vocoder's carrier bus).
 * Parameters come as commands at the start of a block; levels glide over ~10 ms so a change never clicks.
 * Channel meters go back to the control flow as 32-bit values only the audio flow writes.
 */
#include <stdint.h>
#include <string.h>
#include "vibe.h"
#include "vibe_dsp.h"
#include "mrubyc.h"
#include "pvf_audio.h"
#include "pvf_mixer.h"

#define INSTANCES 4
#define CH PVF_MAX_IN

typedef struct {
  float level[CH], pan[CH], gl[CH], gr[CH];   /* gl/gr: where the gains are now (gliding) */
  uint8_t mute[CH], solo[CH];
  float master, gm;
  int clip;
} mixer;

static mixer M[INSTANCES];
static volatile int32_t meter[INSTANCES][CH];   /* audio writes: peak per block, x 1e4 */
static float glide = 0.01f;

static void defaults(mixer *m) {
  memset(m, 0, sizeof *m);
  for (int c = 0; c < CH; c++) m->level[c] = 1.0f;
  m->master = 1.0f; m->gm = 1.0f; m->clip = 1;
}

static void cmd(int inst, int kind, int a, float x) {
  if (inst < 0 || inst >= INSTANCES || kind != PVF_CMD_PARAM) return;
  mixer *m = &M[inst];
  int ch = a & 15, what = a >> 4;
  if (what == PVF_MIX_MASTER) { m->master = x; return; }
  if (what == PVF_MIX_CLIP) { m->clip = x != 0; return; }
  if (ch >= CH) return;
  switch (what) {
  case PVF_MIX_LEVEL: m->level[ch] = x < 0 ? 0 : x; break;
  case PVF_MIX_PAN:   m->pan[ch] = x < -1 ? -1 : x > 1 ? 1 : x; break;
  case PVF_MIX_MUTE:  m->mute[ch] = x != 0; break;
  case PVF_MIX_SOLO:  m->solo[ch] = x != 0; break;
  }
}

static void process(int inst, const float *const *il, const float *const *ir, int nin, float *ol, float *orr, int n) {
  mixer *m = &M[inst];
  float k = 1.0f - vd_coef(glide, pvf_audio_sample_rate());
  int any_solo = 0;
  for (int c = 0; c < nin && c < CH; c++) if (m->solo[c] && il[c]) any_solo = 1;
  memset(ol, 0, sizeof(float) * n);
  memset(orr, 0, sizeof(float) * n);
  for (int c = 0; c < nin && c < CH; c++) {
    float on = (!il[c] || m->mute[c] || (any_solo && !m->solo[c])) ? 0.0f : m->level[c];
    float p = m->pan[c];                     /* linear pan, centre at unity both sides */
    float tl = on * (p > 0 ? 1.0f - p : 1.0f), tr = on * (p < 0 ? 1.0f + p : 1.0f);
    float gl = m->gl[c], gr = m->gr[c], peak = 0;
    if (!il[c]) { m->gl[c] = m->gr[c] = 0; meter[inst][c] = 0; continue; }
    for (int i = 0; i < n; i++) {
      gl += (tl - gl) * k; gr += (tr - gr) * k;
      float a = il[c][i], b = ir[c] ? ir[c][i] : a;
      ol[i] += a * gl; orr[i] += b * gr;
      float q = a < 0 ? -a : a;
      if (q > peak) peak = q;
    }
    m->gl[c] = gl; m->gr[c] = gr;
    meter[inst][c] = (int32_t)(peak * on * 10000.0f);
  }
  float gm = m->gm;
  for (int i = 0; i < n; i++) {
    gm += (m->master - gm) * k;
    float a = ol[i] * gm, b = orr[i] * gm;
    if (m->clip) { a = vd_tanh(a); b = vd_tanh(b); }
    ol[i] = a; orr[i] = b;
  }
  m->gm = gm;
}

static const pvf_node_type mixer_type = { "mixer", INSTANCES, cmd, process };

/* Mixer#_meter(node, channel) -> 0.0.. (the channel's peak in the last block, after its level) */
static void c_meter(mrbc_vm *vm, mrbc_value v[], int argc) {
  int inst = pvf_audio_node_inst(MRBC_ARG_I(1)), ch = MRBC_ARG_I(2);
  float x = (inst >= 0 && inst < INSTANCES && ch >= 0 && ch < CH) ? meter[inst][ch] / 10000.0f : 0.0f;
  SET_FLOAT_RETURN(x);
}

extern const uint8_t pvf_mrblib_mixer[];

void pvf_mixer_init(void) {
  for (int i = 0; i < INSTANCES; i++) defaults(&M[i]);
  pvf_audio_register(&mixer_type);
  mrbc_run_mrblib(pvf_mrblib_mixer);
  mrbc_class *k = mrbc_get_class_by_name("Mixer");
  mrbc_define_method(0, k, "_meter", c_meter);
}
