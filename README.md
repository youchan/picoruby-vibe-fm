# PicoRuby VIBE FM

`picoruby-vibe-fm`: PicoRuby ported to VIBE FM, with a vocoder shipped as an mrbgem. Derived from picoruby-fm1.

PicoRuby を VIBE FM に移植し、ボコーダーを mrbgem として載せたもの。picoruby-fm1 から派生。

**Status:** work in progress. Builds, passes `vibe-check` (stage 1), runs in `wasmtest`; not yet played on the hardware.

![The vocoder: a vowel on IN 1 shapes a C major chord](docs/img/vocoder.png)

## What it is

One `.wasm` for VIBE FM (wasm32-freestanding, no libc, no heap, `VIBE_PARALLEL_AUDIO`) that contains the
mruby/c VM from [PicoRuby](https://github.com/picoruby/picoruby) and runs a Ruby program, `app/main.rb`. The Ruby
program gets the VIBE's keys, knobs, pads, display and DAW parameters (`require "vibe"`), a channel vocoder whose
modulator is the audio input (`require "vocoder"`), and PicoRuby's PSG chip-sound engine (`require "psg"`).

The demo app is a vocoder: sing or talk into IN 1 and play the keys.

## Playing the demo

| Control | What it does |
|---|---|
| Keys / MIDI / DAW notes | play the carrier (8 voices) |
| Encoder 1 | formant shift (0.5–2.0) |
| Encoder 2 | release (10–500 ms) |
| Encoder 3 | dry / wet |
| Encoder 4 | bands (4–20) |
| Pads 1–4 | carrier: saw, square, saw + noise, PSG |
| Pad 5 | freeze the spectrum |
| HOME | the overview of the controls (HOME again or RETURN closes it) |

- **A microphone on IN 1:** the firmware asks for the audio input when it starts (the browser asks for permission).
  On the VIBE, plug a mic into IN 1 (`vibe_input_mode` mic, or a line-level source). The display shows
  `IN 1: vocoder` and the 16-band spectrum of your voice.
- **NO INPUT: synth mode:** with no voice on IN 1 (off, or quieter than about −40 dB for 300 ms) the keys play the
  carrier itself through a gentle low-pass, so the firmware always sounds. A voice brings the vocoder back.
- The four values are DAW parameters (`formant`, `release`, `dry_wet`, `bands`): automate or map them.

| Synth mode | HOME |
|---|---|
| ![No input](docs/img/synth-mode.png) | ![HOME overview](docs/img/home.png) |

## Ruby API

### `require "vibe"`

```ruby
Vibe.on_note { |note, velocity| }        # keys, MIDI and the DAW's notes; velocity 0.0 = released
Vibe.on_knob(1) { |delta| }              # encoders 1..4, :a, :b, :data (detents turned)
Vibe.on_knob { |knob, delta| }           # any encoder without its own handler
Vibe.on_pad { |pad, velocity, down| }
Vibe.on_button { |id, down| }            # Vibe::Button::F1 .. K6, ENTER, ...
Vibe.on_param { |index, value| }         # the DAW moved a parameter
Vibe.on_midi { |status, d1, d2| }
Vibe.on_frame { }                        # once per drawn frame; the picture is shown when it returns

cutoff = Vibe.param(:cutoff, "Cutoff", 0.0, 1.0, 0.5, "%")   # declare before Vibe.run
cutoff.value; cutoff.value = 0.7

Vibe::Screen.clear(0x0B1220)             # 480 x 320, colours 0xRRGGBB
Vibe::Screen.text("hi", x, y, :med, 0xFFFFFF, :left)   # :small :bold :med :big :huge; :left :center :right
Vibe::Screen.rect(x, y, w, h, rgb); .round(x, y, w, h, r, rgb); .frame(...); .line(x0, y0, x1, y1, rgb); .circle(x, y, r, rgb)
Vibe::Pad.led(pad, rgb, level)
Vibe::Knob.ring(1, 0.5)                  # where a knob stands (a remote's knob turns to it)
Vibe.label(Vibe::Button::F1, "PLAY")
Vibe.controls("TITLE", [["KEYS", "play"], ["HOME", "this overview"]])   # what HOME shows
Vibe.frames; Vibe.sample_rate; Vibe.log("text")
Vibe.run                                 # dispatch events forever: call it last
```

`puts` writes to an on-screen console (shown until the app draws). An exception in a handler is shown over the
picture and logged; the app goes on.

### `require "vocoder"`

```ruby
Vocoder.start                            # switch the audio input on
Vocoder.note(60, 0.8); Vocoder.note(60, 0.0)   # or note_on / note_off / all_off
Vocoder.bands = 16                       # 1..20, log-spaced 100 Hz..8 kHz
Vocoder.formant = 1.2                    # shift the synthesis bands
Vocoder.attack = 5; Vocoder.release = 80 # ms
Vocoder.dry_wet = 1.0; Vocoder.hf = 0.25 # the voice's highs (s, t, f) mixed in
Vocoder.freeze = true
Vocoder.carrier = :saw                   # :saw, :square, :saw_noise, :psg
Vocoder.carrier_mix = 0.0; Vocoder.level = 2.0
Vocoder.fallback = true                  # synth mode without a voice (default on)
Vocoder.levels                           # => [0.0..1.0] per band, for drawing
Vocoder.input?; Vocoder.synth_mode?
```

### `require "psg"`

PicoRuby's [picoruby-psg](https://github.com/picoruby/picoruby/tree/master/mrbgems/picoruby-psg) (an AY-3-8910-style
PSG: three tones, noise, envelope, LFO), on the VIBE's audio out:

