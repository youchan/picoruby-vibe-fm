# SPDX-License-Identifier: MIT - Copyright (c) 2026 youchan. picoruby-vibe-fm.
#
# The MIDI router, with the API of MIDoRI / picoruby-midi (Toshio Maki): routes are followed in C, without Ruby.
#
#   MIDI.route(:keys, synth)                              # sources: :keys, :midi_in, :host (the DAW), :all, :clock
#   MIDI.route(:midi_in, psg, channel: 2)                 # channel: 1..16, an Array of them, or nil (all)
#   MIDI.route(:keys, :midi_out, to_channel: 3)           # MIDI thru, onto channel 3
#   MIDI.route(:clock, :midi_out)                         # the firmware's MIDI clock out (Vibe::MIDI.tempo =)
#   r = MIDI.route(:midi_in, synth, types: [:note, :bend])
#   r.filter { |m| m.note += 12 if m.note?; m }           # in Ruby: change, drop (nil) or multiply ([m1, m2])
#   r.unroute; MIDI.unroute(:keys); MIDI.unroute(:keys, synth); MIDI.unroute_all
#   dev = MIDI::Device.new(:midi_out, channel: 1)          # or MIDI::Device.new(synth)
#   dev.trigger(60, 100, duration: 250)                   # note on, and off 250 ms later
#   dev.note_on(60, 100); dev.note_off(60); dev.cc(74, 64); dev.program(3); dev.bend(-8192..8191)
module MIDI
  SOURCES = { keys: 1, midi_in: 2, host: 4, all: 7, clock: 8 }
  TYPES = { note: 1, poly_aftertouch: 2, cc: 4, program: 8, aftertouch: 16, bend: 32 }
  $midi_routes = []

  def self.channel_mask(channel)
    return 0xFFFF if channel.nil?
    list = channel.is_a?(Array) ? channel : [channel]
    m = 0
    list.each do |c|
      raise ArgumentError, "MIDI channel 1..16" if c < 1 || c > 16
      m |= 1 << (c - 1)
    end
    m
  end

  def self.types_mask(types)
    return 63 if types.nil?
    m = 0
    types.each do |t|
      b = TYPES[t]
      raise ArgumentError, "MIDI types: #{TYPES.keys.inspect}" unless b
      m |= b
    end
    m
  end

  def self.dst_of(to)
    return -1 if to == :midi_out
    return to.index if to.is_a?(Vibe::Node)
    raise ArgumentError, "MIDI.route: to a node (Synth, PSG::Source ...) or :midi_out"
  end

  class Route
    attr_reader :id, :from, :to

    def initialize(id, from, to)
      @id = id; @from = from; @to = to; @filter = nil
    end

    # a block for each message: return it (changed or not), nil to drop it, or an Array of messages
    def filter(&block)
      @filter = block
      MIDI._filter(@id, block ? true : false)
      self
    end

    def run_filter(m)
      out = @filter.call(m)
      return if out.nil?
      (out.is_a?(Array) ? out : [out]).each { |x| MIDI._deliver(@id, x.status, x.data1, x.data2) if x }
    end

    def unroute
      MIDI._unroute(@id)
      MIDI.forget(self)
      nil
    end
  end

  def self.route(from, to, channel: nil, to_channel: nil, types: nil)
    src = SOURCES[from]
    raise ArgumentError, "MIDI.route: from :keys, :midi_in, :host, :all or :clock" unless src
    tc = to_channel ? to_channel - 1 : -1
    r = Route.new(_route(src, dst_of(to), channel_mask(channel), tc, types_mask(types)), from, to)
    $midi_routes << r
    r
  end

  # (mruby/c's Array has no find / select / delete_if: plain loops)
  def self.forget(route)
    kept = []
    $midi_routes.each { |r| kept << r unless r.id == route.id }
    $midi_routes = kept
  end

  def self.unroute(from, to = nil)
    gone = []
    $midi_routes.each { |r| gone << r if r.from == from && (to.nil? || r.to == to) }
    gone.each { |r| r.unroute }
    nil
  end

  def self.unroute_all
    gone = []
    $midi_routes.each { |r| gone << r }
    gone.each { |r| r.unroute }
    nil
  end

  def self.routes
    $midi_routes
  end

  def self._run_filter(id, st, d1, d2)
    $midi_routes.each { |r| r.run_filter(Message.new(st, d1, d2)) if r.id == id }
  end

  # one channel message
  class Message
    attr_accessor :status, :data1, :data2

    def initialize(status, data1 = 0, data2 = 0)
      @status = status; @data1 = data1; @data2 = data2
    end

    def type
      case @status & 0xF0
      when 0x80 then :note_off
      when 0x90 then @data2 == 0 ? :note_off : :note_on
      when 0xA0 then :poly_aftertouch
      when 0xB0 then :cc
      when 0xC0 then :program
      when 0xD0 then :aftertouch
      when 0xE0 then :bend
      end
    end

    def note?;     t = type; t == :note_on || t == :note_off; end
    def note_on?;  type == :note_on;  end
    def note_off?; type == :note_off; end
    def channel;   (@status & 15) + 1; end
    def channel=(c); @status = (@status & 0xF0) | ((c - 1) & 15); end
    def note;      @data1; end
    def note=(n);  @data1 = n < 0 ? 0 : (n > 127 ? 127 : n); end
    def velocity;  @data2; end
    def velocity=(v); @data2 = v < 0 ? 0 : (v > 127 ? 127 : v); end
    def number;    @data1; end
    def value;     type == :bend ? ((@data2 << 7) | @data1) - 8192 : @data2; end
    def dup;       Message.new(@status, @data1, @data2); end
    def to_s;      "#{type} ch#{channel} #{@data1} #{@data2}"; end
  end

  # a destination to play: MIDI::Device.new(:midi_out, channel: 1) or MIDI::Device.new(synth)
  class Device
    attr_reader :to, :channel

    def initialize(to, channel: 1)
      @dst = MIDI.dst_of(to)
      @to = to
      @channel = channel
    end

    def st(base)
      base | ((@channel - 1) & 15)
    end

    def note_on(note, velocity = 100);  MIDI._send_to(@dst, st(0x90), note, velocity); end
    def note_off(note, velocity = 0);   MIDI._send_to(@dst, st(0x80), note, velocity); end
    def cc(number, value);              MIDI._send_to(@dst, st(0xB0), number, value); end
    def program(number);                MIDI._send_to(@dst, st(0xC0), number, 0); end

    def bend(value)
      v = value + 8192
      v = 0 if v < 0
      v = 16383 if v > 16383
      MIDI._send_to(@dst, st(0xE0), v & 0x7F, v >> 7)
    end

    # note on now, off after duration ms (on the audio timeline)
    def trigger(note, velocity = 100, duration: 200)
      MIDI._send_to(@dst, st(0x90), note, velocity, duration)
    end
  end
end
