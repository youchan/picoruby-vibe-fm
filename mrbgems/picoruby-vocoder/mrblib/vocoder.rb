# SPDX-License-Identifier: MIT - Copyright (c) 2026 youchan. picoruby-vibe-fm.
#
# require "vocoder" -- a channel vocoder: your voice on the audio input (IN 1) shapes a synth you play.
#
#   Vocoder.start                         # switch the audio input on
#   Vocoder.note_on(60, 0.8); Vocoder.note_off(60)
#   Vocoder.bands = 16                    # 1..20
#   Vocoder.formant = 1.2                 # shift the synthesis bands (1.0 = none)
#   Vocoder.attack = 5; Vocoder.release = 80   # ms
#   Vocoder.dry_wet = 1.0                 # 0 = your voice only, 1 = vocoded only
#   Vocoder.hf = 0.25                     # the voice's highs (s, t, f) mixed in
#   Vocoder.freeze = true                 # hold the spectrum
#   Vocoder.carrier = :saw                # :saw, :square, :saw_noise, :psg (require "psg": PSG plays the carrier)
#   Vocoder.carrier_mix = 0.0             # the plain synth, mixed in (to hear it without a voice)
#   Vocoder.level = 2.0                   # output gain
#   Vocoder.levels                        # => [0.0..1.0] per band, for drawing
#   Vocoder.fallback = true               # no voice on IN 1 (off or silent 300 ms): the keys play the carrier itself
#   Vocoder.synth_mode?                   # true while that is so
module Vocoder
  CARRIERS = { saw: 0, square: 1, saw_noise: 2, psg: 3 }
  $vocoder_bands = 16

  def self.dry_wet=(x);     _param(0, x.to_f); end
  def self.attack=(ms);     _param(1, ms.to_f); end
  def self.release=(ms);    _param(2, ms.to_f); end
  def self.hf=(x);          _param(3, x.to_f); end
  def self.formant=(x);     _param(4, x.to_f); end
  def self.freeze=(on);     _param(5, on ? 1.0 : 0.0); end
  def self.carrier_mix=(x); _param(7, x.to_f); end
  def self.noise=(x);       _param(8, x.to_f); end
  def self.input_gain=(x);  _param(9, x.to_f); end
  def self.level=(x);       _param(10, x.to_f); end
  def self.fallback=(on);   _param(11, on ? 1.0 : 0.0); end

  def self.carrier=(name)
    id = CARRIERS[name]
    raise ArgumentError, "Vocoder.carrier: :saw, :square, :saw_noise or :psg" unless id
    _param(6, id.to_f)
  end

  def self.bands=(n)
    $vocoder_bands = _bands(n)
  end

  def self.bands
    $vocoder_bands
  end

  # note with velocity 0.0 = off (as Vibe.on_note gives it)
  def self.note(n, velocity)
    if velocity > 0
      note_on(n, velocity)
    else
      note_off(n)
    end
  end
end
