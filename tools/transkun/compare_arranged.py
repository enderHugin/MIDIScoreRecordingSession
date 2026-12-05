# compare_arranged.py
"""Compara dos MIDI ya ajustados a compases (el del script de Python y el del programa): notas por
pista en ticks, pedales, tempos, compás y armadura. Los tempos pueden diferir en 2 microsegundos por
negra (redondeo de los tiempos de las notas). Con --max-diferencias N se admiten hasta N notas
distintas (otro ONNX Runtime puede redondear distinto alguna). Uso: python compare_arranged.py a.mid b.mid [--max-diferencias N]"""
import sys
import mido


def resumen(ruta):
    m = mido.MidiFile(ruta)
    out = {"ppq": m.ticks_per_beat, "pistas": []}
    for t in m.tracks:
        ahora, abiertas, notas, otros = 0, {}, [], []
        for msg in t:
            ahora += msg.time
            if msg.type == "note_on" and msg.velocity > 0:
                abiertas[(msg.channel, msg.note)] = (ahora, msg.velocity)
            elif msg.type in ("note_off", "note_on"):
                if (msg.channel, msg.note) in abiertas:
                    a, v = abiertas.pop((msg.channel, msg.note))
                    notas.append((a, ahora, msg.note, v))
            elif msg.type == "set_tempo":
                otros.append((ahora, (("tempo", msg.tempo),)))
            elif msg.type in ("time_signature", "key_signature", "control_change", "program_change"):
                d = msg.dict()
                d.pop("time", None)
                otros.append((ahora, tuple(sorted(d.items()))))
        out["pistas"].append((sorted(notas), sorted(otros)))
    return out


MAX = int(sys.argv[sys.argv.index("--max-diferencias") + 1]) if "--max-diferencias" in sys.argv else 0


def iguales(x, y):
    if x["ppq"] != y["ppq"] or len(x["pistas"]) != len(y["pistas"]):
        return False
    distintas = 0
    for (na, oa), (nb, ob) in zip(x["pistas"], y["pistas"]):
        distintas += max(len(set(na) - set(nb)), len(set(nb) - set(na)))
        if len(oa) != len(ob):
            return False
        for (ta, ea), (tb, eb) in zip(oa, ob):
            if ta != tb:
                return False
            if ea != eb and not (ea[0][0] == eb[0][0] == "tempo" and abs(ea[0][1] - eb[0][1]) <= 2):
                return False
    if distintas:
        print(f"{distintas} notas distintas (se admiten {MAX})")
    return distintas <= MAX


a, b = resumen(sys.argv[1]), resumen(sys.argv[2])
ok = iguales(a, b)
if not ok:
    for i, (pa, pb) in enumerate(zip(a["pistas"], b["pistas"])):
        if pa[0] != pb[0]:
            print(f"pista {i}: notas distintas ({len(pa[0])} / {len(pb[0])})")
            for x, y in zip(pa[0], pb[0]):
                if x != y:
                    print("  ", x, y)
                    break
        if pa[1] != pb[1]:
            print(f"pista {i}: eventos distintos ({len(pa[1])} / {len(pb[1])})")
            for x, y in zip(pa[1], pb[1]):
                if x != y:
                    print("  ", x, y)
                    break
    if len(a["pistas"]) != len(b["pistas"]):
        print("número de pistas distinto")
print("iguales" if ok else "DISTINTOS")
sys.exit(0 if ok else 1)
