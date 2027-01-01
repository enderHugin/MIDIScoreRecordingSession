# hacer_copos.py
"""Dibuja los copos de nieve del programa (resources/texturas/copos_*.png). Son dibujos propios, hechos por este
script, punto a punto: no salen de ninguna imagen ajena.

    python3 tools/copos/hacer_copos.py            # escribe los cuatro PNG en resources/texturas
    python3 tools/copos/hacer_copos.py --ver x.png  # además, una hoja para verlos juntos

Cada copo es un cristal de seis brazos iguales: un brazo se describe con trazos (segmentos, puntos y aros) y se repite
girado seis veces. Se pinta calculando, para cada punto, lo lejos que queda del trazo más cercano; así los bordes
salen suaves a cualquier tamaño y con cualquier giro.

Lo que usa el programa (src/ui/Style.cpp):
- copos_piezas.png: 8 x 4 casillas de 48 px con 31 copos sueltos, centrados en (23,5 ; 23,5), de grandes a pequeños.
  De ahí salen «Copos de nieve (muchos)» y «(sueltos, nevando)», que el programa esparce uno a uno.
- copos_estampado.png: 256 x 256, se repite sin costura: el estampado.
- copos_muchos.png y copos_sueltos.png: 256 x 256, sin costura: las muestras de esas dos texturas.
Blanco sobre negro: lo blanco es lo que aclara.
"""
import argparse
import math
from pathlib import Path

import numpy as np
from PIL import Image

RAIZ = Path(__file__).resolve().parent.parent.parent
DESTINO = RAIZ / "resources" / "texturas"
CASILLA, ANCHO_ATLAS = 48, 8


# ---------------------------------------------------------------------------------------------------------------
# Un copo: trazos de UN brazo (que apunta hacia +x, con el centro en el origen y el radio 1), que luego se repiten
# girados seis veces. Cada trazo: ("s", x1, y1, x2, y2, grosor) segmento; ("p", x, y, radio) punto relleno;
# ("a", radio, grosor) aro con centro en el origen. Los grosores, en fracción del radio.
def rama(t, largo, angulo=60.0, grosor=0.075, sub=None):
    """Un par de ramas que salen del brazo a la altura t (0 centro, 1 punta), hacia la punta, con ese ángulo."""
    a = math.radians(angulo)
    out = []
    for lado in (1, -1):
        x2, y2 = t + largo * math.cos(a), lado * largo * math.sin(a)
        out.append(("s", t, 0.0, x2, y2, grosor))
        if sub:  # una ramita a media rama, paralela al brazo
            u, l2 = sub
            xm, ym = t + largo * u * math.cos(a), lado * largo * u * math.sin(a)
            out.append(("s", xm, ym, xm + l2, ym, grosor * 0.85))
    return out


def brazo(desde, hasta, grosor=0.09):
    return [("s", desde, 0.0, hasta, 0.0, grosor)]


def rombo(x, medio_largo, medio_ancho, grosor=0.07):
    """Un rombo hueco en el brazo, con el centro en x."""
    p = [(x - medio_largo, 0.0), (x, medio_ancho), (x + medio_largo, 0.0), (x, -medio_ancho)]
    return [("s", *p[i], *p[(i + 1) % 4], grosor) for i in range(4)]


def red(radio, grosor=0.07):
    """El lado del hexágono que une este brazo con el siguiente (al repetirse seis veces, un hexágono entero)."""
    a = math.radians(60)
    return [("s", radio, 0.0, radio * math.cos(a), radio * math.sin(a), grosor)]


