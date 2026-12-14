# hacer_pruebas.py
# Archivos de prueba para el instrumento de muestras: uno de cada formato (WAV con bucle, IFF/8SVX normal
# y comprimido, S3I, XI, ITS normal y comprimido, ITI). Uso: python3 hacer_pruebas.py <carpeta>
import math, os, struct, sys

def sine(n, freq, rate, amp=0.8):
    return [amp * math.sin(2 * math.pi * freq * i / rate) for i in range(n)]

def s8(v):  return max(-128, min(127, int(round(v * 127))))
def s16(v): return max(-32768, min(32767, int(round(v * 32767))))

def chunk(tag, data, be=False):
    pad = b'\0' if len(data) & 1 else b''
    return tag + struct.pack('>I' if be else '<I', len(data)) + data + pad

def wav(path):
    rate, x = 44100, sine(44100, 440, 44100)
    data = b''.join(struct.pack('<h', s16(v)) for v in x)
    fmt = struct.pack('<HHIIHH', 1, 1, rate, rate * 2, 2, 16)
    smpl = struct.pack('<9I', 0, 0, 0, 69, 0, 0, 0, 1, 0) + struct.pack('<6I', 0, 0, 10000, 20000 - 1, 0, 0)
    body = b'WAVE' + chunk(b'fmt ', fmt) + chunk(b'data', data) + chunk(b'smpl', smpl)
    open(path, 'wb').write(b'RIFF' + struct.pack('<I', len(body)) + body)

def svx(path, compressed):
    x = sine(4000, 8363 / 32, 8363)
    raw = bytes((s8(v) & 255) for v in x)
    comp = 1 if compressed else 0
    vhdr = struct.pack('>IIIHBBI', 2000, 2000, 32, 8363, 1, comp, 0x10000)
    if compressed:
        table = [-34, -21, -13, -8, -5, -3, -2, -1, 0, 1, 2, 3, 5, 8, 13, 21]
        out, prev, nib = bytearray([0, 0]), 0, []
        for v in x:
            target = s8(v)
            best = min(range(16), key=lambda k: abs(prev + table[k] - target))
            prev = max(-128, min(127, prev + table[best]))
            nib.append(best)
        for i in range(0, len(nib), 2):
            out.append((nib[i] << 4) | (nib[i + 1] if i + 1 < len(nib) else 8))
        body = bytes(out)
    else:
        body = raw
    form = b'8SVX' + chunk(b'VHDR', vhdr, True) + chunk(b'NAME', b'Prueba IFF', True) + chunk(b'BODY', body, True)
    open(path, 'wb').write(b'FORM' + struct.pack('>I', len(form)) + form)

def s3i(path):
    x = sine(3000, 8363 / 40, 8363)
    data = bytes((s8(v) + 128) & 255 for v in x)
    h = bytearray(0x50)
    h[0] = 1
    h[1:13] = b'PRUEBA.S3I\0\0'
    h[0x0D] = 0; h[0x0E:0x10] = struct.pack('<H', 5)
    struct.pack_into('<III', h, 0x10, len(x), 1000, 2500)
    h[0x1C] = 48; h[0x1F] = 1
    struct.pack_into('<I', h, 0x20, 8363)
    h[0x30:0x30 + 10] = b'Prueba S3I'
    h[0x4C:0x50] = b'SCRS'
    open(path, 'wb').write(bytes(h) + data)

def delta8(x):
    out, prev = bytearray(), 0
    for v in x:
        c = s8(v); out.append((c - prev) & 255); prev = c
    return bytes(out)

def delta16(x):
    out, prev = bytearray(), 0
    for v in x:
        c = s16(v); out += struct.pack('<H', (c - prev) & 0xFFFF); prev = c
    return bytes(out)

def xi(path):
    h = bytearray()
    h += b'Extended Instrument: ' + b'Prueba XI'.ljust(22, b' ') + b'\x1a' + b'FastTracker v2.00   ' + struct.pack('<H', 0x0102)
    h += bytes([0] * 48 + [1] * 48)                       # notas: la mitad grave, muestra 0; la aguda, la 1
    env = [(0, 64), (10, 40), (60, 0)] + [(0, 0)] * 9
    h += b''.join(struct.pack('<HH', t, v) for t, v in env) # volumen
    h += bytes(48)                                          # panorama
    h += bytes([3, 0, 1, 0, 0, 0, 0, 0, 3, 0, 0, 0, 0, 0]) + struct.pack('<H', 256) + bytes(22)
    assert len(h) == 296, len(h)
    a = sine(3000, 8363 / 30, 8363); b = sine(3000, 8363 / 20, 8363)
    da, db = delta8(a), delta16(b)
    h += struct.pack('<H', 2)
    def head(nbytes, ls, ll, typ, name):
        return struct.pack('<IIIBbBBbB', nbytes, ls, ll, 64, 0, typ, 128, 0, 0) + name.ljust(22, b' ')
    h += head(len(da), 1000, 1000, 1, b'grave')
    h += head(len(db), 2000, 2000, 2 | 16, b'aguda')
    open(path, 'wb').write(bytes(h) + da + db)

