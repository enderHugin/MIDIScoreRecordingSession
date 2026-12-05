# export_onnx.py
"""
Exporta Transkun 2.0 (Yujia Yan, licencia MIT) a ONNX para usarlo desde C++ y desde el navegador,
sin Python ni PyTorch.

Uso:  python export_onnx.py <carpeta de salida>

Se parte en tres modelos, para que quepa en la memoria de una tableta:
  transkun-backbone.onnx  features [1,T,229,6]   -> ctx [90,T,256]
  transkun-pairs.onnx     ctx [N,T,256]          -> S [N,T,T]   (S[e,b]: puntuación del intervalo b..e; la diagonal, la de un solo cuadro)
  transkun-heads.onnx     attr [M,768]           -> vel [M,128], of [M,4]
y unas tablas para la parte que hace el programa (ventanas, banco mel, constantes):
  transkun-frontend.bin   float32: ventanas [6,4096], luego freq2mels [2049,229]
  transkun.json           tamaños y parámetros
T es fijo: 691 cuadros (16 s a 44,1 kHz con salto de 1024).
"""
import importlib.resources as ir
import json
import math
import os
import sys

import numpy as np
import torch
import torch.nn as nn
import moduleconf


def cargar():
    base = ir.files("transkun") / "pretrained"
    conf = moduleconf.parseFromFile(str(base / "2.0.conf"))
    TransKun = conf["Model"].module.TransKun
    modelo = TransKun(conf=conf["Model"].config)
    ck = torch.load(str(base / "2.0.pt"), map_location="cpu")
    modelo.load_state_dict(ck["best_state_dict"] if "best_state_dict" in ck else ck["state_dict"], strict=False)
    modelo.eval()
    modelo.backbone.useGradientCheckpoint = False  # solo sirve para entrenar (y no se puede exportar)
    return modelo, conf["Model"].config


class Backbone(nn.Module):
    def __init__(self, m):
        super().__init__()
        self.m = m
        self.register_buffer("idx", torch.tensor(m.targetMIDIPitch))

    def forward(self, feats):
        return self.m.backbone(feats, outputIndices=self.idx)[0]     # [90,T,256]


class Pairs(nn.Module):
    """ScaledInnerProductIntervalScorer de Transkun, por grupos de notas (para no llenar la memoria)."""
    def __init__(self, m, T):
        super().__init__()
        self.map = m.scorer.map
        self.size = m.scorer.size * m.scorer.expansionFactor
        i = torch.arange(T)
        self.register_buffer("len", (i.unsqueeze(-1) - i.unsqueeze(0)).abs().float())
        self.register_buffer("eye", torch.eye(T))

    def forward(self, ctx):
        q, k, diag = self.map(ctx).split([self.size, self.size, 1], dim=-1)
        q = q / math.sqrt(self.size)
        S = torch.matmul(q, k.transpose(-1, -2)) * self.len
        return S + self.eye * diag          # diag [N,T,1] -> en la diagonal


class Heads(nn.Module):
    def __init__(self, m):
        super().__init__()
        self.vel = m.velocityPredictor
        self.of = m.refinedOFPredictor

    def forward(self, attr):
        return self.vel(attr), self.of(attr)


def main():
    out = sys.argv[1] if len(sys.argv) > 1 else "transkun-onnx"
    os.makedirs(out, exist_ok=True)
    torch.set_grad_enabled(False)
    m, conf = cargar()

    seg = math.ceil(conf.segmentSizeInSecond * conf.fs)
    T = math.ceil(seg / conf.hopSize) + 1
    nSym = len(m.targetMIDIPitch)
    D = m.scorer.size * m.scorer.expansionFactor
    nCh = m.framewiseFeatureExtractor.nChannel
    nMels = m.framewiseFeatureExtractor.outputDim

    feats = torch.randn(1, T, nMels, nCh)
    torch.onnx.export(Backbone(m), (feats,), os.path.join(out, "transkun-backbone.onnx"),
                      input_names=["features"], output_names=["ctx"],
                      opset_version=17, dynamo=False)
    chunk = 10
    ctx = torch.randn(chunk, T, D)
    torch.onnx.export(Pairs(m, T), (ctx,), os.path.join(out, "transkun-pairs.onnx"),
                      input_names=["ctx"], output_names=["S"],
                      dynamic_axes={"ctx": {0: "n"}, "S": {0: "n"}},
                      opset_version=17, dynamo=False)
    attr = torch.randn(5, 3 * D)
    torch.onnx.export(Heads(m), (attr,), os.path.join(out, "transkun-heads.onnx"),
                      input_names=["attr"], output_names=["vel", "of"],
                      dynamic_axes={"attr": {0: "m"}, "vel": {0: "m"}, "of": {0: "m"}},
                      opset_version=17, dynamo=False)

    spec = m.framewiseFeatureExtractor.spectrogramExtractor
    wins = torch.cat([spec.win.unsqueeze(0), spec.winGen.get().t()], dim=0) if spec.nExtraWins > 0 else spec.win.unsqueeze(0)
    freq2mels = m.framewiseFeatureExtractor.freq2mels
    with open(os.path.join(out, "transkun-frontend.bin"), "wb") as f:
        f.write(wins.float().numpy().astype("<f4").tobytes())
        f.write(freq2mels.float().numpy().astype("<f4").tobytes())

    info = {
        "fs": conf.fs, "hopSize": conf.hopSize, "windowSize": conf.windowSize,
        "segmentSizeInSecond": conf.segmentSizeInSecond, "segmentHopSizeInSecond": conf.segmentHopSizeInSecond,
        "frames": T, "nMels": nMels, "nChannels": nCh, "nSymbols": nSym, "ctxSize": D,
        "pairsChunk": chunk, "symbols": m.targetMIDIPitch,
        "logEps": m.framewiseFeatureExtractor.eps,
        "origen": "Transkun 2.0 (https://github.com/Yujia-Yan/Transkun), MIT, Yujia Yan",
    }
    with open(os.path.join(out, "transkun.json"), "w") as f:
        json.dump(info, f, indent=1)
    print("listo:", out, T, "cuadros")


if __name__ == "__main__":
    main()
