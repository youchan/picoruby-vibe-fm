/* SPDX-License-Identifier: MIT - Copyright (c) 2026 youchan. picoruby-vibe-fm: minimal freestanding libc for wasm32 (port/vibe/libc_min.c). */
#ifndef PVF_STDIO_H
#define PVF_STDIO_H
#include <stddef.h>
#include <stdarg.h>
#define EOF (-1)
typedef struct pvf_FILE FILE;
#define stdin  ((FILE *)0)
#define stdout ((FILE *)1)
#define stderr ((FILE *)2)
int snprintf(char *s, size_t n, const char *fmt, ...);
int vsnprintf(char *s, size_t n, const char *fmt, va_list ap);
int sprintf(char *s, const char *fmt, ...);
int printf(const char *fmt, ...);
int fprintf(FILE *f, const char *fmt, ...);
int puts(const char *s);
int putchar(int c);
int fflush(FILE *f);
#endif
