#!/bin/sh
# instalar-linux.sh
# Instala o actualiza MIDI Score Recording Session en Debian, Ubuntu y derivados (64 bits): descarga el
# .deb de la página, comprueba que llega entero (sha256) y lo instala con apt. Al instalar deja activadas
# las actualizaciones automáticas (un temporizador de systemd que mira una vez al día si hay versión nueva
# y, si la hay, la instala). En la página se publica como dl/linux/instalar.sh; el paquete lo trae como
# /opt/midi-score-recording-session/actualizar.sh, que es lo que usa el temporizador.
#
#   Instalar:               wget -qO- https://enderhugin.github.io/MIDIScoreRecordingSession/dl/linux/instalar.sh | sudo sh
#   Sin actualizar solo:    wget -qO- https://enderhugin.github.io/MIDIScoreRecordingSession/dl/linux/instalar.sh | sudo sh -s -- --sin-actualizaciones
#   Quitar las automáticas: sudo systemctl disable --now midi-score-recording-session-actualizar.timer
set -eu

BASE="${MSRS_BASE:-https://enderhugin.github.io/MIDIScoreRecordingSession/dl/linux}"
PKG=midi-score-recording-session
TIMER=$PKG-actualizar.timer
AUTO=1      # activar las actualizaciones automáticas
TIMED=0     # lo lanza el temporizador: solo si hay versión nueva, y sin tocar el temporizador
for a in "$@"; do
    case "$a" in
        --sin-actualizaciones) AUTO=0 ;;
        --temporizador) TIMED=1; AUTO=0 ;;
    esac
done

say() { [ "$TIMED" = 1 ] || echo "$@"; }
fail() { echo "$@" >&2; exit 1; }

[ "$(id -u)" = 0 ] || fail "Hay que ejecutarlo con sudo (o como root)."
command -v apt-get >/dev/null 2>&1 && command -v dpkg >/dev/null 2>&1 || fail "Este instalador es para Debian, Ubuntu y derivados (con apt)."
ARCH=$(dpkg --print-architecture)
[ "$ARCH" = amd64 ] || fail "Solo hay paquete para equipos de 64 bits (amd64); este es $ARCH."

fetch() {
    if command -v wget >/dev/null 2>&1; then wget -qO "$2" "$1"
    elif command -v curl >/dev/null 2>&1; then curl -fsSL -o "$2" "$1"
    else fail "Hace falta wget o curl para descargar."
    fi
}

TMP=$(mktemp -d)
trap 'rm -rf "$TMP"' EXIT
chmod 755 "$TMP" # (apt lee el .deb con su propio usuario)

# La última versión publicada: version=, archivo= y sha256= (una por línea)
fetch "$BASE/ultima.txt" "$TMP/ultima.txt" || fail "No se pudo consultar la última versión ($BASE/ultima.txt). ¿Hay conexión?"
LATEST=$(sed -n 's/^version=//p' "$TMP/ultima.txt" | head -n 1)
FILE=$(sed -n 's/^archivo=//p' "$TMP/ultima.txt" | head -n 1)
SHA=$(sed -n 's/^sha256=//p' "$TMP/ultima.txt" | head -n 1)
case "$FILE" in *[!A-Za-z0-9._+-]*|"") fail "Respuesta inesperada de la página (archivo)." ;; esac
[ -n "$LATEST" ] && [ -n "$SHA" ] || fail "Respuesta inesperada de la página."

INSTALLED=$(dpkg-query -W -f='${Version}' "$PKG" 2>/dev/null || true)
if [ -n "$INSTALLED" ] && ! dpkg --compare-versions "$LATEST" gt "$INSTALLED"; then
    say "MIDI Score Recording Session $INSTALLED ya es la última versión."
else
    if [ -n "$INSTALLED" ]; then
        echo "Actualizando MIDI Score Recording Session de $INSTALLED a $LATEST..."
    else
        echo "Descargando MIDI Score Recording Session $LATEST..."
    fi
    fetch "$BASE/$FILE" "$TMP/$FILE" || fail "No se pudo descargar $BASE/$FILE."
    chmod 644 "$TMP/$FILE"
    echo "$SHA  $TMP/$FILE" | sha256sum -c --status - || fail "El archivo descargado no llegó entero (no coincide su sha256): no se instala."
    DEBIAN_FRONTEND=noninteractive apt-get install -y -q "$TMP/$FILE"
    echo "Instalada la versión $LATEST."
fi

if [ "$AUTO" = 1 ]; then
    if command -v systemctl >/dev/null 2>&1 && [ -d /run/systemd/system ]; then
        systemctl daemon-reload
        systemctl enable --now "$TIMER" >/dev/null 2>&1 && \
            echo "Actualizaciones automáticas: activadas (una vez al día; solo si hay versión nueva). Para quitarlas: sudo systemctl disable --now $TIMER" || \
            echo "No se pudieron activar las actualizaciones automáticas: para actualizar, vuelve a ejecutar este instalador."
    else
        echo "(Este sistema no usa systemd: para actualizar, vuelve a ejecutar este instalador.)"
    fi
fi
say "Listo: MIDI Score Recording Session está en el menú de aplicaciones."
