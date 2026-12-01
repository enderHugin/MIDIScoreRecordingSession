<!-- README.md -->
# ScoreSession

Secuenciador MIDI **centrado en la partitura** para Windows 11, inspirado en los clásicos
**Midisoft Recording Session** y **Midisoft Studio** (versiones 1–4), con una novedad: cada
pista puede sonar con un **instrumento VST3** como Pianoteq o Philharmonik.

> Proyecto independiente, sin relación con Midisoft Corporation. "Recording Session" y "Midisoft"
> son marcas de sus propietarios; aquí solo se mencionan como referencia histórica.

## Qué hace (versión 0.1)

- **Partitura editable**: un pentagrama por pista (clave de sol, de fa o gran pentagrama de piano),
  armadura, compás, silencios automáticos, puntillos, tresillos, alteraciones y acordes.
- **Escritura con el teclado del ordenador** (lo principal):
  - *Modo letras*: `C D E F G A B` escriben Do Re Mi Fa Sol La Si; `1 2 4 8 6 3` eligen la figura
    (redonda, blanca, negra, corchea, semicorchea, fusa); `.` puntillo; `+ - =` alteraciones;
    `Mayús + letra` añade al acorde; `0` silencio.
  - *Modo piano* (`F2`): el teclado QWERTY funciona como un piano (`Z` = Do, `S` = Do#…).
  - Flechas para moverse y transponer, `Supr`, `Retroceso`, copiar y pegar, y deshacer sin límite práctico.
- **Ratón** como en Midisoft: paleta con flecha, lápiz y goma, figuras, ♯ ♭ ♮, puntillo y tresillo.
  Clic en el pentagrama para escribir; arrastrar notas para cambiar la altura o moverlas en el tiempo; recuadro de selección.
- **Mezclador** inferior: instrumento, canal MIDI, panorama, mute/solo y volumen por pista, con medidores.
- **Plugins VST3** por pista (Pianoteq, Philharmonik, Kontakt…) con su propia ventana; el estado
  del plugin (el sonido que elijas) se guarda con el proyecto.
- **Sintetizador interno** para que suene sin plugins.
- **Teclado MIDI**: lo que tocas suena por el instrumento de la pista y, con la reproducción
  parada, cada nota se escribe en el cursor (entrada paso a paso).
- **Archivos**: proyectos propios `.sesion` e importación/exportación de **MIDI estándar** (`.mid`).

Todos los atajos: [docs/ATAJOS.md](docs/ATAJOS.md) (o `F1` dentro del programa).

## Descargar

Cada cambio en este repositorio se compila automáticamente para Windows:
pestaña **Actions** → la ejecución más reciente de "Windows" → *Artifacts* →
`ScoreSession-windows-x64`. Dentro está `ScoreSession.exe`; no necesita instalación.

## Primeros pasos con Pianoteq / Philharmonik

1. Instala el plugin normalmente (versión **VST3**; suele ir a `C:\Program Files\Common Files\VST3`).
2. En ScoreSession: **Instrumentos → Buscar plugins (VST3)…** → *Options* → *Scan for new or updated VST3 plug-ins*.
3. En el mezclador, pulsa el botón del instrumento de la pista (pone "Sintetizador básico") y elige el plugin.
   Se abre su ventana para escoger el sonido.
4. **Opciones → Audio y MIDI…**: elige la salida de audio. Si notas retardo al tocar, prueba
   *Windows Audio (Low Latency Mode)* y un tamaño de búfer menor.

Philharmonik es multitímbrico: puedes poner el mismo plugin en una sola pista y repartir los
instrumentos por **canales MIDI**, o un Philharmonik por pista con distinto sonido.

## Compilar desde el código

Requisitos: Visual Studio 2022 (con "Desarrollo para el escritorio con C++") y CMake 3.22 o superior.

```bat
cmake -B build -A x64
cmake --build build --config Release
```

El ejecutable queda en `build\ScoreSession_artefacts\Release\ScoreSession.exe`.
La primera vez se descarga JUCE automáticamente; si ya lo tienes, usa `-DJUCE_DIR=C:\ruta\a\JUCE`.

Herramienta de prueba sin ventanas (dibuja una partitura en un PNG y comprueba guardar/abrir/MIDI/deshacer):
`cmake -B build -DSCORESESSION_BUILD_TOOLS=ON` y ejecutar `RenderTest salida.png`.

## Estructura

```
src/model   canción, teoría musical (nombres, armaduras, figuras), edición, archivos
src/audio   motor de audio, plugins VST3, sintetizador interno
src/ui      partitura, paleta, barra de transporte, pistas y mezclador, ventana principal
tools       RenderTest (pruebas sin interfaz)
resources   fuente musical Bravura
```

## Hoja de ruta

Ver [docs/HOJA_DE_RUTA.md](docs/HOJA_DE_RUTA.md). Lo siguiente: grabación en tiempo real desde
teclado MIDI con cuantización, barras de corcheas (beams), ligaduras, cambios de tempo y compás
a mitad de canción, impresión/PDF, ASIO, y versiones para Linux y macOS.

## Licencias

- Código: **AGPL-3.0** (ver `LICENSE`). Usa [JUCE](https://juce.com), disponible bajo AGPLv3.
- Fuente musical **Bravura** © Steinberg Media Technologies, bajo SIL Open Font License (`resources/fonts/OFL.txt`).
- VST es una marca registrada de Steinberg Media Technologies GmbH.
