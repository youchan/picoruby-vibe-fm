#!/bin/sh
# SPDX-License-Identifier: MIT - Copyright (c) 2026 youchan. picoruby-vibe-fm.
# Plays app/main.rb's vocoder in wasmtest: a synthetic voice on IN 1 and a C major chord, 3 s.
#   sh scripts/test-vocoder.sh   ->  build/test-vocoder/audio.wav, vowel_a.png, vowel_i.png
set -e
cd "$(dirname "$0")/.."
OUT=build/test-vocoder; mkdir -p "$OUT"
[ -f build/picoruby-vibe-fm.wasm ] || sh scripts/build.sh
python3 test/audio/make_voice.py test/audio/voice.wav 48000 3 >/dev/null
node vendor/vibe-fm-sdk/tools/wasmtest.mjs build/picoruby-vibe-fm.wasm test/audio/vocoder.json "$OUT"
