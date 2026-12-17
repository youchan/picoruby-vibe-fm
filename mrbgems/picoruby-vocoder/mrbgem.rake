# picoruby-vocoder: require "vocoder" -- a channel vocoder for the mruby/c VM.
#   ports/common/vocoder.c + include/vocoder.h   the engine (Q15 samples, Q28 coefficients; no libm, no heap)
#   ports/vibe/vocoder_vibe.c                    VIBE FM: audio input = modulator, a polyphonic synth = carrier
#   src/vocoder_rb.c + mrblib/vocoder.rb         the Ruby API
#   test/host/                                   host tests (make run, make coef)
MRuby::Gem::Specification.new('picoruby-vocoder') do |spec|
  spec.license = 'MIT'
  spec.author  = 'youchan'
  spec.summary = 'Channel vocoder (audio input as modulator), on the mruby/c VM'
  spec.cc.include_paths << "#{dir}/include"
end
