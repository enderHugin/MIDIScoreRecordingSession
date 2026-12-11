# generar.py
# Genera los juegos de iconos (programa, .mid y .session) como SVG en resources/iconos/<id>_<tipo>.svg
# y, con --lienzo <carpeta>, las mesas de trabajo del lienzo de diseño que los muestra.
import math, os, sys, json

FONT_FILES = ['/usr/share/fonts/truetype/liberation/LiberationSans-Bold.ttf', 'C:/Windows/Fonts/arialbd.ttf',
              '/Library/Fonts/Arial Bold.ttf']

def text_paths(inner):
    # Las letras, convertidas en trazos: así el icono no depende de las fuentes que haya
    # (el lector de SVG de JUCE no siempre tiene una a mano)
    import re
    font_file = next((f for f in FONT_FILES if os.path.exists(f)), None)
    if font_file is None:
        return inner
    from fontTools.ttLib import TTFont
    from fontTools.pens.svgPathPen import SVGPathPen
    from fontTools.pens.transformPen import TransformPen
    font = TTFont(font_file)
    glyphs = font.getGlyphSet(); cmap = font.getBestCmap(); upm = font['head'].unitsPerEm
    def repl(m):
        attrs, content = m.group(1), m.group(2)
        a = dict(re.findall(r'([\w-]+)="([^"]*)"', attrs))
        size = float(a.get('font-size', 16)); spacing = float(a.get('letter-spacing', 0))
        scale = size / upm
        names = [cmap[ord(ch)] for ch in content]
        width = sum(glyphs[n].width * scale for n in names) + spacing * (len(names) - 1)
        x = float(a.get('x', 0)); y = float(a.get('y', 0))
        anchor = a.get('text-anchor', 'start')
        if anchor == 'middle': x -= width / 2
        elif anchor == 'end': x -= width
        pen = SVGPathPen(glyphs)
        for n in names:
            glyphs[n].draw(TransformPen(pen, (scale, 0, 0, -scale, x, y)))
            x += glyphs[n].width * scale + spacing
        return f'<path d="{pen.getCommands()}" fill="{a.get("fill", "#000")}"/>'
    return re.sub(r'<text([^>]*)>([^<]*)</text>', repl, inner)

def svg(inner, label, extra=''):
    inner = text_paths(inner)
    return f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 256 256" width="256" height="256" role="img" aria-label="{label}"{extra}>{inner}</svg>'

DOC = 'M60 18 H166 L212 64 V238 H60 Z'
FOLD = 'M166 18 V64 H212'

def staff(x1, x2, y, gap, col, w=3):
    return ''.join(f'<line x1="{x1}" y1="{y+i*gap}" x2="{x2}" y2="{y+i*gap}" stroke="{col}" stroke-width="{w}"/>' for i in range(5))

def head(x, y, rx, ry, col):
    return f'<ellipse cx="{x}" cy="{y}" rx="{rx}" ry="{ry}" transform="rotate(-22 {x} {y})" fill="{col}"/>'

def beamed(x, y, col, s=1.0):
    dx = int(44*s); h = int(70*s); rx = int(15*s); ry = int(11*s); sw = max(3, int(7*s)); dy = int(10*s)
    x1 = x+rx-2; x2 = x+dx+rx-2
    return (head(x, y, rx, ry, col) + head(x+dx, y-dy, rx, ry, col)
            + f'<line x1="{x1}" y1="{y-2}" x2="{x1}" y2="{y-h}" stroke="{col}" stroke-width="{sw}"/>'
            + f'<line x1="{x2}" y1="{y-dy-2}" x2="{x2}" y2="{y-h-dy}" stroke="{col}" stroke-width="{sw}"/>'
            + f'<path d="M{x1-sw/2} {y-h} L{x2+sw/2} {y-h-dy} L{x2+sw/2} {y-h-dy+int(14*s)} L{x1-sw/2} {y-h+int(14*s)} Z" fill="{col}"/>')

def quarter(x, y, col, s=1.0):
    rx = int(15*s); ry = int(11*s); sw = max(3, int(6*s))
    return head(x, y, rx, ry, col) + f'<line x1="{x+rx-2}" y1="{y-2}" x2="{x+rx-2}" y2="{y-int(62*s)}" stroke="{col}" stroke-width="{sw}"/>'

