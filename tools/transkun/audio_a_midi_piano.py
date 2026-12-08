# audio_a_midi_piano.py
"""
Transcribe una grabación de piano (mp3, wav, flac...) a MIDI, la ajusta a compases
y le pone armadura y compás.

Uso:
  python audio_a_midi_piano.py grabacion.mp3 -t Bm -c 3/4
  python audio_a_midi_piano.py grabacion.mp3 -t "Si menor" -c 3/4 --bpm 120
  python audio_a_midi_piano.py grabacion_crudo.mid -t Bm -c 3/4   (repite el ajuste sin volver a transcribir)

Tonalidad: "Bm", "B minor", "Si menor", "Fa# mayor", "Mib", "auto"... (por defecto: auto)
Compás: 3/4, 4/4, 2/4, 6/8, 9/8, 12/8...

Archivos que crea (junto al audio, o con el nombre que des en -o):
  nombre.mid             tempo variable: suena como la grabación, empieza a la vez que ella
                         (si la obra tiene anacrusa) y los compases cuadran
  nombre_partitura.mid   tempo fijo: para abrir en MuseScore/Sibelius/Finale sin un cambio de tempo en cada pulso
  nombre_crudo.mid       la transcripción tal cual, sin cuantizar (sirve para repetir el ajuste en segundos)

Instalación (una vez; en Windows usa "py -m pip" en vez de "pip"):
  pip install torch torchaudio --index-url https://download.pytorch.org/whl/cpu
  pip install transkun --no-deps
  pip install moduleconf pretty_midi mir_eval scipy numpy mido soundfile soxr

La transcripción usa Transkun (Yujia Yan), un modelo entrenado con piano solo.
Con otros instrumentos o con mucho ruido el resultado empeora mucho.
"""

import argparse
import os
import sys
import warnings
from dataclasses import dataclass

import numpy as np

warnings.filterwarnings("ignore")

PPQ = 480          # ticks por negra
FR = 100           # resolución interna (cuadros por segundo) para el tempo


# ---------------------------------------------------------------------------
# Datos
# ---------------------------------------------------------------------------

@dataclass
class Nota:
    start: float
    end: float
    pitch: int
    vel: int
    mano: int = 0      # 0 = derecha, 1 = izquierda


@dataclass
class Pedal:
    cc: int            # 64 = resonancia, 67 = una corda
    start: float
    end: float
    val: int = 127


# ---------------------------------------------------------------------------
# Tonalidad y compás
# ---------------------------------------------------------------------------

_ES = {"do": 0, "re": 2, "mi": 4, "fa": 5, "sol": 7, "la": 9, "si": 11}
_EN = {"c": 0, "d": 2, "e": 4, "f": 5, "g": 7, "a": 9, "b": 11}
_MAYOR = {0: "C", 1: "Db", 2: "D", 3: "Eb", 4: "E", 5: "F", 6: "F#", 7: "G", 8: "Ab", 9: "A", 10: "Bb", 11: "B"}
_MENOR = {0: "Cm", 1: "C#m", 2: "Dm", 3: "Ebm", 4: "Em", 5: "Fm", 6: "F#m", 7: "Gm", 8: "G#m", 9: "Am", 10: "Bbm", 11: "Bm"}
_VALIDAS = set(_MAYOR.values()) | set(_MENOR.values()) | {"Gb", "Cb", "C#", "D#m", "A#m", "Abm"}


def parse_tonalidad(texto):
    """Devuelve la tonalidad en formato MIDI/mido ('Bm', 'F#', 'Eb'...) o None si es 'auto'."""
    if texto is None or texto.strip().lower() in ("", "auto"):
        return None
    s = texto.strip().lower().replace("♯", "#").replace("♭", "b").replace(" ", "")
    menor = False
    for suf in ("menor", "minor", "min"):
        if s.endswith(suf):
            s, menor = s[: -len(suf)], True
            break
    else:
        for suf in ("mayor", "major", "maj"):
            if s.endswith(suf):
                s = s[: -len(suf)]
                break
        else:
            if len(s) > 1 and s.endswith("m"):
                s, menor = s[:-1], True
    raiz, resto = None, ""
    for nombre in sorted(_ES, key=len, reverse=True):
        if s.startswith(nombre):
            raiz, resto = _ES[nombre], s[len(nombre):]
            break
    if raiz is None and s[:1] in _EN:
        raiz, resto = _EN[s[0]], s[1:]
    alter = {"": 0, "#": 1, "sostenido": 1, "b": -1, "bemol": -1}.get(resto)
    if raiz is None or alter is None:
        sys.exit(f"No entiendo la tonalidad '{texto}'. Ejemplos: Bm, 'Si menor', F#, 'Mib mayor'.")
    pc = (raiz + alter) % 12
    # respetar la grafía pedida si existe (p. ej. Gb en vez de F#)
    letra = {0: "C", 2: "D", 4: "E", 5: "F", 7: "G", 9: "A", 11: "B"}[raiz]
    pedida = letra + {0: "", 1: "#", -1: "b"}[alter] + ("m" if menor else "")
    if pedida in _VALIDAS:
        return pedida
    return _MENOR[pc] if menor else _MAYOR[pc]