DISEÑOS = {
    # Los grandes (de 14 a 21 px de radio): con detalle
    "dendrita": brazo(0.13, 1.0, 0.085) + rama(0.34, 0.30, 60, 0.07) + rama(0.57, 0.24, 60, 0.07) + rama(0.79, 0.14, 60, 0.07)
                + [("a", 0.13, 0.07)],
    "helecho": brazo(0.0, 1.0, 0.08) + rama(0.24, 0.20, 60, 0.06) + rama(0.41, 0.23, 60, 0.06) + rama(0.58, 0.19, 60, 0.06)
               + rama(0.74, 0.14, 60, 0.06) + rama(0.88, 0.08, 60, 0.06) + [("p", 0.0, 0.0, 0.09)],
    "placas": brazo(0.20, 0.86, 0.085) + red(0.20, 0.08) + red(0.46, 0.065) + rama(0.46, 0.25, 60, 0.07, (0.55, 0.13))
              + rombo(0.89, 0.105, 0.075, 0.065) + [("p", 0.0, 0.0, 0.065)],
    "horquilla": brazo(0.12, 0.80, 0.085) + rama(0.80, 0.21, 34, 0.075) + rama(0.42, 0.27, 60, 0.07) + rama(0.62, 0.13, 60, 0.065)
                 + [("a", 0.12, 0.07), ("p", 0.0, 0.0, 0.04)],
    "rueda": brazo(0.24, 0.95, 0.08) + [("a", 0.24, 0.075)] + rama(0.50, 0.19, 90, 0.065) + rama(0.73, 0.22, 52, 0.07)
             + [("p", 1.0, 0.0, 0.07)],
    "cristal": brazo(0.0, 0.70, 0.085) + red(0.30, 0.065) + red(0.58, 0.07) + rombo(0.84, 0.15, 0.09, 0.065) + rama(0.58, 0.16, 75, 0.06),
    "pluma": brazo(0.0, 1.0, 0.08) + rama(0.30, 0.34, 48, 0.065) + rama(0.54, 0.26, 48, 0.065) + rama(0.76, 0.16, 48, 0.065)
             + [("p", 0.0, 0.0, 0.10)],
    "estrella": brazo(0.0, 1.0, 0.09) + rama(0.50, 0.30, 60, 0.075) + rama(0.76, 0.16, 60, 0.07) + red(0.22, 0.07),
    "aguja": brazo(0.16, 1.0, 0.08) + rama(0.40, 0.20, 40, 0.065) + rama(0.60, 0.20, 40, 0.065) + rama(0.80, 0.14, 40, 0.065)
             + [("a", 0.16, 0.07)] + rama(0.16, 0.16, 90, 0.06),
    "corona": brazo(0.0, 0.78, 0.09) + red(0.40, 0.07) + rama(0.78, 0.22, 60, 0.08) + rama(0.40, 0.18, 60, 0.07) + [("p", 0.78, 0.0, 0.065)],
    "dendrita2": brazo(0.14, 1.0, 0.095) + rama(0.42, 0.30, 60, 0.08) + rama(0.70, 0.19, 60, 0.08) + [("a", 0.14, 0.08)],
    # Los medianos (de 8 a 13 px): menos trazos, para que no se empasten
    "sencillo": brazo(0.0, 1.0, 0.105) + rama(0.50, 0.28, 60, 0.09) + rama(0.78, 0.15, 60, 0.085),
    "tridente": brazo(0.0, 0.82, 0.105) + rama(0.82, 0.20, 40, 0.095) + rama(0.45, 0.22, 60, 0.09),
    "hexagono": brazo(0.30, 1.0, 0.105) + red(0.30, 0.095) + rama(0.66, 0.22, 60, 0.09),
    "flor": brazo(0.0, 0.74, 0.105) + rombo(0.86, 0.14, 0.10, 0.085) + rama(0.40, 0.18, 60, 0.085),
    "rayos": brazo(0.0, 1.0, 0.13) + rama(0.66, 0.22, 60, 0.115),
    # Los pequeños (hasta 7 px): poco más que una estrella
    "asterisco": brazo(0.0, 1.0, 0.17) + [("p", 0.0, 0.0, 0.17)],
    "chispa": brazo(0.0, 0.92, 0.17) + [("p", 0.92, 0.0, 0.13)],
    "fina": brazo(0.0, 1.0, 0.15),
}

# Las 31 piezas del atlas: (diseño, radio en px, giro en grados). Los radios, como los de siempre, para que las
# texturas queden igual de llenas. De grandes a pequeños; las ocho primeras son las grandes de «muchos».
PIEZAS = [
    ("dendrita", 21.0, 0), ("placas", 19.1, 30), ("helecho", 19.0, 0), ("horquilla", 17.3, 30),
    ("rueda", 16.2, 0), ("pluma", 15.9, 30), ("cristal", 15.1, 0), ("estrella", 14.2, 30),
    ("sencillo", 10.0, 0), ("hexagono", 10.6, 30), ("aguja", 15.1, 0), ("corona", 13.7, 30),
    ("dendrita2", 13.7, 30), ("estrella", 13.0, 0), ("horquilla", 13.2, 0), ("flor", 12.5, 0),
    ("tridente", 11.2, 0), ("flor", 10.6, 30), ("sencillo", 9.7, 30), ("rayos", 9.1, 0),
    ("tridente", 9.2, 30), ("rayos", 7.0, 0), ("rayos", 8.4, 30), ("chispa", 6.5, 30),
    ("asterisco", 5.6, 0), ("fina", 5.6, 30), ("chispa", 5.6, 0), ("fina", 5.0, 0),
    ("asterisco", 5.6, 30), ("chispa", 5.4, 30), ("fina", 4.0, 0),
]


