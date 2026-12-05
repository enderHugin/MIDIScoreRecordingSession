# compare_notes.py
"""Compara dos transcripciones (MIDI o JSON [[inicio, fin, nota, velocidad], ...]): cuántas notas
coinciden (inicio a ±25 ms), y la mayor diferencia de inicio y de velocidad.
Uso: python compare_notes.py referencia.(mid|json) otra.(mid|json)"""
import json
import sys


def cargar(ruta):
    if ruta.endswith(".json"):
        return [tuple(e) for e in json.load(open(ruta)) if e[2] > 0]
    import pretty_midi
    m = pretty_midi.PrettyMIDI(ruta)
    return [(n.start, n.end, n.pitch, n.velocity) for i in m.instruments for n in i.notes]


a, b = cargar(sys.argv[1]), cargar(sys.argv[2])
usadas = set()
iguales, dinicio, dvel, dfin = 0, 0.0, 0, 0.0
for s, e, p, v in a:
    mejor = None
    for j, (s2, e2, p2, v2) in enumerate(b):
        if j in usadas or p2 != p or abs(s2 - s) > 0.025:
            continue
        if mejor is None or abs(s2 - s) < abs(b[mejor][0] - s):
            mejor = j
    if mejor is not None:
        usadas.add(mejor)
        iguales += 1
        dinicio = max(dinicio, abs(b[mejor][0] - s))
        dfin = max(dfin, abs(b[mejor][1] - e))
        dvel = max(dvel, abs(b[mejor][3] - v))
print(f"{len(a)} / {len(b)} notas, {iguales} iguales; dif. máx.: inicio {dinicio*1000:.2f} ms, fin {dfin*1000:.2f} ms, velocidad {dvel}")
sys.exit(0 if iguales == len(a) == len(b) else 1)
