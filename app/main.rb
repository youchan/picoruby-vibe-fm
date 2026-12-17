# picoruby-vibe-fm: a vocoder played from Ruby.
#   keys / MIDI  play the carrier (a saw synth); sing or talk into IN 1
#   knob 1 formant, knob 2 release, knob 3 dry/wet, knob 4 bands
#   pads 0-3     carrier: saw / square / saw+noise / PSG (PicoRuby's chip sound); pad 4 freeze
#   no voice on IN 1: the keys play the carrier itself (synth mode)
require "vibe"
require "vocoder"
require "psg"

Vocoder.start
Vocoder.bands = 16

formant = Vibe.param(:formant, "Formant", 0.5, 2.0, 1.0)
release = Vibe.param(:release, "Release", 10.0, 500.0, 80.0, "ms")
dry_wet = Vibe.param(:dry_wet, "Dry/Wet", 0.0, 1.0, 1.0)
bands   = Vibe.param(:bands, "Bands", 4.0, 20.0, 16.0, "", 17)

carrier = :saw
frozen = false
held = 0

psg = PSG::Driver.new
psg_notes = [nil, nil, nil]          # the note each of the PSG's three voices plays
psg_next = 0

apply = lambda do
  Vocoder.formant = formant.value
  Vocoder.release = release.value
  Vocoder.dry_wet = dry_wet.value
  n = bands.value.to_i
  Vocoder.bands = n if n != Vocoder.bands
end
apply.call

Vibe.controls("VOCODER", [
  ["KEYS", "play the carrier (sing into IN 1)"],
  ["ENCODER 1", "formant shift"],
  ["ENCODER 2", "release"],
  ["ENCODER 3", "dry / wet"],
  ["ENCODER 4", "bands (4-20)"],
  ["PADS 1-4", "carrier: saw, square, noise, PSG"],
  ["PAD 5", "freeze the spectrum"],
  ["NO INPUT", "the keys play the synth itself"],
  ["HOME", "this overview"]
])

Vibe.on_note do |note, vel|
  if carrier == :psg
    if vel > 0
      v = psg_notes.index(nil) || psg_next
      psg_next = (v + 1) % 3
      psg_notes[v] = note
      psg.voice_write(v, PSG.note_to_period(note), 0, 8 + (vel * 7).to_i, 1)
    elsif (v = psg_notes.index(note))
      psg_notes[v] = nil
      psg.voice_write(v, 0, 0, 0, 0)
    end
  else
    Vocoder.note(note, vel)
  end
  held += vel > 0 ? 1 : -1
  held = 0 if held < 0
end

Vibe.on_knob(1) { |d| formant.value = formant.value + d * 0.02; apply.call }
Vibe.on_knob(2) { |d| release.value = release.value + d * 5; apply.call }
Vibe.on_knob(3) { |d| dry_wet.value = dry_wet.value + d * 0.02; apply.call }
Vibe.on_knob(4) { |d| bands.value = bands.value + d; apply.call }
Vibe.on_param { |i, v| apply.call }

CARRIERS = [:saw, :square, :saw_noise, :psg]
Vibe.on_pad do |pad, vel, down|
  next unless down
  if pad < 4
    Vocoder.all_off
    3.times { |v| psg.voice_write(v, 0, 0, 0, 0) }
    psg_notes = [nil, nil, nil]
    carrier = CARRIERS[pad]
    Vocoder.carrier = carrier
  elsif pad == 4
    frozen = !frozen
    Vocoder.freeze = frozen
  end
end

Vibe.on_frame do
  s = Vibe::Screen
  s.clear(0x0B1220)
  s.text("VOCODER", 12, 8, :med, 0xCC342D)
  if Vocoder.synth_mode?
    s.text("NO INPUT: synth mode", 468, 10, :small, 0xFFB020, :right)
  else
    s.text("IN 1: vocoder", 468, 10, :small, 0x6EE7A8, :right)
  end

  levels = Vocoder.levels
  n = levels.size
  w = 456 / n
  levels.each_with_index do |l, i|
    h = (l * 600).to_i
    h = 180 if h > 180
    s.rect(12 + i * w, 48, w - 2, 180, 0x161F33)
    s.rect(12 + i * w, 228 - h, w - 2, h, frozen ? 0x6AA8FF : 0xFF6A1A) if h > 0
  end

  vals = [["FORMANT", formant.value.round(2)], ["RELEASE", release.value.to_i], ["DRY/WET", dry_wet.value.round(2)], ["BANDS", n]]
  vals.each_with_index do |(name, v), i|
    s.text(name, 12 + i * 116, 240, :small, 0x8A93A6)
    s.text(v.to_s, 12 + i * 116, 256, :med, 0xE6EAF2)
  end
  s.text("PADS: SAW  SQUARE  NOISE  PSG  FREEZE    carrier #{carrier}", 12, 294, :small, 0x8A93A6)

  Vibe::Knob.ring(1, (formant.value - 0.5) / 1.5)
  Vibe::Knob.ring(2, (release.value - 10) / 490)
  Vibe::Knob.ring(3, dry_wet.value)
  Vibe::Knob.ring(4, (bands.value - 4) / 16)
  (0..4).each { |p| Vibe::Pad.led(p, p == 4 ? 0x6AA8FF : 0xFF6A1A, (p < 4 ? CARRIERS[p] == carrier : frozen) ? 1.0 : 0.15) }
end

Vibe.run
