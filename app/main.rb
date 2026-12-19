# PicoRuby VIBE FM: a vocoder and synths, wired from Ruby. The six keys right of ENTER (K1-K6) choose the page.
#
#   K1 VOCODER  your voice on IN 1 shapes the carrier – silent while you don't sing
#   K2 SYNTH    the synth alone, played by the keys
#   K3 PSG      the PSG (PicoRuby's chip sound) alone
#   K4 EXT      the keys play an external synth over MIDI OUT (ch 1); its sound on IN 2 is the vocoder's carrier
#   K5 CARRIER  which carrier K1 vocodes: the synth, the PSG or IN 2
#   K6 MIX      the mixer: levels of VOCODER / SYNTH / PSG and the master
#   The pages K1-K4 are what sounds; K5 and K6 are settings – what sounded keeps sounding. It starts on K2 SYNTH.
#
#   IN 1 (voice) --+
#   carrier -------+-> Vocoder -+
#   Synth ----------------------+-> Mixer -> out     (one mixer channel sounds at a time; DAW mixer parameters)
#   PSG ------------------------+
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
ch_voc = mix.add(voc, name: "VOCODER")
ch_syn = mix.add(synth, name: "SYNTH")
ch_psg = mix.add(psg, level: 0.8, name: "PSG")
Vibe::Audio.output = mix

formant = Vibe.param(:formant, "Formant", 0.5, 2.0, 1.0)
release = Vibe.param(:release, "Release", 10.0, 500.0, 60.0, "ms")
dry_wet = Vibe.param(:dry_wet, "Dry/Wet", 0.0, 1.0, 1.0)
bands   = Vibe.param(:bands, "Bands", 4.0, 20.0, 16.0, "", 17)
cutoff  = Vibe.param(:cutoff, "Synth Cutoff", 100.0, 12000.0, 6000.0, "Hz")
reso    = Vibe.param(:resonance, "Synth Resonance", 0.5, 8.0, 0.7)
s_att   = Vibe.param(:s_attack, "Synth Attack", 0.001, 2.0, 0.005, "s")
s_rel   = Vibe.param(:s_release, "Synth Release", 0.01, 3.0, 0.2, "s")
mode_p  = Vibe.param(:mode, "Mode", 0.0, 3.0, 1.0, "", 4)   # 0 VOCODER, 1 SYNTH, 2 PSG, 3 EXT

B = Vibe::Button
PAGES = [:vocoder, :synth, :psg, :ext, :carrier, :mix]
NAMES = ["VOCODER", "SYNTH", "PSG", "EXT", "CARRIER", "MIX"]
COLORS = [0xFF6A1A, 0x6EE7A8, 0xFFD23F, 0xC07CFF, 0x6AA8FF, 0xE6EAF2]
WAVES = [:saw, :square, :triangle, :sine, :noise]
TIMBRES = [:square, :triangle, :sawtooth, :invsawtooth]
CARRIERS = [:synth, :psg, :in2]
CARRIER_NAMES = { synth: "SYNTH", psg: "PSG", in2: "IN 2 (external)" }

page = 1                               # the page shown (0..5): it starts on SYNTH, so the keys sound at once
mode = 1                               # what sounds (0..3: VOCODER, SYNTH, PSG, EXT)
carrier = :synth                       # K1's carrier
timbre = 0
psg_vol = 13

# what sounds: the keys' route, the vocoder's carrier and the one mixer channel that is on (its level glides: no click)
set_mode = lambda do |m|
  mode = m
  Vibe::MIDI.unroute(1)
  synth.all_off
  psg.all_off
  case m
  when 0
    if carrier == :in2
      voc.carrier = Vibe::Input[2]
      Vibe::MIDI.thru(1, 1)
    else
      node = carrier == :psg ? psg : synth
      voc.carrier = node
      Vibe::MIDI.route(1, node)
    end
  when 1 then Vibe::MIDI.route(1, synth)
  when 2 then Vibe::MIDI.route(1, psg)
  when 3
    voc.carrier = Vibe::Input[2]
    Vibe::MIDI.thru(1, 1)                # the keys play the external synth over MIDI OUT
  end
  ch_voc.mute = !(m == 0 || m == 3)
  ch_syn.mute = m != 1
  ch_psg.mute = m != 2
  mode_p.value = m
end

HELP = [
  [["KEYS", "play the carrier, sing into IN 1"], ["ENCODER 1-4", "formant, release, dry/wet, bands"],
   ["PAD 6", "freeze the spectrum"]],
  [["KEYS", "play the synth"], ["ENCODER 1-4", "cutoff, resonance, attack, release"],
   ["PADS 1-5", "saw, square, triangle, sine, noise"]],
  [["KEYS", "play the PSG (3 voices)"], ["ENCODER 1", "volume"], ["PADS 1-4", "square, triangle, saw, inverse saw"]],
  [["KEYS", "MIDI OUT ch 1 to your synth"], ["IN 2", "its sound: the carrier"], ["IN 1", "your voice"],
   ["ENCODER 1-4", "formant, release, dry/wet, bands"], ["PAD 6", "freeze"]],
  [["PADS 1-3", "the vocoder's carrier: synth, PSG, IN 2"], ["K1", "back to the vocoder"]],
  [["ENCODER 1-3", "VOCODER, SYNTH, PSG levels"], ["ENCODER 4", "master"]]
]
COMMON = [["K1-K6", "VOCODER SYNTH PSG EXT CARRIER MIX"], ["HOME", "this overview"]]

