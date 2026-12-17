# picoruby-vibe: require "vibe" -- the VIBE FM's notes, knobs, pads, buttons, lights, display and DAW parameters
# for Ruby on the mruby/c VM. C side: src/vibe.c (include/pvf_vibe.h is what port/vibe/main.c calls);
# Ruby side: mrblib/vibe.rb. Built by scripts/build.sh.
MRuby::Gem::Specification.new('picoruby-vibe') do |spec|
  spec.license = 'MIT'
  spec.author  = 'youchan'
  spec.summary = 'VIBE FM controls, display and parameters, on the mruby/c VM'
  spec.cc.include_paths << "#{dir}/include"
end
