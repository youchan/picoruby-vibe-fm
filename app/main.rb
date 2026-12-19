# PicoRuby VIBE FM: a vocoder wired from Ruby.
#
#   IN 1 (a voice) + carrier -> Vocoder -+
#                                        +-> Mixer -> out      (the mixer's channels are DAW parameters)
#   MIDI channel 2 -> PSG ---------------+
#
#   keys / MIDI ch 1  play the carrier; sing or talk into IN 1
#   encoders 1-4      formant, release, dry/wet, bands
#   pads 1-3          carrier: the synth with a saw, square or triangle wave
#   pad 4             carrier: the PSG (PicoRuby's chip sound)
#   pad 5             carrier: an external synth – the keys go out of MIDI OUT (ch 1), its sound comes back on IN 2
#   pad 6             freeze the spectrum
#   no audio input at all (the browser before "Audio input"): the keys play the carrier itself (synth mode)
require "vibe"
require "synth"
require "vocoder"
require "psg"
require "mixer"

synth = Synth.new(wave: :saw)
synth.cutoff = 6000
synth.release = 0.2
psg = PSG::Source.new
Vibe::Input[1].mode = :mic             # a microphone on IN 1 (:line for a line-level source)
voc = Vocoder.new(modulator: Vibe::Input[1], carrier: synth)
voc.bands = 16

mix = Mixer.new(daw: true)
mix.add(voc, name: "VOCODER")
mix.add(psg, level: 0.6, name: "PSG")
Vibe::Audio.output = mix

formant = Vibe.param(:formant, "Formant", 0.5, 2.0, 1.0)
release = Vibe.param(:release, "Release", 10.0, 500.0, 60.0, "ms")
dry_wet = Vibe.param(:dry_wet, "Dry/Wet", 0.0, 1.0, 1.0)
bands   = Vibe.param(:bands, "Bands", 4.0, 20.0, 16.0, "", 17)

CARRIERS = [:saw, :square, :triangle, :psg, :external]
LABELS = { saw: "SAW", square: "SQUARE", triangle: "TRI", psg: "PSG", external: "EXT SYNTH (IN 2)" }
carrier = :saw

# where channel 1 (the keys) goes, and what the vocoder hears as its carrier
select_carrier = lambda do |c|
  carrier = c
  Vibe::MIDI.unroute(1)
  synth.all_off
  psg.all_off
  case c
  when :psg
    voc.carrier = psg
    Vibe::MIDI.route(1, psg)
  when :external
    voc.carrier = Vibe::Input[2]
    Vibe::MIDI.thru(1, 1)              # the keys play the external synth over MIDI OUT
  else
    synth.wave = c
    voc.carrier = synth
    Vibe::MIDI.route(1, synth)
  end
end
select_carrier.call(:saw)
Vibe::MIDI.route(2, psg)               # MIDI channel 2 plays the PSG on its own mixer channel

apply = lambda do
  voc.formant = formant.value
  voc.release = release.value
  voc.dry_wet = dry_wet.value
  n = bands.value.to_i
  voc.bands = n if n != voc.bands
end
apply.call

Vibe.controls("VOCODER", [
  ["KEYS", "play the carrier (sing into IN 1)"],
  ["ENCODER 1", "formant shift"],
  ["ENCODER 2", "release"],
  ["ENCODER 3", "dry / wet"],
  ["ENCODER 4", "bands (4-20)"],
  ["PADS 1-3", "carrier: synth saw, square, triangle"],
  ["PAD 4", "carrier: PSG"],
  ["PAD 5", "carrier: external synth (MIDI OUT ch 1 -> IN 2)"],
  ["PAD 6", "freeze the spectrum"],
  ["MIDI CH 2", "the PSG on its own"],
  ["NO INPUT", "audio input off: the keys play the carrier"],
  ["HOME", "this overview"]
])

Vibe.on_knob(1) { |d| formant.value = formant.value + d * 0.02; apply.call }
Vibe.on_knob(2) { |d| release.value = release.value + d * 5; apply.call }
Vibe.on_knob(3) { |d| dry_wet.value = dry_wet.value + d * 0.02; apply.call }
Vibe.on_knob(4) { |d| bands.value = bands.value + d; apply.call }
Vibe.on_param { |i, v| apply.call if i < 4 }

Vibe.on_pad do |pad, vel, down|
  next unless down
  if pad < 5
    select_carrier.call(CARRIERS[pad])
  elsif pad == 5
    voc.freeze = !voc.frozen?
  end
end

Vibe.on_frame do
  s = Vibe::Screen
  s.clear(0x0B1220)
  s.text("VOCODER", 12, 8, :med, 0xCC342D)
  if voc.synth_mode?
    s.text("NO INPUT: synth mode", 468, 10, :small, 0xFFB020, :right)
  else
    s.text("IN 1: vocoder", 468, 10, :small, 0x6EE7A8, :right)
  end

  levels = voc.levels
  n = levels.size
  w = 456 / n
  levels.each_with_index do |l, i|
    h = (l * 600).to_i
    h = 160 if h > 160
    s.rect(12 + i * w, 44, w - 2, 160, 0x161F33)
    s.rect(12 + i * w, 204 - h, w - 2, h, voc.frozen? ? 0x6AA8FF : 0xFF6A1A) if h > 0
  end

  vals = [["FORMANT", formant.value.round(2)], ["RELEASE", release.value.to_i], ["DRY/WET", dry_wet.value.round(2)], ["BANDS", n]]
  vals.each_with_index do |(name, v), i|
    s.text(name, 12 + i * 116, 214, :small, 0x8A93A6)
    s.text(v.to_s, 12 + i * 116, 230, :med, 0xE6EAF2)
  end
  s.text("CARRIER #{LABELS[carrier]}", 12, 258, :small, 0xE6EAF2)
  mix.channels.each_with_index do |c, i|
    m = (c.meter * 120).to_i
    m = 120 if m > 120
    s.text(c.name, 250 + i * 110, 258, :small, 0x8A93A6)
    s.rect(250 + i * 110, 274, 100, 4, 0x24314A)
    s.rect(250 + i * 110, 274, m, 4, 0x6EE7A8) if m > 0
  end
  s.text("PADS: SAW SQUARE TRI PSG EXT FREEZE", 12, 294, :small, 0x8A93A6)

  Vibe::Knob.ring(1, (formant.value - 0.5) / 1.5)
  Vibe::Knob.ring(2, (release.value - 10) / 490)
  Vibe::Knob.ring(3, dry_wet.value)
  Vibe::Knob.ring(4, (bands.value - 4) / 16)
  (0..5).each do |p|
    on = p < 5 ? CARRIERS[p] == carrier : voc.frozen?
    Vibe::Pad.led(p, p == 5 ? 0x6AA8FF : (p == 4 ? 0x6EE7A8 : 0xFF6A1A), on ? 1.0 : 0.15)
  end
end

Vibe.run
