# VIBE Box Challenge – submission notes (draft)

Rules: https://thefirmwarehub.com/lab/rules/ – deadline 2026-12-27 23:59 CET.

## Name (≤ 40 characters)

**PicoRuby VIBE FM** (16 characters) – chosen. The same as the repository's name, so it says it is a port; the
vocoder is told by the description. (`app/firmware.json` "name", the README title and HOME's default title match.)

## One line

A Ruby-programmable vocoder: PicoRuby runs inside the Vibe, your voice on IN 1 shapes the synth you play.

日本語: Ruby で書ける VIBE FM のボコーダー。PicoRuby が Vibe の中で動き、IN 1 の声が鍵盤のシンセを変える。

## VIBE features used

- Audio input (IN 1 as the vocoder's modulator; `VIBE_REQ_AUDIO_INPUT`)
- 480 x 320 screen (16-band spectrum, values, status)
- Four knobs (formant, release, dry/wet, bands; knob rings via `vibe_led_ring`)
- Pads (carrier select, freeze; pad LEDs)
- DAW parameters (`formant`, `release`, `dry_wet`, `bands`)
- HOME controls (`vg_controls`, declared from Ruby)
- Notes from keys, MIDI and the DAW (`vibe_notes`)
- Two flows (`VIBE_PARALLEL_AUDIO`)

## Screenshots (wasmtest, 480 x 320)

- `docs/img/vocoder.png` – a synthetic "a" on IN 1, C major chord: the 16-band spectrum
- `docs/img/synth-mode.png` – no input: "NO INPUT: synth mode"
- `docs/img/home.png` – the HOME overview
- `docs/img/icon.png` – the icon (960 x 540)

## Package

`sh scripts/build.sh` → `build/picoruby-vibe-fm.zip` (wasm + json + png). vibe-check: PASSED (stage 1).

## Still to do before submitting

- Play it on the hardware or in VIBE FM VST and listen (so far: wasmtest + vibe-check only).
- A short demo video / audio clip.
- Publish the repository (not created on GitHub yet) and fill in the URL.