def eighth(x, y, col, s=1.0):
    # una corchea sola: cabeza, plica y bandera
    rx = int(30*s); ry = int(22*s); sw = int(13*s); h = int(130*s)
    sx = x+rx-int(4*s)
    return (head(x, y, rx, ry, col)
            + f'<rect x="{sx-sw/2}" y="{y-h}" width="{sw}" height="{h}" fill="{col}"/>'
            + f'<path d="M{sx+sw/2-1} {y-h} C {sx+40*s} {y-h+30*s}, {sx+62*s} {y-h+52*s}, {sx+38*s} {y-h+96*s} C {sx+46*s} {y-h+62*s}, {sx+28*s} {y-h+50*s}, {sx+sw/2-1} {y-h+40*s} Z" fill="{col}"/>')

def faders(x, y, col, knob, n=3, gap=26, h=54, w=5, kw=18, kh=10):
    out = ''
    for i, k in enumerate([0.35, 0.65, 0.2][:n]):
        cx = x+i*gap
        out += f'<line x1="{cx}" y1="{y}" x2="{cx}" y2="{y+h}" stroke="{col}" stroke-width="{w}" stroke-linecap="round"/>'
        out += f'<rect x="{cx-kw/2}" y="{y+h*k-kh/2}" width="{kw}" height="{kh}" rx="2" fill="{knob}"/>'
    return out

def keys(x, y, w, h, white, black, line, n=7, blacks=(1, 2, 4, 5, 6), lw=3):
    kw = w/n
    out = f'<rect x="{x}" y="{y}" width="{w}" height="{h}" fill="{white}" stroke="{line}" stroke-width="{lw}"/>'
    for i in range(1, n):
        out += f'<line x1="{x+i*kw:.1f}" y1="{y}" x2="{x+i*kw:.1f}" y2="{y+h}" stroke="{line}" stroke-width="{max(2, lw-1)}"/>'
    for i in blacks:
        out += f'<rect x="{x+i*kw-kw*0.3:.1f}" y="{y}" width="{kw*0.6:.1f}" height="{h*0.6:.1f}" fill="{black}"/>'
    return out

def band(text, col, txtcol='#fff', y=196):
    return (f'<rect x="60" y="{y}" width="152" height="34" fill="{col}"/>'
            f'<text x="136" y="{y+24}" text-anchor="middle" font-family="Arial, sans-serif" font-weight="bold" font-size="20" letter-spacing="2" fill="{txtcol}">{text}</text>')

def doc(fill, stroke, inner, foldfill=None, sw=6):
    ff = foldfill or stroke
    return (f'<path d="{DOC}" fill="{fill}" stroke="{stroke}" stroke-width="{sw}" stroke-linejoin="round"/>'
            f'<path d="{FOLD} Z" fill="{ff}" fill-opacity="0.25"/><path d="{FOLD}" fill="none" stroke="{stroke}" stroke-width="{sw}" stroke-linejoin="round"/>' + inner)

# Hoja gruesa para tamaños pequeños: borde ancho, doblez grande y una esquina de color con el tipo
BIGDOC = 'M44 12 H162 L216 66 V244 H44 Z'
BIGFOLD = 'M162 12 V66 H216'
def bigdoc(fill, stroke, inner, corner=None, sw=12):
    out = f'<path d="{BIGDOC}" fill="{fill}" stroke="{stroke}" stroke-width="{sw}" stroke-linejoin="round"/>'
    out += f'<path d="{BIGFOLD} Z" fill="{stroke}"/>'
    out += inner
    if corner:
        out += f'<path d="M44 168 H216 V244 H44 Z" fill="{corner}"/><path d="{BIGDOC}" fill="none" stroke="{stroke}" stroke-width="{sw}" stroke-linejoin="round"/>'
    return out

def din(cx, cy, r, col, sw=7, pin=6):
    out = f'<circle cx="{cx}" cy="{cy}" r="{r}" fill="none" stroke="{col}" stroke-width="{sw}"/>'
    for a in [0.0, math.pi/4, math.pi/2, 3*math.pi/4, math.pi]:
        out += f'<circle cx="{cx+r*0.68*math.cos(a):.1f}" cy="{cy-r*0.68*math.sin(a):.1f}" r="{pin}" fill="{col}"/>'
    out += f'<rect x="{cx-r*0.14:.1f}" y="{cy+r*0.78:.1f}" width="{r*0.28:.1f}" height="{r*0.22:.1f}" fill="{col}"/>'
    return out

