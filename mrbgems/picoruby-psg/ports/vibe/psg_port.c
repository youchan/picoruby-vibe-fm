/* SPDX-License-Identifier: MIT - Copyright (c) 2026 youchan. picoruby-vibe-fm. */
/*
 * picoruby-psg's port on VIBE FM: PicoRuby's PSG engine (ports/common/psg.c, unchanged) rendered in vibe_on_audio,
 * as a sound of its own or as the vocoder's carrier (Vocoder.carrier = :psg).
 *
 *   - the engine runs at its own SAMPLE_RATE (22050 Hz); a fractional step takes it to the host's rate (any:
 *     44.1, 48, 96 kHz ...), with linear interpolation between its samples;
 *   - the 1 ms tick (queued packets, LFO) by the frames played: sample_rate frames are 1000 ticks;
 *   - its unsigned 12-bit output (silence 0, not mid-scale) through a DC blocker into -1..1, L and R mixed to mono.
 *
 * Two flows: Ruby (control flow) pushes packets into the engine's single-producer/single-consumer ring; the audio
 * flow pops them. scripts/build.sh compiles psg.c with PSG_COMPILER_BARRIER() as a full memory fence, so the
 * packet is visible before the head moves (README "Two flows", rule 2). PSG_enter_critical locks nothing – the
 * control flow never waits for the audio. What Ruby still writes directly (the *_direct calls, a reset) is a byte
 * at a time; at worst one sample hears half of it.
 */
#include <stdbool.h>
#include <stdint.h>
#include <stddef.h>
#include "psg.h"
#include "pvf_psg.h"

#define DC_POLE 0.9995f                 /* ~4 Hz at 48 kHz */

static volatile int32_t running;        /* control writes (start/stop), audio reads */
static float sr = 48000.0f, step;       /* PSG samples per output frame */
static float pos = 1.0f, prev_l, prev_r, cur_l, cur_r;
static uint32_t ms_acc;                 /* toward the next ms, in 1/1000 frames */
static volatile uint32_t g_tick_ms;     /* audio only */
static float dc_x, dc_y;

psg_cs_token_t PSG_enter_critical(void) { return 0; }
void PSG_exit_critical(psg_cs_token_t token) { (void)token; }

static void process_packets(void) {     /* as PicoRuby's ports: a packet's tick is its delay after the one before */
  psg_packet_t pkt;
  while (PSG_rb_peek(&pkt)) {
    if (0 < (int32_t)(pkt.tick - g_tick_ms)) return;
    g_tick_ms -= pkt.tick;
    PSG_rb_pop();
    PSG_process_packet(&pkt);
  }
  g_tick_ms = 0;
}

void pvf_psg_init(float sample_rate) {
  sr = sample_rate;
  step = (float)SAMPLE_RATE / sr;
}

int pvf_psg_render(float *out, int n) {
  if (!running) return 0;
  uint32_t srate = (uint32_t)sr;
  for (int i = 0; i < n; i++) {
    ms_acc += 1000;
    if (ms_acc >= srate) {
      ms_acc -= srate;
      g_tick_ms++;
      process_packets();
      PSG_tick_1ms();
    }
    pos += step;
    while (pos >= 1.0f) {               /* the engine's next sample */
      pos -= 1.0f;
      uint32_t s;
      PSG_render_block(&s, 1);
      prev_l = cur_l; prev_r = cur_r;
      cur_l = (float)(s >> 16) * (1.0f / 4096.0f);
      cur_r = (float)(s & 0xFFFFu) * (1.0f / 4096.0f);
    }
    float x = 0.5f * ((prev_l + (cur_l - prev_l) * pos) + (prev_r + (cur_r - prev_r) * pos));
    float y = x - dc_x + DC_POLE * dc_y;
    dc_x = x;
    dc_y = y;
    out[i] = y;
  }
  if (dc_y > -1e-20f && dc_y < 1e-20f) dc_y = 0;   /* no denormals */
  return 1;
}

