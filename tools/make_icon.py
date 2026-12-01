# make_icon.py
# Genera resources/icon.png: pentagrama con una corchea sobre fondo verde azulado (como las barras de Midisoft).
import sys
from PIL import Image, ImageDraw, ImageFont
S = 1024
img = Image.new("RGBA", (S, S), (0, 0, 0, 0))
d = ImageDraw.Draw(img)
d.rounded_rectangle([40, 40, S - 40, S - 40], radius=190, fill=(0, 128, 128, 255))
d.rounded_rectangle([110, 160, S - 110, S - 160], radius=60, fill=(255, 255, 255, 255))
for i in range(5):
    y = 330 + i * 80
    d.rectangle([170, y - 6, S - 170, y + 6], fill=(40, 40, 40, 255))
font = ImageFont.truetype(sys.argv[2], 440)
d.text((S * 0.36, 572), chr(0xE1D7), font=font, fill=(0, 0, 0, 255), anchor="ls")
img.resize((256, 256), Image.LANCZOS).save(sys.argv[1])
