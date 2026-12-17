/* SPDX-License-Identifier: MIT - Copyright (c) 2026 youchan. picoruby-vibe-fm: minimal freestanding libc for wasm32 (port/vibe/libc_min.c). */
#ifndef PVF_ASSERT_H
#define PVF_ASSERT_H
#ifdef NDEBUG
#define assert(e) ((void)0)
#else
void pvf_assert_fail(const char *expr, const char *file, int line);
#define assert(e) ((e) ? (void)0 : pvf_assert_fail(#e, __FILE__, __LINE__))
#endif
#define static_assert _Static_assert
#endif