show_page = lambda do |p|
  page = p
  set_mode.call(p) if p < 4
  Vibe.controls(NAMES[p], HELP[p] + COMMON)
end

PAGES.each_with_index { |_, i| Vibe.label(B::K1 + i, NAMES[i]) }
show_page.call(1)                      # K2 SYNTH (K1 VOCODER needs a voice on IN 1)

apply = lambda do
  voc.formant = formant.value
  voc.release = release.value
  voc.dry_wet = dry_wet.value
  n = bands.value.to_i
  voc.bands = n if n != voc.bands
  synth.cutoff = cutoff.value
  synth.resonance = reso.value
  synth.attack = s_att.value
  synth.release = s_rel.value
end
apply.call

Vibe.on_button do |id, down|
  next unless down
  k = id - B::K1
  show_page.call(k) if k >= 0 && k < 6
end

Vibe.on_touch do |phase, x, y|                 # the tab row (y 40-68): a tap opens that page
  show_page.call(x * 6 / 480) if phase == :down && y >= 40 && y < 68
end

Vibe.on_param do |i, v|
  if i == mode_p.index
    show_page.call(v.to_i) if v.to_i != mode
  else
    apply.call
  end
end

step = lambda { |prm, d, k| prm.value = prm.value + d * k; apply.call }
Vibe.on_knob do |knob, d|
  case page
  when 0, 3
    case knob
    when 1 then step.call(formant, d, 0.02)
    when 2 then step.call(release, d, 5)
    when 3 then step.call(dry_wet, d, 0.02)
    when 4 then step.call(bands, d, 1)
    end
  when 1
    case knob
    when 1 then step.call(cutoff, d, 100)
    when 2 then step.call(reso, d, 0.1)
    when 3 then step.call(s_att, d, 0.01)
    when 4 then step.call(s_rel, d, 0.02)
    end
  when 2
    if knob == 1
      psg_vol += d.to_i
      psg_vol = 0 if psg_vol < 0
      psg_vol = 15 if psg_vol > 15
      psg.volume = psg_vol
    end
  when 5
    chs = [ch_voc, ch_syn, ch_psg]
    if knob >= 1 && knob <= 3
      c = chs[knob - 1]
      l = c.level + d * 0.02
      c.level = l < 0 ? 0.0 : (l > 1.5 ? 1.5 : l)
    elsif knob == 4
      m = mix.master + d * 0.02
      mix.master = m < 0 ? 0.0 : (m > 1.5 ? 1.5 : m)
    end
  end
end

Vibe.on_pad do |pad, vel, down|
  next unless down
  case page
  when 0, 3 then voc.freeze = !voc.frozen? if pad == 5
  when 1 then synth.wave = WAVES[pad] if pad < 5
  when 2
    if pad < 4
      timbre = pad
      t = PSG::Driver::TIMBRES[TIMBRES[pad]] || 0
      3.times { |v| psg.driver.set_timbre(v, t) }
    end
  when 4
    if pad < 3
      carrier = CARRIERS[pad]
      set_mode.call(0) if mode == 0
    end
  end
end

S = Vibe::Screen

draw_spectrum = lambda do |y, h|
  levels = voc.levels
  n = levels.size
  w = 456 / n
  levels.each_with_index do |l, i|
    v = (l * h * 4).to_i
    v = h if v > h
    S.rect(12 + i * w, y, w - 2, h, 0x161F33)
    S.rect(12 + i * w, y + h - v, w - 2, v, voc.frozen? ? 0x6AA8FF : COLORS[page]) if v > 0
  end
end

draw_values = lambda do |vals, y|
  vals.each_with_index do |(name, v), i|
    S.text(name, 12 + i * 116, y, :small, 0x8A93A6)
    S.text(v.to_s, 12 + i * 116, y + 16, :med, 0xE6EAF2)
  end
end

draw_pads = lambda do |names, active|
  names.each_with_index do |nm, i|
    on = i == active
    S.round(12 + i * 76, 252, 72, 24, 4, on ? COLORS[page] : 0x24314A)
    S.text(nm, 48 + i * 76, 256, :small, on ? 0x0B1220 : 0x8A93A6, :center)
  end
end

