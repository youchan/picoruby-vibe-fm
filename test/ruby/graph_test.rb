# Audio graph test: IN 1 (voice) + Synth -> Vocoder, PSG::Source, both into a Mixer -> out. Channel 1's notes go to
# the synth, channel 2's to the PSG, routed in C. A loop is refused.
# sh scripts/build.sh test/ruby/graph_test.rb   (wasmtest: test/ruby/graph_test.json, a voice on IN 1)
require "vibe"
require "synth"
require "vocoder"
require "psg"
require "mixer"

synth = Synth.new(wave: :saw)
synth.cutoff = 5000
voc = Vocoder.new(modulator: Vibe::Input[1], carrier: synth)
psg = PSG::Source.new
mix = Mixer.new(daw: true)
mix.add(voc, name: "VOCODER")
mix.add(psg, level: 0.6, pan: 0.3, name: "PSG")
Vibe::Audio.output = mix
Vibe::MIDI.route(1, synth)
Vibe::MIDI.route(2, psg)

log = []
begin
  synth.connect(0, mix)        # synth <- mix <- voc <- synth: a loop
  log << "loop accepted?!"
rescue ArgumentError => e
  log << "loop refused: #{e.message}"
end

Vibe.on_note { |n, v, ch| log << "note #{n} #{v.round(2)} ch #{ch}"; log.shift if log.size > 8 }

Vibe.on_frame do
  s = Vibe::Screen
  s.clear
  s.text("GRAPH TEST", 12, 8, :med, 0xCC342D)
  s.text(voc.synth_mode? ? "synth mode" : "vocoder", 468, 10, :small, 0x8A93A6, :right)
  lv = voc.levels
  lv.each_with_index { |l, i| h = (l * 600).to_i; h = 100 if h > 100; s.rect(12 + i * 28, 140 - h, 24, h, 0xFF6A1A) }
  mix.channels.each_with_index { |c, i| s.text("#{c.name} #{c.meter.round(2)}", 12 + i * 160, 150) }
  log.each_with_index { |l, i| s.text(l, 12, 176 + i * 18) }
end

Vibe.run
