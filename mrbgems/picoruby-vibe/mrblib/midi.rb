# SPDX-License-Identifier: MIT - Copyright (c) 2026 youchan. picoruby-vibe-fm.
#
# MIDI for require "vibe". Channels are 1..16 here (as on a synth's display), values 0..127.
#
#   Vibe::MIDI.note_on(60, 100, 1); Vibe::MIDI.note_off(60, 0, 1)
#   Vibe::MIDI.cc(74, 64, 1); Vibe::MIDI.program(5, 1); Vibe::MIDI.pitchbend(-8192..8191, 1)
#   Vibe::MIDI.send(0xB0, 7, 100)            # any 1..3-byte message
#   Vibe::MIDI.sysex([0xF0, 0x7E, 0x7F, 0x06, 0x01, 0xF7])   # or a String of bytes
#   Vibe::MIDI.clock_out = true; Vibe::MIDI.tempo = 128; Vibe::MIDI.start / .stop
#   Vibe.on_cc { |cc, value, channel| }; Vibe.on_program { |program, channel| }
#   Vibe.on_pitchbend { |value, channel| }; Vibe.on_aftertouch { |value, channel| }
#   Vibe.on_sysex { |bytes| }                # a String, F0 ... F7
#   Vibe.on_transport { |playing| }; Vibe.on_tempo { |bpm| }
#   t = Vibe.transport                       # t.playing?, t.bpm, t.beat, t.bar_start, t.sig, t.loop? ...
module Vibe
  module MIDI
    def self.ch(channel)
      c = channel.to_i - 1
      raise ArgumentError, "MIDI channel 1..16" if c < 0 || c > 15
      c
    end

    def self.send(status, d1 = 0, d2 = 0)
      _send(status, d1, d2)
    end

    def self.note_on(note, velocity = 100, channel = 1)
      _send(0x90 | ch(channel), note, velocity)
    end

    def self.note_off(note, velocity = 0, channel = 1)
      _send(0x80 | ch(channel), note, velocity)
    end

    def self.cc(number, value, channel = 1)
      _send(0xB0 | ch(channel), number, value)
    end

    def self.program(number, channel = 1)
      _send(0xC0 | ch(channel), number, 0)
    end

    def self.aftertouch(value, channel = 1)
      _send(0xD0 | ch(channel), value, 0)
    end

    # value -8192..8191 (0 = centre)
    def self.pitchbend(value, channel = 1)
      v = value + 8192
      v = 0 if v < 0
      v = 16383 if v > 16383
      _send(0xE0 | ch(channel), v & 0x7F, v >> 7)
    end

    def self.all_notes_off(channel = 1)
      cc(123, 0, channel)
    end

    def self.sysex(bytes)
      _send_sysex(bytes)
    end

    def self.start
      transport_out(true)
    end

    def self.stop
      transport_out(false)
    end
  end

  class Transport
    attr_reader :bpm, :sig_num, :sig_den, :beat, :bar_start, :loop_start, :loop_end

    def initialize(a)
      @has = a[0]
      @playing = a[1]
      @bpm = a[2]
      @sig_num = a[3]
      @sig_den = a[4]
      @beat = a[5]
      @bar_start = a[6]
      @loop = a[7]
      @loop_start = a[8]
      @loop_end = a[9]
    end

    def host?;    @has;     end      # false: no host clock (the firmware's own tempo)
    def playing?; @playing; end
    def loop?;    @loop;    end
    def sig;      [@sig_num, @sig_den]; end
  end

  def self.transport
    Transport.new(_transport)
  end

  $vibe_cc = nil
  $vibe_program = nil
  $vibe_pitchbend = nil
  $vibe_aftertouch = nil
  $vibe_sysex = nil
  $vibe_transport = nil
  $vibe_tempo = nil

  def self.on_cc(&b);         $vibe_cc = b;         end
  def self.on_program(&b);    $vibe_program = b;    end
  def self.on_pitchbend(&b);  $vibe_pitchbend = b;  end
  def self.on_aftertouch(&b); $vibe_aftertouch = b; end
  def self.on_sysex(&b);      $vibe_sysex = b;      end
  def self.on_transport(&b);  $vibe_transport = b;  end
  def self.on_tempo(&b);      $vibe_tempo = b;      end

  # a raw MIDI message (VIBE_EV_MIDI) to the parsed handlers
  def self.dispatch_midi(st, d1, d2)
    $vibe_midi.call(st, d1, d2) if $vibe_midi
    ch = (st & 0x0F) + 1
    case st & 0xF0
    when 0xB0 then $vibe_cc.call(d1, d2, ch) if $vibe_cc
    when 0xC0 then $vibe_program.call(d1, ch) if $vibe_program
    when 0xD0 then $vibe_aftertouch.call(d1, ch) if $vibe_aftertouch
    when 0xE0 then $vibe_pitchbend.call(((d2 << 7) | d1) - 8192, ch) if $vibe_pitchbend
    end
  end
end
