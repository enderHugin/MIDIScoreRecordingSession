// HelpText.h
#pragma once

namespace ss
{
/** Atajos de teclado (se muestran en Ayuda > Atajos de teclado, F1). Texto en UTF-8. */
inline const char* helpText()
{
    return R"(ESCRIBIR NOTAS CON EL TECLADO (modo "letras")
  C D E F G A B ....... Do Re Mi Fa Sol La Si, en la octava más cercana
                        a la nota anterior. Se aplica la armadura.
  Mayús + letra ....... añade la nota al acorde anterior (por encima)
  0 ................... silencio (avanza el cursor)
  + / - / = ........... sostenido / bemol / becuadro
                        (a la nota seleccionada, o a la próxima que escribas)
  J ................... cambiar enarmonía (Do# <-> Reb)
  L ................... "Ligar a la nota anterior" (activar / desactivar)

FIGURAS (como en la paleta)
  Teclado numérico: 1 redonda  2 blanca  4 negra  8 corchea  6 semicorchea  3 fusa  7 semifusa
  Sin teclado numérico: Mayús + el mismo número (Mayús+4 negra...). 8, 6 y 7 también solos.
  . puntillo    T tresillo
  Con notas seleccionadas (con el ratón o las flechas), la figura se les aplica.

HERRAMIENTAS DE LA PALETA
  1 o V flecha ... seleccionar, mover, arrastrar un recuadro
  2 o N nota ..... clic en el pentagrama = nota nueva; con #, b o becuadro
                   activos, clic en una nota = alterarla
  3 o X goma ..... clic en una nota = borrarla
  4 o K tijeras .. arrastrar sobre compases de una pista = cortarlos
  5 o P pegamento  clic en un compás = pegar ahí lo cortado o copiado

MOVERSE Y EDITAR
  Izquierda / Derecha .......... mover el cursor (selecciona la nota que encuentra)
  Ctrl + Izquierda / Derecha ... saltar a la nota anterior / siguiente
  Mayús + Izquierda / Derecha .. ampliar la selección
  Alt + Izquierda / Derecha .... mover las notas seleccionadas en el tiempo
  Arriba / Abajo ............... subir / bajar un semitono (sin selección: cambiar de pista)
  Ctrl + Arriba / Abajo ........ subir / bajar una octava
  Alt + Arriba / Abajo ......... subir / bajar por la escala (sin alteraciones)
  Tab / Mayús + Tab ............ pista siguiente / anterior
  Inicio / Fin ................. principio / final
  Supr ......................... borrar la selección
  Retroceso .................... borrar la nota anterior
  Esc .......................... quitar la selección

MODO "PIANO" (F12 para cambiar)
  Z S X D C V G B H N J M , ..... una octava (Z = Do, S = Do#, X = Re...)
  Q 2 W 3 E R 5 T 6 Y 7 U I ..... la octava siguiente
  RePág / AvPág ................. subir / bajar de octava
  A ............................. silencio

ATAJOS DE MENÚ (los mismos que en Midisoft)
  Ctrl+N / O / S ...... nuevo / abrir / guardar        Alt+F4 ... salir
  Ctrl+A .............. seleccionar todo
  Ctrl+X / C / V ...... cortar / copiar / pegar
  Mayús+Supr .......... cortar      Ctrl+Insert ... copiar      Mayús+Insert ... pegar (los de Midisoft)
  (Opciones: desmarca "Ctrl+X / C / V..." para usar los atajos de Midisoft:
   Ctrl+X salir, Ctrl+C clave, Ctrl+V escalar velocidad)
  Ctrl+Z / Alt+Retroceso ... deshacer      Ctrl+Y ... rehacer
  Ctrl+W .............. rebobinado automático (volver a donde empezó / seguir)
  Ctrl+M .............. metrónomo
  Ctrl+B .............. dividir la entrada en el Do central
  Ctrl+1 / 2 / 3 ...... ver partitura / mezclador / lista MIDI
  Ctrl+I / Ctrl+D ..... insertar pista / borrar pista
  Ctrl+Mayús+C ........ clave           Ctrl+G ... compás
  Ctrl+K .............. armadura        Ctrl+E ... tempo
  Ctrl+Mayús+V ........ escalar velocidad
  Ctrl+T .............. transportar     Ctrl+Q ... cuantizar
  F1 .................. esta ayuda      Ctrl+F1 .. MIDI Reset (apagar notas colgadas)
  F12 ................. teclado del ordenador como piano

REPRODUCIR (teclas de función de Midisoft)
  Espacio ... reproducir / parar     F5 ... reproducir    F2 ... parar    F7 ... pausa
  F3 ........ rebobinar un compás (Mayús+F3 o clic derecho en Rebob. = al principio)
  F4 ........ avanzar un compás      F6 ... grabar        F8 ... entrada por pasos
  La reproducción empieza en el triángulo rojo de la regla (no en el cursor de escritura).
  Opciones > Reproducir: seguir desde donde se detuvo / volver a donde empezó /
  siempre desde el principio. Y "Al escribir, llevar el cursor de reproducción a la nota"
  (desactivado de serie) para que siga a lo que escribes.

RATÓN
  Clic en el pentagrama (nota) .... nota nueva con la figura elegida
  Clic en una nota ................ seleccionarla y oírla
  Arrastrar una nota .............. moverla (arriba/abajo = altura, lados = tiempo)
  Mayús/Ctrl + clic ............... añadir o quitar de la selección
  Arrastrar en vacío .............. seleccionar con un recuadro
  Clic en la regla de compases .... desde dónde reproducir (triángulo rojo)
  Doble clic en el nombre de la pista (partitura o mezclador) ... ajustes de la pista
  Clic en el instrumento del mezclador ... elegir plugin (Pianoteq, Philharmonik, Iconica...)
  Clic en FX del mezclador ............. efectos de inserción (hasta 4 por pista)
  Clic derecho .................... menú con más opciones
  Ctrl + rueda .... zoom      Mayús + rueda ... desplazamiento horizontal

GRABAR CON UN TECLADO MIDI
  Grabar ... graba en tiempo real en las pistas con "Rec" activado (o en la actual).
             Con "Compás de entrada", suena un compás de metrónomo antes.
             Después puedes ajustar las notas con Música > Cuantizar (Ctrl+Q).
  Paso ..... entrada paso a paso: cada nota (o acorde) se escribe en el cursor
             con la figura elegida.)";
}
} // namespace ss
