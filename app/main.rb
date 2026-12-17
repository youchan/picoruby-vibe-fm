# picoruby-vibe-fm: a vocoder played from Ruby.
#   keys / MIDI  play the carrier (a saw synth); sing or talk into IN 1
#   knob 1 formant, knob 2 release, knob 3 dry/wet, knob 4 bands
#   pads 0-2     carrier: saw / square / saw+noise; pad 3 freeze
require "vibe"
require "vocoder"

Vocoder.start
Vocoder.bands = 16

formant = Vibe.param(:formant, "Formant", 0.5, 2.0, 1.0)
release = Vibe.param(:release, "Release", 10.0, 500.0, 80.0, "ms")
dry_wet = Vibe.param(:dry_wet, "Dry/Wet", 0.0, 1.0, 1.0)
bands   = Vibe.param(:bands, "Bands", 4.0, 20.0, 16.0, "", 17)

carrier = :saw
frozen = false
held = 0

apply = lambda do
  Vocoder.formant = formant.value
  Vocoder.release = release.value
  Vocoder.dry_wet = dry_wet.value
  n = bands.value.to_i
  Vocoder.bands = n if n != Vocoder.bands
end
apply.call

Vibe.on_note do |note, vel|
  Vocoder.note(note, vel)
  held += vel > 0 ? 1 : -1
  held = 0 if held < 0
end

Vibe.on_knob(1) { |d| formant.value = formant.value + d * 0.02; apply.call }
Vibe.on_knob(2) { |d| release.value = release.value + d * 5; apply.call }
Vibe.on_knob(3) { |d| dry_wet.value = dry_wet.value + d * 0.02; apply.call }
Vibe.on_knob(4) { |d| bands.value = bands.value + d; apply.call }
Vibe.on_param { |i, v| apply.call }

CARRIERS = [:saw, :square, :saw_noise]
Vibe.on_pad do |pad, vel, down|
  next unless down
  if pad < 3
    carrier = CARRIERS[pad]
    Vocoder.carrier = carrier
  elsif pad == 3
    frozen = !frozen
    Vocoder.freeze = frozen
  end
end

Vibe.on_frame do
  s = Vibe::Screen
  s.clear(0x0B1220)
  s.text("VOCODER", 12, 8, :med, 0xCC342D)
  s.text(Vocoder.input? ? "IN 1 on" : "IN 1 off", 468, 10, :small, Vocoder.input? ? 0x6EE7A8 : 0x8A93A6, :right)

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
  s.text("PADS: SAW  SQUARE  NOISE  FREEZE    carrier #{carrier}", 12, 294, :small, 0x8A93A6)

  Vibe::Knob.ring(1, (formant.value - 0.5) / 1.5)
  Vibe::Knob.ring(2, (release.value - 10) / 490)
  Vibe::Knob.ring(3, dry_wet.value)
  Vibe::Knob.ring(4, (bands.value - 4) / 16)
  (0..3).each { |p| Vibe::Pad.led(p, p == 3 ? 0x6AA8FF : 0xFF6A1A, (p < 3 ? CARRIERS[p] == carrier : frozen) ? 1.0 : 0.15) }
end

Vibe.run