def pixels(rows, palette, x0=0, y0=0, cell=16):
    # Un trazo por color, con las filas seguidas unidas: sin rendijas entre píxeles al escalar.
    # Debajo, una capa con todo lo que no es transparente, del primer color (que no se vea el fondo entre colores).
    def path_for(test):
        d = ''
        for j, row in enumerate(rows):
            i = 0
            while i < len(row):
                if test(row[i]):
                    k = i
                    while k < len(row) and test(row[k]): k += 1
                    d += f'M{x0+i*cell} {y0+j*cell}h{(k-i)*cell}v{cell}h{-(k-i)*cell}z'
                    i = k
                else:
                    i += 1
        return d
    out = ''
    keys = list(palette)
    if len(keys) > 1:
        base = 'W' if 'W' in palette else keys[0]
        out += f'<path d="{path_for(lambda ch: ch in palette)}" fill="{palette[base]}"/>'
    for key in keys:
        d = path_for(lambda ch, key=key: ch == key)
        if d and not (len(keys) > 1 and key == ('W' if 'W' in palette else keys[0])):
            out += f'<path d="{d}" fill="{palette[key]}"/>'
    return out

SETS = []

# A · Partitura renovada
SETS.append(dict(id='a', name='Partitura renovada', bg='#F2EFE8', ink='#1D1F22',
    desc='La de ahora, más limpia: papel claro, pentagrama y corcheas; el punto rojo de grabar. Los archivos llevan una franja de color con su tipo.',
    app=('<rect x="16" y="16" width="224" height="224" rx="44" fill="#F6F3EC" stroke="#22252A" stroke-width="7"/>'
         + staff(44, 212, 86, 20, '#22252A', 4) + beamed(86, 148, '#22252A', 1.15) + quarter(176, 126, '#22252A', 1.15)
         + '<circle cx="200" cy="204" r="16" fill="#D63A2F"/>'),
    mid=doc('#FFFFFF', '#22252A', staff(78, 196, 80, 16, '#22252A', 3) + beamed(100, 128, '#22252A', 0.9) + quarter(168, 112, '#22252A', 0.9) + band('MIDI', '#0F7C7A')),
    session=doc('#FFFFFF', '#22252A', staff(78, 196, 70, 14, '#22252A', 3) + quarter(104, 108, '#22252A', 0.8) + quarter(150, 100, '#22252A', 0.8) + faders(100, 132, '#22252A', '#D9902A', 3, 36, 48) + band('SESSION', '#D9902A', '#1B1B1B', 198))))

# B · Consola
SETS.append(dict(id='b', name='Consola', bg='#2A2C30', ink='#F1F2F4',
    desc='Oscuro y sobrio, a juego con el tema Consola: corcheas ámbar sobre carbón. El .mid lleva el conector MIDI de 5 patas; el .session, notas y faders.',
    app=('<rect x="16" y="16" width="224" height="224" rx="52" fill="#1F2124" stroke="#3A3E44" stroke-width="4"/>'
         + beamed(78, 170, '#F5A623', 1.55) + '<circle cx="194" cy="196" r="15" fill="#E5483B"/>'),
    mid=doc('#2A2D31', '#4A4F56', din(136, 112, 46, '#E9ECEF') + band('MIDI', '#F5A623', '#1B1B1B'), '#000'),
    session=doc('#2A2D31', '#4A4F56', beamed(96, 128, '#F5A623', 0.95) + faders(166, 70, '#8A9099', '#E9ECEF', 2, 26, 60) + band('SESSION', '#F5A623', '#1B1B1B'), '#000')))

# C · Retro Windows 3.1
bev = ('<rect x="20" y="20" width="216" height="216" fill="#C0C0C0"/><path d="M20 236 V20 H236" fill="none" stroke="#FFFFFF" stroke-width="8"/>'
       '<path d="M20 236 H236 V20" fill="none" stroke="#5A5A5A" stroke-width="8"/>')