def nombre_tonalidad(key):
    menor = key.endswith("m")
    raiz = key[:-1] if menor else key
    letras = {"C": "Do", "D": "Re", "E": "Mi", "F": "Fa", "G": "Sol", "A": "La", "B": "Si"}
    return f"{letras[raiz[0]]}{raiz[1:]} {'menor' if menor else 'mayor'} ({key})"


def detectar_tonalidad(notas):
    """Krumhansl-Kessler sobre el histograma de clases de altura (ponderado por duración)."""
    may = np.array([6.35, 2.23, 3.48, 2.33, 4.38, 4.09, 2.52, 5.19, 2.39, 3.66, 2.29, 2.88])
    men = np.array([6.33, 2.68, 3.52, 5.38, 2.60, 3.53, 2.54, 4.75, 3.98, 2.69, 3.34, 3.17])
    h = np.zeros(12)
    for n in notas:
        h[n.pitch % 12] += np.clip(n.end - n.start, 0.05, 2.0)
    mejor = None
    for pc in range(12):
        for perfil, menor in ((may, False), (men, True)):
            r = np.corrcoef(h, np.roll(perfil, pc))[0, 1]
            if mejor is None or r > mejor[0]:
                mejor = (r, pc, menor)
    _, pc, menor = mejor
    return _MENOR[pc] if menor else _MAYOR[pc]


def parse_compas(texto):
    try:
        num, den = (int(x) for x in texto.replace(" ", "").split("/"))
        assert num > 0 and den in (1, 2, 4, 8, 16)
    except Exception:
        sys.exit(f"No entiendo el compás '{texto}'. Ejemplos: 3/4, 4/4, 6/8.")
    compuesto = den >= 8 and num % 3 == 0 and num > 3
    if compuesto:
        pulsos = num // 3
        ticks_pulso = int(PPQ * 4 / den * 3)
    else:
        pulsos = num
        ticks_pulso = int(PPQ * 4 / den)
    return num, den, pulsos, ticks_pulso, compuesto


# ---------------------------------------------------------------------------
# Transcripción
# ---------------------------------------------------------------------------

def cargar_audio(ruta):
    try:
        import soundfile as sf
        y, sr = sf.read(ruta, dtype="float32", always_2d=True)
        return y, sr
    except Exception as e1:
        try:
            import librosa
            y, sr = librosa.load(ruta, sr=None, mono=False)
            y = np.atleast_2d(y).T.astype(np.float32)
            return y, sr
        except Exception:
            sys.exit(f"No pude leer el audio ({e1}). Prueba a convertirlo a WAV.")


def transcribir(ruta, dispositivo=None):
    try:
        import torch
        import moduleconf
        import soxr
        import importlib.resources as ir
    except ImportError as e:
        sys.exit(f"Falta una librería ({e.name}). Mira las instrucciones de instalación al principio del script.")

    base = ir.files("transkun") / "pretrained"
    conf = moduleconf.parseFromFile(str(base / "2.0.conf"))
    TransKun = conf["Model"].module.TransKun
    if dispositivo is None:
        dispositivo = "cuda" if torch.cuda.is_available() else "cpu"
    modelo = TransKun(conf=conf["Model"].config)
    ck = torch.load(str(base / "2.0.pt"), map_location=dispositivo)
    modelo.load_state_dict(ck["best_state_dict"] if "best_state_dict" in ck else ck["state_dict"], strict=False)
    modelo.to(dispositivo).eval()
    torch.set_grad_enabled(False)

    y, sr = cargar_audio(ruta)
    if y.shape[1] == 1:
        y = np.repeat(y, 2, axis=1)
    if sr != modelo.fs:
        y = soxr.resample(y, sr, modelo.fs)
    print(f"  audio: {len(y) / modelo.fs:.1f} s, calculando en {dispositivo} (en CPU tarda ~0,5 s por cada segundo de audio)...")
    x = torch.from_numpy(np.ascontiguousarray(y, dtype=np.float32)).to(dispositivo)
    salida = modelo.transcribe(x, discardSecondHalf=False)

    notas, pedales = [], []
    for n in salida:
        if n.pitch > 0:
            notas.append(Nota(float(n.start), float(n.end), int(n.pitch), int(max(1, min(127, n.velocity)))))
        else:
            pedales.append(Pedal(-int(n.pitch), float(n.start), float(n.end), int(max(64, min(127, n.velocity)))))
    return notas, pedales


