# PicoRuby VIBE FM

`picoruby-vibe-fm`: PicoRuby ported to VIBE FM, with a vocoder shipped as an mrbgem. Derived from picoruby-fm1.

PicoRuby を VIBE FM に移植し、ボコーダーを mrbgem として載せたもの。picoruby-fm1 から派生。

**Status:** 1.0.1. Passes `vibe-check` (stage 1) and plays in the [Web Player](https://play.thefirmwarehub.com/); not yet
played on the hardware.

**Try it:** download `picoruby-vibe-fm.wasm` from the [latest release](https://github.com/youchan/picoruby-vibe-fm/releases/latest),
drop it onto the [Web Player](https://play.thefirmwarehub.com/) and play the keys: it starts as a synth. For the vocoder
press **F1**, turn on "Audio input", put on headphones, hold a chord and talk. In VIBE FM VST, drop
`picoruby-vibe-fm.zip` onto the plugin window.

![The vocoder: a synthetic voice on IN 1 shapes a chord](docs/img/mode-vocoder.png)

## What it is

One `.wasm` for VIBE FM (wasm32-freestanding, no libc, no heap, `VIBE_PARALLEL_AUDIO`) that contains the
mruby/c VM from [PicoRuby](https://github.com/picoruby/picoruby) and runs a Ruby program, `app/main.rb`. The Ruby
program gets the VIBE's keys, knobs, pads, display and DAW parameters (`require "vibe"`), a channel vocoder whose
modulator is the audio input (`require "vocoder"`), and PicoRuby's PSG chip-sound engine (`require "psg"`).

The demo app is a vocoder and a virtual-analog synth: play the keys, or sing and talk into IN 1 while you play.

## Playing the demo

F1–F6 (the soft keys under the display, or a tap on their captions) choose the page. F1–F4 choose what sounds; F5
and F6 are settings pages (what sounded keeps sounding). It starts on F2 SYNTH, so the keys sound at once; F1 is the
vocoder.

| Key | Page | Keys play | Encoders 1–4 | Pads |
|---|---|---|---|---|
| F1 | **VOCODER** | the carrier, shaped by your voice on IN 1 – silent while you don't sing | formant, release, dry/wet, bands | 6: freeze |
| F2 | **SYNTH** | the VA synth alone | the four values of the area K1–K6 shows | 1–6: presets BASS, LEAD, PAD, BRASS, PLUCK, PWM |
| F3 | **PSG** | the PSG alone (3 voices) | 1: volume | 1–4: square, triangle, saw, inverse saw |
| F4 | **EXT** | an external synth over MIDI OUT ch 1; its sound on IN 2 is the carrier | as F1 | 6: freeze |
| F5 | CARRIER | – | – | 1–3: F1's carrier: synth, PSG, IN 2 |
| F6 | MIX | – | VOCODER, SYNTH, PSG levels, master | – |

The six keys right of ENTER (K1–K6, or a tap on the tab row of the SYNTH page) make the synth's sound: each opens an
area of the SYNTH page whose four values are on encoders 1–4. While F1 VOCODER plays the synth, K1–K6 open the
SYNTH page and the vocoder keeps sounding.

| Key | Area | Encoders 1–4 | The key again |
|---|---|---|---|
| K1 | OSC | wave 1, wave 2 (saw, pulse, triangle, sine, noise), pitch 2 (±24 semitones), detune (cents) | – |
| K2 | MIX | osc 1 ⇄ 2, sub (square, an octave down), noise, pulse width | – |
| K3 | FILTER | cutoff, resonance, envelope amount (±6 octaves), key track | low-pass → band-pass → high-pass |
| K4 | F.ENV | the filter envelope's attack, decay, sustain, release | – |
| K5 | AMP | the amp envelope's attack, decay, sustain, release | – |
| K6 | LFO | rate, → pitch (cents), → filter (octaves), → pulse width | triangle → saw → square → S&H → sine |

HOME shows the open page's controls. The values are DAW parameters, and so is the mode (`mode`: 0 VOCODER, 1 SYNTH (the default),
2 PSG, 3 EXT) and the mixer (`mix_<n>_level` ...).

- **A microphone on IN 1:** the firmware asks for the audio input when it starts. In the browser press "Audio input"
  and allow the microphone (use headphones; the window must be at least 1100 px wide for the button); in VIBE FM VST
  IN 1 is the instrument's sidechain input; on the VIBE plug a mic into IN 1 (the demo sets it to mic level:
  `Vibe::Input[1].mode = :mic`).
- **VOCODER is a vocoder only:** as on a real one, the carrier is never heard on its own – no voice, no sound. To hear
  the synth or the PSG, choose F2 or F3.

| SYNTH, K1 OSC | SYNTH, K3 FILTER | MIX |
|---|---|---|
| ![SYNTH](docs/img/mode-synth.png) | ![The filter](docs/img/synth-filter.png) | ![MIX](docs/img/mode-mix.png) |

The audio graph of the demo (all wired in `app/main.rb`):

```
IN 1 (voice) ──┐
carrier ───────┴─> Vocoder ──┐
Synth ───────────────────────┼─> Mixer (one channel on at a time) ──> OUT
PSG ─────────────────────────┘
carrier = Synth | PSG | IN 2 (the keys -> MIDI OUT -> an external synth)
```

## Ruby API

### `require "vibe"`

Events (each handler is optional; `Vibe.run` dispatches them, call it last):

```ruby
Vibe.on_note { |note, velocity, channel| }   # keys, MIDI and the DAW's notes; velocity 0.0 = released
Vibe.on_knob(1) { |delta| }              # encoders 1..4, :a, :b, :data (detents turned)
Vibe.on_knob { |knob, delta| }           # any encoder without its own handler
Vibe.on_pad { |pad, velocity, down| }
Vibe.on_button { |id, down| }            # Vibe::Button::F1 .. K6, SHIFT, ENTER, RETURN, LEFT, MENU, RIGHT,
                                         # REC, STOP, PLAY, DATA_PUSH, X1..; Vibe::Button.name(id) => :k1
Vibe.on_param { |index, value| }         # the DAW moved a parameter
Vibe.on_touch { |phase, x, y| }          # :down / :move / :up, display pixels
Vibe.on_focus { |id, value| }            # FOCUS: a focus_button pressed (value nil) or a focus_value changed
Vibe.on_frame { }                        # once per drawn frame; the picture is shown when it returns
Vibe.on_pedal { |kind, value| }          # :switch (true/false) or :expression (0.0..1.0)
Vibe.on_clock { |seconds| }              # CLK IN pulse (seconds since the one before)
Vibe.on_fader { |fader, value| }         # a device's faders
Vibe.areas = 4; Vibe.on_area { |step| }  # a controller's area buttons
```

MIDI (channels 1..16; everything goes out from the control flow):

```ruby
Vibe::MIDI.note_on(60, 100, 1); Vibe::MIDI.note_off(60, 0, 1)
Vibe::MIDI.cc(74, 64, 1); Vibe::MIDI.program(5, 1); Vibe::MIDI.pitchbend(-8192..8191, 1); Vibe::MIDI.aftertouch(v, 1)
Vibe::MIDI.send(0xB0, 7, 100)            # any 1..3-byte message
Vibe::MIDI.sysex([0xF0, 0x7E, 0x7F, 0x06, 0x01, 0xF7])   # or a String of bytes (up to 256)
Vibe::MIDI.clock_out = true; Vibe::MIDI.tempo = 128; Vibe::MIDI.start; Vibe::MIDI.stop
Vibe.on_midi { |status, d1, d2| }        # every raw message, and parsed:
Vibe.on_cc { |cc, value, ch| }; Vibe.on_program { |p, ch| }; Vibe.on_pitchbend { |v, ch| }; Vibe.on_aftertouch { |v, ch| }
Vibe.on_sysex { |bytes| }                # a String, F0 ... F7
Vibe.on_transport { |playing| }; Vibe.on_tempo { |bpm| }
t = Vibe.transport                       # t.host?, t.playing?, t.bpm, t.beat, t.bar_start, t.sig, t.loop?
Vibe.ask_tempo(120); Vibe.ask_play(true) # ask the host's session (Ableton Link on the VIBE)
Vibe.octave = 3                          # where the keyboard sits
```

Display (480 x 320, colours 0xRRGGBB; draw the whole picture in `on_frame`, starting with `clear`):

```ruby
S = Vibe::Screen
S.clear(0x0B1220)
S.text("hi", x, y, :med, 0xFFFFFF, :left)   # fonts :small :bold :med :big :huge; :left :center :right; returns the width
S.text_width("hi", :med); S.font_height(:med)
S.rect(x, y, w, h, rgb); S.rect_a(x, y, w, h, rgb, 0.5); S.round(x, y, w, h, r, rgb); S.frame(x, y, w, h, t, rgb)
S.line(x0, y0, x1, y1, rgb, width); S.circle(x, y, r, rgb); S.tri(x0, y0, x1, y1, x2, y2, rgb)
S.bitmap(x, y, w, h, rgb565_string)      # 2 bytes a pixel, little-endian (Vibe::Color.rgb565(rgb) makes one)
S.bitmap1(x, y, w, h, bits, fg, bg)      # 1 bit a pixel, rows of (w+7)/8 bytes, MSB first; bg nil = see-through
S.focus_begin; S.focus_button(id, x, y, w, h); S.focus_value(id, x, y, w, h, value, min, max, step)
S.focus_knob(1, x, y, w, h); S.focus_key(Vibe::Button::F1, x, y, w, h); S.focus_end   # FOCUS: DATA + ENTER
Vibe::Focus.mode = Vibe::Focus::ON_HOLD; Vibe::Focus.clicks = true
S.link_page("FILTER"); S.link_encoder(1, "CUTOFF", "2.4k")   # a controller's small screen
Vibe::Color.rgb(r, g, b); Vibe::Color.hsv(h, s, v); Vibe::Color.mix(a, b, t)
Vibe.controls("TITLE", [["KEYS", "play"], ["HOME", "this overview"]])   # what HOME shows
```

Panel, parameters and the rest:

```ruby
Vibe::Pad.led(pad, rgb, level); Vibe::Button.led(:play, 0x00FF00, 1.0); Vibe.label(Vibe::Button::F1, "PLAY")
Vibe::Knob.ring(1, 0.5)                  # where a knob stands (a remote's knob turns to it)
Vibe.play_keys = false                   # SHIFT + K1..K6 are the app's
Vibe.extras_own = true                   # a device's extra buttons come as Vibe::Button::X1..
Vibe.scale; Vibe.scale_set(key, Vibe::Scale::MINOR); Vibe.scale_note(degree, 60)
Vibe.device                              # .keys, .pads, .faders, .width, .height, .name
Vibe::CV.out = 1.0; Vibe::CV.gate = true; Vibe::CV.in   # volts; written / read in the audio flow
cutoff = Vibe.param(:cutoff, "Cutoff", 0.0, 1.0, 0.5, "%")   # declare before Vibe.run
cutoff.value; cutoff.value = 0.7
Vibe.frames; Vibe.frame_count; Vibe.sample_rate; Vibe.log("text")
```

`puts` writes to an on-screen console (shown until the app draws). An exception in a handler is shown over the
picture and logged; the app goes on. mruby/c additions: `proc`, `lambda`, `Float#round(digits)`.
Test programs for each area are in `test/ruby/` (`*_test.rb`, with a wasmtest script `*_test.json` where they take input).

### The audio graph: `require "synth"`, `"vocoder"`, `"psg"`, `"mixer"`

Nodes wired from Ruby and run in the audio flow (16 at most; a connection that makes a loop raises):

```ruby
synth = Synth.new(wave: :saw)            # a VA synth, 8 voices; :saw :square (pulse) :triangle :sine :noise
synth.wave2 = :square; synth[:pitch2] = 7; synth.detune = 8          # oscillator 2: semitones, cents
synth[:osc2] = 0.5; synth[:sub] = 0.3; synth[:noise] = 0.0; synth[:pw] = 0.4   # the mix, the pulse width
synth.cutoff = 3000; synth.resonance = 1.2; synth.filter = :lp       # :lp :bp :hp
synth[:env_amount] = 0.5; synth[:key_track] = 0.5                     # the filter envelope's depth, the key
synth[:f_attack] = 0.01; synth[:f_decay] = 0.3; synth[:f_sustain] = 0.2; synth[:f_release] = 0.3
synth.attack = 0.01; synth.decay = 0.2; synth.sustain = 0.7; synth.release = 0.3   # the amp envelope
synth[:lfo_rate] = 5; synth.lfo_shape = :triangle; synth[:lfo_pitch] = 15   # :saw :square :sample_hold :sine
synth[:lfo_filter] = 1.0; synth[:lfo_pw] = 0.3                        # octaves, pulse width
synth.patch = { cutoff: 800, env_amount: 0.6 }; synth.level = 0.3     # many at once
psg = PSG::Source.new                    # PicoRuby's PSG engine; psg.driver is the PSG::Driver
Vibe::Input[1].mode = :mic              # :line, :mic, :guitar (the VIBE's input stage)
voc = Vocoder.new(modulator: Vibe::Input[1], carrier: synth)   # carrier: any node – Vibe::Input[2], a Mixer ...
voc.bands = 16; voc.formant = 1.2; voc.attack = 5; voc.release = 80; voc.dry_wet = 1.0; voc.hf = 0.0
voc.freeze = true; voc.level = 2.0
voc.fallback = true                     # opt-in: without any audio input the carrier plays itself
voc.levels; voc.synth_mode?
mix = Mixer.new(daw: true)               # daw: the channels are the DAW's mixer parameters (mix_<n>_level ...)
ch = mix.add(voc, level: 1.0, pan: 0.0, name: "VOCODER")
ch.level = 0.8; ch.pan = -0.2; ch.mute = true; ch.solo = true; ch.meter; mix.master = 0.9
Vibe::Audio.output = mix
node.note_on(60, 0.8); node.note_off(60); node.bend(2.0); node.all_off   # any node that plays
```

A carrier bus is a second Mixer wired to the vocoder's carrier. `PSG::Driver` (`voice_write`, `set_timbre`, ...) and
`PSG.note_to_period` work as in PicoRuby's picoruby-psg; `PSG::Synth` / MML are not in yet.

### The MIDI router

The API follows [MIDoRI](https://github.com/kirikak2/midori) / picoruby-midi (Toshio Maki); routes are followed in C:

```ruby
MIDI.route(:keys, synth)                 # from :keys, :midi_in, :host (the DAW), :all, :clock
MIDI.route(:midi_in, psg, channel: 2)    # channel: 1..16, an Array, or nil (all)
MIDI.route(:keys, :midi_out, to_channel: 3)   # MIDI thru with a remap
MIDI.route(:clock, :midi_out)            # the firmware's clock (Vibe::MIDI.tempo =)
r = MIDI.route(:midi_in, synth, types: [:note, :bend])
r.filter { |m| m.note += 12 if m.note?; m }   # Ruby: change, drop (nil) or multiply ([m1, m2]) – MIDI::Message
r.unroute; MIDI.unroute(:keys); MIDI.unroute_all; MIDI.routes
dev = MIDI::Device.new(:midi_out, channel: 1)  # or MIDI::Device.new(synth)
dev.trigger(60, 100, duration: 250); dev.note_on(60, 100); dev.cc(74, 64); dev.program(3); dev.bend(0)
Vibe::MIDI.route(1, synth); Vibe::MIDI.thru(1, 1); Vibe::MIDI.unroute(1)   # the shorthand by channel
```

MIDI OUT is sent from the control flow (the SDK's SysEx may not be sent from the audio flow and its queue has one
writer); a triggered note's note-off fires at the next control-flow call after its time.

## Building

Needs Zig 0.13.0, Ruby (3.4 is used) and Node.js.

```sh
git clone --recursive <this repository> && cd picoruby-vibe-fm   # or: git submodule update --init --recursive
pip install ziglang==0.13.0          # scripts/zig runs it; a `zig` on PATH or ZIG=... works too
sh scripts/build.sh                  # -> build/picoruby-vibe-fm.wasm, .json, .png, .zip
node vendor/vibe-fm-sdk/tools/vibe-check.mjs build/picoruby-vibe-fm.wasm   # must end with PASSED
sh scripts/test-vocoder.sh           # a synthetic voice on IN 1 in wasmtest -> build/test-vocoder/
sh scripts/test-restore.sh           # a DAW restoring every parameter, then a note -> OK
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
| `mrbgems/picoruby-vibe` | `require "vibe"`: events, MIDI (`vibe_midi.c`), the MIDI router (`vibe_router.c`), the audio graph (`vibe_audio.c`), the display list (`vibe_screen.c`), the panel and CV (`vibe_panel.c`) |
| `mrbgems/picoruby-vocoder` | `require "vocoder"`: the engine (Q15 samples, Q28 coefficients), the node, host tests |
| `mrbgems/picoruby-synth` | `require "synth"`: the polyphonic virtual-analog synth node |
| `mrbgems/picoruby-mixer` | `require "mixer"`: the mixer node, DAW mixer parameters |
| `mrbgems/picoruby-psg` | `require "psg"` (from picoruby-fm1): mruby/c binding, VIBE port, `PSG::Source` node |
| `app/` | `main.rb` (the demo), `firmware.json`, `icon.png` |
| `scripts/` | `build.sh`, `test-vocoder.sh`, `test-restore.sh`, `make_icon.py`, `zig` |
| `test/` | Ruby test programs, the synthetic voice |
| `build_config/` | reserved for an `MRuby::CrossBuild` (the build is `scripts/build.sh` today) |

## How it works

- **Two flows.** `vibe_on_audio` runs the audio graph. The Ruby VM lives in the control flow only: the graph's
  topology is published whole as a swap the audio flow acknowledges; notes and parameters go through a single-writer
  ring (release/acquire); band levels and meters come back as 32-bit values only the audio flow writes. The control
  flow never waits.
- **The VM in slices.** `vibe_on_event` and `vibe_on_draw` each run the VM for at most 20,000 opcodes or 2 ms of
  the audio timeline, one opcode per `mrbc_vm_run`, so even `loop {}` returns. The VM's clock follows `vibe_frames()`
  at the host's sample rate. `Vibe.run` suspends its task until an event or a frame comes.
- **Booting in `vibe_on_init`.** The app runs until it reaches `Vibe.run`, so the parameters it declares are known
  when the host asks.

VIBE features used: audio input, 480x320 screen, four knobs, pads, DAW parameters, HOME controls; for Ruby apps
also MIDI in/out (clock, SysEx, transport), buttons and their lights, FOCUS, touch, pedal, CLK IN, CV/Gate.

## License

MIT, see [LICENSE](LICENSE). Third-party credits: see [NOTICE](NOTICE) – PicoRuby (MIT), mruby/c (BSD 3-Clause),
Prism (MIT), VIBE FM SDK (Apache-2.0), picoruby-fm1; the MIDI router's API follows MIDoRI / picoruby-midi (MIT). "VIBE FM" is a trademark of its owner; this firmware is built
with the VIBE FM SDK.

---

## 日本語

PicoRuby の mruby/c VM を VIBE FM の 1 本の `.wasm`(wasm32-freestanding、libc なし、ヒープなし、
`VIBE_PARALLEL_AUDIO`)に入れて、Ruby のプログラム(`app/main.rb`)を動かします。Ruby からは VIBE の鍵盤・
ノブ・パッド・画面・DAW パラメーター(`require "vibe"`)、オーディオ入力をモジュレーターにするチャンネル
ボコーダー(`require "vocoder"`)、PicoRuby の PSG 音源(`require "psg"`)が使えます。`require "vibe"` には
MIDI の送受信(クロック、SysEx、トランスポート)、全ボタンと LED、FOCUS、タッチ、ペダル、CLK IN、CV/Gate、
ビットマップ描画も入っています(英語の「Ruby API」節を参照)。Ruby の VM ヒープは 4 MB です。

### すぐ試す

[最新の Release](https://github.com/youchan/picoruby-vibe-fm/releases/latest) の `picoruby-vibe-fm.wasm` を
[Web Player](https://play.thefirmwarehub.com/) にドロップすると、シンセとしてすぐ鍵盤で鳴ります。ボコーダーは F1 を押して
「Audio input」をオンにし、ヘッドホンをつけて、和音を押さえながらしゃべってください。

### デモの遊び方

- 画面の下の F1〜F6(ソフトキー。画面の表示をタップしてもOK)でページを切り替えます。F1〜F4 は鳴らすモード、F5・F6 は設定ページです。起動時は F2 SYNTH(すぐ鍵盤で鳴る)。ボコーダーは F1。
  - F1 VOCODER: IN 1 の声でキャリアを変調(声がなければ無音。本物のボコーダーと同じ)
  - F2 SYNTH: VA シンセ単体。パッド1〜6でプリセット(BASS / LEAD / PAD / BRASS / PLUCK / PWM)
  - F3 PSG: PSG 単体。パッド1〜4で音色、ノブ1で音量
  - F4 EXT: 鍵盤を MIDI OUT ch1 に出し、IN 2 に戻ってきた外部シンセの音をキャリアにする
  - F5 CARRIER: F1 のキャリア(シンセ / PSG / IN 2)を選ぶ
  - F6 MIX: VOCODER / SYNTH / PSG とマスターの音量
- ENTER の右の K1〜K6 と エンコーダー1〜4 で VA シンセの音作り(SYNTH ページが開きます。F1 VOCODER でシンセがキャリアのときはボコーダーが鳴ったまま):
  - K1 OSC: 波形1、波形2(SAW / PULSE / TRI / SINE / NOISE)、OSC2 のピッチ(半音)、デチューン(セント)
  - K2 MIX: OSC1⇄2 のバランス、サブオシレーター、ノイズ、パルス幅
  - K3 FILTER: カットオフ、レゾナンス、エンベロープ量、キートラック。K3 をもう一度押すと LP → BP → HP
  - K4 F.ENV: フィルターエンベロープの A / D / S / R
  - K5 AMP: アンプエンベロープの A / D / S / R
  - K6 LFO: レート、→ピッチ、→フィルター、→パルス幅。K6 をもう一度押すと波形(TRI → SAW → SQR → S&H → SINE)
- HOME で今のページの操作一覧。値とモードは DAW パラメーターにもなっています。
- マイク: ブラウザでは「Audio input」を押して許可(ヘッドホン推奨、ウィンドウ幅 1100px 以上)、VIBE FM VST ではサイドチェーン入力、実機では IN 1。

### ビルド

Zig 0.13.0(`pip install ziglang==0.13.0`)、Ruby、Node.js が必要です。`sh scripts/build.sh` で
`build/picoruby-vibe-fm.zip` ができ、`node vendor/vibe-fm-sdk/tools/vibe-check.mjs build/picoruby-vibe-fm.wasm`
が PASSED になれば OK。zip を VIBE FM VST のウィンドウにドロップすると動きます。

### ライセンス

MIT(`LICENSE`)。PicoRuby、mruby/c、Prism、VIBE FM SDK、picoruby-fm1 のクレジットは `NOTICE` を見てください。
