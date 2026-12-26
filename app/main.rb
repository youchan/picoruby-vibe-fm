# PicoRuby VIBE FM: a vocoder and a virtual-analog synth, wired from Ruby.
#
# F1-F6 (the soft keys under the display) choose the page:
#   F1 VOCODER  your voice on IN 1 shapes the carrier – silent while you don't sing
#   F2 SYNTH    the VA synth alone, played by the keys
#   F3 PSG      the PSG (PicoRuby's chip sound) alone
#   F4 EXT      the keys play an external synth over MIDI OUT (ch 1); its sound on IN 2 is the vocoder's carrier
#   F5 CARRIER  which carrier F1 vocodes: the synth, the PSG or IN 2
#   F6 MIX      the mixer: levels of VOCODER / SYNTH / PSG and the master
#   The pages F1-F4 are what sounds; F5 and F6 are settings – what sounded keeps sounding. It starts on F2 SYNTH.
#
# K1-K6 (right of ENTER) and encoders 1-4 make the synth's sound (they open the SYNTH page):
#   K1 OSC     wave 1, wave 2, pitch 2, detune
#   K2 MIX     osc 1/2, sub, noise, pulse width
#   K3 FILTER  cutoff, resonance, envelope amount, key track (K3 again: LP / BP / HP)
#   K4 F.ENV   the filter's attack, decay, sustain, release
#   K5 AMP     the amp's attack, decay, sustain, release
#   K6 LFO     rate, -> pitch, -> filter, -> pulse width (K6 again: its shape)
#   Pads 1-6 on the SYNTH page: presets.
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
TIMBRES = [:square, :triangle, :sawtooth, :invsawtooth]
CARRIERS = [:synth, :psg, :in2]
CARRIER_NAMES = { synth: "SYNTH", psg: "PSG", in2: "IN 2 (external)" }

# The synth's sound, K1-K6: four values each, for encoders 1-4.
# [key, name, min, max, step (0 = in ratios, for times and frequencies), format]
AREAS = ["OSC", "MIX", "FILTER", "F.ENV", "AMP", "LFO"]
AREA_COLORS = [0xFF8A3D, 0xFFD23F, 0x6EE7A8, 0x4FD1C5, 0x6AA8FF, 0xC07CFF]
AREA_VALUES = [
  [[:wave, "WAVE 1", 0, 4, 1, :wave], [:wave2, "WAVE 2", 0, 4, 1, :wave],
   [:pitch2, "PITCH 2", -24, 24, 1, :semi], [:detune, "DETUNE", 0.0, 50.0, 1.0, :cent]],
  [[:osc2, "OSC 1/2", 0.0, 1.0, 0.02, :pct], [:sub, "SUB", 0.0, 1.0, 0.02, :pct],
   [:noise, "NOISE", 0.0, 1.0, 0.02, :pct], [:pw, "PW", 0.05, 0.95, 0.01, :pct]],
  [[:cutoff, "CUTOFF", 100.0, 12000.0, 0, :hz], [:resonance, "RESO", 0.5, 8.0, 0.1, :f2],
   [:env_amount, "ENV AMT", -1.0, 1.0, 0.02, :bip], [:key_track, "KEY TRK", 0.0, 1.0, 0.05, :pct]],
  [[:f_attack, "ATTACK", 0.001, 4.0, 0, :sec], [:f_decay, "DECAY", 0.01, 4.0, 0, :sec],
   [:f_sustain, "SUSTAIN", 0.0, 1.0, 0.02, :pct], [:f_release, "RELEASE", 0.01, 4.0, 0, :sec]],
  [[:attack, "ATTACK", 0.001, 2.0, 0, :sec], [:decay, "DECAY", 0.01, 4.0, 0, :sec],
   [:sustain, "SUSTAIN", 0.0, 1.0, 0.02, :pct], [:release, "RELEASE", 0.01, 3.0, 0, :sec]],
  [[:lfo_rate, "RATE", 0.05, 20.0, 0, :rate], [:lfo_pitch, "PITCH", 0.0, 100.0, 1.0, :cent],
   [:lfo_filter, "FILTER", 0.0, 4.0, 0.05, :oct], [:lfo_pw, "PWM", 0.0, 0.45, 0.01, :pct]]
]
WAVE_LABELS = ["SAW", "PULSE", "TRI", "SINE", "NOISE"]
FILTER_LABELS = ["LOW-PASS", "BAND-PASS", "HIGH-PASS"]
LFO_LABELS = ["TRIANGLE", "SAW", "SQUARE", "S&H", "SINE"]