SETS.append(dict(id='c', name='Retro Windows 3.1', bg='#008080', ink='#FFFFFF',
    desc='Un guiño a Midisoft: gris con biseles, barra de título verde azulada y botón rojo de grabar; los archivos, al estilo de los iconos de 1993.',
    app=(bev + '<rect x="44" y="44" width="168" height="26" fill="#008080"/><rect x="44" y="70" width="168" height="126" fill="#FFFFFF" stroke="#000" stroke-width="3"/>'
         + staff(56, 200, 96, 14, '#000', 3) + quarter(92, 140, '#000', 0.85) + beamed(130, 136, '#000', 0.85)
         + '<circle cx="196" cy="214" r="13" fill="#FF0000" stroke="#000" stroke-width="3"/>'),
    mid=doc('#FFFFFF', '#000000', staff(78, 196, 78, 16, '#000', 3) + quarter(104, 128, '#000', 0.9) + beamed(140, 120, '#000', 0.9) + band('MID', '#008080'), '#808080', 5),
    session=doc('#FFFFFF', '#000000', '<rect x="76" y="66" width="120" height="54" fill="#C0C0C0" stroke="#000" stroke-width="3"/>' + faders(98, 72, '#000', '#FFFFFF', 3, 38, 42)
                + staff(78, 196, 134, 10, '#000', 2) + quarter(120, 166, '#000', 0.6) + band('SES', '#808000'), '#808080', 5)))

# D · Teclado y pentagrama
SETS.append(dict(id='d', name='Teclado y pentagrama', bg='#EAF1FB', ink='#14223B',
    desc='Más alegre y reconocible de lejos: medio círculo de teclado bajo el pentagrama. Encaja si se quiere llegar a chavales que empiezan.',
    app=('<circle cx="128" cy="128" r="114" fill="#2563C9"/>'
         + '<clipPath id="kd"><circle cx="128" cy="128" r="108"/></clipPath><g clip-path="url(#kd)">' + keys(14, 148, 228, 100, '#FFFFFF', '#0E1B33', '#0E1B33') + '</g>'
         + staff(58, 198, 62, 14, '#FFFFFF', 3) + beamed(96, 108, '#FFFFFF', 0.85) + quarter(170, 96, '#FFC83D', 0.85)),
    mid=doc('#FFFFFF', '#1D3B70', staff(80, 194, 58, 13, '#1D3B70', 3) + beamed(100, 98, '#2563C9', 0.75) + keys(76, 128, 120, 58, '#FFFFFF', '#1D3B70', '#1D3B70') + band('MIDI', '#2563C9')),
    session=doc('#FFFFFF', '#1D3B70', staff(80, 194, 58, 13, '#1D3B70', 3) + quarter(112, 98, '#1D3B70', 0.75) + '<circle cx="170" cy="86" r="12" fill="#E5483B"/>'
                + keys(76, 128, 120, 58, '#FFFFFF', '#1D3B70', '#1D3B70') + band('SESSION', '#FFC83D', '#1B1B1B'))))

# ---- Pensados para lo pequeño: una sola figura grande, trazos gruesos, sin letras; el tipo de
# archivo se distingue por el color de la esquina de la hoja ----

# E · Corchea
SETS.append(dict(id='e', name='Corchea', bg='#E7F3F2', ink='#0B2F2E', small=True,
    desc='Una sola corchea que llena el cuadro: se reconoce igual a 16 px que a 256. Los archivos, la misma nota en una hoja de borde grueso; el color de abajo dice el tipo (verde, MIDI; ámbar, obra).',
    app='<rect x="8" y="8" width="240" height="240" rx="56" fill="#0F7C7A"/>' + eighth(100, 186, '#FFFFFF', 1.12),
    mid=bigdoc('#FFFFFF', '#0B2F2E', eighth(108, 134, '#0B2F2E', 0.72), '#0F7C7A'),
    session=bigdoc('#FFFFFF', '#0B2F2E', eighth(108, 134, '#0B2F2E', 0.72), '#F0A21A')))

# F · Teclas
SETS.append(dict(id='f', name='Teclas', bg='#F3F0FA', ink='#24163F', small=True,
    desc='Tres teclas blancas y dos negras, grandes: lo más fácil de reconocer a 16 px. Los archivos: las teclas en la hoja, con la esquina de su color.',
    app=('<rect x="8" y="8" width="240" height="240" rx="56" fill="#5B3FA8"/>'
         + keys(40, 44, 176, 168, '#FFFFFF', '#24163F', '#24163F', 3, (1, 2), 8)),
    mid=bigdoc('#FFFFFF', '#24163F', keys(70, 56, 112, 104, '#FFFFFF', '#24163F', '#24163F', 3, (1, 2), 8), '#5B3FA8'),
    session=bigdoc('#FFFFFF', '#24163F', keys(70, 56, 112, 104, '#FFFFFF', '#24163F', '#24163F', 3, (1, 2), 8), '#F0A21A')))

