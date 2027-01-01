# hacer_fondos.py
"""Dibuja los dos fondos de Navidad del programa (resources/fondos/navidad_luna.jpg y navidad_aurora.jpg). Son dibujos
propios, hechos por este script, forma a forma: no salen de ninguna imagen ajena ni de un generador de imágenes.

    python3 tools/fondos/hacer_fondos.py              # escribe los dos JPG en resources/fondos
    python3 tools/fondos/hacer_fondos.py --ver x.png  # además, una hoja con los dos a mitad de tamaño

- navidad_luna.jpg: «Noche de Navidad»: luna llena, un trineo con renos que cruza por delante, una cabaña con luz,
  abetos nevados y montes.
- navidad_aurora.jpg: «Bosque nevado con aurora»: la aurora sobre un claro, abetos nevados y tres con luces.

Se pintan al doble de tamaño (2560 x 1440) y se reducen a 1280 x 720. Todo sale de números fijos (las semillas de
abajo): cada vez que se ejecuta da exactamente las mismas imágenes.
"""
import argparse
import math
from pathlib import Path

import numpy as np
from PIL import Image, ImageDraw

RAIZ = Path(__file__).resolve().parent.parent.parent
DESTINO = RAIZ / "resources" / "fondos"
ANCHO, ALTO, K = 1280, 720, 2  # tamaño final, y cuántas veces más grande se pinta
W, H = ANCHO * K, ALTO * K


# ---------------------------------------------------------------------------------------------------------------
# Utilidades: colores, ruido suave, desenfoque
def rgb(hexa):
    hexa = hexa.lstrip("#")
    return np.array([int(hexa[i:i + 2], 16) / 255.0 for i in (0, 2, 4)], dtype=np.float32)


def suave(a, b, x):
    t = np.clip((x - a) / (b - a), 0.0, 1.0)
    return t * t * (3.0 - 2.0 * t)


def ruido(rnd, w, h, celda):
    """Ruido suave de 0 a 1: números al azar en una cuadrícula de «celda» píxeles, unidos con curvas."""
    gw, gh = int(w / celda) + 3, int(h / celda) + 3
    g = rnd.rand(gh, gw).astype(np.float32)
    im = Image.fromarray(g, "F").resize((int(gw * celda), int(gh * celda)), Image.BICUBIC)
    return np.clip(np.asarray(im)[int(celda):int(celda) + h, int(celda):int(celda) + w], 0.0, 1.0)


def nubes(rnd, w, h, celda, octavas=4):
    """Varias capas de ruido, cada una el doble de fina y la mitad de fuerte."""
    total, peso, amp = np.zeros((h, w), np.float32), 0.0, 1.0
    for o in range(octavas):
        total += ruido(rnd, w, h, max(2.0, celda / 2 ** o)) * amp
        peso += amp
        amp *= 0.5
    return total / peso


def ruido1d(rnd, n, celda, octavas=3):
    total, peso, amp = np.zeros(n, np.float32), 0.0, 1.0
    x = np.arange(n, dtype=np.float32)
    for o in range(octavas):
        c = max(2.0, celda / 2 ** o)
        nudos = rnd.rand(int(n / c) + 3).astype(np.float32)
        p = x / c
        i = p.astype(np.int32)
        t = p - i
        t = t * t * (3.0 - 2.0 * t)
        total += (nudos[i] * (1.0 - t) + nudos[i + 1] * t) * amp
        peso += amp
        amp *= 0.5
    return total / peso


def _caja(a, r, eje):
    """Media de los 2r+1 vecinos a lo largo de un eje (los bordes se repiten)."""
    relleno = [(0, 0)] * a.ndim
    relleno[eje] = (r + 1, r)
    c = np.cumsum(np.pad(a, relleno, mode="edge"), axis=eje, dtype=np.float64)
    n = a.shape[eje]
    alto, bajo = [slice(None)] * a.ndim, [slice(None)] * a.ndim
    alto[eje], bajo[eje] = slice(2 * r + 1, 2 * r + 1 + n), slice(0, n)
    return ((c[tuple(alto)] - c[tuple(bajo)]) / (2 * r + 1)).astype(np.float32)


def desenfoca(a, sigma):
    """Desenfoque suave (tres medias seguidas equivalen casi a una campana de Gauss)."""
    if sigma < 0.35:
        return a
    r = max(1, int(round((math.sqrt(4.0 * sigma * sigma + 1.0) - 1.0) / 2.0)))
    for _ in range(3):
        a = _caja(_caja(a, r, 0), r, 1)
    return a