def it_compress8(x):
    # Compresión IT 2.14 con ancho fijo de 9 bits (válida: no cambia de ancho nunca)
    out, prev = bytearray(), 0
    vals = [s8(v) for v in x]
    for start in range(0, len(vals), 0x8000):
        bits, nbits, acc = bytearray(), 0, 0
        for c in vals[start:start + 0x8000]:
            d = (c - prev) & 0xFF; prev = c
            acc |= d << nbits; nbits += 9
            while nbits >= 8:
                bits.append(acc & 255); acc >>= 8; nbits -= 8
        if nbits: bits.append(acc & 255)
        out += struct.pack('<H', len(bits)) + bits
        prev = 0  # cada bloque empieza de cero (el lector también)
    return bytes(out)

def imps(name, frames, ptr, flags, cvt, loop=(0, 0), sus=(0, 0), rate=22050):
    h = bytearray(80)
    h[0:4] = b'IMPS'; h[4:16] = name[:12].ljust(12, b'\0')
    h[17] = 64; h[18] = flags; h[19] = 64
    h[20:46] = name.ljust(26, b'\0'); h[46] = cvt; h[47] = 32
    struct.pack_into('<IIIIIII', h, 48, frames, loop[0], loop[1], rate, sus[0], sus[1], ptr)
    return bytes(h)

def its(path, compressed):
    x = sine(5000, 22050 / 50, 22050)
    if compressed:
        data = it_compress8(x)
        h = imps(b'Prueba ITS comp', len(x), 80, 1 | 8 | 16, 1, loop=(2000, 4000))
    else:
        data = b''.join(struct.pack('<h', s16(v)) for v in x)
        h = imps(b'Prueba ITS', len(x), 80, 1 | 2 | 16 | 32 | 64, 1, loop=(2000, 4000), sus=(500, 1500))
    open(path, 'wb').write(h + data)

def iti(path):
    h = bytearray(554)
    h[0:4] = b'IMPI'; h[4:16] = b'PRUEBA.ITI\0\0'
    struct.pack_into('<H', h, 20, 256); h[24] = 128; h[30] = 2
    h[32:58] = b'Prueba ITI'.ljust(26, b'\0')
    for n in range(120):
        h[64 + n * 2] = n
        h[65 + n * 2] = 1 if n < 60 else 2
    e = 304
    h[e] = 1 | 4; h[e + 1] = 3; h[e + 4] = 1; h[e + 5] = 1
    for i, (v, t) in enumerate([(64, 0), (32, 20), (0, 100)]):
        h[e + 6 + i * 3] = v; struct.pack_into('<H', h, e + 7 + i * 3, t)
    a = sine(4000, 22050 / 40, 22050); b = sine(4000, 22050 / 25, 22050)
    da = it_compress8(a); db = b''.join(struct.pack('<h', s16(v)) for v in b)
    base = 554 + 2 * 80
    s1 = imps(b'grave', len(a), base, 1 | 8 | 16, 1, loop=(1000, 3000))
    s2 = imps(b'aguda', len(b), base + len(da), 1 | 2 | 16 | 64, 1, loop=(1000, 3000))
    open(path, 'wb').write(bytes(h) + s1 + s2 + da + db)

if __name__ == '__main__':
    d = sys.argv[1] if len(sys.argv) > 1 else '.'
    os.makedirs(d, exist_ok=True)
    wav(os.path.join(d, 'prueba.wav'))
    svx(os.path.join(d, 'prueba.8svx'), False)
    svx(os.path.join(d, 'prueba_comp.iff'), True)
    s3i(os.path.join(d, 'prueba.s3i'))
    xi(os.path.join(d, 'prueba.xi'))
    its(os.path.join(d, 'prueba.its'), False)
    its(os.path.join(d, 'prueba_comp.its'), True)
    iti(os.path.join(d, 'prueba.iti'))
    print('\n'.join(sorted(os.listdir(d))))