# G · Símbolos
SETS.append(dict(id='g', name='Símbolos', bg='#FDF0EE', ink='#3A1512', small=True,
    desc='Cada tipo con su símbolo, grande y sin letras: el programa, el botón de grabar con una nota; el .mid, el conector MIDI; el .session, tres faders.',
    app='<circle cx="128" cy="128" r="118" fill="#D83A2E"/>' + eighth(104, 180, '#FFFFFF', 0.95),
    mid=bigdoc('#1E4E9C', '#102B57', din(130, 150, 58, '#FFFFFF', 12, 10)),
    session=bigdoc('#F0A21A', '#5A3A06', faders(88, 88, '#3A2604', '#FFFFFF', 3, 42, 120, 12, 32, 18))))

# H · Píxel: rejilla de 16 x 16 (cada píxel, 16 unidades del dibujo), dibujada a mano
H_APP = ['................',
         '.........#......',
         '.........##.....',
         '.........#.#....',
         '.........#..#...',
         '.........#..#...',
         '.........#..#...',
         '.........#.#....',
         '.........#......',
         '.........#......',
         '......####......',
         '.....#####......',
         '.....#####......',
         '......###.......',
         '................',
         '................']
H_MID = ['................',
         '..#########.....',
         '..#WWWWWWW##....',
         '..#WWWWWWW#W#...',
         '..#WWWWWWW####..',
         '..#WWWWWW#WWW#..',
         '..#WWWWWW##WW#..',
         '..#WWWWWW#W#W#..',
         '..#WWWWWW#WWW#..',
         '..#WWW####WWW#..',
         '..#WW#####WWW#..',
         '..#WWW###WWWW#..',
         '..#CCCCCCCCCC#..',
         '..#CCCCCCCCCC#..',
         '..############..',
         '................']
H_SES = ['................',
         '..#########.....',
         '..#WWWWWWW##....',
         '..#WWWWWWW#W#...',
         '..#WWWWWWW####..',
         '..#WW#WW#WW#W#..',
         '..#W###W#WW#W#..',
         '..#WW#WW#W####..',
         '..#WW#W###W#W#..',
         '..#WW#WW#WW#W#..',
         '..#WW#WW#WW#W#..',
         '..#WWWWWWWWWW#..',
         '..#CCCCCCCCCC#..',
         '..#CCCCCCCCCC#..',
         '..############..',
         '................']
SETS.append(dict(id='h', name='Píxel', bg='#E9EEF2', ink='#121A22', small=True,
    desc='Dibujados píxel a píxel sobre una rejilla de 16: a 16 y 32 px salen nítidos, sin borrones. Con aire de los iconos de los 90.',
    app='<rect x="0" y="0" width="256" height="256" fill="#1C6E8C"/>' + pixels(H_APP, {'#': '#FFFFFF'}),
    mid=pixels(H_MID, {'#': '#121A22', 'W': '#FFFFFF', 'C': '#1C6E8C'}),
    session=pixels(H_SES, {'#': '#121A22', 'W': '#FFFFFF', 'C': '#F0A21A'})))

def write_svgs(outdir):
    os.makedirs(outdir, exist_ok=True)
    for s in SETS:
        for kind in ('app', 'mid', 'session'):
            extra = ' shape-rendering="crispEdges"' if s['id'] == 'h' else ''
            open(os.path.join(outdir, f"{s['id']}_{kind}.svg"), 'w').write(
                svg(s[kind], f"{s['name']}: {kind}", extra) + '\n')

