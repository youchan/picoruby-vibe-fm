# picoruby-synth: require "synth" -- a polyphonic synth node for the audio graph (picoruby-vibe's Vibe::Audio).
MRuby::Gem::Specification.new('picoruby-synth') do |spec|
  spec.license = 'MIT'
  spec.author  = 'youchan'
  spec.summary = 'Polyphonic virtual-analog synth node (2 oscillators, sub, noise; LP/BP/HP filter with its envelope; amp ADSR; LFO) for VIBE FM'
  spec.cc.include_paths << "#{dir}/include"
  spec.add_dependency 'picoruby-vibe'
end
