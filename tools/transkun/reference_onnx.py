# reference_onnx.py
"""
Transkun con los modelos ONNX y todo lo demás en numpy: es la especificación que sigue la versión
en C++ del programa (src/transcribe/). Sirve para comprobar que la exportación da lo mismo que el
Transkun original.

Uso:  python reference_onnx.py <carpeta onnx> <audio.wav> [salida.json]
"""
import json
import math
import sys

import numpy as np
import onnxruntime as ort
import soundfile as sf


class Transkun:
    def __init__(self, carpeta):
        self.info = json.load(open(f"{carpeta}/transkun.json"))
        i = self.info
        raw = np.fromfile(f"{carpeta}/transkun-frontend.bin", dtype="<f4")
        nw = i["nChannels"] * i["windowSize"]
        self.wins = raw[:nw].reshape(i["nChannels"], i["windowSize"])
        self.freq2mels = raw[nw:].reshape(i["windowSize"] // 2 + 1, i["nMels"])
        opt = ort.SessionOptions()
        self.backbone = ort.InferenceSession(f"{carpeta}/transkun-backbone.onnx", opt)
        self.pairs = ort.InferenceSession(f"{carpeta}/transkun-pairs.onnx", opt)
        self.heads = ort.InferenceSession(f"{carpeta}/transkun-heads.onnx", opt)

    # --- parte delantera -------------------------------------------------------------
    def features(self, seg):
        """seg: [canales, muestras] de un trozo (ya rellenado a su tamaño). -> [1,T,229,6]"""
        i = self.info
        hop, win = i["hopSize"], i["windowSize"]
        n = seg.shape[-1]
        nFrame = math.ceil(n / hop) + 1
        lPad = win // 2
        rPad = (nFrame - 1) * hop + win // 2 - n
        x = np.pad(seg, ((0, 0), (lPad, rPad)))
        idx = np.arange(nFrame)[:, None] * hop + np.arange(win)[None, :]
        frames = x[:, idx]                                   # [ch, T, win]
        mean = frames.mean()
        std = frames.std(ddof=1)
        frames = (frames - mean) / (std + 1e-8)
        spec = np.fft.rfft(frames[:, :, None, :] * self.wins[None, None], norm="ortho")  # [ch,T,6,F]
        power = (np.abs(spec) ** 2).mean(axis=0)             # [T,6,F]
        mel = power @ self.freq2mels                         # [T,6,229]
        eps = i["logEps"]
        mel = (np.log(mel + eps) - math.log(eps)) / (-math.log(eps))
        return mel.transpose(0, 2, 1)[None].astype(np.float32)   # [1,T,229,6]

    # --- semi-CRF ---------------------------------------------------------------------
    @staticmethod
    def viterbi_backward(S, diag, start):
        """S: [T,T] con S[e,b] (e>b) = puntuación del intervalo b..e; diag: [T] (intervalo de un cuadro).
        Devuelve los intervalos (b, e) desde 'start'."""
        T = S.shape[0]
        q = np.zeros(T)
        ptr = np.zeros(T, dtype=np.int64)    # ptr[b] = e elegido (o -1 = saltar)
        q[T - 1] = diag[T - 1] if diag[T - 1] > 0 else 0.0
        for b in range(T - 2, -1, -1):
            # saltar: q[b+1] (+0, la puntuación del ruido es 0); intervalo b..e: q[e] + S[e,b]
            cand = q[b + 1:] + S[b + 1:, b]
            e = int(np.argmax(cand))
            best = cand[e]
            skip = q[b + 1]
            # en caso de empate, torch.max se queda con el primero: el salto va primero
            if skip >= best:
                q[b] = skip
                ptr[b] = -1
            else:
                q[b] = best
                ptr[b] = b + 1 + e
            if diag[b] > 0:
                q[b] += diag[b]
        out = []
        j = start
        while j < T - 1:
            if diag[j] > 0:
                out.append((j, j))
            if ptr[j] < 0:
                j += 1
            else:
                out.append((j, int(ptr[j])))
                j = int(ptr[j])
        if diag[T - 1] > 0:
            out.append((T - 1, T - 1))
        return out

    # --- un trozo -------------------------------------------------------------------------
    def segment(self, seg, startPos, lastFrameIdx):
        i = self.info
        feats = self.features(seg)
        ctx = self.backbone.run(None, {"features": feats})[0]
        nSym, T = ctx.shape[0], ctx.shape[1]
        chunk = i["pairsChunk"]
        paths = []
        for c0 in range(0, nSym, chunk):
            S = self.pairs.run(None, {"ctx": ctx[c0:c0 + chunk]})[0]
            for s in range(S.shape[0]):
                Sd = S[s].astype(np.float64)
                paths.append(self.viterbi_backward(Sd, np.diagonal(Sd).copy(), startPos[c0 + s]))
        attr, owner = [], []
        for p, path in enumerate(paths):
            for (a, b) in path:
                ca, cb = ctx[p, a], ctx[p, b]
                attr.append(np.concatenate([ca, cb, ca * cb]))
                owner.append(p)
        notes, lastP = [], []
        if not attr:
            return [], [0] * nSym
        vel, of = self.heads.run(None, {"attr": np.stack(attr).astype(np.float32)})
        velocity = vel.argmax(-1)
        ofv = of[:, :2].astype(np.float64)
        # media de la Bernoulli continua (como torch.distributions.ContinuousBernoulli)
        lam = 1.0 / (1.0 + np.exp(-ofv))
        inestable = (lam >= 0.499) & (lam <= 0.501)
        pc = np.where(inestable, 0.499, lam)
        mus = pc / (2 * pc - 1) + 1 / (np.log1p(-pc) - np.log(pc))
        xx = lam - 0.5
        mean = np.where(inestable, 0.5 + (1 / 3 + 16 / 45 * xx * xx) * xx, mus)
        ofValue = np.clip((mean - 0.5) / 0.99, -0.5, 0.5)
        presence = of[:, 2:] > 0
        frameDur = i["hopSize"] / i["fs"]
        n = 0
        for p, path in enumerate(paths):
            lastEnd = 0.0
            curLastP = 0
            for (a, b) in path:
                start = (a + ofValue[n, 0]) * frameDur
                end = (b + ofValue[n, 1]) * frameDur
                hasOnset = a > 0 or bool(presence[n, 0])
                hasOffset = b < lastFrameIdx or bool(presence[n, 1])
                start = max(start, lastEnd)
                end = max(end, start + 1e-8)
                lastEnd = end
                notes.append(dict(start=start, end=end, pitch=i["symbols"][p], velocity=int(velocity[n]),
                                  hasOnset=hasOnset, hasOffset=hasOffset))
                if hasOffset:
                    curLastP = b
                n += 1
            lastP.append(curLastP)
        notes.sort(key=lambda x: (x["start"], x["end"], x["pitch"]))
        return notes, lastP

    # --- la grabación entera ---------------------------------------------------------------
    def transcribe(self, audio):
        """audio: [muestras, canales] a 44,1 kHz"""
        i = self.info
        fs, hop = i["fs"], i["hopSize"]
        step_s, seg_s = i["segmentHopSizeInSecond"], i["segmentSizeInSecond"]
        x = audio.T.astype(np.float32)
        padBegin = seg_s - step_s
        pad = math.ceil(padBegin * fs)
        x = np.pad(x, ((0, 0), (pad, pad)))
        nSample = x.shape[-1]
        startFrame = math.floor(padBegin * fs / hop)
        startPos = [startFrame] * i["nSymbols"]
        stepSize = math.ceil(step_s * fs / hop) * hop
        segSize = math.ceil(seg_s * fs)
        lastFrameIdx = round(segSize / hop)
        byType = {}
        for s0 in range(0, nSample, stepSize):
            s1 = min(s0 + segSize, nSample)
            beginTime = s0 / fs - padBegin
            seg = x[:, s0:s1]
            if seg.shape[-1] < segSize:
                seg = np.pad(seg, ((0, 0), (0, segSize - seg.shape[-1])))
            ev, lastP = self.segment(seg, startPos, lastFrameIdx)
            startPos = [max(k - stepSize // hop, 0) for k in lastP]
            for e in ev:
                e["start"] += beginTime
                e["end"] += beginTime
                e["start"] = max(e["start"], 0.0)
                e["end"] = max(e["end"], e["start"])
            for e in ev:
                lst = byType.setdefault(e["pitch"], [])
                if lst:
                    last = lst[-1]
                    if e["start"] < last["end"]:
                        if e["hasOnset"]:
                            lst[-1] = e
                        else:
                            last["hasOffset"] = e["hasOffset"]
                            last["end"] = max(e["end"], last["end"])
                        continue
                if e["hasOnset"]:
                    lst.append(e)
        for lst in byType.values():
            if lst:
                lst[-1]["hasOffset"] = True
        evs = [e for lst in byType.values() for e in lst if e["hasOffset"]]
        # resolveOverlapping
        evs.sort(key=lambda x: (x["start"], x["end"], x["pitch"]))
        last = {}
        outl = []
        for e in evs:
            if e["pitch"] in last and outl[last[e["pitch"]]]["end"] > e["start"]:
                outl[last[e["pitch"]]]["end"] = e["start"]
            last[e["pitch"]] = len(outl)
            outl.append(e)
        outl.sort(key=lambda x: (x["start"], x["end"], x["pitch"]))
        return [e for e in outl if e["start"] < e["end"]]


if __name__ == "__main__":
    carpeta, ruta = sys.argv[1], sys.argv[2]
    y, sr = sf.read(ruta, dtype="float32", always_2d=True)
    if y.shape[1] == 1:
        y = np.repeat(y, 2, axis=1)
    assert sr == 44100, "convierte antes a 44,1 kHz"
    notas = Transkun(carpeta).transcribe(y)
    salida = sys.argv[3] if len(sys.argv) > 3 else None
    datos = [[n["start"], n["end"], n["pitch"], n["velocity"]] for n in notas]
    if salida:
        json.dump(datos, open(salida, "w"))
    print(len(notas), "notas")