static void drv_init(uint8_t p1, uint8_t p2) { (void)p1; (void)p2; }
static void drv_start(void) { running = 1; }
static void drv_stop(void) { running = 0; }
static void drv_write(uint16_t l, uint16_t r) { (void)l; (void)r; }

const psg_output_api_t psg_drv_board = {
  .init = drv_init, .start = drv_start, .stop = drv_stop, .write = drv_write, .write_buffer = NULL,
};

const char *PSG_board_error(void) { return NULL; }

void PSG_tick_start_core1(uint8_t p1, uint8_t p2) {
  if (psg_drv) { psg_drv->init(p1, p2); psg_drv->start(); }
}

void PSG_tick_stop_core1(void) {
  if (psg_drv) { psg_drv->stop(); psg_drv = NULL; }
}

/* ---- PSG as a node of the audio graph (picoruby-vibe's Vibe::Audio): PSG::Source ----
 * The engine is one, so one node. Notes routed to it (Vibe::MIDI.route, Node#note_on) take the three tone channels
 * in turn, written straight into the engine's registers here in the audio flow – the engine's consumer side, where
 * Ruby's packets are applied too. */
#include <string.h>
#include "vibe_dsp.h"
#include "pvf_audio.h"

extern psg_t psg;
static int ch_note[3] = { -1, -1, -1 };
static unsigned ch_next;
static int node_vol = 13;

static void ch_set(int ch, int note, float vel) {
  float f = vd_mtof((float)note);
  int period = (int)((float)CHIP_CLOCK / (16.0f * f) + 0.5f);
  if (period < 1) period = 1;
  if (period > 4095) period = 4095;
  PSG_write_reg((uint8_t)(ch * 2), (uint8_t)(period & 0xFF));
  PSG_write_reg((uint8_t)(ch * 2 + 1), (uint8_t)(period >> 8));
  int vol = (int)(node_vol * (0.5f + 0.5f * vel) + 0.5f);
  PSG_write_reg((uint8_t)(8 + ch), (uint8_t)(vol > 15 ? 15 : vol));
  PSG_write_reg(7, (uint8_t)(psg.r.mixer & ~(1u << ch)));   /* tone on */
  psg.mute_mask &= (uint8_t)~(1u << ch);
}

static void node_cmd(int inst, int kind, int a, float x) {
  (void)inst;
  switch (kind) {
  case PVF_CMD_NOTE_ON: {
    int ch = -1;
    for (int i = 0; i < 3; i++) if (ch_note[i] == a) ch = i;
    if (ch < 0) for (int i = 0; i < 3; i++) if (ch_note[i] < 0) { ch = i; break; }
    if (ch < 0) ch = (int)(ch_next++ % 3);
    ch_note[ch] = a;
    ch_set(ch, a, x);
    break;
  }
  case PVF_CMD_NOTE_OFF:
    for (int i = 0; i < 3; i++) if (ch_note[i] == a) { ch_note[i] = -1; PSG_write_reg((uint8_t)(8 + i), 0); }
    break;
  case PVF_CMD_ALL_OFF:
    for (int i = 0; i < 3; i++) { ch_note[i] = -1; PSG_write_reg((uint8_t)(8 + i), 0); }
    break;
  case PVF_CMD_PARAM:
    if (a == 0) node_vol = (int)x;           /* the routed notes' volume 0..15 */
    break;
  }
}

static void node_process(int inst, const float *const *il, const float *const *ir, int nin, float *ol, float *orr, int n) {
  (void)inst; (void)il; (void)ir; (void)nin;
  if (!pvf_psg_render(ol, n)) memset(ol, 0, sizeof(float) * n);
  memcpy(orr, ol, sizeof(float) * n);
}

static const pvf_node_type psg_node_type = { "psg", 1, node_cmd, node_process };

void pvf_psg_register(void) { pvf_audio_register(&psg_node_type); }
