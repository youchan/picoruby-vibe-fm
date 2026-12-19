# SPDX-License-Identifier: MIT - Copyright (c) 2026 youchan. picoruby-vibe-fm.
#
# PSG::Source: PicoRuby's PSG engine as a node of the audio graph (picoruby-vibe's Vibe::Audio).
#
#   psg = PSG::Source.new                  # starts the engine (PSG::Driver.new) – one PSG
#   mixer.add(psg)                         # or as a vocoder's carrier
#   Vibe::MIDI.route(2, psg)               # notes take its three tone channels in turn
#   psg.driver.voice_write(0, PSG.note_to_period(60), 0, 15, 1)   # or the whole Driver API
#   psg.volume = 13                        # the routed notes' volume 0..15
module PSG
  class Source < Vibe::Node
    attr_reader :driver

    def initialize
      super("psg")
      @driver = Driver.new
    end

    def volume=(v)
      param(0, v)
    end
  end
end
