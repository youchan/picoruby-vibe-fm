/* SPDX-License-Identifier: MIT - Copyright (c) 2026 youchan. picoruby-vibe-fm. */
/*
 * PicoRuby (the mruby/c VM) as a VIBE FM firmware.
 *
 * Flows: vibe_on_audio runs in its own thread (VIBE_PARALLEL_AUDIO). The VM lives in the event/draw flow
 * only: it is created in vibe_on_init and run from vibe_on_draw, and nothing the VM touches is read by
 * vibe_on_audio. What Ruby prints (mrbc_hal_write, port/vibe/hal.c) goes to a small text console drawn
 * on the screen.
 *
 * Milestone 1: app/main.rb runs once to completion on the first frame.
 */
#include "vibe.h"
#include "vibe_gfx.h"
#include "mrubyc.h"
#include "console.h"

VIBE_PARALLEL_AUDIO

#ifndef PVF_HEAP_SIZE
#define PVF_HEAP_SIZE (512 * 1024)
#endif

extern const uint8_t main_rb[];        /* app/main.rb, compiled by mrbc -Bmain_rb (scripts/build.sh) */

static uint8_t vm_heap[PVF_HEAP_SIZE] __attribute__((aligned(8)));
static int vm_state;                   /* 0 not started, 1 running, 2 finished */

void vibe_on_init(float sample_rate) {
  (void)sample_rate;
  mrbc_init(vm_heap, sizeof vm_heap);
  if (mrbc_create_task(main_rb, 0) == NULL) {
    pvf_console_puts("PicoRuby: could not create the main task\n");
    vm_state = 2;
  }
  vibe_log("picoruby-vibe-fm started");
}

void vibe_on_event(const vibe_event *e) { (void)e; }

void vibe_on_audio(const float *in, float *l, float *r, int n) {
  (void)in;
  for (int i = 0; i < n; i++) l[i] = r[i] = 0.0f;
}

void vibe_on_draw(uint16_t *fb) {
  (void)fb;
  if (vm_state == 0) {
    vm_state = 1;
    mrbc_run();                        /* MRBC_SCHEDULER_EXIT: returns once every task has finished */
    vm_state = 2;
  }
  vg_clear(0x0B1220);
  vg_text("PicoRuby", 12, 8, VG_MED, 0xCC342D, VG_LEFT);
  pvf_console_draw(12, 36);
}
