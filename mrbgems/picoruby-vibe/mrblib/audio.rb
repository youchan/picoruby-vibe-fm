# SPDX-License-Identifier: MIT - Copyright (c) 2026 youchan. picoruby-vibe-fm.
#
# The audio graph for require "vibe": nodes (Synth, PSG::Source, Vocoder, Mixer, the inputs) wired from Ruby, run in
# the audio flow. Up to 16 nodes.
#
#   mic   = Vibe::Input[1]                 # IN 1 (Vibe::Input[2]: IN 2)
#   synth = Synth.new
#   voc   = Vocoder.new(modulator: mic, carrier: synth)
#   mix   = Mixer.new
#   mix.add(voc); mix.add(PSG::Source.new, level: 0.5)
#   Vibe::Audio.output = mix
#   Vibe::MIDI.route(1, synth)             # channel 1's notes (the keys too) to the synth, straight from C
#   Vibe::MIDI.thru(1, 1)                  # ... and out of MIDI OUT on channel 1 (nil: off)
module Vibe
  class Node
    attr_reader :index

    def initialize(type)
      @index = Vibe::Audio._new(type)
    end

    # input slot <- another node (nil: disconnected); a loop raises ArgumentError
    def connect(slot, node)
      Vibe::Audio._connect(@index, slot, node ? node.index : -1)
      self
    end

    def note_on(note, velocity = 0.8)
      Vibe::Audio._cmd(@index, 1, note, velocity.to_f)
    end

    def note_off(note)
      Vibe::Audio._cmd(@index, 2, note, 0.0)
    end

    # velocity 0.0 = off, as Vibe.on_note gives it
    def note(n, velocity)
      velocity > 0 ? note_on(n, velocity) : note_off(n)
    end

    def bend(semitones)
      Vibe::Audio._cmd(@index, 3, 0, semitones.to_f)
    end

    def all_off
      Vibe::Audio._cmd(@index, 4, 0, 0.0)
    end

    def param(id, value)
      Vibe::Audio._cmd(@index, 0, id, value.to_f)
    end
  end

  class InputNode < Node
    def initialize(n)
      @index = Vibe::Audio._input(n)
    end
  end

  module Input
    $vibe_inputs = [nil, nil]

    def self.[](n)
      raise ArgumentError, "Vibe::Input[1] or [2]" unless n == 1 || n == 2
      $vibe_inputs[n - 1] ||= InputNode.new(n)
    end
  end

  module Audio
    $vibe_audio_out = nil

    def self.output=(node)
      $vibe_audio_out = node
      _output(node ? node.index : -1)
    end

    def self.output
      $vibe_audio_out
    end
  end

  module MIDI
    # notes (and pitch bend) of a MIDI channel 1..16 to a node – the keys play channel 1. Several nodes may listen.
    def self.route(channel, node)
      _route(ch(channel), node.index)
    end

    def self.unroute(channel)
      _unroute(ch(channel))
    end

    # a channel's notes (and bend) also go out of MIDI OUT on out_channel (nil: not any more) – to play an
    # external synth, whose sound may come back on IN 2 as a carrier
    def self.thru(channel, out_channel = channel)
      _route_out(ch(channel), out_channel ? ch(out_channel) : -1)
    end
  end
end
