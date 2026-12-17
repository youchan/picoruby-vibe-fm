# require "vibe" test: notes, knob 1, pads, a DAW parameter, drawing on frames.
# sh scripts/build.sh test/ruby/vibe_test.rb
require "vibe"

level = Vibe.param(:level, "Level", 0.0, 1.0, 0.5, "%")
last = "-"
log = []

Vibe.on_note do |note, vel|
  last = vel > 0 ? "note #{note} vel #{vel}" : "note #{note} off"
  log << last
  log.shift if log.size > 6
end

Vibe.on_knob(1) do |delta|
  level.value = level.value + delta * 0.05
end

Vibe.on_pad do |pad, vel, down|
  Vibe::Pad.led(pad, 0xFF6A1A, down ? 1.0 : 0.0)
  log << "pad #{pad} #{down ? 'down' : 'up'}"
  log.shift if log.size > 6
end

Vibe.on_frame do
  s = Vibe::Screen
  s.clear(0x0B1220)
  s.text("PicoRuby on VIBE", 12, 8, :med, 0xCC342D)
  s.text("frame #{Vibe.frame_count}", 468, 10, :small, 0x8A93A6, :right)
  s.text("LEVEL", 12, 50, :small, 0x8A93A6)
  s.round(12, 70, 456, 20, 4, 0x24314A)
  s.round(12, 70, (456 * level.value).to_i, 20, 4, 0x6EE7A8)
  s.text(last, 240, 110, :big, 0xE6EAF2, :center)
  log.each_with_index { |l, i| s.text(l, 12, 160 + i * 18) }
  Vibe::Knob.ring(1, level.value)
end

puts "booted"
Vibe.run
