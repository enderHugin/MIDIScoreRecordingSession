# make_icon.py
"""Genera resources/icon.png: una hoja de papel vertical (proporción A4) con un pentagrama y una corchea.

Uso: python tools/make_icon.py resources/icon.png resources/fonts/Bravura.otf
"""
import sys
from PIL import Image, ImageDraw, ImageFilter, ImageFont

S = 1024                       # se dibuja grande y se reduce al final (bordes suaves)
H = 960                        # alto de la hoja
W = round(H / 2 ** 0.5)        # ancho: proporción A4 (1 : 1,414)
X0 = (S - W) // 2
Y0 = (S - H) // 2
FOLD = 150                     # esquina doblada

img = Image.new("RGBA", (S, S), (0, 0, 0, 0))

# sombra suave
shadow = Image.new("RGBA", (S, S), (0, 0, 0, 0))
ImageDraw.Draw(shadow).polygon(
    [(X0 + 14, Y0 + 20), (X0 + W - FOLD + 14, Y0 + 20), (X0 + W + 14, Y0 + FOLD + 20),
     (X0 + W + 14, Y0 + H + 20), (X0 + 14, Y0 + H + 20)], fill=(0, 0, 0, 110))
img.alpha_composite(shadow.filter(ImageFilter.GaussianBlur(14)))

d = ImageDraw.Draw(img)
sheet = [(X0, Y0), (X0 + W - FOLD, Y0), (X0 + W, Y0 + FOLD), (X0 + W, Y0 + H), (X0, Y0 + H)]
d.polygon(sheet, fill=(255, 255, 255, 255), outline=(90, 90, 90, 255), width=10)
# la esquina doblada
d.polygon([(X0 + W - FOLD, Y0), (X0 + W - FOLD, Y0 + FOLD), (X0 + W, Y0 + FOLD)],
          fill=(214, 226, 226, 255), outline=(90, 90, 90, 255), width=10)

# franja verde azulada arriba, como las barras de título de Midisoft
d.rectangle([X0 + 70, Y0 + 70, X0 + W - FOLD - 30, Y0 + 110], fill=(0, 128, 128, 255))

# pentagrama y corchea
gap = 62
top = Y0 + 330
for i in range(5):
    y = top + i * gap
    d.rectangle([X0 + 60, y - 6, X0 + W - 60, y + 6], fill=(40, 40, 40, 255))
font = ImageFont.truetype(sys.argv[2], gap * 4 * 1.25)
d.text((X0 + W * 0.30, top + gap * 3), chr(0xE1D7), font=font, fill=(0, 0, 0, 255), anchor="ls")

# segundo pentagrama más tenue (sugiere una partitura)
top2 = Y0 + 720
for i in range(5):
    y = top2 + i * 30
    d.rectangle([X0 + 60, y - 4, X0 + W - 60, y + 4], fill=(150, 150, 150, 255))

img.resize((256, 256), Image.LANCZOS).save(sys.argv[1])
