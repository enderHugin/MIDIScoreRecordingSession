<!-- README.md -->
# MIDI Score Recording Session

Secuenciador MIDI **centrado en la partitura** para Windows 11, inspirado en los clásicos
**Midisoft Recording Session** y **Midisoft Studio** (versiones 1–4), con una novedad: cada
pista puede sonar con un **instrumento VST3** como Pianoteq o Philharmonik.

> Proyecto independiente, sin relación con Midisoft Corporation. "Recording Session" y "Midisoft"
> son marcas de sus propietarios; aquí solo se mencionan como referencia histórica.

## Qué hace (versión 0.2)

Reproduce el diseño de Midisoft Recording Session / Studio (ver [docs/REFERENCIA_MIDISOFT.md](docs/REFERENCIA_MIDISOFT.md)):

- **Partitura** ("Score View"): un pentagrama por pista con su nombre encima, regla de compases,
  claves de sol, fa, sol 8va, fa 8va y piano, armadura, compás, silencios automáticos, puntillos,
  tresillos, ligaduras, acordes y notas que se iluminan al sonar.
- **Paleta flotante** como la original: flecha, nota, goma, tijeras y pegamento; redonda a semifusa;
  sostenido, bemol, becuadro, puntillo y tresillo.
- **Parámetros de entrada por pasos**: ligar a la nota anterior, duración que suena
  (staccato / normal / legato), velocidad (desde MIDI o valor fijo) y duración en pulsos y ticks.
