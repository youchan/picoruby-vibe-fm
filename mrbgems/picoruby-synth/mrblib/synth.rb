# SPDX-License-Identifier: MIT - Copyright (c) 2026 youchan. picoruby-vibe-fm.
#
# require "synth": a polyphonic virtual-analog synth (8 voices) as a node of the audio graph.
#
#   s = Synth.new(wave: :saw)              # oscillator 1: :saw, :square (a pulse, width :pw), :triangle, :sine, :noise
#   s.wave2 = :square; s[:pitch2] = 7; s.detune = 8    # oscillator 2: its wave, semitones and cents
#   s[:osc2] = 0.5; s[:sub] = 0.3; s[:noise] = 0.0      # the mix: 1 <-> 2 (0..1), the sub oscillator, noise
#   s.cutoff = 3000; s.resonance = 1.2     # the filter (Hz, Q); s.filter = :lp, :bp or :hp
#   s[:env_amount] = 0.5; s[:key_track] = 0.5           # the filter envelope's depth (-1..1, 1 = 6 octaves), the key
#   s[:f_attack] = 0.01 ... s[:f_release]  # the filter envelope (seconds / level)
#   s.attack = 0.01; s.decay = 0.2; s.sustain = 0.7; s.release = 0.3   # the amp envelope
#   s[:lfo_rate] = 5; s.lfo_shape = :triangle            # Hz; :triangle, :saw, :square, :sample_hold, :sine
#   s[:lfo_pitch] = 20; s[:lfo_filter] = 1; s[:lfo_pw] = 0.3   # cents, octaves, pulse width
#   s.patch = { cutoff: 800, env_amount: 0.6, ... }      # many at once (what isn't given keeps its value)
#   s.level = 0.3
#   s.note_on(60, 0.8); s.note_off(60); s.bend(2.0)   # (Vibe::Node)
#   Vibe::MIDI.route(:keys, s)             # or play it from Ruby: Vibe.on_note { |n, v| s.note(n, v) }
class Synth < Vibe::Node
  WAVES = { saw: 0, square: 1, triangle: 2, sine: 3, noise: 4 }
  WAVE_NAMES = [:saw, :square, :triangle, :sine, :noise]
  FILTERS = [:lp, :bp, :hp]
  LFO_SHAPES = [:triangle, :saw, :square, :sample_hold, :sine]
  # name => [parameter id (pvf_synth.h), default]
  PARAMS = {
    wave: [0, 0], attack: [1, 0.005], decay: [2, 0.2], sustain: [3, 0.8], release: [4, 0.25],
    cutoff: [5, 6000.0], resonance: [6, 0.7], detune: [7, 0.0], level: [8, 0.3],
    wave2: [10, 0], pitch2: [11, 0.0], osc2: [12, 0.0], sub: [13, 0.0], noise: [14, 0.0], pw: [15, 0.5],
    filter: [16, 0], env_amount: [17, 0.0], key_track: [18, 0.5],
    f_attack: [19, 0.005], f_decay: [20, 0.3], f_sustain: [21, 0.0], f_release: [22, 0.3],
    lfo_rate: [23, 5.0], lfo_shape: [24, 0], lfo_pitch: [25, 0.0], lfo_filter: [26, 0.0], lfo_pw: [27, 0.0]
  }

  def initialize(wave: :saw, level: 0.3)
    super("synth")
    @values = {}
    PARAMS.each { |k, d| @values[k] = d[1] }
    self.wave = wave
    self.level = level
  end

  # a parameter by name (the waves, the filter and the LFO's shape as numbers: index into WAVE_NAMES ...)
  def [](name)
    @values[name]
  end

  def []=(name, value)
    d = PARAMS[name]
    raise ArgumentError, "Synth: no parameter #{name}" unless d
    @values[name] = value
    param(d[0], value)
  end

  def patch=(h)
    h.each { |k, v| self[k] = v }
  end

  def wave;  WAVE_NAMES[@values[:wave]];  end
  def wave2; WAVE_NAMES[@values[:wave2]]; end
  def filter;    FILTERS[@values[:filter]];       end
  def lfo_shape; LFO_SHAPES[@values[:lfo_shape]]; end

  def wave=(w);  self[:wave] = wave_id(w);  end
  def wave2=(w); self[:wave2] = wave_id(w); end

  def filter=(f)
    i = f.is_a?(Integer) ? f : FILTERS.index(f)
    raise ArgumentError, "Synth#filter: :lp, :bp or :hp" unless i
    self[:filter] = i
  end

  def lfo_shape=(sh)
    i = sh.is_a?(Integer) ? sh : LFO_SHAPES.index(sh)
    raise ArgumentError, "Synth#lfo_shape: :triangle, :saw, :square, :sample_hold or :sine" unless i
    self[:lfo_shape] = i
  end

  def attack;    @values[:attack];    end
  def decay;     @values[:decay];     end
  def sustain;   @values[:sustain];   end
  def release;   @values[:release];   end
  def cutoff;    @values[:cutoff];    end
  def resonance; @values[:resonance]; end
  def detune;    @values[:detune];    end
  def level;     @values[:level];     end

  def attack=(s);    self[:attack] = s;    end
  def decay=(s);     self[:decay] = s;     end
  def sustain=(x);   self[:sustain] = x;   end
  def release=(s);   self[:release] = s;   end
  def cutoff=(hz);   self[:cutoff] = hz;   end
  def resonance=(q); self[:resonance] = q; end
  def detune=(c);    self[:detune] = c;    end
  def level=(x);     self[:level] = x;     end

  def wave_id(w)
    id = w.is_a?(Integer) ? w : WAVES[w]
    raise ArgumentError, "Synth#wave: :saw, :square, :triangle, :sine or :noise" unless id
    id
  end
end
