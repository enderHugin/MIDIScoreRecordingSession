# make_deb.sh
# Empaqueta MIDI Score Recording Session para Debian (12 y 13, amd64) en un solo .deb que se instala sin
# conexión, con todo: el programa, los sonidos realistas (GeneralUser GS) y el modelo para pasar
# grabaciones de piano a partitura (Transkun y ONNX Runtime):
#   midi-score-recording-session_<versión>_amd64.deb
# Uso: tools/make_deb.sh <ejecutable> <GeneralUser-GS.sf2> <carpeta dl-transkun> <carpeta de salida>
# (dl-transkun: la que publica la página en dl/transkun/, con linux-x64/libonnxruntime.so)
set -euo pipefail

EXE=$1; SF2=$2; TK=$3; OUT=$4
ROOT=$(cd "$(dirname "$0")/.." && pwd)
VERSION=$(tr -d '[:space:]' < "$ROOT/VERSION")
PKG=midi-score-recording-session
OPT=/opt/$PKG
ARCH=amd64
MAINT="enderHugin <enderHugin@users.noreply.github.com>"
HOME_URL="https://enderhugin.github.io/MIDIScoreRecordingSession/"
mkdir -p "$OUT"
WORK=$(mktemp -d)
trap 'rm -rf "$WORK"' EXIT

installed_size() { du -sk --exclude=DEBIAN "$1" | cut -f1; }

#-------------------------------------------------------------------------------------------------
# El programa, con los sonidos realistas (GeneralUser GS)
P=$WORK/$PKG
install -d "$P/DEBIAN" "$P$OPT/sonidos" "$P$OPT/transkun" "$P/usr/bin" "$P/usr/share/applications" "$P/usr/lib/systemd/system" \
           "$P/usr/share/icons/hicolor/256x256/apps" "$P/usr/share/mime/packages" "$P/usr/share/doc/$PKG"
install -m 755 "$EXE" "$P$OPT/MIDIScoreRecordingSession"
strip --strip-unneeded "$P$OPT/MIDIScoreRecordingSession" 2>/dev/null || true
install -m 644 "$SF2" "$P$OPT/sonidos/GeneralUser-GS.sf2"
SF2_LIC=$(dirname "$SF2")/documentation/LICENSE.txt
[ -f "$SF2_LIC" ] && install -m 644 "$SF2_LIC" "$P$OPT/sonidos/LICENCIA-GeneralUser-GS.txt"
echo "$VERSION" > "$P$OPT/VERSION"
install -m 644 "$ROOT/LICENSE" "$P$OPT/LICENSE.txt"
install -m 644 "$ROOT/NOVEDADES.md" "$P$OPT/NOVEDADES.md"
install -m 644 "$ROOT/resources/fonts/OFL.txt" "$P$OPT/LICENCIA-FUENTE-BRAVURA.txt"
# (un lanzador, no un enlace: así el programa se ve en /opt y encuentra a su lado los sonidos y el modelo)
printf '#!/bin/sh\nexec %s/MIDIScoreRecordingSession "$@"\n' "$OPT" > "$P/usr/bin/$PKG"
chmod 755 "$P/usr/bin/$PKG"
install -m 644 "$ROOT/resources/icon.png" "$P/usr/share/icons/hicolor/256x256/apps/$PKG.png"

# En el menú de aplicaciones; abre las obras (.session) con doble clic y aparece en «Abrir con» para los MIDI
cat > "$P/usr/share/applications/$PKG.desktop" <<EOF
[Desktop Entry]
Type=Application
Name=MIDI Score Recording Session
GenericName=Secuenciador MIDI con partitura
Comment=Escribir, grabar y tocar música en partitura (al estilo de Midisoft Recording Session)
Exec=$PKG %F
Icon=$PKG
Terminal=false
Categories=AudioVideo;Audio;Midi;Music;
MimeType=application/x-midi-score-session;audio/midi;audio/x-midi;
Keywords=MIDI;partitura;score;secuenciador;Midisoft;
EOF

cat > "$P/usr/share/mime/packages/$PKG.xml" <<EOF
<?xml version="1.0" encoding="UTF-8"?>
<mime-info xmlns="http://www.freedesktop.org/standards/shared-mime-info">
  <mime-type type="application/x-midi-score-session">
    <comment>Obra de MIDI Score Recording Session</comment>
    <icon name="$PKG"/>
    <glob pattern="*.session"/>
  </mime-type>
</mime-info>
EOF

cat > "$P/usr/share/doc/$PKG/copyright" <<EOF
MIDI Score Recording Session $VERSION
Código fuente: https://github.com/enderHugin/MIDIScoreRecordingSession
Licencias, en $OPT: LICENSE.txt (el programa), LICENCIA-FUENTE-BRAVURA.txt (la fuente musical, SIL OFL),
sonidos/LICENCIA-GeneralUser-GS.txt (los sonidos realistas), transkun/LICENSE-transkun.txt (Transkun,
Yujia Yan, MIT) y transkun/LICENSE-onnxruntime.txt (ONNX Runtime, Microsoft, MIT).
EOF
sed -e "s/__VERSION__/$VERSION/g" -e "1s/linux-instrucciones.md/INSTALAR.md/" "$ROOT/installer/linux-instrucciones.md" > "$P/usr/share/doc/$PKG/INSTALAR.md"