Vibe.on_frame do
  c = COLORS[page]
  S.clear(0x0B1220)
  S.text("PicoRuby VIBE FM", 12, 8, :med, 0xCC342D)
  S.text("sounding: #{NAMES[mode]}", 468, 10, :small, COLORS[mode], :right)
  NAMES.each_with_index do |nm, i|                  # the tab row: K1-K6 (and a tap)
    on = i == page
    S.round(10 + i * 77, 41, 73, 26, 5, on ? COLORS[i] : 0x24314A)
    S.text(nm, 46 + i * 77, 46, :small, on ? 0x0B1220 : 0x8A93A6, :center)
    B.led(B::K1 + i, COLORS[i], on ? 1.0 : (i == mode ? 0.4 : 0.08))
  end

  case page
  when 0, 3
    draw_spectrum.call(76, 130)
    draw_values.call([["FORMANT", formant.value.round(2)], ["RELEASE", release.value.to_i],
                      ["DRY/WET", dry_wet.value.round(2)], ["BANDS", voc.bands]], 212)
    src = page == 3 ? "IN 2 (keys -> MIDI OUT ch 1)" : CARRIER_NAMES[carrier]
    S.text("CARRIER #{src}", 12, 256, :small, 0xE6EAF2)
    S.text(voc.frozen? ? "FROZEN (pad 6)" : "pad 6: freeze", 468, 256, :small, voc.frozen? ? 0x6AA8FF : 0x8A93A6, :right)
    Vibe::Knob.ring(1, (formant.value - 0.5) / 1.5)
    Vibe::Knob.ring(2, (release.value - 10) / 490)
    Vibe::Knob.ring(3, dry_wet.value)
    Vibe::Knob.ring(4, (bands.value - 4) / 16)
  when 1
    S.text(synth.wave.to_s.upcase, 240, 84, :huge, c, :center)
    a = s_att.value; r = s_rel.value                 # the envelope, drawn
    x0 = 60; ax = x0 + (a * 80).to_i; sx = ax + 60; rx = sx + 100 + (r * 40).to_i
    S.line(x0, 200, ax, 150, c, 3); S.line(ax, 150, ax + 30, 165, c, 3); S.line(ax + 30, 165, sx + 100, 165, c, 3)
    S.line(sx + 100, 165, rx, 200, c, 3)
    draw_values.call([["CUTOFF", cutoff.value.to_i], ["RESONANCE", reso.value.round(2)],
                      ["ATTACK", s_att.value.round(3)], ["RELEASE", s_rel.value.round(2)]], 212)
    draw_pads.call(["SAW", "SQUARE", "TRI", "SINE", "NOISE"], WAVES.index(synth.wave))
    S.text("K1: VOCODER (a mic on IN 1)", 468, 294, :small, COLORS[0], :right)
    Vibe::Knob.ring(1, (cutoff.value - 100) / 11900)
    Vibe::Knob.ring(2, (reso.value - 0.5) / 7.5)
    Vibe::Knob.ring(3, s_att.value / 2.0)
    Vibe::Knob.ring(4, s_rel.value / 3.0)
  when 2
    S.text("PSG", 240, 84, :huge, c, :center)
    S.text("3 voices · #{TIMBRES[timbre]}", 240, 160, :med, 0xE6EAF2, :center)
    draw_values.call([["VOLUME", psg_vol]], 212)
    draw_pads.call(["SQUARE", "TRI", "SAW", "INV SAW"], timbre)
    Vibe::Knob.ring(1, psg_vol / 15.0)
  when 4
    S.text("THE VOCODER'S CARRIER", 240, 84, :big, c, :center)
    S.text("what K1 VOCODER plays with your voice", 240, 124, :small, 0x8A93A6, :center)
    draw_pads.call(["SYNTH", "PSG", "IN 2"], CARRIERS.index(carrier))
  when 5
    [ch_voc, ch_syn, ch_psg].each_with_index do |ch, i|
      x = 40 + i * 110
      S.text(ch.name, x + 20, 80, :small, ch.mute? ? 0x4A5468 : 0xE6EAF2, :center)
      S.rect(x, 100, 40, 120, 0x161F33)
      lv = (ch.level / 1.5 * 120).to_i
      S.rect(x, 220 - lv, 40, lv, ch.mute? ? 0x4A5468 : c)
      m = (ch.meter * 120).to_i
      m = 120 if m > 120
      S.rect(x + 44, 220 - m, 6, m, 0x6EE7A8) if m > 0
      Vibe::Knob.ring(i + 1, ch.level / 1.5)
    end
    S.text("MASTER", 410, 80, :small, 0xE6EAF2, :center)
    S.rect(390, 100, 40, 120, 0x161F33)
    mv = (mix.master / 1.5 * 120).to_i
    S.rect(390, 220 - mv, 40, mv, c)
    Vibe::Knob.ring(4, mix.master / 1.5)
    S.text("one channel sounds at a time: the page K1-K4", 12, 256, :small, 0x8A93A6)
  end
  S.text("K1-K6: pages · HOME: controls", 12, 294, :small, 0x8A93A6)
end

Vibe.run
