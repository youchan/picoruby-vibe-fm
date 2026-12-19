# Display test: every shape, text measurement, colours (rgb, hsv, mix), an RGB565 and a 1-bit bitmap, FOCUS with
# a button and a value (DATA + ENTER), touch, and Link captions.
# sh scripts/build.sh test/ruby/screen_test.rb
require "vibe"

S = Vibe::Screen
C = Vibe::Color

# a 16 x 16 RGB565 gradient and an 8 x 8 1-bit smiley
grad = ""
16.times { |y| 16.times { |x| grad << C.rgb565(C.rgb(x * 16, y * 16, 128)) } }
smile = [0x3C, 0x42, 0xA5, 0x81, 0xA5, 0x99, 0x42, 0x3C].map { |b| b.chr }.join

level = 0.5
presses = 0
touch = "-"
Vibe::Focus.mode = Vibe::Focus::ALWAYS
Vibe::Focus.clicks = true

Vibe.on_focus do |id, value|
  if value
    level = value
  else
    presses += 1
  end
end
Vibe.on_touch { |phase, x, y| touch = "#{phase} #{x},#{y}" }

Vibe.on_frame do
  S.clear(0x0B1220)
  S.text("SCREEN TEST", 12, 8, :med, 0xCC342D)
  w = S.text_width("SCREEN TEST", :med)
  S.text("w=#{w} h=#{S.font_height(:med)}", 20 + w, 10, :small, 0x8A93A6)
  S.rect(12, 40, 60, 40, C.rgb(40, 120, 220))
  S.round(80, 40, 60, 40, 8, C.hsv(30, 0.9, 1.0))
  S.frame(148, 40, 60, 40, 3, 0xE6EAF2)
  S.circle(240, 60, 20, C.hsv(140, 0.8, 0.9))
  S.tri(270, 80, 300, 40, 330, 80, C.mix(0xFF0000, 0x0000FF, 0.5))
  S.line(340, 40, 400, 80, 0xFFFFFF, 3)
  S.rect(410, 40, 58, 40, 0x6EE7A8)
  S.rect_a(400, 50, 40, 20, 0x000000, 0.6)
  S.bitmap(12, 100, 16, 16, grad)
  S.bitmap1(40, 104, 8, 8, smile, 0xFFDD00)
  S.bitmap1(56, 104, 8, 8, smile, 0x000000, 0xFFFFFF)
  (0..11).each { |i| S.rect(80 + i * 16, 100, 14, 16, C.hsv(i * 30, 1.0, 1.0)) }
  S.text("touch #{touch}", 280, 102)

  S.round(12, 140, 200, 36, 6, 0x24314A)
  S.text("PRESS (#{presses})", 112, 148, :med, 0xE6EAF2, :center)
  S.round(230, 140, 238, 36, 6, 0x24314A)
  S.round(230, 140, (238 * level).to_i, 36, 6, 0x6EE7A8)
  S.text("LEVEL #{level.round(2)}", 349, 148, :med, 0x0B1220, :center)
  S.focus_begin
  S.focus_button(1, 12, 140, 200, 36)
  S.focus_value(2, 230, 140, 238, 36, level, 0.0, 1.0, 0.05)
  S.focus_end
  S.link_page("SCREEN")
  S.link_encoder(1, "LEVEL", level.round(2).to_s)
  S.text("focus #{Vibe::Focus.focus} editing #{Vibe::Focus.editing?}", 12, 190, :small, 0x8A93A6)
end

Vibe.run
