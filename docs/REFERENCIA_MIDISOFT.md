<!-- REFERENCIA_MIDISOFT.md -->
# Referencia: interfaz de Midisoft Recording Session / Studio

Notas tomadas de vídeos de Recording Session 1.08 (Windows 3.1) y Midisoft Studio 4 (Windows 95),
para reproducir su diseño en ScoreSession. Entre corchetes, cómo se ha trasladado.

## Ventanas
- **Score View** (partitura): un pentagrama por pista, con el nombre encima ("1 - Piano High"),
  regla de compases arriba con marcas de pulso, paleta de herramientas a la izquierda.
- **Mixer View** (mezclador): una columna por pista y una sección general a la derecha.
- **MIDI List View** (lista de eventos): ventana aparte con selector de pista y botones Insert / Delete.
- **Piano roll**: Recording Session no lo tiene (sus vistas son esas tres). Studio 4 sí tiene editor de teclas:
  con su propia fila de herramientas (flecha, tijeras, pegamento y figuras) y una lista de eventos MIDI debajo.
- Studio 4 añade una barra de herramientas: New, Open, Save, Print | Stop, Pause, Rew, Play, FF, Rec,
  Step | contador Measure:Beat:Tick | regulador de tempo con porcentaje.

## Paleta
- Herramientas: flecha (seleccionar), nota (escribir), goma, tijeras (seleccionar compases y cortar),
  bote de pegamento (pegar en el compás donde se hace clic). Studio 4 añade una herramienta de curva.
- Figuras: redonda, blanca, negra, corchea, semicorchea (Studio 4: también fusa y semifusa).
- Modificadores: sostenido, bemol, becuadro, puntillo, tresillo.
- Botón activo resaltado en cian.

## Step Entry Parameters (se abre al escribir notas)
- *Tie to Last Note* (ligar a la nota anterior).
- *Note Duration Fill*: porcentaje con barra y Staccato / Normal / Legato.
- *Note Velocity*: From MIDI / Override Value (On, Off).
- *Note Duration*: Beat y Tick de la figura elegida.

## Menús (con sus atajos originales)
- **File**: New Ctrl+N, Open… Ctrl+O, Save Ctrl+S, Save As…, Exit Ctrl+X.
- **Edit**: Select All Ctrl+A, Select Measures…, Select Tracks…, Cut Shift+Del, Copy Ctrl+Ins, Paste Shift+Ins.
- **Options**: Auto Rewind Ctrl+W, Metronome Enable Ctrl+M, Split Input At Middle C Ctrl+B,
  Show Step Entry Parameters, MIDI Thru, Lead-In Measure, Memory Available, Follow Score View Notes,
  Display VU Meter.
- **Setup**: MIDI Drivers (Multimedia drivers / MIDI Mapper, Midisoft drivers, No drivers).
- **View**: Score Ctrl+1, Mixer Ctrl+2, MIDI List Ctrl+3.
- **Track**: Insert New… Ctrl+I, Delete… Ctrl+D, Move…, Copy…, Combine…, Rechannel…, Split by Pitch…
- **Music**: Insert Measure…, Delete Measure…, Clef… Ctrl+C, Time Signature… Ctrl+G,
  Key Signature… Ctrl+K, Tempo… Ctrl+E, Scale Velocity… Ctrl+V, Transpose… Ctrl+T, Quantize… Ctrl+Q.

## Diálogos
- **Change Clef**: pista; Treble / Bass / Treble 8va / Bass 8va; punto de inserción (compás, pulso, tick).
- **Select Measures**: del compás … al …; New Selection / Add to Selections.
- **Track Settings** (doble clic en la pista del mezclador): lista de instrumentos General MIDI,
  salida (puerto MIDI) y canal, Bank Number, Use GS Bank Select, Use General MIDI Names, Description.
- **Insert MIDI Event Type**: Note Event, Chan Aftertouch, Controller, Program Change, Key Aftertouch, Pitch Bend.
- **MIDI List**: columnas Type, Chan, Start Time, Duration/Data, Pitch, Vel On, Vel Off.

## Mezclador (por pista)
Medidor de LEDs, mandos Chorus, Reverb y Pan, botones Mute (amarillo), Solo (azul) y Rec (rojo),
fader de volumen, nombre del instrumento y de la pista abajo.
Sección general: contador, Reverb y Chorus generales, tempo con porcentaje, volumen Master,
Stop, Play, Rewind, FF, Pause, Record, Step.

## Comportamiento
- Al escribir notas, el programa rellena con silencios lo que falta del compás.
- Durante la reproducción, las notas que suenan se resaltan ("tipo karaoke") y la partitura avanza.
- La barra espaciadora para la reproducción.
