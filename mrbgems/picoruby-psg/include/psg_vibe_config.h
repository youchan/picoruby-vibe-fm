/* SPDX-License-Identifier: MIT - Copyright (c) 2026 youchan. picoruby-vibe-fm. */
/* Force-included (-include) when scripts/build.sh compiles PicoRuby's PSG engine for VIBE FM: its ring's barrier
 * becomes a full memory fence, so the audio flow on another core sees a packet before the ring's head moves. */
#define PSG_COMPILER_BARRIER() __atomic_thread_fence(__ATOMIC_SEQ_CST)
