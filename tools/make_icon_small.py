# make_icon_small.py
"""Genera resources/icon_small.png: la misma hoja que icon.png, simplificada para 16 y 32 px.

Mismo orden que el grande (título centrado, autor a la derecha, tres pentagramas iguales con la
escala que sube), pero con tres líneas por pentagrama, más gruesas, y solo las cabezas de nota:
a ese tamaño cinco líneas finas se vuelven una mancha gris.

Uso: python tools/make_icon_small.py resources/icon_small.png [vista_previa.png]
"""
import sys
from PIL import Image, ImageDraw

S = 512
H = 480
W = round(H / 2 ** 0.5)
X0, Y0 = (S - W) // 2, (S - H) // 2
FOLD = 80
EDGE, INK, ACCENT = (70, 70, 70, 255), (30, 30, 30, 255), (0, 128, 128, 255)
MARGIN = 46

img = Image.new("RGBA", (S, S), (0, 0, 0, 0))
d = ImageDraw.Draw(img)
d.polygon([(X0, Y0), (X0 + W - FOLD, Y0), (X0 + W, Y0 + FOLD), (X0 + W, Y0 + H), (X0, Y0 + H)],
          fill=(255, 255, 255, 255), outline=EDGE, width=16)
d.polygon([(X0 + W - FOLD, Y0), (X0 + W - FOLD, Y0 + FOLD), (X0 + W, Y0 + FOLD)],
          fill=(222, 232, 232, 255), outline=EDGE, width=16)
left, right = X0 + MARGIN, X0 + W - MARGIN
cx = (left + right) / 2
tw = (right - left) * 0.6
d.rectangle([cx - tw / 2, Y0 + 52, cx + tw / 2, Y0 + 52 + 34], fill=ACCENT)

gap, line = 34, 14
tops = [Y0 + 150, Y0 + 260, Y0 + 370]
scale = [(0, 1), (2, 3), (4, 5)]          # cada pentagrama, dos notas más arriba que el anterior
for staff, top in enumerate(tops):
    for i in range(3):
        y = top + i * gap
        d.rectangle([left, y - line // 2, right, y + line // 2], fill=INK)
    bottom = top + 2 * gap
    for k, pos in enumerate(scale[staff]):
        x = left + 50 + k * (right - left - 100) / 1.6
        y = bottom - pos * gap / 2
        d.ellipse([x - 26, y - 20, x + 26, y + 20], fill=INK)

img.resize((32, 32), Image.LANCZOS).save(sys.argv[1])
if len(sys.argv) > 2:
    prev = Image.new("RGBA", (130, 52), (235, 235, 235, 255))
    prev.alpha_composite(img.resize((32, 32), Image.LANCZOS), (10, 10))
    prev.alpha_composite(img.resize((16, 16), Image.LANCZOS), (60, 18))
    prev.resize((520, 208), Image.NEAREST).save(sys.argv[2])
