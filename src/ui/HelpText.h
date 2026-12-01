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

FIGURAS
  1 redonda   2 blanca   4 negra   8 corchea   6 semicorchea   3 fusa
  . puntillo    T tresillo
  También F5...F10 y el teclado numérico (en cualquier modo).
  Con notas seleccionadas (con el ratón o las flechas), la figura se les aplica.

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

HERRAMIENTAS (como en la paleta)
  V flecha (seleccionar, mover, arrastrar un recuadro)
  N lápiz (clic en el pentagrama = nueva nota)
  X goma (clic en una nota = borrarla)

MODO "PIANO" (F2 para cambiar)
  Z S X D C V G B H N J M , ..... una octava (Z = Do, S = Do#, X = Re...)
  Q 2 W 3 E R 5 T 6 Y 7 U I ..... la octava siguiente
  RePág / AvPág ................. subir / bajar de octava
  A ............................. silencio

REPRODUCCIÓN Y ARCHIVO
  Espacio ......... reproducir desde el cursor / parar
  Ctrl+Z / Ctrl+Y . deshacer / rehacer
  Ctrl+C / X / V .. copiar / cortar / pegar (en el cursor)
  Ctrl+A .......... seleccionar toda la pista
  Ctrl+N / O / S .. nuevo / abrir / guardar
  Ctrl+T .......... nueva pista
  Ctrl+I .......... abrir la ventana del instrumento (plugin)
  Ctrl + rueda .... zoom      Mayús + rueda ... desplazamiento horizontal

RATÓN
  Clic en el pentagrama (lápiz) ... nota nueva con la figura elegida
  Clic en una nota ................ seleccionarla y oírla
  Arrastrar una nota .............. moverla (arriba/abajo = altura, lados = tiempo)
  Mayús/Ctrl + clic ............... añadir o quitar de la selección
  Arrastrar en vacío .............. seleccionar con un recuadro
  Clic derecho .................... menú con más opciones

Con un teclado MIDI conectado: lo que tocas suena con el instrumento de la pista
y, si no está reproduciendo, cada nota se escribe en el cursor (paso a paso).)";
}
} // namespace ss
