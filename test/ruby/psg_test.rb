# PSG test: a C major arpeggio on PicoRuby's PSG engine, alone (0-1.2 s), then as the vocoder's carrier.
# sh scripts/build.sh test/ruby/psg_test.rb
require "psg"
require "vocoder"

d = PSG::Driver.new
d.set_timbre(0, PSG::Driver::TIMBRES[:square]) rescue nil
puts "PSG on: #{PSG.note_to_period(60)}"
[60, 64, 67, 72].each do |note|
  d.voice_write(0, PSG.note_to_period(note), 0, 15, 1)
  sleep_ms 250
end
d.voice_write(0, 0, 0, 0, 0)
puts "PSG as the carrier"
Vocoder.start
Vocoder.carrier = :psg
d.voice_write(0, PSG.note_to_period(48), 0, 15, 1)
d.voice_write(1, PSG.note_to_period(55), 0, 15, 1)
sleep_ms 1500
puts "done"
