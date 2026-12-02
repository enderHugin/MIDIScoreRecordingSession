<!-- HOJA_DE_RUTA.md -->
# Hoja de ruta

Prioridad: primero Windows. Linux y macOS vendrán después, en actualizaciones aparte.

## 0.1
- [x] Partitura editable con teclado (modo letras y modo piano) y ratón (paleta estilo Midisoft)
- [x] Gran pentagrama, claves de sol y fa, armaduras, compases, silencios automáticos
- [x] Puntillo, tresillo, alteraciones con memoria dentro del compás, acordes, segundas desplazadas
- [x] Deshacer/rehacer, copiar/cortar/pegar
- [x] Plugins VST3 por pista con ventana propia y estado guardado en el proyecto
- [x] Mezclador: canal, panorama, mute/solo, volumen y medidores
- [x] Teclado MIDI: sonido en directo y entrada paso a paso
- [x] Abrir/guardar `.session`, importar/exportar MIDI
- [x] Compilación automática para Windows (GitHub Actions)

## 0.2 (actual)
- [x] Diseño de Midisoft: paleta flotante completa, parámetros de entrada por pasos, menús y atajos originales
- [x] Tijeras y pegamento, seleccionar compases/pistas, insertar/borrar compases
- [x] Pistas: insertar, borrar, mover, copiar, combinar, recanalizar, dividir por altura
- [x] Música: clave (con 8va), compás, armadura, tempo, escalar velocidad, transportar, cuantizar
- [x] Ajustes de pista con lista General MIDI y salida a puertos MIDI (sintetizador GS de Windows)
- [x] Lista MIDI editable, ligaduras, notas que se iluminan al sonar, regla de compases
- [x] Grabación en tiempo real con metrónomo y compás de entrada; pausa; velocidad en %
- [x] Reverb y chorus por pista

## Próximo
- [ ] Barras que unen corcheas y semicorcheas (beams, como en Studio 4)
- [ ] Cambios de clave, compás, tonalidad y tempo a mitad de la canción (punto de inserción)
- [ ] Velocidad (intensidad) por nota y dinámicas
- [ ] Bucle de reproducción
- [ ] Vista de lista de eventos MIDI y piano roll (como en Studio 4)
- [ ] Impresión y exportación a PDF
- [ ] Exportar a WAV con los plugins
- [ ] Soporte ASIO
- [ ] Atajos configurables (para reproducir exactamente los del Midisoft original)
- [ ] Versiones para Linux y macOS
