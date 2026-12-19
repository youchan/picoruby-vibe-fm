# picoruby-mixer: require "mixer" -- a stereo mixer node for the audio graph (picoruby-vibe's Vibe::Audio), with
# its channels as the DAW's mixer parameters (SDK 11: mix_<n>_level / _pan / _mute / _solo).
MRuby::Gem::Specification.new('picoruby-mixer') do |spec|
  spec.license = 'MIT'
  spec.author  = 'youchan'
  spec.summary = 'Stereo mixer node (level, pan, mute, solo; DAW mixer parameters) for VIBE FM'
  spec.cc.include_paths << "#{dir}/include"
  spec.add_dependency 'picoruby-vibe'
end