def trazos_de(nombre):
    """Los trazos del copo entero: los de un brazo, repetidos en las seis direcciones."""
    segs, puntos, aros = [], [], []
    for t in DISEÑOS[nombre]:
        if t[0] == "a":
            aros.append(t[1:])
            continue
        for k in range(6):
            c, s = math.cos(k * math.pi / 3), math.sin(k * math.pi / 3)
            if t[0] == "s":
                _, x1, y1, x2, y2, g = t
                segs.append((x1 * c - y1 * s, x1 * s + y1 * c, x2 * c - y2 * s, x2 * s + y2 * c, g))
            else:
                _, x, y, r = t
                puntos.append((x * c - y * s, x * s + y * c, r))
    return segs, puntos, aros


def alcance(nombre):
    """Hasta dónde llega el dibujo (contando el grosor de los trazos), con el brazo de largo 1."""
    segs, puntos, aros = trazos_de(nombre)
    lejos = [math.hypot(x2, y2) + g / 2 for _x1, _y1, x2, y2, g in segs] + [math.hypot(x1, y1) + g / 2 for x1, y1, _x2, _y2, g in segs]
    lejos += [math.hypot(x, y) + r for x, y, r in puntos] + [r + g / 2 for r, g in aros]
    return max(lejos)


def pinta(nombre, radio, giro_grados, cx, cy, ancho, alto, muestras=4):
    """El copo pintado en una hoja de ancho x alto (valores de 0 a 1), con el centro en (cx, cy), en píxeles.
    «radio» es hasta dónde llega lo pintado, en píxeles."""
    segs, puntos, aros = trazos_de(nombre)
    radio = radio / alcance(nombre)  # (de aquí en adelante, los píxeles que mide el brazo de largo 1)
    n = muestras
    # Puntos de muestra (varios por píxel), en coordenadas del copo: radio 1, giro deshecho
    ys, xs = np.mgrid[0:alto * n, 0:ancho * n]
    px = ((xs + 0.5) / n - 0.5 - cx) / radio
    py = ((ys + 0.5) / n - 0.5 - cy) / radio
    a = -math.radians(giro_grados - 90.0)  # (giro 0: un brazo hacia arriba)
    x = px * math.cos(a) - py * math.sin(a)
    y = px * math.sin(a) + py * math.cos(a)
    borde = 0.3 / radio  # el suavizado del borde, en unidades del copo (lo demás lo hacen las varias muestras por píxel)
    out = np.zeros_like(x)
    minimo = 1.0 / radio  # ningún trazo más fino que 1 px: si no, los copos pequeños se deshacen

    def cubre(dist, grosor):
        g = max(grosor, minimo)
        return np.clip((g / 2 - dist) / (2 * borde) + 0.5, 0.0, 1.0)

    for x1, y1, x2, y2, g in segs:
        dx, dy = x2 - x1, y2 - y1
        t = np.clip(((x - x1) * dx + (y - y1) * dy) / (dx * dx + dy * dy), 0.0, 1.0)
        out = np.maximum(out, cubre(np.hypot(x - (x1 + t * dx), y - (y1 + t * dy)), g))
    for x0, y0, r in puntos:
        out = np.maximum(out, cubre(np.hypot(x - x0, y - y0), 2 * r))
    for r, g in aros:
        out = np.maximum(out, cubre(np.abs(np.hypot(x, y) - r), g))
    return out.reshape(alto, n, ancho, n).mean(axis=(1, 3))


def atlas():
    hoja = np.zeros((CASILLA * 4, CASILLA * ANCHO_ATLAS))
    for i, (nombre, radio, giro) in enumerate(PIEZAS):
        ox, oy = i % ANCHO_ATLAS * CASILLA, i // ANCHO_ATLAS * CASILLA
        hoja[oy:oy + CASILLA, ox:ox + CASILLA] = pinta(nombre, radio - 0.4, giro, 23.5, 23.5, CASILLA, CASILLA)
    return hoja


def estampa(hoja, nombre, radio, giro, cx, cy):
    """Pone un copo en una hoja que se repite: lo que se sale por un borde entra por el contrario."""
    alto, ancho = hoja.shape
    m = int(math.ceil(radio)) + 2
    x0, y0 = int(math.floor(cx)) - m, int(math.floor(cy)) - m
    trozo = pinta(nombre, radio, giro, cx - x0, cy - y0, 2 * m + 1, 2 * m + 1)
    yy = (np.arange(y0, y0 + 2 * m + 1) % alto)[:, None]
    xx = (np.arange(x0, x0 + 2 * m + 1) % ancho)[None, :]
    hoja[yy, xx] = np.maximum(hoja[yy, xx], trozo)


