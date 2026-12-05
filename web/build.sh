#!/usr/bin/env bash
# build.sh
# Compila la versión web. Necesita Emscripten 3.1.64 activo (source emsdk_env.sh).
#   web/build.sh [carpeta-de-salida]
# Descarga JUCE 8.0.4 y shine 3.1.1 si no se le dan con JUCE_SRC / SHINE_SRC, copia JUCE,
# le pone la capa de navegador (web/patch_juce.py) y compila.
set -euo pipefail
here="$(cd "$(dirname "$0")" && pwd)"
out="${1:-$here/../build-web}"
work="${WORK:-$out/_deps}"
mkdir -p "$work"
if [ -z "${JUCE_SRC:-}" ]; then
  JUCE_SRC="$work/JUCE-src"
  [ -d "$JUCE_SRC" ] || git clone -q --depth 1 -b 8.0.4 https://github.com/juce-framework/JUCE.git "$JUCE_SRC"
fi
if [ -z "${SHINE_SRC:-}" ]; then
  SHINE_SRC="$work/shine"
  [ -d "$SHINE_SRC" ] || git clone -q --depth 1 -b 3.1.1 https://github.com/toots/shine.git "$SHINE_SRC"
fi
rm -rf "$work/JUCE-web"
cp -r "$JUCE_SRC" "$work/JUCE-web"
python3 "$here/patch_juce.py" "$work/JUCE-web"
emcmake cmake -S "$here" -B "$out" -G Ninja -DCMAKE_BUILD_TYPE=Release \
  -DJUCE_DIR="$work/JUCE-web" -DSHINE_DIR="$SHINE_SRC"
cmake --build "$out"
echo "Versión web en $out (index.html, MIDIScoreRecordingSession.js/.wasm)"
