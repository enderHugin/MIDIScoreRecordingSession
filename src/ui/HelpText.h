// HelpText.h
#pragma once

namespace ss
{
/** Atajos de teclado (se muestran en Ayuda > Atajos de teclado, F1). Texto en UTF-8. */
inline const char* helpText()
{
    return R"(Estos son los atajos de fábrica. Todos (teclado y rueda) se pueden cambiar en
Configuración > Atajos de teclado y rueda del ratón, y guardar como esquemas.

ESCRIBIR NOTAS CON EL TECLADO (modo "letras")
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

ARTICULACIÓN, LEGATO Y GLISSANDO (sobre las notas seleccionadas; botón de la paleta o menú Música)
  Staccato, staccatissimo, portato, tenuto, acento, marcato: se ven y suenan (más cortas / más fuertes).
  Mayús+L ......... ligadura de expresión (legato) de la primera a la última seleccionada
  Ctrl+Mayús+G .... glissando hasta la nota siguiente (línea y deslizamiento de verdad)
  Alt+arrastrar .... desde una nota: glissando hasta la nota donde se suelta (la siguiente),
                    o hasta una nota nueva que se crea donde se suelta
  Rueda sobre una nota: Ctrl+Alt = articulación; Alt+Mayús = fuerza; Ctrl+Alt+Mayús = cuánto suena

LETRA (Música > Escribir letra, Ctrl+L; o doble clic en una sílaba)
  Se escribe bajo la nota elegida (o la del cursor), una sílaba por nota:
  Espacio o Tab ... siguiente nota          - ......... sílaba con guion y siguiente nota
  Mayús+Espacio ... nota anterior            Retroceso (casilla vacía) ... nota anterior
  Intro ........... terminar                 Esc ....... terminar sin guardar la sílaba actual
  _ o Ctrl+Derecha  hueco aquí: esta sílaba y las siguientes, una nota adelante (melisma)
  Ctrl+Izquierda .. esta y las siguientes, una nota atrás (si cae sobre otra, van juntas: de‿a)
  Ctrl+Supr ....... borrar esta y traer las siguientes una nota atrás
  Casilla vacía = sin sílaba. La fuente se cambia en Música > Fuente de la letra.
  En la partitura: arrastrar una sílaba la lleva a otra nota y las siguientes la acompañan
  (con Alt o Mayús, solo esa); clic derecho en una sílaba: su menú. En rojo: sílabas sin nota.
  Música > Poner letra completa (Ctrl+Mayús+L): se pega la letra entera, se separa en sílabas
  según el idioma (se puede corregir: can-ción, _ = nota sin sílaba, de~a = misma nota) y se
  reparte una sílaba por nota desde la nota elegida.

HERRAMIENTAS DE LA PALETA
  (Paleta acoplada a la izquierda: arrastra la ventana flotante al borde izquierdo de la partitura.
   Para que vuelva a flotar: arrastra su asa de arriba o haz doble clic en ella.)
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
  (Configuración > Edición: desmarca "Ctrl+X / C / V..." para usar los atajos de Midisoft:
   Ctrl+X salir, Ctrl+C clave, Ctrl+V escalar velocidad)
  Ctrl+Z / Alt+Retroceso ... deshacer      Ctrl+Y ... rehacer
  Ctrl+W .............. rebobinado automático (volver a donde empezó / seguir)
  Ctrl+M .............. metrónomo
  Ctrl+B .............. dividir la entrada en el Do central
  Ctrl+1 / 2 / 3 ...... ver partitura / mezclador / lista MIDI      Ctrl+4 ... piano roll
  Ctrl+I / Ctrl+D ..... insertar pista / borrar pista
  Ctrl+Mayús+C ........ clave           Ctrl+G ... compás
  Ctrl+K .............. armadura        Ctrl+E ... tempo
  Ctrl+Mayús+V ........ escalar velocidad
  Ctrl+T .............. transportar     Ctrl+Q ... cuantizar
  F1 .................. esta ayuda      Ctrl+F1 .. MIDI Reset (apagar notas colgadas)
  F12 ................. teclado del ordenador como piano
  F11 ................. pantalla completa (también el botón de arriba a la derecha)

PANTALLAS PEQUEÑAS (móvil, tableta, portátil)
  Arriba a la derecha: pantalla completa y encoger la barra de botones (solo iconos).
  En el título "Mezclador", a la derecha: encoger el mezclador (nombre, M / S / R y volumen).
  Ctrl + rueda sobre la paleta: más grande o más pequeña. (Todo, también en Ver.)

REPRODUCIR (teclas de función de Midisoft)
  Espacio ... reproducir / parar     F5 ... reproducir    F2 ... parar    F7 ... pausa
  F3 ........ rebobinar un compás (Mayús+F3 o clic derecho en Rebob. = al principio)
  F4 ........ avanzar un compás      F6 ... grabar        F8 ... entrada por pasos
  * ......... empezar a grabar / detener la grabación (el del teclado numérico también)
  La reproducción empieza en el triángulo rojo de la regla (no en el cursor de escritura).
  Configuración > Reproducción: seguir desde donde se detuvo / volver a donde empezó /
  siempre desde el principio. Y "Al escribir, llevar el cursor de reproducción a la nota"
  (desactivado de serie) para que siga a lo que escribes.

RATÓN
  Clic en el pentagrama (nota) .... nota nueva con la figura elegida
  Clic en una nota ................ seleccionarla y oírla
  Arrastrar una nota .............. moverla (arriba/abajo = altura, lados = tiempo)
      Las muescas de la regla son los sitios donde se puede poner la figura elegida: ninguna es
      más pequeña que lo que dura (una blanca, en los tiempos 1 y 3; una negra, en cada tiempo).
      Al arrastrar una nota, la regla enseña las muescas de esa nota, y va a ellas. Para dejarla
      entre medias, pulsando DESPUÉS del clic: Mayús = mitad, Ctrl+Mayús = cuarto,
      Mayús+Alt = tresillo, Mayús+Alt+Ctrl = tresillo / 2 (la regla enseña las que valen).
      Los símbolos van a medio tiempo (con zoom, más fino).
      Mayús (antes o después del clic) arrastrando en vertical: transponer por semitonos (# subiendo, b bajando).
      Una línea fina marca dónde va a quedar (más marcada si cae en un tiempo; cerca de un
      tiempo, el imán lo lleva al tiempo).
      Mayús DESPUÉS del clic arrastrando hacia arriba o abajo (no a los lados): transponer por
      semitonos sin moverlas en el tiempo (# subiendo, b bajando), también un bloque seleccionado.
      Alt sola DESPUÉS del clic = copiar: lo original vuelve a su sitio y lo que se arrastra es
      una copia (soltando Alt, vuelve a ser mover).
      Las teclas pulsadas ANTES del clic siguen eligiendo qué hace (Alt = glissando, etc.).
  Mayús/Ctrl + clic ............... añadir o quitar de la selección
  Arrastrar en vacío .............. seleccionar con un recuadro
  Clic en la regla de compases .... desde dónde reproducir (triángulo rojo)
  Arrastrar desde la regla ........ abajo amplía el zoom y arriba lo reduce; a los lados, mueve la partitura
      (el sentido de la rueda y el de este arrastre se invierten en Configuración > Ratón)
  Ctrl+clic / Alt+clic en la regla  principio / final del bucle
  Ctrl+arrastrar en la regla ...... marcar el bucle de una vez (Ctrl+doble clic = quitarlo)
  Botón Bucle ..................... reproducir el bucle una y otra vez (otra vez = parar)
  Doble clic en el nombre de la pista (partitura o mezclador) ... ajustes de la pista
  Doble clic en una nota ... sus características (altura, duración, fuerza, articulación, letra...)
      En la lista de instrumentos: al escribir quedan solo los que lo contienen; flechas para recorrerlos, Esc vacía.
      Preescucha: tres notas al elegir uno (mientras suena la obra, apagada si no se enciende).
  Instrumento del mezclador: clic = elegir otro, por tipos (SF2, FM, FM6, ADT, SMP, VST, MIDI)
                             doble clic = su ventana (con General MIDI, la lista de los 128)
                             clic derecho = su menú
  Pista > Instrumento > Aditivo: cada parcial (la nota, su octava, lo que sea) y el ruido por bandas, momento a momento:
      es lo que sale de medir un instrumento en una grabación. En su ventana: las zonas (cada nota medida; entre dos,
      se funden), los momentos, y las barras de ese momento. Arrastrar una barra = lo fuerte que suena; hasta abajo,
      callado. Con Mayús, en todos los momentos a la vez. Clic derecho en una barra o en un momento: más.
      Archivos .aditivo (un sonido o un banco): Importar, Exportar, o soltarlos sobre la ventana.
  Pista > Instrumento > GM SF2: de qué archivo .sf2 salen los sonidos de esa pista. «Elegir o importar
                             el SF2» pone uno solo en ella; «Aplicar a las otras pistas», también en las demás
  Archivo > Sonidos dentro del archivo: que la obra lleve dentro los instrumentos del SF2 que usa, o el
                             SF2 entero, para que suene igual en otro equipo
  FX del mezclador (hasta 4 efectos por pista): clic = opciones; doble clic = abrir sus ventanas;
                             clic derecho = añadir un efecto
                             Van en cadena: el sonido pasa por cada uno, en orden («FX 2: ...» = hay dos)
                             Para quitar uno: su menú, o «Ninguno» al cambiarlo por otro
  En la ventana de un plugin: Espacio = reproducir / parar (menos si se escribe en un campo suyo);
                             Esc = salir de ese campo; otra vez Esc = cerrar la ventana
  Solo / Mut en la pista elegida: se calla lo escrito, y se oye lo que se toca en ella con el teclado
  Clic derecho .................... menú con más opciones
  RUEDA DEL RATÓN (al pulsar Alt o Ctrl, se resalta lo que va a cambiar y sale una etiqueta)
  Alt + rueda sobre una nota ...... su alteración: bb  b  becuadro  #  x  (mantiene el nombre)
  Ctrl + rueda sobre una nota ..... más larga / más corta (redonda ... semifusa; conserva el puntillo).
                                    Si está seleccionada con otras: todas el doble o la mitad, y se
                                    recolocan (cuatro negras seguidas -> cuatro corcheas en medio compás)
  Alt + rueda sobre la clave ...... con o sin 8va     Ctrl + rueda: sol, do en 3.ª, do en 4.ª, fa
  Alt + rueda sobre la armadura ... un sostenido más / un bemol más
  Alt + rueda sobre las cifras del compás ... la de arriba sube o baja de una en una;
                                    la de abajo se dobla o se parte (2, 4, 8, 16...)
  Alt + rueda sobre una dinámica .. más fuerte / más suave; sobre un regulador: < o >
  Alt + rueda sobre un cambio de instrumento ... el programa siguiente / anterior
  Ctrl + rueda .... tamaño de la zona que hay debajo (partitura, mezclador, barra superior o paleta)
  Ctrl + Mayús + rueda ... zoom solo a lo ancho      Mayús + rueda ... desplazamiento horizontal
  Doble clic en clave, armadura o compás ... su menú (vale también en los cambios a mitad)

MARCAS (tercera columna de la paleta; se ponen donde está el cursor)
  Clave ......... cambio de clave desde el compás del cursor (sol, fa, sol 8va, fa 8va,
                  do en 3.ª -contralto- y do en 4.ª -tenor-)
                  Doble clic en la clave del principio: la clave de la pista.
                  Doble clic en un cambio de clave: cambiarlo o quitarlo.
  Percusión ..... el canal 10 va en su pentagrama (clave neutra). Alt + rueda sobre un golpe: otro sonido del
                  mismo sitio. Doble clic en un golpe: su cabeza y su sitio, en toda la pista.
                  Al abrir un MIDI, entra ya separada: una pista por instrumento (charles abierto y cerrado,
                  juntos). Se quita en Configuración > MIDI. Pista > Separar la percusión: lo mismo, a mano.
                  Pista > Unir a esta pista: una de las otras, o toda la percusión.
  Dinámica ...... ppp pp p mp mf f ff fff: cambian de verdad lo fuerte que suena
  Reguladores ... < crescendo y > diminuendo: cambian poco a poco hasta la dinámica siguiente
                  (sobre las notas seleccionadas, o un compás desde el cursor)
  Pedal ......... Ped. (pisar) y * (soltar): pedal de resonancia de verdad (controlador 64)
  Barras ........ doble, final, discontinua e inicio/fin de repetición |: :|
                  Las repeticiones se tocan de verdad. Doble clic junto a una barra: cambiarla.
  Instrumento ... cambio de programa en el cursor, con su nombre (General MIDI);
                  se ve encima del pentagrama. Doble clic o clic: cambiarlo; goma: borrarlo.
  Compás ........ 3/4, 6/8... desde el compás del cursor (o Otro... con cualquier cifra).
                  Los compases de después se ajustan solos; el metrónomo lo sigue.
  En cualquier marca: doble clic o clic derecho = su menú; goma = borrarla; arrastrar = moverla.

)"
    // (en dos trozos: el compilador de Windows no admite uno de más de unos 16 000 caracteres)
    R"(PIANO ROLL (Ctrl+4, o la pestaña «Piano roll» de encima de la partitura; Ctrl+1 vuelve a la partitura)
  La misma música, vista por teclas: va en el sitio de la partitura, con su misma regla (cada nota está
  a lo ancho donde en la partitura; el zoom y el desplazamiento son los mismos). Enseña la pista en la
  que estás (Tab, o un clic en el mezclador, cambia de pista).
  El teclado de la izquierda suena al pulsarlo. Cada nota es una barra tan larga como dura: lo que
  suena, lleno; si suena menos de lo escrito (staccato), el resto más claro. Más viva cuanto más fuerte.
  Todo lo del ratón, el teclado y la rueda es lo de la partitura: las herramientas de la paleta, la
  figura elegida, clic = nota nueva (en la casilla donde pulsas), arrastrar = mover (a los lados por
  las muescas; arriba y abajo por teclas), Mayús/Ctrl + clic, el recuadro, copiar y pegar, la goma,
  las tijeras y el pegamento, el menú del clic derecho, doble clic = propiedades de la nota.
  Con las teclas pulsadas después del clic: Mayús, la mitad de la muesca; Ctrl+Mayús, la cuarta parte;
  Mayús+Alt, de tresillo; Alt sola, una copia. Mayús arrastrando hacia arriba o abajo: solo la altura.
  Alt pulsada ANTES del clic en una nota y arrastrar: glissando hasta la nota donde sueltes (la
  siguiente; si ahí no hay ninguna, se pone una nueva), igual que en la partitura.
  Rueda sobre una nota: Ctrl, más larga o más corta; Alt, un semitono arriba o abajo; y las demás
  combinaciones de la partitura (fuerza, cuánto suena, articulación). Rueda sola: subir y bajar por
  el teclado. Ctrl+rueda: el tamaño. Ctrl+Mayús+rueda: zoom a lo ancho. Mayús+rueda: de lado.
  Lo propio de aquí: tirar del final de una barra la alarga o la acorta (todas las elegidas a la vez),
  y en el carril de abajo se dibuja la fuerza de cada nota (arrastrando por encima, una rampa; con
  notas elegidas, solo cambian esas).
  Los colores son los del tema (Ver > Temas..., «Partitura y fondo» y «Pistas con color»), los mismos
  de la partitura: el papel de fondo (con su textura, su imagen y el velo de la pista en edición), el
  pentagrama en la rejilla, las notas en las barras y en el teclado, los tres estados de una nota
  o un símbolo («Estados»: seleccionado, bajo el ratón y sonando) y la línea de la reproducción.
  Si la pista tiene color propio, sus barras llevan su tono.

GRABAR CON UN TECLADO MIDI
  Grabar ... graba en tiempo real en las pistas con "Rec" activado (o en la actual).
             Con la tecla * se empieza y se detiene.
             Con "Compás de entrada", suena un compás de metrónomo antes.
             Después puedes ajustar las notas con Música > Cuantizar (Ctrl+Q).
             O que se escriban ya ajustadas: Reproducir > Teclados MIDI (se oyen como las tocas).
  Transponer lo que se toca ... octavas y semitonos de cada teclado (Reproducir > Teclados MIDI) y
             de cada pista (Pista > Ajustes de la pista > Tocar y grabar): se suman. En la
             partitura queda lo que suena. Las pistas de percusión no se transponen.
  Paso ..... entrada paso a paso: cada nota (o acorde) se escribe en el cursor
             con la figura elegida.

DE UNA GRABACIÓN DE PIANO A PARTITURA (Archivo > Importar > Grabación de piano)
  Se elige un mp3, wav, flac, ogg o aiff de piano solo, la tonalidad y el compás (o automático).
  El modelo Transkun reconoce las notas y el pedal; luego se separan las manos, se busca el
  pulso (admite rubato) y se ajusta a compases. Funciona en tu equipo, también en la web; la
  primera vez se descarga el modelo. Junto al audio quedan tres MIDI: _partitura (el que se
  abre, tempo fijo), el de tempo de la grabación y _crudo (sin cuantizar: elegido en el mismo
  menú, repite el ajuste en segundos con otro compás o tonalidad).

MIDI CON NOTAS SIN DURACIÓN
  Algunos MIDI (por ejemplo los de Online Sequencer) traen notas sin final o con el final
  antes que el principio. Al abrirlos se avisa y se puede elegir:
  Revisar una a una ... Edición > Notas de duración dudosa > Revisarlas: una lista; la nota
             elegida suena más fuerte que lo demás, en su contexto, con cada duración posible
             (1-9 elegir y escuchar, Espacio escuchar, Intro usar y pasar a la siguiente).
  Corte automático .... cada una dura hasta que empieza la siguiente nota de su pista
             (sale del propio archivo, pero es una suposición; Ctrl+Z lo deshace).)";
}
} // namespace ss
