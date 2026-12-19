# SPDX-License-Identifier: MIT - Copyright (c) 2026 youchan. picoruby-vibe-fm.
#
# require "mixer": a stereo mixer node for the audio graph – up to 8 channels.
#
#   mix = Mixer.new(daw: true)             # daw: its channels become the DAW's mixer parameters (SDK 11)
#   ch  = mix.add(voc, level: 1.0, pan: 0.0, name: "VOCODER")
#   mix.add(psg, level: 0.5)
#   ch.level = 0.8; ch.pan = -0.3; ch.mute = true; ch.solo = true; ch.meter   # or mix[0].level = ...
#   mix.master = 0.9
#   Vibe::Audio.output = mix
# daw: true must be declared before Vibe.run (the parameters are known at start), on one mixer only.
class Mixer < Vibe::Node
  class Channel
    attr_reader :mixer, :index, :node, :name, :level, :pan

    def initialize(mixer, index, node, name)
      @mixer = mixer; @index = index; @node = node; @name = name
      @level = 1.0; @pan = 0.0; @mute = false; @solo = false
      @params = nil
    end

    def daw_params(p)
      @params = p
    end

    def level=(x); @level = x.to_f; @mixer.param(0 * 16 + @index, @level); daw(0, @level); end
    def pan=(x);   @pan = x.to_f;   @mixer.param(1 * 16 + @index, @pan);   daw(1, @pan);   end
    def mute=(on); @mute = on;      @mixer.param(2 * 16 + @index, on ? 1 : 0); daw(2, on ? 1.0 : 0.0); end
    def solo=(on); @solo = on;      @mixer.param(3 * 16 + @index, on ? 1 : 0); daw(3, on ? 1.0 : 0.0); end
    def mute?; @mute; end
    def solo?; @solo; end

    def meter
      @mixer._meter(@mixer.index, @index)
    end

    # the DAW moved parameter `field` (0 level, 1 pan, 2 mute, 3 solo)
    def from_daw(field, v)
      case field
      when 0 then @level = v; @mixer.param(@index, v)
      when 1 then @pan = v;   @mixer.param(16 + @index, v)
      when 2 then @mute = v > 0.5; @mixer.param(32 + @index, @mute ? 1 : 0)
      when 3 then @solo = v > 0.5; @mixer.param(48 + @index, @solo ? 1 : 0)
      end
    end

    def daw(field, v)
      @params[field].value = v if @params
    end
  end

  attr_reader :channels, :master

  def initialize(daw: false)
    super("mixer")
    @channels = []
    @daw = daw
    @master = 1.0
    @select = nil
  end

  def add(node, level: 1.0, pan: 0.0, name: nil)
    i = @channels.size
    raise ArgumentError, "Mixer: 8 channels at most" if i >= 8
    ch = Channel.new(self, i, node, name || "CH #{i + 1}")
    @channels << ch
    connect(i, node)
    if @daw
      n = i + 1
      p = [Vibe.param("mix_#{n}_level", "#{ch.name} Level", 0.0, 1.0, level.to_f),
           Vibe.param("mix_#{n}_pan", "#{ch.name} Pan", -1.0, 1.0, pan.to_f),
           Vibe.param("mix_#{n}_mute", "#{ch.name} Mute", 0.0, 1.0, 0.0, "", 2),
           Vibe.param("mix_#{n}_solo", "#{ch.name} Solo", 0.0, 1.0, 0.0, "", 2)]
      ch.daw_params(p)
      p.each_with_index { |prm, field| Vibe.param_hook(prm.index) { |v| ch.from_daw(field, v) } }
    end
    ch.level = level
    ch.pan = pan
    ch
  end

  def [](i)
    @channels[i]
  end

  def master=(x)
    @master = x.to_f
    param(4 * 16, @master)
  end

  def clip=(on)
    param(5 * 16, on ? 1 : 0)
  end
end
