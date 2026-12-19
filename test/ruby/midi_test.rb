# MIDI test: notes in (with channel) are echoed out an octave up on channel 2, a CC is answered, SysEx in is
# shown, the clock goes out at 132 BPM, and a SysEx identity request is sent.
# sh scripts/build.sh test/ruby/midi_test.rb
require "vibe"

log = []
add = lambda { |s| log << s; log.shift if log.size > 12 }

Vibe::MIDI.tempo = 132
Vibe::MIDI.clock_out = true
add.call("tempo #{Vibe::MIDI.tempo}")
add.call("sysex out #{Vibe::MIDI.sysex([0xF0, 0x7E, 0x7F, 0x06, 0x01, 0xF7])}")

Vibe.on_note do |note, vel, ch|
  add.call("note #{note} vel #{vel.round(2)} ch #{ch}")
  if vel > 0
    Vibe::MIDI.note_on(note + 12, (vel * 127).to_i, 2)
  else
    Vibe::MIDI.note_off(note + 12, 0, 2)
  end
end
Vibe.on_cc { |cc, v, ch| add.call("cc #{cc}=#{v} ch #{ch}"); Vibe::MIDI.cc(cc, 127 - v, ch) }
Vibe.on_pitchbend { |v, ch| add.call("bend #{v} ch #{ch}") }
Vibe.on_program { |p, ch| add.call("program #{p} ch #{ch}") }
Vibe.on_sysex { |b| add.call("sysex in #{b.size} bytes, first #{b.getbyte(0) rescue '?'}") }
Vibe.on_transport { |playing| add.call("transport #{playing ? 'PLAY' : 'STOP'}") }
Vibe.on_tempo { |bpm| add.call("host tempo #{bpm}") }

Vibe.on_frame do
  s = Vibe::Screen
  s.clear
  s.text("MIDI TEST", 12, 8, :med, 0xCC342D)
  t = Vibe.transport
  s.text("host #{t.host?} play #{t.playing?} bpm #{t.bpm.round(1)} beat #{t.beat.round(2)}", 468, 10, :small, 0x8A93A6, :right)
  log.each_with_index { |l, i| s.text(l, 12, 40 + i * 20) }
end

Vibe.run
