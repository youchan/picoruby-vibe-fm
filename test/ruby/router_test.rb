# MIDI router test (MIDoRI-style API): keys -> synth; MIDI in ch 1 -> MIDI OUT on ch 3 (thru with a remap);
# MIDI in ch 2 -> PSG through a Ruby filter (an octave up, plus a fifth); a triggered note on MIDI OUT ch 5 that
# goes off 300 ms later; the clock out. sh scripts/build.sh test/ruby/router_test.rb (+ router_test.json)
require "vibe"
require "synth"
require "psg"
require "mixer"

synth = Synth.new
psg = PSG::Source.new
mix = Mixer.new
mix.add(synth)
mix.add(psg)
Vibe::Audio.output = mix

log = []
add = lambda { |t| log << t; log.shift if log.size > 12 }

MIDI.route(:keys, synth)
MIDI.route(:midi_in, :midi_out, channel: 1, to_channel: 3)
r = MIDI.route(:midi_in, psg, channel: 2, types: [:note])
r.filter do |m|
  add.call("filter #{m.to_s}")
  m.note += 12
  fifth = m.dup
  fifth.note += 7
  add.call("  -> #{m.to_s}, #{fifth.to_s}")
  [m, fifth]
end
Vibe::MIDI.tempo = 120
MIDI.route(:clock, :midi_out)
dev = MIDI::Device.new(:midi_out, channel: 5)
add.call("routes #{MIDI.routes.size}")

Vibe.on_note { |n, v, ch| add.call("note #{n} #{v.round(2)} ch #{ch}") }
Vibe.on_pad { |p, v, down| dev.trigger(60 + p, 100, duration: 300) if down }

Vibe.on_frame do
  s = Vibe::Screen
  s.clear
  s.text("ROUTER TEST", 12, 8, :med, 0xCC342D)
  s.text("synth #{mix[0].meter.round(2)} psg #{mix[1].meter.round(2)}", 468, 10, :small, 0x8A93A6, :right)
  log.each_with_index { |l, i| s.text(l, 12, 40 + i * 20) }
end

Vibe.run
