/* SPDX-License-Identifier: MIT - Copyright (c) 2026 youchan. picoruby-vibe-fm. */
/*
 * A frame-driven scheduler for mruby/c on VIBE FM.
 *
 * mruby/c's own mrbc_run() loops until every task has ended, which a VIBE firmware can't do: the control flow
 * (vibe_on_event / vibe_on_draw) must return promptly. So this file compiles mruby/c's rrt0.c itself (to reach
 * its task queues) and adds pvf_run_slice(): run the ready tasks round-robin, one opcode per mrbc_vm_run call
 * (flag_preemption set before each, so even `loop {}` returns), until an opcode budget or a time budget is
 * spent. Time is the audio timeline: the VM's 1 ms tick follows vibe_frames() at the host's sample rate, so
 * sleep / sleep_ms are right in real time. Control flow only; nothing here is touched by vibe_on_audio.
 */
#include "rrt0.c"                     /* mruby/c's scheduler, compiled here (scripts/build.sh leaves it out) */

#include "vibe.h"
#include "sched.h"

#define PVF_OPS_PER_TASK 256          /* round-robin quantum */
#define PVF_FRAME_CHECK 512           /* ops between looks at the clock */
#define PVF_MAX_CATCHUP_TICKS 1000    /* more than 1 s behind: drop the rest */

static float pvf_sr = 48000.0f;
static uint64_t pvf_frames0;          /* vibe_frames() at the last tick */
static double pvf_frac_ms;            /* ms not yet turned into ticks */

void pvf_sched_init(float sample_rate) {
  pvf_sr = sample_rate > 0 ? sample_rate : 48000.0f;
  pvf_frames0 = vibe_frames();
  pvf_frac_ms = 0;
}

static void advance_clock(void) {
  uint64_t now = vibe_frames();
  if (now == pvf_frames0) return;
  pvf_frac_ms += (double)(now - pvf_frames0) * 1000.0 / pvf_sr;
  pvf_frames0 = now;
  int n = (int)pvf_frac_ms;
  pvf_frac_ms -= n;
  if (n > PVF_MAX_CATCHUP_TICKS) n = PVF_MAX_CATCHUP_TICKS;
  while (n-- > 0) mrbc_tick();
}

int pvf_run_slice(uint32_t max_ops, float max_ms) {
  uint32_t ops = 0, next_check = PVF_FRAME_CHECK;
  uint64_t start = vibe_frames();
  uint64_t max_frames = (uint64_t)(max_ms * 0.001f * pvf_sr);
  if (max_frames < 1) max_frames = 1;

  advance_clock();
  while (ops < max_ops) {
#if defined(MRBC_TASK_SCHEDULER_HOOK)
    if (scheduler_hook_) scheduler_hook_(scheduler_hook_ud_);
#endif
    mrbc_tcb *tcb = q_ready_;
    if (tcb == NULL) break;                      /* everything sleeps or waits: until the next call */

    tcb->state = TASKSTATE_RUNNING;
    tcb->timeslice = MRBC_TIMESLICE_TICK_COUNT;
    int ret = 0;
    for (int i = 0; i < PVF_OPS_PER_TASK; i++) {
      tcb->vm.flag_preemption = 1;               /* return after this one opcode */
      ret = mrbc_vm_run(&tcb->vm);
      ops++;
      if (ret != 0 || tcb->state != TASKSTATE_RUNNING) break;
    }
    tcb->vm.flag_preemption = 0;

    if (ret != 0) { terminate_task(tcb); continue; }
    if (tcb->state == TASKSTATE_RUNNING) {       /* quantum used up: to the back of the ready queue */
      tcb->state = TASKSTATE_READY;
      mrbc_task_q_delete(tcb);
      mrbc_task_q_insert(tcb);
    }
    if (ops >= next_check) {
      next_check = ops + PVF_FRAME_CHECK;
      if (vibe_frames() - start >= max_frames) break;
      advance_clock();
    }
  }
  return pvf_sched_state();
}

int pvf_sched_state(void) {
  if (q_ready_) return PVF_SCHED_READY;
  if (q_waiting_ || q_suspended_) return PVF_SCHED_WAITING;
  return PVF_SCHED_DONE;
}
