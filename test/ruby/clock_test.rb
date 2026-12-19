# MIDI clock test: START, then 24 PPQ at 125 BPM (20 ms apart in build/test-clock/midi.json)
require "vibe"
Vibe::MIDI.tempo = 125
Vibe::MIDI.clock_out = true
Vibe::MIDI.start
Vibe.run
