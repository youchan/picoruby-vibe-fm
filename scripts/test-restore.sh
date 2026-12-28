#!/bin/sh
# SPDX-License-Identifier: MIT - Copyright (c) 2026 youchan. picoruby-vibe-fm.
# A DAW restoring a project: every parameter of app/main.rb is sent at the start, then a note is played.
# SYNTH's restored pan is hard left, so the right channel must stay silent.
#   sh scripts/test-restore.sh [firmware.wasm]   ->  build/test-restore/audio.wav, and OK or FAILED
set -e
cd "$(dirname "$0")/.."
OUT=build/test-restore; mkdir -p "$OUT"
WASM="${1:-build/picoruby-vibe-fm.wasm}"
[ -f "$WASM" ] || sh scripts/build.sh
node vendor/vibe-fm-sdk/tools/wasmtest.mjs "$WASM" test/audio/restore.json "$OUT" > "$OUT/result.json"
node - "$OUT" <<'JS'
const fs = require('fs'), dir = process.argv[2];
const errors = JSON.parse(fs.readFileSync(`${dir}/result.json`, 'utf8')).logs.filter((l) => /Error/.test(l));
const wav = fs.readFileSync(`${dir}/audio.wav`), at = wav.indexOf('data') + 8, bits = wav.readUInt16LE(34);
if (bits !== 16) throw new Error(`audio.wav: ${bits} bits, 16 expected`);
const peak = [0, 0];
for (let i = at; i + 3 < wav.length; i += 4) for (const c of [0, 1]) peak[c] = Math.max(peak[c], Math.abs(wav.readInt16LE(i + c * 2)) / 32768);
const ok = !errors.length && peak[0] > 0.01 && peak[1] < 0.001;
console.log(`${ok ? 'OK' : 'FAILED'}: peak left ${peak[0].toFixed(4)}, right ${peak[1].toFixed(4)}`, ...errors);
process.exit(ok ? 0 : 1);
JS
