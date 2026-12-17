/* SPDX-License-Identifier: MIT - Copyright (c) 2026 youchan. picoruby-vibe-fm. */
/* A text console on the VIBE screen: the last lines Ruby printed. Event/draw flow only. */
#ifndef PVF_CONSOLE_H
#define PVF_CONSOLE_H
void pvf_console_write(const char *s, int n);
void pvf_console_puts(const char *s);
void pvf_console_draw(int x, int y);
#endif
