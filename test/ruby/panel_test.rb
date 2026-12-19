# Panel test: every button by name (and its light), the encoders incl. A / B / DATA, pads, the pedal, CLK IN,
# faders, areas, the scale, the device, CV / Gate (a note's pitch on CV OUT, its gate on GATE OUT).
# sh scripts/build.sh test/ruby/panel_test.rb
require "vibe"

S = Vibe::Screen
log = []
add = lambda { |t| log << t; log.shift if log.size > 13 }

Vibe.play_keys = false
Vibe.extras_own = true
Vibe.scale_set(2, Vibe::Scale::MINOR)
sc = Vibe.scale
dev = Vibe.device
add.call("scale #{sc.key_name} #{sc.scale} #{sc.intervals.inspect} own #{sc.own?}")
add.call("degree 2 above 60: #{Vibe.scale_note(2, 60)}")
add.call("device #{dev.name} keys #{dev.keys} pads #{dev.pads} #{dev.width}x#{dev.height}")

Vibe.on_button do |id, down|
  name = Vibe::Button.name(id)
  add.call("button #{name} #{down ? 'down' : 'up'}")
  Vibe::Button.led(id, 0xFF6A1A, down ? 1.0 : 0.0)
end
Vibe.on_knob { |k, d| add.call("knob #{k} #{d}") }
Vibe.on_pedal { |kind, v| add.call("pedal #{kind} #{v}") }
Vibe.on_clock { |sec| add.call("clock #{sec.round(3)} s") }
Vibe.on_fader { |f, v| add.call("fader #{f} #{v.round(2)}") }
Vibe.on_note do |note, vel|
  if vel > 0
    Vibe::CV.out = (note - 48) / 12.0
    Vibe::CV.gate = true
  else
    Vibe::CV.gate = false
  end
  add.call("note #{note}: CV #{Vibe::CV.out.round(3)} V gate #{Vibe::CV.gate}")
end

Vibe.on_frame do
  S.clear
  S.text("PANEL TEST", 12, 8, :med, 0xCC342D)
  S.text("CV in #{Vibe::CV.in.round(2)} V", 468, 10, :small, 0x8A93A6, :right)
  log.each_with_index { |l, i| S.text(l, 12, 40 + i * 20) }
end

Vibe.run