```ruby
d = PSG::Driver.new
d.voice_write(0, PSG.note_to_period(60), 0, 15, 1)   # voice, period, noise period, volume 0..15, mixer
d.set_timbre(0, PSG::Driver::TIMBRES[:triangle])
```

`PSG::Synth` / MML need picoruby-midibase and are not in yet.

## Building

Needs Zig 0.13.0, Ruby (3.4 is used) and Node.js.

```sh
git clone --recursive <this repository> && cd picoruby-vibe-fm   # or: git submodule update --init --recursive
pip install ziglang==0.13.0          # scripts/zig runs it; a `zig` on PATH or ZIG=... works too
sh scripts/build.sh                  # -> build/picoruby-vibe-fm.wasm, .json, .png, .zip
node vendor/vibe-fm-sdk/tools/vibe-check.mjs build/picoruby-vibe-fm.wasm   # must end with PASSED
sh scripts/test-vocoder.sh           # a synthetic voice on IN 1 in wasmtest -> build/test-vocoder/
```

`sh scripts/build.sh some.rb` builds another Ruby program instead of `app/main.rb` (see `test/ruby/`). The first
build also builds a host `mrbc` in `vendor/picoruby` and generates mruby/c's tables. Drop `build/picoruby-vibe-fm.zip`
onto the VIBE FM VST window.

Vocoder engine tests on the host: `cd mrbgems/picoruby-vocoder/test/host && make run && make coef`.

## Layout

| Path | Contents |
|---|---|
| `vendor/picoruby` | PicoRuby (git submodule): the mruby/c VM, the compiler, picoruby-psg's engine |
| `vendor/vibe-fm-sdk` | VIBE FM SDK (git submodule) |
| `port/vibe/` | `vibe_on_*` entry points (`main.c`), the frame-driven scheduler (`sched.c`), mruby/c HAL and console, a minimal freestanding libc |
| `mrbgems/picoruby-vibe` | `require "vibe"` |
| `mrbgems/picoruby-vocoder` | `require "vocoder"`: the engine (Q15 samples, Q28 coefficients), the VIBE port, host tests |
| `mrbgems/picoruby-psg` | `require "psg"` (from picoruby-fm1): mruby/c binding, VIBE port |
| `app/` | `main.rb` (the demo), `firmware.json`, `icon.png` |
| `scripts/` | `build.sh`, `test-vocoder.sh`, `make_icon.py`, `zig` |
| `test/` | Ruby test programs, the synthetic voice |
| `build_config/` | reserved for an `MRuby::CrossBuild` (the build is `scripts/build.sh` today) |

## How it works

- **Two flows.** `vibe_on_audio` runs the vocoder and the PSG in the audio flow. The Ruby VM lives in the control
  flow only: notes and parameters reach the audio through single-writer rings (release/acquire), band levels come
  back as 32-bit values only the audio flow writes. The control flow never waits.
- **The VM in slices.** `vibe_on_event` and `vibe_on_draw` each run the VM for at most 20,000 opcodes or 2 ms of
  the audio timeline, one opcode per `mrbc_vm_run`, so even `loop {}` returns. The VM's clock follows `vibe_frames()`
  at the host's sample rate. `Vibe.run` suspends its task until an event or a frame comes.
- **Booting in `vibe_on_init`.** The app runs until it reaches `Vibe.run`, so the parameters it declares are known
  when the host asks.

VIBE features used: audio input, 480x320 screen, four knobs, pads, DAW parameters, HOME controls.

## License

MIT, see [LICENSE](LICENSE). Third-party credits: see [NOTICE](NOTICE) – PicoRuby (MIT), mruby/c (BSD 3-Clause),
Prism (MIT), VIBE FM SDK (Apache-2.0), picoruby-fm1. "VIBE FM" is a trademark of its owner; this firmware is built
with the VIBE FM SDK.

---

## 日本語

PicoRuby の mruby/c VM を VIBE FM の 1 本の `.wasm`(wasm32-freestanding、libc なし、ヒープなし、
`VIBE_PARALLEL_AUDIO`)に入れて、Ruby のプログラム(`app/main.rb`)を動かします。Ruby からは VIBE の鍵盤・
ノブ・パッド・画面・DAW パラメーター(`require "vibe"`)、オーディオ入力をモジュレーターにするチャンネル
ボコーダー(`require "vocoder"`)、PicoRuby の PSG 音源(`require "psg"`)が使えます。

### デモの遊び方

- IN 1 にマイクをつないで、歌うかしゃべりながら鍵盤を弾くとボコーダーになります(起動時に入力を要求します。
  ブラウザーでは許可を求められます)。
- 入力がない(オフ、または約 −40 dB 以下が 300 ms 続いた)ときは「NO INPUT: synth mode」になり、鍵盤でキャリアの
  シンセがそのまま鳴ります。声が入るとボコーダーに戻ります。
- エンコーダー 1〜4: フォルマント / リリース / ドライ・ウェット / バンド数(すべて DAW パラメーター)。
  パッド 1〜4: キャリア(ノコギリ波・矩形波・ノイズ入り・PSG)、パッド 5: フリーズ。HOME: 操作の一覧。

### ビルド

Zig 0.13.0(`pip install ziglang==0.13.0`)、Ruby、Node.js が必要です。`sh scripts/build.sh` で
`build/picoruby-vibe-fm.zip` ができ、`node vendor/vibe-fm-sdk/tools/vibe-check.mjs build/picoruby-vibe-fm.wasm`
が PASSED になれば OK。zip を VIBE FM VST のウィンドウにドロップすると動きます。

### ライセンス

MIT(`LICENSE`)。PicoRuby、mruby/c、Prism、VIBE FM SDK、picoruby-fm1 のクレジットは `NOTICE` を見てください。