# Pads 1-6 on the SYNTH page. Each starts from INIT (what it doesn't name is INIT's).
INIT = { wave: 0, wave2: 0, pitch2: 0, detune: 0.0, osc2: 0.0, sub: 0.0, noise: 0.0, pw: 0.5,
         cutoff: 6000.0, resonance: 0.7, env_amount: 0.0, key_track: 0.5, filter: 0,
         f_attack: 0.005, f_decay: 0.3, f_sustain: 0.0, f_release: 0.3,
         attack: 0.005, decay: 0.2, sustain: 0.8, release: 0.2,
         lfo_rate: 5.0, lfo_shape: 0, lfo_pitch: 0.0, lfo_filter: 0.0, lfo_pw: 0.0 }
PRESET_NAMES = ["BASS", "LEAD", "PAD", "BRASS", "PLUCK", "PWM"]
PRESETS = [
  { wave: 0, wave2: 1, pitch2: -12, osc2: 0.4, sub: 0.5, cutoff: 300.0, resonance: 2.5, env_amount: 0.55,
    f_attack: 0.002, f_decay: 0.25, f_sustain: 0.1, f_release: 0.15, attack: 0.002, decay: 0.3, sustain: 0.8,
    release: 0.1 },
  { wave: 0, wave2: 0, detune: 12.0, osc2: 0.5, cutoff: 1800.0, resonance: 3.0, env_amount: 0.35, f_decay: 0.4,
    f_sustain: 0.3, lfo_rate: 5.5, lfo_pitch: 15.0, release: 0.25 },
  { wave: 0, wave2: 0, detune: 18.0, osc2: 0.5, cutoff: 1200.0, resonance: 1.0, env_amount: 0.25,
    f_attack: 1.2, f_decay: 2.0, f_sustain: 0.5, f_release: 1.5, attack: 0.8, decay: 1.0, sustain: 0.9,
    release: 1.8, lfo_rate: 0.4, lfo_filter: 0.6 },
  { wave: 0, wave2: 0, detune: 7.0, osc2: 0.5, cutoff: 700.0, resonance: 1.2, env_amount: 0.5, f_attack: 0.08,
    f_decay: 0.5, f_sustain: 0.4, attack: 0.04, sustain: 0.9, release: 0.2 },
  { wave: 1, wave2: 1, pw: 0.3, pitch2: 12, osc2: 0.3, cutoff: 500.0, resonance: 4.0, env_amount: 0.6,
    f_attack: 0.001, f_decay: 0.18, f_sustain: 0.0, attack: 0.001, decay: 0.5, sustain: 0.0, release: 0.3 },
  { wave: 1, wave2: 1, detune: 8.0, osc2: 0.5, pw: 0.5, lfo_pw: 0.35, lfo_rate: 0.8, cutoff: 3000.0,
    resonance: 0.8, attack: 0.05, sustain: 0.9, release: 0.6 }
]

page = 1                               # the page shown (0..5): it starts on SYNTH, so the keys sound at once
mode = 1                               # what sounds (0..3: VOCODER, SYNTH, PSG, EXT)
area = 0                               # the synth's area (K1-K6) on the SYNTH page
preset = nil                           # the preset last loaded (pads 1-6), nil = INIT
carrier = :synth                       # F1's carrier
timbre = 0
psg_vol = 13

# the synth's values that are DAW parameters too
DAW_KEYS = [:cutoff, :resonance, :attack, :release]
daw_of = { cutoff: cutoff, resonance: reso, attack: s_att, release: s_rel }

set_syn = lambda do |key, v|
  synth[key] = v
  p = daw_of[key]
  p.value = v if p && p.value != v
end

