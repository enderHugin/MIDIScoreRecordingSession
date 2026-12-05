# make_test_piece.py
"""Una pieza de piano de prueba (vals en Si menor, 3/4, con anacrusa, pedal y algo de rubato)
para comprobar la transcripción: se toca con el SoundFont y se transcribe."""
import sys
import mido

PPQ = 480
mid = mido.MidiFile(ticks_per_beat=PPQ)
t = mido.MidiTrack()
mid.tracks.append(t)
t.append(mido.MetaMessage("time_signature", numerator=3, denominator=4, time=0))
t.append(mido.MetaMessage("key_signature", key="Bm", time=0))
ev = []
def nota(inicio, dur, pitch, vel):
    ev.append((inicio, 1, mido.Message("note_on", note=pitch, velocity=vel)))
    ev.append((inicio + dur, 0, mido.Message("note_off", note=pitch, velocity=0)))
def pedal(inicio, fin):
    ev.append((inicio, 2, mido.Message("control_change", control=64, value=127)))
    ev.append((fin, 0, mido.Message("control_change", control=64, value=0)))

# acordes por compás (bajo, acorde) y melodía en corcheas/negras
armonia = [(47, [62, 66]), (42, [61, 64]), (47, [62, 66]), (43, [62, 67]),
           (40, [64, 67]), (42, [61, 66]), (47, [62, 66]), (42, [61, 64]),
           (43, [62, 67]), (40, [64, 67]), (42, [61, 64]), (47, [62, 66])] * 2
melodia = [  # (pulso relativo al compás en corcheas, duración en corcheas, nota)
    [(0, 2, 74), (2, 1, 73), (3, 1, 71), (4, 2, 73)],
    [(0, 3, 73), (3, 1, 71), (4, 2, 69)],
    [(0, 2, 71), (2, 2, 74), (4, 2, 78)],
    [(0, 4, 79), (4, 1, 78), (5, 1, 76)],
    [(0, 2, 76), (2, 2, 79), (4, 2, 76)],
    [(0, 3, 73), (3, 1, 76), (4, 2, 73)],
    [(0, 2, 74), (2, 1, 76), (3, 1, 78), (4, 2, 74)],
    [(0, 6, 73)],
    [(0, 2, 79), (2, 2, 78), (4, 2, 76)],
    [(0, 2, 76), (2, 2, 74), (4, 2, 73)],
    [(0, 2, 73), (2, 1, 71), (3, 1, 69), (4, 2, 73)],
    [(0, 6, 71)],
] * 2
compas = 3 * PPQ
anacrusa = PPQ  # un pulso antes
nota(0, PPQ // 2, 69, 70); nota(PPQ // 2, PPQ // 2, 71, 72)
for i, ((bajo, acorde), mel) in enumerate(zip(armonia, melodia)):
    c = anacrusa + i * compas
    nota(c, PPQ, bajo, 80)
    for p in acorde:
        nota(c + PPQ, PPQ - 40, p, 58)
        nota(c + 2 * PPQ, PPQ - 40, p, 54)
    for (o, d, p) in mel:
        nota(c + o * PPQ // 2, d * PPQ // 2 - 20, p, 84 if o == 0 else 74)
    pedal(c + 10, c + compas - 30)
ev.sort(key=lambda e: (e[0], e[1]))
ahora = 0
tempo_base = 500000  # 120 negras/min
t.append(mido.MetaMessage("set_tempo", tempo=tempo_base, time=0))
for tk, _, msg in ev:
    t.append(msg.copy(time=tk - ahora))
    ahora = tk
mid.save(sys.argv[1] if len(sys.argv) > 1 else "pieza_prueba.mid")
