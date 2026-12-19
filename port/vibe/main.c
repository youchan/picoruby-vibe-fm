/* SPDX-License-Identifier: MIT - Copyright (c) 2026 youchan. picoruby-vibe-fm. */
/*
 * PicoRuby (the mruby/c VM) as a VIBE FM firmware.
 *
 * Flows: vibe_on_audio runs in its own thread (VIBE_PARALLEL_AUDIO). The VM lives in the event/draw flow
 * only: it is created in vibe_on_init and run from vibe_on_draw, and nothing the VM touches is read by
 * vibe_on_audio. What Ruby prints (mrbc_hal_write, port/vibe/hal.c) goes to a small text console drawn
 * on the screen.
 *
 * The VM runs in slices (port/vibe/sched.c) from vibe_on_event and vibe_on_draw, so it keeps going when the
 * host never draws (the plugin with its window closed) and the control flow always returns promptly.
 */
#include "vibe.h"
#include "vibe_gfx.h"
#include "vibe_dsp.h"
#include "mrubyc.h"
#include "console.h"
#include "sched.h"
#include "pvf_vibe.h"
#include "pvf_audio.h"
#include "pvf_vocoder.h"
#include "pvf_psg.h"
#include "pvf_synth.h"
#include "pvf_mixer.h"

VIBE_PARALLEL_AUDIO

#ifndef PVF_HEAP_SIZE
#define PVF_HEAP_SIZE (4 * 1024 * 1024)   /* of the 64 MB a Vibe may use */
#endif

extern const uint8_t main_rb[];        /* app/main.rb, compiled by mrbc -Bmain_rb (scripts/build.sh) */
extern const uint8_t pvf_mrblib_psg[];
void mrbc_psg_init(mrbc_vm *vm);       /* picoruby-psg's mruby/c binding */

static uint8_t vm_heap[PVF_HEAP_SIZE] __attribute__((aligned(8)));
static int vm_state = PVF_SCHED_READY;
static float sr = 48000.0f;
static unsigned draws;

#define PVF_SLICE_OPS 20000            /* per control-flow call: at most this many opcodes ... */
#define PVF_SLICE_MS 2.0f              /* ... or this much audio-timeline time */
#define PVF_BOOT_SLICES 25             /* in vibe_on_init: at most 25 x 20000 opcodes */

void vibe_on_init(float sample_rate) {
  sr = sample_rate;
  mrbc_init(vm_heap, sizeof vm_heap);
  pvf_audio_init(sample_rate);          /* the audio graph; the node types register themselves below */
  pvf_vibe_init(sample_rate);           /* require "vibe" (and the "input" node type) */
  pvf_synth_init();                     /* require "synth" */
  pvf_vocoder_init(sample_rate);        /* require "vocoder" */
  pvf_vocoder_rb_init();
  pvf_psg_init(sample_rate);            /* require "psg" */
  pvf_psg_register();
  mrbc_psg_init(0);
  mrbc_run_mrblib(pvf_mrblib_psg);
  pvf_mixer_init();                     /* require "mixer" */
  if (mrbc_create_task(main_rb, 0) == NULL) {
    pvf_console_puts("PicoRuby: could not create the main task\n");
    vm_state = PVF_SCHED_DONE;
  }
  pvf_sched_init(sample_rate);
  /* Boot: run the app until it waits (Vibe.run) or ends, so what it declares (Vibe.param) is known in init. */
  for (int i = 0; i < PVF_BOOT_SLICES && vm_state == PVF_SCHED_READY; i++)
    vm_state = pvf_run_slice(PVF_SLICE_OPS, 1e9f);
  pvf_vibe_boot_done();
  vibe_log("picoruby-vibe-fm started");
}

static void run_vm(void) {
  if (vm_state != PVF_SCHED_DONE) vm_state = pvf_run_slice(PVF_SLICE_OPS, PVF_SLICE_MS);
  pvf_audio_poll();                     /* a graph change the audio flow has not taken yet */
  pvf_router_poll();                    /* note-offs that are due (MIDI::Device#trigger) */
}

void vibe_on_event(const vibe_event *e) {
  pvf_router_event(e);                                             /* notes routed in C (MIDI.route) */
  if (!pvf_vibe_home_event(e) && !pvf_vibe_focus_event(e)) pvf_vibe_event(e);   /* HOME (and RETURN while it is open): the overview */
  if (vm_state == PVF_SCHED_WAITING) vm_state = pvf_sched_state();   /* the event may have woken the app */
  run_vm();
}

/* The audio flow: the graph Ruby built (Vibe::Audio.output), IN 1 / IN 2 as its inputs. */
void vibe_on_audio(const float *in, float *l, float *r, int n) {
  pvf_vibe_cv_audio();
  pvf_audio_process(in, vibe_input(1), l, r, n);
}

void vibe_on_draw(uint16_t *fb) {
  (void)fb;
  pvf_vibe_frame();
  if (vm_state == PVF_SCHED_WAITING) vm_state = pvf_sched_state();
  run_vm();
  if (pvf_vibe_home_draw()) return;
  int drawn = pvf_vibe_draw(fb);
  if (drawn == 1) return;
  if (drawn == 0) vg_clear(0x0B1220);
  vg_text("PicoRuby", 12, 8, VG_MED, 0xCC342D, VG_LEFT);
  {                                    /* status: the timeline, the VM's state, a draw counter (the UI is alive) */
    static const char *const st[] = { "done", "waiting", "running" };
    char buf[64], num[16];
    int n = 0;
    const char *parts[] = { vg_ftoa((float)vibe_frames() / sr, 1, num), " s  ", st[vm_state], "  #" };
    for (int i = 0; i < 4; i++) for (const char *p = parts[i]; *p && n < 40; p++) buf[n++] = *p;
    for (const char *p = vg_itoa((int)(++draws & 0xFFFFF), num); *p && n < 60; p++) buf[n++] = *p;
    buf[n] = 0;
    vg_text(buf, 468, 10, VG_SMALL, 0x8A93A6, VG_RIGHT);
  }
  pvf_console_draw(12, 36);
}