load_patch = lambda do |h|
  INIT.each { |k, v| set_syn.call(k, h[k] || v) }
end
load_patch.call({})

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
   ["PAD 6", "freeze the spectrum"], ["K1-K6", "the synth's sound (also the carrier's)"]],
  [["KEYS", "play the synth"], ["K1-K6", "OSC MIX FILTER F.ENV AMP LFO"], ["ENCODER 1-4", "the area's four values"],
   ["K1 OSC", "wave 1, wave 2, pitch 2, detune"], ["K2 MIX", "osc 1/2, sub, noise, pulse width"],
   ["K3 FILTER", "cutoff, reso, env amount, key track"], ["K3 AGAIN", "low-pass / band-pass / high-pass"],
   ["K4 F.ENV", "the filter's A D S R"], ["K5 AMP", "the amp's A D S R"],
   ["K6 LFO", "rate, pitch, filter, pulse width"], ["K6 AGAIN", "the LFO's shape"],
   ["PADS 1-6", "BASS LEAD PAD BRASS PLUCK PWM"]],
  [["KEYS", "play the PSG (3 voices)"], ["ENCODER 1", "volume"], ["PADS 1-4", "square, triangle, saw, inverse saw"]],
  [["KEYS", "MIDI OUT ch 1 to your synth"], ["IN 2", "its sound: the carrier"], ["IN 1", "your voice"],
   ["ENCODER 1-4", "formant, release, dry/wet, bands"], ["PAD 6", "freeze"]],
  [["PADS 1-3", "the vocoder's carrier: synth, PSG, IN 2"], ["F1", "back to the vocoder"]],
  [["ENCODER 1-3", "VOCODER, SYNTH, PSG levels"], ["ENCODER 4", "master"]]
]
COMMON = [["F1-F6", "VOCODER SYNTH PSG EXT CARRIER MIX"], ["HOME", "this overview"]]

show_page = lambda do |p|
  page = p
  set_mode.call(p) if p < 4
  Vibe.controls(NAMES[p], HELP[p] + COMMON)
end

# K1-K6: the synth's area. The SYNTH page opens; while the vocoder plays the synth, it keeps sounding.
# The key of the open area again: K3 the filter's type, K6 the LFO's shape.
open_area = lambda do |k|
  if page == 1 && area == k
    if k == 2
      set_syn.call(:filter, (synth[:filter] + 1) % 3)
    elsif k == 5
      set_syn.call(:lfo_shape, (synth[:lfo_shape] + 1) % 5)
    end
  end
  area = k
  if page != 1
    if mode == 0 && carrier == :synth
      page = 1
      Vibe.controls(NAMES[1], HELP[1] + COMMON)
    else
      show_page.call(1)
    end
  end
end

NAMES.each_with_index { |nm, i| Vibe.label(B::F1 + i, nm) }
AREAS.each_with_index { |nm, i| Vibe.label(B::K1 + i, nm) }
show_page.call(1)                      # F2 SYNTH (F1 VOCODER needs a voice on IN 1)

apply = lambda do
  voc.formant = formant.value
  voc.release = release.value
  voc.dry_wet = dry_wet.value
  n = bands.value.to_i
  voc.bands = n if n != voc.bands
end
apply.call

Vibe.on_button do |id, down|
  next unless down
  if id >= B::F1 && id <= B::F6
    show_page.call(id - B::F1)
  elsif id >= B::K1 && id <= B::K6
    open_area.call(id - B::K1)
  end
end

Vibe.on_touch do |phase, x, y|                 # the tab row (y 40-68): on the SYNTH page a tap opens that area
  open_area.call(x * 6 / 480) if phase == :down && y >= 40 && y < 68 && page == 1
end

Vibe.on_param do |i, v|
  if i == mode_p.index
    show_page.call(v.to_i) if v.to_i != mode
  elsif i == cutoff.index || i == reso.index || i == s_att.index || i == s_rel.index
    DAW_KEYS.each { |k| synth[k] = daw_of[k].value if synth[k] != daw_of[k].value }
  else
    apply.call
  end
end

