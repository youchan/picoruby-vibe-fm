# SPDX-License-Identifier: MIT - Copyright (c) 2026 youchan. picoruby-vibe-fm.
#
# The panel for require "vibe", beyond keys, knobs and pads:
#
#   Vibe::Button.led(:play, 0x00FF00); Vibe::Button.name(id) => :k1
#   Vibe.on_pedal { |kind, value| }          # :switch (true / false) or :expression (0.0 heel .. 1.0 toe)
#   Vibe.on_clock { |seconds| }              # CLK IN: a pulse; seconds since the one before (0 = the first)
#   Vibe.on_fader { |fader, value| }         # a device's faders (0.0..1.0)
#   Vibe.areas = 4; Vibe.on_area { |step| }  # a controller's area buttons: -1, +1, 0
#   Vibe.extras_own = true                   # a device's extra buttons (encoder pushes) come as X1 .. themselves
#   Vibe.play_keys = false                   # SHIFT + K1..K6 are the app's (true: the VIBE plays its scale)
#   s = Vibe.scale                           # s.key, s.scale, s.intervals, s.locked? ...
#   Vibe.scale_set(2, Vibe::Scale::MINOR); Vibe.scale_note(degree, base = 60)
#   d = Vibe.device                          # d.keys, d.pads, d.faders, d.name ...
#   Vibe::CV.out = 1.0 (volts, 0..5, 1 V/oct); Vibe::CV.gate = true; Vibe::CV.in (-5..5 V)
module Vibe
  $vibe_pedal = nil
  $vibe_clock = nil
  $vibe_fader = nil
  $vibe_area = nil

  def self.on_pedal(&b); $vibe_pedal = b; end
  def self.on_clock(&b); $vibe_clock = b; end
  def self.on_fader(&b); $vibe_fader = b; end
  def self.on_area(&b);  $vibe_area = b;  end

  module Scale
    MAJOR = 0; MINOR = 1; DORIAN = 2; PHRYGIAN = 3; MIXOLYDIAN = 4
    HARMONIC_MINOR = 5; PENTA_MAJOR = 6; PENTA_MINOR = 7; BLUES = 8; CHROMATIC = 9
    KEYS = ["C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"]
  end

  class ScaleInfo
    attr_reader :key, :scale, :intervals

    def initialize(a)
      @key = a[0]; @scale = a[1]; @chords = a[2]; @locked = a[3]; @own = a[4]; @intervals = a[5]
    end

    def chords?;  @chords; end
    def locked?;  @locked; end
    def own?;     @own;    end
    def key_name; Scale::KEYS[@key]; end
  end

  def self.scale
    ScaleInfo.new(_scale)
  end

  class Device
    attr_reader :keys, :pads, :encoders_extra, :faders, :buttons_extra, :pad_cols, :pad_rows, :width, :height, :name

    def initialize(a)
      @keys = a[0]; @pads = a[1]; @encoders_extra = a[2]; @faders = a[3]; @buttons_extra = a[4]
      @touch = a[5] != 0; @pad_cols = a[6]; @pad_rows = a[7]; @width = a[8]; @height = a[9]; @name = a[10]
    end

    def touch?; @touch; end
  end

  def self.device
    Device.new(_device)
  end
end
