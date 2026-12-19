# picoruby-vocoder: require "vocoder" -- a channel vocoder node for the audio graph (picoruby-vibe's Vibe::Audio).
#   ports/common/vocoder.c + include/vocoder.h   the engine (Q15 samples, Q28 coefficients; no libm, no heap)
#   ports/vibe/vocoder_vibe.c                    the node: modulator and carrier inputs, synth-mode fallback
#   src/vocoder_rb.c + mrblib/vocoder.rb         the Ruby class Vocoder
#   test/host/                                   host tests (make run, make coef)
MRuby::Gem::Specification.new('picoruby-vocoder') do |spec|
  spec.license = 'MIT'
  spec.author  = 'youchan'
  spec.summary = 'Channel vocoder node (a voice shapes a carrier), on the mruby/c VM'
  spec.cc.include_paths << "#{dir}/include"
  spec.add_dependency 'picoruby-vibe'
end