def desenfoca_mucho(a, sigma, f=4):
    """Para halos grandes: se encoge, se desenfoca y se vuelve a agrandar (mucho más rápido)."""
    h, w = a.shape[:2]
    p = a.reshape(h // f, f, w // f, f, *a.shape[2:]).mean(axis=(1, 3)).astype(np.float32)
    p = desenfoca(p, sigma / f)
    if p.ndim == 2:
        return np.asarray(Image.fromarray(p, "F").resize((w, h), Image.BILINEAR))
    return np.stack([np.asarray(Image.fromarray(np.ascontiguousarray(p[..., i]), "F").resize((w, h), Image.BILINEAR)) for i in range(3)], axis=-1)


def elipse(cx, cy, rx, ry, giro=0.0, n=40):
    a = math.radians(giro)
    return [(cx + rx * math.cos(t) * math.cos(a) - ry * math.sin(t) * math.sin(a),
             cy + rx * math.cos(t) * math.sin(a) + ry * math.sin(t) * math.cos(a)) for t in np.linspace(0, 2 * math.pi, n, endpoint=False)]


def mueve(pts, ox, oy, escala=1.0, giro=0.0):
    a = math.radians(giro)
    c, s = math.cos(a) * escala, math.sin(a) * escala
    return [(ox + x * c - y * s, oy + x * s + y * c) for x, y in pts]


# ---------------------------------------------------------------------------------------------------------------
# El lienzo (colores de 0 a 1) y las capas con formas. Las medidas se dan siempre en píxeles de la imagen final.
class Capa:
    """Un trozo del lienzo donde se dibujan formas llenas (blanco = está). Se pinta más grande y se reduce: bordes suaves."""

    def __init__(self, x0, y0, w, h, fino=2):
        self.x0, self.y0 = int(math.floor(x0)), int(math.floor(y0))
        self.w, self.h, self.s = int(math.ceil(w)) + 1, int(math.ceil(h)) + 1, K * fino
        self.im = Image.new("L", (self.w * self.s, self.h * self.s), 0)
        self.d = ImageDraw.Draw(self.im)

    def _p(self, pts):
        return [((x - self.x0) * self.s, (y - self.y0) * self.s) for x, y in pts]

    def pol(self, pts, v=255):
        self.d.polygon(self._p(pts), fill=v)

    def lin(self, pts, ancho, v=255):
        p, a = self._p(pts), max(1, int(round(ancho * self.s)))
        self.d.line(p, fill=v, width=a, joint="curve")
        for x, y in (p[0], p[-1]):  # puntas redondas
            self.d.ellipse([x - a / 2, y - a / 2, x + a / 2, y + a / 2], fill=v)

    def mascara(self):
        return np.asarray(self.im.resize((self.w * K, self.h * K), Image.BOX), dtype=np.float32) / 255.0


class Lienzo:
    def __init__(self):
        self.c = np.zeros((H, W, 3), np.float32)

    def _trozo(self, x0, y0, m):
        """Dónde cae en el lienzo un trozo de h x w puesto en (x0, y0) (en píxeles del lienzo), recortado a sus bordes."""
        h, w = m.shape[:2]
        ax, ay, bx, by = max(0, x0), max(0, y0), min(W, x0 + w), min(H, y0 + h)
        if bx <= ax or by <= ay:
            return None
        return (slice(ay, by), slice(ax, bx)), (slice(ay - y0, by - y0), slice(ax - x0, bx - x0))

    def pinta(self, x0, y0, m, color, alfa=1.0):
        """Cubre con ese color donde la máscara vale 1. «color» puede ser uno solo o uno por punto."""
        t = self._trozo(x0, y0, m)
        if t is None:
            return
        aqui, alli = t
        a = (m[alli] * alfa)[..., None]
        col = color[alli] if getattr(color, "ndim", 1) == 3 else color
        self.c[aqui] = self.c[aqui] * (1.0 - a) + col * a

    def suma(self, x0, y0, m, color, cuanto=1.0):
        """Añade luz (no tapa lo de debajo)."""
        t = self._trozo(x0, y0, m)
        if t is None:
            return
        aqui, alli = t
        col = color[alli] if getattr(color, "ndim", 1) == 3 else color
        self.c[aqui] += (m[alli] * cuanto)[..., None] * col

    def capa(self, capa, color, alfa=1.0, desenfoque=0.0):
        m = capa.mascara()
        if desenfoque > 0:
            m = desenfoca(m, desenfoque * K)
        self.pinta(capa.x0 * K, capa.y0 * K, m, color, alfa)

    def luz(self, cx, cy, radio, color, cuanto=1.0):
        """Un punto de luz con su halo: fuerte en el centro, y se apaga con la distancia."""
        r = int(math.ceil(radio * K * 3.0))
        yy, xx = np.mgrid[-r:r + 1, -r:r + 1].astype(np.float32)
        d2 = (xx * xx + yy * yy) / (radio * K) ** 2
        self.suma(int(round(cx * K)) - r, int(round(cy * K)) - r, np.exp(-d2 * 1.6), color, cuanto)

    def imagen(self, rnd):
        """La imagen final: reducida a su tamaño, con un grano mínimo para que los degradados no hagan bandas."""
        c = np.clip(self.c, 0.0, 1.0).reshape(ALTO, K, ANCHO, K, 3).mean(axis=(1, 3))
        c = c * 255.0 + (rnd.rand(ALTO, ANCHO, 1) - 0.5) * 1.2
        return Image.fromarray(np.clip(np.round(c), 0, 255).astype(np.uint8), "RGB")


# ---------------------------------------------------------------------------------------------------------------
# Piezas del paisaje
def cielo(l, paradas):
    """Degradado de arriba abajo: paradas = [(y en píxeles, color), ...]."""
    ys = np.array([p[0] for p in paradas], np.float32) * K
    yy = np.arange(H, dtype=np.float32)
    for i in range(3):
        l.c[..., i] = np.interp(yy, ys, [p[1][i] for p in paradas])[:, None]


def estrellas(l, rnd, cuantas, hasta_y, fuerza=1.0):
    for _ in range(cuantas):
        x, y = rnd.rand() * ANCHO, (rnd.rand() ** 1.5) * hasta_y
        brillo = (0.15 + 0.85 * rnd.rand() ** 3.0) * fuerza
        tinte = np.array([0.80 + 0.2 * rnd.rand(), 0.86 + 0.14 * rnd.rand(), 1.0], np.float32)
        l.luz(x, y, 0.45 + 0.75 * brillo, tinte, brillo * 0.95)
        if brillo > 0.72 * fuerza:  # las más brillantes, con un destello en cruz
            largo = 5.0 + 6.0 * rnd.rand()
            for dx, dy in ((1, 0), (0, 1)):
                for t in np.linspace(-1.0, 1.0, 25):
                    l.luz(x + dx * t * largo, y + dy * t * largo, 0.5, tinte, 0.10 * brillo * (1.0 - abs(t)))


def sierra(l, rnd, y_base, altura, celda, arriba, abajo, nieve=None, luz_desde=1.0):
    """Una fila de montes: su silueta sale de ruido suave. Con «nieve», las cumbres y las laderas que miran a la luz."""
    picos = 1.0 - np.abs(2.0 * ruido1d(rnd, W, celda * 0.62 * K, 3) - 1.0)  # ruido «doblado»: hace cumbres en punta
    perfil = (y_base - altura * (0.55 * ruido1d(rnd, W, celda * K, 4) + 0.45 * picos ** 1.25)) * K
    yy = np.arange(H, dtype=np.float32)[:, None]
    d = yy - perfil[None, :]
    m = np.clip(d / 1.5 + 0.5, 0.0, 1.0)
    t = np.clip(d / (altura * K * 1.3), 0.0, 1.0)[..., None]
    col = arriba * (1.0 - t) + abajo * t
    if nieve is not None:
        pendiente = np.gradient(_caja(_caja(perfil, 24 * K, 0), 24 * K, 0))  # >0: la ladera baja hacia la derecha
        mira = suave(-0.20, 0.30, -pendiente * luz_desde)[None, :]
        grueso = altura * K * (0.22 + 0.38 * ruido1d(rnd, W, 120 * K, 2))[None, :] * (0.55 + 0.9 * nubes(rnd, W, H, 34 * K, 3))
        manto = suave(1.0, 0.25, d / grueso) * (0.50 + 0.50 * mira)
        col = col * (1.0 - manto[..., None]) + nieve * manto[..., None]
    l.c = l.c * (1.0 - m[..., None]) + col * m[..., None]
    return perfil / K


def ladera(l, rnd, perfil_fn, cresta, fondo, caida, luz=None, textura=0.035):
    """Una loma de nieve: desde su línea de arriba hasta el borde de abajo, más clara en la cresta."""
    perfil = np.array([perfil_fn(x / K) for x in range(W)], np.float32) * K
    yy = np.arange(H, dtype=np.float32)[:, None]
    d = yy - perfil[None, :]
    m = np.clip(d / 1.5 + 0.5, 0.0, 1.0)
    t = suave(0.0, 1.0, d / (caida * K))[..., None]
    col = cresta * (1.0 - t) + fondo * t
    if textura > 0:  # ondas suaves en la nieve
        col = col * (1.0 + (nubes(rnd, W, H, 90 * K, 3)[..., None] - 0.5) * 2.0 * textura * 3.0)
    if luz is not None:  # un filo de luz en la cresta
        col = col + luz * np.exp(-np.clip(d, 0, None) / (2.2 * K))[..., None]
    l.c = l.c * (1.0 - m[..., None]) + col * m[..., None]
    return perfil / K


def abeto(rnd, alto, ancho, pisos, nieve=0.5):
    """Un abeto nevado, de alto x ancho píxeles finales. Devuelve (está, verde de 0 a 1, nieve de 0 a 1), ya al tamaño del
    lienzo. Se hace piso a piso, de abajo arriba: cada piso tapa el arranque del de debajo, y lleva nieve en lo alto."""
    s = K * 2  # se dibuja al doble y se reduce
    margen = 4
    w, h = int(ancho) + 2 * margen, int(alto) + 2 * margen
    cx, copa = w / 2.0, alto * 0.995  # (el tronco queda tapado por las ramas de abajo y por la nieve del pie)
    esta = np.zeros((h * K, w * K), np.float32)
    tono = np.zeros((h * K, w * K), np.float32)
    manto = np.zeros((h * K, w * K), np.float32)
    xx = np.arange(w * K)[None, :]
    yy = np.arange(h * K)[:, None]

    tronco = Image.new("L", (w * s, h * s), 0)
    ImageDraw.Draw(tronco).rectangle([(cx - ancho * 0.03) * s, (margen + copa - 2) * s, (cx + ancho * 0.03) * s, (margen + alto) * s], fill=255)
    tm = np.asarray(tronco.resize((w * K, h * K), Image.BOX), np.float32) / 255.0
    esta = np.maximum(esta, tm)
    tono = np.where(tm > 0, 0.12, tono)

    for i in range(pisos - 1, -1, -1):  # de abajo arriba
        f0, f1 = i / pisos, (i + 1) / pisos
        y0 = margen + copa * (f0 ** 1.08) * 0.82
        y1 = margen + copa * (0.16 + 0.84 * f1)
        semi = ancho / 2.0 * (0.12 + 0.88 * f1 ** 0.92) * (0.93 + 0.12 * rnd.rand())
        dx = (rnd.rand() - 0.5) * ancho * 0.03
        alt = y1 - y0
        dientes = max(3, int(round(semi * 2.0 / (ancho * 0.10 + 5.0))))
        pts = [(cx + dx, y0), (cx + dx + semi * 0.50, y0 + alt * 0.60), (cx + dx + semi, y1 + alt * 0.06)]
        for j in range(1, 2 * dientes):
            t = j / (2.0 * dientes)
            if j % 2 == 1:
                pts.append((cx + dx + semi * (1.0 - 2.0 * t), y1 - alt * 0.15 * (0.6 + 0.8 * rnd.rand())))
            else:
                pts.append((cx + dx + semi * (1.0 - 2.0 * t), y1 + alt * 0.05 * rnd.rand()))
        pts += [(cx + dx - semi, y1 + alt * 0.06), (cx + dx - semi * 0.50, y0 + alt * 0.60)]
        im = Image.new("L", (w * s, h * s), 0)
        ImageDraw.Draw(im).polygon([(x * s, y * s) for x, y in pts], fill=255)
        piso = np.asarray(im.resize((w * K, h * K), Image.BOX), np.float32) / 255.0
        # El verde: oscuro arriba (a la sombra del piso de encima), más claro hacia las puntas
        grad = np.clip((yy / K - y0) / max(1.0, alt), 0.0, 1.0)
        esta = np.maximum(esta, piso)
        tono = tono * (1.0 - piso) + (0.30 + 0.70 * grad) * piso
        manto = manto * (1.0 - piso)
        if nieve > 0:
            # La nieve: en cada columna, la parte de arriba del piso (más o menos según el sitio); debajo asoma el verde
            dentro = piso > 0.5
            techo = np.argmax(dentro, axis=0).astype(np.float32)
            suelo = (h * K - 1 - np.argmax(dentro[::-1], axis=0)).astype(np.float32)
            cuanto = nieve * (0.70 + 0.60 * ruido1d(rnd, w * K, max(3.0, ancho * 0.13) * K, 2))
            frac = (yy - techo[None, :]) / np.maximum(1.0, suelo - techo)[None, :]
            manto = np.maximum(manto, piso * (1.0 - suave(-0.05, 0.05, frac - cuanto[None, :])))
    return esta, tono, manto


def pon_abeto(l, rnd, x, y_pie, alto, ancho=None, pisos=None, verde_oscuro="#0a1c22", verde_claro="#1d4540", nieve_luz="#eef4ff",
              nieve_sombra="#8ea3cf", luz_desde=1.0, lejos=0.0, bruma=None, nieve=0.5, monton=False):
    """Pone un abeto con el pie en (x, y_pie). «lejos» de 0 a 1 lo va fundiendo con el color de la bruma."""
    ancho = ancho or alto * (0.40 + 0.08 * rnd.rand())
    pisos = pisos or max(4, min(11, int(alto / 26) + 3))
    esta, tono, manto = abeto(rnd, alto, ancho, pisos, nieve)
    h, w = esta.shape
    a, b = rgb(verde_oscuro), rgb(verde_claro)
    lado = np.clip((np.arange(w, dtype=np.float32)[None, :] / w - 0.5) * 2.0 * luz_desde, -1.0, 1.0)  # de -1 (sombra) a 1 (luz)
    col = (a[None, None, :] * (1.0 - tono[..., None]) + b[None, None, :] * tono[..., None]) * (0.86 + 0.22 * lado[..., None])
    n = rgb(nieve_sombra)[None, None, :] * (0.5 - 0.5 * lado[..., None]) + rgb(nieve_luz)[None, None, :] * (0.5 + 0.5 * lado[..., None])
    col = col * (1.0 - manto[..., None]) + n * manto[..., None]
    if lejos > 0 and bruma is not None:
        col = col * (1.0 - lejos) + bruma[None, None, :] * lejos
    x0, y0 = int(round(x * K - w / 2.0)), int(round(y_pie * K - h + 4 * K))
    suelo = None
    if monton:  # el color de la nieve junto al pie, antes de poner el árbol
        px, py = int(np.clip(x * K, 0, W - 1)), int(np.clip((y_pie + 3) * K, 0, H - 1))
        suelo = l.c[py, px].copy()
    l.pinta(x0, y0, esta, col)
    if suelo is not None:  # un montoncito de nieve que tapa el pie
        c = Capa(x - ancho * 0.45, y_pie - ancho * 0.10, ancho * 0.9, ancho * 0.24, fino=1)
        c.pol(elipse(x, y_pie + ancho * 0.035, ancho * 0.26, ancho * 0.05))
        l.capa(c, suelo * 1.04, 1.0, desenfoque=max(1.0, ancho * 0.02))
    return x0, y0, esta


def sombra_en_nieve(l, x, y, largo, ancho, hacia=-1.0, color="#1b2a66", alfa=0.30):
    """La sombra alargada de un árbol sobre la nieve, hacia el lado contrario a la luz."""
    c = Capa(x - largo - ancho, y - ancho, 2 * (largo + ancho), ancho * 2 + largo, fino=1)
    fx, fy = x + hacia * largo * 0.62, y + largo * 0.50
    c.pol([(x - ancho * 0.42, y), (x + ancho * 0.42, y + 2), (fx + ancho * 0.10, fy + ancho * 0.06), (fx - ancho * 0.10, fy - ancho * 0.06)])
    l.capa(c, rgb(color), alfa, desenfoque=max(3.0, ancho * 0.16))


def guirnalda(l, rnd, x0, y0, esta, filas, colores, separa=9.0, fuerza=1.0, radio=1.5):
    """Luces en un abeto ya puesto: hileras que cuelgan de lado a lado, un poco más bajas en el centro."""
    h, w = esta.shape
    hay = np.where(esta.max(axis=1) > 0.5)[0]
    if len(hay) == 0:
        return
    arriba, abajo = hay[0], hay[-1]
    for f in range(filas):
        t = (f + 0.75) / (filas + 0.35)
        fila = int(arriba + (abajo - arriba) * (0.10 + 0.84 * t))
        dentro = np.where(esta[min(h - 1, fila)] > 0.5)[0]
        if len(dentro) < 6:
            continue
        izq, der = dentro[0] + 2 * K, dentro[-1] - 2 * K
        caida = (der - izq) * 0.10
        sube = (der - izq) * 0.16 * (1 if f % 2 == 0 else -1)  # cada hilera, inclinada hacia un lado
        n = max(2, int((der - izq) / (separa * K)))
        for j in range(n + 1):
            u = j / n
            px = izq + (der - izq) * u + (rnd.rand() - 0.5) * 2.0 * K
            py = fila + caida * math.sin(math.pi * u) + sube * (u - 0.5) + (rnd.rand() - 0.5) * 2.5 * K
            iy, ix = int(np.clip(py, 0, h - 1)), int(np.clip(px, 0, w - 1))
            if esta[iy, ix] < 0.5:
                continue
            col = rgb(colores[rnd.randint(len(colores))])
            brillo = fuerza * (0.75 + 0.5 * rnd.rand())
            l.luz((x0 + px) / K, (y0 + py) / K, radio * 3.2, col, 0.16 * brillo)  # el halo
            l.luz((x0 + px) / K, (y0 + py) / K, radio, col * 0.6 + 0.4, 0.95 * brillo)  # la bombilla


def estrella_punta(l, x, y, r, color="#ffe9a8"):
    c = Capa(x - r - 2, y - r - 2, 2 * r + 4, 2 * r + 4)
    pts = []
    for i in range(10):
        a = -math.pi / 2 + i * math.pi / 5
        rr = r if i % 2 == 0 else r * 0.42
        pts.append((x + rr * math.cos(a), y + rr * math.sin(a)))
    c.pol(pts)
    l.luz(x, y, r * 2.6, rgb(color), 0.45)
    l.capa(c, rgb(color) * 0.5 + 0.5)


def nevada(l, rnd, cuantos, fuerza=1.0):
    """Copos cayendo: muchos pequeños y nítidos, y unos pocos grandes y borrosos, más cerca."""
    for _ in range(cuantos):
        x, y = rnd.rand() * ANCHO, rnd.rand() * ALTO
        r = 0.55 + 1.25 * rnd.rand() ** 2.2
        l.luz(x, y, r, np.array([0.93, 0.96, 1.0], np.float32), (0.35 + 0.5 * rnd.rand()) * fuerza)
    for _ in range(cuantos // 14):
        x, y = rnd.rand() * ANCHO, rnd.rand() * ALTO
        l.luz(x, y, 3.5 + 4.5 * rnd.rand(), np.array([0.90, 0.94, 1.0], np.float32), (0.07 + 0.08 * rnd.rand()) * fuerza)


def vineta(l, cuanto=0.30):
    yy, xx = np.mgrid[0:H, 0:W].astype(np.float32)
    r2 = ((xx - W / 2) / (W / 2)) ** 2 + ((yy - H / 2) / (H / 2)) ** 2
    l.c *= (1.0 - cuanto * np.clip(r2 - 0.25, 0.0, None) / 1.75)[..., None]


# ---------------------------------------------------------------------------------------------------------------
# El trineo con sus renos, en silueta. Las medidas, en «largos de reno»; mirando a la derecha.
def reno():
    f = [("pol", elipse(0.0, 0.0, 0.44, 0.165, -4.0)),                                              # cuerpo
         ("pol", [(0.24, -0.12), (0.40, -0.16), (0.62, -0.42), (0.52, -0.50), (0.28, -0.22)]),       # cuello
         ("pol", elipse(0.63, -0.47, 0.145, 0.075, 20.0)),                                           # cabeza
         ("pol", [(0.50, -0.52), (0.43, -0.65), (0.56, -0.57)]),                                     # oreja
         ("lin", [(0.54, -0.55), (0.45, -0.76), (0.33, -0.92)], 0.034),                              # cuerna
         ("lin", [(0.47, -0.73), (0.58, -0.88)], 0.028), ("lin", [(0.39, -0.84), (0.49, -1.00)], 0.028),
         ("lin", [(0.51, -0.63), (0.65, -0.74)], 0.028),
         ("lin", [(0.30, 0.08), (0.52, 0.30), (0.71, 0.25)], 0.055), ("lin", [(0.24, 0.10), (0.41, 0.38), (0.58, 0.41)], 0.050),   # manos
         ("lin", [(-0.30, 0.06), (-0.55, 0.26), (-0.75, 0.19)], 0.060), ("lin", [(-0.26, 0.10), (-0.46, 0.36), (-0.67, 0.37)], 0.055),  # patas
         ("pol", [(-0.40, -0.10), (-0.53, -0.21), (-0.46, -0.02)])]                                   # cola
    return f


def trineo():
    return [("pol", [(-0.80, -0.42), (-0.70, -0.47), (-0.62, -0.38), (-0.56, -0.12), (0.18, -0.12), (0.40, -0.20), (0.52, -0.40),
                     (0.60, -0.51), (0.69, -0.47), (0.63, -0.20), (0.50, 0.10), (0.40, 0.20), (-0.55, 0.20), (-0.70, 0.08), (-0.76, -0.15)]),
            ("lin", [(-0.86, 0.40), (0.55, 0.40), (0.72, 0.32), (0.82, 0.16), (0.80, 0.02), (0.70, -0.03)], 0.045),   # patín, con la punta rizada
            ("lin", [(-0.45, 0.20), (-0.50, 0.40)], 0.04), ("lin", [(0.25, 0.20), (0.30, 0.40)], 0.04),
            ("pol", elipse(-0.50, -0.40, 0.20, 0.23)),                                                 # el saco
            ("pol", elipse(-0.12, -0.34, 0.17, 0.25, 8.0)), ("pol", elipse(-0.06, -0.65, 0.10, 0.10)),  # quien lo lleva
            ("pol", [(-0.16, -0.71), (0.03, -0.74), (-0.10, -0.86), (-0.30, -0.81)]), ("pol", elipse(-0.32, -0.80, 0.05, 0.05)),  # gorro y borla
            ("lin", [(0.00, -0.40), (0.30, -0.34)], 0.05)]                                             # el brazo, con las riendas


def trineo_volando(l, cx, cy, largo, giro, color):
    """El trineo y tres renos en fila, subiendo. (cx, cy): el centro del grupo; «largo»: lo que mide un reno, en píxeles."""
    piezas = [(trineo(), 0.0, 0.0)]
    sitios = [(1.70, -0.06), (2.78, -0.12), (3.86, -0.06)]
    for x, y in sitios:
        piezas.append((reno(), x, y))
    riendas = [("lin", [(0.30, -0.34), (x - 0.15, y - 0.13)], 0.018) for x, y in sitios]
    piezas.append((riendas, 0.0, 0.0))
    medio = 1.9  # el centro del grupo, en largos de reno
    c = Capa(cx - largo * 3.2, cy - largo * 2.2, largo * 6.4, largo * 4.4, fino=3)
    for formas, ox, oy in piezas:
        for f in formas:
            pts = mueve([(x + ox - medio, y + oy) for x, y in f[1]], cx, cy, largo, giro)
            if f[0] == "pol":
                c.pol(pts)
            else:
                c.lin(pts, f[2] * largo)
    l.capa(c, color)


# ---------------------------------------------------------------------------------------------------------------
def cabana(l, rnd, bx, by, ancho=150.0):
    """Una cabaña de troncos vista de frente, con el tejado nevado, luz en las ventanas, chimenea con humo y luces en el alero.
    (bx, by): el centro de su base."""
    u = ancho / 150.0
    pared, tejado = 56.0 * u, 58.0 * u
    x1, x2, yt = bx - ancho / 2, bx + ancho / 2, by - pared
    madera, madera_osc = rgb("#4b2d20"), rgb("#2c1a15")

    # El humo, detrás de todo: bolas cada vez más grandes y más tenues, que se van hacia la izquierda
    hx, hy = bx + 38 * u, yt - tejado * 0.62 - 22 * u
    for i in range(16):
        t = i / 15.0
        l.luz(hx - 70 * u * t ** 1.5 + (rnd.rand() - 0.5) * 8 * u, hy - 120 * u * t, (5 + 22 * t) * u, np.array([0.55, 0.62, 0.85], np.float32), 0.085 * (1.0 - t * 0.75))

    # La chimenea
    c = Capa(bx, yt - tejado - 40 * u, 80 * u, tejado + 40 * u)
    c.pol([(bx + 30 * u, yt - tejado * 0.62 - 20 * u), (bx + 47 * u, yt - tejado * 0.62 - 20 * u), (bx + 47 * u, yt - tejado * 0.2), (bx + 30 * u, yt - tejado * 0.2)])
    l.capa(c, rgb("#3b2623"))
    c = Capa(bx, yt - tejado - 40 * u, 80 * u, tejado + 40 * u)
    c.pol(elipse(bx + 38.5 * u, yt - tejado * 0.62 - 21 * u, 12 * u, 5 * u))
    l.capa(c, rgb("#e6eefc"))

    # Las paredes: el rectángulo y el triángulo del hastial, con las rayas de los troncos
    c = Capa(x1 - 4, yt - tejado - 4, ancho + 8, pared + tejado + 8)
    c.pol([(x1, by), (x1, yt), (bx, yt - tejado), (x2, yt), (x2, by)])
    m = c.mascara()
    yy = (np.arange(m.shape[0], dtype=np.float32) / K + c.y0)[:, None]
    raya = 0.5 + 0.5 * np.cos((yy - by) / (8.0 * u) * 2.0 * math.pi)  # 1 en el lomo del tronco, 0 en la junta
    col = madera_osc[None, None, :] * (1.0 - raya[..., None]) + madera[None, None, :] * raya[..., None]
    col = col * np.ones((m.shape[0], m.shape[1], 1), np.float32)
    l.pinta(c.x0 * K, c.y0 * K, m, col)

    # Puerta y ventanas encendidas
    calido, claro = rgb("#ffb14a"), rgb("#fff0b8")

    def hueco(pts, color, travesanos=None):
        cc = Capa(x1 - 4, yt - tejado - 4, ancho + 8, pared + tejado + 8)
        cc.pol(pts)
        l.capa(cc, color)
        if travesanos:
            cc = Capa(x1 - 4, yt - tejado - 4, ancho + 8, pared + tejado + 8)
            for a, b in travesanos:
                cc.lin([a, b], 1.6 * u)
            l.capa(cc, madera_osc)

    def ventana(cx, cy, w, h):
        hueco([(cx - w / 2 - 2 * u, cy - h / 2 - 2 * u), (cx + w / 2 + 2 * u, cy - h / 2 - 2 * u), (cx + w / 2 + 2 * u, cy + h / 2 + 2 * u), (cx - w / 2 - 2 * u, cy + h / 2 + 2 * u)], madera_osc)
        hueco([(cx - w / 2, cy - h / 2), (cx + w / 2, cy - h / 2), (cx + w / 2, cy + h / 2), (cx - w / 2, cy + h / 2)], calido * 0.55 + claro * 0.45,
              [((cx, cy - h / 2), (cx, cy + h / 2)), ((cx - w / 2, cy), (cx + w / 2, cy))])
        l.luz(cx, cy, 15 * u, calido, 0.50)
        l.luz(cx, cy, 42 * u, calido, 0.16)

    ventana(bx - 42 * u, by - pared * 0.56, 26 * u, 24 * u)
    ventana(bx + 42 * u, by - pared * 0.56, 26 * u, 24 * u)
    hueco([(bx - 12 * u, by), (bx - 12 * u, by - 40 * u), (bx + 12 * u, by - 40 * u), (bx + 12 * u, by)], rgb("#24130f"))
    hueco(elipse(bx, yt - tejado * 0.42, 8 * u, 8 * u), calido * 0.5 + claro * 0.5, [((bx, yt - tejado * 0.42 - 8 * u), (bx, yt - tejado * 0.42 + 8 * u)), ((bx - 8 * u, yt - tejado * 0.42), (bx + 8 * u, yt - tejado * 0.42))])
    l.luz(bx, yt - tejado * 0.42, 9 * u, calido, 0.4)
    l.luz(bx + 8 * u, by - 22 * u, 1.6 * u, claro, 0.9)  # el pomo, que brilla

    # La nieve del tejado: dos losas gruesas en V invertida, que vuelan por los lados
    vuelo, grosor = 16.0 * u, 13.0 * u
    c = Capa(x1 - vuelo - 8, yt - tejado - grosor - 10, ancho + 2 * vuelo + 16, tejado + grosor * 2 + 30)
    cima = (bx, yt - tejado - grosor * 0.9)
    for lado in (-1, 1):
        alero = (bx + lado * (ancho / 2 + vuelo), yt + 7 * u)
        c.pol([cima, alero, (alero[0] - lado * 3 * u, alero[1] + grosor * 0.95), (bx, yt - tejado + grosor * 0.35)])
        c.pol(elipse(alero[0] - lado * 2 * u, alero[1] + grosor * 0.45, grosor * 0.55, grosor * 0.55))  # el canto, redondeado
    m = desenfoca(c.mascara(), 0.8 * K)
    yy = (np.arange(m.shape[0], dtype=np.float32) / K + c.y0)[:, None]
    xx = (np.arange(m.shape[1], dtype=np.float32) / K + c.x0)[None, :]
    linea = yt - tejado + np.abs(xx - bx) / (ancho / 2 + vuelo) * (tejado + 7 * u)  # por dónde va el lomo de la nieve
    hondo = np.clip((yy - linea + grosor * 0.9) / (grosor * 1.8), 0.0, 1.0)
    col = rgb("#f2f6ff")[None, None, :] * (1.0 - hondo[..., None]) + rgb("#90a4d4")[None, None, :] * hondo[..., None]
    l.pinta(c.x0 * K, c.y0 * K, m, col)

    # Luces de colores colgadas del alero
    colores = ["#ff5a4a", "#ffd25a", "#5ad1ff", "#7dff8a", "#ff8ad1"]
    for lado in (-1, 1):
        for i in range(9):
            t = (i + 0.5) / 9.0
            px = bx + lado * (ancho / 2 + vuelo - 4 * u) * t
            py = yt - tejado + grosor * 0.55 + t * (tejado + 7 * u) + 3.5 * u * math.sin(math.pi * ((t * 9) % 1.0))
            col = rgb(colores[(i + (0 if lado < 0 else 2)) % len(colores)])
            l.luz(px, py + 2 * u, 5.5 * u, col, 0.22)
            l.luz(px, py + 2 * u, 1.5 * u, col * 0.5 + 0.5, 0.95)


def muneco(l, x, y, u=1.0):
    """Un muñeco de nieve con sombrero, bufanda y nariz de zanahoria. (x, y): donde se apoya."""
    bolas = [(y - 12 * u, 13.5 * u), (y - 31 * u, 10 * u), (y - 46 * u, 7 * u)]  # (centro, radio), de abajo arriba
    c = Capa(x - 40 * u, y - 75 * u, 80 * u, 85 * u)
    c.lin([(x - 8 * u, y - 33 * u), (x - 21 * u, y - 42 * u), (x - 25 * u, y - 49 * u)], 1.5 * u)  # brazos de palo
    c.lin([(x - 21 * u, y - 42 * u), (x - 27 * u, y - 41 * u)], 1.3 * u)
    c.lin([(x + 8 * u, y - 33 * u), (x + 21 * u, y - 40 * u), (x + 24 * u, y - 48 * u)], 1.5 * u)
    c.lin([(x + 21 * u, y - 40 * u), (x + 28 * u, y - 40 * u)], 1.3 * u)
    l.capa(c, rgb("#2a1a16"))
    for cy, r in bolas:
        c = Capa(x - 40 * u, y - 75 * u, 80 * u, 85 * u)
        c.pol(elipse(x, cy, r, r))
        m = c.mascara()
        yy = (np.arange(m.shape[0], dtype=np.float32) / K + c.y0)[:, None]
        xx = (np.arange(m.shape[1], dtype=np.float32) / K + c.x0)[None, :]
        luz = np.clip(0.55 + 0.45 * ((xx - x) * 0.55 - (yy - cy) * 0.80) / r, 0.0, 1.0)[..., None]  # la luz le da desde arriba a la derecha
        l.pinta(c.x0 * K, c.y0 * K, m, rgb("#8a9fd6")[None, None, :] * (1.0 - luz) + rgb("#f4f8ff")[None, None, :] * luz)
    c = Capa(x - 40 * u, y - 75 * u, 80 * u, 85 * u)  # la bufanda
    c.pol([(x - 7.5 * u, y - 41.5 * u), (x + 7.5 * u, y - 41.5 * u), (x + 8.5 * u, y - 37.5 * u), (x - 8.5 * u, y - 37.5 * u)])
    c.pol([(x + 3 * u, y - 38.5 * u), (x + 7.5 * u, y - 38.5 * u), (x + 9 * u, y - 27 * u), (x + 4.5 * u, y - 27 * u)])
    l.capa(c, rgb("#c5303a"))
    c = Capa(x - 40 * u, y - 75 * u, 80 * u, 85 * u)  # el sombrero
    c.pol([(x - 9 * u, y - 51 * u), (x + 9 * u, y - 52 * u), (x + 9 * u, y - 50 * u), (x - 9 * u, y - 49 * u)])
    c.pol([(x - 5.5 * u, y - 51 * u), (x - 5 * u, y - 62 * u), (x + 6 * u, y - 63 * u), (x + 5.5 * u, y - 51 * u)])
    l.capa(c, rgb("#161a30"))
    c = Capa(x - 40 * u, y - 75 * u, 80 * u, 85 * u)  # ojos y botones
    for px, py in ((x - 2.6 * u, y - 48 * u), (x + 2.6 * u, y - 48 * u), (x, y - 34 * u), (x, y - 29 * u), (x, y - 24 * u)):
        c.pol(elipse(px, py, 1.1 * u, 1.1 * u, n=12))
    l.capa(c, rgb("#161a30"))
    c = Capa(x - 40 * u, y - 75 * u, 80 * u, 85 * u)  # la zanahoria
    c.pol([(x, y - 46.5 * u), (x + 8.5 * u, y - 45 * u), (x, y - 44 * u)])
    l.capa(c, rgb("#ff8a2a"))


def aurora(l, rnd, base_fn, alto, fuerza, abajo, arriba, rayos=10.0, ancha=140.0, inclina=0.12):
    """Una cortina de aurora: el borde de abajo, nítido, sigue la curva base_fn(x); hacia arriba se apaga despacio y
    cambia de color; a lo ancho va a rayas, unas finas y otras anchas."""
    f = 2
    w, h = W // f, H // f
    x = np.arange(w, dtype=np.float32)
    base = np.array([base_fn(v * f / K) for v in x], np.float32) * K / f
    yy = np.arange(h, dtype=np.float32)[:, None]
    dy = base[None, :] - yy  # > 0 por encima del borde
    largo = alto * K / f
    perfil = np.where(dy >= 0, np.exp(-np.clip(dy, 0, None) / largo), np.exp(np.clip(dy, None, 0) / (largo * 0.20)))
    fino = ruido1d(rnd, w * 3, rayos * K / f, 3)
    gordo = ruido1d(rnd, w * 3, ancha * K / f, 2)
    idx = np.clip((x[None, :] + w + dy * inclina).astype(np.int32), 0, w * 3 - 1)
    luz = perfil * (0.30 + 0.70 * fino[idx]) * (0.05 + 0.95 * suave(0.30, 0.85, gordo[idx])) * fuerza
    t = np.clip(dy / (largo * 2.0), 0.0, 1.0)[..., None]
    capa = (abajo[None, None, :] * (1.0 - t) + arriba[None, None, :] * t) * luz[..., None]
    capa = desenfoca(capa, 1.6)
    grande = np.stack([np.asarray(Image.fromarray(np.ascontiguousarray(capa[..., i]), "F").resize((W, H), Image.BILINEAR)) for i in range(3)], axis=-1)
    l.c += grande + desenfoca_mucho(grande, 26.0 * K, 8) * 0.55
    return luz


# ---------------------------------------------------------------------------------------------------------------
def noche_de_navidad():
    rnd = np.random.RandomState(2412)
    l = Lienzo()
    cielo(l, [(0, rgb("#060a22")), (250, rgb("#0d1848")), (430, rgb("#25397a")), (470, rgb("#32488a")), (720, rgb("#32488a"))])
    estrellas(l, rnd, 700, 440)

    # La luna llena, con su halo y unas nubes finas
    lx, ly, lr = 905.0, 158.0, 80.0
    yy, xx = np.mgrid[0:H, 0:W].astype(np.float32)
    d = np.hypot(xx - lx * K, yy - ly * K) / (lr * K)
    halo = 0.30 * np.exp(-np.clip(d - 1.0, 0, None) / 1.6) + 0.26 * np.exp(-(np.clip(d - 1.0, 0, None) / 0.55) ** 2)
    l.c += halo[..., None] * np.array([0.62, 0.74, 1.0], np.float32)
    velo = nubes(rnd, W // 6, H, 70 * K, 4)
    velo = np.asarray(Image.fromarray(velo, "F").resize((W, H), Image.BILINEAR))
    velo = suave(0.50, 0.78, velo) * np.exp(-((yy - (ly + 40) * K) / (150.0 * K)) ** 2)
    l.c += velo[..., None] * np.array([0.20, 0.25, 0.42], np.float32) * (0.35 + 0.65 * np.exp(-(d / 3.5) ** 2))[..., None]
    disco = np.clip((1.0 - d) * lr * K / 1.5 + 0.5, 0.0, 1.0)
    mares = suave(0.50, 0.66, nubes(rnd, W, H, 46 * K, 4))
    cara = rgb("#fff7df")[None, None, :] * (1.0 - 0.30 * mares[..., None]) + rgb("#b9bccb")[None, None, :] * (0.30 * mares[..., None])
    cara = cara * (0.90 + 0.10 * np.clip(1.0 - d * d, 0, 1))[..., None]
    l.c = l.c * (1.0 - disco[..., None]) + cara * disco[..., None]

    trineo_volando(l, lx - 30, ly + 6, 47.0, -13.0, rgb("#0a0f26"))

    # Montes, de lejos a cerca
    sierra(l, rnd, 430, 118, 210, rgb("#22346e"), rgb("#1a2a5e"), nieve=rgb("#8ea6e0"), luz_desde=1.0)
    sierra(l, rnd, 462, 70, 150, rgb("#18275a"), rgb("#14204c"), nieve=rgb("#6f88cc"), luz_desde=1.0)
    bruma = rgb("#1c2c62")

    # Una franja de bosque lejano, y la primera loma
    lejos = lambda x: 486 + 14 * math.sin(x / 210.0 + 0.6) + 8 * math.sin(x / 73.0)
    for i in range(150):
        x = rnd.rand() * ANCHO
        pon_abeto(l, rnd, x, lejos(x) + 6, 20 + 26 * rnd.rand(), pisos=4, lejos=0.62, bruma=bruma, nieve=0.5)
    ladera(l, rnd, lejos, rgb("#7f96d2"), rgb("#3a4f94"), 120, luz=rgb("#9fb6ee") * 0.5)

    # La loma de la cabaña
    media = lambda x: 560 + 26 * math.sin(x / 260.0 + 2.2) + 10 * math.sin(x / 97.0 + 1.0) - 34 * math.exp(-((x - 380) / 260.0) ** 2)
    ladera(l, rnd, media, rgb("#a9bdf0"), rgb("#4a60a8"), 150, luz=rgb("#dfe9ff") * 0.45)

    # Árboles detrás y a los lados de la cabaña, y a la derecha
    sitio = [(150, 250), (215, 190), (92, 170), (540, 150), (600, 205), (662, 120), (1010, 170), (1080, 250), (1150, 200), (1232, 290), (948, 110), (30, 300)]
    for x, alto in sorted(sitio, key=lambda s: media(s[0]) + s[1] * 0.02):
        sombra_en_nieve(l, x, media(x) + 10, alto * 0.55, alto * 0.30, alfa=0.22)
        pon_abeto(l, rnd, x, media(x) + 12, alto, lejos=0.18, bruma=bruma, monton=True)

    bx, by = 385.0, media(385.0) + 16
    cabana(l, rnd, bx, by, 158.0)
    c = Capa(bx - 140, by - 24, 280, 60, fino=1)  # la nieve amontonada al pie de la cabaña
    c.pol(elipse(bx, by + 7, 118, 13))
    l.capa(c, rgb("#9db2ec"), 1.0, desenfoque=2.0)
    # La luz de las ventanas en la nieve de delante
    for dx in (-44, 44):
        for i in range(7):
            l.luz(bx + dx * (1.0 + i * 0.10), by + 6 + i * 7, 16 + i * 5, rgb("#ffb14a"), 0.070 * (1.0 - i / 9.0))

    muneco(l, bx + 110, media(bx + 110) + 33, 1.0)

    # La loma de delante, la más clara
    cerca = lambda x: 632 + 22 * math.sin(x / 300.0 + 0.4) + 9 * math.sin(x / 120.0 + 2.0)
    ladera(l, rnd, cerca, rgb("#e3ebff"), rgb("#6d84c6"), 130, luz=rgb("#ffffff") * 0.35)

    # Dos abetos grandes, cerca, que enmarcan
    for x, alto, ancho in ((1192, 520, 250), (78, 430, 205)):
        sombra_en_nieve(l, x, cerca(x) + 24, alto * 0.50, alto * 0.30, color="#2a3c86", alfa=0.34)
        pon_abeto(l, rnd, x, cerca(x) + 30, alto, ancho, pisos=11, verde_oscuro="#08161d", verde_claro="#1b3f3b", monton=True)

    nevada(l, rnd, 260)
    vineta(l, 0.32)
    return l.imagen(rnd)


def bosque_con_aurora():
    rnd = np.random.RandomState(2512)
    l = Lienzo()
    cielo(l, [(0, rgb("#03060f")), (220, rgb("#06121f")), (430, rgb("#0d2836")), (480, rgb("#12323f")), (720, rgb("#12323f"))])
    estrellas(l, rnd, 520, 450, 0.9)

    verde, turquesa, violeta = rgb("#35f58f"), rgb("#19d9c4"), rgb("#9a4bf0")
    aurora(l, rnd, lambda x: 250 + 70 * math.sin(x / 260.0 + 0.4) + 26 * math.sin(x / 90.0 + 1.3) - 0.05 * x, 120, 0.85, verde, violeta * 0.8, rayos=9.0)
    aurora(l, rnd, lambda x: 180 + 46 * math.sin(x / 330.0 + 2.6) + 18 * math.sin(x / 70.0) + 0.06 * x, 90, 0.50, turquesa, violeta, rayos=12.0, inclina=-0.10)
    aurora(l, rnd, lambda x: 340 + 30 * math.sin(x / 180.0 + 4.0) - 0.03 * x, 70, 0.32, verde, turquesa, rayos=8.0, ancha=200.0)

    # Montes oscuros, con el filo un poco verde
    sierra(l, rnd, 452, 96, 230, rgb("#0d2a33"), rgb("#07151d"), nieve=rgb("#2f6a66"), luz_desde=-1.0)
    sierra(l, rnd, 476, 60, 140, rgb("#08202a"), rgb("#061118"), nieve=rgb("#24534f"), luz_desde=1.0)
    bruma = rgb("#0b2530")

    lejos = lambda x: 500 + 12 * math.sin(x / 190.0 + 1.0) + 6 * math.sin(x / 61.0)
    for i in range(170):
        x = rnd.rand() * ANCHO
        pon_abeto(l, rnd, x, lejos(x) + 6, 22 + 30 * rnd.rand(), pisos=4, verde_oscuro="#041015", verde_claro="#0c2a2c", nieve_luz="#9fd8cc",
                  nieve_sombra="#3f6f78", lejos=0.55, bruma=bruma, nieve=0.5)
    ladera(l, rnd, lejos, rgb("#4f8f92"), rgb("#173a49"), 110, luz=rgb("#7ff0c0") * 0.22)

    estilo = dict(verde_oscuro="#04121a", verde_claro="#123a39", nieve_luz="#cfeee8", nieve_sombra="#557f95")

    # Árboles a media distancia, dejando libre el centro
    media = lambda x: 566 + 20 * math.sin(x / 240.0 + 0.3) + 8 * math.sin(x / 88.0 + 2.0) + 26 * math.exp(-((x - 640) / 300.0) ** 2)
    ladera(l, rnd, media, rgb("#6fb0b0"), rgb("#1d4657"), 140, luz=rgb("#9dffd6") * 0.20)
    sitio = [(250, 170), (318, 130), (196, 215), (388, 105), (905, 120), (968, 185), (1034, 140), (1096, 225), (560, 84), (722, 92), (150, 150)]
    luces = {}
    for x, alto in sorted(sitio, key=lambda s: media(s[0])):
        luces[x] = pon_abeto(l, rnd, x, media(x) + 10, alto, lejos=0.16, bruma=bruma, monton=True, **estilo)

    # Tres con luces: uno pequeño al fondo y dos medianos
    blancas = ["#ffd9a0", "#ffe9c4", "#ffc978"]
    x0, y0, esta = pon_abeto(l, rnd, 640, media(640) + 6, 128, pisos=7, monton=True, **estilo)
    guirnalda(l, rnd, x0, y0, esta, 5, blancas, separa=7.0, radio=1.2)
    estrella_punta(l, 640, media(640) + 6 - 128 + 2, 6.0)

    cerca = lambda x: 640 + 20 * math.sin(x / 280.0 + 1.1) + 8 * math.sin(x / 110.0 + 0.5)
    ladera(l, rnd, cerca, rgb("#a8dcd6"), rgb("#2f6175"), 120, luz=rgb("#c9ffe9") * 0.22)

    for x, alto, ancho, filas in ((452, 300, 150, 8), (838, 352, 172, 9)):
        pie = cerca(x) + 4
        l.luz(x, pie + 10, 120, rgb("#ffb860"), 0.16)  # la luz cálida de sus bombillas en la nieve
        x0, y0, esta = pon_abeto(l, rnd, x, pie + 12, alto, ancho, pisos=10, monton=True, **estilo)
        guirnalda(l, rnd, x0, y0, esta, filas, blancas, separa=9.5, radio=1.9, fuerza=1.15)
        estrella_punta(l, x, pie + 12 - alto + 3, 9.0)

    # Abetos grandes en las esquinas, que enmarcan
    for x, alto, ancho in ((70, 600, 270), (1215, 640, 290), (1075, 380, 175), (232, 340, 160)):
        pon_abeto(l, rnd, x, cerca(x) + 40, alto, ancho, pisos=11, verde_oscuro="#020c12", verde_claro="#0d2e30", nieve_luz="#bfe4e0", nieve_sombra="#456b82", monton=True)

    nevada(l, rnd, 240, 0.9)
    vineta(l, 0.34)
    return l.imagen(rnd)


def main():
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("--ver", help="escribe además una hoja con los dos, a mitad de tamaño")
    ap.add_argument("--solo", choices=["luna", "aurora"], help="hace solo uno de los dos")
    args = ap.parse_args()
    hechos = []
    for nombre, hace in (("luna", noche_de_navidad), ("aurora", bosque_con_aurora)):
        if args.solo and args.solo != nombre:
            continue
        img = hace()
        destino = DESTINO / ("navidad_%s.jpg" % nombre)
        img.save(destino, quality=90, optimize=True)
        print("%-7s %s  %d KB" % (nombre, img.size, destino.stat().st_size // 1024))
        hechos.append(img)
    if args.ver and hechos:
        hoja = Image.new("RGB", (650 * len(hechos) + 10, 380), (40, 40, 40))
        for i, img in enumerate(hechos):
            hoja.paste(img.resize((640, 360), Image.LANCZOS), (10 + 650 * i, 10))
        hoja.save(args.ver)


if __name__ == "__main__":
    main()