def leer_midi(ruta):
    import pretty_midi
    m = pretty_midi.PrettyMIDI(ruta)
    notas, pedales = [], []
    for inst in m.instruments:
        if inst.is_drum:
            continue
        for n in inst.notes:
            notas.append(Nota(n.start, n.end, n.pitch, n.velocity))
        abiertos = {}
        for c in sorted(inst.control_changes, key=lambda c: c.time):
            if c.number not in (64, 67):
                continue
            if c.value >= 64 and c.number not in abiertos:
                abiertos[c.number] = (c.time, c.value)
            elif c.value < 64 and c.number in abiertos:
                t0, v = abiertos.pop(c.number)
                pedales.append(Pedal(c.number, t0, c.time, v))
    return notas, pedales


def guardar_crudo(notas, pedales, ruta):
    import pretty_midi
    m = pretty_midi.PrettyMIDI(resolution=960)
    p = pretty_midi.Instrument(program=0, name="Piano")
    for n in notas:
        p.notes.append(pretty_midi.Note(n.vel, n.pitch, n.start, n.end))
    for pd in pedales:
        p.control_changes.append(pretty_midi.ControlChange(pd.cc, pd.val, pd.start))
        p.control_changes.append(pretty_midi.ControlChange(pd.cc, 0, pd.end))
    m.instruments.append(p)
    m.write(ruta)


# ---------------------------------------------------------------------------
# Manos
# ---------------------------------------------------------------------------

def agrupar(notas, ventana=0.045):
    """Grupos de notas que empiezan casi a la vez (acordes)."""
    ns = sorted(notas, key=lambda n: n.start)
    grupos, actual = [], [ns[0]]
    for n in ns[1:]:
        if n.start - actual[0].start <= ventana:
            actual.append(n)
        else:
            grupos.append(actual)
            actual = [n]
    grupos.append(actual)
    return grupos


def separar_manos(notas):
    """Reparte cada acorde entre las dos manos siguiendo el registro reciente de cada una."""
    alturas = np.array([n.pitch for n in notas])
    c_izq, c_der = float(np.percentile(alturas, 15)), float(np.percentile(alturas, 85))
    for grupo in agrupar(notas):
        ps = sorted(grupo, key=lambda n: n.pitch)
        m = len(ps)
        mejor = None
        for k in range(m + 1):
            izq, der = ps[:k], ps[k:]
            coste = sum(abs(n.pitch - c_izq) for n in izq) + sum(abs(n.pitch - c_der) for n in der)
            for mano in (izq, der):
                if len(mano) > 1:
                    abertura = mano[-1].pitch - mano[0].pitch
                    coste += 8 * max(0, abertura - 14)
                coste += 10 * max(0, len(mano) - 5)
            if 0 < k < m:
                coste += 1.5 * max(0, 5 - (der[0].pitch - izq[-1].pitch))
            if mejor is None or coste < mejor[0]:
                mejor = (coste, k)
        k = mejor[1]
        for n in ps[:k]:
            n.mano = 1
        for n in ps[k:]:
            n.mano = 0
        if k:
            c_izq = 0.75 * c_izq + 0.25 * np.mean([n.pitch for n in ps[:k]])
        if k < m:
            c_der = 0.75 * c_der + 0.25 * np.mean([n.pitch for n in ps[k:]])
        if c_der - c_izq < 10:
            medio = (c_der + c_izq) / 2
            c_izq, c_der = medio - 5, medio + 5


def extender_con_pedal(notas, pedales):
    """Con el pedal pisado, alarga cada nota hasta el siguiente ataque de su mano
    (suena igual y la partitura sale con muchos menos silencios)."""
    sus = sorted((p.start, p.end) for p in pedales if p.cc == 64)
    if not sus:
        return
    ini = np.array([a for a, _ in sus])
    for mano in (0, 1):
        ns = [n for n in notas if n.mano == mano]
        if not ns:
            continue
        ataques = np.array(sorted({n.start for n in ns}))
        for n in ns:
            i = np.searchsorted(ini, n.end, side="right") - 1
            if i < 0 or sus[i][1] < n.end:
                continue
            j = np.searchsorted(ataques, n.start + 0.045, side="right")
            siguiente = ataques[j] if j < len(ataques) else sus[i][1]
            n.end = max(n.end, min(sus[i][1], siguiente))


# ---------------------------------------------------------------------------
# Pulso
# ---------------------------------------------------------------------------

def candidatos_pulso(notas):
    """Cada grupo de ataques es un candidato a pulso. Su fuerza es el peso de la mano izquierda,
    que en casi todo el repertorio pianístico marca los tiempos."""
    t, s = [], []
    for g in agrupar(notas):
        izq = [n for n in g if n.mano == 1]
        if izq:
            t.append(float(np.average([n.start for n in izq], weights=[n.vel for n in izq])))
            s.append(min(1.5, float(np.sqrt(sum(n.vel / 90 for n in izq)))))
        else:
            t.append(min(n.start for n in g))
            s.append(0.0)
    orden = np.argsort(t)
    return np.array(t)[orden], np.array(s)[orden]


