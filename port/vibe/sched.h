/* SPDX-License-Identifier: MIT - Copyright (c) 2026 youchan. picoruby-vibe-fm. */
#ifndef PVF_SCHED_H
#define PVF_SCHED_H
#include <stdint.h>
enum { PVF_SCHED_DONE, PVF_SCHED_WAITING, PVF_SCHED_READY };
void pvf_sched_init(float sample_rate);
/* Runs the VM for at most max_ops opcodes or max_ms of audio-timeline time; returns pvf_sched_state(). */
int pvf_run_slice(uint32_t max_ops, float max_ms);
int pvf_sched_state(void);
#endif
