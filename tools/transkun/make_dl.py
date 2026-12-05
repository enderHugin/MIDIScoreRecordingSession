# make_dl.py
"""
Junta lo que se publica en la página para transcribir piano (dl/transkun/):
  - el modelo exportado (export_onnx.py) y la licencia de Transkun,
  - ONNX Runtime para el escritorio (win-x64/onnxruntime.dll, linux-x64/libonnxruntime.so),
  - onnxruntime-web para la web (web/ort.wasm.min.js y su WebAssembly),
  - manifest.json con el tamaño y el SHA-256 de cada archivo (el programa compara antes de descargar).

Uso: python make_dl.py --onnx transkun-onnx --out _site/dl/transkun
        [--ort-web node_modules/onnxruntime-web/dist] [--ort-win onnxruntime.dll] [--ort-linux libonnxruntime.so]
        [--ort-license LICENSE]
"""
import argparse
import hashlib
import json
import os
import shutil


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--onnx", required=True)
    ap.add_argument("--out", required=True)
    ap.add_argument("--ort-web")
    ap.add_argument("--ort-win")
    ap.add_argument("--ort-linux")
    ap.add_argument("--ort-license")
    a = ap.parse_args()
    os.makedirs(a.out, exist_ok=True)
    copias = {}
    for f in ("transkun.json", "transkun-frontend.bin", "transkun-backbone.onnx", "transkun-pairs.onnx",
              "transkun-heads.onnx", "LICENSE-transkun.txt"):
        copias[f] = os.path.join(a.onnx, f)
    if a.ort_win:
        copias["win-x64/onnxruntime.dll"] = a.ort_win
    if a.ort_linux:
        copias["linux-x64/libonnxruntime.so"] = a.ort_linux
    if a.ort_web:
        for f in ("ort.wasm.min.js", "ort-wasm-simd-threaded.mjs", "ort-wasm-simd-threaded.wasm"):
            copias["web/" + f] = os.path.join(a.ort_web, f)
    if a.ort_license:
        copias["LICENSE-onnxruntime.txt"] = a.ort_license
    manifest = {}
    for destino, origen in copias.items():
        ruta = os.path.join(a.out, destino)
        os.makedirs(os.path.dirname(ruta), exist_ok=True)
        shutil.copyfile(origen, ruta)
        h = hashlib.sha256(open(ruta, "rb").read()).hexdigest()
        manifest[destino] = {"size": os.path.getsize(ruta), "sha256": h}
    with open(os.path.join(a.out, "manifest.json"), "w") as f:
        json.dump(manifest, f, indent=1)
    total = sum(v["size"] for v in manifest.values())
    print(f"dl/transkun: {len(manifest)} archivos, {total / 1e6:.1f} MB")


if __name__ == "__main__":
    main()
