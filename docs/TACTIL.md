<!-- TACTIL.md -->
# Sin ratón: «cuando con el ratón se hace así, con el dedo se hace así»

Nota de trabajo (1/1/2027) para pensar el manejo en Android y, después, en iOS. Sale de tu mensaje de las 14:11: el problema principal es conservar todas las funciones sin perder manejo, y tiene que haber ya soluciones «tipo» para cada caso.

Las hay. Las he sacado de las guías de Android y de Apple y de cómo lo resuelven tres programas de música hechos para el dedo: Logic Pro para iPad (su piano roll), Cubasis (su editor de teclas) y Sibelius para móvil (partitura). Las fuentes están al final.

## La idea que se repite en todos

1. **Modos en vez de teclas.** Donde el ratón usa Mayús, Ctrl o Alt, los programas táctiles ponen un botón de modo a la vista (lápiz, recortar, fuerza, «elegir varias», «copiar»), y el mismo toque o arrastre hace una cosa u otra según el modo. Muchos de esos botones valen también «de momento»: mientras se mantienen pulsados con un dedo, el otro dedo trabaja.
2. **Mantener pulsado es el gesto secundario.** Hace de clic derecho (menú), de «empezar a elegir» o de «empezar el recuadro».
3. **No existe «pasar por encima».** Lo sustituye el primer toque: tocar una cosa la señala y la enseña; lo que se haga después (arrastrar, su menú) ya actúa sobre ella.
4. **Los sitios pequeños se agrandan.** El final de una nota no se agarra por un borde fino: a la nota elegida le salen tiradores. Y para afinar, la vista se amplía sola si se deja el dedo quieto un momento.
5. **Un dedo desplaza, dos amplían.**

## Caso por caso

| Con el ratón | Solución tipo con el dedo | En MSRS hoy | Qué faltaría |
|---|---|---|---|
| Pasar por encima (se ve qué se va a tocar; color «Bajo el ratón») | El primer toque señala; o un puntero separado del dedo | En la partitura, el puntero de precisión y la lupa (Ver › Pantalla táctil…). En el piano roll, nada | Llevar el puntero y la lupa al piano roll; decidir si un toque «señala» antes de actuar |
| Clic (poner nota, llevar el cursor, elegir) | Toque | Sí (en el piano roll, desde la 0.99.16) | — |
| Clic derecho (menú) | Mantener pulsado; o tocar lo que ya está elegido | Botón «Clic dcho.» de la barra de abajo, en dos pasos | Mantener pulsado |
| Mayús / Ctrl + clic (añadir a lo elegido) | Botón «elegir varias», fijo o mientras se mantiene | Botones «Mayús» y «Ctrl» de la barra de abajo | Un botón con nombre de lo que hace, en la paleta |
| Recuadro de selección | Mantener pulsado en un hueco y arrastrar | «Mayús» de la barra y arrastrar; con la ayuda táctil, dedo quieto y arrastrar | Unificarlo en mantener y arrastrar |
| Arrastrar una nota (mover) | Arrastrar; con el dedo quieto un momento, la vista se amplía para afinar | Arrastrar | La ampliación para afinar; que el dedo no tape la nota |
| Tirar del final (alargar, acortar) | Tiradores en los extremos de la nota elegida | Un borde de 5 puntos | Tiradores |
| Alt + arrastrar (copiar) | Botón «copiar», fijo o mientras se mantiene | Botón «Alt» de la barra | Botón «copiar» en la paleta |
| Mayús / Ctrl durante el arrastre (muescas más finas) | Un desplegable de «a qué se ajusta» | Botones de la barra | Decidir si hace falta con el dedo |
| Rueda sola (desplazar) | Un dedo en un hueco | Sí | — |
| Ctrl + rueda (tamaño, zoom) | Pellizcar | Sí (en la partitura y en el piano roll) | Comprobarlo en un Android de verdad |
| Rueda sobre una nota con teclas (duración, fuerza, semitono…) | Un modo por valor: en él, arrastrar la nota arriba o abajo lo cambia y sale una etiqueta con el número | Botón «↕ Rueda» de la barra (arrastrar hace de rueda) y las teclas de la barra | Modos con nombre («fuerza», «duración»…) en vez de combinaciones |
| Doble clic (propiedades) | Doble toque; o el menú de lo elegido | Doble toque | — |
| Teclado (Supr, Esc, flechas, deshacer, atajos) | Botones en pantalla; teclado numérico de figuras | Barra de abajo; la paleta ya es ese teclado de figuras | Sitio: la barra ocupa mucho |
| Herramientas de la paleta | Botones de modo (es justo la solución tipo) | La paleta | Que no tape la pantalla en un móvil |

## Lo que se ve al probarlo (versión web, móvil simulado)

- En vertical (412×915) y en horizontal (915×412) el programa abre y se maneja, pero: la paleta flotante tapa un tercio de la pantalla (en horizontal, también la pestaña «Piano roll»); en horizontal, el menú, los botones, la barra de estado y la barra de teclas se llevan casi la mitad del alto, y al piano roll le quedan menos de diez filas; las filas miden 11 puntos.
- Con tamaño de tableta las cosas caben (lo dices tú: «eso quizás valdría para tableta»).
- En móvil, obligar a horizontal no parece problema (también tuyo).
- No está probado en un Android de verdad.

## Fuentes

- Logic Pro para iPad, guía de Apple: piano roll (botones de función, «Multiple Select», copiar, recortar con tiradores, fuerza, añadir notas, ampliación al mantener): https://support.apple.com/guide/logicpro-ipad/lpip2bd3cd79/ipados · https://support.apple.com/guide/logicpro-ipad/lpip83b30b30/ipados · https://support.apple.com/guide/logicpro-ipad/lpipb3614476/ipados · https://support.apple.com/guide/logicpro-ipad/lpip383b00ed/ipados · https://support.apple.com/en-mo/guide/logicpro-ipad/lpipb2cc590e/ipados · https://support.apple.com/lt-lt/guide/logicpro-ipad/add-notes-lpip3d423c4b/3.3/ipados/26
- Cubasis 3, ayuda de Steinberg, editor de teclas (modos Select y Draw): https://download.steinberg.net/downloads_software/Cubasis/Cubasis_3_Web_Help/ED_MIDI.html · y la queja de usuarios de que el recuadro pide esperar un segundo: https://forums.steinberg.net/t/suggestions-for-the-piano-roll/1033260
- Android / Material Design, gestos y selección (mantener pulsado, mantener y arrastrar, pellizcar): https://m2.material.io/design/interaction/selection · https://m1.material.io/patterns/gestures.html · menús: https://developer.android.com/design/ui/desktop/guides/interaction/pointer-interactions
- «Designing for Touch» (Josh Clark), en UXmatters: el toque como sustituto de pasar por encima; mantener pulsado como clic derecho: https://www.uxmatters.com/mt/archives/2020/02/designing-for-touch.php
- Sibelius para móvil (Avid): arrastrar una nota para cambiar su valor, teclado numérico y menú «Crear»: https://apps.apple.com/ca/app/sibelius/id1503221259
