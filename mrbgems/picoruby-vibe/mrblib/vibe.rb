# SPDX-License-Identifier: MIT - Copyright (c) 2026 youchan. picoruby-vibe-fm.
#
# require "vibe" -- the VIBE FM for Ruby.
#
#   Vibe.on_note { |note, velocity, channel| }   # velocity 0.0 = released (keys, MIDI and the DAW's notes)
#   Vibe.on_knob(1) { |delta| }            # encoders 1..4 (and :a, :b, :data); without a number: { |knob, delta| }
#   Vibe.on_pad { |pad, velocity, down| }
#   Vibe.on_button { |button, down| }      # Vibe::Button::F1 .. ; down is true / false
#   Vibe.on_param { |index, value| }       # the DAW moved a parameter
#   Vibe.on_frame { }                      # once per drawn frame: Screen.clear, draw; shown when it returns
#   Vibe.on_touch { |phase, x, y| }        # :down / :move / :up, display pixels
#   Vibe.on_focus { |id, value| }          # FOCUS: a focus_button pressed (value nil) or a focus_value changed
#   cutoff = Vibe.param(:cutoff, "Cutoff", 0.0, 1.0, 0.5)   # before Vibe.run; read with cutoff.value
#   Vibe.controls("TITLE", [["KEYS", "what they do"], ...])  # HOME shows it (vg_controls)
#   Vibe.run                               # dispatches events forever (call it last)
module Vibe
  # event types (vibe.h)
  EV_PAD = 1
  EV_KEY = 2
  EV_BUTTON = 3
  EV_ENCODER = 4
  EV_MIDI = 5
  EV_NOTE = 9
  EV_PARAM = 10
  EV_SYSEX = 14
  EV_TOUCH = 16
  EV_FOCUS = 100
  EV_MIDI_FILTER = 101
  TOUCH = [:down, :move, :up]
  EV_TRANSPORT = 8
  EV_PEDAL = 6
  EV_CLOCK = 7
  EV_AREA = 11
  EV_FADER = 17

  module Button
    F1 = 0; F2 = 1; F3 = 2; F4 = 3; F5 = 4; F6 = 5
    SHIFT = 6; OCT_DOWN = 7; OCT_UP = 8; ENTER = 9
    K1 = 10; K2 = 11; K3 = 12; K4 = 13; K5 = 14; K6 = 15
    RETURN = 16; HOME = 17; LEFT = 18; MENU = 19; RIGHT = 20
    REC = 21; STOP = 22; PLAY = 23; DATA_PUSH = 24
    X1 = 64                                  # a device's extra buttons X1 .. X1 + 15 (Vibe.extras_own = true)
    NAMES = [:f1, :f2, :f3, :f4, :f5, :f6, :shift, :oct_down, :oct_up, :enter,
             :k1, :k2, :k3, :k4, :k5, :k6, :return, :home, :left, :menu, :right,
             :rec, :stop, :play, :data_push]

    # Vibe::Button.name(10) => :k1 (an extra button: :x1 ..)
    def self.name(id)
      return NAMES[id] if id < NAMES.size
      return "x#{id - X1 + 1}".to_sym if id >= X1 && id < X1 + 16
      nil
    end

    # Vibe::Button.id(:k1) => 10
    def self.id(name)
      NAMES.index(name)
    end

    # the button's light: Vibe::Button.led(Vibe::Button::PLAY, 0x00FF00, 1.0) (or by name: :play)
    def self.led(button, rgb, level = 1.0)
      b = button.is_a?(Symbol) ? id(button) : button
      Vibe._led_button(b, rgb, level.to_f) if b
    end
  end

  KNOB_IDS = { 1 => 0, 2 => 1, 3 => 2, 4 => 3, :a => 4, :b => 5, :data => 6 }
  KNOB_NAMES = [1, 2, 3, 4, :a, :b, :data]

  $vibe_note = nil
  $vibe_knob = [nil, nil, nil, nil, nil, nil, nil]
  $vibe_knob_any = nil
  $vibe_pad = nil
  $vibe_button = nil
  $vibe_param = nil
  $vibe_frame = nil
  $vibe_midi = nil
  $vibe_touch = nil
  $vibe_focus = nil
  $vibe_param_hooks = {}

  # a gem's own handler for one parameter (Mixer's channels): target.from_daw(field, value), before Vibe.on_param.
  # An object, not a block: in mruby/c a block can't use a method's local variables once that method has returned.
  def self.param_hook(index, target, field)
    $vibe_param_hooks[index] = [target, field]
  end

  def self.on_note(&block)
    $vibe_note = block
  end

  def self.on_knob(knob = nil, &block)
    if knob
      id = KNOB_IDS[knob]
      raise ArgumentError, "Vibe.on_knob: 1..4, :a, :b or :data" unless id
      $vibe_knob[id] = block
    else
      $vibe_knob_any = block
    end
  end

  def self.on_pad(&block)
    $vibe_pad = block
  end

  def self.on_button(&block)
    $vibe_button = block
  end

  def self.on_param(&block)
    $vibe_param = block
  end

  def self.on_frame(&block)
    $vibe_frame = block
  end

  def self.on_midi(&block)
    $vibe_midi = block
  end

  def self.on_focus(&block)
    $vibe_focus = block
  end

  def self.on_touch(&block)
    $vibe_touch = block
  end

  def self.dispatch(ev)
    type = ev[0]
    id = ev[1]
    down = ev[2]
    value = ev[3]
    case type
    when EV_NOTE, EV_KEY
      note = type == EV_KEY ? 48 + id : id
      $vibe_note.call(note, down ? value : 0.0, type == EV_NOTE ? ev[4] + 1 : 1) if $vibe_note
    when EV_ENCODER
      if id < 7
        b = $vibe_knob[id]
        if b
          b.call(value)
        elsif $vibe_knob_any
          $vibe_knob_any.call(KNOB_NAMES[id], value)
        end
      end
    when EV_PAD
      $vibe_pad.call(id, value, down) if $vibe_pad
    when EV_BUTTON
      $vibe_button.call(id, down) if $vibe_button
    when EV_PARAM
      hook = $vibe_param_hooks[id]
      hook[0].from_daw(hook[1], value) if hook
      $vibe_param.call(id, value) if $vibe_param
    when EV_MIDI
      dispatch_midi(ev[4], ev[5], ev[6])
    when EV_SYSEX
      $vibe_sysex.call(MIDI._sysex_in(id)) if $vibe_sysex
    when EV_TRANSPORT
      if id == 0
        $vibe_transport.call(down) if $vibe_transport
      else
        $vibe_tempo.call(value) if $vibe_tempo
      end
    when EV_TOUCH
      if $vibe_touch
        pos = ev[3].to_i
        $vibe_touch.call(TOUCH[id] || id, pos % 512, pos / 512)
      end
    when EV_PEDAL
      if $vibe_pedal
        id == 0 ? $vibe_pedal.call(:switch, down) : $vibe_pedal.call(:expression, value)
      end
    when EV_CLOCK
      $vibe_clock.call(value) if $vibe_clock
    when EV_FADER
      $vibe_fader.call(id, value) if $vibe_fader
    when EV_AREA
      $vibe_area.call(value.to_i) if $vibe_area
    when EV_MIDI_FILTER
      ::MIDI._run_filter(id, ev[4], ev[5], ev[6])
    when EV_FOCUS
      $vibe_focus.call(id, down ? nil : value) if $vibe_focus
    end
  end

  # An error in a handler: shown on the display (the console over the picture) and in the log; the app goes on.
  $vibe_last_error = nil
  def self.report(e)
    msg = "#{e.class}: #{e.message}"
    return if msg == $vibe_last_error     # the same error every frame: shown once
    $vibe_last_error = msg
    puts msg
    log(msg)
    Screen.console = true
  end

  # Runs the app: waits for events and frames and calls the handlers. Never returns.
  def self.run
    while true
      while ev = _poll
        begin
          dispatch(ev)
        rescue => e
          report(e)
        end
      end
      if _frame? && $vibe_frame
        begin
          $vibe_frame.call
        rescue => e
          report(e)
        end
        Screen.show
      end
      _wait
    end
  end

  class Param
    attr_reader :index, :id

    def initialize(index, id)
      @index = index
      @id = id
    end

    def value
      Vibe._param_get(@index)
    end

    def value=(v)
      Vibe._param_set(@index, v)
    end
  end

  # Declares a DAW parameter (only before Vibe.run). steps: 0 = continuous, n = n choices.
  def self.param(id, name, min = 0.0, max = 1.0, default = 0.0, unit = "", steps = 0)
    Param.new(_param_def(id.to_s, name, min.to_f, max.to_f, default.to_f, unit, steps), id)
  end

  module Pad
    def self.led(pad, rgb, level = 1.0)
      Vibe._led_pad(pad, rgb, level.to_f)
    end
  end

  module Knob
    # where a knob stands (0.0..1.0), shown on the host's knob ring
    def self.ring(knob, value, bipolar = false)
      id = KNOB_IDS[knob]
      Vibe._led_ring(id, value.to_f, bipolar) if id
    end
  end

  # HOME shows what every control does: Vibe.controls("VOCODER", [["KEYS", "play the carrier"], ...]) (up to 22 rows)
  def self.controls(title, rows)
    _controls_clear(title.to_s)
    rows.each { |r| _controls_add(r[0].to_s, r[1].to_s) }
  end

  def self.label(button, text)
    _label(button, text)
  end

  module Screen
    WIDTH = 480
    HEIGHT = 320
    FONTS = { small: 0, bold: 1, med: 2, big: 3, huge: 4 }
    ALIGN = { left: 0, center: 1, right: 2 }

    def self.font(f)
      f.is_a?(Integer) ? f : (FONTS[f] || 0)
    end

    # starts a new picture (each frame draws the whole picture)
    def self.clear(rgb = 0x0B1220)
      _clear(rgb)
    end

    def self.rect(x, y, w, h, rgb)
      _shape(1, x, y, w, h, 0, rgb)
    end

    # a rectangle over what is there, alpha 0.0..1.0
    def self.rect_a(x, y, w, h, rgb, alpha)
      _shape(7, x, y, w, h, 0, rgb, alpha.to_f)
    end

    def self.round(x, y, w, h, r, rgb)
      _shape(2, x, y, w, h, r, rgb)
    end

    def self.frame(x, y, w, h, t, rgb)
      _shape(3, x, y, w, h, t, rgb)
    end

    def self.line(x0, y0, x1, y1, rgb, width = 1)
      _shape(4, x0, y0, x1, y1, 0, rgb, width.to_f)
    end

    def self.circle(x, y, r, rgb)
      _shape(5, x, y, r, 0, 0, rgb)
    end

    # font: :small, :bold, :med, :big, :huge; align: :left, :center, :right. Returns the width.
    def self.text(str, x, y, font = :small, rgb = 0xE6EAF2, align = :left)
      _text(str.to_s, x, y, self.font(font), rgb, ALIGN[align] || 0)
    end

    def self.text_width(str, font = :small)
      _text_width(str.to_s, self.font(font))
    end

    def self.font_height(font = :small)
      _font_height(self.font(font))
    end

    # bitmaps from a String: RGB565 (2 bytes a pixel, little-endian, row by row) ...
    def self.bitmap(x, y, w, h, data)
      _bitmap(x, y, w, h, data, 16)
    end

    # ... or 1 bit a pixel (rows of (w + 7) / 8 bytes, MSB first): 1 = fg, 0 = bg (nil: see-through)
    def self.bitmap1(x, y, w, h, data, fg = 0xFFFFFF, bg = nil)
      _bitmap(x, y, w, h, data, 1, fg, bg || -1)
    end

    # FOCUS (DATA + ENTER reach what is drawn; README "SDK 10"): call between focus_begin and focus_end, every frame.
    # A button pressed with ENTER, or a value DATA changed, comes to Vibe.on_focus { |id, value| } (value nil = pressed).
    def self.focus_begin;                              _focus(11);                          end
    def self.focus_button(id, x, y, w, h);             _focus(12, id, x, y, w, h);          end
    def self.focus_value(id, x, y, w, h, value, min = 0.0, max = 1.0, step = 0.01)
      _focus(13, id, x, y, w, h, value.to_f, min.to_f, max.to_f, step.to_f)
    end
    def self.focus_knob(knob, x, y, w, h);             _focus(14, KNOB_IDS[knob] || knob, x, y, w, h); end
    def self.focus_key(button, x, y, w, h);            _focus(15, button, x, y, w, h);      end
    def self.focus_end(rgb = 0xFF8A1F);                _focus(16, rgb);                     end
  end

  module Focus
    ALWAYS = 0
    ON_HOLD = 1
  end

  module Color
    def self.rgb(r, g, b)
      ((r.to_i & 255) << 16) | ((g.to_i & 255) << 8) | (b.to_i & 255)
    end

    # h 0..360, s and v 0.0..1.0
    def self.hsv(h, s, v)
      h = h.to_f
      h -= 360 while h >= 360
      h += 360 while h < 0
      c = v * s
      hh = h / 60.0
      m2 = hh - 2 * (hh / 2).to_i
      x = c * (1 - (m2 - 1).abs)
      r, g, b = case hh.to_i
                when 0 then [c, x, 0]
                when 1 then [x, c, 0]
                when 2 then [0, c, x]
                when 3 then [0, x, c]
                when 4 then [x, 0, c]
                else [c, 0, x]
                end
      m = v - c
      rgb(((r + m) * 255).to_i, ((g + m) * 255).to_i, ((b + m) * 255).to_i)
    end

    # an RGB565 pixel as the 2 bytes Screen.bitmap wants
    def self.rgb565(rgb)
      v = ((rgb >> 8) & 0xF800) | ((rgb >> 5) & 0x07E0) | ((rgb >> 3) & 0x001F)
      (v & 255).chr + (v >> 8).chr
    end
  end
end

# mruby/c has Proc.new but no Kernel#proc / #lambda; these give the block back (proc semantics).
class Object
  def proc(&block)
    block
  end

  def lambda(&block)
    block
  end
end
