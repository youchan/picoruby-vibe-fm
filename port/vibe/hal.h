/* SPDX-License-Identifier: MIT - Copyright (c) 2026 youchan. picoruby-vibe-fm. */
/* mruby/c HAL for VIBE FM (wasm32-freestanding). No interrupts and no blocking: time comes from the
 * audio timeline (vibe_frames), and the VM is run in slices from vibe_on_draw (port/vibe/main.c). */
#ifndef MRBC_SRC_HAL_H_
#define MRBC_SRC_HAL_H_

#ifndef MRBC_TICK_UNIT
#define MRBC_TICK_UNIT 1
#endif
#ifndef MRBC_TIMESLICE_TICK_COUNT
#define MRBC_TIMESLICE_TICK_COUNT 10
#endif

#ifdef __cplusplus
extern "C" {
#endif

void mrbc_tick(void);
void pvf_hal_idle(void);

#define mrbc_hal_init()        ((void)0)
#define mrbc_hal_enable_irq()  ((void)0)
#define mrbc_hal_disable_irq() ((void)0)
#define mrbc_hal_idle_cpu()    pvf_hal_idle()

int mrbc_hal_write(int fd, const void *buf, int nbytes);
int mrbc_hal_flush(int fd);
void mrbc_hal_abort(const char *s);

#ifdef __cplusplus
}
#endif
#endif
