# picoruby-vocoder: a channel vocoder (Q15 fixed-point hot path, no libm, no heap) for the mruby/c VM.
# The engine is ports/common/vocoder.c + include/vocoder.h (from fm1-vocoder); the Ruby binding
# (src/mrubyc/) and the VIBE port (ports/vibe/) follow.
MRuby::Gem::Specification.new('picoruby-vocoder') do |spec|
  spec.license = 'MIT'
  spec.author  = 'youchan'
  spec.summary = 'Channel vocoder (audio input as modulator), on the mruby/c VM'
  spec.cc.include_paths << "#{dir}/include"
end
