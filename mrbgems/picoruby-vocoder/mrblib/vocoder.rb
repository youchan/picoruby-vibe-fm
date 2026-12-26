# SPDX-License-Identifier: MIT - Copyright (c) 2026 youchan. picoruby-vibe-fm.
#
# require "vocoder" -- a channel vocoder as a node of the audio graph: a voice (the modulator) shapes another
# sound (the carrier).
#
#   voc = Vocoder.new(modulator: Vibe::Input[1], carrier: Synth.new)   # or carrier: Vibe::Input[2], a Mixer ...
#   voc.bands = 16                        # 1..20, log-spaced 100 Hz..8 kHz
#   voc.formant = 1.2                     # shift the synthesis bands (1.0 = none)
#   voc.attack = 5; voc.release = 60      # ms
#   voc.dry_wet = 1.0                     # 0 = the voice only, 1 = vocoded only
#   voc.hf = 0.0                          # the voice's own highs (s, t, f) mixed in, with its own pitch (default 0)
#   voc.freeze = true                     # hold the spectrum
#   voc.level = 2.0                       # output gain
#   voc.gate = 0.002                      # the noise gate's lowest threshold (RMS; it also follows the mic's noise)
#   voc.gate_open?                        # => true while the voice gets through
#   voc.fallback = true                   # opt-in: no audio input at all (2 s): the carrier plays itself
#   voc.levels                            # => [0.0..1.0] per band, for drawing
#   voc.synth_mode?
class Vocoder < Vibe::Node
  attr_reader :bands, :formant, :attack, :release, :dry_wet, :hf, :level, :modulator, :carrier

  def initialize(modulator: nil, carrier: nil)
    super("vocoder")
    @bands = 16; @formant = 1.0; @attack = 5.0; @dry_wet = 1.0; @hf = 0.0; @level = 2.0
    @frozen = false
    self.release = 60.0                  # short: words stay clear
    self.hf = 0.0
    request_input
    self.modulator = modulator || Vibe::Input[1]
    self.carrier = carrier if carrier
  end

  def modulator=(node); @modulator = node; connect(0, node); end
  def carrier=(node);   @carrier = node;   connect(1, node); end

  def dry_wet=(x);  @dry_wet = x;  param(0, x); end
  def attack=(ms);  @attack = ms;  param(1, ms); end
  def release=(ms); @release = ms; param(2, ms); end
  def hf=(x);       @hf = x;       param(3, x); end
  def formant=(x);  @formant = x;  param(4, x); end
  def freeze=(on);  @frozen = on;  param(5, on ? 1 : 0); end
  def level=(x);    @level = x;    param(6, x); end
  def fallback=(on);               param(7, on ? 1 : 0); end
  def gate=(x);     @gate = x;     param(9, x); end
  def gate;         @gate || 0.002; end
  def frozen?;      @frozen;       end

  def bands=(n)
    n = n.to_i
    n = 1 if n < 1
    n = 20 if n > 20
    @bands = n
    param(8, n)
  end

  def levels
    _levels(@index)
  end

  def synth_mode?
    _synth_mode(@index)
  end

  def gate_open?
    _gate_open(@index)
  end
end