- **Escritura con el teclado del ordenador** (lo principal): `C D E F G A B` escriben las notas;
  `1 2 4 8 6 3 7` eligen la figura; `.` puntillo; `+ - =` alteraciones; `Mayús + letra` acordes;
  `0` silencio. Modo piano con `F12` (`Z` = Do, `S` = Do#…).
- **Menús de Midisoft con sus atajos**: Archivo, Edición (seleccionar compases y pistas),
  Opciones (rebobinado automático, metrónomo, dividir en Do central, MIDI Thru, compás de entrada,
  seguir notas, vúmetros), Configuración, Ver (partitura, piano roll, mezclador, lista MIDI), Pista (insertar,
  borrar, mover, copiar, combinar, recanalizar, dividir por altura) y Música (insertar/borrar compás,
  clave, compás, armadura, tempo, escalar velocidad, transportar, cuantizar).
- **Mezclador**: por pista, vúmetro, chorus, reverb, pan, mute/solo/rec y volumen; reverb, chorus y
  volumen generales.
- **Barra de Studio 4**: Nuevo, Abrir, Guardar, Imprimir | Parar, Pausa, Rebobinar, Reproducir,
  Avanzar, Grabar, Paso | contador compás:tiempo:tick | velocidad en %.
- **Ajustes de pista** (doble clic en su nombre): instrumento **VST3** (Pianoteq, Philharmonik…) o
  sintetizador interno, o salida a un **puerto MIDI** con la lista General MIDI (por ejemplo el
  "Microsoft GS Wavetable Synth" de Windows, que suena como el Recording Session de entonces),
  canal, banco, descripción y clave.
- **Lista MIDI** editable con inserción de notas, controladores, cambios de programa, aftertouch y pitch bend.
- **Piano roll** (`Ctrl+4`, o la pestaña de encima de la partitura): la misma música vista por teclas, en el sitio de
  la partitura y con su misma regla; teclado que suena, cada nota una barra, y debajo un carril con la fuerza de
  cada una. Con las mismas normas que la partitura (herramientas, figuras, muescas, modificadores, rueda, copiar y pegar).
- **Grabación** en tiempo real desde un teclado MIDI (con metrónomo y compás de entrada) y entrada paso a paso.
- **Archivos**: obras `.session` (guardan también el sonido de cada plugin, los sonidos del sintetizador interno y el tema con que se guardaron; los `.sesion` de versiones anteriores se siguen abriendo) y MIDI estándar.
- **Exportar audio** a WAV (16 o 24 bits) o MP3 (128 a 320 kbps, con el codificador [shine](https://github.com/toots/shine), LGPL), sin tiempo real y sin recortes.

Todos los atajos: [docs/ATAJOS.md](docs/ATAJOS.md) (o `F1` dentro del programa). Se pueden cambiar todos, también los de la rueda del ratón, en Configuración > Atajos de teclado y rueda del ratón.

Temas: en Ver > Temas se elige el color de las paletas, el mezclador, el menú y los botones superiores (tono, saturación y brillo), el fondo de la ventana, el papel de la partitura y una imagen detrás de ella. Los temas se guardan, se exportan y se importan como archivos .json (con la imagen dentro). También cambian la forma (redondeo, brillo, sombras) y los iconos de la barra superior.

Sintetizador interno: suena sin plugins. Doble clic en su recuadro del mezclador abre su ventana: sonidos de fábrica (piano eléctrico, piano FM, campana, órgano, clarinete, flauta, cuerdas, clavecín, marimba, bajo FM), timbre (armónicos, hueco, coro), FM de dos operadores y envolvente ADSR. Los sonidos se guardan, se exportan y se importan (.json).

FM de seis operadores (FM6), compatible con el Yamaha DX7: abre sus bancos y sonidos (.syx), los edita (algoritmos, envolventes, vibrato) y los exporta. Trae diez sonidos propios.

## Descargar e instalar

**https://enderhugin.github.io/MIDIScoreRecordingSession/** → «Descargar para Windows» y abre el archivo
`midi-score-recording-session-instalar.cmd`. Si Windows avisa («Windows protegió tu PC»), pulsa «Más información» y
«Ejecutar de todos modos».

- Se instala solo para tu usuario, **sin permisos de administrador** y sin instalar nada más.
- Crea accesos en el menú Inicio y el escritorio, y aparece en **Aplicaciones instaladas** (desde ahí se desinstala).
- Las obras `.session` (y las `.sesion` antiguas) se abren con doble clic, y los `.mid` tienen MIDI Score Recording Session en «Abrir con».
- **Volver a ejecutar el instalador actualiza** el programa sin tocar tus canciones ni tus ajustes.
- Opciones (con `set` en una ventana de comandos antes de ejecutarlo): `MSRS_INSTALL_DIR=D:\carpeta`
  para instalar en otra unidad, `MSRS_NO_LAUNCH=1` para no abrirlo al terminar.
- Para desinstalar sin preguntas: `midi-score-recording-session-instalar.cmd desinstalar -Si` (añade `-BorrarDatos` para quitar también los ajustes).

Cada cambio en este repositorio se compila, se prueba instalándolo en un Windows de verdad y se
publica en esa página automáticamente.

### Actualizaciones dentro del programa

Funcionan igual que en los programas en Python instalados con
[py-installer](https://github.com/enderHugin/py-installer) (mismas opciones, misma ventana, mismo `actualizacion.json`):

- Al abrir, mira si hay versión nueva y pregunta. Con «Actualizar automáticamente al abrir, sin preguntar» la instala sola.
- **Ayuda ▸ Buscar actualizaciones…** abre la ventana de Actualizaciones, con las novedades y «Volver a la versión anterior».
- Descarga solo de la página del programa, sin seguir redirecciones, y comprueba el tamaño y la huella sha256 antes de tocar nada.
- Antes de actualizar guarda una copia de lo que cambia; se conservan las 5 últimas.
- Al reiniciar se vuelve a abrir lo que tenías, aunque no estuviera guardado. Tu archivo no se toca.
- No reinicia mientras reproduces o grabas, ni con un menú, un diálogo o un arrastre a medias.
- Instalar sola se intenta una vez por versión publicada, así que no puede quedarse reiniciando. Al volver a abrir avisa de a qué versión se actualizó.
- El atajo **Ctrl+Mayús+Alt+F12** abre Actualizaciones con la casilla oculta «Vigilar sola, sin avisos». Con ella activada mira cada 10 minutos, instala y reinicia sin decir nada.

Las preferencias y las copias están en `%LOCALAPPDATA%\MIDIScoreRecordingSession` (`actualizacion.json` y `backups_programa`).

### La versión de la tienda (Microsoft Store)

Cada versión sale también como **paquete de la Microsoft Store** (MSIX), que se instala y se prueba en un Windows
antes de publicarla. Todavía no está en la tienda: el paquete queda hecho y probado.

Es el mismo programa. Abierto desde ese paquete:

- **No se actualiza solo:** las versiones nuevas las reparte la tienda.
- **Lleva dentro** los sonidos realistas y la transcripción de piano; no descarga programas.
- **Los tipos de archivo los declara el paquete**, no el registro de Windows: las obras `.session` se abren con doble clic y los `.mid` salen en «Abrir con».
- **No escribe en su carpeta:** los datos van en la del usuario.

Cómo se hace y cómo se prueba: [docs/TIENDA.md](docs/TIENDA.md).

## Primeros pasos con Pianoteq / Philharmonik

1. Instala el plugin normalmente (versión **VST3**; suele ir a `C:\Program Files\Common Files\VST3`).
2. En MIDI Score Recording Session: **Instrumentos → Buscar plugins (VST3)…** → *Options* → *Scan for new or updated VST3 plug-ins*.
3. Haz doble clic en el nombre de la pista (en la partitura o abajo en el mezclador) y elige el plugin
   en la lista "Instrumento". Se abre su ventana para escoger el sonido; luego se abre con doble clic
   en el nombre del instrumento del mezclador.
4. **Configuración → Dispositivos de audio y MIDI…**: elige la salida de audio. Si notas retardo al tocar, prueba
   *Windows Audio (Low Latency Mode)* y un tamaño de búfer menor.

Philharmonik es multitímbrico: puedes poner el mismo plugin en una sola pista y repartir los
instrumentos por **canales MIDI**, o un Philharmonik por pista con distinto sonido.

## Transcribir una grabación de piano

**Archivo → Transcribir grabación de piano (audio a partitura)…**, en el escritorio y en la web: eliges
un mp3, wav, flac, ogg o aiff de piano solo, la tonalidad y el compás (o en automático), y el programa
reconoce las notas y el pedal con [Transkun](https://github.com/Yujia-Yan/Transkun) (Yujia Yan, MIT),
separa las manos, busca el pulso (con rubato), ajusta a compases y abre la partitura.

- No hace falta Python: el modelo va en ONNX y lo ejecuta ONNX Runtime (en la web, onnxruntime-web).
  El resto (preparar el audio, la decodificación, el ajuste a compases) está en C++, en `src/transcribe/`.
- La primera vez se descarga el modelo de la página del programa (unos 58 MB en el escritorio, unos
  70 MB en la web, donde va también onnxruntime-web). Funciona en tu equipo: el audio no sale de él.
- Junto al audio deja `nombre_partitura.mid` (tempo fijo, el que se abre), `nombre.mid` (tempo de la
  grabación) y `nombre_crudo.mid` (sin cuantizar: elegido otra vez en el mismo menú, repite el ajuste en
  segundos, por ejemplo con otro compás). En la web se guardan en la carpeta del programa.
- Da las mismas notas que el Transkun original y la misma partitura que `tools/transkun/audio_a_midi_piano.py`
  (el script de Python del que sale): lo comprueba la integración continua en Windows con
  `tools/transkun/prueba/`. El modelo lo exporta la propia integración continua desde el oficial
  (`tools/transkun/export_onnx.py`).

## Usarlo en el navegador

**https://enderhugin.github.io/MIDIScoreRecordingSession/app/**: el mismo programa, sin instalar nada, en el ordenador
o en una tableta (Chrome, Edge, Firefox o Safari recientes). Abrir usa el selector de archivos del navegador y
guardar descarga el archivo (en Chrome y Edge lo escribe donde elijas). Ajustes, temas y sesión se quedan en el
navegador. Con teclado MIDI vía Web MIDI (Chrome, Edge, Firefox; Safari no lo tiene) y un piano en pantalla.

Con el dedo: arrastrar una nota (o lo seleccionado) la mueve, y la partitura se queda quieta; arrastrar en un hueco
desplaza la partitura (con Mayús de la barra, selecciona con un lazo); dos dedos también desplazan, y pellizcar hace
zoom. En pantalla táctil aparece una barra abajo: Mayús, Ctrl y Alt (un toque: para el siguiente gesto, o para el que
está en marcha: tocar Alt con otro dedo mientras arrastras una nota la copia; dos toques: fijos), «Rueda» (deslizar
el dedo arriba o abajo sobre algo es girar la rueda encima), «Clic dcho.» (o mantener pulsado), deshacer, rehacer,
Esc, Supr, Intro, flechas, teclado del sistema y piano. En un móvil, la primera vez la barra de botones y el mezclador
salen encogidos (el mezclador, oculto: Ver > Mezclador) y la paleta más pequeña, para que se vea el pentagrama.

No están en la versión web: plugins VST3, tipos de archivo del sistema y «Buscar actualizaciones» (siempre es la última).

## Compilar desde el código

Requisitos: Visual Studio 2022 (con "Desarrollo para el escritorio con C++") y CMake 3.22 o superior.

```bat
cmake -B build -A x64
cmake --build build --config Release
```

El ejecutable queda en `build\MIDIScoreRecordingSession_artefacts\Release\MIDIScoreRecordingSession.exe`.
La primera vez se descarga JUCE automáticamente; si ya lo tienes, usa `-DJUCE_DIR=C:\ruta\a\JUCE`.

Versión web (Linux o WSL, con Emscripten 3.1.64 activo): `web/build.sh build-web`. Descarga JUCE 8.0.4, le añade la
capa de navegador de `web/juce/` (ventanas en canvas, teclado, ratón y toque, Web Audio, Web MIDI, archivos) con
`web/patch_juce.py` y compila; `python3 tools/web_smoke.py build-web` la prueba en Chrome sin ventana.

Herramienta de prueba sin ventanas (dibuja una partitura en un PNG y comprueba guardar/abrir/MIDI/deshacer):
`cmake -B build -DMIDISCORERECSESSION_BUILD_TOOLS=ON` y ejecutar `RenderTest salida.png`.

## Estructura

```
src/model   canción, teoría musical (nombres, armaduras, figuras), edición, archivos
src/audio   motor de audio, plugins VST3, sintetizador interno
src/ui      partitura, paleta, barra de transporte, pistas y mezclador, ventana principal
src/update  actualizaciones dentro del programa (motor y ventana)
src/util    registro de lo que pasa, y si el programa viene de la tienda (Store)
tools       RenderTest (pruebas sin interfaz), make_site.py (página e instalador), make_icon.py
tools/store el paquete de la Microsoft Store: manifiesto, cómo se arma y cómo se prueba
tools/copos hacer_copos.py: dibuja los copos de nieve de las texturas (resources/texturas/copos_*.png)
tools/fondos hacer_fondos.py: dibuja los dos fondos de Navidad (resources/fondos/navidad_*.jpg)
installer   plantilla del instalador de Windows y de la página de descarga
web         versión web: capa de JUCE para el navegador, página (shell/) y compilación
resources   fuente musical Bravura
```

## Hoja de ruta

Ver [docs/HOJA_DE_RUTA.md](docs/HOJA_DE_RUTA.md). Lo siguiente: grabación en tiempo real desde
teclado MIDI con cuantización, barras de corcheas (beams), ligaduras, cambios de tempo y compás
a mitad de canción, impresión/PDF, ASIO, y versiones para Linux y macOS.

## Apoyar

MIDI Score Recording Session es gratis y sin anuncios. Si te resulta útil, [invítame a un café en Ko-fi](https://ko-fi.com/jaimeluisolguinmesina).
También está dentro del programa, en *Ayuda ▸ Acerca de MIDI Score Recording Session*.

## Licencias

- Código: **AGPL-3.0** (ver `LICENSE`). Usa [JUCE](https://juce.com), disponible bajo AGPLv3.
- Fuente musical **Bravura** © Steinberg Media Technologies, bajo SIL Open Font License (`resources/fonts/OFL.txt`).
- Patrones de separación silábica de **hyph-utf8** (https://github.com/hyphenation/tex-hyphen) para inglés (Gerard D.C. Kuiken, uso libre conservando el aviso), alemán y francés (MIT), portugués (BSD) y latín (MIT); el español, catalán e italiano se separan con reglas propias. Ver `src/model/HyphenPatterns.cpp`.
- **GeneralUser GS** v2.0.3 (https://www.schristiancollins.com), © S. Christian Collins: los sonidos realistas. Su licencia permite usarlo y redistribuirlo; no va en este repositorio: la página publicada lleva su copia en `dl/sonidos/` con su licencia, y el paquete de la tienda la lleva dentro.
- **msfa** (https://github.com/google/music-synthesizer-for-android), © Google, con las mejoras de **Dexed** (https://github.com/asb2m10/dexed), © Pascal Gauthier, licencia Apache 2.0: el motor FM de seis operadores, en `third_party/msfa/`. DX7 es una marca de Yamaha; este programa no tiene relación con Yamaha.
- **TinySoundFont** (https://github.com/schellingb/TinySoundFont), © Bernhard Schelling, licencia MIT: reproduce los SoundFont (.sf2) en `third_party/tsf/`.
- Versión web: fuentes **Liberation** (Sans, Serif, Mono), licencia SIL OFL 1.1 (`web/fonts/LICENSE-Liberation.txt`), y **MSRS Signos**, una selección de signos (♭, ♮, flechas...) de **DejaVu Sans** con otro nombre, con su licencia libre (`web/fonts/LICENSE-MSRS-Signos.txt`); compilada con **Emscripten**. La capa de JUCE para el navegador (`web/juce/`) se inspira en el trabajo de juce_emscripten (beschulz, Dreamtonics), escrita de nuevo para JUCE 8.
- **Transkun** 2.0 (https://github.com/Yujia-Yan/Transkun), © 2021 Yujia Yan, licencia MIT: el modelo que reconoce el piano. No va en este repositorio: la integración continua lo exporta a ONNX y la página lo publica en `dl/transkun/` con su licencia. `tools/transkun/audio_a_midi_piano.py` es el script de Python del que sale el ajuste a compases.
- **ONNX Runtime** y **onnxruntime-web** 1.22 (https://onnxruntime.ai), © Microsoft, licencia MIT: ejecutan el modelo. Va su cabecera en `third_party/onnxruntime/`; la biblioteca se publica en `dl/transkun/` y el programa la descarga con el modelo (el paquete de la tienda lleva las dos cosas dentro y no descarga nada).
- Codificador MP3 **shine** 3.1.1 (https://github.com/toots/shine), bajo GNU LGPL 2; se descarga al compilar.
- **libdatachannel** 0.23.2 (https://github.com/paullouisageneau/libdatachannel), © Paul-Louis Ageneau, licencia Mozilla Public License 2.0: el directo entre equipos (pantalla y sonido compartidos). Con él van **libjuice** (MPL 2.0, © Paul-Louis Ageneau), **usrsctp** (BSD de tres cláusulas, © Randall Stewart y Michael Tuexen) y **plog** (MIT, © Sergey Podobry). Se descargan al compilar.
- **Mbed TLS** 3.6.8 (https://github.com/Mbed-TLS/mbedtls), bajo Apache 2.0: el cifrado del directo y de la conexión con el Chromecast. Se descarga al compilar.
- **minimp3** (https://github.com/lieff/minimp3), de dominio público (CC0): lee el MP3 del sonido grabado de una obra mientras llega, en `third_party/minimp3/`.
- **QR Code generator** de Project Nayuki (https://www.nayuki.io/page/qr-code-generator-library), licencia MIT: dibuja los códigos QR, en `third_party/qrcodegen/`.
- Los **copos de nieve** de las texturas (`resources/texturas/copos_*.png`) y los dos **fondos de Navidad** (`resources/fondos/navidad_*.jpg`) son dibujos propios del proyecto: los hacen `tools/copos/hacer_copos.py` y `tools/fondos/hacer_fondos.py`.
- VST es una marca registrada de Steinberg Media Technologies GmbH.