def periodo_local(t, s, bpm=None):
    """Periodo de pulso aproximado a lo largo de la obra (autocorrelación por ventanas)."""
    T = int(t.max() * FR) + FR
    env = np.zeros(T)
    for ti, si in zip(t, s):
        env[min(T - 1, int(round(ti * FR)))] += 0.2 + si
    env = np.convolve(env, np.exp(-0.5 * (np.arange(-4, 5) / 1.2) ** 2), "same")
    lags = np.arange(int(0.25 * FR), int(1.5 * FR) + 1)

    def autocorr(seg):
        seg = seg - seg.mean()
        n = len(seg)
        f = np.fft.rfft(seg, 2 * n)
        return np.fft.irfft(f * np.conj(f))[:n]

    def elegir(a, centro, sigma):
        if len(a) <= lags[-1]:
            return centro
        w = np.exp(-0.5 * (np.log(lags / FR / centro) / sigma) ** 2)
        return lags[np.argmax(a[lags] * w)] / FR

    if bpm:
        glob = 60.0 / bpm
    else:
        glob = elegir(autocorr(env), 0.5, 0.5)
    centros, periodos = [], []
    win = 12 * FR
    for c in range(0, T, FR):
        seg = env[max(0, c - win // 2): c + win // 2]
        if seg.sum() < 1e-6:
            continue
        centros.append(c / FR)
        periodos.append(elegir(autocorr(seg), glob, 0.15 if bpm else 0.2))
    if not centros:
        return glob, lambda x: np.full_like(np.asarray(x, float), glob)
    periodos = np.array(periodos)
    k = 3
    suav = np.array([np.median(periodos[max(0, i - k): i + k + 1]) for i in range(len(periodos))])
    centros = np.array(centros)
    return glob, lambda x: np.interp(x, centros, suav)


def rastrear_pulsos(notas, bpm=None):
    """Programación dinámica sobre los ataques: elige qué ataques son pulsos premiando la mano
    izquierda y castigando cambios bruscos de tempo (admite rubato y ritardandos)."""
    t, s = candidatos_pulso(notas)
    glob, P = periodo_local(t, s, bpm)
    M = len(t)
    lam, mu_corto, mu_largo, beta, alpha, w_mel = 1.0, 3.0, 0.3, 0.3, 0.5, 0.1
    min_r, max_r = 0.45, 3.2
    premio = np.where(s > 0, s, w_mel) - beta
    acum = np.concatenate([[0.0], np.cumsum(s)])
    Pk = P(t)

    sucesores = []
    for k in range(M):
        lo = np.searchsorted(t, t[k] + min_r * Pk[k])
        hi = np.searchsorted(t, t[k] + max_r * Pk[k], side="right")
        if lo < hi:
            sucesores.append((range(lo, hi), False))
        else:
            sig = np.searchsorted(t, t[k] + min_r * Pk[k])
            sucesores.append((range(sig, min(sig + 1, M)), True))   # hueco largo (silencio)

    mejor, atras = {}, {}
    por_k = [[] for _ in range(M)]
    for k in range(M):
        mejor[(k, -1)] = premio[k] - alpha * acum[k]
        atras[(k, -1)] = (None, False)
        por_k[k].append(-1)
    for k in range(M):
        for j in por_k[k]:
            v = mejor[(k, j)]
            rango, hueco = sucesores[k]
            for n in rango:
                ibi = t[n] - t[k]
                if hueco:
                    clave, nv = (n, -1), v + premio[n] - 1.0
                else:
                    r = np.log(ibi / Pk[k])
                    pen = mu_corto * min(0.0, r) ** 2 + mu_largo * max(0.0, r) ** 2
                    if j >= 0:
                        pen += lam * np.log(ibi / (t[k] - t[j])) ** 2
                    nv = v + premio[n] - pen - alpha * (acum[n] - acum[k + 1])
                    clave = (n, k)
                if clave not in mejor:
                    por_k[n].append(clave[1])
                    mejor[clave] = nv
                    atras[clave] = ((k, j), hueco)
                elif nv > mejor[clave]:
                    mejor[clave] = nv
                    atras[clave] = ((k, j), hueco)

    final = max(mejor, key=lambda c: mejor[c] - alpha * (acum[M] - acum[c[0] + 1]))
    secuencia, huecos = [], []
    clave = final
    while clave is not None:
        secuencia.append(t[clave[0]])
        previa, hueco = atras[clave]
        huecos.append(hueco)
        clave = previa
    # huecos[i] indica si se llegó al pulso i saltando un silencio largo
    secuencia, huecos = secuencia[::-1], huecos[::-1]
    # rellenar esos huecos con pulsos equidistantes
    pulsos = np.array(secuencia)
    ibi = np.diff(pulsos)
    salida = [pulsos[0]]
    for i in range(1, len(pulsos)):
        tipico = np.median(ibi[max(0, i - 9): i + 8]) if len(ibi) else glob
        hueco = huecos[i] and ibi[i - 1] > 1.8 * tipico
        if hueco:
            k = int(round(ibi[i - 1] / tipico))
            for q in range(1, k):
                salida.append(pulsos[i - 1] + ibi[i - 1] * q / k)
        salida.append(pulsos[i])
    return np.array(salida), t, s, glob


# ---------------------------------------------------------------------------
# Compases
# ---------------------------------------------------------------------------

def detectar_compases(pulsos, notas, n_pulsos, t_cand, s_cand):
    """Decide qué pulsos son primer tiempo (el bajo suele estar ahí) y deja todos los compases
    con el número de pulsos correcto."""
    K = len(pulsos)
    if K < 2 * n_pulsos or n_pulsos == 1:
        return pulsos, 0
    ibi_med = float(np.median(np.diff(pulsos)))
    tol = 0.2 * ibi_med
    starts = np.array([n.start for n in notas])
    orden = np.argsort(starts)
    starts = starts[orden]
    ns = [notas[i] for i in orden]

    def grave_en(b):
        lo, hi = np.searchsorted(starts, b - tol), np.searchsorted(starts, b + tol, side="right")
        izq = [ns[i] for i in range(lo, hi) if ns[i].mano == 1] or [ns[i] for i in range(lo, hi)]
        if not izq:
            return np.nan, 0.0
        g = min(izq, key=lambda n: n.pitch)
        return g.pitch, g.vel * min(1.5, g.end - g.start + 0.3)

    L = np.full(K, np.nan)
    peso = np.zeros(K)
    for i, b in enumerate(pulsos):
        L[i], peso[i] = grave_en(b)
    bajo = np.zeros(K)
    for i in range(K):
        v = L[max(0, i - n_pulsos): i + n_pulsos + 1]
        v = v[~np.isnan(v)]
        if np.isnan(L[i]) or len(v) == 0:
            bajo[i] = -0.5
        else:
            bajo[i] = np.clip((np.median(v) - L[i]) / 5.0, -1.5, 1.5)
    pv = peso / (np.median(peso[peso > 0]) + 1e-9) if (peso > 0).any() else peso
    em0 = bajo + 0.25 * np.clip(pv - 1, -1, 1)

    # Viterbi sobre la posición en el compás
    cambio = 4.0
    puntos = np.zeros((K, n_pulsos))
    atras = np.zeros((K, n_pulsos), dtype=int)
    puntos[0] = np.where(np.arange(n_pulsos) == 0, em0[0], 0.0)
    for i in range(1, K):
        for q in range(n_pulsos):
            trans = np.array([0.0 if q == (p + 1) % n_pulsos else -cambio for p in range(n_pulsos)])
            c = puntos[i - 1] + trans
            atras[i, q] = int(np.argmax(c))
            puntos[i, q] = c[atras[i, q]] + (em0[i] if q == 0 else 0.0)
    pos = np.zeros(K, dtype=int)
    pos[-1] = int(np.argmax(puntos[-1]))
    for i in range(K - 1, 0, -1):
        pos[i - 1] = atras[i, pos[i]]

    # regularizar: cada compás entre dos primeros tiempos con n_pulsos exactos
    fuerza = np.zeros(K)
    for i, b in enumerate(pulsos):
        j = np.argmin(np.abs(t_cand - b))
        fuerza[i] = s_cand[j] + 0.05 if abs(t_cand[j] - b) < tol else 0.0
    primeros = [i for i in range(K) if pos[i] == 0]
    ibis = np.diff(pulsos)

    def ajustar(a, b, objetivo):
        """Deja el tramo a..b con 'objetivo' pulsos (quita los más débiles o parte los huecos
        más largos) y dice cuánto cuesta: pulsos irregulares y pulsos con bajo quitados."""
        seg, fz = list(pulsos[a:b]), list(fuerza[a:b])
        quitado = 0.0
        while len(seg) > objetivo:
            i = 1 + int(np.argmin(fz[1:]))
            quitado += fz[i]
            del seg[i]
            del fz[i]
        fin = pulsos[b]
        while len(seg) < objetivo:
            bordes = seg + [fin]
            i = int(np.argmax(np.diff(bordes)))
            seg.insert(i + 1, (bordes[i] + bordes[i + 1]) / 2)
            fz.insert(i + 1, 0.0)
        tipico = float(np.median(ibis[max(0, a - 9): b + 9]))
        irregular = sum(float(np.log(d / tipico)) ** 2 for d in np.diff(seg + [fin]))
        return seg, irregular + quitado

    def mejor(a, b):
        return ajustar(a, b, n_pulsos * max(1, int(round((b - a) / n_pulsos))))

    # Un compás con pulsos de más o de menos suele ser un pulso mal contado (un ritardando, una
    # nota de adorno) que ha hecho saltar el primer tiempo: antes de inventar o quitar pulsos se
    # prueba a juntarlo con el siguiente, y se queda lo que deja los pulsos más regulares.
    unir = 0.5
    nuevos = list(pulsos[: primeros[0]])
    k = 0
    while k + 1 < len(primeros):
        a, b = primeros[k], primeros[k + 1]
        seg, coste = mejor(a, b)
        if (b - a) % n_pulsos and k + 2 < len(primeros):
            c = primeros[k + 2]
            _, junto = mejor(a, c)
            _, siguiente = mejor(b, c)
            if junto + unir < coste + siguiente:
                del primeros[k + 1]
                continue
        nuevos.extend(seg)
        k += 1
    nuevos.extend(pulsos[primeros[-1]:])
    return np.array(nuevos), primeros[0]


# ---------------------------------------------------------------------------
# Cuantización y escritura
# ---------------------------------------------------------------------------

def mapas_tiempo(pulsos):
    idx = np.arange(len(pulsos), dtype=float)
    ibi0, ibi1 = pulsos[1] - pulsos[0], pulsos[-1] - pulsos[-2]

    def t2b(t):
        t = np.asarray(t, float)
        p = np.interp(t, pulsos, idx)
        p = np.where(t < pulsos[0], (t - pulsos[0]) / ibi0, p)
        return np.where(t > pulsos[-1], idx[-1] + (t - pulsos[-1]) / ibi1, p)

    def b2t(b):
        b = np.asarray(b, float)
        t = np.interp(b, idx, pulsos)
        t = np.where(b < 0, pulsos[0] + b * ibi0, t)
        return np.where(b > idx[-1], pulsos[-1] + (b - idx[-1]) * ibi1, t)

    return t2b, b2t


def cuantizar(pos, divisiones):
    """Cuantiza posiciones (en pulsos). Si hay varias divisiones posibles (p. ej. semicorcheas
    y tresillos), elige una por pulso: la que mejor encaja con las notas de ese pulso."""
    pos = np.asarray(pos, float)
    base = divisiones[0]
    qb = np.round(pos * base) / base
    if len(divisiones) == 1:
        return qb, {}
    eleccion = {}
    pulso = np.floor(qb + 1e-9).astype(int)
    for b in np.unique(pulso):
        sel = pulso == b
        x = pos[sel]
        err_base = np.abs(x - np.round(x * base) / base).sum()
        for d in divisiones[1:]:
            qd = np.round(x * d) / d
            err = np.abs(x - qd).sum()
            raras = np.sum(np.abs(qd * base - np.round(qd * base)) > 1e-6)
            if raras >= 2 and err < 0.5 * err_base:
                eleccion[int(b)] = d
                break
    q = qb.copy()
    for b, d in eleccion.items():
        sel = pulso == b
        q[sel] = np.round(pos[sel] * d) / d
    return q, eleccion


def escribir_midi(ruta, notas_q, pedales_q, tempos, num, den, key, titulo):
    import mido
    mid = mido.MidiFile(ticks_per_beat=PPQ, type=1)

    def a_pista(eventos, nombre=None):
        pista = mido.MidiTrack()
        if nombre:
            pista.append(mido.MetaMessage("track_name", name=nombre, time=0))
        eventos.sort(key=lambda e: (e[0], e[1]))
        ahora = 0
        for tick, _, msg in eventos:
            pista.append(msg.copy(time=tick - ahora))
            ahora = tick
        pista.append(mido.MetaMessage("end_of_track", time=0))
        return pista

    dirige = [(0, 0, mido.MetaMessage("time_signature", numerator=num, denominator=den,
                                       clocks_per_click=24, notated_32nd_notes_per_beat=8)),
              (0, 0, mido.MetaMessage("key_signature", key=key))]
    for tick, us in tempos:
        dirige.append((tick, 1, mido.MetaMessage("set_tempo", tempo=int(us))))
    mid.tracks.append(a_pista(dirige, titulo))

    for mano, nombre, canal in ((0, "Mano derecha", 0), (1, "Mano izquierda", 1)):
        ev = [(0, 0, mido.Message("program_change", program=0, channel=canal))]
        for on, off, pitch, vel, m in notas_q:
            if m != mano:
                continue
            ev.append((on, 2, mido.Message("note_on", note=pitch, velocity=vel, channel=canal)))
            ev.append((off, 0, mido.Message("note_off", note=pitch, velocity=0, channel=canal)))
        if mano == 1:
            for on, off, cc, val in pedales_q:
                ev.append((on, 1, mido.Message("control_change", control=cc, value=val, channel=canal)))
                ev.append((off, 1, mido.Message("control_change", control=cc, value=0, channel=canal)))
        mid.tracks.append(a_pista(ev, nombre))
    mid.save(ruta)


def construir_salidas(notas, pedales, pulsos, d0, compas, divisiones, key, base_salida, titulo):
    num, den, n_pulsos, ticks_pulso, _ = compas
    t2b, b2t = mapas_tiempo(pulsos)

    pos_on = t2b([n.start for n in notas]) - d0
    pos_off = t2b([n.end for n in notas]) - d0
    q_on, eleccion = cuantizar(pos_on, divisiones)
    q_off, _ = cuantizar(pos_off, divisiones)
    paso_min = np.array([1.0 / eleccion.get(int(np.floor(q + 1e-9)), divisiones[0]) for q in q_on])
    q_off = np.maximum(q_off, q_on + paso_min)

    compas0 = int(np.floor(q_on.min() / n_pulsos + 1e-9))
    origen = compas0 * n_pulsos

    def tick(q):
        return int(round((q - origen) * ticks_pulso))

    crudo = {}
    for n, a, b in zip(notas, q_on, q_off):
        clave = (n.mano, n.pitch, tick(a))
        fin = tick(b)
        if clave in crudo:
            v, f = crudo[clave]
            crudo[clave] = (max(v, n.vel), max(f, fin))
        else:
            crudo[clave] = (n.vel, fin)
    notas_q = sorted((on, fin, pitch, vel, mano) for (mano, pitch, on), (vel, fin) in crudo.items())
    # misma tecla en la misma mano: cortar la anterior cuando vuelve a sonar
    ultimo = {}
    for i, (on, fin, pitch, vel, mano) in enumerate(notas_q):
        k = (mano, pitch)
        if k in ultimo:
            j = ultimo[k]
            on0, fin0, p0, v0, m0 = notas_q[j]
            if fin0 > on:
                notas_q[j] = (on0, max(on0 + 1, on), p0, v0, m0)
        ultimo[k] = i

    pedales_q = []
    for p in pedales:
        a = max(0, int(round((float(t2b(p.start)) - d0 - origen) * ticks_pulso)))
        b = max(a + 1, int(round((float(t2b(p.end)) - d0 - origen) * ticks_pulso)))
        pedales_q.append((a, b, p.cc, p.val))

    # Duraciones de partitura: lo que se escribe no es cuándo se suelta la tecla. En cada mano, un
    # hueco corto antes del siguiente ataque (o con el pedal pisado) se rellena (si no, salen silencios
    # que no están en la música), y un pequeño solape sobre el siguiente ataque (hasta un pulso) se
    # corta (si no, ligaduras y voces raras). Un staccato de verdad (mucho más corto) se queda.
    import bisect
    ataques = {}
    for on, fin, pitch, vel, mano in notas_q:
        ataques.setdefault(mano, set()).add(on)
    ataques = {m: sorted(s) for m, s in ataques.items()}
    sosten = [(a, b) for a, b, cc, val in pedales_q if cc == 64]

    def pedal_abajo(a, b):
        return any(pa < b and pb > a for pa, pb in sosten)

    for i, (on, fin, pitch, vel, mano) in enumerate(notas_q):
        lista = ataques[mano]
        k = bisect.bisect_right(lista, on)
        if k >= len(lista):
            continue
        sig = lista[k]
        if fin < sig and (sig - fin <= (sig - on) // 2 or pedal_abajo(fin, sig)):
            fin = sig
        elif fin > sig and fin - sig <= ticks_pulso:
            fin = sig
        notas_q[i] = (on, fin, pitch, vel, mano)

    # mapa de tempo: un valor por pulso (la duración real de ese pulso en la grabación)
    ultimo_pulso = int(np.ceil(max(q_off.max(), q_on.max()))) + 1
    duraciones = []
    for j in range(origen, ultimo_pulso):
        dur = float(b2t(d0 + j + 1) - b2t(d0 + j))
        duraciones.append((tick(j), dur))
    factor = 1e6 * PPQ / ticks_pulso   # microsegundos por negra a partir de segundos por pulso
    # Los pulsos vacíos antes de la primera nota (p. ej. los de la anacrusa) se estiran o encogen
    # para que el MIDI empiece a la vez que la grabación.
    primer = int(np.floor(q_on.min() + 1e-9))
    vacios = primer - origen
    if vacios >= 1:
        t_primer = float(b2t(d0 + primer))
        if t_primer > 0.05:
            duraciones = [(tk, t_primer / vacios) if i < vacios else (tk, d)
                          for i, (tk, d) in enumerate(duraciones)]
    variables, previo = [], None
    for tk, dur in duraciones:
        us = int(round(dur * factor))
        if previo is None or abs(us - previo) > 1:
            variables.append((tk, us))
            previo = us
    en_musica = [d for (tk, d) in duraciones if tk >= tick(primer)]
    fijo = [(0, int(round(np.median(en_musica) * factor)))]

    ruta_var = base_salida + ".mid"
    ruta_fija = base_salida + "_partitura.mid"
    escribir_midi(ruta_var, notas_q, pedales_q, variables, num, den, key, titulo)
    escribir_midi(ruta_fija, notas_q, pedales_q, fijo, num, den, key, titulo)
    bpm_fijo = 60e6 / fijo[0][1] * PPQ / ticks_pulso   # pulsos por minuto
    return ruta_var, ruta_fija, bpm_fijo, (len(pulsos) - d0) // n_pulsos, len(eleccion)


# ---------------------------------------------------------------------------
# Principal
# ---------------------------------------------------------------------------

def main():
    ap = argparse.ArgumentParser(description="Transcribe piano (audio) a MIDI con compás y armadura.")
    ap.add_argument("entrada", help="audio (mp3, wav, flac...) o un _crudo.mid ya transcrito")
    ap.add_argument("-t", "--tonalidad", default="auto", help="p. ej. Bm, 'Si menor', F#, auto (por defecto)")
    ap.add_argument("-c", "--compas", default="4/4", help="p. ej. 3/4, 4/4, 6/8 (por defecto 4/4)")
    ap.add_argument("--bpm", type=float, help="tempo aproximado en pulsos por minuto, si el automático se equivoca")
    ap.add_argument("--rejilla", default="auto",
                    help="divisiones por pulso: 4 = semicorcheas, 2 = corcheas, 3 = tresillos; "
                         "auto = semicorcheas o tresillos según cada pulso (por defecto)")
    ap.add_argument("-o", "--salida", help="nombre base de salida (sin .mid)")
    ap.add_argument("--sin-crudo", action="store_true", help="no guardar la transcripción sin cuantizar")
    ap.add_argument("--sin-pedal-legato", action="store_true",
                    help="no alargar las notas sostenidas con pedal")
    ap.add_argument("--dispositivo", help="cpu o cuda (por defecto: cuda si hay gráfica NVIDIA)")
    args = ap.parse_args()

    if not os.path.isfile(args.entrada):
        sys.exit(f"No encuentro el archivo: {args.entrada}")
    compas = parse_compas(args.compas)
    num, den, n_pulsos, ticks_pulso, compuesto = compas
    key = parse_tonalidad(args.tonalidad)
    if args.rejilla == "auto":
        divisiones = [6] if compuesto else [4, 3]
    else:
        try:
            divisiones = [int(args.rejilla)]
        except ValueError:
            sys.exit("--rejilla debe ser un número (2, 3, 4, 6...) o 'auto'")

    raiz, ext = os.path.splitext(args.entrada)
    es_midi = ext.lower() in (".mid", ".midi")
    base = args.salida or (raiz[:-6] if es_midi and raiz.endswith("_crudo") else raiz)
    if args.salida and base.lower().endswith(".mid"):
        base = base[:-4]
    titulo = os.path.basename(base).replace("_", " ")

    if es_midi:
        print("1/4  Leyendo MIDI ya transcrito...")
        notas, pedales = leer_midi(args.entrada)
    else:
        print("1/4  Transcribiendo el audio (esto es lo que más tarda)...")
        notas, pedales = transcribir(args.entrada, args.dispositivo)
        if not args.sin_crudo:
            guardar_crudo(notas, pedales, base + "_crudo.mid")
    if len(notas) < 8:
        sys.exit("Apenas se han detectado notas. ¿Seguro que es una grabación de piano?")
    print(f"     {len(notas)} notas, {sum(p.cc == 64 for p in pedales)} pedalizaciones")

    if key is None:
        key = detectar_tonalidad(notas)
        print(f"     tonalidad detectada: {nombre_tonalidad(key)}")

    print("2/4  Separando manos y buscando el pulso...")
    separar_manos(notas)
    pulsos, t_cand, s_cand, glob = rastrear_pulsos(notas, args.bpm)
    if len(pulsos) < 4:
        sys.exit("No he podido encontrar un pulso. Prueba a indicar --bpm.")
    print(f"     {len(pulsos)} pulsos, tempo mediano {60 / np.median(np.diff(pulsos)):.0f} pulsos/min")

    print(f"3/4  Colocando compases de {num}/{den}...")
    pulsos, d0 = detectar_compases(pulsos, notas, n_pulsos, t_cand, s_cand)
    if not args.sin_pedal_legato:
        extender_con_pedal(notas, pedales)

    print("4/4  Cuantizando y escribiendo MIDI...")
    r1, r2, bpm_fijo, n_compases, n_tres = construir_salidas(
        notas, pedales, pulsos, d0, compas, divisiones, key, base, titulo)
    print(f"\nListo: {n_compases} compases de {num}/{den}, {nombre_tonalidad(key)}"
          + (f", {n_tres} pulsos en tresillos" if n_tres else ""))
    print(f"  {r1}  (tempo variable, como la grabación)")
    print(f"  {r2}  (tempo fijo, {bpm_fijo:.0f} pulsos/min, para editores de partituras)")
    if not es_midi and not args.sin_crudo:
        print(f"  {base}_crudo.mid  (transcripción sin cuantizar)")


if __name__ == "__main__":
    main()