def write_canvas(folder, W=1180, H=470):
    os.makedirs(folder, exist_ok=True)
    boards = {}; order = []
    for i, s in enumerate(SETS):
        k = s['id'].upper()
        fname = 'Main.dc.html' if i == 0 else f'Concepto{k}.dc.html'
        ink = s['ink']; light = ink in ('#FFFFFF', '#F1F2F4')
        sub = '#d6dade' if light else '#5b5f66'
        extra = ' shape-rendering="crispEdges"' if s['id'] == 'h' else ''
        n = [0]
        def inline(kind):
            n[0] += 1
            body = s[kind].replace('id="kd"', f'id="kd{n[0]}"').replace('url(#kd)', f'url(#kd{n[0]})')
            return f'<svg viewBox="0 0 256 256" width="100%" height="100%" role="img" aria-label="{s["name"]}: {kind}"{extra}>{body}</svg>'
        def cell(kind, label, size):
            return (f'<div style="display: flex; flex-direction: column; align-items: center; gap: 12px"><div style="width: {size}px; height: {size}px">{inline(kind)}</div>'
                    f'<span style="font-size: 15px; font-weight: 600; color: {ink}">{label}</span></div>')
        def small(kind):
            return ''.join(f'<div style="width: {z}px; height: {z}px">{inline(kind)}</div>' for z in (48, 32, 16))
        tag = ' · pensado para lo pequeño' if s.get('small') else ''
        html = f'''<!doctype html>
<html lang="es">
<head>
<meta charset="utf-8">
<title>Concepto {k}: {s["name"]}</title>
<script src="./support.js"></script>
</head>
<body>
<x-dc>
<helmet>
<link rel="stylesheet" href="https://fonts.googleapis.com/css2?family=Inter:wght@400;600;800&amp;display=swap">
<style>body{{margin:0}}</style>
</helmet>
<div style="width: {W}px; height: {H}px; box-sizing: border-box; padding: 40px 48px; background: {s["bg"]}; font-family: Inter, Arial, sans-serif; display: flex; flex-direction: column; gap: 28px">
<div style="display: flex; flex-direction: column; gap: 8px">
<h1 style="margin: 0; font-size: 34px; font-weight: 800; color: {ink}">Concepto {k} · {s["name"]}{tag}</h1>
<p style="margin: 0; font-size: 16px; line-height: 1.45; color: {sub}; max-width: 860px">{s["desc"]}</p>
</div>
<div style="display: flex; gap: 56px; align-items: flex-end">
{cell("app", "App", 220)}
{cell("mid", ".mid", 200)}
{cell("session", ".session", 200)}
<div style="display: flex; flex-direction: column; gap: 14px; margin-left: 12px">
<span style="font-size: 13px; font-weight: 600; color: {sub}">A 48, 32 y 16 px</span>
<div style="display: flex; gap: 14px; align-items: flex-end">{small("app")}</div>
<div style="display: flex; gap: 14px; align-items: flex-end">{small("mid")}</div>
<div style="display: flex; gap: 14px; align-items: flex-end">{small("session")}</div>
</div>
</div>
</div>
</x-dc>
<script type="text/x-dc" data-dc-script data-props='{{"$preview":{{"width":{W},"height":{H}}}}}'>
class Component extends DCLogic {{
renderVals() {{
return {{}};
}}
}}
</script>
</body>
</html>
'''
        open(os.path.join(folder, fname), 'w').write(html)
        boards[fname] = {"x": (i % 2)*(W+80), "y": (i//2)*(H+120), "w": W, "h": H, "title": f"Concepto {k}: {s['name']}"}
        order.append(fname)
    return boards, order

def write_cpp(path, root):
    # Los juegos de iconos dentro del programa: un .cpp con cada SVG como texto (y el icono de siempre en PNG)
    import base64
    def esc(t): return 'R"svg(' + t + ')svg"'
    out = ['// IconSetsData.cpp', '// GENERADO por tools/iconos/generar.py: no editar a mano.', '#include "IconSets.h"', '', 'namespace ss::iconsets', '{',
           'const std::vector<SetData>& builtInData()', '{', '    static const std::vector<SetData> sets {']
    for s in SETS:
        extra = ' shape-rendering="crispEdges"' if s['id'] == 'h' else ''
        out.append('        { "%s", "%s", %s,\n          %s,\n          %s,\n          %s },' % (
            s['id'], s['name'], 'true' if s.get('small') else 'false',
            esc(svg(s['app'], s['name'], extra)), esc(svg(s['mid'], s['name'], extra)), esc(svg(s['session'], s['name'], extra))))
    out += ['    };', '    return sets;', '}', '']
    png = base64.b64encode(open(os.path.join(root, 'resources', 'icon.png'), 'rb').read()).decode()
    out += ['const char* classicIconPngBase64()', '{', '    return "' + png + '";', '}', '} // namespace ss::iconsets', '']
    open(path, 'w').write('\n'.join(out))

if __name__ == '__main__':
    here = os.path.dirname(os.path.abspath(__file__))
    root = os.path.join(here, '..', '..')
    write_svgs(os.path.join(root, 'resources', 'iconos'))
    write_cpp(os.path.join(root, 'src', 'ui', 'IconSetsData.cpp'), root)
    if len(sys.argv) > 2 and sys.argv[1] == '--lienzo':
        boards, order = write_canvas(sys.argv[2])
        json.dump({"boards": boards, "order": order}, open(os.path.join(sys.argv[2], 'tablero.json'), 'w'), ensure_ascii=False)