# Actualizar solo (si se quiere): el mismo script que instala desde la página (dl/linux/instalar.sh), y un
# temporizador de systemd que lo lanza una vez al día. Viene apagado: lo enciende ese instalador (o
# «sudo systemctl enable --now midi-score-recording-session-actualizar.timer»)
install -m 755 "$ROOT/installer/instalar-linux.sh" "$P$OPT/actualizar.sh"
cat > "$P/usr/lib/systemd/system/$PKG-actualizar.service" <<EOF
[Unit]
Description=Actualizar MIDI Score Recording Session (si hay versión nueva)
Wants=network-online.target
After=network-online.target

[Service]
Type=oneshot
ExecStart=$OPT/actualizar.sh --temporizador
EOF
cat > "$P/usr/lib/systemd/system/$PKG-actualizar.timer" <<EOF
[Unit]
Description=Mirar una vez al día si hay versión nueva de MIDI Score Recording Session

[Timer]
OnBootSec=15min
OnCalendar=daily
RandomizedDelaySec=1h
Persistent=true

[Install]
WantedBy=timers.target
EOF
# Que el propio programa pueda actualizarse sin pedir la contraseña: cualquier usuario del equipo puede
# arrancar este servicio, y nada más (ni pararlo ni otros). El servicio no admite argumentos: solo instala la
# versión publicada en la página si es más nueva, comprobando su huella
install -d "$P/usr/share/polkit-1/rules.d"
cat > "$P/usr/share/polkit-1/rules.d/50-$PKG.rules" <<EOF
// 50-$PKG.rules
polkit.addRule(function(action, subject) {
    if (action.id == "org.freedesktop.systemd1.manage-units" &&
        action.lookup("unit") == "$PKG-actualizar.service" &&
        action.lookup("verb") == "start")
        return polkit.Result.YES;
});
EOF
printf '#!/bin/sh\nset -e\nif [ -d /run/systemd/system ]; then\n    systemctl daemon-reload >/dev/null 2>&1 || true\nfi\n' > "$P/DEBIAN/postinst"
chmod 755 "$P/DEBIAN/postinst"
# Al desinstalar, el temporizador se apaga (si estaba encendido)
printf '#!/bin/sh\nset -e\nif [ "$1" = remove ] && command -v systemctl >/dev/null 2>&1; then\n    systemctl disable --now %s-actualizar.timer >/dev/null 2>&1 || true\nfi\n' "$PKG" > "$P/DEBIAN/prerm"
chmod 755 "$P/DEBIAN/prerm"

# La transcripción de piano (Transkun + ONNX Runtime), con el nombre que usa el programa en la carpeta
# del modelo: la copia a la de cada usuario la primera vez, sin descargar nada
for f in transkun.json transkun-frontend.bin transkun-backbone.onnx transkun-pairs.onnx transkun-heads.onnx LICENSE-transkun.txt; do
    install -m 644 "$TK/$f" "$P$OPT/transkun/$f"
done
install -m 644 "$TK/linux-x64/libonnxruntime.so" "$P$OPT/transkun/libonnxruntime.so"
[ -f "$TK/LICENSE-onnxruntime.txt" ] && install -m 644 "$TK/LICENSE-onnxruntime.txt" "$P$OPT/transkun/LICENSE-onnxruntime.txt"

# Lo que usa del sistema: lo trae cualquier Debian con escritorio (ALSA, fuentes, X11). En Debian 13
# la biblioteca de ALSA se llama libasound2t64. Para internet (GitHub, Social), libcurl, que se busca al
# usarla: recomendada, no obligatoria (sin ella se instala y funciona todo lo demás, también sin red)
cat > "$P/DEBIAN/control" <<EOF
Package: $PKG
Version: $VERSION
Architecture: $ARCH
Maintainer: $MAINT
Installed-Size: $(installed_size "$P")
Depends: libc6 (>= 2.36), libstdc++6 (>= 12), libgcc-s1, libasound2 | libasound2t64, libfreetype6, libfontconfig1, libx11-6, libxext6, libxrandr2, libxinerama1, libxcursor1
Recommends: libcurl3-gnutls | libcurl3t64-gnutls | libcurl4 | libcurl4t64, ca-certificates, polkitd
Conflicts: $PKG-transcripcion
Replaces: $PKG-transcripcion
Section: sound
Priority: optional
Homepage: $HOME_URL
Description: secuenciador MIDI con partitura, al estilo de Midisoft Recording Session
 Escribe, graba y toca música en partitura: mezclador, plugins VST3, teclado MIDI,
 sonidos General MIDI realistas (GeneralUser GS, incluidos), dinámicas y tempo leídos
 de lo tocado, pasar grabaciones de piano a partitura (Transkun, incluido), exportar
 a MIDI, audio y PDF. Funciona sin conexión; la nube (Social) necesita internet.
EOF
dpkg-deb --build --root-owner-group -Zxz "$P" "$OUT/${PKG}_${VERSION}_${ARCH}.deb"

ls -la "$OUT"
