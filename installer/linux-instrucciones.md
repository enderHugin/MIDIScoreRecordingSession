<!-- linux-instrucciones.md -->
# Instalar MIDI Score Recording Session en Debian, sin conexión

Versión __VERSION__ · Debian 12 o 13, en un PC normal de 64 bits, con escritorio. Es un solo archivo y lleva todo: el programa, los sonidos realistas y la transcripción de piano.

## 1. En un equipo con internet

1. Descarga el archivo `midi-score-recording-session___VERSION___amd64.deb` desde https://enderhugin.github.io/MIDIScoreRecordingSession/dl/linux/
2. Cópialo a un USB.

## 2. En el Debian

1. Copia el archivo del USB a tu carpeta **Descargas**.
2. Haz **doble clic** en el archivo. Se abre el instalador de programas del escritorio (en GNOME se llama «Software»; en KDE, «Discover»).
3. Pulsa **Instalar** y escribe tu contraseña.

Si el doble clic no abre ningún instalador, o da un error, hazlo con la terminal. Es igual de rápido:

1. Abre «Terminal» desde el menú de aplicaciones.
2. Copia esta línea, pégala en la terminal (botón derecho › Pegar) y pulsa Intro. Primero entra en la carpeta Descargas y luego instala el archivo que hay en ella:

```
cd ~/Descargas && sudo apt install ./midi-score-recording-session___VERSION___amd64.deb
```

3. Escribe tu contraseña (al escribirla no se ve nada; es normal) y pulsa Intro. Si pregunta «¿Desea continuar?», escribe `s` y pulsa Intro.

Si dice **«fichero no admitido»** o «no existe», el archivo no está en esa carpeta (o tiene otro nombre). Mira qué hay con `ls ~/Descargas`; en un Debian en inglés la carpeta se llama `Downloads` (`cd ~/Downloads && ...`). Si el nombre es algo distinto (por ejemplo, con un `(1)` al final), escríbelo tal cual sale.

Si dice que tu usuario no puede usar `sudo`, usa esta otra línea, que pide la contraseña del administrador (root) en vez de la tuya:

```
cd ~/Descargas && su -c 'apt install ./midi-score-recording-session___VERSION___amd64.deb'
```

No necesita internet: el programa solo usa lo que ya trae cualquier Debian con escritorio. Si aun así dice «dependencias incumplidas», el mensaje dice qué biblioteca del sistema falta.

## Otra forma, si el Debian tiene internet: que lo haga todo solo

Descarga la última versión, comprueba que llega entera, la instala y deja activadas las **actualizaciones automáticas** (una vez al día mira si hay versión nueva y, si la hay, la instala sola).

**Con doble clic:**

1. Descarga `instalar-midi-score-recording-session.desktop` desde https://enderhugin.github.io/MIDIScoreRecordingSession/dl/linux/
2. Haz doble clic en él. Si el escritorio avisa de que es un «lanzador no fiable» o no confiable, elige **Ejecutar de todos modos** (en XFCE) o, con el botón derecho, **Permitir lanzar** (en GNOME).
3. Se abre una terminal: escribe tu contraseña y pulsa Intro (al escribirla no se ve nada; es normal). Al terminar, pulsa Intro para cerrarla.

**O con una línea en la terminal**, que hace lo mismo:

```
wget -qO- https://enderhugin.github.io/MIDIScoreRecordingSession/dl/linux/instalar.sh | sudo sh
```

- Para instalar sin activar las actualizaciones automáticas, añade `-s -- --sin-actualizaciones` al final.
- Para quitarlas después: `sudo systemctl disable --now midi-score-recording-session-actualizar.timer`
- Si lo instalaste con el archivo y quieres que se actualice solo: `sudo systemctl enable --now midi-score-recording-session-actualizar.timer`
- **Desde el programa, sin contraseña:** en *Actualizaciones* (o Ctrl+Mayús+Alt+F12, con la casilla «Vigilar sola, sin avisos») busca, instala y se reinicia, igual que en Windows. La contraseña solo se pide al instalarlo la primera vez.
- El script se puede leer antes de ejecutarlo: https://enderhugin.github.io/MIDIScoreRecordingSession/dl/linux/instalar.sh

## 3. Abrir

- En el menú de aplicaciones: **MIDI Score Recording Session**.
- Las obras (`.session`) se abren con doble clic; los MIDI, con botón derecho › «Abrir con».

## 4. El sonido y el teclado MIDI

En **Configuración › Dispositivos de audio y MIDI**:

- **Output**: la tarjeta de sonido. Si una no suena, prueba otra de la lista.
- **Active MIDI inputs**: marca el teclado MIDI (si es por USB, aparece al conectarlo).
- Abajo, «Lo que llega por MIDI» dice si llegan las teclas.

Si no aparece ninguna tarjeta o ningún teclado, en una terminal escribe esto, pulsa Intro, y luego cierra la sesión y vuelve a entrar:

```
sudo adduser $USER audio
```

## 5. Qué funciona sin conexión

Todo el programa: la partitura, grabar y tocar, el mezclador, los sonidos, los plugins VST3 que tengas instalados, abrir y guardar, exportar MIDI, audio y PDF, y pasar grabaciones de piano a partitura.

Necesita internet: la nube (Social: publicar, Explorar, la cuenta) y las sesiones en directo. «Partitura desde foto o PDF» necesita además Audiveris, que no viene incluido.

## 6. Actualizar y desinstalar

- **Actualizar**: descarga el archivo nuevo e instálalo igual que el primero; o, con internet, en el programa, **Ayuda › Buscar actualizaciones...** (con «Actualizar ahora» y la casilla de las actualizaciones automáticas; piden tu contraseña), o vuelve a abrir el instalador de doble clic.
- **Desinstalar**: `sudo apt remove midi-score-recording-session`. Tus ajustes y temas se quedan en la carpeta `MIDIScoreRecordingSession` de tu carpeta personal.
