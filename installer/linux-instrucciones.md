<!-- linux-instrucciones.md -->
# Instalar MIDI Score Recording Session en Debian, sin conexión

Versión __VERSION__ · Debian 12 (bookworm) o 13 (trixie), de 64 bits (amd64), con escritorio.

Para comprobar que el equipo es de 64 bits, en una terminal: `dpkg --print-architecture` tiene que decir `amd64`.

## 1. En un equipo con internet: descargar

Desde https://enderhugin.github.io/MIDIScoreRecordingSession/dl/linux/ descarga:

- `midi-score-recording-session___VERSION___amd64.deb`: el programa, con los sonidos realistas (GeneralUser GS).
- `midi-score-recording-session-transcripcion___VERSION___amd64.deb` (opcional): para pasar grabaciones de piano a partitura sin conexión.
- Estas instrucciones (`INSTALAR.md`), para tenerlas a mano en el Debian.

Cópialos a un USB.

## 2. En el Debian, sin conexión: instalar

1. Copia los archivos del USB a una carpeta, por ejemplo `Descargas`.
2. Abre una terminal en esa carpeta (en el gestor de archivos, botón derecho › «Abrir en una terminal»; o `cd ~/Descargas`).
3. Instala los dos paquetes con una sola orden (te pedirá tu contraseña):

```
sudo apt install ./midi-score-recording-session___VERSION___amd64.deb ./midi-score-recording-session-transcripcion___VERSION___amd64.deb
```

Si no usas `sudo` (Debian lo deja sin configurar si pusiste contraseña de root al instalar), con la contraseña de root:

```
su -c 'apt install ./midi-score-recording-session___VERSION___amd64.deb ./midi-score-recording-session-transcripcion___VERSION___amd64.deb'
```

Sin conexión, `apt` solo usa lo que ya hay en el equipo. El programa necesita lo que trae cualquier Debian con escritorio (el sonido ALSA, las fuentes y X11), así que no tiene que descargar nada. Si aun así dice «dependencias incumplidas» o «no se puede descargar», falta alguna biblioteca del sistema: anota los nombres que dice y descárgalos en el otro equipo desde https://packages.debian.org (en la página de cada paquete, «Descargar» › amd64), y luego instálalos junto con los dos `.deb` en la misma orden.

## 3. Abrir

- En el menú de aplicaciones: **MIDI Score Recording Session**.
- O en una terminal: `midi-score-recording-session`
- Las obras (`.session`) se abren con doble clic; los MIDI, con botón derecho › «Abrir con».

El programa se instala en `/opt/midi-score-recording-session`.

## 4. El sonido y el teclado MIDI

En **Configuración › Dispositivos de audio y MIDI**:

- **Output**: la tarjeta de sonido. Si una sale ocupada o no suena, prueba otra de la lista (con PipeWire o PulseAudio, la que dice `default` o `pipewire` pasa por el sonido del sistema).
- **Active MIDI inputs**: marca el teclado MIDI (por USB se ve al conectarlo).
- Abajo, «Lo que llega por MIDI» dice si llegan las teclas.

Si no aparece ninguna tarjeta o ningún teclado, añade tu usuario al grupo `audio` y vuelve a entrar en la sesión:

```
sudo adduser $USER audio
```

## 5. Qué funciona sin conexión

Todo el programa: la partitura, grabar y tocar, el mezclador, los sonidos (los internos y los realistas), los plugins VST3 que tengas instalados (en `~/.vst3` o `/usr/lib/vst3`), abrir y guardar, exportar MIDI, audio (WAV, MP3) y la partitura en PDF, y pasar grabaciones de piano a partitura (si instalaste el segundo paquete).

Necesita conexión: la nube (Social: publicar, Explorar, la cuenta), las sesiones en directo y la versión web. Mandar el sonido a la tele (Chromecast, DLNA) necesita la red de casa, no internet. «Partitura desde foto o PDF» necesita Audiveris, que no viene incluido.

En Linux el programa no se actualiza solo: para actualizar, descarga los `.deb` nuevos e instálalos con la misma orden del paso 2.

## 6. Tus archivos y desinstalar

Tus ajustes, temas y guardados automáticos están en la carpeta `~/MIDIScoreRecordingSession`. Desinstalar no los borra:

```
sudo apt remove midi-score-recording-session midi-score-recording-session-transcripcion
```