def estampado():
    """El estampado: copos al tresbolillo (una fila de grandes y una de medianos, cada una desplazada media casilla),
    con un par de puntos por casilla en los huecos. 256 = 4 casillas de 64 a lo ancho y a lo alto."""
    hoja = np.zeros((256, 256))
    grandes = ["dendrita", "estrella", "horquilla", "rueda"]
    medianos = ["sencillo", "tridente", "flor", "hexagono"]
    for j in range(4):
        for i in range(4):
            cx, cy = 32 + 64 * i, 16 + 64 * j
            estampa(hoja, grandes[(i + j) % 4], 14.5, 30 * ((i + j) % 2), cx, cy)                    # fila de grandes
            estampa(hoja, medianos[(i + 2 * j) % 4], 9.6, 30 * (i % 2), cx + 32, cy + 32)            # fila de medianos
            for dx, dy in ((16, 17), (-15, -17)):                                                    # puntos, en dos diagonales
                estampa(hoja, "asterisco", 1.5, 0, cx + dx, cy + dy)
    return hoja


def esparcidos(semilla, tandas, ancho=256, alto=256):
    """Copos echados al azar en una hoja que se repite, sin pisarse: cada tanda es
    (cuántos, piezas entre las que elegir, tamaño mínimo y máximo respecto al de la pieza, hueco entre copos)."""
    rnd = np.random.RandomState(semilla)
    hoja = np.zeros((alto, ancho))
    puestos = []
    for cuantos, piezas, tmin, tmax, hueco in tandas:
        for _ in range(cuantos):
            nombre, radio, _giro = PIEZAS[piezas[rnd.randint(len(piezas))]]
            r = radio * (tmin + (tmax - tmin) * rnd.rand())
            for _intento in range(40):
                x, y = rnd.rand() * ancho, rnd.rand() * alto
                libre = True
                for ox, oy, orr in puestos:
                    dx, dy = abs(x - ox), abs(y - oy)
                    dx, dy = min(dx, ancho - dx), min(dy, alto - dy)
                    if dx * dx + dy * dy < (r + orr + hueco) ** 2:
                        libre = False
                        break
                if libre:
                    puestos.append((x, y, r))
                    estampa(hoja, nombre, r, rnd.rand() * 60.0, x, y)
                    break
    return hoja


def muchos():
    return esparcidos(2412, [(34, list(range(0, 8)), 0.80, 1.05, 0.5), (50, list(range(8, 16)), 0.60, 0.95, 0.5),
                             (90, list(range(16, 24)), 0.60, 0.90, 0.5), (140, list(range(24, 31)), 0.50, 0.90, 0.5)])


def sueltos():
    return esparcidos(2414, [(5, list(range(14, 18)), 0.85, 1.15, 3.0), (9, list(range(17, 22)), 0.80, 1.15, 3.0),
                             (17, list(range(21, 31)), 0.80, 1.10, 2.0), (12, list(range(24, 31)), 0.45, 0.75, 2.0)])


def guarda(hoja, nombre):
    img = Image.fromarray(np.clip(np.round(hoja * 255.0), 0, 255).astype(np.uint8), "L")
    img.save(DESTINO / nombre, optimize=True)
    return img


def main():
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("--ver", help="escribe además una hoja con los cuatro, para verlos juntos")
    args = ap.parse_args()
    hechos = [guarda(muchos(), "copos_muchos.png"), guarda(estampado(), "copos_estampado.png"),
              guarda(sueltos(), "copos_sueltos.png"), guarda(atlas(), "copos_piezas.png")]
    for img, nombre in zip(hechos, ("muchos", "estampado", "sueltos", "piezas")):
        a = np.asarray(img)
        print("%-10s %s  media %.1f  claros %.1f %%" % (nombre, img.size, a.mean(), (a > 128).mean() * 100))
    if args.ver:
        ancho = sum(i.size[0] for i in hechos) + 10 * (len(hechos) + 1)
        hoja = Image.new("L", (ancho, max(i.size[1] for i in hechos) + 20), 40)
        x = 10
        for i in hechos:
            hoja.paste(i, (x, 10))
            x += i.size[0] + 10
        hoja.save(args.ver)


if __name__ == "__main__":
    main()
