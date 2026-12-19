# SPDX-License-Identifier: MIT - Copyright (c) 2026 youchan. picoruby-vibe-fm.
#
# require "synth": a polyphonic synth (8 voices) as a node of the audio graph.
#
#   s = Synth.new(wave: :saw)              # :saw, :square, :triangle, :sine, :noise
#   s.attack = 0.01; s.decay = 0.2; s.sustain = 0.7; s.release = 0.3   # seconds / level
#   s.cutoff = 3000; s.resonance = 1.2     # low-pass (Hz, Q)
#   s.detune = 8                           # cents of a second oscillator (0 = one oscillator)
#   s.level = 0.3
#   s.note_on(60, 0.8); s.note_off(60); s.bend(2.0)   # (Vibe::Node)
#   Vibe::MIDI.route(:keys, s)             # or play it from Ruby: Vibe.on_note { |n, v| s.note(n, v) }
class Synth < Vibe::Node
  WAVES = { saw: 0, square: 1, triangle: 2, sine: 3, noise: 4 }

  attr_reader :wave, :attack, :decay, :sustain, :release, :cutoff, :resonance, :detune, :level

  def initialize(wave: :saw, level: 0.3)
    super("synth")
    @attack = 0.005; @decay = 0.2; @sustain = 0.8; @release = 0.25
    @cutoff = 6000.0; @resonance = 0.7; @detune = 0.0
    self.wave = wave
    self.level = level
  end

  def wave=(w)
    id = WAVES[w]
    raise ArgumentError, "Synth#wave: :saw, :square, :triangle, :sine or :noise" unless id
    @wave = w
    param(0, id)
  end

  def attack=(s);    @attack = s;    param(1, s); end
  def decay=(s);     @decay = s;     param(2, s); end
  def sustain=(x);   @sustain = x;   param(3, x); end
  def release=(s);   @release = s;   param(4, s); end
  def cutoff=(hz);   @cutoff = hz;   param(5, hz); end
  def resonance=(q); @resonance = q; param(6, q); end
  def detune=(c);    @detune = c;    param(7, c); end
  def level=(x);     @level = x;     param(8, x); end
end