# a value in ratios (times, frequencies) or steps, kept in min..max
turn = lambda do |v, d, mn, mx, st|
  if st == 0
    v = d > 0 ? v * (1.0 + 0.06 * d) : v / (1.0 - 0.06 * d)
  elsif st == 1 && mn.is_a?(Integer)
    v = v + (d > 0 ? 1 : -1)
  else
    v = v + d * st
  end
  v < mn ? mn : (v > mx ? mx : v)
end

# where a value stands, 0..1 (in octaves for the ones turned in ratios: no Math here)
log2 = lambda do |x|
  n = 0.0
  while x >= 2.0
    x /= 2.0; n += 1.0
  end
  n + (x - 1.0)
end
ring_of = lambda do |v, mn, mx, st|
  if st == 0
    (log2.call(v / mn)) / log2.call(mx / mn)
  else
    (v - mn).to_f / (mx - mn)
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
    if knob.is_a?(Integer) && knob >= 1 && knob <= 4
      key, _nm, mn, mx, st, _f = AREA_VALUES[area][knob - 1]
      set_syn.call(key, turn.call(synth[key], d, mn, mx, st))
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
    if knob.is_a?(Integer) && knob >= 1 && knob <= 3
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
  when 1
    if pad < 6
      preset = pad
      load_patch.call(PRESETS[pad])
    end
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

fmt = lambda do |v, f|
  case f
  when :wave then WAVE_LABELS[v.to_i]
  when :semi then v > 0 ? "+#{v.to_i}" : v.to_i.to_s
  when :cent then "#{v.to_i} ct"
  when :pct  then "#{(v * 100).to_i}%"
  when :hz   then v < 1000 ? "#{v.to_i} Hz" : "#{(v / 1000.0).round(1)}k"
  when :rate then "#{v.round(2)} Hz"
  when :sec  then v < 1.0 ? "#{(v * 1000).to_i} ms" : "#{v.round(2)} s"
  when :bip  then v > 0 ? "+#{v.round(2)}" : v.round(2).to_s
  when :oct  then "#{v.round(2)} oct"
  else v.round(2).to_s
  end
end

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

# an ADSR, drawn (a, d, r in seconds, s 0..1)
draw_env = lambda do |a, d, s, r, c|
  x0 = 60; ax = x0 + 10 + (a * 40).to_i; dx = ax + 10 + (d * 30).to_i; sx = dx + 90; rx = sx + 10 + (r * 30).to_i
  sy = 200 - (s * 70).to_i
  S.line(x0, 200, ax, 130, c, 3); S.line(ax, 130, dx, sy, c, 3); S.line(dx, sy, sx, sy, c, 3)
  S.line(sx, sy, rx, 200, c, 3)
end

draw_synth = lambda do
  c = AREA_COLORS[area]
  AREAS.each_with_index do |nm, i|                  # the area tabs: K1-K6 (and a tap)
    on = i == area
    S.round(10 + i * 77, 41, 73, 26, 5, on ? AREA_COLORS[i] : 0x24314A)
    S.text(nm, 46 + i * 77, 46, :small, on ? 0x0B1220 : 0x8A93A6, :center)
  end
  S.text(preset ? PRESET_NAMES[preset] : "INIT", 468, 78, :small, 0x8A93A6, :right)
  case area
  when 0
    w2 = synth[:osc2] > 0 ? " + #{WAVE_LABELS[synth[:wave2]]}" : ""
    S.text("#{WAVE_LABELS[synth[:wave]]}#{w2}", 240, 100, :big, c, :center)
    S.text("osc 2: #{fmt.call(synth[:pitch2], :semi)} st, #{synth[:detune].to_i} ct", 240, 160, :small, 0xE6EAF2, :center)
  when 1
    lv = [1.0 - synth[:osc2], synth[:osc2], synth[:sub], synth[:noise]]
    ["OSC 1", "OSC 2", "SUB", "NOISE"].each_with_index do |nm, i|
      x = 60 + i * 100
      S.rect(x, 90, 40, 100, 0x161F33)
      h = (lv[i] * 100).to_i
      S.rect(x, 190 - h, 40, h, c) if h > 0
      S.text(nm, x + 20, 194, :small, 0x8A93A6, :center)
    end
  when 2
    S.text(FILTER_LABELS[synth[:filter]], 240, 100, :big, c, :center)
    S.text("K3 again: low-pass / band-pass / high-pass", 240, 160, :small, 0x8A93A6, :center)
  when 3
    draw_env.call(synth[:f_attack], synth[:f_decay], synth[:f_sustain], synth[:f_release], c)
  when 4
    draw_env.call(synth[:attack], synth[:decay], synth[:sustain], synth[:release], c)
  when 5
    S.text(LFO_LABELS[synth[:lfo_shape]], 240, 100, :big, c, :center)
    S.text("K6 again: its shape", 240, 160, :small, 0x8A93A6, :center)
  end
  vals = AREA_VALUES[area]
  draw_values.call(vals.map { |v| [v[1], fmt.call(synth[v[0]], v[5])] }, 212)
  draw_pads.call(PRESET_NAMES, preset)
  vals.each_with_index do |v, i|
    Vibe::Knob.ring(i + 1, ring_of.call(synth[v[0]], v[2], v[3], v[4]), v[2] < 0)
  end
