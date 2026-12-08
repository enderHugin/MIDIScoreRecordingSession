# make_icon.py
"""Genera resources/icon.png: una hoja de partitura (proporción A4) dibujada con una sola regla.

- Márgenes iguales a los cuatro lados; el mismo grosor de línea para todo.
- Título centrado arriba y autor debajo a la derecha, como en una partitura de verdad.
- Tres pentagramas idénticos, a la misma distancia, cada uno con su clave de sol y su barra.
- Las notas tienen sentido: una escala de do mayor que sube de pentagrama en pentagrama
  (do re mi fa | sol la si do | re mi fa sol) y acaba en blanca con doble barra final.

Uso: python tools/make_icon.py resources/icon.png resources/fonts/Bravura.otf [vista_previa.png]
"""
import sys
from PIL import Image, ImageDraw, ImageFilter, ImageFont

S = 1024                       # se dibuja grande y se reduce al final (bordes suaves)
H = 960                        # alto de la hoja
W = round(H / 2 ** 0.5)        # ancho: proporción A4 (1 : 1,414)
X0 = (S - W) // 2
Y0 = (S - H) // 2
FOLD = 130                     # esquina doblada
LINE = 9                       # grosor de todas las líneas
INK = (34, 34, 34, 255)
EDGE = (90, 90, 90, 255)
ACCENT = (0, 128, 128, 255)    # el verde azulado de siempre, solo en el título
MARGIN = 74                    # margen interior, igual a los cuatro lados

img = Image.new("RGBA", (S, S), (0, 0, 0, 0))

# Sombra suave
shadow = Image.new("RGBA", (S, S), (0, 0, 0, 0))
ImageDraw.Draw(shadow).polygon(
    [(X0 + 14, Y0 + 20), (X0 + W - FOLD + 14, Y0 + 20), (X0 + W + 14, Y0 + FOLD + 20),
     (X0 + W + 14, Y0 + H + 20), (X0 + 14, Y0 + H + 20)], fill=(0, 0, 0, 100))
img.alpha_composite(shadow.filter(ImageFilter.GaussianBlur(14)))

d = ImageDraw.Draw(img)
sheet = [(X0, Y0), (X0 + W - FOLD, Y0), (X0 + W, Y0 + FOLD), (X0 + W, Y0 + H), (X0, Y0 + H)]
d.polygon(sheet, fill=(255, 255, 255, 255), outline=EDGE, width=LINE + 1)
d.polygon([(X0 + W - FOLD, Y0), (X0 + W - FOLD, Y0 + FOLD), (X0 + W, Y0 + FOLD)],
          fill=(222, 232, 232, 255), outline=EDGE, width=LINE + 1)

left, right = X0 + MARGIN, X0 + W - MARGIN

# Título (centrado, en el color de la casa) y autor (a la derecha, gris)
title_w = (right - left) * 0.56
cx = (left + right) / 2
d.rounded_rectangle([cx - title_w / 2, Y0 + 104, cx + title_w / 2, Y0 + 104 + 34], radius=17, fill=ACCENT)
d.rounded_rectangle([right - (right - left) * 0.30, Y0 + 168, right, Y0 + 168 + 18], radius=9, fill=(150, 150, 150, 255))

# Tres pentagramas iguales, repartidos a la misma distancia hasta el margen de abajo
GAP = 29                                   # distancia entre líneas del pentagrama
STAFF_H = GAP * 4
first_top = Y0 + 272
last_bottom = Y0 + H - MARGIN - GAP        # deja sitio a la nota más grave
step = (last_bottom - STAFF_H - first_top) / 2

font = ImageFont.truetype(sys.argv[2], GAP * 4)   # en Bravura, 1 em = alto del pentagrama
CLEF, HEAD_BLACK, HEAD_HALF = chr(0xE050), chr(0xE0A4), chr(0xE0A3)
head_w = font.getbbox(HEAD_BLACK)[2] - font.getbbox(HEAD_BLACK)[0]

# Escala de do mayor en clave de sol: posición en el pentagrama (0 = línea de abajo, mi; -2 = do)
scale = [-2, -1, 0, 1,   2, 3, 4, 5,   6, 7, 8, 9]
for staff in range(3):
    top = round(first_top + staff * step)
    bottom = top + STAFF_H
    for i in range(5):
        y = top + i * GAP
        d.rectangle([left, y - LINE // 2, right, y + LINE // 2], fill=INK)
    # Clave de sol, apoyada en la segunda línea (sol)
    d.text((left + 14, bottom - GAP), CLEF, font=font, fill=INK, anchor="ls")
    # Barra al final (doble y final en el último pentagrama)
    if staff < 2:
        d.rectangle([right - LINE, top - LINE // 2, right, bottom + LINE // 2], fill=INK)
    else:
        d.rectangle([right - LINE * 4, top - LINE // 2, right - LINE * 3, bottom + LINE // 2], fill=INK)
        d.rectangle([right - LINE * 2, top - LINE // 2, right, bottom + LINE // 2], fill=INK)

    # Cuatro notas a la misma distancia entre la clave y la barra
    x_start, x_end = left + 135, right - 95
    for k in range(4):
        pos = scale[staff * 4 + k]
        x = x_start + k * (x_end - x_start - head_w) / 3
        y = bottom - pos * GAP / 2
        last = staff == 2 and k == 3
        # Líneas adicionales (do central y la de arriba)
        for ledger in (-2, 10):
            if (ledger < 0 and pos <= ledger) or (ledger > 8 and pos >= ledger):
                ly = bottom - ledger * GAP / 2
                d.rectangle([x - 14, ly - LINE // 2, x + head_w + 14, ly + LINE // 2], fill=INK)
        d.text((x, y), HEAD_HALF if last else HEAD_BLACK, font=font, fill=INK, anchor="ls")
        # Plica: hacia arriba por debajo de la línea del medio, hacia abajo por encima
        if pos < 4:
            d.rectangle([x + head_w - LINE, y - GAP * 3.5, x + head_w, y - GAP * 0.2], fill=INK)
        else:
            d.rectangle([x, y + GAP * 0.2, x + LINE, y + GAP * 3.5], fill=INK)

img.resize((256, 256), Image.LANCZOS).save(sys.argv[1])

if len(sys.argv) > 3:
    # Vista previa: el icono a varios tamaños, para ver que se entiende también pequeño
    sizes = [256, 64, 48, 32, 16]
    prev = Image.new("RGBA", (sum(sizes) + 20 * len(sizes), 276), (235, 235, 235, 255))
    x = 10
    for s in sizes:
        prev.alpha_composite(img.resize((s, s), Image.LANCZOS), (x, 10))
        x += s + 20
    prev.save(sys.argv[3])
