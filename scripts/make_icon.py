# SPDX-License-Identifier: MIT - Copyright (c) 2026 youchan. picoruby-vibe-fm.
# Draws app/icon.png (960 x 540, 16:9): a faceted red gem whose lower half dissolves into vocoder band bars,
# on a dark background. Original art, drawn here from geometry only.  python3 scripts/make_icon.py
import math
from PIL import Image, ImageDraw, ImageFilter

W, H, S = 960, 540, 2                       # drawn at 2x, then scaled down (smooth edges)
img = Image.new("RGB", (W * S, H * S), (11, 18, 32))
d = ImageDraw.Draw(img)

# a soft vertical gradient
for y in range(H * S):
    t = y / (H * S)
    d.line([(0, y), (W * S, y)], fill=(int(11 + 10 * t), int(18 + 8 * t), int(32 + 18 * t)))

cx, cy = 480 * S, 236 * S
# glow behind the gem
glow = Image.new("RGB", img.size, (0, 0, 0))
ImageDraw.Draw(glow).ellipse([cx - 230 * S, cy - 190 * S, cx + 230 * S, cy + 190 * S], fill=(120, 20, 30))
glow = glow.filter(ImageFilter.GaussianBlur(90 * S))
img = Image.blend(img, Image.composite(glow, img, glow.convert("L")), 0.55)
d = ImageDraw.Draw(img)

# the gem: a crown (top) and a pavilion (bottom), faceted in shades of red
w, top, girdle, tip = 190 * S, cy - 120 * S, cy - 40 * S, cy + 150 * S
crown_l, crown_r = cx - w * 0.55, cx + w * 0.55
P = {
    "tl": (crown_l, top), "tr": (crown_r, top), "gl": (cx - w, girdle), "gr": (cx + w, girdle),
    "tm": (cx, top), "gm": (cx, girdle), "gml": (cx - w * 0.45, girdle), "gmr": (cx + w * 0.45, girdle),
    "tip": (cx, tip),
}
facets = [
    (["gl", "tl", "gml"], (204, 52, 45)), (["tl", "tm", "gml"], (232, 78, 64)), (["tm", "gm", "gml"], (250, 120, 100)),
    (["tm", "tr", "gmr"], (214, 60, 52)), (["tm", "gmr", "gm"], (238, 96, 80)), (["tr", "gr", "gmr"], (176, 36, 36)),
    (["gl", "gml", "tip"], (150, 24, 30)), (["gml", "gm", "tip"], (196, 44, 44)), (["gm", "gmr", "tip"], (168, 30, 34)),
    (["gmr", "gr", "tip"], (122, 18, 26)),
]
for pts, col in facets:
    d.polygon([P[p] for p in pts], fill=col)
for a, b in [("gl", "gr"), ("tl", "tr"), ("gl", "tl"), ("tr", "gr"), ("gl", "tip"), ("gr", "tip"),
             ("tl", "gml"), ("tm", "gml"), ("tm", "gmr"), ("tr", "gmr"), ("gml", "tip"), ("gmr", "tip"), ("tm", "gm"),
             ("gm", "tip")]:
    d.line([P[a], P[b]], fill=(255, 190, 170), width=2 * S)

# vocoder bands: 16 bars under the gem, their heights a smooth vowel-like spectrum, fading out to the sides
n, bw, gap = 16, 34 * S, 8 * S
x0 = cx - (n * bw + (n - 1) * gap) // 2
base = 500 * S
for i in range(n):
    f = i / (n - 1)
    h = (0.35 + 0.65 * math.exp(-((f - 0.22) / 0.16) ** 2) + 0.55 * math.exp(-((f - 0.6) / 0.12) ** 2)) * 110 * S
    fade = 1 - abs(f - 0.5) * 0.9
    col = (int(255 * fade + 11 * (1 - fade)), int(106 * fade + 18 * (1 - fade)), int(26 * fade + 32 * (1 - fade)))
    x = x0 + i * (bw + gap)
    d.rounded_rectangle([x, base - h, x + bw, base], radius=6 * S, fill=col)

img = img.resize((W, H), Image.LANCZOS)
img.save("app/icon.png", optimize=True)
print("app/icon.png", img.size)
