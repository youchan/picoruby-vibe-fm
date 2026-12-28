# VIBE Box Challenge – submission notes

Rules: https://thefirmwarehub.com/lab/rules/ – submissions close 2026-12-27 23:59 CET (2026-12-28 07:59 JST).
Form: https://thefirmwarehub.com/submit/?device=vibe

## Form

| Field | Value |
|---|---|
| Device | VIBE FM (native Vibe) |
| Source | Open source |
| Repository | https://github.com/youchan/picoruby-vibe-fm |
| Name of the firmware | PicoRuby VIBE FM |
| Your name | youchan |
| Challenge | tick the VIBE Box Challenge box |

One line:

> Program a VIBE FM in Ruby: PicoRuby runs inside the Vibe, with a vocoder and a virtual-analog synth as its demo.

Anything Sven should know:

> A port of PicoRuby (the mruby/c VM, MIT) to VIBE FM, derived from my picoruby-fm1; credits are in NOTICE.
> VIBE features the FM-1 does not have: audio inputs (IN 1 is the vocoder's voice, IN 2 an external carrier), the
> 480x320 screen, pads, the four knobs, and a 4 MB heap for the Ruby VM. CV/Gate and the DAW's transport are available
> to Ruby programs. Tip: it starts as a synth; press F1 and turn on the audio input for the vocoder.
> Built with SDK Zig 0.13.0; vibe-check: PASSED. Not tested on VIBE hardware.

## The hub's card

`fmhub.json` in the repository's root (text, kinds, `docs/card.png`). The hub documents it for the FM-1 and SMK-37 and
names no device id for a Vibe, so `devices` is left out; the device is chosen in the form.

After the form is sent, the hub mails a confirmation link and a code. The code goes into `fmhub.json` on `main` as
`"verify": "hub-xxxxxxxx"`.

## Release

Tag `v1.0` (`v1.0.1`: the mixer restore fix), with `picoruby-vibe-fm.wasm`, `picoruby-vibe-fm.zip` (wasm + json + png) and a screenshot, built by
`sh scripts/build.sh`.

## Checked

- `vibe-check`: PASSED (stage 1).
- Web Player: played, and the vocoder confirmed by ear (2026-12-21).
- VIBE FM VST: not yet. The rules ask for the Playground *and* the plugin.
- Hardware: not tested.

Screenshots come from wasmtest: `test/audio/modes.json` and `test/audio/shots.json`.
