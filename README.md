# picoruby-vibe-fm

PicoRuby ported to VIBE FM, with a vocoder shipped as an mrbgem. Derived from picoruby-fm1.

PicoRuby を VIBE FM に移植し、ボコーダーを mrbgem として載せたもの。picoruby-fm1 から派生。

**Status:** work in progress.

## Layout

| Path | Contents |
|---|---|
| `vendor/picoruby` | PicoRuby (git submodule) |
| `vendor/vibe-fm-sdk` | VIBE FM SDK (git submodule) |
| `build_config/` | `MRuby::CrossBuild` for wasm32-freestanding |
| `port/vibe/` | `vibe_on_*` entry points, mruby/c HAL, minimal freestanding libc |
| `mrbgems/picoruby-vibe` | `require "vibe"` |
| `mrbgems/picoruby-psg` | PSG sound gem (from picoruby-fm1) |
| `mrbgems/picoruby-vocoder` | `require "vocoder"` |
| `app/` | `firmware.json`, `icon.png`, `main.rb`, Editor page |

VIBE features used: audio input, 480x320 screen, four knobs, pads, DAW parameters.

## License

MIT, see [LICENSE](LICENSE). Third-party credits: see [NOTICE](NOTICE).