end

Vibe.on_frame do
  c = COLORS[page]
  S.clear(0x0B1220)
  S.text("PicoRuby VIBE FM", 12, 8, :med, 0xCC342D)
  S.text("sounding: #{NAMES[mode]}", 468, 10, :small, COLORS[mode], :right)
  NAMES.each_with_index do |nm, i|                  # the soft keys F1-F6 (a tap presses them)
    on = i == page
    S.round(2 + i * 80, 286, 76, 30, 5, on ? COLORS[i] : 0x24314A)
    S.text(nm, 40 + i * 80, 293, :small, on ? 0x0B1220 : (i == mode ? COLORS[i] : 0x8A93A6), :center)
    B.led(B::F1 + i, COLORS[i], on ? 1.0 : (i == mode ? 0.4 : 0.08))
  end
  AREAS.each_with_index { |_, i| B.led(B::K1 + i, AREA_COLORS[i], page == 1 ? (i == area ? 1.0 : 0.25) : 0.08) }
  S.text(NAMES[page], 240, 44, :med, c, :center) if page != 1

  case page
  when 0, 3
    draw_spectrum.call(76, 130)
    draw_values.call([["FORMANT", formant.value.round(2)], ["RELEASE", release.value.to_i],
                      ["DRY/WET", dry_wet.value.round(2)], ["BANDS", voc.bands]], 212)
    src = page == 3 ? "IN 2 (keys -> MIDI OUT ch 1)" : CARRIER_NAMES[carrier]
    S.text("CARRIER #{src}", 12, 256, :small, 0xE6EAF2)
    S.text(voc.gate_open? ? "VOICE" : "GATE CLOSED", 240, 256, :small, voc.gate_open? ? 0x6EE7A8 : 0x4A5468, :center)
    S.text(voc.frozen? ? "FROZEN (pad 6)" : "pad 6: freeze", 468, 256, :small, voc.frozen? ? 0x6AA8FF : 0x8A93A6, :right)
    Vibe::Knob.ring(1, (formant.value - 0.5) / 1.5)
    Vibe::Knob.ring(2, (release.value - 10) / 490)
    Vibe::Knob.ring(3, dry_wet.value)
    Vibe::Knob.ring(4, (bands.value - 4) / 16)
  when 1
    draw_synth.call
  when 2
    S.text("PSG", 240, 84, :huge, c, :center)
    S.text("3 voices · #{TIMBRES[timbre]}", 240, 160, :med, 0xE6EAF2, :center)
    draw_values.call([["VOLUME", psg_vol]], 212)
    draw_pads.call(["SQUARE", "TRI", "SAW", "INV SAW"], timbre)
    Vibe::Knob.ring(1, psg_vol / 15.0)
  when 4
    S.text("THE VOCODER'S CARRIER", 240, 84, :big, c, :center)
    S.text("what F1 VOCODER plays with your voice", 240, 124, :small, 0x8A93A6, :center)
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
    S.text("one channel sounds at a time: the page F1-F4", 12, 256, :small, 0x8A93A6)
  end
end

Vibe.run
