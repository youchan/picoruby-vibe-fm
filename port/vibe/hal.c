/* SPDX-License-Identifier: MIT - Copyright (c) 2026 youchan. picoruby-vibe-fm. */
/* mruby/c HAL for VIBE FM (see hal.h) and the on-screen console. */
#include "vibe.h"
#include "vibe_gfx.h"
#include "hal.h"
#include "console.h"

#define CON_COLS 64
#define CON_ROWS 16

static char con[CON_ROWS][CON_COLS + 1];
static int con_row, con_col, con_used = 1;

static void con_newline(void) {
  con_row = (con_row + 1) % CON_ROWS;
  con_col = 0;
  con[con_row][0] = 0;
  if (con_used < CON_ROWS) con_used++;
}

void pvf_console_write(const char *s, int n) {
  for (int i = 0; i < n; i++) {
    char c = s[i];
    if (c == '\n') { con_newline(); continue; }
    if (c == '\r') continue;
    if (con_col >= CON_COLS) con_newline();
    con[con_row][con_col++] = c;
    con[con_row][con_col] = 0;
  }
}

void pvf_console_puts(const char *s) {
  int n = 0;
  while (s[n]) n++;
  pvf_console_write(s, n);
}

void pvf_console_draw(int x, int y) {
  int h = vg_font_height(VG_SMALL) + 2;
  for (int i = 0; i < con_used; i++) {
    int r = (con_row - con_used + 1 + i + CON_ROWS) % CON_ROWS;
    vg_text(con[r], x, y + i * h, VG_SMALL, 0xE6EAF2, VG_LEFT);
  }
}

int mrbc_hal_write(int fd, const void *buf, int nbytes) {
  (void)fd;
  pvf_console_write((const char *)buf, nbytes);
  return nbytes;
}

int mrbc_hal_flush(int fd) { (void)fd; return 0; }

void mrbc_hal_abort(const char *s) {
  if (s) { vibe_log(s); pvf_console_puts(s); }
  __builtin_trap();
}

/* Called by the scheduler when no task is ready. Milestone 1: advance the VM's clock by one tick
 * (a sleeping task wakes up early in wall-clock terms); a frame-paced scheduler replaces this later. */
void pvf_hal_idle(void) { mrbc_tick(); }
