<!-- NOVEDADES.md -->
# Novedades de MIDI Score Recording Session

## 0.99.26 — 2027-01-02

- **Lo que tocas, transpuesto al llegar.** Cada teclado MIDI puede tener su transposición, en octavas y semitonos (Reproducir › Teclados MIDI), y cada pista la suya (Ajustes de la pista › Tocar y grabar); se suman. Así el glockenspiel o el bajo se tocan en el centro del teclado y suenan en su sitio. En la partitura queda lo que suena, también escribiendo por pasos. Las pistas de percusión no se transponen. La de cada teclado se guarda en el equipo; la de la pista, con la obra.
- **Cuantizar al grabar.** En la misma ventana: las notas se escriben ya ajustadas a la figura que elijas, el principio y, si quieres, también el final. Mientras tocas las oyes al momento, como las tocas.

## 0.99.25 — 2027-01-02

- **Las pestañas «Partitura» y «Piano roll», con la apariencia del tema.** Eran planas; ahora tienen el mismo volumen, brillo, redondeo y color que las pestañas de las ventanas, y cambian con el tema.

## 0.99.24 — 2027-01-02

- **El brillo, en la pestaña elegida de la ventana Temas.** La pestaña y su página son una sola pieza, y con el brillo «Doble» salía una franja clara que las cortaba por la unión. Ahora el rebote de luz va abajo del todo, en el borde de la página. Con «Satinado» y «Destellos», que también se cortaban ahí, el brillo se desvanece.

## 0.99.23 — 2027-01-02

- **Escribir en la partitura desde el móvil (versión web).** Primera entrega. En una pantalla táctil del tamaño de un móvil, el programa se coloca de otra forma. Es el mismo programa, con todo; en el PC y en las tabletas no cambia nada.
  - A la izquierda, una columna fina: el menú completo, reproducir (al sonar, parar; pulsado más de un segundo, grabar), la carpeta (abrir; pulsada, el menú Archivo), la paleta (enseña lo elegido; un toque la saca o la esconde), deshacer, rehacer, el piano roll y las teclas (Mayús, Ctrl, Supr, flechas, piano en pantalla...).
  - La paleta, con botones del tamaño de un dedo.
  - A la derecha, el canal del mezclador de la pista elegida. Se quita y se pone con Ver › Mezclador.
  - Un toque escribe la nota. Con el dedo apoyado sale una lupa a un lado, se mueve hasta donde toca y la nota se escribe al levantarlo. Deslizar rápido desplaza la partitura; pellizcar le cambia el tamaño.
  - Los menús se abren de uno en uno, con «Volver», y los largos siguen en «Más».
  - Con el primer toque pasa a pantalla completa y en horizontal (en Android).
  - Ver › «Disposición de móvil»: al quitarla, como en el PC.

## 0.99.22 — 2027-01-02

- **Al volver a abrir una obra, cada teclado MIDI vuelve a su pista.** El `.session` solo guardaba el nombre del teclado, y ese nombre lo reparte cada equipo («SMK25», «SMK25-2»), así que no siempre se encontraba. Ahora guarda también qué aparato es, en cada equipo donde se use:
  - si los nombres han cambiado, se busca el aparato y no el nombre;
  - si no estaba enchufado al abrir la obra, va a su pista en cuanto se enchufa;
  - si la obra viene de otro equipo o de la web, donde el aparato se llama de otra forma, se usa uno del mismo modelo.
- Lo mismo para las pistas que suenan por una **salida MIDI**: antes, en otro equipo, se quedaban mudas.
- Dos teclados iguales que se cambian de USB y vuelven a su sitio conservan cada uno su nombre (antes se podían cruzar).
- Las obras guardadas hasta ahora no llevan ese dato: ábrelas, comprueba que cada teclado está en su pista y guárdalas una vez.

## 0.99.21 — 2027-01-02

- **Sincronizar el trabajo entre tus equipos: ya nunca te cambia lo que tienes delante.** Lo que llega de otro equipo no se pone solo. Si es otro proyecto, se baja sin enseñarlo (así abrirlo es inmediato) y se ofrece: sale un aviso con el botón «Abrir», y el botón de la barra de estado lleva una marca naranja mientras haya otro proyecto esperando.
- **El botón de la barra de estado**, cuando hay algo que elegir, abre un menú pequeño: «Abrir «...» (de tal equipo)» y «Sincronizar lo que tengo aquí» (o «Dejar de sincronizar», si ya estaba activado). Sin nada que elegir, activa o desactiva, como antes.
- **Al activarlo no se carga nada.** Lo que tienes, aunque esté vacío, es lo que se sincroniza en cuanto hagas algo en él. Lo que había compartido queda en las copias de seguridad de este equipo.
- **Al arrancar con la sincronización activada** se empieza de cero (o con tu última obra, si tienes marcada esa casilla), sin esperar a nada. Si en otro equipo hay otro proyecto, llega el aviso; si no lo abres y te pones a trabajar, lo tuyo pasa a ser lo compartido.
- **El mismo proyecto sí se actualiza solo.** En cuanto abres en un equipo el proyecto de otro, es el mismo en los dos, y los cambios de uno llegan al otro, como antes. También si es un archivo tuyo que ya se compartía: al volver a abrirlo sigue siendo el mismo proyecto, y «Guardar» sigue guardando en su archivo.
- **«Nuevo» ya no apaga la sincronización.** El proyecto que dejas queda ofrecido en el botón, por si quieres volver a él.
- Al conectar tu cuenta en un equipo nuevo, si los demás sincronizan su trabajo ya no se pregunta nada: se dice, con un botón para abrirlo ahí.

## 0.99.20 — 2027-01-01

- **Archivo › «Abrir reciente».** Las diez últimas obras abiertas o guardadas en este equipo, la más reciente arriba. Las que ya no están en su sitio no salen. Abajo, «Vaciar la lista».
- **Abrir la última obra al iniciar.** Una casilla en Configuración › Este equipo › «Al abrir el programa». Viene sin marcar. Tras un cierre de golpe no se usa: ahí se pregunta qué recuperar, como siempre. En la versión web, donde al volver se preguntaba si recuperar lo que había abierto, con la casilla marcada se sigue con ello sin preguntar.
- **Compartir el trabajo entre tus equipos (el botón de la barra de estado): gana lo último que tocaste.** Antes, al activarlo, un proyecto recién creado que aún no tenía notas se daba por vacío y se cambiaba por el que ya había compartido; y si tenía notas, se preguntaba cuál. Ahora no pregunta:
  - Si este equipo está de cero, sin tocar nada, sigue al trabajo compartido (como antes).
  - Si aquí hay algo tuyo más reciente que lo compartido, pasa a ser él lo compartido. Lo que había queda en las copias de seguridad de este equipo: un aviso lo dice, con un botón para verlas.
  - Si lo compartido es más reciente que lo de aquí, se pone lo compartido. Lo de aquí sigue en su archivo y en las copias de seguridad.
  - Un proyecto sin notas pero con cambios (pistas, instrumentos, tempo...) ya cuenta como trabajo: también se comparte.
- Con «Abrir la última obra al iniciar» y el trabajo compartido a la vez: si en otro equipo hay algo más nuevo, se pone eso; si no, se queda la obra de aquí, y no se manda nada hasta que la toques.
- Al abrir el programa, lo que se toque en el momento en que se mira qué hay en tus otros equipos ya no pasa por delante del trabajo compartido: queda en las copias de seguridad.

## 0.99.19 — 2027-01-01

- **Los dos fondos de Navidad son dibujos nuevos, hechos para el programa.** En Temas › Partitura y fondo › Elegir..., «Fondos del programa»: la noche de Navidad (luna llena, un trineo con renos, una cabaña con luz y un muñeco de nieve) y el bosque nevado con aurora y abetos con luces. Son dibujos, no fotos.
- Sustituyen a los dos paisajes de antes. Si tenías uno de aquellos puesto en un tema, lo conservas tal cual: ahora cuenta como una imagen tuya.
- Los dibuja el propio proyecto, forma a forma (`tools/fondos/hacer_fondos.py`), igual que los copos de nieve de la 0.99.18.

## 0.99.18 — 2027-01-01

- **Copos de nieve nuevos, dibujados para el programa.** Las tres texturas de copos («muchos», «estampado» y «sueltos, nevando», en el grupo «Nieve» de la lista de texturas) llevan copos nuevos: 19 dibujos propios de cristales de seis brazos, más finos y más nítidos que los de antes. Se eligen igual y llenan lo mismo; si un tema tuyo las usa, se verá con los copos nuevos.
- Los de antes salían de tres imágenes de las que no se recuerda el origen. Estos los dibuja el propio proyecto, trazo a trazo (`tools/copos/hacer_copos.py`), así que son suyos.

## 0.99.17 — 2027-01-01

- **Preparado para la tienda de Microsoft. Todavía no está en ella.** Desde esta versión, cada versión se monta también como paquete para la Microsoft Store y se prueba así en un Windows de pruebas antes de publicarla aquí: se instala, se abre, abre una obra con doble clic, busca plugins y transcribe un piano. El paquete no se envía a la tienda: queda hecho y probado.
- **Es el mismo programa.** Cuando se abre instalado desde la tienda lo sabe, y entonces:
  - **no se actualiza solo:** las versiones nuevas las reparte la tienda. Ayuda › Buscar actualizaciones… lo dice;
  - **lleva dentro** los sonidos realistas y la transcripción de piano, y no descarga nada para eso;
  - **no apunta los tipos de archivo en el registro de Windows:** los declara el paquete. Las obras `.session` se abren con doble clic y los MIDI salen en «Abrir con». En Configuración › Este equipo queda el botón que lleva a la página de Windows;
  - **no escribe nada en su carpeta:** los datos van en la del usuario.
- **Fuera de la tienda no cambia nada.** El instalador de Windows, Linux y la versión web siguen igual.
- Cómo se hace y cómo se prueba: `docs/TIENDA.md`.

## 0.99.16 — 2027-01-01

- **Temas: tres colores para los tres estados de una nota o un símbolo.** En Ver › Temas…, «Partitura y fondo», hay una fila nueva, «Estados», con tres colores: **Seleccionado**, **Bajo el ratón** y **Sonando**. Valen para la partitura y para el piano roll. «Bajo el ratón» es nuevo (antes era un rojo fijo); «Sonando» es el que se llamaba «Nota que suena».
- **«Seleccionado» tiene color propio.** Antes las notas seleccionadas salían de «Lo elegido», que también pinta las filas de las listas y los menús, y la partitura lo aclaraba por su cuenta si era oscuro (con el azul marino se veían de otro azul). Ahora se ve justo el color que se pone, y «Lo elegido» queda para listas, menús y la pista elegida. Los temas que ya había se ven igual: su «Seleccionado» nace con el color que se veía. Con él van también el cursor, la guía de dónde va a quedar lo que se coloca y el recuadro de selección, como hasta ahora.
- **Bajo el ratón, todo igual.** Una dinámica, un regulador, un pedal, un cambio de instrumento o una marca de tempo bajo el ratón se ponen del color de «Bajo el ratón», como las notas (antes se ponían como si estuvieran seleccionados). El anillo del ratón de quien miras en una sesión compartida usa ese mismo color.
- **Piano roll: el teclado sigue los mismos tres estados.** La tecla de la fila que hay bajo el ratón se tiñe de «Bajo el ratón», y la que se pulsa (suena) o toca la reproducción, de «Sonando» (antes, la de bajo el ratón y la pulsada iban con el color de lo elegido).
- **Temas:** en esa página, «Línea de reproducción» pasa a su fila, «Reproducción».
- **Piano roll con el dedo (Android, iPad): un toque ya hace de clic.** Con la herramienta de la nota, un toque pone la nota; con la flecha, lleva el cursor. Antes un toque en un hueco no hacía nada (solo se podía desplazar la vista). Arrastrar con el dedo en un hueco sigue desplazando.

## 0.99.15 — 2027-01-01

- **Piano roll: los colores salen del tema.** Se pinta con los mismos datos del tema que la partitura (Ver › Temas…, pestañas «Partitura y fondo» y «Pistas con color»), y cambia al momento al cambiarlos. El fondo es el que la partitura pinta para la pista en edición: el papel, con su textura y con la imagen de detrás, y encima el velo de la pista (el mismo color que tiene su franja en la partitura; antes era el papel liso). La rejilla y las rayas, del color del pentagrama. Las barras, de la tinta de las notas, más viva cuanto más fuerte suena. Lo elegido, la nota que suena y la línea de la reproducción, con sus colores del tema, como ya iban.
- **Piano roll: el teclado, con el papel y la tinta del tema.** Las teclas blancas son del color del papel y las negras del de las notas; las rayas entre teclas, del color del pentagrama; «C4» y «Fuerza», del color del texto (antes eran grises fijos). Con un papel oscuro y notas claras, las teclas blancas siguen siendo las claras, para que se lea como un piano. Las filas de las teclas negras se marcan con esa misma tinta.
- **Piano roll: pistas con color propio.** Las barras llevan el tono de la pista con la saturación y el brillo que el tema da a las pistas con color en la partitura (antes, el color tal cual), y el velo del fondo lleva también su tono. Si ese color casi no se distinguiría del papel, se oscurece lo justo para verse. En una pista con color, lo elegido lleva además el contorno de la tinta de las notas, para distinguirse aunque el color de la pista se parezca al de lo elegido.
- **Temas:** la ayuda de «Partitura y fondo» y la de la fila «Partitura (pista en edición)» dicen qué usa el piano roll. Sigue fijo, igual que en la partitura, el rojo de la nota bajo el ratón (el tema no tiene un color para eso).

## 0.99.14 — 2026-12-31

- **Piano roll (editor de teclas), en el sitio de la partitura.** Encima de la partitura hay dos pestañas, «Partitura» y «Piano roll» (también Ver › Piano roll, Ctrl+4; Ctrl+1 vuelve a la partitura): la zona de arriba enseña una cosa o la otra, y el mezclador se queda abajo. Es la misma música vista por teclas, al estilo del de Nuendo: el teclado a la izquierda (suena al pulsarlo), cada nota una barra tan larga como dura, con su nombre, y debajo un carril con la fuerza de cada nota. Enseña la pista en la que estás (su nombre sale junto a las pestañas).
- **Piano roll: la misma regla que la partitura.** Cada nota está a lo ancho en el mismo punto en los dos sitios: el zoom y el desplazamiento son los mismos, y al cambiar de pestaña nada se mueve de sitio. La regla de compases, el cursor, la línea de reproducción, el bucle y la línea de «dónde va a quedar» son los de siempre; al reproducir, las notas y las teclas que suenan se iluminan.
- **Piano roll: las mismas normas que en la partitura.** Las herramientas de la paleta y la figura elegida; un clic pone una nota (en la casilla donde se pulsa y en esa tecla), arrastrar la mueve (a los lados, por las muescas de su figura; arriba y abajo, por teclas), Mayús/Ctrl + clic añade o quita, arrastrar en vacío es el recuadro; la goma, las tijeras y el pegamento; el menú del clic derecho y las propiedades con doble clic; copiar, cortar, pegar y deshacer; el teclado entero (escribir notas, flechas, figuras). Con las teclas pulsadas después del clic: Mayús, la mitad de la muesca; Ctrl+Mayús, la cuarta parte; Mayús+Alt, de tresillo; Alt sola, una copia; Mayús arrastrando hacia arriba o abajo, solo la altura. Con Alt pulsada antes del clic en una nota, arrastrar hace un glissando hasta la nota donde se suelta (la siguiente y de otra altura; si ahí no hay ninguna, se pone una nueva), con su línea a trazos y el porqué cuando no se puede. La rueda sobre una nota hace lo mismo con las mismas combinaciones (Ctrl, más larga o más corta; la fuerza; cuánto suena; la articulación), con la etiqueta de siempre; la de la alteración, aquí, sube o baja un semitono.
- **Piano roll: lo propio.** Tirar del final de una barra la alarga o la acorta (todas las elegidas a la vez), por las muescas de la figura de la paleta. En el carril de abajo se dibuja la fuerza: un clic la pone, arrastrar por encima de varias dibuja una rampa y, con notas elegidas, solo cambian esas; se oye cómo queda. La barra enseña lo que suena lleno y, si suena menos de lo escrito (staccato), el resto más claro. La rueda sola sube y baja por el teclado; al cambiar de pista o abrir otra obra, la vista va a donde están sus notas; al volver de la partitura está donde se dejó, y si cambia el alto de la zona (la ventana, el mezclador) lo que estaba en medio sigue en medio.
- **Aditivo:** el aviso de «doble clic: como viene de fábrica» de cada mando llega también a la casilla del número (preparado para cuando los textos de ayuda salgan en las ventanas aparte).

## 0.99.13 — 2026-12-31

- **Aditivo, más fácil de manejar: retoques de una vez.** Debajo de las barras hay una fila «Retocar» con lo que se suele querer, sin ir barra por barra: «Más brillante», «Más apagado», «Suavizar», «Más larga», «Más corta», «Más ruido» y «Menos ruido». Valen para la zona elegida o, marcando «Todas las zonas», para todas a la vez. Cada pulsación suena.
- **Aditivo: «Deshacer» y «Rehacer»** (también Ctrl+Z y Ctrl+Y), arriba, para todo lo que se toque en su ventana: una barra, un retoque, un mando, quitar un parcial o elegir otro sonido de la lista.
- **Aditivo: la tira de zonas es también un teclado.** Debajo de las zonas están las teclas: la que se pulsa, suena, y se elige la zona a la que pertenece.
- **Aditivo: doble clic en un mando lo deja como viene de fábrica**; arrastrando con Ctrl va más fino.
- **Tema: cuatro tipos de brillo más y cuatro remates del borde** (Ver › Temas… › pestaña «Relieve y forma»). Brillos: «Cristal» (la mitad de arriba clara, con el borde curvo), «Satinado» (una banda suave a media altura, como metal), «Doble» (franja arriba y luz de rebote abajo) y «Destellos» (dos rayas de luz en diagonal). «Borde», nuevo: «Canto de luz», «Contorno», «Chaflán» y «Hundido», con el grosor, la opacidad y el degradado de «Grosor del borde» y los mandos de al lado. Valen para botones, mandos y piezas; los temas de antes se quedan como estaban.
- **Tema: el color del brillo y el del contorno se eligen, cada uno por su lado.** Un cuadro de color a la derecha de «Tipo de brillo» (vale para todos los tipos de brillo, la nieve incluida) y otro a la derecha de «Borde» cuando el borde es «Contorno». De fábrica, blanco y negro. Cambiar uno no toca el otro, y nada de esto es obligatorio: si no se toca, no hay borde y el brillo es blanco, como siempre. Lo dice también el texto de ayuda de esa pestaña.
- **Tema: al elegir un borde, se ve.** En los temas que tenían la «Opacidad del borde» a 0 (el de fábrica, por ejemplo), al elegir un borde se pone a 55; si no, se elegía y no pasaba nada.

## 0.99.12 — 2026-12-31

- **Aditivo: los parciales y el ruido, como barras o como una curva.** Dos botones encima de las barras, «Barras» y «Curva»: la curva pasa por los mismos valores, con un punto por cada uno, y se dibuja arrastrando. En las dos vistas, arrastrar de lado dibuja también lo que queda en medio (antes se saltaba barras si se iba deprisa). Lo que se elija se recuerda.
- **Aditivo: sus pantallas, como las de los otros instrumentos.** Las zonas, los momentos, los parciales y el ruido se ven sobre fondo oscuro con trazo verde, igual que la onda del sintetizador FM, los operadores del FM de 6 y la muestra del de muestras.
- **Teclados MIDI en Windows: si se enchufa uno y no aparece, el programa cierra todos sus puertos MIDI y los vuelve a abrir solo**, que es lo que arreglaba reiniciarlo. Lo hace una vez, algo más de un segundo después de enchufar, solo si lo enchufado es un aparato de sonido o MIDI (un disco o un ratón no cuentan) y solo si la lista de aparatos sigue como estaba.
- **FM de 6: «Encendido» se lee** (era gris claro sobre gris claro).

## 0.99.11 — 2026-12-31

- **Un tipo de instrumento nuevo: «Aditivo».** Está en la ventana de la pista, entre los tipos (GM, FM, FM6, **Aditivo**, Muestras, Plugins, MIDI). Un sonido aditivo dice, parcial a parcial, lo fuerte que suena cada uno en cada momento de la nota, y lo mismo el ruido, repartido en 24 bandas. Es justo lo que sale de medir un instrumento en una grabación (cada armónico y cómo se apaga), así que sirve para calcar uno que ya suena en algún sitio. Tiene zonas (cada nota medida; entre dos, se funde una con otra), vibrato con su retardo, trémolo, deriva del tono, eco, y cómo cambia con la fuerza de la tecla. Una batería es un sonido con una zona por tecla.
- **Su ventana.** A la izquierda, los bancos y sus sonidos. A la derecha, las zonas sobre las teclas, los momentos, y las barras de los parciales y del ruido en el momento elegido: se arrastra una barra y suena ya cambiado (hasta abajo, callado; con Mayús, en todos los momentos a la vez). Clic derecho en una barra o en un momento: quitar un parcial, cambiar cuántas veces la nota es, dónde se queda sostenida la nota, cambiar el tiempo. Debajo, los datos de todo el sonido. Se guarda en «Los tuyos», y se importa y se exporta en archivos `.aditivo` (un sonido o un banco entero), que también se pueden soltar sobre la ventana y publicar en el escaparate.
- **Un banco de fábrica: «Primera órbita».** Cinco sonidos medidos en las pistas separadas de esa canción: el teclado que canta (con su vibrato de 6,5 veces por segundo), el bajo apagado, la guitarra rasgueada, las campanillas y la batería (bombo, caja, caja de redoble, charles y pandereta, en sus teclas de General MIDI). Y tres sonidos «De partida» para hacer otros: una sierra suave, una campana y un golpe de ruido.

## 0.99.10 — 2026-12-30

- **En Windows, los teclados MIDI se pueden desenchufar y enchufar con el programa abierto.** Windows seguía diciendo que un teclado abierto estaba ahí después de desenchufarlo, y al volver no avisaba: se quedaba mudo hasta reiniciar el programa. Ahora se nota en el momento, se cierra la conexión muerta y al volver suena en su pista. Y si uno recién enchufado tarda en estar listo, se le espera.
- **La pista conserva su teclado al volver a abrir la obra, también con dos teclados iguales de varios puertos.** Windows numera los puertos según el orden en que los encuentra, y de un arranque a otro podían intercambiarse. Ahora cada teclado se reconoce por el aparato, no por el nombre que le toque ese día.
- **Un teclado con varios puertos sale en una sola línea** («SMK25, 2 puertos») y va entero a su pista. Si por cada puerto llega algo distinto, se separan solos.

## 0.99.9 — 2026-12-28

- **Un teclado MIDI, una pista.** El que se asigna a una pista toca solo esa, y la pista suena solo con él, esté elegida o no. Antes el mismo teclado se podía quedar puesto en dos pistas, y otro teclado podía tocarla si estaba elegida.
  - Al marcarlo en una pista deja la que tuviera; en la lista se ve cuál es («ahora en 2 - Pista 2»). En las obras guardadas con un teclado en dos pistas, se lo queda la primera.
  - «Solo estos» ya no marca por su cuenta el primero de la lista: se marca el que se quiera (al tocarlo se enciende su piloto).
  - Al grabar y en la entrada paso a paso, igual.
- **Un teclado que entra por dos puertos cuenta como uno.** Algunos mandan lo mismo por dos a la vez: con uno de ellos asignado, el otro seguía tocando la pista elegida, y sin asignar cada nota sonaba y se grababa dos veces. El programa lo nota al tocar unas pocas notas, los junta en una línea y lo recuerda.
- **Dos teclados iguales conservan cada uno su nombre** aunque se enchufen o se encuentren en otro orden: antes podían intercambiarse, y con ellos las pistas.

## 0.99.8 — 2026-12-28

- **La tecla `*` empieza y detiene la grabación**, la del teclado normal y la del numérico, también con el teclado del ordenador como piano. F6 sigue igual, y se puede cambiar en los atajos («Grabar / detener la grabación»).
- En la web, una tecla que se escribe con Mayús (como `*`) podía quedarse como pulsada si se soltaba antes Mayús.

## 0.99.7 — 2026-12-28

- **Una obra se ve con sus paletas, su mezclador y sus botones tal como se guardó (o publicó), también al escucharla desde Nube / Social:** con sus tamaños en %, acoplados o sueltos, encogidos u ocultos. Para la escucha no se aplica nada propio. Al parar, vuelve lo tuyo. Los tamaños se respetan aunque se guardara en otro tipo de equipo (antes no).
- **Se decide en Configuración › Aspecto › Tamaños y paleta: «Restaurar paletas, mezclador y botones como se guardaron en la sesión».** Quitado, al abrir o escuchar una obra se quedan como los tienes tú. Antes iba junto con «usar el tema con que se guardó», que ahora es solo el tema.
- Se retira lo que hacía la 0.99.6 al abrir una obra (no dejar que ocultara, encogiera ni soltara nada).

## 0.99.6 — 2026-12-28

- **Escuchar una obra desde Nube / Social ya no oculta el mezclador ni la paleta.** Su partitura ocupa solo el sitio de la tuya; el mezclador (que sigue siendo el de tu obra) y la paleta, acoplada o suelta, se quedan donde están, también mientras la obra se baja y se abre.
- **Abrir una obra ya no te quita nada de lo que tienes a la vista.** Cada obra guarda la disposición de la ventana, y una guardada con el mezclador oculto lo ocultaba al abrirla, y así se quedaba para las siguientes: parecía que no se había cargado. Lo mismo con el mezclador o la barra encogidos y con la paleta suelta. Ahora una obra puede sacar lo que tenías oculto, pero no ocultar lo que ves. Al elegir un tema con «Usar» no cambia nada: aplica su disposición entera, como antes.

## 0.99.5 — 2026-12-28

- **Buscar plugins ya no deja parado el programa.** La búsqueda corría en el mismo hilo que dibuja la ventana: con cada plugin que tardaba, todo se quedaba quieto. Ahora va aparte y, debajo de la lista, se ve cómo va: el plugin que se prueba, cuántos van y cuántos son, los encontrados, los que fallan y, si uno tarda, cuánto lleva. La lista se llena según aparecen. Se puede cancelar en cualquier momento y se puede cerrar la ventana y seguir trabajando: al acabar, un aviso dice el resultado.
  - Solo cuenta los nuevos y los que han cambiado. Cancelar a medias ya no deja desactivado el plugin que se estaba probando.
  - «Reintentar los que fallaron» y soltar un plugin encima de la lista van igual.
- **Al abrir una obra con plugins, se ve cuál se está cargando** («Cargando Pro-Q 3 · plugin 3 de 8») y con su barra. Se cargan de uno en uno y la ventana se dibuja entre uno y otro. Mientras un plugin se crea, el programa no responde: eso lo decide el plugin.
- **Los teclados MIDI se abren solos.** Si uno no se dejaba abrir (aún estaba arrancando, o lo tenía otro programa), había que ir a Configuración y pulsar «Abrir otra vez». Ahora se insiste hasta que se abre, y solo se avisa si pasan 5 segundos.
  - Tras suspender el equipo, se abren todos de nuevo.
  - En Windows, donde cada teclado solo lo puede tener un programa, la versión web lo suelta cuando su pestaña no se ve.
  - La web dice ahora si un teclado no se ha podido abrir (antes parecía abierto y no sonaba).
  - «Abrir otra vez» se queda para un apuro: cierra todas las entradas y las vuelve a abrir, también las que parecen abiertas.
- **Lo demás que podía tardar sin decirlo:** abrir y guardar obras grandes o con plugins, importar un SF2, abrir sonidos grandes, buscar otra salida de audio y Configuración › Audio y dispositivos avisan de lo que hacen. Mandar el sonido a una tele DLNA o parar un Chromecast ya no espera a que conteste la tele.
- El registro (Ayuda) apunta cualquier parada de más de un segundo, con lo que se estaba haciendo.

## 0.99.4 — 2026-12-28

- **Al abrir un MIDI, la batería (canal 10) entra ya separada:** una pista por instrumento, cada una con sus dinámicas. Suena igual. Si la prefieres en una sola pista, en Configuración › MIDI; o de una vez, con Pista › Unir a esta pista › Toda la percusión. Las obras guardadas (.session) se abren como estaban, y un MusicXML, como esté escrito.
- **Lo tocado a la vez se escribe junto también entre pistas de percusión.** Una caja tocada un pelo después del charles se escribe en el mismo sitio que él, aunque vaya en otra pista.

## 0.99.3 — 2026-12-28

- **Arreglado en Safari (iPad, iPhone y Mac): Abrir no hacía nada desde el menú, ni después de contestar «Guardar» o «No guardar».** Safari solo dejaba sacar el selector de archivos dentro del propio toque, y se quedaba callado: por eso con el botón funcionaba y con el menú no. Vale para todo lo que elige un archivo (importar, SF2, temas, imágenes). Si aun así no deja, sale un botón «Elegir archivo…», y también después de guardar en el iPad, para que la descarga y el selector no se pisen. Los enlaces a otras páginas tenían lo mismo.
- **Arreglado: «Nuevo» con una obra de la nube sin guardar.** Al contestar «Guardar» se guardaba solo en ese equipo; ahora también sube a tu nube, como con Abrir.
- **Separar la percusión en pistas.** Pista › «Separar la percusión: una pista por instrumento» (también con clic derecho en su nombre). Cada instrumento va en la suya, con su línea, como la percusión en una partitura de orquesta: bombo, caja, charles, timbales, crash, ride... Lo que son maneras de tocar el mismo se queda junto: el charles abierto y cerrado, en la misma línea con «o» y «+», y el del pie debajo; la caja con su golpe de aro. Cada pista lleva el instrumento, los efectos y el volumen de la de antes, y las dinámicas que le tocan: suena igual que sin separar. Si la pista lleva un plugin, se avisa antes de cuántas copias suyas se van a abrir.
- **Unir pistas, más fácil.** Pista › «Unir a esta pista» (o clic derecho en su nombre) enseña las que se le pueden unir; en la percusión, también «Toda la percusión». Las notas conservan la fuerza con la que sonaban y las dinámicas se juntan (antes, las de la pista que desaparecía se perdían).
- **Deshacer devuelve también el instrumento.** Al deshacer el borrado de una pista, volvía con el sintetizador básico; ahora vuelve con su plugin, sus sonidos y sus efectos.
- **El trabajo compartido trae también los SF2.** Si la obra suena con un SF2 que en ese equipo no está, el otro lo manda y aquí llega aparte, sin parar nada: un aviso dice cuánto lleva, con un botón «Ahora no», y al terminar la obra suena con él. Va cifrado, como lo demás. Hasta 70 MB por archivo.
- **Arreglado en la web: «Guardar» no entregaba nada si la obra la habías abierto desde un archivo de tu equipo.** Se guardaba solo dentro del navegador. Ahora descarga el archivo, igual que con una obra nueva.
- En una línea, los golpes que son del mismo instrumento ya no se reparten en sitios distintos.

## 0.99.2 — 2026-12-27

- **Un SF2 para cada pista.** En Pista › Instrumento › GM SF2, «Elegir o importar el SF2» pone un archivo .sf2 solo en esa pista; las demás siguen con el de Configuración. Los que importas quedan guardados en el programa, para usarlos en otras pistas y en otras obras.
- **«Aplicar a las otras pistas».** Pone ese SF2 en las demás pistas General MIDI (OPL o SF2), cada una con su número de instrumento. Si alguna pide un número que ese SF2 no trae, se avisa antes; y se puede deshacer.
- **Los sonidos, dentro del archivo de la obra, si quieres.** En Archivo › Sonidos dentro del archivo: ninguno, solo los instrumentos que usa (el SF2 recortado, y los sonidos OPL que tengas cambiados) o los SF2 enteros. Así suena igual en otro equipo. Las muestras y los sonidos FM van dentro siempre, como hasta ahora.
- **Y se pregunta al guardar.** La primera vez que guardas una obra que suena con un SF2 que otro equipo puede no tener, eliges: solo lo que usa, entero (dice cuánto ocupa) o no. Se recuerda en la obra. Al publicar, la misma elección está junto a «Con su sonido grabado».
- **Si abres una obra que usa un SF2 que en ese equipo no está,** se avisa de qué pistas son, con un botón para importarlo; mientras, suenan con el de Configuración.

## 0.99.1 — 2026-12-27

- **Arreglado: Solo y Mute no hacían nada en la pista elegida.** La elegida es la que suena con tu teclado, y por eso se dejaba abierta; pero sonaba también lo escrito. Ahora, con otra en Solo o con su Mute, se calla lo escrito y solo se oye lo que tocas en ella.
- **Efectos en estéreo.** Algunos plugins se abren en mono aunque puedan trabajar en estéreo: ahora se les pide el estéreo. A los que solo saben trabajar en mono les llega la mezcla de los dos canales (antes, solo el izquierdo), y lo que sacan va a los dos (antes, el derecho se quedaba sin efecto). Al poner uno así sale un aviso y, si tienes instalada su versión estéreo, un botón para cambiarlo. Cómo trabaja cada uno, en su menú (clic en FX).
- **Espacio reproduce y para también con el teclado dentro de un plugin** (en Windows), salvo si estás escribiendo en un campo suyo. Esc sale de ese campo; otra vez Esc cierra la ventana.
- **«Ninguno», lo primero de la lista** de efectos y de la de instrumentos VST.
- **La cadena de efectos se ve.** Con más de uno, en el mezclador pone «FX 2: ...», y al añadir otro la ventana dice detrás de cuál va, o a cuál sustituye.
- En la lista de efectos por tipo, los que acaban en «Stereo» ya no van todos a «Estéreo y espacio»: van a lo que hacen.

## 0.99.0 — 2026-12-27

- **Los sonidos de un SF2, con sus nombres de verdad.** En Pista › Instrumento › GM SF2 sale lo que trae el archivo que tengas puesto, y no los 128 nombres del estándar. También en el mezclador, en los cambios de instrumento de la partitura y al pasar de un instrumento al siguiente con un atajo. Encima de la lista dice qué archivo es y cuánto trae. (Dentro de un SF2 los nombres solo pueden tener 20 letras: por eso alguno sale cortado.)
- **Una pista que pide un instrumento que el SF2 no trae, lo dice,** y suena con el primero que haya.
- **«Equipo» en vez de «dispositivo»** al hablar de tus ordenadores, tabletas y móviles. «Dispositivo» queda solo para los de MIDI y de audio.

## 0.98.0 — 2026-12-27

- **Trabajo compartido entre tus dispositivos: ahora se anuncia, y se puede parar ahí mismo.** Al abrir el programa con ese modo encendido sale un aviso, «Un momento: sincronizando con tus otros dispositivos», con el botón «Dejar de sincronizar». Si llega un trabajo, el aviso dice cuál y de qué equipo, y se queda hasta que lo cierras o cambias algo. Si pulsas el botón antes de que llegue, no se pone; si ya había llegado sobre una partitura en blanco y no lo has tocado, vuelves a la partitura en blanco y a tu tema.
- **Archivo › Nuevo apaga el trabajo compartido en ese equipo.** Antes, a los pocos segundos volvía a ponerse el trabajo de fuera, con su tema. El aviso trae un botón para volver a seguirlo.
- **Arreglado: un teclado MIDI enchufado que no sonaba.** En Windows, un teclado solo lo puede tener un programa a la vez. Si al arrancar lo tenía otro (la versión web en el navegador, por ejemplo), aquí se quedaba apagado para siempre, y ni desenchufarlo lo recuperaba. Ahora se dice quién lo impide y se vuelve a intentar al volver al programa o al enchufarlo. Los que apagues tú en Configuración siguen apagados (si ya tenías alguno apagado, apágalo otra vez).

## 0.97.1 — 2026-12-27

- **En la web, una pestaña que dejas abierta también se entera de que hay versión nueva.** Solo se miraba al abrir la página, así que podía seguir días con la vieja. Ahora se mira cada vez que vuelves a ella; cuando la nueva está bajada, sale el aviso con «Usar ahora».

## 0.97.0 — 2026-12-27

- **Las muescas de la regla son las de la figura elegida**, como en Recording Session y Studio 4: ninguna es más pequeña que lo que dura la figura, y no se puede poner en otro sitio. En un 4/4, la redonda va al principio del compás, la blanca en 1 y 3, la negra en cada tiempo, y así hasta la fusa. Los tiempos donde esa figura no puede empezar se ven como una raya baja y clara. Con puntillo, van de dos en dos (la que lleva el puntillo y la que lo completa); en 6/8, 9/8 y 12/8, se cuentan en cada grupo de tres corcheas.
- **Al arrastrar una nota, igual:** la regla enseña las muescas de esa nota, y va a ellas. Para dejarla entre medias, Mayús (la mitad), Ctrl+Mayús (un cuarto) o Mayús+Alt (tresillo) después del clic, como antes; la regla enseña las que valen.
- **Arreglado: la raya del compás en la regla y la barra en la partitura** podían quedar a un punto una de otra.
- **Arreglado: en la ventana Pista, el volumen en números pisaba el botón Rec.**

## 0.96.0 — 2026-12-27

- **En la web, la cuenta de GitHub no se pierde al cerrar la pestaña.** Se perdía siempre si la conectabas en una página abierta con un enlace a una obra (esa página no guarda nada), y a veces si cerrabas mientras se guardaba algo grande, como los sonidos. Ahora se apunta aparte y en el acto. Si al abrir falta en lo guardado, se recupera sola y abajo se dice por qué faltaba.
- **En la web, lo pequeño se guarda antes que lo grande**: tus opciones, tus temas y la obra ya no esperan a que acaben de guardarse los sonidos.
- **Barra de arriba, con la ventana estrecha** (un iPad en vertical): los textos del tempo ya no quedan montados sobre los pilotos In y Out.

## 0.95.0 — 2026-12-27

- **La cuenta de GitHub ya no se pierde por un corte.** Al abrir Nube / Social, si GitHub no contestaba (un momento sin wifi al despertar el iPad, por ejemplo), el programa te daba por desconectado y pedía el token otra vez, aunque seguía guardado. Ahora lo intenta de nuevo y, si sigue sin poder preguntar, sigues conectado. Si GitHub rechaza el token, «Conectar...» dice por qué y trae el que tenías ya puesto.
- **En la web, lo que guardas se guarda también después de cambiar de app.** El iPad puede cerrar el almacén del navegador mientras estás en otra; el programa no se enteraba y no guardaba nada más hasta recargar. Ahora lo vuelve a abrir, y si no puede guardar, lo dice.
- **En la web, si el navegador devuelve el almacén vacío cuando antes tenía datos**, el programa pregunta en vez de empezar de cero y guardar encima.

## 0.94.0 — 2026-12-27
- **La percusión de los FM6 (DX7), aparte.** En la lista de instrumentos, junto a la búsqueda: «Todos», «Percusión» y «Lo demás», cada uno con cuántos hay. Se combina con lo que escribas.
  - Se reparten por el nombre (COWBELL, K SNARE, Claves...). Si alguno está donde no es, clic derecho en él lo cambia de grupo, y se queda así esté en el banco que esté.
  - En la ventana de los FM6, el último de los bancos es **«Percusión, de todos»**: la de todos los bancos junta. Se puede exportar como `.syx`.
- **Pestañas sin líneas dobles:** la pieza llena su contorno, y entre dos pestañas hay una sola línea.
- **Pie del mezclador:** el volumen en números de cada pista y la fila de FX del Master quedan a la misma altura y separados del borde. Lo pisaban, y se notaba en los temas con borde ancho.
- Al cambiar de tipo de instrumento, la lista empieza por el principio.
- **Para el dueño de lo de fábrica (la cuenta enderHugin):** en Temas, «Guardar como ▾» deja elegir entre tus temas y los de fábrica.

## 0.93.0 — 2026-12-27
- **La percusión se escribe como percusión.** Las pistas del canal 10 van en su propio pentagrama, con la clave neutra. También las de tus obras de antes, al abrirlas. No cambia nada de cómo suenan.
  - **Cada sonido, en su sitio y con su cabeza:** en aspa los platos, normal los tambores, y rombos y triángulos la percusión menor. Lo que se toca con las manos lleva la plica hacia arriba; lo de los pies (bombo y pedal del charles), hacia abajo.
  - **Charles:** abierto con «o» encima y, al cerrarlo, «+».
  - **La figura que corresponde:** los golpes de un MIDI duran un instante y salían como semifusas entre silencios. Ahora cada uno se escribe hasta el golpe siguiente.
  - **Una sola línea** si la pista toca un solo sonido (un triángulo, un bombo suelto). Se cambia con doble clic en la clave: cinco líneas, una, o cualquier otra clave. Un MusicXML entra con las líneas que diga.
  - **Escribir:** con el lápiz se ve el nombre del sonido que vas a poner. Alt + rueda sobre un golpe pasa por los demás sonidos de ese mismo sitio (caja, golpe de aro, palmas...). Arrastrando arriba y abajo se va de un sonido a otro.
  - **A tu manera:** con doble clic en un golpe eliges la cabeza, el sitio y si es de los pies, para todos los de ese sonido en la pista. «Como de fábrica» lo devuelve.
  - Los golpes se llaman por su nombre (Bombo, Caja, Charles cerrado...) en la barra de estado, en la lista MIDI y en las características de la nota.
- **Buscar un instrumento:** al escribir, solo quedan los que contienen lo que escribes, sin importar mayúsculas ni acentos. No hace falta pulsar antes en ningún sitio. Escribir no cambia el instrumento; las flechas, un clic o Intro sí. Esc vacía la búsqueda.
- **Botón «Preescucha»**, con su piloto, junto a la búsqueda: con él encendido suenan tres notas al elegir un instrumento. Mientras suena la obra empieza apagado; si lo enciendes, vale hasta que pares.
- **OPL o SF2 en cada pista de batería, más claro:** la lista de juegos dice cuáles son los FM y cuáles los grabados, y en Configuración › Sonidos General MIDI un botón lleva al instrumento de la pista elegida.
- **Botones de arriba:** cada uno vuelve a tener sus dos lados. En los temas sin borde, como el predeterminado, se fundían con el de al lado.
- **Pestañas (Temas y demás ventanas):** el borde de cada una es una sola línea que dobla las esquinas y llega hasta la raya de abajo. Eran tres rayas sueltas que no se juntaban.
- Los silencios de tresillo se escriben con su figura, no con fusas sueltas.
- Arreglado: aceptar las características de una nota sin tocar nada podía cambiar la fuerza de esa nota y de todas las seleccionadas. Ahora solo cambia lo que toques.

## 0.92.0 — 2026-12-26
- **Obras de ejemplo:** en Nube / Social, «Ejemplos», las que elija el dueño de lo de fábrica.
- **Al abrir el programa por primera vez,** el tema, los atajos y, si se quiere, una obra de ejemplo ya abierta. A quien ya lo usa no le cambia nada; «Restaurar los de fábrica», en los atajos, da los de ahora.
- **El SF2 de serie puede ser otro que GeneralUser GS.** Se baja por detrás y, mientras llega, suena el de antes. Quien haya elegido el suyo se queda con el suyo.
- **Para su dueño (la cuenta enderHugin):** todo eso se elige en Configuración › De fábrica.
- **Arreglado (Linux): en el cuadro de abrir archivos, los nombres salían casi blancos sobre blanco** con un tema de ventanas oscuras.

## 0.91.0 — 2026-12-26
- **Los sonidos de fábrica se pueden cambiar sin sacar otra versión del programa,** como ya se hacía con los temas: los sonidos FM, los bancos de FM de seis operadores y el mapa General MIDI del set OPL. Los cambia solo su dueño, desde su espacio de GitHub, y cada programa los mira al abrirse. A las pistas que ya usan un sonido no les cambia, salvo el mapa General MIDI: las pistas GM OPL suenan con el que haya.
- **Para su dueño (la cuenta enderHugin):** «De fábrica...», en Nube / Social y en Configuración, con todo junto: temas, sonidos FM (añadir, renombrar, ordenar, quitar, escuchar), mapa OPL y bancos. En las ventanas del FM y del FM6, «Guardar como... ▾» guarda también entre los de fábrica. Los demás no ven nada de esto.
- Mapa General MIDI: los golpes de batería que no hayas cambiado siguen a los de fábrica.

## 0.90.0 — 2026-12-26
- **General MIDI con dos sets, y cada pista elige el suyo:** OPL (el sintetizador interno) o SF2 (los sonidos grabados). En la ventana de la pista, Instrumento: «GM OPL» y «GM SF2». Se guarda con la obra, y el mezclador lo dice con su marca.
- **De serie, OPL:** las pistas nuevas y los MIDI que importes empiezan con él. Si prefieres que empiecen con SF2: Configuración › Sonidos General MIDI. Las obras que ya tenías siguen con SF2.
- **Los SF2 se cargan en segundo plano:** el programa ya no los espera al abrirse, tampoco al elegir otro.
- **Web: los sonidos SF2 se bajan solos, por detrás,** sin preguntar. Cómo va, en la barra de estado. Mientras llegan, las pistas SF2 suenan con el OPL. Se guardan en la caché del navegador y no en el disco del programa, que se lee entero al abrir.
- Exportar audio, o publicar con el sonido grabado, espera a que los sonidos SF2 de la obra estén listos.

## 0.89.37 — 2026-12-26
- **Arreglado: con un tema de ventanas oscuras, los teclados de «Tocar y grabar» salían casi blancos sobre blanco.** El nombre, la casilla y el lápiz usan ya la letra de los campos, no la de la ventana. Lo mismo con las marcas de las entradas en Configuración › Audio y dispositivos.
- Al revés, con campos oscuros: se leen los textos grises de la biblioteca (de quién es, las valoraciones), las notas ya revisadas y el «Buscar...» de los atajos.
- «Suena por el canal»: el texto, más corto, ya no se corta.

## 0.89.36 — 2026-12-25
- **Al conectar tu cuenta en un dispositivo nuevo, se pone igual que los demás, en unos segundos:** el último tema usado, el tema por defecto, los atajos y la reproducción, si los tienes elegidos en otro; y la obra que estés compartiendo (si ya hay algo abierto, pregunta cuál). Antes había que activarlo a mano en cada uno, y podía tardar hasta cinco minutos en mirar. Los tamaños y el aspecto no se copian: son de cada pantalla.
- **Arreglado: al activar «El último tema usado» en un dispositivo, se subía su tema encima del de los demás.** Ahora manda el que ya hay en tu cuenta. Lo mismo con los otros grupos.
- **Si has puesto en cada dispositivo un token distinto,** la obra compartida no se puede abrir (la clave sale del token): ahora se dice al conectar, y cómo arreglarlo.
- **Safari en el iPad: el menú, siempre a la vista.** Safari dejaba la página un poco ampliada y corrida, y el menú y los bordes quedaban fuera. El programa y la barra de teclas se colocan ahora en lo que de verdad se ve, y un pellizco fuera de la partitura ya no amplía la página.
- **Ventanas con esquinas redondeadas:** la sombra sigue la curva. Quedaban cuatro cuadritos claros.
- **Web: el bemol y otros signos en los nombres** («Clarinet in B♭ 1») se ven, en vez de un cuadradito.
- **Audio y dispositivos:** los teclados MIDI que hay, o por qué no hay ninguno, justo debajo de la lista.
- Web: los avisos largos ya no se cortan por la derecha en pantallas estrechas.

## 0.89.35 — 2026-12-25
- **La versión, siempre a la vista:** al final de la barra de estado, en todos los sistemas, y también en la pantalla de carga de la web.

## 0.89.34 — 2026-12-25
- **Regla: todas las rayas, del mismo grosor.** Se distinguen por el largo y la opacidad: el compás, de arriba abajo; el tiempo, media regla; y cada mitad, más corta y más clara. Las marcas azules de dónde cabe la figura son ahora rayas finas, justo encima de la suya. Todas caen en un punto exacto de la pantalla, así que ninguna sale más ancha ni más clara que las de su clase.
- **iPad: página corrida hacia arriba, con el menú fuera de la vista.** Es un fallo del navegador que afecta a todas las páginas. El programa mide cuánto se ha corrido y se baja lo mismo, y queda entero a la vista.

## 0.89.33 — 2026-12-25
- **Nuevo instrumento FM6: seis operadores, compatible con el Yamaha DX7.** Abre sus sonidos (.syx): bancos de 32 y sonidos sueltos, varios archivos a la vez, con el botón o arrastrándolos a la ventana. Trae 10 sonidos hechos para el programa. El timbre cambia con la fuerza y con la rueda de modulación. **El sintetizador FM de siempre sigue igual**, al lado.
- **La ventana del FM6:** el dibujo de cómo se conectan los operadores (los 32 algoritmos), la envolvente del que elijas y todos los datos del DX7. Los sonidos se guardan con tu nombre, se exportan a .syx (sueltos o en banco) y se publican en Social.
- **Arreglado: con el candado cerrado (una obra con su sonido grabado), el programa se cerraba** al abrir la ventana de un instrumento o de un efecto, o al pulsar Grabar.
- **Doble clic en un instrumento SF2:** abre la lista General MIDI, no el editor del FM.
- **El instrumento se elige en un solo sitio:** la sección Instrumento de la ventana de la pista. A ella llevan el clic, el atajo y cada tipo del menú del clic derecho. Doble clic o Intro en la lista elige y cierra.
- **Cada ajuste en su sitio, y desde los demás, un botón que lleva a él:** los aparatos MIDI (desde Instrumento y desde Tocar y grabar), el mapa General MIDI y el SoundFont (desde el editor del FM), los temas, tu cuenta y las copias de seguridad (desde Configuración).
- **Quitado lo que estaba repetido o no hacía nada:** la «MIDI Output» de Configuración (no la usaba nadie: cada pista elige la suya), el Rec repetido en la ventana de la pista y el segundo color del brillo del candado en Temas.
- **Editar y Publicar, solo con el instrumento que tiene la pista:** en la lista de otro tipo abrían o publicaban el que ya tenía.
- **Mirar un sonido del programa ya no da por perdido el audio grabado:** solo si lo cambias. Y elegir otro sonido del mismo tipo, que no se notaba con el candado cerrado, ahora sí cuenta como cambio.
- Al guardar un sonido, el cursor ya está en el nombre. Los avisos de las listas vacías se leen con temas oscuros. La ayuda y los avisos nombran los menús como se llaman ahora.

## 0.89.32 — 2026-12-25
- **Los aparatos MIDI, en la barra de estado:** un icono nuevo con su led, que se enciende cuando llega o sale algo. Al conectarse o irse un aparato, un globo encima lo dice unos segundos. Con un clic, o con el botón derecho, sale un menú con cada teclado y cada salida, su propio led de actividad y si está conectado (y desde cuándo) o se ha ido.
- **La regla, más clara:** el compás, el tiempo, el medio tiempo y lo más fino se distinguen a simple vista por su altura y su grosor.
- **La regla dice dónde cabe la figura elegida:** con el lápiz, unas marcas azules arriba señalan los sitios posibles, y una franja, lo que va a ocupar donde apuntas.
- **Al poner una nota con el ratón, solo donde quepa:** una blanca ya no se puede poner en el último tiempo de un 4/4 cruzando la barra; va al último sitio donde cabe entera. La rejilla cuenta desde el principio de cada compás (con compases irregulares podía ir corrida).

## 0.89.31 — 2026-12-25
- **Los aparatos MIDI, al día en cuanto se enchufa o desenchufa algo:** también en la ventana Pista («Qué teclados escucha» y «Aparato MIDI») y en el elegidor de instrumentos, sin cerrarlos.
- **Lo que se vuelve a enchufar, funciona:** un teclado o un módulo desenchufado y vuelto a enchufar con el programa abierto podía quedarse mudo hasta reiniciar. Ahora se abre de nuevo, y al módulo se le manda otra vez su instrumento.
- **Web: las pistas que suenan por un aparato MIDI de fuera, ahora suenan.** Hasta ahora no le llegaba ninguna nota.
- **Web en iPad y iPhone: la página corrida hacia arriba, sin el menú a la vista,** se vuelve a colocar sola (al cargar, al volver a la pestaña y al tocar).
- Web: al recargar, ya no pregunta por «otra pestaña» habiendo solo una.

## 0.89.30 — 2026-12-24
- **Abrir una obra de Nube / Social mientras se está precargando:** la ventana se cierra al momento y sale otra pequeña que sigue esa misma descarga por donde va, con lo bajado y lo que falta («4,8 de 7,4 MB · quedan unos 4 s»), y «Abriendo...» mientras se lee. Antes empezaba otra descarga desde cero, sin decir cómo iba, y las dos se estorbaban.
- Si deja de llegar, lo dice («esperando datos»); si se corta, se puede reintentar ahí mismo. Y se puede cancelar.
- Corregido: en la web, una obra que se cortaba a medias podía darse por bajada entera.

## 0.89.29 — 2026-12-24
- **Compartir este trabajo entre mis dispositivos.** Con el botón nuevo de la barra de estado (o en Configuración › «Mis dispositivos»), la obra abierta, con su tema, sus plugins y su sonido grabado, aparece en los otros dispositivos donde también esté activado, y se sigue desde cualquiera. Gana lo último que se cambió; lo que había en cada uno queda en sus copias de seguridad. Sin conexión se sigue trabajando, y se manda al volver.
- **Las copias de seguridad de todos los dispositivos, en una sola lista** (Archivo › Copias de seguridad), con la fecha y el dispositivo de cada una. Cada copia sigue en el equipo donde se hizo: al pedir una de otro, la trae si está encendido y con el programa abierto; si no, dice cuál hay que encender. Se puede desactivar.
- Las dos cosas van **cifradas** en tu espacio de Social (que es público): las abre quien tenga la clave de tu cuenta. Todos los dispositivos se conectan con la misma, con el QR de Social › Cuenta.
- Corregido: al abrir una obra después de otra, el guardado automático podía llevarse los plugins de la anterior; y si se guardaba mientras los plugins aún se cargaban, podían faltar en lo guardado.

## 0.89.28 — 2026-12-24
- **El tema ya no cambia solo al cambiarlo en otro dispositivo.** En Configuración › «Mis dispositivos» se elige, en cada dispositivo, qué comparte: tu lista de temas (sí, de fábrica), el tema por defecto (no) y el último tema usado (no). Lo que un dispositivo no comparte y otros sí, se respeta: ya no se pierde al subir desde él.
- **Los temas de fábrica se pueden poner al día sin sacar otra versión:** su autor los cambia, añade, renombra, ordena o quita desde Temas (clic derecho, o «Actualizar» y «Eliminar»), y todos los reciben al abrir el programa. El tema que cada uno tenga puesto no se toca.

## 0.89.27 — 2026-12-24
- **A todo se le puede poner un atajo.** En Configuración › «Atajos y rueda» hay ahora unas 350 funciones, con buscador: octavas, semitonos y grados de lo elegido, fuerza, figura, articulaciones, dinámicas, reguladores, pedal, claves, compases, barras, tempo, volumen, panorama, reverb, chorus, Mute / Solo / Rec, Master, ir a cada pista, zooms, temas, todos los menús y cada sección de Configuración.
- **Y el atajo puede ser del ratón:** la rueda, el botón central, y clic o clic derecho con Ctrl, Alt o Mayús; en Windows, también los botones laterales. Si le pones la rueda a «subir», «bajar» se lleva el otro sentido. Si la combinación ya hacía algo, avisa antes.
- **Modo plano (sin relieve), con redondeo y textura:** botones, paleta, pistas, pilotos, casillas, pestañas y ventanas siguen el «Redondeo» del tema; con 0, rectos como siempre. Lo que es solo del relieve (volumen, brillo, sombra, bisel, punto de luz) sale apagado en Temas.
- Corregido un cierre del programa al cerrar la ventana de Nube / Social mientras aún estaba cargando.
- La barra de estado dice la fuerza con que suena la nota elegida (bajo una dinámica podía poner números de más de 127).

## 0.89.26 — 2026-12-24
- **Los efectos VST, en grupos que se pliegan.** Al añadir o cambiar un efecto se abre una ventana con todos ordenados solos: por tipo (reverb, delay, chorus y modulación, compresor, ecualizador, visores y medidores…), por marca, por tipo y dentro marca, por marca y dentro tipo, o todos seguidos. Tiene buscador (vale «wav rev» para las reverbs de Waves) y recuerda cómo agrupas y qué grupos dejas abiertos. El tipo sale del nombre del plugin y de lo que él dice de sí mismo; el que no se reconoce va a «Otros».
- **La imagen tras la partitura se puede alinear:** arriba, en medio o abajo, y a la izquierda, al centro o a la derecha. Con «Rellenar» y «Arriba», aprovecha todo el sitio y lo que se pierde es la parte de abajo. Los temas de antes se ven igual.
- **La nieve ya no se repite:** en «Copos de nieve (muchos)» y «(sueltos, nevando)», cada copo cae en un sitio, con un giro y un tamaño al azar, en una superficie mayor que la pantalla, y cada botón y cada pista llevan los suyos. El «estampado» sigue siendo un estampado.
- **Menús en otro orden:** Archivo, Edición, Pista, Música, Reproducir, Ver, Configuración, Ayuda.
- En la lista de instrumentos, todas las filas con el mismo fondo.

## 0.89.25 — 2026-12-23
- **El brillo que recorre las pistas al pasar por el candado, a tu gusto:** en Temas › «Colores de las zonas», una fila nueva, «Brillo del candado», con tono, saturación, brillo, contraste (hacia arriba, le marca los cantos; hacia abajo, lo apaga) y opacidad. Pasa el ratón por la fila, o mueve un mando, y el brillo la recorre de muestra. Se guarda con el tema; los temas de antes se ven igual.

## 0.89.24 — 2026-12-23
- **Un solo panel de Configuración,** con las secciones a la izquierda: Ratón, Pantalla táctil, Reproducción, Edición, MIDI, Audio y dispositivos, Plugins, Sonidos General MIDI, Atajos y rueda, Aspecto, Mis dispositivos y Este equipo. Sustituye a las ventanas sueltas; el menú Configuración es su índice, y los accesos de siempre (pilotos In/Out, «Buscar plugins»…) lo abren por su sección. En un móvil, las secciones son un desplegable.
- **Menús reordenados.** En los menús, lo que se hace trabajando; en el panel, lo que se decide una vez:
  - Nuevo menú **Reproducir**: bucle, metrónomo, compás de entrada, teclado como piano, MIDI Thru, acentos, dinámicas, modo escucha, sonido a la tele.
  - Desaparece el menú Opciones, y lo que estaba repetido: «Mis ajustes» en Nube, «Con relieve» (está en Temas), «Cambiar canal» y «Elegir su instrumento» (están en Ajustes de la pista).
  - Los atajos de teclado, también los personalizados, siguen igual.
- **En un móvil en vertical caben todos los menús:** la letra se ajusta.
- «Volver al mapa de fábrica» pregunta antes. Corregidos unos textos mal escritos («DÃ³nde») en los cuadros de Tempo y Compás.

## 0.89.23 — 2026-12-23
- **Copias de seguridad con fecha y hora** (Archivo › «Copias de seguridad...»). El guardado automático sigue siendo continuo, y ahora además deja copias aparte que no se pisan entre sí, con el nombre de la obra y el momento («Vals 2026-12-23 15.47.13»):
  - cada 5 minutos, mientras cambias la obra;
  - al elegir «No guardar»;
  - tras un cierre de golpe, un corte de luz o un reinicio: al volver a abrir, lo que hubiera se guarda con su hora **antes** de preguntar nada. «Empezar de cero» ya no lo borra.
- Al abrir una copia entra como obra sin guardar: ni tus archivos ni la copia cambian.
- **Recuperar una obra con su audio grabado ya no pierde el audio.** Los guardados automáticos no lo llevaban; ahora se guarda una vez, aparte, y vuelve con la copia.
- La carpeta ocupa como mucho 500 MB (40 MB en la web, donde todo está en la memoria del navegador): al pasarse, se quitan las más viejas, nunca las 10 últimas.

## 0.89.22 — 2026-12-23
- **Un cuadro de Opciones** (Configuración › «Opciones...»), que de momento trae las del ratón: **invertir la rueda** al moverse por la obra (antes estaba suelta en el menú) e **invertir el zoom al arrastrar desde la regla** (arriba amplía). Se aplican al momento, y debajo de cada una dice qué hace ahora.

## 0.89.21 — 2026-12-23
- **Mezclador, bien rematado con temas redondeados:** cada pista y el Master terminan en sus esquinas redondeadas (antes asomaba detrás un fondo cuadrado), y lo mismo la casilla del volumen, el instrumento y la fila de FX.
- **El nombre de la pista, grabado, ya no se ve doble** con temas de bisel ancho.

## 0.89.20 — 2026-12-23
- **Zoom arrastrando desde la regla, como en Nuendo:** pulsa en la regla de compases y arrastra hacia abajo para ampliar o hacia arriba para reducir; a los lados, la partitura se mueve con el ratón. El punto que has pulsado se queda siempre debajo. El clic sigue eligiendo desde dónde se reproduce, y Ctrl+arrastrar sigue marcando el bucle.
- **Sentido de la rueda al moverse por la obra:** en Configuración › «Rueda del ratón para moverse por la obra: arriba avanza (si no, abajo)». De fábrica, lo habitual: abajo avanza.
- **La rueda también funciona encima de la regla:** mueve la partitura en el tiempo.

## 0.89.19 — 2026-12-23
- **De qué teclado viene lo que tocas:** en la ventana de la pista › «Tocar y grabar», cada teclado MIDI de la lista tiene su piloto. Se enciende al tocarlo y sigue encendido mientras haya una tecla apretada.
- **Ponerles nombre a los teclados:** con el lápiz de su línea («Teclado de arriba»). El suyo queda al lado, más apagado; en blanco, vuelve el suyo. El nombre se guarda en este equipo, no en la obra, y también lo usa el monitor de «Dispositivos de audio y MIDI».

## 0.89.18 — 2026-12-23
- **MusicXML: los instrumentos transpositores suenan a su altura.** Trompas en fa, clarinetes y trompetas en si♭, clarinete bajo, gaita, piccolo, celesta, contrafagot, contrabajos…: el archivo trae la nota *escrita* y cuánto se transporta, y el programa no leía lo segundo (la trompa sonaba una quinta más aguda). Ahora las notas se guardan como suenan. Las obras importadas antes hay que volver a importarlas.
- **MusicXML: entra la percusión** (bombo, caja, platos, timbales de batería…), que se perdía entera.
- **Texturas mucho más rápidas** en la web y en Linux. Con una textura en el papel o en los botones, cada redibujado de la partitura podía costar segundos en un equipo lento. Medido con «This is Berk» (53 pistas) y un tema con grano: unas 30 veces menos. Se ve igual.
- **Temas: Supr borra el tema elegido** de la lista (preguntando antes), y queda elegido el siguiente: se pueden borrar varios seguidos sin el ratón.
- **La rueda también funciona sobre los números:** la casilla de cualquier deslizador y el «80 %» de cada franja del mezclador.

## 0.89.17 — 2026-12-23
- **Temas: mover un deslizador ya no deja el programa parado** en equipos lentos (un iPad antiguo). Cada pasito del dedo volvía a teñir y dibujar la pantalla entera. Ahora, si el equipo tarda en dibujar, mientras arrastras se mueve solo el deslizador y el tema se aplica al soltar. En los demás equipos, al momento, como siempre.
- **Mezclador: mover un mando (volumen, panorama, coro, reverberación) redibuja solo su franja,** no la partitura, la paleta y la barra.
- **Web:** llevar lo dibujado a la pantalla cuesta menos.

## 0.89.16 — 2026-12-23
- **Linux: ya se puede escribir en tu cuenta de GitHub** (actualizar o borrar un tema, compartir, publicar una obra, sincronizar los ajustes). Decía «No hay conexión con GitHub» aunque la hubiera: el programa declaraba mal la longitud de lo que enviaba y GitHub cortaba. Leer sí funcionaba.

## 0.89.15 — 2026-12-23
- **Cambiar de tema o mover un deslizador ya no deja el programa parado** (con la cuenta conectada, sobre todo en un iPad). Cada cambio de tema se sincroniza con tus otros aparatos, y para eso se preparaban todos tus temas con sus fotos con el programa detenido. Ahora se hace por detrás, en todas las versiones.
- **La sincronización gasta mucho menos:** lo que hay en tu cuenta solo se baja si ha cambiado, y mientras retocas un tema se espera a que termines antes de subirlo (tarda entre 20 y 40 segundos en salir).
- También por detrás: preparar una obra o un tema para publicarlo.

## 0.89.14 — 2026-12-22
- **La versión web ya no se queda parada tanto al cargar,** sobre todo en tabletas antiguas:
  - **Temas con imagen:** se ven al momento con sus colores, y la foto aparece en cuanto está lista, sin parar el programa.
  - **Abrir y guardar obras con su sonido grabado:** mucho más rápido (también en Windows y Linux).
  - **Al arrancar,** las muestras de los instrumentos se preparan mientras ya puedes usar el programa. Hasta que están (unos segundos), suena el sintetizador interno.
  - **Muchas pistas:** cada una volvía a calcular los 128 sonidos internos; ahora se calculan una vez.
  - Había pocos hilos reservados y podían agotarse, dejando cosas esperando. Hay más.
- **Partitura más ligera al sonar:** los símbolos se preparan una vez y no en cada imagen.

## 0.89.13 — 2026-12-22
- **Temas: un tipo de brillo nuevo, «Nieve acumulada»** (Ver › Temas › Relieve y forma). Botones, mandos, pestañas y franjas llevan nieve encima, que sigue su forma y hace montoncitos; al pulsar un botón, se le cae. «Brillo» dice cuánta hay y «Dureza del brillo», si su borde es de polvo o definido.

## 0.89.12 — 2026-12-22
- **Linux: ya no sale una ventanita vacía arriba a la izquierda mientras se carga el programa.** La ventana aparece cuando está lista, ya con su tamaño.

## 0.89.11 — 2026-12-22
- **Mayús+doble clic en el hueco de otra pista suma todo lo suyo a la selección** (notas y marcas), en vez de cambiarla: así se juntan varias pistas. Sin Mayús, el doble clic elige solo esa pista, como siempre.

## 0.89.10 — 2026-12-22
- **Al elegir un instrumento suena una vez, no dos,** y con tres notas seguidas: un Do grave, el central y uno agudo. En una pista de batería, bombo, caja y charles. Si eliges otro antes de que acabe, pasa al nuevo. De paso, cada elección es un solo paso de deshacer (antes, con un clic, eran dos).
- **El reflejo sobre las pistas que cubre el candado** va a la velocidad de refresco de la pantalla (antes, 30 imágenes por segundo), cruza en la mitad de tiempo (0,9 s) y tiene los bordes nítidos.

## 0.89.9 — 2026-12-22
- **Tira de la pista: el nombre, grabado de verdad.** Por dentro, el color de la tira un poco más oscuro (con su tono, no gris) al 20 %; por fuera, la sombra arriba a la izquierda y la luz abajo a la derecha, sacadas del relieve del tema (grosor y opacidad del bisel, intensidad de las sombras; sin relieve, las líneas planas de siempre).
- **Mantener pulsada la barra espaciadora ya no arranca y para la reproducción sin fin.** La repetición de la tecla volvía a llamar a «Reproducir / parar» unas 25 veces por segundo. Ahora Espacio, Grabar, Pausa y Paso a paso cambian una vez por pulsación.

## 0.89.8 — 2026-12-22
- **Linux: se actualiza solo, sin pedir la contraseña.** La ventana *Actualizaciones* es ya la misma que en Windows: avisar al abrir, actualizar sin preguntar y, con **Ctrl+Mayús+Alt+F12**, «Vigilar sola, sin avisos» (mira cada 10 minutos, instala y se reinicia; si está sonando o grabando, espera). La contraseña solo hace falta al instalarlo la primera vez.
  - Para eso, el paquete deja que los usuarios del equipo arranquen un único servicio del sistema: el que instala la versión publicada en la página, si es más nueva y llega entera. Nada más.
  - En Linux no está «Volver a la versión anterior».
- **Linux: los atajos con Mayús y Alt** (entre ellos Ctrl+Mayús+Alt+F12) no funcionaban si se pulsaba Mayús antes que Alt. Arreglado.

## 0.89.7 — 2026-12-22
- **El teclado MIDI ya no deja muda una pista de General MIDI.** Muchos teclados mandan su mando de volumen (el «control 7») al conectarse o al moverlo. Con el sintetizador FM no se notaba, pero el General MIDI (SoundFont) lo obedecía: con el mando abajo, la pista dejaba de sonar al tocar, aunque al elegir el instrumento sí sonaba. Ahora el volumen del teclado no llega a los instrumentos de dentro del programa; su volumen es el del mezclador. A un aparato MIDI de fuera le sigue llegando.

## 0.89.6 — 2026-12-22
- **La rueda del ratón sobre una lista desplegable cambia un elemento por muesca.** En Linux la primera muesca se perdía (había que girar dos veces) y en Windows y en la web saltaba de dos en dos.
- **Tira de la pista:** el nombre otra vez en negrita, con la letra al 30 % (lo que más se ve es el relieve hundido).

## 0.89.5 — 2026-12-22
- **Tira de la pista:** el nombre en vertical, sin negrita (como Chr y Mut).

## 0.89.4 — 2026-12-22
- **Tira de la pista:** el nombre en vertical va en el color normal del texto (como Chr y Mut) y **hundido** en la franja (sombra arriba a la izquierda, luz abajo a la derecha), según el relieve del tema. La **pista elegida** se ve en el fondo de su instrumento, con el color de la selección.

## 0.89.3 — 2026-12-22
- **Tira de cada pista, en el mezclador y en la ventana «Pista»: el instrumento arriba y el nombre en vertical.**
  - Arriba, el **instrumento** con la marca de su tipo (SF2, FM, VST, MIDI, SMP) y, debajo, sus efectos (FX).
  - A la izquierda, en vertical, el **nombre de la pista**: sin caja, como Chr, Rvb, Pan, Mut, Sol y Rec, pero con la letra normal y en negrita. Lleva el relieve del tema (luz y sombra, según el brillo y las sombras del tema; sin relieve, plano). La pista elegida, con el color de la selección.

## 0.89.2 — 2026-12-22
- **Linux: ya se conecta a internet.** En Linux el programa no sabía usar conexiones seguras (https), así que nada de internet funcionaba: ni conectar tu cuenta de GitHub con el token («No hay conexión con GitHub»), ni Nube / Social, ni «Buscar actualizaciones». Ahora usa la biblioteca libcurl del sistema, que trae casi cualquier Debian con escritorio.
  - Si a tu sistema le falta, al conectar lo dice y te da la orden para instalarla: `sudo apt install libcurl3-gnutls ca-certificates`. Sin ella, todo lo demás sigue funcionando, también sin conexión.

## 0.89.1 — 2026-12-22
- **Web: tus datos (tu cuenta de GitHub, tus temas, tus opciones, tus archivos...) ya no se pierden al recargar.** Al abrirse, la página carga tus datos de este navegador. Si no podía cargarlos (en iPad/iPhone pasa a veces justo después de una recarga), arrancaba como recién instalada y a los pocos segundos los borraba sin preguntar. Ahora:
  - Si no puede cargarlos, lo intenta otra vez y, si sigue sin poder, **pregunta**: «Reintentar» (recarga la página) o «Seguir sin mis datos». Si sigues sin ellos, en esa sesión **no se guarda ningún cambio**, para no borrarlos, y una tira arriba lo recuerda.
  - **Con la aplicación abierta en dos pestañas**, solo guarda una (antes, cada una borraba los cambios de la otra). Al abrir la segunda, pregunta con cuál sigues: «Usar esta» (la otra guarda sus últimos cambios y deja de guardar) o «Seguir en la otra». La pestaña que no guarda lo dice arriba, con un botón «Guardar aquí».
  - **Tu cuenta se guarda en cuanto te conectas**, sin esperar a los pocos segundos de siempre.

## 0.89.0 — 2026-12-21
- **Nueva ventana «Pista»: todo lo de una pista en un solo sitio.** Sustituye a «Ajustes de la pista». Se abre desde los mismos sitios: doble clic en el nombre de la pista en el mezclador, menú Pista › Ajustes de la pista, el menú de la pista y el instrumento cuando no tiene ventana propia.
  - A la izquierda, sus secciones y, debajo, **su tira del mezclador** en grande. La tira funciona como en el mezclador: lo que cambias en ella (volumen, pan, reverb, chorus, Mute, Solo, Rec) va al momento.
  - **General**: nombre, clave, color (con «Otro...») y cómo se ve el color en el mezclador.
  - **Instrumento**: el elegidor de instrumentos dentro (General MIDI, FM, Muestras, Plugins, Aparato MIDI). En el canal 10, General MIDI muestra los juegos de batería. Con un aparato MIDI de fuera, también el programa, el banco y Bank Select GS.
  - **Tocar y grabar**: qué teclados escucha (todos, o solo los que marques) y Rec.
  - **Interpretación**: acentos del compás, fuerza de referencia y de qué pista toma las dinámicas.
  - El **canal**, abajo, junto a Aceptar.
- **Los cambios se ven y se oyen al momento, pero no quedan hasta que los aplicas.** **Aceptar** aplica y cierra; **Aplicar** aplica y sigue abierta (un paso de deshacer); **Cancelar** lo deja todo como estaba. Cada sección con cambios sin aplicar lleva un **●**, y «Restablecer esta sección» la deja como estaba.
  - Si cierras con la X o con Esc y hay cambios sin aplicar, pregunta: Aplicar, Descartar o Seguir editando, con la casilla «Hacer esto siempre de aquí en adelante». Se cambia en Opciones › «Al cerrar la ventana de una pista con cambios sin aplicar».
  - Por ahora, **elegir otro instrumento queda hecho al momento** (con su paso de deshacer): Cancelar no lo devuelve. Lo de probarlo y volver al de antes llegará después.

## 0.88.0 — 2026-12-21
- **Nueva tira de cada pista en el mezclador**, del mismo ancho que antes:
  - Arriba, el **nombre de la pista** y, justo debajo, sus **efectos (FX)**.
  - A la izquierda, en vertical, el **instrumento** con la marca de su tipo (SF2, FM, VST, MIDI, SMP).
  - En columnas alineadas: el **vúmetro** encima del **fader**, y las **ruedas** (Chr, Rvb, Pan) encima de **Mut, Sol y Rec**, con sus nombres de tres letras en columna. Más espacio entre las ruedas y los botones, y el fader más largo.
  - Abajo, a la altura del final del fader, el **volumen en números** (por ejemplo, «80 %»).
  - El mezclador encogido (pantallas pequeñas) no cambia.

## 0.87.1 — 2026-12-21
- **Linux: «Buscar actualizaciones» ya funciona con el paquete de Debian.** Antes decía «no está instalado con su instalador: no puede actualizarse solo», aunque lo estuviera. Ahora muestra la versión publicada, **Actualizar ahora**, y la casilla de las **actualizaciones automáticas** (el sistema mira una vez al día); las dos cosas piden la contraseña de administrador en la ventana del sistema.
- **Linux: instalador de doble clic.** En la página de descarga, `instalar-midi-score-recording-session.desktop`: doble clic, tu contraseña, y descarga la última versión, la instala y deja activadas las actualizaciones automáticas (lo mismo que la línea de la terminal). Si tu usuario no usa sudo, pide la contraseña de root.

## 0.87.0 — 2026-12-21
- **Dos (o más) teclados a la vez, cada uno en su pista.** En Ajustes de la pista, «Entrada MIDI»: «Todos los teclados» (como siempre: lo que se toca va a la pista elegida) o uno o varios teclados concretos. La pista con sus teclados suena y graba solo lo que llega de ellos, esté elegida o no y a la vez que las demás; y lo de esos teclados ya no va a la pista elegida.
  - Lo que llega se toca por el canal de la pista, sea cual sea el del teclado: una pista de batería (canal 10) toca batería con cualquier teclado, sin cambiar nada en él.
  - Al grabar: si hay pistas con Rec, solo graban las marcadas; si no, cada teclado en su pista y los demás en la elegida.
  - Se guarda con la obra. Si el teclado no está conectado, la pista lo recuerda y lo vuelve a escuchar al conectarlo.
- **«Insertar cambio de instrumento»** (paleta y menú), en vez de «Cambiar de instrumento», que parecía cambiar el instrumento de la pista.

## 0.86.1 — 2026-12-21
- **La paleta, más pequeña en Windows y Linux**: su 100 % es ahora lo que antes era un paso menos de Ctrl+rueda (el 91 %), que va mejor en pantallas como la de 1366x768. Es su tamaño de partida, no un zoom: el 100 % se sigue viendo como 100 %. Si la tenías a otro tamaño, se ve en la misma proporción más pequeña (Ctrl+rueda sobre ella, o Ver › tamaños de partida, para ajustarla). En la web (tabletas y móviles, a dedo), como estaba.

## 0.86.0 — 2026-12-21
- **Linux: la ventana se adapta a la pantalla.** En un portátil de 1366x768 se abría más grande que la pantalla y no se podía agrandar, achicar ni maximizar (un fallo de JUCE en Linux, arreglado aquí). Ahora, si no cabe, se abre maximizada, y se puede cambiar de tamaño y maximizar como cualquier otra. La paleta y las demás ventanas flotantes, si se dejaron en una pantalla más grande, vuelven dentro.
- **Linux: las ventanas del programa (diálogos, paleta, avisos) van con la ventana principal**, no «siempre encima» de todo: otra aplicación (Telegram...) puede ponerse delante; al volver al programa, vuelven con él, en su orden; y al minimizarlo, se minimizan con él y vuelven al restaurarlo. Un diálogo abierto sigue abierto (y a medias) al minimizar y restaurar.
- **Linux: otra forma de instalarlo, si el Debian tiene internet**: una línea en la terminal descarga la última versión, comprueba que llega entera y la instala, y deja activadas las actualizaciones automáticas (una vez al día mira si hay versión nueva; se pueden quitar, o no activarlas). Está en las instrucciones como alternativa; el .deb y su instalación siguen igual.

## 0.85.1 — 2026-12-21
- **Debian: un solo archivo que lo trae todo** (el programa, los sonidos realistas y la transcripción de piano), en vez de dos. Las instrucciones, más sencillas: doble clic en el archivo y «Instalar»; y si eso no va, una sola línea en la terminal, explicada paso a paso.

## 0.85.0 — 2026-12-21
- **Para Debian (12 y 13, 64 bits), instalable sin conexión.** En la página de descarga, «Linux» lleva a dos paquetes .deb con las instrucciones paso a paso (también en INSTALAR.md, para llevarlas en el USB):
  - **El programa**, con los sonidos realistas (GeneralUser GS) dentro: aparece en el menú de aplicaciones, abre las obras (.session) con doble clic y sale en «Abrir con» de los MIDI.
  - **La transcripción de piano** (opcional): el modelo Transkun y ONNX Runtime, para pasar grabaciones de piano a partitura sin descargar nada.
  - Se instalan con una sola orden (`sudo apt install ./...deb ./...deb`) y solo usan lo que trae cualquier Debian con escritorio. Probado: instalar, abrir sin red y transcribir sin red.
- **El modelo de transcripción que trae el programa se usa sin descargarlo** (lo copia la primera vez a la carpeta de cada usuario).

- **En la web, en un navegador sin MIDI (en iPad y iPhone, todos), «Dispositivos de audio y MIDI» lo dice claro**, en vez de pedir que toques una tecla o que revises el cable: el teclado puede estar conectado al iPad, pero el navegador no deja que la página lo use. Dice qué hacer: un navegador para iPad con MIDI, la web en un ordenador o un Android con Chrome, o el programa de escritorio.
- **Las ventanas se encogen para caber en lo que se ve** (en el iPad, la de Dispositivos de audio y MIDI quedaba cortada por abajo).

- **Añadir una pista también abre el candado**, con el mismo aviso: el audio grabado ya no corresponde a la obra (Deshacer el cambio lo devuelve y lo vuelve a cerrar). Quitar una pista, igual. Una grabación de fuera (un MP3 de un intérprete, de MuseScore) sigue valiendo aunque se añadan pistas.
- **Al guardar, el audio que ya no corresponde se pierde, y se avisa antes** («Se pierde el audio original»): con «Guardar con su sonido grabado» activado, se graba uno nuevo aquí; si no, se guarda sin sonido. Después de guardar, la obra ya no lo tiene.

- **El código QR de «Llevar la cuenta a otro dispositivo» no se veía en Windows** (salía la ventana con su texto, pero sin el código). Ahora se dibuja directamente, en blanco y negro, sea cual sea el tema.

## 0.84.0 — 2026-12-21
- **El candado, rehecho: dice si está intacto el audio que llegó con la obra, y ya no bloquea nada.**
  - **Una obra con su sonido grabado llega siempre con el candado cerrado**, venga de donde venga (antes, un .session abierto del equipo llegaba abierto).
  - **Con el candado cerrado se puede añadir**: una pista nueva suena aparte, con los instrumentos de este equipo, y el candado sigue cerrado.
  - **Si cambias algo de lo grabado, se abre**, con un aviso: el audio ya no corresponde y no se podrá conservar. Botones: Deshacer el cambio (vuelve a como estaba y se cierra) o Seguir.
  - **El candado se abre a mano** (para oír cada pista con su instrumento de este equipo). **Al cerrarlo**, si cambiaste algo, se ofrece descartar esos cambios (se puede deshacer); si lo cambiado es un instrumento o un efecto, se ofrece grabar el sonido de nuevo.
  - **Lo cierra quien genera el audio**: al grabarlo al publicar y al traer una grabación (MP3...).
  - **Al pasar el ratón por el candado, brilla lo que cubre**: un reflejo que cruza cada pista grabada, en la partitura y en el mezclador (las añadidas no). Su color, en Temas › Partitura y fondo › «Lo del candado».
- **Publicar con su sonido, según el candado:**
  - **Cerrado**: se publica el audio que trae, tal cual.
  - **Abierto**: se graba de nuevo en este equipo y sustituye al que trae. Antes sale un aviso: si no has cambiado nada (y que cerrando el candado se publica el que trae), y qué instrumentos o efectos faltan aquí (esas pistas sonarían con un sustituto).
  - **Con «Con su sonido grabado» desmarcado** y una obra que lo trae: aviso de que se publicará sin él.

- **Vuelve la franja de encima de la partitura, sin la palabra «Partitura».** En la 0.70.1 se quitó la franja entera, y lo que había que quitar era solo la palabra. Ahora se ve como parte de la botonera de arriba: el mismo color, brillo y contraste («Botones superiores») y la misma textura y volumen que los botones y paneles.

- **Lo que quedó sin publicar ya no se sube solo: se pregunta.** Al abrir el programa (o la web en ese navegador), si quedó alguna obra sin subir, sale una lista para marcar cuáles publicar; las que no marques se descartan (solo esa copia pendiente, tu obra no se toca), y con «Más tarde» se vuelve a preguntar la próxima vez. Si hay dos con el mismo nombre, sale marcada solo la más reciente.
- **Texturas de copos de nieve**: tres nuevas (muchos copos, estampado y sueltos, como nevando), en el grupo «Nieve» de la lista de texturas. Valen para botones y paneles, para el papel, para el fondo y para el menú.
- **El fondo de la ventana y el menú pueden tener su propia textura**, aparte de la de botones y paneles. En Temas › Partitura y fondo, el desplegable de la izquierda elige qué textura se cambia: la del papel, la del fondo o la del menú (con su cantidad, invertida, zoom y degradado, como la del papel). La del menú se ve en la barra del menú y en los menús que se despliegan (también en los de las listas desplegables).
- **Fondos del programa** para la imagen tras la partitura: en Temas › Partitura y fondo › Elegir..., además de «Una imagen tuya...», dos paisajes de Navidad (noche con luna llena y bosque con aurora).

- **Publicar volvía a fallar siempre** con «Conecta tu cuenta de GitHub para escribir», aunque la ventana dijera «Conectado como...» (desde la 0.81.0, al pasar la subida a segundo plano: la subida no sabía de qué cuenta era). Arreglado, en el escritorio y en la web; lo que quedó pendiente se sube la próxima vez que abras el programa (o la web en ese navegador).
- **En la web, los avisos de publicar decían algo falso.** Lo que se publica sí se guarda antes en el navegador, y si la subida no termina se reintenta al volver a abrir la aplicación en ese mismo navegador; ahora los avisos lo dicen así.

- **En iPad, iPhone y Android ya se pueden abrir los .session** (y los demás archivos propios: .lectura, bancos de sonido...). El selector de archivos del sistema los dejaba en gris porque no conoce esas extensiones; ahí ya no se filtra por tipo y se puede elegir cualquier archivo.

## 0.82.0 — 2026-12-20
- **El tempo de lo tocado, leído como las dinámicas.** Al abrir un MIDI tocado (con un cambio de tempo por pulso), se leen los símbolos de una partitura: el ♩= de cada sección, rit., accel., a tempo y calderones.
  - **Normales y extra**, igual que en las dinámicas: son normales el ♩= de cada sección y los rit./accel. que abarcan dos compases o más; los pasajeros son extra (se ven atenuados y no se imprimen).
  - **Suena exactamente igual que el original.** Los símbolos que mandan dan el tempo, y cada pulso guarda cuánto se aparta de él (su rubato). El tempo original se guarda siempre.
  - **Si cambias un símbolo que manda, lo que abarca se mueve con él conservando su rubato**: Alt+rueda sobre un ♩= sube o baja el tempo de toda su sección; sobre un rit. o un accel., cuánto frena o aprieta.
  - **Alt+Mayús+rueda** sobre un símbolo: que mande o que solo represente lo leído (nada suena distinto al cambiarlo). Usan los mismos colores del tema que las dinámicas.
  - **♩=: se ve solo el primero**; los demás aparecen al pasar el ratón por las palabras del tempo (se elige en Ver, como antes: al pasar el ratón, siempre o nunca).
  - Obedece a «Lectura de lo tocado» (niveles 0 a 3, ver o no los extra, y cuánto matiz se conserva) y se guarda en el .session.

## 0.81.2 — 2026-12-20
- **En la web, aviso antes de publicar.** Como ahí no se puede guardar antes en el equipo, al publicar se avisa de que la subida puede tardar y de que, si se cierra o recarga la pestaña antes de que la barra de estado diga «Publicada», hay que publicarla otra vez; se puede continuar o cancelar.

## 0.81.1 — 2026-12-20
- **Publicar en segundo plano, sin quedarse a ciegas.**
  - En la barra de estado, la subida lleva ahora su barra de progreso además del porcentaje.
  - **Antes de subir, lo publicado se guarda en este equipo.** Si la subida falla, sale una ventana (no solo la barra de estado) diciéndolo, y se reintenta sola la próxima vez que abras el programa.
  - **Al salir con una publicación a medias**, una ventana lo avisa con el mismo progreso: si esperas, el programa se cierra solo al terminar; si sales ya, no se pierde (se reintenta al volver).

## 0.81.0 — 2026-12-20
- **Las obras publicadas ya bajadas se guardan en este equipo.** Al abrir o escuchar una obra de Explorar, queda guardada; la próxima vez se abre o suena al momento, sin bajarla otra vez (si su autor la cambia, se baja la nueva). El espacio máximo se elige en el menú de la nube › «Obras ya bajadas: espacio en este equipo...» (de fábrica 500 MB; 0 para no guardar); cuando no caben más, se quitan las que hace más que no se usan. Ahí mismo se puede vaciar. Solo en el programa de escritorio.
- **Publicar ya no hace esperar.** Al publicar una obra (o guardar un tema o un instrumento en tu espacio), la ventana se cierra enseguida y la subida sigue en segundo plano; cómo va, y el aviso de «Publicada» con el enlace copiado, salen en la barra de estado.

## 0.80.5 — 2026-12-20
- **Dispositivos de audio y MIDI: los nombres de las listas se leen con cualquier tema.** Las listas de canales de salida y de entradas MIDI tenían el texto fijo en negro, y con un tema oscuro no se veía (solo la casilla). Ahora llevan el color de texto de los campos del tema.
- De paso, varios textos de ayuda que iban en gris fijo sobre el fondo de las ventanas (Temas, sesión en directo, asociar archivos, elegir instrumento, editor de muestras) usan ahora el color del texto del tema, más suave.

## 0.80.4 — 2026-12-20
- **Alt+Mayús+rueda sobre una pista del mezclador le quita el color** (vuelve al de fábrica). Alt+rueda sigue girando el tono. Se puede cambiar en los atajos.
- **Temas: enlazar zonas ya no las iguala.** Al enlazar una zona a un grupo no cambia nada. Al mover un parámetro de una zona enlazada (tono, saturación, brillo o contraste), ese parámetro, y solo ese, pasa a valer lo mismo en las demás del grupo; los otros se quedan como estén en cada una. Así varias zonas pueden compartir el tono y tener cada una su brillo.

## 0.80.3 — 2026-12-20
- **Ctrl+rueda sobre varias notas elegidas cambia solo su duración**, sin moverlas (todas el doble o la mitad). Recolocarlas además (duración y distancia entre ellas: cuatro negras seguidas pasan a cuatro corcheas seguidas) es ahora **Ctrl+Mayús+rueda**. Es la misma combinación que el zoom a lo ancho de la partitura, y la misma idea aplicada a lo elegido; fuera de una selección de varias notas, Ctrl+Mayús+rueda sigue siendo ese zoom. Se puede cambiar en los atajos.

## 0.80.2 — 2026-12-19
- **Al abrir el candado, cada pista suena con su instrumento.** En una obra con su sonido grabado, el modo edición (candado abierto) seguía tocando la grabación en las obras de otros, en la web y cuando faltaba algún instrumento. Ahora lo grabado suena solo con el candado cerrado (modo escucha); al abrirlo, al momento, suena cada pista con el instrumento que tiene asignado, y al cerrarlo vuelve lo grabado (mientras no se haya cambiado nada de lo que sonaba).

## 0.80.1 — 2026-12-19
- **El color de los cuadros de texto y las listas sigue al tema en todas las ventanas, al momento.** Al escuchar una obra en Explorar (que suena con su tema), las listas de esa ventana se quedaban con el color de antes: cada ventana se ponía ese color por su cuenta al abrirse, en vez de tomarlo del aspecto del programa. Ahora sale de un solo sitio (Explorar, sesión en directo, repaso de dudas, temas, el selector de pistas).

## 0.80.0 — 2026-12-19
- **La lectura de lo tocado se parece ahora a una partitura de verdad.**
  - **Normales y extra.** Lo que se lee de un MIDI se reparte en dos: los símbolos normales, los que llevaría una partitura impresa (una dinámica por pasaje, los reguladores largos, el pedal mientras se enseña el patrón), y los extra, todo lo demás que hizo el intérprete (cambios pasajeros, el pedal de cada compás cuando el patrón ya se ha visto). Los extra se ven atenuados, o no se ven.
  - **Un piano, una sola dinámica.** Las dos manos de un piano (dos pistas de piano seguidas) se leen juntas: las dinámicas se escriben una vez, entre los dos pentagramas, y mandan en las dos manos. Así ya no chocan con los pedales, que quedan debajo.
  - **Ir y volver no es un cambio de dinámica.** La diferencia entre el bajo y los acordes de un vals, o un compás algo más flojo, ya no llenan la partitura de mp y mf.
- **«Lectura de lo tocado», con niveles** (Opciones › Instrumentos y MIDI). *Qué manda sobre el sonido*, de abajo arriba: 0 desactivado (el archivo en crudo); 1 se leen y se escriben, pero ninguno manda (suena el original); 2 mandan los normales y los extra solo informan (así viene); 3 mandan todos. *Qué se ve*: solo los normales, como una partitura impresa, o también los extra atenuados (así viene). Sigue el control de cuánto del original conserva cada nota.
- **Ajustes de la lectura como archivo**: «Guardar ajustes...» y «Cargar ajustes...» (archivos .lectura: «para piano», «para ese intérprete»), y «Usar para las próximas obras».
- **Más exacto.** El matiz de cada nota se guarda con mucha más resolución: en las pruebas (el vals de Chopin, 1899 notas, y otra obra de 13 338), todas las notas suenan exactamente como en el original en cualquier nivel.
- **Mayús+rueda sobre una nota** sube o baja lo que suena de 5 en 5 también bajo una dinámica, y el cartel dice lo que suena («fuerza: suena 90 / 127»).
- Al imprimir no salen los extra. Al cambiar un símbolo extra, pasa a mandar y a ser normal.

## 0.79.2 — 2026-12-19
- **Mezclador: cada pista, un poco más ancha al 100 %** (de 74 a 80 píxeles). La relación con la paleta queda en la media entre Midisoft Recording Session 1 y Studio 4 (la pista mide 2,1 veces un botón de la paleta), sin reescalar nada. El alto del mezclador y la barra de botones ya estaban en esa media.

## 0.79.1 — 2026-12-19
- **Explorar: «Escuchar» solo se puede pulsar cuando la obra ya puede sonar.** Al elegir otra obra el botón se apaga al momento y se enciende en cuanto hay bastante bajado para empezar (la barra dice cómo va). Si la obra ya estaba bajada, sigue encendido.
- El aviso de la lectura de lo tocado: cerrarlo con Esc ya no lo quita para siempre (eso solo lo hace «No avisar más»).

## 0.79.0 — 2026-12-19
- **Lectura de lo tocado, ajustable** (Opciones › Instrumentos y MIDI › «Lectura de lo tocado...»). Lo que se lee al abrir un MIDI (dinámicas, reguladores y acentos) ahora se decide:
  - **Activarla o no.** Desactivada, el MIDI se abre tal cual, sin marcas leídas.
  - **Detalle**, de pocas marcas (partitura limpia, libre para el intérprete) a muchas (todo lo que se note).
  - **Cuánto del original conserva cada nota**: con 100 %, símbolos más matiz dan el original; con 0 %, suena solo lo que dicen los símbolos (más limpio o más robótico, según se mire).
  - **Mostrar así, pero sonar literal del original**: los símbolos nacen sin efecto, solo se leen; suena el dato original intacto. Pensado para transcripciones de audio tocado por una persona.
  - La ventana dice cuánto se aparta lo que suena del original (cuántas notas, la media y la que más). Cada cambio vuelve a leer del original, que se guarda siempre en la sesión; se puede deshacer. Un botón deja esos valores para las próximas obras.
- **Cada dinámica y cada regulador sabe si manda o si solo representa lo leído.** Se cambia con clic derecho sobre el símbolo («Este símbolo solo representa lo leído, no tiene efecto») o con Alt+Mayús+rueda. Al cambiarlo nada suena distinto. Bajo una dinámica que solo representa, cada nota suena con su fuerza tal cual. Si cambias un símbolo que solo representaba (otra dinámica, otro largo), pasa a mandar y el cambio se oye.
- **Temas: su aspecto.** Dos zonas nuevas en «Colores de las zonas»: «Dinámicas con efecto» y «Dinámicas solo leídas», cada una con tono, saturación, brillo, contraste y grosor. De fábrica, negras las que mandan y grises las que solo representan.
- **Aviso al abrir un MIDI** de que las marcas se han leído y no venían en el archivo, con la pérdida medida y un botón para ajustar; se puede quitar («No avisar más», o en la ventana).
- Con el detalle medio de fábrica, el vals de prueba queda con 5 notas de 1899 a una unidad de su valor original; desde detalle 75, todas exactas.

## 0.78.0 — 2026-12-19
- **Al abrir un MIDI, sus dinámicas se leen en la partitura.** La app mira cómo está tocada cada pista y escribe lo que se nota: una dinámica (ppp … fff) en cada cambio de nivel, reguladores < > donde la fuerza sube o baja seguida, y acentos en las notas claramente más fuertes que las de alrededor.
- **Y suena exactamente igual que el MIDI.** La fuerza de cada nota se traduce a su matiz respecto a esas marcas (64 = justo a la dinámica), de modo que dinámica + matiz da el valor original, nota por nota. Desde ahí mandan los símbolos: si cambias una dinámica o un regulador, sube o baja todo lo que abarca, conservando los matices. Con Mayús se ve (y se oye al girar la rueda) lo que suena; el número de la nota es ahora su matiz.
- En esas pistas, los acentos del compás quedan en «No» (lo tocado ya lleva los suyos).
- Lo que ya tenías guardado como sesión no cambia.

## 0.77.0 — 2026-12-19
- **Dinámicas y fuerza de las notas, ajustable y guardado en la obra.** En Opciones › Reproducción › «Dinámicas y fuerza de las notas (de esta obra)...», y en el menú de cada pista («Fuerza de referencia para las dinámicas...»):
  - **Cuánto pesa la fuerza propia de cada nota**: con 0 %, todas suenan justo a la dinámica; con 50 % (como hasta ahora), una el doble de fuerte suena un 41 % más; con 100 %, el doble. Debajo, un ejemplo en f con los números.
  - **La fuerza de referencia de cada pista**: la que suena justo a la dinámica escrita. Al abrir un MIDI se saca de cómo está tocada cada pista (la fuerza más habitual, la mediana) y queda fijada, así que ya no se mueve aunque luego cambies muchas notas con Mayús+rueda. Se puede mover a mano, volver a sacar de las notas como mediana o como media, o dejar sin fijar (las escritas a mano: la mediana en cada momento).
  - Las dos cosas se guardan en la sesión y se pueden deshacer.
- Recordatorio de cómo se juntan: lo que cambias con Mayús+rueda es la fuerza propia de la nota y se queda en ella; la dinámica solo pone el nivel encima. Si quitas la dinámica, cada nota suena con su fuerza propia, como antes.

## 0.76.0 — 2026-12-19
- **Las dinámicas mandan.** Hasta ahora la dinámica multiplicaba la fuerza de cada nota, y con notas fuertes se saturaba: f, ff y fff acababan sonando igual. Ahora la dinámica (con sus reguladores) da el nivel y la fuerza de cada nota solo lo matiza, respecto a la fuerza típica de su pista. Las notas escritas a mano (todas a la misma fuerza) suenan justo a la dinámica: ppp 20, pp 32, p 44, mp 56, mf 70, f 86, ff 104, fff 122. En lo tocado, la nota a la fuerza típica suena a la dinámica y las demás un poco por encima o por debajo (una el doble de fuerte, un 41 % más), así que se sigue notando cómo se tocó. Donde no hay ninguna dinámica escrita, todo suena como antes.
- **Mayús enseña lo que suena.** Con Mayús, la transparencia de cada nota es ahora la fuerza con que suena de verdad (con las dinámicas, los reguladores, el acento y, si los lleva, los acentos del compás), no solo la suya. El cartel dice «fuerza 90 / 127 → suena 99» cuando la dinámica la cambia, y al girar la rueda la nota se oye como va a sonar.

## 0.75.0 — 2026-12-19
- **Reguladores: se ponen arrastrando.** Clic en el botón de los reguladores de la paleta (< >) y arrastra en la partitura de donde empieza a donde acaba. Hacia la derecha o hacia arriba es un crescendo; hacia la izquierda o hacia abajo, un diminuendo (si subes o bajas claramente, eso manda). Mientras arrastras ya se ve el regulador, ajustado a la rejilla como las notas, las notas que abarca con la fuerza con que van a sonar y un cartelito con de dónde a dónde va («<  crescendo   mf → ff»). Esc lo quita; un clic sin arrastrar no pone nada. Es de un solo uso: puesto uno, vuelve la herramienta que tenías (para otro, otra vez el botón). Volver a pulsar el botón, o Esc, lo deja sin poner nada.
- **Acentos del compás (opcional).** En Opciones › Reproducción › «Acentos del compás...»: el tiempo fuerte algo más fuerte, el semifuerte (el 3.º en 4/4, la mitad en 12/8, el segundo grupo en 5 y 7) un poco, y lo que cae entre tiempos algo más suave, encima de la dinámica. Se elige en qué pistas (ninguna, que es como viene; solo las escritas a mano, las que tienen todas las notas a la misma fuerza; o todas) y cuánto en cada tiempo (por defecto +12 %, +6 %, 0 % y −6 %). Cada pista puede decir sí o no por su cuenta en su menú (clic derecho en su nombre). Se oye al momento, y la fuerza que se ve en las notas lo incluye.
- **Temas: nueva zona «Campos y listas».** Los cuadros de texto, las listas (la de los temas, por ejemplo), los desplegables y las casillas de número tienen ahora su propio tono, saturación, brillo y contraste, como las demás zonas. Sin tocarla siguen blancos, así que los temas que ya tenías no cambian; sobre un campo oscuro, el texto pasa a claro.

## 0.74.4 — 2026-12-19
- **De ppp a fff, la diferencia que debe haber.** El sintetizador interno (los sonidos SF2) respondía a la fuerza con la mitad de diferencia que el estándar SoundFont: medido con tu ejemplo, de ppp a fff había unos 17 dB y ahora unos 33, como en FluidSynth y como se pensaron los propios SF2. Las dinámicas y los reguladores se oyen ahora como se ven. Lo mismo en los instrumentos de muestras. Ojo: lo tocado suave suena ahora más suave que antes.
- **Temas: la pestaña elegida y su página, del color de las ventanas** (antes, del de los botones). El reflejo de la pestaña vuelve a ser de su tamaño, como antes: solo sigue un poco hacia la página, desvaneciéndose, en vez de ocupar la página entera.
- **Lo que cambia al pasar el ratón, sin parpadeos.** La fuerza de las notas (al pasar por una dinámica o un regulador) y el «♩≈» del tempo tocado aparecen solo si el ratón se queda un momento encima (unas tres décimas de segundo), y aparecen y se van con un fundido lento y suave. Pasar deprisa por la partitura ya no hace parpadear nada. Con Alt pulsada sobre una dinámica, para cambiarla, se sigue viendo enseguida.
- **Actualizaciones: «Vigilar sola» mira enseguida.** Al marcar la casilla, y al abrir la ventana con Ctrl+Mayús+Alt+F12, se comprueba en el momento si hay versión nueva (antes había que esperar a la siguiente vuelta, hasta 10 minutos, y parecía que no hacía nada). Lo que pasa se ve también en la ventana: buscando, instalando, o que ya está instalada y se reiniciará al cerrar la ventana que tengas abierta o al parar la reproducción. Una comprobación que se queda colgada ya no bloquea las siguientes.

## 0.74.3 — 2026-12-19
- **Los reguladores ya suenan como se escriben.** Con «ppp < fff» (o «fff > ppp») el sonido va de una dinámica a la otra a lo largo del regulador. Fallaban tres cosas:
  - Si el regulador se había puesto antes que la dinámica en el mismo sitio, no hacía nada.
  - Al acabar el regulador, si la dinámica de llegada estaba más adelante, se volvía de golpe a la de antes: crecía, caía y saltaba.
  - Si la dinámica de llegada estaba antes del final del regulador, se llegaba a ella de golpe.
  Ahora se llega a la dinámica de llegada donde está, o al final del regulador, y luego se mantiene. Sin dinámica de llegada, sube o baja dos escalones y se queda ahí. Un «>» ya no sube aunque la dinámica siguiente sea más fuerte.
- **Al pasar el ratón por una dinámica o un regulador, sin teclas, las notas de la pista se ven con la fuerza con que suenan** (como con Alt).
- **Un regulador que empieza en una dinámica («pp<») se dibuja después de ella**, y si acaba en una, antes de ella. Antes se montaba encima.

## 0.74.2 — 2026-12-18
- **Dinámicas: con Alt sobre una dinámica (o un regulador), las notas se ven con la fuerza con que suenan.** Igual que con Mayús sobre las notas (más transparentes cuanto más suaves), pero con lo que pone su dinámica: al pasar de pp a f con Alt+rueda, se ve cómo cambian. Además, si un regulador empieza donde una dinámica («pp<»), la dinámica ya no queda tapada: el ratón la coge a ella.
- **El «♩≈ N» del tempo tocado es el resultado, no una indicación.** Ahora aparece, fundido, al pasar el ratón por la palabra que lleva a él (rit., accel., a tempo, el calderón) o por su sitio, y se va al quitarlo. En Ver se puede elegir verlo siempre, así o nunca.
- **Instrumentos de muestras: el bucle se marca como en la partitura.** En la onda, Ctrl+clic pone el principio del bucle; Alt+clic, el final; Ctrl+arrastrar, el bucle entero; Ctrl+doble clic lo quita. Si la muestra no tenía bucle, se lo pone.

## 0.74.1 — 2026-12-18
- **Mezclador: cada pista, una pieza entera, como el Master.** Con sus cuatro esquinas redondeadas, sus dos bordes y un poco de aire entre una y otra. Antes ocupaba la columna de arriba abajo y de lado a lado: las esquinas de abajo y el borde de la derecha se salían y se veían cortados.
- **Ctrl+rueda = la duración, también fuera de las notas.** Sobre un regulador (< o >), lo alarga o lo acorta de pulso en pulso; sobre una ligadura de expresión, la lleva hasta la nota siguiente o la anterior. Antes, ahí Ctrl+rueda cambiaba el tamaño de la partitura.

## 0.74.0 — 2026-12-18
- **El sonido a la tele, sin navegador.** En «Configuración › El sonido, a la tele», el programa busca solo, al abrir la ventana, los Chromecast (y las teles con Chromecast dentro) y las teles DLNA de tu wifi, y salen todos en una lista con su nombre («Salón (Chromecast)»). Eliges uno y pulsas «Mandar»: el programa habla directamente con el Chromecast, como lo haría Chrome, abre en la tele el receptor gratuito de Google y le da el sonido. No se abre ninguna página. Mientras suena, le pregunta por dónde va, para medir el retraso y que el cursor de la partitura vaya a la par. «Parar» cierra el receptor y la tele vuelve a su pantalla; también al salir del programa.
  - Si tu Chromecast no apareciera (otra red, un router que no deja buscar), sigue estando la página de antes en «Con el navegador...».
  - En la web no se puede hablar así con la tele (el navegador no lo deja). Allí sigue siendo el menú de Chrome › Enviar › Enviar pestaña, que manda la imagen y el sonido.

## 0.73.0 — 2026-12-18
- **Web en el móvil: el primer toque en Reproducir ya suena.** En Android (y en el iPad), el navegador solo cuenta un toque como gesto al soltar el dedo, y el sonido se encendía al apoyarlo: el primer toque dejaba el botón hundido sin avanzar y había que tocar otra vez. Ahora se enciende también al soltar.
- **Sin salida de audio, se elige una sola.** Si la salida guardada no está (otro aparato, la interfaz desconectada), al arrancar o al dar a Reproducir se abre la de menos latencia que haya: ASIO, Windows Audio (baja latencia), Windows Audio, DirectSound... y se dice abajo por cuál suena. No sustituye a la tuya: cuando vuelva a estar, es la que se abre.
- **En directo, quien emite desde varios dispositivos a la vez sale una sola vez** (p. ej. «Ana», con su PC y su iPad). En la lista de «En directo» va su nombre y, debajo, cada dispositivo con su nombre: eliges cuál ver, o marcas **«Elegir automáticamente»** y se ve siempre aquel en el que ha hecho algo lo último (un clic o un toque, un cambio en la obra, tocar el teclado MIDI, dar a Reproducir), saltando solo de uno a otro. Lo mismo en el menú del ojo de abajo y arriba en la ventana de mirar. Elegir un dispositivo a mano quita lo automático.
- **Mezclador: el borde redondeado de la derecha de cada pista ya no se corta.**
- **Temas:**
  - Los botones y las listas desplegables de las ventanas siguen el «Redondeo» del tema también sin relieve (a 0, cuadrados; antes siempre salían redondeados).
  - Con «Bisel» como tipo de volumen, el control «Volumen» pasa a llamarse **«Hundido al pulsar»**, que es lo único que cambia ahí (el relieve del bisel lo dan su grosor y su opacidad). Antes parecía no hacer nada. Ahora el hundido se nota más.
  - La pestaña elegida y su página son **una sola pieza**: el volumen, el bisel, la textura y el brillo (p. ej. el reflejo en diagonal) siguen de la pestaña a la página, en vez de acabarse en la pestaña.

## 0.72.3 — 2026-12-18
- **A la tele (Chromecast): no salía el icono.** Lo miré en tu Chrome: sí encontraba tu Chromecast, pero el script de Google esconde el icono mientras busca y no lo volvía a enseñar. Ahora la página lo vuelve a poner en cuanto hay un Chromecast en la red, y además tiene un botón «Elegir la tele» que abre la misma lista de Chrome (por si el icono vuelve a faltar).
- La lista de direcciones de tu PC (abajo en esa página, y en el panel del programa) ya no incluye las de multidifusión (224.x...), que Windows daba como si fueran del PC.

## 0.72.2 — 2026-12-18
- **Barra de progreso al publicar.** Una obra con su sonido grabado son varios MB: al publicarla (o volver a publicarla, por ejemplo tras cambiarle el tema) se ve cuánto se ha subido («Subiendo... 40 % (3,8 de 9,5 MB)»). Al guardar una obra de tu nube, lo mismo abajo, en la barra de estado.
- **En Explorar, hacer clic en otra obra mientras suena una la pone a sonar** (como en un reproductor), y la barra dice de cuál es y cómo va mientras llega. Antes se paraba la que sonaba y no pasaba nada más.
- **Escuchar sin abrir ya no carga los instrumentos que cubre su sonido grabado.** Cargar un Pianoteq que no iba a sonar tardaba segundos y parecía que no reaccionaba.

## 0.72.1 — 2026-12-18
- **Corregido: al abrir el enlace de una obra, a veces se quedaba tu tema en vez del suyo.** La sincronización con tus otros dispositivos empieza a los 3 segundos de arrancar, y la obra del enlace tarda lo que tarde en bajar: si la obra llegaba antes, la sincronización le ponía tu tema encima (y lo mismo con la barra, el mezclador y el tamaño de la partitura). Ahora, mientras la obra que tiene su propio tema siga abierta con él, lo que llega de tus otros dispositivos se guarda como lo tuyo, pero no se le pone encima. Si cambias el tema a mano o abres otra cosa, vuelve a aplicarse como siempre.
- Abrir un enlace ya no cambia la disposición guardada como tuya (barra, mezclador, tamaños), igual que ya pasaba con el tema: antes se guardaba y se sincronizaba con tus otros dispositivos.

## 0.72.0 — 2026-12-18
- **Escuchar en Explorar, sin esperar a bajarla entera.** Al elegir una obra, empieza a bajarse en segundo plano (precarga); al darle a Escuchar, suena en cuanto hay unos segundos de su grabación, y el resto sigue llegando mientras suena. Si la conexión va lenta, espera lo justo para no cortarse (calcula a qué velocidad llega), y si aun así se le acaba, se para un momento y sigue exactamente donde iba. Si la conexión se queda parada, la descarga sigue desde donde se cortó.
- **Barra de progreso en Explorar:** lo bajado, lo que ya puede sonar y por dónde va («0:32 / 3:28 · su sonido grabado · bajado 45 %»).
- **Mientras suena, la ventana enseña esa obra:** su partitura, con su tema y el cursor siguiendo lo que suena, en el sitio de la tuya (solo para mirar). Al parar, vuelve la tuya tal como estaba. Lo que se ve, lo que suena y el tema son de la misma obra.
- **El tema y la partitura, lo primero del .session:** al guardar, su tema va al principio y la grabación al final, así quien la escucha desde Explorar la ve con su tema desde el primer momento. Las publicadas antes tienen el tema al final: se pide aparte el último trozo para tenerlo enseguida (o vuelve a publicarlas).
- **Corregido:** al escuchar desde Explorar una obra con su sonido grabado sonaban también sus instrumentos (en el mismo equipo en que se grabó, casi igual: sonaba el doble de fuerte; en otro, mezclado con sonidos distintos).
- **A la tele:** la página de Chromecast dice cuándo Chrome no encuentra ningún Chromecast en la red (por eso no sale el icono) y qué hacer.
- Por dentro: el MP3 de la grabación se lee a trozos (minimp3, dominio público), comprobado igual muestra a muestra que al abrir la obra, también con las grabaciones de MuseScore.

## 0.71.2 — 2026-12-18
- **«Escuchar» en Explorar suena con su sonido grabado.** Una obra publicada con su sonido grabado (el de tu PC al grabarla, o una grabación de fuera) se oye con él, como al abrirla con su enlace, y no con los instrumentos del equipo en el que la escuchas. Si esa versión no lo lleva, lo dice abajo («esta versión no lleva su sonido grabado»).
- **Ya no suena a la vez la obra abierta.** Al escuchar otra sin abrirla (o lo que reproduce alguien a quien miras en directo), sonaban también las notas de la obra abierta, o su sonido grabado, siguiendo la posición de la otra. Ahora callan, y al parar todo vuelve como estaba. Comprobado midiendo lo que sale por la salida de audio: solo la grabación de la obra que se escucha.

## 0.71.1 — 2026-12-17
- **La web no arrancaba («WebAssembly.Table.get(): Argument 0 must be convertible to a valid number»).** La copia que el navegador guarda de la aplicación tenía mezcladas dos versiones: la página de una versión vieja (la 0.63.0, de una visita en la que la descarga se quedó a medias) y, bajo su nombre, el programa de la 0.71.0, que se bajó hoy para completarla. Ahora cada versión lleva la huella exacta (SHA-256) de sus archivos y su propia clave por compilación: si lo guardado no coincide, no se usa, y la página de ahora y la aplicación se bajan otra vez, solas. «Reintentar» también borra la copia guardada. Y la versión nueva se ve sin esperar a la caché de GitHub (hasta 10 minutos).

## 0.71.0 — 2026-12-17
- **La paleta, como en Recording Session 1.x y en Studio 4:** la columna de figuras (redonda... semifusa, sostenido, bemol, becuadro, puntillo y tresillo) solo sale con la herramienta de nota; con la flecha y las demás, la paleta es más estrecha (herramientas y marcas). Los atajos de las figuras (1, 2, 4, 8..., +, -, =, punto, T) funcionan siempre. Si la prefieres con las figuras siempre: Ver › «Paleta: figuras siempre a la vista».
- **Metrónomo con ajustes:** Opciones › Reproducción › «Metrónomo: cuándo, sonido y volumen...»: encenderlo, que suene solo al grabar (o también al reproducir), el sonido (clic, madera o suave), el volumen, el acento en el primer tiempo y el compás de entrada al grabar. Se oye al momento. Encenderlo y apagarlo sigue en Opciones › Reproducción › Metrónomo (Ctrl+M).

## 0.70.2 — 2026-12-17
- **Una grabación de fuera ya no se pierde al publicar ni al guardar.** Las obras con «Su sonido: una grabación de la obra» (el MP3 de MuseScore, la grabación de un intérprete) podían volver a grabarse con los instrumentos de tu equipo al publicarlas «con su sonido grabado», o quedarse sin el MP3, si el programa notaba cualquier diferencia (un plugin distinto, la mezcla). Ahora una grabación de fuera es el sonido de la obra: no se vuelve a grabar nunca, y no la invalidan los instrumentos, la mezcla ni corregir notas de la partitura (lo grabado es lo que es); solo cambiar los compases o las repeticiones. Las guardadas antes también valen al abrirlas.

## 0.70.1 — 2026-12-17
- **El borde de arriba del contador de LEDs, en la misma raya que el de los botones de la barra** (iba un píxel o dos más arriba).
- **Sin el título «Partitura»:** la partitura empieza justo debajo de la barra (una franja menos). El del mezclador se queda: lleva el botón para encogerlo.

## 0.70.0 — 2026-12-17
- **El sonido, a la tele (Chromecast y DLNA), sin dar de alta nada** (como en cam-ui). Configuración › «El sonido, a la tele...». El programa sirve por la wifi lo que sale por el master, como MP3 en directo:
  - **Chromecast:** «Elegir el Chromecast» abre una página en el navegador de este PC (Chrome o Edge); se pulsa el icono de Cast y se elige la tele. Se puede cerrar la página cuando ya suena.
  - **Teles DLNA** (Samsung AllShare, LG, Sony...): «Buscar», elegir la tele y «Mandar».
  - Mientras la tele escucha, el PC se calla (casilla «Que suene también en el PC»).
  - **El cursor va a la par con la tele:** la tele suena un poco más tarde; con Chromecast el retraso se mide solo (la página va diciendo por dónde va la tele) y el cursor, el contador y el desplazamiento de la partitura se retrasan lo mismo. Con DLNA no se puede medir: hay un ajuste a mano. Para tocar en directo no sirve (llegaría tarde).
  - La primera vez, Windows puede preguntar por el firewall: hay que permitirlo en redes privadas.
  - En la web, la tele se elige en el propio Chrome (menú ⋮ › Enviar… › Enviar pestaña); el menú lo explica.
  - La imagen (la partitura en la tele) va en otro paso: hace falta codificar vídeo H.264, con lo que ya trae Windows.
- **La barra de botones, a la proporción de Midisoft sin escalar:** a 100 %, cada botón mide 42 (antes 48), así que un botón de la paleta es 0,9 veces uno de la barra y una columna del mezclador, unas 1,8 veces, como en Studio 4 y Recording Session. Los tamaños de partida vuelven a ser 100 % en las tres zonas (líneas limpias, sin escalar).

## 0.69.0 — 2026-12-17
- **Pilotos MIDI «In» y «Out»** en la barra, a la derecha (como en Midisoft Studio 4): «In» se enciende cuando llega algo por una entrada MIDI (y brilla flojo si solo llega la señal de vida del teclado, que ya dice que el cable funciona); «Out», cuando sale algo por un puerto MIDI. Un clic abre Dispositivos de audio y MIDI.
- **Monitor de lo que llega, en Dispositivos de audio y MIDI:** un piloto y lo último que ha llegado, en claro («Nota Do4 (60), fuerza 92, canal 1 · de MidiPort», el pedal, la rueda...), y cómo están las entradas: abiertas, apagadas o que no se dejan abrir. «Abrir otra vez» intenta abrir las apagadas y, si alguna no se deja, lo dice: en Windows cada entrada MIDI solo la puede abrir un programa a la vez (la versión web abierta en Chrome, otro secuenciador, MIDI-OX...).
- **Las listas de Dispositivos se leen con un tema oscuro:** el nombre de la entrada MIDI («MidiPort») y los canales de salida salían en gris claro sobre blanco.

## 0.68.0 — 2026-12-17
- **Tamaños de partida con las proporciones de Midisoft.** Medidos en capturas de Recording Session 1.x y Studio 4: un botón de la paleta es casi como uno de la barra (0,9 veces su ancho) y cada columna del mezclador, unas dos veces. Ahora se parte de botones superiores 100 %, paleta 115 % y mezclador 120 % (en la 0.70.0 se cambió: todo a 100 % y la barra más estrecha). Ver › Aspecto › «Tamaños de partida» los pone de golpe; en Temas › Colores de las zonas, doble clic en el tamaño de una zona la devuelve al suyo. Si ya habías cambiado los tamaños, se quedan como los tenías hasta que lo pidas.
- **Contador de LEDs más aprovechado:** «Compás», «Tiempo» y «Tick» van debajo del panel, fuera y en pequeño (como en Studio 4), cada uno bajo sus cifras; las cifras ocupan todo el panel (bastante más grandes) y el contador es algo más estrecho, con más sitio para la velocidad.

## 0.67.0 — 2026-12-17
- **El tempo tocado, escrito en la partitura.** Cuando una obra lleva el tempo de una interpretación (de Música › Tempo de una grabación, de una transcripción o de un MIDI tocado), sus cambios suenan pero antes no se veían. Ahora se leen y se escriben encima de la primera pista: «rit.» (o «poco rit.», «molto rit.») donde empieza a frenar, «accel.» donde aprieta, «a tempo» donde vuelve, un calderón donde un pulso se alarga más del doble y «♩ ≈ 96» al empezar cada sección con un tempo distinto. Van en cursiva y algo más suaves que lo escrito, para que se distingan. Ver › «Indicaciones del tempo tocado» las quita.
- **Vúmetro de la pista elegida, sonando lo grabado:** se quedaba apagado (en el vals, la mano derecha). Ahora se mueve con sus notas, como las demás.
- **El color de la nota que suena** (y el de la línea de la reproducción) ya no es siempre rojo: Temas › Partitura y fondo › «Al sonar».
- **Texturas con degradado y zoom.** Lo que deja ver la textura donde aclara puede ser un degradado de dos colores (de arriba abajo, de izquierda a derecha, en diagonal o del centro afuera) en vez de blanco; y cada textura tiene su zoom (del 25 % al 400 %). En las piezas (Relieve y forma) y en el papel de la partitura (Partitura y fondo), por separado.
- **«Actualizar» en Temas:** al abrir Temas, el tema en uso no quedaba elegido en la lista y «Actualizar» no se encendía al cambiarlo. Ahora sale elegido y cualquier cambio enciende «Actualizar».

## 0.66.0 — 2026-12-17
- **Una grabación como su sonido:** Archivo › «Su sonido: una grabación de la obra (MP3 de MuseScore, de un intérprete...)». La grabación va dentro de la sesión y suena de la mano de la partitura, nota a nota; al compartirla o publicarla, quien la abre oye esa grabación (con el candado del modo escucha, como el sonido grabado). Dos casos:
  - **Sigue la partitura** (la exportó MuseScore, Sibelius, Finale... con el mismo tempo): se compara su armonía con la de la partitura (cada décima de segundo) y sus ataques; si va a la par, se coloca al centésimo; si se separa en algunos sitios, por partes. Cualquier instrumentación.
  - **Es una interpretación** (piano, con rubato): primero se saca su tempo nota a nota (como en Música › Tempo de una grabación) y luego se coloca.
- **Sonando lo grabado, manda la grabación:** la partitura (y lo que suene aparte: pistas añadidas, metrónomo) va a su paso, sin separarse ni dar saltos.

## 0.65.0 — 2026-12-17
- **Cambios de tempo a lo largo de la obra (mapa de tempo).** Antes el programa tenía un solo tempo y de un MIDI se quedaba con el primero: «This is Berk» (♩=83 al empezar; luego 120, 123, 126, 131 y 133) sonaba mal entero. Ahora suenan todos (también al exportar audio y MIDI y en su sonido grabado), van en la sesión, se ven en la partitura como «♩ = 120» encima de la primera pista (doble clic para cambiarlo o quitarlo) y la barra dice el tempo de donde va la reproducción. Música › Tempo... (Ctrl+E) pone el de la obra o un cambio desde el cursor.
- **El tempo de una grabación (rubato), sobre una partitura que ya está bien:** Música › «Tempo de una grabación (rubato)...». Le das el MP3 (o el _crudo.mid de una transcripción), lo reconoce, empareja sus notas con las de la partitura y pone un cambio de tempo en cada nota o acorde emparejado: la partitura no cambia, pero al tocarla cada nota cae donde la tocó el intérprete (la agógica: sus rit., accel., calderones). Esos cambios suenan pero no se escriben en la partitura. Con tu vals y su MP3 original: la mitad de las notas a 5 ms o menos de donde sonaron, el 90 % a menos de 51 ms (con el tempo fijo que tenía, 0,7 s de mediana y hasta 3 s).
- **Transcribir una grabación de piano** abre ahora la versión con el tempo de la grabación (las mismas notas que la de tempo fijo, que se sigue guardando aparte): suena con el rubato del intérprete en vez de a tempo fijo.
- **«Recuperar el trabajo» sin motivo:** al abrir el programa con una obra con plugins (doble clic en el archivo), a veces salía «se cerró mientras cargaba el plugin...» aunque la vez anterior se cerró bien: la comprobación leía la marca que acababa de escribir esa misma obra. Ahora mira la de la vez anterior.
- **El Registro (para encontrar fallos)** ya no está a la vista en Ayuda: en «Acerca de», Ctrl+Alt+Mayús+F12 (con o sin la tecla Windows) destapa «Registro...» y «Actualizaciones sin avisos...»; desde entonces el Registro también está en Ayuda.

## 0.64.0 — 2026-12-17
- **Un enlace abre una sesión aparte.** Al abrir el enlace de una obra ya no sale «Recuperar el trabajo» (ni se mezcla con lo que estuvieras haciendo en otra pestaña): esa pestaña es solo para mirar y escuchar, no deja nada que recuperar ni toca tu sesión de siempre (sus guardados automáticos, tu tema y tus opciones siguen como estaban). Lo que guardes a mano desde ella va a tu equipo, como siempre. Si había algo que recuperar, se ofrece la próxima vez que abras el programa sin enlace.
- **En directo, desde qué aparato emite cada uno.** Al mirar a alguien, la ventana dice «Mirando a Ana · desde iPad, en la web (Safari)» (o el nombre del PC con Windows, Mac o Linux); también en la lista de quién emite y en el menú del ojo. Se dice aunque no hayas conectado la cuenta.
- **Una sola entrada para las obras publicadas:** Archivo › Nube / Social › «Explorar obras publicadas (las tuyas y las de otros)». Tú vas el primero de la lista (con tu aro y «tú»); en lo tuyo están Nueva carpeta, Renombrar y Eliminar; en lo de otros, esos botones ni aparecen y sí la valoración (las tuyas no se valoran).

## 0.63.0 — 2026-12-17
- **Su sonido grabado: la obra suena en cualquier equipo como en el tuyo.** Al publicar una sesión (Archivo › Nube / Social › Publicar esta obra) está marcado «Con su sonido grabado»: la obra se graba con tus instrumentos y efectos (Pianoteq, HALion, lo que uses) y va dentro de la sesión, en MP3, con marcas de tiempo. Quien la abre (también por el enlace, en la web o en un iPad, sin tus plugins) pulsa el Play de siempre y oye exactamente eso, cada nota en su momento con la partitura. También con Archivo › «Guardar con su sonido grabado»: al guardar, si algo cambió, se vuelve a grabar (en una pieza de 3½ minutos, unos segundos).
- **Modo escucha, con un candado en la barra de estado.** Las obras de otros con su sonido grabado se abren con el candado cerrado: te mueves por la partitura con normalidad (rueda, zoom, clic para llevar ahí la reproducción) y suena lo grabado. Las pistas se ven como siempre (sus medidores se mueven con sus notas), pero tocarlas, o cualquier cambio, ofrece abrir el candado.
- **Con el candado abierto:** puedes añadir pistas y suenan con tus sonidos a la vez que lo grabado. Si cambias algo de lo que ya sonaba (una nota, una pista, la mezcla, su instrumento), la obra pasa a sonar con tus sonidos; si lo deshaces, vuelve lo grabado.
- **Archivo › Exportar › «Su sonido grabado (MP3)...»**: el MP3 que va dentro, tal cual.
- **Enlace a una obra:** fuera la ventanita «Escuchar»: se escucha con el Play normal. En la web, si una obra usa plugins y no trae su sonido grabado, ya no salen ventanas de «Faltan instrumentos» que cerrar: lo explica la barra de estado.
- Al publicar, la música se ofrece de entrada como sesión (con todo) en vez de MIDI.
- Los plugins que no se pueden cargar (en la web, o un VST que no tienes) ya no se pierden si guardas la obra.
- **Tema por defecto:** clic derecho sobre un tema en la lista de Temas (o Ver › Aspecto › «Tema por defecto»). Al arrancar sin abrir una obra, al empezar de cero (Nuevo) o al importar un MIDI, se pone ese tema; las sesiones siguen abriéndose con el suyo. Una estrella lo marca en la lista.

## 0.62.1 — 2026-12-17
- **El enlace para escuchar una obra ya la abre en la web.** Decía «No se pudo abrir la obra del enlace: no hay conexión con GitHub»: la descarga llevaba unas cabeceras que el servidor de GitHub rechaza cuando las pide una página web. Ahora va sin ellas.

## 0.62.0 — 2026-12-17
- **Enlace para escuchar una obra publicada.** En «Explorar obras» (o al publicarla) hay «Copiar enlace»; también en Archivo › Nube / Social › «Copiar enlace para escuchar esta obra». Quien lo abre ve la obra en la web del programa, sin instalar nada, con un botón grande «Escuchar» (el navegador pide un toque antes de sonar). Al publicar una obra, el enlace queda ya copiado. (Por ahora suena con los sonidos de quien la abre; lo siguiente es que suene grabada, como en tu equipo.)
- **Texturas sin juntas:** las maderas estiradas (palisandro, roble, caoba, ébano, cerezo) dejaban una raya vertical en cada repetición. Ya encajan pieza con pieza; una prueba lo comprueba en todas las texturas.

## 0.61.0 — 2026-12-17
- **Efectos en el master.** El master del mezclador tiene su fila «FX», como las pistas: clic para ver y cambiar los efectos, clic derecho para añadir uno, doble clic para abrir sus ventanas. Se aplican a toda la mezcla (el metrónomo no pasa por ellos) y se guardan con la obra.
- **Varios efectos por pista, más fácil:** hasta 8 por pista (y en el master). El menú de FX enseña los que hay, en orden, cada uno con sus opciones (abrir, desactivar, quitar, cambiar por), y debajo «Añadir otro efecto».
- **Alt + rueda en lo blanco de la partitura:** avanza o retrocede por la partitura (además de Mayús + rueda).

## 0.60.3 — 2026-12-16
- **Menú del ojo del directo:** apartados con letra normal y apagada, entre separadores (sin la negrita grande); «Ya estás emitiendo desde...» y «Solo estás emitiendo tú».
- Tus otros aparatos ya no salen como «otros» cuando no dicen su cuenta (la web sin conectar): se reconocen también por tu nombre.
- El ojo gris se ve: sobre el fondo claro de la barra de estado, en gris oscuro.

## 0.60.2 — 2026-12-16
- **Mezclador, pistas elegidas a la vez:** en vez del marco alrededor, el nombre del instrumento toma el color de la selección, y el nombre de la pista y los FX se oscurecen un poco.

## 0.60.1 — 2026-12-16
- **Un ojo en la barra de estado, siempre.** Gris cuando no emites; rojo «EN DIRECTO» cuando sí. Al pulsarlo: emitir (o dejar de emitir) desde este aparato, quién te mira, desde qué otros aparatos tuyos emites, quién más emite ahora (pulsar = mirar) y «Nombre, avisos y más...».
- **Pestañas:** ya no salen más oscuras que los botones (el color se teñía dos veces). Todas del color de un botón; la elegida, más baja y unida a su página.
- **Mezclador:** fuera la franja del color del fondo que asomaba arriba y a la derecha de cada pista.

## 0.60.0 — 2026-12-16
- **Emitir en directo también desde la web** (también en el iPad): quien mira ve la página del programa con sus ventanas, tu puntero, y oye lo que suena. Antes solo se podía emitir desde el programa de escritorio.
- Al dejar de mirar ya no se corta la conexión del directo antes de tiempo (podía dejar «Conectando...» sin llegar a verse).
- Si emites sin haber puesto nombre, se usa el de tu cuenta (o uno corto), no un código.
- El botón «Mirar», con el signo de Nube / Social.

## 0.59.4 — 2026-12-16
- **Nube / Social, como submenú de Archivo, con cada cosa en su entrada:** «Abrir una de mis obras publicadas...», «Explorar obras de otros...», «Publicar esta obra...», «Emitir en directo», «Ver en directo a otros...», «Mi cuenta...» y «Mis ajustes, iguales en todos mis aparatos...». La ventana grande que lo mezclaba todo desaparece: queda solo la del directo (tu nombre, emitir, avisos y quién emite).
- **Maderas de instrumento** (en vez de las de suelo): abeto (tapa de violín o de piano), arce atigrado (fondo de violín), caoba, palisandro, raíz (lupa, de mueble de piano), además de ébano, nogal, cerezo, roble y veta recta. Se van «Tablas», «Parqué», «Pino» y «con nudos».
- **Papeles para escribir música:** papel antiguo (de partitura vieja) y lienzo fino, y el de acuarela más fino.

## 0.59.3 — 2026-12-16
- **Publicaciones, en Archivo.** «Abrir publicación (tuya o de otros)...» y «Publicar...» están en el menú Archivo, junto a Abrir y Guardar. En Nube / Social, el botón pasa a llamarse «Abrir publicaciones...».
- **Se ve cuándo la obra está en tu nube:** una nubecita sobre el botón «Guardar», y en el menú «Guardar (también en tu nube)».
- **Nube / Social bloquea la ventana principal mientras está abierta** (como las demás ventanas de diálogo): ya no se pueden abrir los menús por detrás. «Mirar» la cierra y abre la ventana de mirar.
- **21 texturas más, por familias en la lista:** papeles (verjurado, acuarela, pergamino, reciclado, kraft), granos (grueso, suave, arena), metales (cepillado vertical, martillado, rayado, chapa de rombos) y maderas (veta recta, con nudos, roble, pino, tablas, ébano, parqué, nogal, cerezo).

## 0.59.2 — 2026-12-16
- **Pestañas:** la elegida baja hasta su página y se une a ella (sin la raya clara de antes); las demás quedan un poco más arriba, separadas por la raya.
- **Botones y pestañas de las ventanas** (temas, avisos, Nube / Social...) con el color de «Ventanas» del tema: se integran con su fondo. Los de la ventana principal siguen con el de las paletas.

## 0.59.1 — 2026-12-16
- **Abrir / Guardar tras «Cambios sin guardar» vuelve a sacar su diálogo.** En Windows, el diálogo de abrir (o el de guardar) se abría desde dentro de la pregunta y se cerraba con ella sin llegar a verse; ahora sale cuando la pregunta ya se ha ido.

## 0.59.0 — 2026-12-16
- **Nube / Social.** Archivo › «Nube / Social...»: arriba «Tu nube» (tu cuenta, publicar tus obras, tus ajustes en todos tus aparatos) y debajo «Con los demás» (tu nombre, obras de otros, el directo).
- **Guardar una obra de tu nube la actualiza allí.** Al abrir una obra tuya desde la nube, «Guardar» la guarda también en tu nube (si no hay conexión, se sube sola en cuanto se pueda). Si es de otro, la suya no se toca: te ofrece guardar una copia tuya en tu nube o en este equipo. El título dice «(en tu nube)» o «(de quien sea)».
- **Mezclador como en Nuendo:**
  - Ctrl+clic en Mute, Solo o Rec: a todas las pistas. Alt+clic: solo en esa (las demás, quitado).
  - Varias pistas a la vez: Ctrl+clic en el fondo de una columna la añade o la quita; Mayús+clic, de la actual a esa. Las elegidas llevan un marco.
  - Mover un mando (volumen, panorama, chorus, reverb) o pulsar Mute/Solo/Rec en una de las elegidas lo cambia en todas a la vez (sumando lo mismo). Alt+Mayús mientras se mueve: en todas las pistas (Q-Link).
  - Ctrl+A con varias pistas elegidas: todos sus eventos.
  - Doble clic en el fondo de una columna: esa pista, elegida y en el centro de la partitura (en el nombre: sus ajustes, como antes).
- **Doble clic en el espacio vacío de una pista** (partitura): se eligen todos sus eventos (notas y marcas).
- **Elegir instrumento con el teclado:** flechas arriba/abajo recorren la lista y suena cada uno; izquierda/derecha cambian de tipo (General MIDI, FM...); tecleando el nombre o el número se salta a él.
- **Ocho texturas más:** piedra (mármol), cuero, hormigón, fibra de carbono, corcho, lino, ranuras y rejilla perforada.
- **Pestañas:** la abierta, entera, en negrita, con su borde y sin raya debajo; las demás, más bajas y apagadas.

## 0.58.2 — 2026-12-16
- **Registro para encontrar fallos.** Ayuda › «Registro (para encontrar fallos)...» abre la carpeta con registro.log: qué se hacía, el aparato de audio, los plugins que se cargan, las conexiones del directo y los errores. Si la ventana deja de responder más de 5 s, queda escrito desde cuándo, qué se estaba haciendo y (en Windows) en qué parte del programa o de qué plugin está parada. Si el programa se cierra de golpe, también.
- **Reproducir sin salida de audio** ya no se queda en nada: lo dice y abre la ventana para elegirla.
- **Pestañas:** la abierta, del mismo color que los botones normales de esa ventana.
- **Temas:** cambiar el tamaño de una zona con Ctrl+rueda con la ventana de temas abierta activa «Actualizar».

## 0.58.1 — 2026-12-16
- **Directo: solo se ve el programa.** Antes se emitía el trozo de pantalla de la ventana, con lo que hubiera encima (otra aplicación, una conversación...). Ahora se pinta cada ventana del programa por sí misma (la principal, la paleta, los menús, los plugins), aunque esté tapada, y nada de otras aplicaciones.
- **Ventana de Actualizaciones con el color del tema** (antes, fondo claro fijo y letras del tema: no se leía con temas oscuros).

## 0.58.0 — 2026-12-16
- **El directo, como pantalla compartida.** Quien mira ve la ventana del programa de quien compone, tal cual (con su ratón), y oye lo que suena allí. Ya no hace falta tener los mismos instrumentos ni sincronizar la reproducción: se acabó el «disco rayado».
- Viaja directamente de un aparato a otro (WebRTC), sin servidor de por medio. La imagen baja de tamaño sola si la red no da de sí, y vuelve a crecer cuando puede. Si la red no deja conectar directamente, se dice.
- Todo en hilos aparte: emitir no frena el programa.
- Mirar: desde el programa y desde la web (también en el iPad). Emitir: desde el programa (Windows primero); desde la web llegará después.
- En el programa no hace falta ningún navegador: lo hace él mismo.

## 0.57.10 — 2026-12-16
- **Las ventanas de los plugins (HALion, todos los VST) ya no se quedan detrás de la ventana que las abre.** Abiertas desde los ajustes de la pista o el elegidor de instrumentos, quedan encima y se pueden usar; esa ventana espera a que cierres la del plugin. Y si el plugin tarda en preparar su ventana, se vuelve a traer delante cuando está lista.
- **Pestañas:** todas del mismo color (sin oscurecer); la elegida se une a su contenido y las demás llevan la raya que las separa.

## 0.57.9 — 2026-12-15
- **La web arranca al momento después de la primera vez.** Se guarda una copia de la aplicación en el navegador: al abrir ya no se descarga de nuevo. Las versiones nuevas se bajan en segundo plano mientras trabajas y avisan arriba («Versión X lista: se usará la próxima vez que abras» · «Usar ahora»).
- **La primera descarga dice cuánto lleva** (MB de los que hay) y la barra avanza; «Está tardando mucho» solo sale si de verdad se para.

## 0.57.8 — 2026-12-15
- **Los temas que eliminas ya no vuelven.** Al sincronizar tus aparatos, lo borrado también se sincroniza: se anota y se borra en los demás, en vez de volver desde el que aún lo tenía.
- **Tus temas compartidos, en todos tus aparatos.** Con tu cuenta, los que compartiste desde otro aparato aparecen en «Tuyos» y se eligen como los demás.
- **Pestañas:** la actual, del color normal de un botón; las demás, algo más oscuras.
- **Cuenta en el iPad o el móvil:** botón «Pegar» junto al token (el navegador pregunta; pulsa «Pegar»). «A otro dispositivo (QR)» sin cuenta en ese aparato explica dónde se abre el QR (en el aparato ya conectado) en vez de no hacer nada.

## 0.57.7 — 2026-12-15
- **Contador de la barra a tu gusto.** En Temas › Relieve y forma, «Contador (LEDs)»: el tono de las cifras y «Invertido» (fondo encendido de ese color con las cifras oscuras). Se guarda con el tema.

## 0.57.6 — 2026-12-15
- **Escuchar en Social ya no mezcla tu obra.** Al escuchar una obra de otro (o lo que comparte alguien en directo) solo suena esa; antes sonaba a la vez la que tienes abierta.
- **Valoraciones más fiables.** Las estrellas cambian en cuanto pulsas; si GitHub aún devuelve la versión anterior (tarda un poco en ponerse al día), se respeta la tuya y no se pierde, y si el guardado choca con otra versión se vuelve a intentar solo.
- **Nota bajo el ratón, encima de todo:** su primera cabeza se pinta por encima de las demás notas, para verla aunque esté tapada.

## 0.57.5 — 2026-12-15
- **Notas largas, fáciles de coger.** Una nota que dura varios compases se selecciona, se arrastra o se borra pinchando en cualquier parte de lo que dura (sus trozos ligados o las ligaduras), no solo en su primera cabeza, que a menudo queda tapada por otras notas o lejos de la vista.
- **Se ve la nota entera bajo el ratón:** una franja suave marca dónde empieza y hasta dónde llega, aunque su principio esté tapado.

## 0.57.4 — 2026-12-15
- **Ventana Social.** Archivo › Social... abre una sola ventana con todo lo que es con los demás: tu nombre (editable), tu cuenta (Conectar / Cuenta...), abrir música de otros, publicar la obra, tus ajustes en tus aparatos y el directo (compartir, avisos y quién está compartiendo).
- **Mayús + rueda sobre una nota** dice en la barra de estado la fuerza (velocidad) o cuánto suena, y la nota suena para oír el cambio.
- **Temas: nuevo color para las ventanas** («Ventanas»), aparte del de la paleta. Los temas antiguos empiezan con el de la paleta.
- **Editor de temas:** «Actualizar» solo se activa si hay cambios; renombrar pide primero seleccionar y luego hacer clic (no al seleccionar); «Resetear» se distingue de los demás botones; las pestañas que no son la actual, algo más oscuras; la textura de la partitura tiene también «Invertida» e «Imagen...», como las zonas.
- **Windows:** las ventanas del programa ya no se recolocan mientras arrastras o tienes un botón del ratón pulsado (el «ratón pegado»).

## 0.57.3 — 2026-12-15
- **En directo, quien mira oye la obra entera.** Antes se paraba al llegar al final de la obra propia de quien miraba, aunque la de quien compone fuera más larga o se repitiera una zona larga. Ahora lo para solo quien compone, al parar.
- **Si quien compone repite una zona, quien mira la repite igual.** Se le manda dónde empieza y dónde acaba.
- **Si quien miras se desconecta,** la ventana lo dice y deja lo último que se vio. **Cuando vuelve, se sigue viendo solo**, sin tener que abrirla otra vez (también si deja de compartir y vuelve a empezar). Si eres tú quien pierde la conexión, el programa se reconecta solo cada 5 segundos y sigue mirando.

## 0.57.2 — 2026-12-15
- **En directo, tú en otro aparato se ve como tú.** Cada aparato que comparte sale en la lista: el programa, la web en una pestaña, el móvil... Con la misma cuenta de Social, ahora cada uno se reconoce:
  - «(tú, aquí)» para este;
  - «(tú, en la web)» o «(tú, en <nombre del ordenador> (Windows))» para los demás.
- Ya no avisa de que «alguien empieza a compartir» cuando eres tú en otro aparato.

## 0.57.1 — 2026-12-15
- **La lista de Temas, por grupos plegables:** primero «Tuyos» (en negrita), luego «De otros» (en cursiva, con la foto y el nombre de su autor) y al final «De fábrica».
  - Cada grupo tiene su cabecera con ▾/▸ y cuántos temas hay. Un clic lo pliega o lo despliega, y se recuerda para la próxima vez.
  - Con las flechas, las cabeceras se saltan.

## 0.57.0 — 2026-12-15
- **«Social»: todo lo que es con los demás, con un mismo nombre y un mismo signo** (dos personas, en violeta). Antes se llamaba «Escaparate».
  - Archivo › Social: abrir música de otros (o tuya), publicar esta obra y, en directo, compartir lo que compongo o ver cómo compone otro.
  - En Temas, «Explorar». En la ventana del instrumento, «Explorar otros» y «Publicar este».
- **Versiones de los temas compartidos:**
  - Si cambias un tema tuyo que compartes y lo guardas («Actualizar» o «Guardar como...» con su nombre), pregunta si publicar la versión nueva.
  - Quien lo tenga lo verá en su lista como **«nueva versión»**. Con un clic se ve puesta, y elige «Actualizar», «Quedarme con la mía» (de esa versión no vuelve a avisar) o «Decidir luego».
  - Los temas que vienen de otros llevan en la lista la foto y el nombre de su autor.
- **El limbo:** si quitas de tu lista un tema que compartes, deja de ser tuyo y pasa a «Sin dueño», en Social › Explorar (último de la lista de usuarios).
  - Quien ya lo tenga lo sigue teniendo. Desaparece de allí cuando ya nadie lo usa: cada uno apunta en su espacio qué temas de otros usa.
  - Solo tú puedes recuperarlo como tuyo: al abrirlo desde Sin dueño, «Recuperarlo».
- **Ventana de Temas:**
  - Debajo de la lista: «Actualizar» (guarda los cambios en el tema elegido, con su nombre) y «Guardar como...».
  - **Local:** Importar, Exportar. **Social:** Explorar.
  - **Renombrar:** un clic en el tema que ya está elegido abre su nombre para escribirlo (Intro guarda, Esc no). Si lo compartes, también cambia allí.
  - **Resetear** (antes «Volver al Clásico») deja un tema plano, como el MIDISOFT Recording Session clásico.
  - **Columna «Tamaño»:** el % de las paletas, el mezclador, los botones superiores y la partitura. Se arrastra o se escribe, se ve al momento y se guarda con el tema.
- **Ctrl+rueda dice el tamaño en la barra de estado:** «Paleta: 120 %», «Partitura: 90 %»...

## 0.56.0 — 2026-12-15
- **Compartir un tema es marcar una casilla.** En la lista de Temas, cada tema tuyo (los de negrita) lleva una casilla en la columna «Compartir».
  - Al marcarla, el programa pregunta: «¿Exponer este tema para que los demás usuarios lo puedan agregar a su lista?». Al desmarcarla: «¿Dejar de exponer...?».
  - El programa lo pone en tu Escaparate (temas/<nombre>.tema, con sus imágenes dentro) o lo quita. El nombre del archivo lo pone él, sin carpetas ni diálogo de guardar.
  - Sin cuenta conectada, las casillas salen apagadas y, al tocarlas, dicen cómo conectarla.
  - Ya no hay botón «Publicar...». Para ver los temas de los demás sigue «Explorar...».

## 0.55.0 — 2026-12-15
- **Ajustes iguales en todos tus dispositivos** (Configuración › «Ajustes iguales en todos tus dispositivos...»). Funciona con la misma cuenta del Escaparate en el programa, la web y el móvil. Para conectar el móvil, el QR de la 0.54.
  - **Siempre:** tus temas (y el que usas, con sus imágenes) y tus sonidos del sintetizador FM.
  - **Si los marcas** (cada dispositivo marca los suyos):
    - Tamaños: zoom de la partitura, los botones, el mezclador y la paleta.
    - Aspecto: barra y mezclador encogidos, mezclador visible, tema de cada obra.
    - Reproducción y edición.
    - Atajos de teclado.
  - Se sube solo poco después de cambiar algo. Al arrancar (y cada 5 minutos) se trae lo que se cambió en otro dispositivo. Gana lo último que se cambió. La ventana dice cuándo y desde dónde, y tiene «Sincronizar ahora».
  - Se guarda en tu Escaparate (el repositorio público msrs-biblioteca), en «ajustes-sincronizados.json». Cualquiera podría verlo, y la ventana lo avisa. Lo que pase de 8 MB (una imagen enorme) no se sube.

## 0.54.0 — 2026-12-15
- **Llevar la cuenta del Escaparate a otro dispositivo con un QR.** En Escaparate › Cuenta... › «A otro dispositivo (QR)...», sale un código. El móvil (o la tableta) lo lee con la cámara y abre la web ya conectada a tu cuenta, sin copiar ni pegar el token.
  - Como en cam-ui, empareja quien está delante de la pantalla. Por eso el aviso: quien vea el código puede usar tu cuenta.
  - El token va en la parte de la dirección que no se manda a ningún servidor (tras «#»), y la web lo quita de la dirección y del historial nada más leerlo.
  - También sirve desde la web, para pasarla a otro navegador. «Copiar el enlace» lo da para abrirlo en otro equipo.
- El QR lo hace el generador de Nayuki (MIT), incluido en el programa.
- El botón «Escuchar» del Escaparate ya no lleva un símbolo que en la web salía como un cuadrado.

## 0.53.4 — 2026-12-15
- **Windows: las ventanas ya no salen descentradas ni con la sombra lejos.** Ese era el fallo de fondo: desde la 0.52, las ventanas se hacían «propiedad» de la principal para que no taparan a otras aplicaciones, y entonces JUCE calculaba mal su sitio (corrido tanto como la posición de la ventana principal). Ahora no tienen dueño ni van «siempre encima». Cuando la ventana principal está delante, las demás del programa se ponen encima de ella; si se minimiza, se esconden con ella y vuelven al restaurarla.
- **Grabar audio sin el error de frecuencias:** la entrada (micrófono, línea...) se abre aparte, a su propia frecuencia, y la salida no se toca. En Windows el micrófono suele ir a 48000 y la salida a 44100, y juntos daban «no comparten frecuencia». La muestra se guarda con la frecuencia de la entrada y suena bien a la de la salida. Con ASIO, que solo deja un aparato, se usan sus entradas.
  - Si la 0.53 dejó guardada una entrada junto a la salida (y salía el error al arrancar), se quita sola.
  - En Configuración › Dispositivos de audio y MIDI: **«Entrada para grabar muestras»** y una nota sobre dónde se elige la frecuencia de la salida.
  - Con «Windows Audio» la frecuencia de la salida la fija Windows, en Configuración de sonido › el dispositivo › Formato. En «Exclusive Mode» o con ASIO se elige en esa ventana.

## 0.53.3 — 2026-12-15
- **Grabar audio también en la web:** «● Grabar audio» del editor de muestras graba ahora desde el navegador, por el micrófono (o la entrada que elija el navegador). La primera vez, el navegador pide permiso. Si no se da, sale un aviso. Al parar, el micrófono se cierra.
- **Ventana del instrumento:** los botones de abajo («Publicar este instrumento...» incluido) se reparten el sitio cuando no caben, en vez de quedarse alguno fuera.

## 0.53.2 — 2026-12-15
- **Editor de muestras, arreglado y más claro:**
  - **«Probar» toca la muestra elegida**, aunque no tenga teclas o las tenga otra. Antes sonaba la muestra de la tecla, y por eso parecía que Invertir o el bucle no hacían nada.
  - **Una muestra nueva (añadida o grabada) sin teclas libres** toma las de la muestra elegida. Antes se quedaba sin ninguna.
  - **El bucle suena aunque el bucle «al mantener» acabe después del Fin.** Ahora cada bucle cuenta solo hasta el Fin. Si el de «al mantener» no vale, mientras se mantiene la tecla cuenta el normal. Lo de un bucle que queda pasado el Fin se ve rayado.
  - **Las marcas se iluminan:** al pasar el ratón por un mando (Inicio, Fin, Bucle, Al mantener) o al arrastrar una marca, la suya se ve más gruesa y con halo, y su zona más marcada.
  - **Todo en castellano:**
    - Las marcas: I (Inicio), F (Fin), B (Bucle) y M (bucle al mantener la tecla).
    - Los mandos: Nota base, Afinación, Volumen, Panorama, Tecla más grave y más aguda, Ataque, Caída, Sostenido, Al soltar, Ganancia.
    - Los tipos de bucle: no, hacia delante, ida y vuelta, hacia atrás.
    - Los botones: «Recortar (de Inicio a Fin)».

## 0.53.1 — 2026-12-15
- **Arreglado: la paleta flotante cambiaba de ancho sin parar** (sobre todo en Windows, con la pantalla escalada). Ahora solo se ajusta una vez, cuando cambia el borde de la ventana con el redondeo del tema, y no por un píxel de diferencia.

## 0.53.0 — 2026-12-15
- **La biblioteca compartida se llama ahora «Escaparate».** Cada sitio abre solo lo suyo, sin pestañas que mezclen:
  - Archivo › Escaparate: música.
  - Temas › Escaparate: temas.
  - La ventana del instrumento (Muestras o Sintetizador FM): instrumentos. Desde ahí también se publica el de la pista («Publicar este instrumento...» / «Publicar este sonido...»).
- **Probar sin abrir, al explorar el Escaparate:**
  - Temas: con un clic o con las flechas, el tema se pone al momento. Si cierras sin pulsar Abrir, vuelve el que tenías.
  - Música e instrumentos: botón «▶ Escuchar» (y «■ Parar»). Una sesión suena con su tema mientras suena. Un instrumento toca una frase corta y un acorde. Tu obra no se toca.
- **Ventana de Temas, más clara:**
  - «Aceptar» (antes «Usar»), abajo a la derecha.
  - Debajo de la lista, por grupos:
    - Tu lista: Guardar como, Eliminar.
    - Archivo: Abrir, Guardar. Ahora como .tema; siguen abriéndose los .json.
    - Escaparate: Explorar, Publicar.
- **Texturas:**
  - «Propia (una imagen tuya)...»: cualquier imagen sirve de textura. Cuenta su luz: lo claro aclara y lo oscuro oscurece, y se repite como un mosaico. Se guarda dentro del tema al exportarlo o publicarlo.
  - «Invertida»: cambia lo que aclara por lo que oscurece. Va aparte para botones y para el papel de la partitura.
- **Editor de muestras: «● Grabar audio».** Graba por el micrófono o la entrada de línea, hasta 3 minutos, con el tiempo y el nivel en el botón. Se quita el silencio del principio y del final, y queda como una muestra nueva. La entrada se elige en Configuración › Dispositivos de audio y MIDI. Por ahora, solo en el programa de escritorio.
- **Windows:** las sombras de las ventanas ya no se hacen «de la ventana principal», porque podían quedar descolocadas.

## 0.52.1 — 2026-12-15
- **Arreglado: en la web, la biblioteca abierta desde Temas no respondía** (no se podía elegir ni abrir nada). La ventana de temas se quedaba, sin verse, delante de la de la biblioteca y se llevaba los clics.
- **Pestañas con relieve:** siguen el tema (volumen, brillo, textura y bisel); la elegida, más clara.
- **Sin textura en el fondo de la ventana ni en el menú.** Sigue en botones, paletas, mezclador y ventanas.
- **La partitura, con textura propia:** Temas › Partitura y fondo › «Textura del papel» y su cantidad, aparte de la de los botones. Se guarda con el tema.
- **Cuenta de GitHub:** «Ver el token» lo muestra (normalmente va tapado con puntos) y «Copiar» lo pasa al portapapeles, por ejemplo para usarlo en otro equipo.

## 0.52.0 — 2026-12-15
- **Las ventanas del programa ya no tapan a las demás aplicaciones.** Antes, temas, biblioteca, paleta, plugins y avisos se ponían «siempre encima» de todo Windows. Ahora pertenecen a la ventana principal: quedan encima de ella, pero no de otros programas, y se minimizan con ella.
- **La sombra ya no encoge los botones:** subir la sombra del tema cambia la sombra, no el tamaño.
- **La textura (grano, metal, tela, madera, papel) se ve también en el fondo** de la ventana, paletas, mezclador y ventanas, no solo en los botones.
- **Con mucho redondeo:** los botones redondos de la paleta ya no quedan cortados por el borde; la ventana de temas ya no saca una barra de desplazamiento sin necesidad; la barra de título sigue la esquina redondeada (sin puntas claras) y la X de cerrar se ve sobre ella y se pone roja al pasar por encima.
- **Temas › Colores de las zonas: copiar los ajustes de una zona a otra.** Arrastra el nombre de una zona sobre otra y le pasa tono, saturación, brillo y contraste. Con clic derecho: copiar, pegar aquí, pegar en todas o «copiar sus ajustes a ▸» una zona concreta. Las zonas enlazadas cambian juntas.
- **Menús más ordenados:**
  - Archivo: «Biblioteca compartida ▸» (Abrir, Guardar) y «En directo ▸» (Compartir lo que compongo, Usuarios en directo).
  - Ver: primero lo que se muestra, luego pantalla y tamaños, y al final Temas, «Aspecto ▸» (relieve, tema al abrir una obra, letras del navegador) e Iconos.
  - Opciones: los ajustes de instrumentos y MIDI en «Instrumentos y MIDI ▸».
  - «Dibujar con la tarjeta gráfica» pasa a Configuración, y «Memoria del sistema» a Ayuda.
  - Pista: «Elegir su instrumento...», «Ventana de su instrumento» y «Ajustes de la pista...», juntos.

## 0.51.0 — 2026-12-14
- **Biblioteca compartida, por clases:** arriba, «Música», «Temas» e «Instrumentos». Al explorar o guardar una clase no se ven las carpetas ni los archivos de las otras: los temas van en la carpeta «temas» de tu biblioteca, y los instrumentos en «instrumentos». La música sigue donde estaba.
- **Instrumentos en la biblioteca:** desde la clase Instrumentos se guarda el de la pista elegida: uno de muestras (.muestras, con sus sonidos) o un sonido del sintetizador FM (.sonidofm). Al abrir uno, se pone en la pista elegida. También se abren de allí sonidos sueltos (WAV, XI, ITI...). En la ventana de elegir instrumento, Muestras › «Biblioteca compartida...».
- **Guardar** (tu biblioteca): «Renombrar...» cambia el nombre del archivo elegido o, si no hay ninguno elegido, de la carpeta. «Eliminar» quita el archivo elegido o, si no hay ninguno, la carpeta si está vacía. Renombrar y quitar carpetas se hace en un solo cambio en GitHub, sin volver a subir nada.
- **Abrir:** sin carpetas nuevas, renombrar ni eliminar; solo explorar, abrir y valorar, lo tuyo y lo de otros.
- **Cada usuario, con su foto de GitHub.** La tuya lleva un aro verde y «tú»; las de los demás, «de otro». Encima de los archivos se dice de quién son.
- Al renombrar un archivo, las estrellas que le habían puesto otros se quedan con el nombre viejo.

## 0.50.0 — 2026-12-14
- **Instrumento de muestras (sonidos grabados).** Un tipo de instrumento nuevo, «SMP» en el mezclador:
  - Abre WAV, AIFF, FLAC, OGG y MP3, y los formatos de los trackers: IFF/8SVX (Amiga, también comprimido), S3I (Scream Tracker 3), XI (FastTracker 2), ITS e ITI (Impulse Tracker, también comprimidos).
  - De los XI e ITI se toman todas sus muestras, qué tecla toca cada una y su envolvente de volumen. De los WAV, su bucle y su nota base, si los traen.
  - Se guarda dentro de la obra (el sonido, comprimido sin pérdida), así la obra se lleva a otro ordenador sin más archivos.
- **Ventana del instrumento de muestras**, para editar el sonido:
  - La forma de onda con sus marcas, que se arrastran: principio (S), final (E), bucle (L) y bucle de sostenido (s). La rueda acerca y aleja; arrastrar el fondo desplaza; doble clic, verlo todo.
  - Tipo de bucle: Forward (adelante), Ping-Pong (ida y vuelta) y Backward (al llegar al final del bucle, suena hacia atrás una y otra vez). Aparte, un bucle de sostenido, que suena mientras se mantiene la tecla.
  - Nota base, afinación fina, volumen, panorama, y las teclas de cada muestra. En el teclado de la ventana, cada tecla sale del color de su muestra: clic para escucharla; Mayúsculas + arrastrar para dar esas teclas a la muestra elegida.
  - Envolvente Attack, Decay, Sustain y Release (o la del archivo, que se puede quitar).
  - Ediciones: invertir (al revés), normalizar, recortar a S–E, fundido de entrada y de salida, con Deshacer. «Exportar WAV...» guarda la muestra con su bucle y su nota.
  - Se puede arrastrar un archivo de sonido a la ventana.
- **Elegir el instrumento, más fácil:** clic en el instrumento de una pista (mezclador), o Pista › Instrumento de la pista, abre una ventana con los cinco tipos: General MIDI, sintetizador FM, muestras, plugins VST3 y aparato MIDI. Cada tipo tiene su lista: un clic lo pone y suena; doble clic lo pone y cierra. El menú rápido de antes sigue con clic derecho.
- **Temas:**
  - Se pueden guardar en la biblioteca compartida, no solo la música («Compartir...» en el editor de temas, o el formato «El tema actual» al guardar en la biblioteca). «De la biblioteca...» abre uno de los tuyos o de otros: se añade a tus temas y se pone.
  - Al moverte por la lista de temas con las flechas, cada tema se prueba igual que con un clic.
  - Si habías cambiado algo y pasas a otro tema (con clic o con las flechas), pregunta si guardar los cambios, no guardarlos o seguir con el tema.
  - Texturas para la superficie de botones, mandos y paneles: grano, metal cepillado, tela, madera y papel, con la cantidad que quieras.
  - Las líneas del bisel tienen sus propios ajustes: grosor, opacidad y degradado a lo ancho de la línea (fuerte en el borde y desvaneciéndose hacia dentro). Antes, el volumen y el contraste cambiaban su grosor.
- En directo: un instrumento de muestras muy grande (más de 150 KB) no cabe en los mensajes. Quien mira oye en su lugar el instrumento General MIDI de la pista.

## 0.49.0 — 2026-12-11
- **Más ligero en PCs modestos:**
  - Las sombras de botones, mandos y franjas se calculan una vez y se reutilizan (antes, en cada repintado); cada pieza se recorta a su forma una vez en lugar de tres o cuatro. Dibujar la ventana entera cuesta alrededor de un 25 % menos.
  - Al sonar, el panel Master ya no se repinta entero 30 veces por segundo: solo sus pilotos.
  - Al arrastrar un deslizador del editor de temas, el tema se aplica como mucho unas 15 veces por segundo (antes, en cada paso).
  - Windows: en Ver, «Dibujar con la tarjeta gráfica». Si va lento, prueba a quitarlo; en algunos PCs dibujar sin ella es más rápido.
- **Iconos de la botonera de arriba:** cuatro juegos más, en Temas › Colores de las zonas: rellenos (un color), de línea gruesa, planos de colores y píxel. Con la barra encogida, los iconos salen algo más pequeños, para que no queden apretados.
- **Menú del instrumento** (clic en el instrumento de una pista del mezclador), más claro:
  - Arriba dice con qué suena la pista, y debajo lo que se puede hacer con eso: abrir su ventana, elegir el instrumento General MIDI y el canal.
  - Debajo, los cuatro tipos de instrumento, con la misma marca de color que en el mezclador: SF2 (General MIDI), FM (sintetizador interno), VST (plugins) y MIDI (aparato de fuera). El que tiene la pista lo dice.
- **Pistas con color en el mezclador:** dos casillas «El del tema» para conservar el brillo y el contraste del tema. Cada franja toma el color de su pista, pero tan clara u oscura como el fondo del mezclador. Con la casilla marcada, su deslizador se desactiva.
- **Brillo de las piezas:**
  - El «punto de luz» se adapta a la forma de cada pieza: en los botones de texto anchos (Usar, Guardar como...) ya no queda diminuto.
  - La «línea de luz arriba» con dureza baja ya no hace una forma rara en las franjas del mezclador: no pasa de unos píxeles de alto y sigue las esquinas.
- **Tipos de archivo:** solo se asocian los .session. Las obras antiguas .sesion se siguen abriendo desde Archivo › Abrir, pero ya no se asocian a doble clic (el instalador y el programa quitan la asociación que pusieron versiones anteriores).

## 0.48.0 — 2026-12-11
- **Iconos a elegir** (Ver › Iconos del programa y de sus archivos): ocho juegos además de los de siempre, cada uno con icono para el programa, los .mid y los .session. Cuatro de ellos (Corchea, Teclas, Símbolos y Píxel) están pensados para tamaños pequeños: una sola figura grande, trazos gruesos y nada de letras.
  - En Windows cambian la ventana, los accesos directos del menú Inicio y del escritorio, y el icono de los archivos .mid y .session (si los abre el programa). Se mantienen aunque se reinstale.
  - En el navegador cambia el icono de la pestaña.

## 0.47.4 — 2026-12-11
- **Instalador de Windows, la causa de verdad:** si la carpeta del programa no existía en el momento de copiar (la había borrado una desinstalación a la vez), el instalador creaba en su lugar un *archivo* con su nombre (el primero que copiaba, de 7 bytes), y desde entonces ninguna instalación podía meter nada «dentro». Ahora, antes de copiar, se asegura de que es una carpeta (si hay un archivo con ese nombre, lo quita) y copia cada cosa a su ruta completa.

## 0.47.3 — 2026-12-11
- **Editor del sintetizador interno:**
  - Cada gráfico, al lado de sus mandos: la onda junto a Tone y FM, la envolvente junto a Envelope.
  - Nombres de los mandos en inglés, los habituales en los sintetizadores (Brightness, Ratio, Attack, Decay, Sustain, Release, Cutoff...); las explicaciones siguen en las ayudas.
  - Con el tema: fondo, paneles, redondeo y color de las marcas de los mandos; los nombres se leen siempre (antes, gris claro sobre gris claro).

## 0.47.2 — 2026-12-11
- **Mezclador:** con relieve, cada pista (y la general) es una pieza con relieve como los botones de arriba, pegada a la de al lado: el relieve marca dónde empieza y acaba cada una.

## 0.47.1 — 2026-12-10
- **Botonera de arriba y mezclador sin huecos:** los botones de arriba van pegados unos a otros, con su relieve, sin más separación que su propio borde; igual las franjas de las pistas del mezclador, cada una con su relieve entero.

## 0.47.0 — 2026-12-10
- **Diseño unificado con el tema:** todo sale ahora de los mismos ajustes de «Relieve y forma».
  - La botonera de arriba tiene la misma forma que los botones de la paleta (salvo con iconos de botones redondos, que ya lo son).
  - Los paneles (franjas del mezclador, barras) usan el «Volumen» y su tipo (degradado, cojín, cóncavo o bisel), en vez de un degradado fijo.
  - Los huecos (nombre de pista, instrumento, efectos, recuadros) llevan la «Sombra» del tema, y los salientes su «Brillo».
  - Lo elegido en la partitura (notas, cursor, pista) y la marca de mandos y deslizadores usan los colores de acento del tema (los temas de antes, el azul de siempre).

## 0.46.0 — 2026-12-10
- **Tema nuevo «Consola»:** gris carbón casi neutro, relieve de bisel con poco redondeo, iconos de línea claros con texto y acentos ámbar, al estilo de las consolas y mesas de estudio.
- **Colores de acento en los temas** (Temas > Partitura y fondo > Acentos): «Lo elegido» (filas elegidas de las listas, opción señalada de los menús, pista elegida en el mezclador) y «Botón activo» (herramienta y figura elegidas en la paleta). Los temas de antes conservan el azul marino y el cian de siempre.
- La barra de menús ya no se pone gris cuando la ventana principal no es la activa (con paletas y ventanas flotantes casi nunca lo es y parecía desactivada), y su texto también comprueba que se lea sobre su fondo.

## 0.45.2 — 2026-12-10
- **Botones y listas desplegables legibles con temas oscuros:** el color del texto de los botones se compara con el fondo tal como se pinta (con el color del tema), no con el gris de partida; y las listas desplegables, que son blancas, llevan siempre el texto y la flecha oscuros.

## 0.45.1 — 2026-12-10
- **Instalador de Windows:** a veces fallaba con «No se puede encontrar una parte de la ruta de acceso ...\\sonidos\\GeneralUser-GS.sf2»: algo (casi seguro una desinstalación anterior que seguía trabajando) borraba la carpeta del programa mientras se instalaba. Ahora el desinstalador deja una marca mientras trabaja y el instalador espera a que termine aunque Windows no le deje ver los procesos; si aun así la carpeta desaparece, la vuelve a copiar (varias veces, esperando un poco) y, si no hay manera, lo dice claro.

## 0.45.0 — 2026-12-10
- **Letras de la web, otra vez:** el navegador las dibuja como en una página (letra oscura sobre claro, o clara sobre oscuro, cada una con su grosor), en vez de usar para todas la de letra clara, que engordaba las oscuras. Y se puede elegir: Ver > Letras dibujadas por el navegador (si no, por el programa, como antes).
- **Textos legibles sobre cualquier fondo:** etiquetas, casillas y botones comprueban si su color contrasta con el fondo que tienen detrás; si no (gris sobre un tema oscuro, blanco sobre la barra de estado...), se dibujan en negro o en blanco, el que más se lea.
- **Mezclador:** abajo, en este orden, el nombre de la pista (con el color de fondo de la propia pista; la elegida, más oscura), el instrumento y los efectos. El instrumento lleva delante su tipo, con su color: SF2 (verde, General MIDI con SoundFont), FM (naranja, sintetizador interno), VST (morado, plugin) y MIDI (azul, puerto MIDI).
- **En directo, quien mira oye los mismos sonidos:** los ajustes del sintetizador interno de cada pista y, si los tiene instalados, los mismos plugins y efectos (si no, el General MIDI con el mismo programa).
- La ventana para mirar a alguien se abre casi del tamaño del programa.

## 0.44.0 — 2026-12-10
- **En directo, quien mira ve más:** el puntero de quien compone (una flecha sobre su partitura, en su sitio aunque cada uno tenga otro zoom), un anillo rojo cuando pulsa el botón del ratón, y la nota que tiene bajo el ratón en rojo. Si el puntero se sale de lo que se ve, la ventana lo sigue.
- **Y oye lo que reproduce:** cuando quien compone reproduce, quien mira lo oye (casilla «Oír», marcada de serie) y ve el cursor moverse; cada 2 s se ponen a la par. Si en ese momento suena lo tuyo, no se pisa: solo se ve el cursor. Al pulsar Reproducir o Espacio, vuelve a sonar lo tuyo.
- **«● EN DIRECTO» en la barra de estado** mientras compartes, con un ojo y cuántos te están mirando; al pulsarlo, la lista de quién mira y «Dejar de compartir».
- **Compartir en directo se recuerda:** si cerraste compartiendo, al volver a abrir sigues compartiendo, y un aviso al empezar te lo dice (con un botón para dejarlo).

## 0.43.0 — 2026-12-10
- **Letras más nítidas en la versión web:** las dibuja el navegador con su propio motor de texto (con ajuste a los píxeles, como el resto de páginas), en vez del de la aplicación, que las dejaba borrosas como en Linux. Se usa Arial del sistema (mide igual que Liberation Sans, con la que se colocan); donde no hay Arial, la propia Liberation.
- **Copiar y pegar de varias pistas:** lo copiado recuerda de qué pista venía cada nota; al pegar va a la pista del cursor y las siguientes, en el mismo orden (las que falten se crean, con el instrumento de donde se copió), en vez de amontonarse todo en una.
- **Al pegar encima de notas que ya hay, o en otro instrumento, pregunta:** pegar encima o en pistas nuevas (tras la del cursor, con los instrumentos de donde se copió). Con «Hacer siempre esto y no volver a preguntar» no vuelve a preguntar; se cambia en Opciones > Al pegar sobre notas que ya hay, o en otro instrumento.
- **La nota bajo el ratón se ve en rojo**, para saber cuál se va a tocar.
- Símbolos que la fuente de la web no tenía (salían como cuadraditos): ▾ ▸ ▶ ✓ cambiados por ▼ ► √.

## 0.42.9 — 2026-12-10
- **Menús reordenados:** *Ver* reúne lo que cambia lo que se ve (seguir las notas, vúmetros, parámetros de entrada por pasos, paleta flotante, pantalla táctil). *Opciones* queda para cómo se toca y se reproduce, en dos submenús: *Reproducción* (desde dónde, bucle, metrónomo, compás de entrada) y *Entrada* (teclado como piano, dividir en el Do central, oír al apuntar, cursor que sigue, MIDI Thru). *Configuración* incluye los atajos. En *Archivo*, *Importar* y *Exportar* son submenús, y «Compartir en directo» va junto a la biblioteca. En *Edición*, lo de las notas de duración dudosa, en un submenú.
- **Espacio reanuda como la última vez:** si lo último fue reproducir en bucle (y el bucle sigue marcado), Espacio vuelve a reproducir en bucle; si no, normal.
- **Editor del sintetizador interno:** mientras está abierto no se puede tocar lo de detrás (como la ventana de temas); solo Espacio, para reproducir o parar y oír cómo suena.
- **El redondeo de ventanas, pestañas y el asa de la paleta sigue el «Redondeo» del tema** (con 0, esquinas rectas), como los botones.

## 0.42.8 — 2026-12-10
- **Pestañas con el color del tema** (las de la ventana de temas no lo seguían); con relieve, redondeadas por arriba, en las esquinas sueltas.
- **Ventanas sueltas con esquinas redondeadas** cuando el tema tiene relieve: paletas flotantes, temas, atajos, diálogos... Al cambiar a un tema con o sin relieve, las ventanas abiertas se rehacen.
- **El asa de la paleta acoplada** («Paleta», para sacarla) es ahora como la barra de título de la paleta suelta, con el tema y el relieve.
- **Parámetros de entrada por pasos:** sale centrada sobre la partitura la primera vez de cada sesión, y tiene una casilla «Dejar estos parámetros y no volver a mostrar» (se siguen usando; Opciones > Mostrar parámetros de entrada por pasos la devuelve).

## 0.42.7 — 2026-12-09
- **Todas las ventanas con el mismo estilo y con el tema:** la ventana de temas, la de atajos, los diálogos y los avisos usan ahora la misma barra de título que las paletas (no la del sistema o del navegador), y su fondo, sus botones y su barra toman el color de la zona «Paletas» del tema. Al probar un tema en la ventana de temas, la propia ventana cambia también.
- La barra de título de la ventana activa toma el tono del tema (en el Clásico sigue siendo verde azulado); las inactivas, gris teñido.

## 0.42.6 — 2026-12-09
- **El lazo también empieza en la zona de claves, armadura y compás (4/4, 3/4...)**, sin teclas, aunque se pise la clave o la cifra: arrastrar desde ahí hace el recuadro, que empieza en lo primero que se ve de la partitura. Un clic suelto ahí sigue solo eligiendo la pista, y Alt+arrastrar sigue duplicándola.

## 0.42.5 — 2026-12-09
- **El lazo de selección también empieza en la franja del nombre de la pista** (entre la regla y el pentagrama). Solo el texto del nombre («1 - Piano») sigue siendo para elegir la pista, su menú o arrastrarla; el resto de la franja es papel como cualquier hueco.
- El cursor de escritura (la línea azul) sube ahora hasta esa franja.

## 0.42.4 — 2026-12-09
- **Los temas y las obras (.session) guardan también la disposición de la ventana:**
  - si la paleta está anclada a la izquierda o flotante;
  - si el mezclador se ve, y si el mezclador y la barra de botones están encogidos;
  - el tamaño (zoom) de la barra, el mezclador, la paleta y la partitura, pero solo se aplica si se guardó en el mismo tipo de aparato (ordenador, tableta o móvil): los tamaños de un móvil no valen en un ordenador.
- Un tema la guarda al crearlo («Guardar como...», o al guardar los cambios como tema nuevo) y la aplica al elegirlo con «Usar». Una obra la guarda al guardarla y la aplica al abrirla, con la misma opción que su tema. Los temas y obras de antes, que no la tienen, no cambian nada.

## 0.42.3 — 2026-12-09
- **Tema nuevo «Predeterminado», el de una instalación nueva:** gris azulado, regla dorada, botones con relieve y punto de luz, iconos clásicos sin texto, y pistas con color bien marcadas. Es el primero de la lista de temas de fábrica. Quien ya tenía un tema elegido lo conserva; «Volver al Clásico» sigue llevando a los grises de siempre.

## 0.42.2 — 2026-12-09
- **Instalador de Windows: arreglado el error «No se puede encontrar una parte de la ruta de acceso ... install_info.json»** al instalar justo después de desinstalar. La desinstalación seguía en marcha (por ejemplo, con su pregunta de si borrar también los ajustes aún sin contestar, quizá detrás de otra ventana) y borraba el programa recién instalado. Además, lo que el desinstalador dejaba programado para borrar unos segundos después podía llevarse la instalación nueva. Ahora:
  - el instalador espera a que termine una desinstalación en marcha (y avisa de que contestes a su ventana);
  - anula el borrado que había quedado programado;
  - si aun así el programa desaparece mientras instala, lo vuelve a copiar.

## 0.42.1 — 2026-12-09
- **Temas: «Usar» cierra la ventana.** Sin cambios, se queda con el tema elegido y se cierra al momento (también con doble clic en la lista). Con cambios, primero pide el nombre del tema nuevo y, al guardarlo, se cierra; si cancelas, sigues en el editor.

## 0.42.0 — 2026-12-09
- **Abrir partituras MusicXML** (.musicxml, .xml y el comprimido .mxl), el formato que usan MuseScore, Sibelius, Finale, Dorico y los lectores de partituras. Se abren con Archivo > Abrir (o arrastrando el archivo). Cada parte es una pista (con dos pentagramas, gran pentagrama), con su instrumento MIDI. Entran:
  - notas, acordes y voces, con las ligaduras de unión ya juntas;
  - compás y sus cambios, armadura, tempo y anacrusa;
  - dinámicas, reguladores, pedal y articulaciones (staccato, tenuto, acento, marcato, staccatissimo);
  - la letra y las repeticiones y barras finales.
  Las notas de adorno todavía no entran.
- **Importar una partitura desde una foto, un escaneo o un PDF** (Archivo, solo en el programa de escritorio). La lee Audiveris, un programa libre que hay que instalar aparte; si no está, se explica dónde conseguirlo o se puede buscar a mano. Mientras lee se puede cancelar. Ningún programa lee partituras sin fallos: repasa siempre el resultado.
- **Oír la nota al apuntar** (Opciones, apagado de entrada): al ir a escribir una nota, con el ratón, el puntero o la lupa, suena cada vez que cambia de altura. Al arrastrar notas sonaba ya siempre.
- **Pantalla táctil: el tiempo de dedo quieto para agarrar se puede cambiar** (de 0,15 a 2 segundos; antes, siempre 0,45).
- **Web en iPad sin memoria:** el aviso dice lo que funciona: cerrar el navegador del todo desde el selector de apps, o abrir la aplicación en Safari.

## 0.41.3 — 2026-12-09
- **Ayuda para el dedo, a elegir y apagada de entrada.** En Opciones > «Pantalla táctil: puntero o lupa para el dedo...» se elige:
  - **Sin ayuda:** el dedo actúa donde toca, como antes de la 0.41.1 (arrastrar en un hueco desplaza la partitura; con Mayús de la barra, lazo).
  - **Puntero desplazado del dedo:** forma (solo cruz, un puntito, círculo con cruz, círculo con puntito), color, opacidad, grosor de línea y desplazamiento horizontal y vertical.
  - **Lupa:** enseña aumentado lo que hay bajo el dedo, en un sitio que el dedo no tapa. Se ajustan la forma (redonda, rectángulo redondeado, cuadrada), el tamaño, el aumento y el desplazamiento.
  Abajo de la ventana hay un ejemplo que cambia al momento con cada ajuste.
- **Arreglado: con el puntero ya se puede seleccionar con lazo.** Deja el dedo quieto medio segundo en un hueco y arrástralo. Con la ayuda activada, el dedo llega a la partitura desde el primer momento (antes el puntero tardaba en aparecer). Mantener pulsado ya no abre el menú; para el clic derecho está el botón de la barra. Con dos dedos se sigue desplazando.
- **Temas > Pistas con color: ejemplo al momento.** Cuatro franjas del mezclador y cuatro filas de partitura con colores de pista de muestra, que cambian mientras mueves la saturación, el brillo y el contraste.
- **Web en tableta: el botón del teclado (⌨) de la barra abre y cierra el teclado del sistema.** Antes solo lo abría. Se ve marcado mientras está abierto.
- **Web en iPad: si al arrancar no hay memoria libre, espera y vuelve a probar** durante unos segundos antes de rendirse, y explica qué hacer (cerrar la pestaña y abrir otra: recargar no basta).

## 0.41.2 — 2026-12-09
- **Web en iPad y iPhone: arranque con menos memoria.** Allí se reserva como mucho 512 MB (antes, hasta 1 GB), y si no hay, se prueba con menos, hasta 64 MB. Si aun así falla por memoria, la pantalla de carga lo dice claro: cierra otras pestañas (o el navegador entero) y pulsa Reintentar. Además dice cuánta memoria se pudo reservar, para saber qué pasa.

## 0.41.1 — 2026-12-09
- **Puntero de precisión para tableta y móvil.** Con el dedo, en la partitura aparece un puntero (un círculo con una cruz) por encima del dedo, unido a él por una línea, para ver bien dónde se escribe sin taparlo:
  - Mueves el dedo para apuntar; la nota fantasma sigue al puntero.
  - Al levantar el dedo, se actúa donde está el puntero (poner una nota, seleccionar...). El doble toque también va al puntero.
  - Si dejas el dedo quieto medio segundo, el puntero cambia de color y agarra lo que tiene debajo: al mover el dedo, se arrastra.
  - Desplazar la partitura: con dos dedos.
  - En Opciones > Pantalla táctil: puntero de precisión se elige la distancia (50, 70 o 100 px) o quitarlo, para que el dedo escriba donde toca. Con ratón no cambia nada.

## 0.41.0 — 2026-12-08
- **Usuarios en directo: ver a otros componiendo.** Ver > Usuarios en directo... abre una ventana con:
  - **Tu nombre** para los demás.
  - **Compartir lo que compongo, en directo** (apagado de entrada). Mientras está activado sales en la lista, tu partitura se envía un momento después de cada cambio, y abajo se ve «● Compartiendo en directo». También está en el menú Ver.
  - **Avisarme cuando alguien empiece a compartir:** aparece un aviso arriba a la derecha con un botón «Mirar».
  - **La lista de quién comparte ahora,** con su obra y desde cuándo. «Mirar» (o doble clic) abre su partitura en una ventana de solo lectura que se actualiza sola mientras compone. «Abrir una copia» la abre como obra tuya, sin título, para copiar de ella o seguir desde ahí.
- Lo que se comparte es público mientras está activado; mirar y recibir avisos no publica nada. Va por un servidor público y gratuito de mensajes (MQTT, de HiveMQ), sin cuentas. Si alguien se va sin despedirse (se corta la conexión), desaparece de la lista.

## 0.40.0 — 2026-12-08
- **Biblioteca compartida de MIDIs (en GitHub).** En el menú Archivo hay dos entradas nuevas: «Abrir de la biblioteca compartida...» y «Guardar en la biblioteca compartida...». Las dos abren una ventana parecida a la de abrir y guardar, con tres columnas:
  - **Usuarios:** cada uno tiene su biblioteca. La tuya sale primero; las de los demás son de solo lectura.
  - **Carpetas:** las clasificaciones de ese usuario, también unas dentro de otras, o «(todas)».
  - **Archivos:** con su valoración media en estrellas y cuántas personas han valorado.
- **Abrir** (botón o doble clic) descarga el archivo y lo abre; antes pregunta si guardar lo que tienes. Para mirar y abrir no hace falta cuenta.
- **Guardar** lo hace en la carpeta elegida de tu biblioteca, como MIDI (.mid) o como sesión completa (.session, con letra, marcas, instrumentos y efectos). Si el nombre ya existe, pregunta antes de reemplazarlo. También puedes crear carpetas y eliminar tus archivos.
- **Valorar:** con un archivo de otro usuario elegido, pulsa de 1 a 5 estrellas en «Tu valoración». Pulsar otra vez la misma estrella quita la valoración. La media que se ve es la de todos los usuarios; lo propio no cuenta.
- **Cuenta:** para guardar y valorar hace falta conectar tu cuenta de GitHub con un token (botón «Conectar...», que explica los pasos y abre la página de GitHub ya preparada). El token se guarda solo en ese equipo (en la web, en ese navegador). Tu biblioteca es el repositorio público «msrs-biblioteca» de tu cuenta; se crea solo la primera vez que guardas, y así la encuentran los demás.

## 0.39.8 — 2026-12-08
- **Editor de temas en pestañas.** La ventana es más baja y ordenada. A la izquierda siguen la lista de temas y sus botones; a la derecha, cuatro pestañas:
  - **Colores de las zonas:** tono, saturación, brillo, contraste y enlaces de cada zona, con los iconos de los botones.
  - **Relieve y forma:** con o sin relieve, redondeo, brillo, sombra, volumen, sus tipos y el punto de luz.
  - **Partitura y fondo:** fondo de la ventana, papel, pentagrama, notas, texto e imagen.
  - **Pistas con color:** saturación, brillo y contraste del color de las pistas en el mezclador y en la partitura.
  Debajo de cada pestaña hay una explicación de lo que hay en ella.
- **El relieve es parte del tema.** «Con relieve (3D)» está ahora en la pestaña «Relieve y forma», y se guarda con cada tema, así que puede haber temas con y sin relieve. «Pizarra» viene ya plano. Ver > Aspecto con relieve sigue estando, y cambia el tema actual. Al actualizar, el tema que usabas conserva la opción que tenías puesta.

## 0.39.7 — 2026-12-08
- **Las notas arrastradas pasan a otro pentagrama.** Al arrastrar notas hacia arriba o hacia abajo y salir de su pentagrama, pasan al que hay bajo el ratón: el otro del gran pentagrama o el de otra pista. La altura sale de ese pentagrama y de su clave, así que la nota queda justo donde la sueltas. Antes, la altura se seguía contando desde el pentagrama de origen y la nota acababa mucho más grave o más aguda, con muchas líneas adicionales. Con varias pistas en la selección, todas se desplazan igual. Con Alt (arrastrar una copia), el original se queda en su pista.

## 0.39.6 — 2026-12-08
- **La pista en edición, con su color.** En la partitura, la pista en la que escribes lleva un velo suave, normalmente azul. Si la pista tiene color propio, ahora el velo tiene su tono, el mismo que su franja del mezclador.
- **Temas: nueva sección «Pistas con color».** El tono lo pone cada pista; el tema decide el resto, en dos filas:
  - **Mezclador (su franja):** saturación (0–200 %, 100 % = la del color), brillo y contraste (luces, sombras y bordes de la franja). El modo de fusión y la intensidad siguen en el menú de cada pista.
  - **Partitura (pista en edición):** saturación, brillo y contraste, que aquí es cuánto se marca el velo (0 = como el azul de siempre).
  - Se guarda con el tema, y cuenta como cambio del tema (al usar o cerrar el editor ofrece guardarlo como tema nuevo).

## 0.39.5 — 2026-12-08
- **Editor de temas: los cambios ya no se pierden ni se mezclan con el tema de partida.**
  - **Usar**, si has tocado algún parámetro, abre «Guardar tema» con un nombre nuevo inventado a partir del tema del que partiste («Clásico 2», «Clásico 3»...; de «Bosque 2» sale «Bosque 3»). Puedes cambiar el nombre. Al guardar, ese tema nuevo queda en uso.
  - **Cerrar sin guardar** (la X o Esc), con cambios, avisa: «Se guardará un tema nuevo con el nombre «Clásico 2». ¿Editar?».
    - **Sí:** abre «Guardar tema» para elegir el nombre; al guardar se cierra.
    - **No:** descarta los cambios y vuelve el tema que tenías al abrir el editor.
    - **Seguir editando:** vuelve al editor sin cerrar.
  - Cargar un tema de la lista, «Volver al Clásico» o importar no cuentan como cambios.

## 0.39.4 — 2026-12-08
- **Menú de la pista con clic derecho.** En el mezclador (sobre la franja de la pista, fuera del instrumento y de FX), en el nombre de la pista en la partitura, en el menú de su clave y en el menú del papel. Desde ahí:
  - **Duplicar pista (clonar):** una copia completa justo debajo, con «(2)» en el nombre.
  - **Color de la pista:** doce colores o «Otro color...», y «Sin color».
  - **Color en el mezclador (fusión con el tema):** cómo se mezcla el color de la pista con el del tema en su franja del mezclador, como en los programas de dibujo: normal (mezclar), multiplicar, trama, superponer, luz suave, sumar, restar, diferencia, oscurecer, aclarar, color, tono y luminosidad. También la intensidad, del 15 % al 100 %. Se tiñen el fondo, los mandos y los botones de la franja; el nombre lleva una marca del color puro.
- **En la partitura, el color de la pista se ve como una franja** a la izquierda, desde el nombre hasta el último pentagrama, para asociarla con su franja del mezclador.
- **Alt + rueda sobre el fondo de una franja del mezclador gira el tono del color de la pista** (10° por paso; si no tenía color, empieza con uno). Cada giro seguido se deshace de una vez. La tecla se cambia en Configuración > Atajos.
- El color, el modo de fusión y la intensidad se guardan con la sesión.

## 0.39.3 — 2026-12-08
- **Fuerza de las notas con la rueda.** Mayús + rueda sobre una nota sube o baja su fuerza de 5 en 5, y se ve el valor («fuerza 87 / 127»). Mientras tienes Mayús pulsada, todas las notas se ven más o menos opacas según su fuerza. La fuerza viaja con las notas al copiar y pegar, igual que la articulación y el relleno.
- **Pista nueva desde el papel.** Debajo de la última pista siempre queda un poco de papel. Doble clic ahí abre «Insertar pista nueva».
- **Arrastrar notas a una pista nueva.** Si sueltas notas seleccionadas en el papel de debajo (se ve «Soltar aquí: pista nueva»), se crea una pista nueva por cada pista de origen, con su misma configuración (clave, instrumento, canal, volumen, efectos), y las notas pasan allí sin cambiar de altura.
- **Duplicar una pista arrastrándola.** Pulsa sobre la clave de una pista, mantén el botón y pulsa Alt: la pista entera aparece en azul transparente y sigue al ratón, con una línea que marca dónde va. Al soltar, queda una copia completa ahí, con «(2)» en el nombre.
- **Dinámicas, reguladores, pedal y ligaduras se seleccionan como las notas.** Clic para seleccionar (Ctrl o Mayús para añadir o quitar), también con el lazo. Se ven en azul. Se copian, cortan, pegan y borran junto con las notas, y al arrastrar la selección se mueven con ellas.

## 0.39.2 — 2026-12-08
- **Mandos redondos y pilotos del mezclador con las reglas del tema.** Los mandos (Chor, Revb, Pan) y los pilotos (Mute, Solo, Rec, vúmetros) usan el mismo tipo de volumen, tipo de brillo, punto de luz y sombra que los botones.

## 0.39.1 — 2026-12-08
- **Icono nuevo, con orden.** Una hoja de partitura dibujada con una sola regla: los mismos márgenes y el mismo grosor de línea en todo; título centrado y autor a la derecha; tres pentagramas iguales, con su clave y su barra; y una escala de do mayor que sube de pentagrama en pentagrama y acaba en blanca con doble barra final. Para 16 y 32 px hay una versión simplificada de la misma hoja.
- **Esc cierra la ventana de delante**: Temas, Parámetros de entrada por pasos, paletas, Transcribir, Actualizaciones, notas dudosas, plugins.
- **El editor de temas se abre siempre en el centro y a su tamaño**, aunque la última vez se cerrara en otro sitio.
- **La rueda del ratón cambia los desplegables** al pasar por encima, en todo el programa.
- **Temas, punto de luz:** con ese tipo de brillo hay tamaño, anclaje (arriba, centro o abajo, a la izquierda, en el centro o a la derecha) y desplazamiento horizontal y vertical.
- **Temas:** los botones pulsados o seleccionados (los cian de la paleta) siguen el tipo de volumen elegido, hundidos a su manera. «Dureza del brillo» también cambia la línea de luz: blanda, una franja que se desvanece; dura, una línea fina y nítida.

## 0.39.0 — 2026-12-08
- **Ventanas: con un diálogo delante, lo de detrás queda bloqueado.** Con Temas, Transcribir o Actualizaciones abiertos, no se pueden usar los menús, los botones ni la partitura hasta cerrarlos. Así no pueden cambiar dos cosas a la vez. Con Temas abierto, la paleta sigue a la vista para ver cómo cambia. La ventana de notas de duración dudosa no bloquea, porque se usa junto con la partitura.
- **Web: lo que el navegador no permite se ve en gris y dice por qué.** Por ejemplo: Plugins VST3, Tipos de archivo, el sintetizador GS de Windows, Salir («en el navegador se sale cerrando la pestaña») y Buscar actualizaciones («la versión web es siempre la última»).
- **Web: los teclados MIDI se activan siempre.** Si la primera vez que abriste la web el teclado no estaba conectado o el navegador aún no había dado permiso, quedaba apagado para siempre. Ahora se enciende cada teclado conectado.
- **Claves 8va y 8vb.** Hay claves de sol y de fa 8vb (suenan una octava más grave), además de las 8va. Al importar un MIDI, o al abrir una transcripción, los pasajes muy agudos o muy graves pasan a clave 8va u 8vb, y vuelven a la normal al acabar. Para obras que ya tienes: Música > Claves 8va / 8vb automáticas (se deshace con Ctrl+Z).
- **Transcripción: duraciones de partitura.** Lo que se escribe ya no es solo cuándo se soltó la tecla. En cada mano, un hueco corto antes de la nota siguiente, o con el pedal pisado, se rellena; un pequeño solape sobre la nota siguiente se corta. Un staccato de verdad se queda. En el vals de Chopin desaparecen los silencios sueltos entre acordes (51 en la mano izquierda), y los solapes bajan de 201 a 8.
- **Más rápido al dibujar.** Al repintar solo una franja (la cabeza de reproducción, una nota) se calculan solo los compases que toca, no toda la partitura visible: la mitad de trabajo por fotograma con muchas pistas.
- **Las sombras de los botones ya no salen cortadas en recto.** La sombra cabe siempre en el sitio que tiene el botón; con más «Sombra» en el tema, el botón deja más margen.
- **Temas: tipo de volumen y tipo de brillo.** Volumen: degradado, cojín (abombado), cóncavo o bisel. Brillo: franja arriba, reflejo en diagonal, punto de luz o línea de luz arriba.

## 0.38.10 — 2026-12-08
- **Web: un PDF (o cualquier archivo guardado) podía salir roto.** Con la página ocupada, por ejemplo al hacer un PDF grande, dos pasadas de entrega podían escribir a la vez en el archivo elegido. A veces el que quedaba era una copia a medias, y el visor decía «error al cargar el documento». Ahora el archivo se entrega una sola vez, entero.
- El nombre que se propone para el PDF ya no acaba en «..pdf» cuando el título termina en punto.

## 0.38.9 — 2026-12-08
- **Web: un archivo guardado podía quedarse vacío.** Al guardar, el navegador crea el archivo enseguida y la página lo rellena cuando el programa termina de escribir. Si el nombre elegido no coincidía del todo con el que guardaba el programa (por ejemplo, escrito sin la extensión: «Forest» y el programa guardaba «Forest.json»), el archivo se quedaba vacío. Ahora se reconoce y se rellena. Pasaba al exportar temas y en cualquier otro «Guardar como».
- **Temas: importar un archivo vacío** dice que está vacío y que se vuelva a exportar, en vez de «no es un tema».

## 0.38.8 — 2026-12-07
- **Arrastrar hasta el borde desplaza la partitura, a la velocidad que tú marques.** Al arrastrar notas, un lazo de selección o las tijeras o copiar cerca de un borde de la partitura (izquierda, derecha, arriba o abajo), la vista se desplaza sola. Cuanto más pegado al borde, más rápido; al empezar la franja (48 px), muy despacio, para afinar. Pegado al borde va rápido, y sacando el ratón fuera, más todavía. Lo que arrastras sigue al puntero, y el lazo queda anclado a su compás.

## 0.38.7 — 2026-12-07
- **Actualizaciones más robustas en Windows.** El paquete descargado se comprueba y se desempaqueta directamente desde la memoria. Antes se escribía en el disco y se volvía a abrir, y si un antivirus lo estaba revisando justo entonces parecía vacío: «El paquete no contiene el programa». Si el antivirus bloquea un momento el programa nuevo al desempaquetar, se reintenta.
- Nunca se instalan dos actualizaciones a la vez (varias ventanas del programa abiertas, o la vigilancia y el botón a la vez).
- El registro de actualizaciones dice más cuando algo falla.

## 0.38.6 — 2026-12-07
- **Temas: varios grupos de enlace.** Antes solo había una cadena: todas las zonas enlazadas iban juntas. Ahora cada clic en el eslabón pasa la zona al grupo siguiente (suelta, A, B, C), con su color y su letra. Las zonas del mismo grupo comparten los colores y cambian a la vez; cada grupo va por su lado. Por ejemplo: paletas y menú en A, mezclador y botones en B.
- **Temas: la regla de compases tiene su propio color** (zona «Regla»). También se puede meter en un grupo. En los temas de fábrica sigue blanca.
- Los temas guardados con versiones anteriores se abren igual: sus zonas enlazadas pasan al grupo A.

## 0.38.5 — 2026-12-07
- **Paleta: herramienta Copiar, y botones Deshacer y Rehacer.** Copiar funciona como las tijeras (arrastrar sobre los compases), pero sin quitarlos; lo copiado se pega con el pegamento. Deshacer y rehacer, al alcance de un clic o un toque, sin teclado (útil sobre todo en la web y en el móvil).

## 0.38.4 — 2026-12-06
- **Web: la aplicación ya no se congela mientras transcribe.** El modelo calculaba en el mismo hilo que la página, que se quedaba sin responder hasta 10-15 segundos seguidos: el diálogo de guardar (y menús, clics…) no aparecía hasta que acababa ese trozo. Ahora calcula en un hilo aparte y la aplicación sigue respondiendo con normalidad durante toda la transcripción.
- **Web: la ventana principal se queda siempre debajo.** Al hacer clic en la partitura, la ventana de la transcripción (y cualquier otra que no fuera paleta) quedaba escondida detrás, y en el navegador no hay barra de tareas para recuperarla.

## 0.38.3 — 2026-12-06
- **Transcribir en la web se quedaba esperando para siempre** (en equipos con varios núcleos). El motor del modelo arranca varios hilos, y el navegador no los dejaba cargar desde la carpeta de descargas: se quedaba esperando sin dar error. Ahora el motor se sirve junto a la aplicación y los hilos arrancan. El modelo que ya hubieras descargado sigue valiendo.
- **Ya no se cuelan compases falsos en piezas con tempo fluctuante.** Cuando en un ritardando se contaba un pulso de más, el primer tiempo daba un salto y quedaba un "compás" de un solo pulso, que se rellenaba con dos pulsos inventados (un compás que no existe, y todo desplazado desde ahí). Ahora, antes de inventar pulsos, se prueba a juntar ese trozo con el compás siguiente y se queda lo que deja los pulsos más regulares. En el vals de Chopin (op. 69 n.º 2) desaparece el compás falso del c. 42.

## 0.38.2 — 2026-12-06
- **Temas: un clic en la lista prueba el tema** (se ve en todo el programa al momento). Doble clic o «Usar» se queda con él; si cierras la ventana sin elegirlo, vuelve el que tenías. Si tocas algún control mientras lo pruebas, pasa a ser el elegido.

## 0.38.1 — 2026-12-06
- **La velocidad de la barra de reproducción (el deslizador del «Tempo …») se guarda con la obra.** Antes, al guardar y volver a abrir, el deslizador volvía al 100 % y el tempo que se oía (y que decía la barra) era otro. El tempo escrito de Música > Tempo ya se guardaba; ahora se guardan los dos, también en el guardado automático.

## 0.38.0 — 2026-12-06
- **Manejo con el dedo (móvil y tableta), más natural:**
  - **Arrastrar una nota ya no mueve también la partitura.** La vista solo se desplaza arrastrando en un hueco (con un dedo) o con dos dedos. Con Mayús de la barra, arrastrar en un hueco selecciona con un lazo, como con el ratón.
  - **Mayús, Ctrl y Alt de la barra funcionan a mitad de un arrastre**: tocar Alt con otro dedo mientras arrastras una nota la copia (lo mismo que Alt después del clic con el ratón); Mayús, transponer o media rejilla, etc. Antes los botones no respondían a un segundo dedo, y el modificador solo contaba si se tocaba antes de empezar.
  - Dos dedos solo desplazan: ya no pueden cambiar sin querer la nota que hay debajo (como haría la rueda del ratón).
  - Al levantar el dedo ya no se quedan las ayudas de "pasar por encima" en pantalla.
  - El mezclador tampoco se arrastra como una página: sus deslizadores se mueven con el dedo.
- **En un móvil, la primera vez**: barra de botones y mezclador encogidos (el mezclador, oculto; Ver > Mezclador lo saca), paleta más pequeña y sin la ventana de Parámetros de entrada por pasos (Opciones la vuelve a sacar), para que se vea el pentagrama.

## 0.37.5 — 2026-12-06
- **Web: «No se pudo arrancar… _juce_wasmKey is not a function».** Si se pulsaba una tecla (o la ventana cambiaba de tamaño) mientras la aplicación aún se estaba cargando, la carga se rompía. Ahora lo que llegue antes de que esté lista se ignora.
- **Web: cada versión con sus propios archivos.** Las direcciones de los archivos de la aplicación llevan la versión, para que el navegador no mezcle, tras una actualización, archivos nuevos con otros viejos que tenga guardados.

## 0.37.4 — 2026-12-06
- **El reinicio automático para actualizar ya no interrumpe**: espera a que termine una transcripción (o la descarga del modelo), una exportación de audio, o a que se cierre cualquier diálogo abierto (guardar, abrir, un aviso...), además de la reproducción y la grabación, como antes. Antes, con un diálogo abierto, esperaba como mucho dos minutos, y una transcripción no la tenía en cuenta.

## 0.37.3 — 2026-12-06
- **Acoplar la paleta: ahora se ve dónde quedará.** Mientras arrastras la paleta flotante cerca del margen izquierdo aparece el hueco exacto que ocupará (borde discontinuo azul y «Suelta aquí para acoplar»); al soltar, se acopla. El arrastre se sigue con los propios movimientos del ratón sobre la barra de título (antes dependía de cómo avisara el sistema del botón pulsado, y en algunos equipos no llegaba a acoplarse).

## 0.37.2 — 2026-12-06
- **Acoplar la paleta flotante es más fácil**: basta con arrastrarla cerca del margen izquierdo de la partitura (antes había que dejarla a menos de un dedo del borde). Mientras se arrastra, una franja azul avisa de que al soltar se acopla. También se acopla con doble clic en su barra de título (o en Ver > Paleta flotante).

## 0.37.1 — 2026-12-05
- **Web: el selector de color y «Guardar como…» de la ventana de Temas ya no se quedan detrás de ella.** Pasaba con todo lo que se abría desde una ventana que está siempre encima (temas, paleta flotante, la de un instrumento): ahora los avisos y selectores que abren quedan por encima.
- **Página de descarga:** «Usar en el navegador» es un botón al lado de «Descargar». En Linux, Mac, tabletas y móviles (que aún no tienen instalador) es el botón principal, y las tarjetas de Linux y macOS llevan a la versión del navegador.

## 0.37.0 — 2026-12-05
- **Transcribir grabación de piano, sin Python y también en la web**: el script de Python (Transkun + ajuste a compases) está ahora dentro del programa, en C++.
  - El modelo de Transkun va en ONNX (exportado del oficial por la integración continua) y lo ejecuta ONNX Runtime; en la web, onnxruntime-web. La primera vez se descarga de la página del programa (unos 58 MB; en la web, unos 70), con permiso. El audio no sale de tu equipo.
  - Da las mismas notas que el Transkun original y la misma partitura que el script (lo comprueba la integración continua en Windows con una grabación de prueba). En la web puede cambiar alguna nota suelta por el redondeo.
  - Lee mp3, wav, flac, ogg y aiff, a cualquier frecuencia.
  - Ya no hace falta instalar Python ni librerías: lo de la 0.36 se quita.
- **Web: los MIDI y WAV que se guardaban salían mal** (con los bytes al revés: «No se pudo leer el archivo MIDI» al abrirlos, y lo exportado no servía en otros programas). Arreglado.

## 0.36.0 — 2026-12-05
- **Transcribir una grabación de piano** (Archivo > Transcribir grabación de piano, solo en escritorio): eliges un mp3, wav, flac… de piano solo y, con la tonalidad y el compás (o en automático), se transcribe con Transkun (notas y pedal), se separan las manos, se busca el pulso, se ajusta a compases y se abre la partitura.
  - Hace falta Python 3.9 o más nuevo. Si faltan las librerías (PyTorch y Transkun), el programa ofrece instalarlas una sola vez en una carpeta aparte (unos 300 MB de descarga), sin tocar tu Python.
  - Junto al audio quedan tres MIDI: `_partitura.mid` (tempo fijo, el que se abre), `.mid` (tempo de la grabación) y `_crudo.mid` (sin cuantizar; si lo eliges en el mismo menú, repite el ajuste en segundos, por ejemplo con otro compás).
  - La ventana muestra lo que va haciendo; se puede cancelar.
- Reproducir en bucle y Quitar el bucle ya se pueden asignar a un atajo de teclado.

## 0.35.2 — 2026-12-05
- **Bucle: Ctrl+clic en la regla marca el principio y Alt+clic el final** (antes eran dos Ctrl+clic seguidos). Si el final queda antes del principio, se cambian. Ctrl+arrastrar sigue marcando el bucle entero y Ctrl+doble clic lo quita.
- La franja del bucle en la regla ahora es **azul suave**.

## 0.35.1 — 2026-12-05
- **Transponer arrastrando con Mayús funciona también si Mayús ya estaba pulsada antes del clic**: antes solo valía pulsándola después, y Mayús+clic sobre una nota de un bloque seleccionado la quitaba de la selección en vez de arrastrar. Ahora, con Mayús, arrastrar hacia arriba o abajo transpone el bloque por semitonos (# subiendo, b bajando); Mayús+clic sin arrastrar sigue quitando esa nota de la selección.

## 0.35.0 — 2026-12-05
- **Bucle, como en Nuendo**, aparte de las repeticiones de la partitura:
  - **Ctrl+clic en la regla** marca el principio del bucle; el **siguiente Ctrl+clic**, el final. También **Ctrl+arrastrar** para marcarlo de una vez, y **Ctrl+doble clic** para quitarlo (o Opciones > Quitar el bucle). Se ajusta a los tiempos del compás.
  - La regla queda **coloreada suavemente** entre el principio y el final.
  - Botón **Bucle** en la barra (junto a Reproducir): toca del principio al final del bucle una y otra vez; pulsarlo otra vez (o Espacio) para. Si cambias el bucle mientras suena, vale al momento. Reproducir normal sigue sin bucle.
  - El bucle se guarda con la obra.

## 0.34.2 — 2026-12-05
- **El guardado automático se hace en cuanto cambias algo**: un segundo después del último cambio (si los cambios no paran, al menos cada 10 segundos), en vez de cada 30 segundos. También mientras suena: los sonidos del sintetizador interno (lo que retocas en la ventana del instrumento) se guardan al momento; de los plugins se guarda lo del último guardado con la música parada, para no cortar el sonido.
- **El guardado de emergencia** (cuando el programa se cierra de golpe) lleva también los sonidos del sintetizador interno, aunque falle la parte de los plugins.

## 0.34.1 — 2026-12-05
- **Recuperar tras un cierre de golpe ya no abre una copia vieja**: si habías guardado la obra después del último guardado automático, se recuperaba ese guardado automático, más viejo, y se perdía lo guardado después (se notaba sobre todo en el tempo). Ahora al guardar se borran los guardados automáticos viejos, y al recuperar se abre lo más reciente, sea el guardado automático o tu archivo.
- **El guardado automático no se salta mientras escuchas**: antes, si estaba sonando justo cuando tocaba guardar, se esperaba otro medio minuto (y quien retoca el tempo escuchando una y otra vez se quedaba sin guardar). Ahora guarda en cuanto para. En la versión web, que no puede guardar nada al cerrarse de golpe, guarda cada 8 segundos en vez de cada 30.

## 0.34.0 — 2026-12-05
- **Espacio reproduce también con la ventana del instrumento delante**: las teclas que esa ventana no usa van a la principal (Espacio, F5, etc.), y sus mandos ya no se quedan el foco del teclado (los cuadros de texto sí, para escribir).
- **La ventana del instrumento se queda delante** de la principal (como la paleta): al hacer clic en la partitura ya no se esconde detrás.
- **Los mandos de realismo, en la ventana del sintetizador**: Vibrato y entrada (vibrato, su velocidad y retardo, entrada desde abajo), Filtro (cuánto deja pasar, cuánto se abre al atacar, cuánto tarda en cerrarse, fuerza = brillo) y Ataque y espacio (ruido, su caída, golpe, estéreo).

## 0.33.0 — 2026-12-05
- **Transponer arrastrando**: con Mayús pulsada después del clic, si el arrastre va hacia arriba o hacia abajo (y no a los lados), las notas se transponen por **semitonos** sin moverse en el tiempo: subiendo, las teclas negras se escriben con **#**; bajando, con **b**. Vale para un bloque de notas seleccionadas. La regla dice cuánto («Transponer: +3 semitonos (con #)»). Hacia los lados, Mayús sigue siendo la mitad de resolución.

## 0.32.0 — 2026-12-05
- **Línea guía**: al poner una nota con el lápiz, arrastrar notas o símbolos y al hacer un glissando, una línea vertical fina en la partitura y en la regla marca dónde va a quedar. Si cae **en un tiempo del compás** se ve distinta (continua y más marcada, con un rombo en la regla); entre tiempos, discontinua y suave.
- **Imán a los tiempos**: a pocos píxeles de un tiempo, lo que se coloca o se arrastra va al tiempo aunque la rejilla permita un sitio más fino.
- El botón de encoger el mezclador (a la derecha de su título) no siempre respondía: ahora es un botón de verdad.

## 0.31.0 — 2026-12-05
- **Copiar arrastrando**: pulsando **Alt después del clic**, mientras arrastras notas o símbolos, lo original vuelve en el acto a su sitio y lo que llevas pasa a ser una copia; al soltar el botón, la copia se queda ahí. Soltando Alt antes, vuelve a ser mover. Se deshace de una vez con Ctrl+Z. La regla lo indica («Copiar · Arrastre: …»).
- **Resolución del arrastre, nuevas teclas** (pulsadas después del clic): Mayús = la mitad, Ctrl+Mayús = un cuarto, **Mayús+Alt = tresillo**, **Mayús+Alt+Ctrl = tresillo / 2**.

## 0.30.0 — 2026-12-05
- **Ctrl+rueda con varias notas seleccionadas**: todas pasan a la figura siguiente o anterior a la vez y **se recolocan**: cuatro negras seguidas se vuelven cuatro corcheas seguidas que ocupan medio compás (y al revés). Si alguna no puede (ya es semifusa, por ejemplo), no cambia ninguna.
- **Arrastrar notas y símbolos ya no depende de la figura elegida en la paleta**: la posición va a lo más fino que marca la regla (medio pulso; con zoom, la regla marca más fino y el arrastre también).
- **Más resolución al arrastrar**, con teclas pulsadas *después* del clic: Mayús = la mitad, Ctrl+Mayús = un cuarto, Alt = tresillo, Alt+Mayús = tresillo / 2, Alt+Ctrl+Mayús = tresillo / 4. La regla lo muestra en azul mientras se arrastra («Arrastre: tresillo de corchea»…). Las teclas pulsadas *antes* del clic siguen eligiendo qué hace el arrastre (Alt = glissando, Ctrl/Mayús = selección) y no cambian la resolución.

## 0.29.0 — 2026-12-05
- **Sonidos realistas**: los instrumentos General MIDI suenan con muestras grabadas de instrumentos de verdad (el SoundFont libre **GeneralUser GS** de S. Christian Collins). El instalador los descarga aparte (32 MB, una vez: las actualizaciones no los vuelven a bajar); en la versión web se ofrecen la primera vez y se quedan guardados en el navegador. Se elige en Configuración › Sonidos General MIDI: sonidos realistas, sintetizador interno (ligero) u otro SoundFont. Las pistas nuevas empiezan ya en General MIDI (el piano de verdad).
- **Sintetizador interno mucho más realista** (cuando no se usan las muestras): vibrato que entra poco a poco (cuerdas, vientos, voz), filtro que se cierra tras el ataque y se abre al tocar fuerte (piano, guitarras, metales), ruido de macillo, púa, arco o soplo, golpe inicial, entrada desde abajo de los metales y estéreo. Los 128 instrumentos, revisados con todo eso. Los sonidos guardados antes suenan igual que antes.
- **Pantallas pequeñas**:
  - Botón de **pantalla completa** arriba a la derecha (también F11 y Ver › Pantalla completa; en la web, la pantalla completa del navegador; en iPhone, añadiéndola a la pantalla de inicio).
  - **Barra de botones encogida**: solo los iconos, más baja. Con su botón (arriba a la derecha) o en Ver.
  - **Mezclador encogido**: cada pista con su nombre, M / S / R y el volumen en horizontal. Con el botón a la derecha del título «Mezclador» o en Ver.
  - **Ctrl+rueda sobre la paleta**: más grande o más pequeña (acoplada o flotante), como ya pasaba con la barra y el mezclador.
- Web: el teclado vuelve a funcionar al cerrar un diálogo; botón de pantalla completa en la barra táctil.

## 0.28.0 — 2026-12-05
- **Versión web**: el mismo programa en el navegador, sin instalar nada: https://enderhugin.github.io/MIDIScoreRecordingSession/app/ (ordenador o tableta; Chrome, Edge, Firefox o Safari recientes). Todo funciona igual: partitura, letra, temas, sinte GM y SoundFont, exportar audio y PDF, revisión de notas dudosas… Abrir usa el selector del navegador; guardar descarga el archivo (en Chrome y Edge lo escribe donde elijas); «Imprimir» abre el PDF en otra pestaña. Ajustes, temas y sesión se quedan guardados en el navegador. Teclado MIDI por Web MIDI (Safari no lo tiene) y piano en pantalla.
- **Pantalla táctil** (en la web): mantener pulsado = clic derecho; dos dedos desplazan y pellizcar hace zoom; una barra abajo con Mayús, Ctrl y Alt que se quedan pulsadas (un toque: para el siguiente gesto; dos: fijas), «Rueda» (deslizar el dedo sobre algo es girar la rueda encima: figura, altura, articulación…), «Clic dcho.», deshacer, rehacer, Esc, Supr, Intro, flechas, teclado del sistema y piano.
- Pellizcar en un trackpad también hace zoom en la partitura.
- Los teclados MIDI que se conectan con el programa abierto se activan solos.

## 0.27.0 — 2026-12-03
- **Glissando arrastrando**: Alt+arrastrar desde una nota. Si se suelta sobre la nota siguiente de la pista, el glissando va hasta ella; si se suelta en un sitio vacío (después de la nota y antes de la siguiente), se crea allí una nota nueva (con la figura elegida) y el glissando va hasta ella. Mientras se arrastra se ve la línea y la cabeza nueva; si no se puede (hacia atrás, a la misma altura, otra pista o con notas en medio), la línea sale en rojo y dice por qué. Se deshace con Ctrl+Z.

## 0.26.0 — 2026-12-03
- **Notas sin duración en un MIDI importado** (las que no tienen final o lo tienen antes que el principio, como en los MIDI de Online Sequencer): al abrirlo, el aviso deja elegir:
  - **Revisar una a una**: una ventana con la lista de esas notas. Para cada una ofrece duraciones que salen del propio archivo (como la toca un reproductor, hasta la siguiente nota de su pista, como las otras notas de su acorde) y las figuras habituales. **Se escucha en su contexto**: un compás antes y medio después, con ella más fuerte que lo demás. Teclas: ↑ ↓ nota, 1-9 elegir y escuchar, Espacio escuchar, Intro usar y pasar a la siguiente. La partitura va mostrando la nota.
  - **Corte automático**: todas a la vez, cada una hasta que empieza la siguiente nota de su pista (también desde la ventana de revisión, para las que queden). Se deshace con Ctrl+Z.
  - **Dejarlas así**: quedan seleccionadas, y Edición › Revisar las notas de duración dudosa sirve para más tarde.

## 0.25.0 — 2026-12-03
- **Doble clic en una nota: sus características**, en una ventana: nota (con su nombre y número MIDI), con qué alteración se escribe, dónde empieza (compás:tiempo:tick), duración (por figura o en ticks), fuerza (velocidad) al pulsar y al soltar, cuánto suena, articulaciones (staccato, staccatissimo, tenuto, acento, marcato), glissando y su sílaba de la letra. Si la nota está en una selección de varias, la fuerza, cuánto suena y la articulación se pueden aplicar a todas a la vez. Se deshace con Ctrl+Z.

## 0.24.0 — 2026-12-03
- **Mapa General MIDI propio, para intercambiar** (Configuración › Sonidos General MIDI..., o el botón «Mapa GM ▾» del sintetizador interno):
  - eliges un instrumento en «General MIDI: un instrumento», lo retocas y «Usar este sonido para "41: Violin" en el mapa»: a partir de ahí, todas las pistas GM que tocan ese instrumento suenan así (y «Volver al sonido de fábrica» lo deshace);
  - **exportar el mapa completo** (los 128 instrumentos y la batería, en un .json) e **importar** el de otra persona; «Volver al mapa de fábrica»;
  - el mapa se guarda solo y sigue ahí al volver a abrir el programa.
- **SoundFont (.sf2)**: «Usar un SoundFont (.sf2)...» y las pistas en modo General MIDI (las de los MIDI importados y las que eligen un instrumento GM interno) suenan con él: los 128 instrumentos, los juegos de batería del canal 10, el pitch bend (glissandos), el pedal y los controladores. Lo reproduce TinySoundFont (MIT). Al exportar el mapa se apunta qué SoundFont usa; si el .sf2 va junto al archivo del mapa, al importarlo se carga también.

## 0.23.0 — 2026-12-03
- **Articulaciones** (botón nuevo en la paleta, Música › Articulación, o la rueda): **staccato** (la mitad), **staccatissimo** (un cuarto), **portato** (tres cuartos), **tenuto** (entera), **acento** (más fuerte) y **marcato** (muy fuerte y algo corta). Se dibujan junto a la cabeza, del lado contrario a la plica, y **suenan**.
- **Legato**: ligadura de expresión de la primera a la última nota seleccionada (Mayús+L). Las notas bajo la ligadura suenan enlazadas (se pisan un poco con la siguiente). Clic derecho en la ligadura: alargarla o acortarla hasta la nota siguiente/anterior, o borrarla.
- **Glissando / bend de una nota a otra** (Ctrl+Mayús+G): línea hasta la nota siguiente y, al sonar, la nota se desliza hasta la siguiente con pitch bend (margen de ±24 semitonos, RPN 0). Funciona con el sintetizador interno (que ahora entiende el pitch bend y el RPN 0), con los plugins y con el GS de Windows, y se exporta al MIDI. Como el pitch bend es de todo el canal, en un acorde se desliza todo el acorde.
- **Rueda del ratón sobre una nota** (si está seleccionada, sobre todas las seleccionadas): **Ctrl+Alt** = articulación (pasa por todas), **Alt+Mayús** = fuerza (velocidad ±5), **Ctrl+Alt+Mayús** = cuánto suena (±5 %, de staccato a legato). Como las demás, se pueden cambiar en Opciones › Atajos.
- Las articulaciones salen también al imprimir y en el PDF.

## 0.22.0 — 2026-12-03
- **General MIDI interno, más completo**:
  - los **juegos de batería** del canal 10 ya suenan distintos: Standard, Room (más sala), Power (más pegada), Electronic (sintética), TR-808 (bombo largo y grave, caja con tono, charles finos, su cencerro), Jazz (más suave), Brush (escobillas en la caja), Orchestra (bombo de concierto y timbales afinados) y SFX. Se eligen en los ajustes de la pista (canal 10) o con un cambio de programa del MIDI;
  - en la ventana del sintetizador interno, la lista de sonidos tiene ahora **«General MIDI: un instrumento»**, con los 128 por familias: se elige uno, se retoca y se guarda como sonido propio.

## 0.21.0 — 2026-12-03
- **Arrastrar archivos a la ventana**:
  - una obra (`.session`) o un MIDI (`.mid`, `.midi`, `.kar`): se abre (preguntando antes si hay que guardar lo que había);
  - un tema (`.json`): se añade a los temas y se usa ya;
  - un sonido del sintetizador (`.json`): se añade a los sonidos y lo toma la pista actual;
  - una imagen (`.png`, `.jpg`...): pasa a ser la imagen tras la partitura.
  Mientras se arrastra, la ventana se marca en azul.
- **Tipos de archivo** (Configuración › Tipos de archivo...): qué se abre con doble clic en el programa (obras, obras antiguas, MIDI), con quién se abren ahora, y botón para la página de Windows «Aplicaciones predeterminadas». Si Windows ya los abre con otro programa, pide confirmarlo en esa página (es una protección de Windows: ningún programa puede quitárselo a otro por su cuenta).

## 0.20.0 — 2026-12-03
- **Letra completa de una vez** (Música › Poner letra completa..., Ctrl+Mayús+L, o clic derecho en una sílaba): se escribe o se pega la letra entera y se **separa sola en sílabas** según el idioma (español, catalán e italiano con sus reglas; inglés, alemán, francés, portugués y latín con los patrones de TeX). El botón «Separar sílabas» enseña la separación para corregirla a mano antes de aplicar: `can-ción`, `_` = nota sin sílaba (la anterior se alarga), `de~a` = dos palabras en la misma nota. Se reparte una sílaba por nota desde la nota elegida, sustituyendo la letra que hubiera o metiéndola delante.
- **Todo lo que viene detrás se ajusta solo**:
  - al escribir: `_` o Ctrl+Derecha hace hueco (esta sílaba y las siguientes, una nota adelante), Ctrl+Izquierda las lleva una nota atrás (si cae sobre otra sílaba, van juntas: de‿a), Ctrl+Supr borra esta y trae las siguientes;
  - en la partitura: **arrastrar una sílaba** la lleva a otra nota y las siguientes la acompañan (con Alt o Mayús, solo esa); **clic derecho** en una sílaba: corregir, hueco aquí, atrás, borrar y traer, borrar solo esta, poner letra completa desde aquí, borrar la letra hasta el final;
  - las sílabas que se quedan sin nota debajo (sobran, o se borró su nota) se ven en rojo.
- **Temas**: el estilo de los iconos está ahora justo debajo de «Botones superiores». Si «Botones superiores» y «Paletas» están enlazadas, el color de los iconos vale también para los símbolos de la paleta (y la etiqueta lo dice); si no, solo para los botones de arriba.

## 0.19.0 — 2026-12-03
- **Importar MIDI, sin duraciones inventadas**: se quita el arreglo de la 0.12.4 (que daba a las notas sin duración la del acorde o una corchea). Ahora el archivo se lee exactamente como lo toca un reproductor: cada final cierra la nota de esa tecla que lleva más tiempo sonando, un final sin nota abierta no hace nada, y una nota que no termina suena hasta el final de la pista.
  - Las notas cuyo final venía antes que su principio (o que no tienen final) se avisan al abrir y quedan **seleccionadas**; luego se pueden volver a seleccionar con Edición › Seleccionar notas de duración dudosa. Al darles una duración, dejan de estar marcadas.
  - En «This is Berk» (exportado de Online Sequencer) salen notas muy largas: es lo que dice el archivo; el original de esa web ya perdió esas duraciones.
- Al imprimir un MIDI importado, el título propuesto es el nombre del archivo.

## 0.18.0 — 2026-12-03
- **Imprimir la partitura** (Archivo › Imprimir..., o el botón Imprimir) y **guardarla en PDF** (Archivo › Guardar la partitura en PDF...):
  - título, subtítulo y autor; papel A4, Carta o A3, vertical o apaisado; cuatro tamaños de nota;
  - compases por línea automáticos (según lo apretadas que estén las notas: los pasajes rápidos tienen más sitio) o fijos de 1 a 8;
  - todas las pistas (como partitura general, con los pentagramas de cada sistema unidos), las que no están mudas, o solo la pista actual (para sacar una parte);
  - clave y armadura al empezar cada línea, número de compás, número de página, letra;
  - en negro o con los colores de la partitura del tema.
  - El PDF es **vectorial** (nítido a cualquier tamaño, sin fuentes que incrustar) y lo hace el propio programa. Para imprimir, se abre en el visor de PDF del sistema, desde donde se eligen impresora y copias.

## 0.17.0 — 2026-12-03
- **Letra (lyrics)**: Música › Escribir letra (Ctrl+L) abre una casilla bajo la nota elegida; se escribe una sílaba por nota, Espacio pasa a la siguiente y «-» deja la sílaba con guion (se dibuja un guion entre las dos). Mayús+Espacio vuelve atrás, Intro termina, doble clic en una sílaba la corrige. Se deshace con Ctrl+Z.
  - **Fuente de la letra** (Música › Fuente de la letra...): cualquier fuente instalada, tamaño, negrita y cursiva, con muestra. Se guarda con la obra y sigue al zoom.
  - La letra se guarda en la `.session`, se **exporta al MIDI** (eventos de letra) y se **importa** de los MIDI y de los karaoke `.kar` (aunque vaya en una pista aparte; las sílabas unidas reciben su guion).
- **Temas: colores de la partitura**: pentagrama (y barras), notas y símbolos, y texto (nombres de pista y letra), en la ventana de Temas, junto al papel.

## 0.16.0 — 2026-12-03
- **La paleta se acopla a la izquierda** y deja de tapar la partitura:
  - arrastra la ventana flotante de la paleta hasta el borde izquierdo de la partitura y, al soltarla, se acopla (también al cerrarla con la ×, o desde Opciones › Paleta flotante);
  - acoplada, ocupa una columna fija y la partitura empieza a su derecha;
  - para que vuelva a flotar, arrastra el asa de arriba («Paleta») adonde la quieras, o haz doble clic en ella;
  - si no cabe de alto, los botones se encogen un poco y, si aun así no cabe, pasa a más columnas en vez de cortarse;
  - el programa recuerda si la dejaste acoplada o flotante.
- Arreglado: el botón activo de la paleta (cian) salía blanco con algunos temas.

## 0.15.0 — 2026-12-03
- **Temas: el color va a los fondos, no al contenido.** Antes, el tinte se aplicaba a la zona entera ya dibujada, textos e iconos incluidos, y la letra perdía nitidez. Ahora se tiñen al dibujarlos los fondos (paneles, botones, marcos, mandos, carriles) y los textos, símbolos de la paleta e iconos se dibujan con su color, nítidos. **Sobre un fondo oscuro, el texto pasa a claro** solo; las casillas blancas (nombres de pista, valores) siguen blancas con texto negro.
- **Nuevo control «Contraste»** en cada zona: luces, sombras, bordes y volumen del relieve más (o menos) marcados respecto al fondo. Se guarda con el tema y se enlaza como los demás.
- Nuevo tema de fábrica **«Noche»** (oscuro, con iconos de línea claros).
- La barra de menús se tiñe con su zona y sus menús desplegables también.

## 0.14.0 — 2026-12-03
- **Exportar audio** (Archivo › Exportar audio...): la obra entera, desde el principio, con el sintetizador interno, los plugins, los efectos y el mezclador (las pistas mudas no suenan).
  - **WAV** de 16 bits (calidad CD) o 24 bits, o **MP3** de 128, 192, 256 o 320 kbps;
  - 44100 o 48000 Hz;
  - no hace falta esperar a que suene: se calcula más rápido que el tiempo real, con barra de progreso y botón para cancelar;
  - al final deja sonar las colas (relajación de las notas, reverb) hasta el silencio;
  - **sin recortes**: si los picos pasan del máximo, se baja el volumen lo justo y se dice cuánto (se puede desactivar).
  - Las pistas que suenan por un puerto MIDI (como el sintetizador GS de Windows) no se pueden grabar: la ventana avisa de cuántas son.

## 0.13.0 — 2026-12-03
- **General MIDI completo en el sintetizador interno**: los 128 instrumentos GM tienen su propio sonido (familias de pianos, órganos, guitarras, cuerdas, metales, maderas, sintes, efectos...), y el **canal 10 suena como batería** (bombo, caja, charles, platos, toms, percusión latina), sintetizada aquí mismo. Los cambios de programa del archivo se respetan.
- **Al importar un MIDI, todas las pistas van al mismo sintetizador** (el GM interno), así todas responden con la misma latencia. Si se prefiere el sintetizador GS de Windows: Opciones › «Importar MIDI al puerto GS».
- **Instrumento según el nombre de la pista**: si el archivo no dice qué instrumento es, se deduce del nombre («Flute» → flauta, «Strings» → cuerdas, «Drums» → batería...).
- **Ajustes de pista**:
  - doble clic o Intro en la lista de instrumentos lo elige y cierra la ventana;
  - escribir unas letras busca en la lista (f → flautas);
  - en el canal 10 la lista muestra los **kits de batería** (Standard, Room, Power, Electronic, TR-808, Jazz, Brush, Orchestra, SFX), y suenan;
  - arriba se ve qué está sonando ahora.
- El mezclador muestra el nombre del instrumento GM (o «Batería ...») en vez de «General MIDI».

## 0.12.4 — 2026-12-03
- **Importar MIDI: ya no se alargan notas que no deben.** Algunos archivos traen notas de duración cero escritas al revés (el final antes que el principio, en el mismo instante); antes esas notas duraban hasta la siguiente vez que sonaba la misma tecla, a veces decenas de compases. Ahora se reconocen y toman la duración del acorde con el que suenan (o una corchea). Además, cuando una tecla se repite antes de soltarla, las notas se emparejan en orden y ninguna pasa por encima de la siguiente igual. En «This is Berk» (John Powell), la nota más larga pasa de 49 compases a lo que dice la partitura.

## 0.12.3 — 2026-12-03
- **Zonas enlazadas en los temas**: junto a cada zona (paletas, mezclador, menú, botones superiores) hay un eslabón. Las zonas enlazadas cambian a la vez: mover el tono, la saturación o el brillo de una mueve los de todas las enlazadas. Al enlazar una zona, toma los valores de las que ya estaban enlazadas; al soltarla, se puede ajustar sola. Los temas de fábrica vienen con las cuatro enlazadas, y el enlace se guarda con el tema.

## 0.12.2 — 2026-12-03
- **La ventana de Temas ya no bloquea el programa**: se abre a un lado, las paletas siguen a la vista y cada cambio se ve al momento en todo el programa (se guarda al dejar de mover). En pantallas bajas tiene barra de desplazamiento.
- El contador es de LEDs también sin relieve (sin el resplandor).
- El estilo de iconos «Clásicos (Midisoft)» se llama ahora «Clásicos».

## 0.12.1 — 2026-12-03
- **Más fluido en portátiles**:
  - al reproducir, la partitura ya no se vuelve a pintar entera 30 veces por segundo: solo la franja del cursor y de las notas que suenan;
  - con un tema de color, el mezclador se tiñe franja a franja y el contador queda fuera del tinte (antes, cada cambio del contador o de un vúmetro obligaba a volver a teñir toda la zona);
  - los LEDs de los vúmetros y las cifras del contador (con su resplandor) se dibujan una vez y se reutilizan.

## 0.12.0 — 2026-12-03
- **Sintetizador interno con su propia ventana** (doble clic en el instrumento, en el mezclador):
  - timbre: brillo (armónicos), hueco (sin armónicos pares, tipo clarinete) y coro (una segunda onda desafinada);
  - **FM** de dos operadores: relación, profundidad y cuánto tarda en apagarse;
  - **envolvente ADSR**: ataque, caída, sostenido y relajación, más «según altura» (los agudos caen antes, como en un piano);
  - volumen y sensibilidad a la velocidad; dibujo de la onda y de la envolvente;
  - sonidos de fábrica: piano eléctrico, piano FM, campana FM, órgano, clarinete, flauta, cuerdas, clavecín, marimba y bajo FM;
  - **guardar, eliminar, importar y exportar sonidos** (.json), igual que los temas; también se eligen desde el menú del instrumento;
  - botón «Probar» y «Otros instrumentos...» (plugins y General MIDI).
- **Las obras se guardan como `.session`** (antes `.sesion`, que se siguen abriendo; al guardar una antigua se crea la `.session` al lado). Guardan el **tema** con que se guardaron (con su imagen) y los **sonidos del sintetizador interno** de cada pista. Al abrir una obra se usa su tema (se puede desactivar en Ver).
- **Iconos de la barra superior en los temas**: clásicos, de línea o botones redondos, con su color y con o sin texto debajo.

## 0.11.0 — 2026-12-02
- **Los temas también cambian la forma** (con Ver > Aspecto con relieve): redondeo (de esquinas rectas a muy redondo), intensidad del brillo, dureza del brillo (de difuminado a borde nítido, como charol), sombras y volumen. Cada tema de fábrica tiene la suya (Grafito: recto y brillo duro; Lavanda: muy redondo y suave...), y se guarda, exporta e importa con el tema.
- **Ajustes de la pista: una sola lista de instrumentos**, con el sintetizador interno, los plugins y los 128 instrumentos General MIDI (por el sintetizador GS de Windows u otro puerto MIDI). Elegir uno cambia la salida sola. La salida «Instrumento de la pista (plugin o interno)» se llama ahora «Dentro del programa (sintetizador interno o plugin)».
- **Doble clic en el instrumento** de una pista sin ventana de plugin: abre esos ajustes, con la lista.
- En los ajustes de la pista también se pueden elegir las claves de do.

## 0.10.0 — 2026-12-02
- **Temas** (Ver > Temas):
  - color de cada zona por separado —paletas, mezclador, menú y botones superiores— con **tono, saturación y brillo**; los grises toman el color, y lo que ya tiene color (LEDs, iconos) y el texto se respetan;
  - **fondo de la ventana** y **papel de la partitura**, con selector de color;
  - **imagen tras la partitura**, con opacidad y modo (rellenar, ajustar, mosaico o centrada); se queda quieta al desplazar;
  - temas de fábrica (Clásico, Pizarra, Sepia, Menta, Lavanda, Coral, Grafito) y los tuyos: guardar con nombre, eliminar, **importar y exportar** (.json, con la imagen dentro);
  - los cambios se ven al momento y se guardan solos.

## 0.9.3 — 2026-12-02
- **Contador de LEDs**: cada cifra tiene ya su sitio fijo (3 dígitos para el compás, 2 para el tiempo, 3 para el tick, los que sobran apagados), como en un display de verdad; los números ya no bailan al cambiar.
- **Doble clic en el instrumento** de una pista sin ventana de plugin: en vez del aviso, sale la lista para elegir instrumento (sintetizador interno) o los ajustes de la pista con la lista General MIDI (puerto MIDI, p. ej. Microsoft GS Wavetable).

## 0.9.2 — 2026-12-02
- Las ventanas pequeñas (paleta, parámetros de entrada por pasos, lista MIDI) ya no se quedan con el foco al aparecer: se puede seguir escribiendo en la partitura sin hacer clic.

## 0.9.1 — 2026-12-02
- **Canal MIDI automático**: cada pista tiene su propio instrumento (plugin o sintetizador interno), así que ahora se lo toca por el canal 1, sea cual sea el canal de la pista. Una pista nueva con un plugin nuevo suena sin tocar nada. El canal de la pista se sigue usando donde importa: con un puerto MIDI compartido (varias pistas en el mismo sintetizador) y al exportar el MIDI. El canal 10 (percusión GM) se respeta. Se puede desactivar en Opciones.
- **Mezclador, recuadros del instrumento y de FX**:
  - clic: opciones (abrir la ventana, cambiar de instrumento, canal MIDI, ajustes; en FX, cada efecto con abrir / desactivar / quitar / cambiar);
  - doble clic: abre la ventana del plugin (en FX, las de sus efectos);
  - clic derecho: elegir otro instrumento / añadir un efecto en la primera ranura libre.

## 0.9.0 — 2026-12-02
- **Atajos personalizables**, como en Widget Arena (Opciones > Atajos de teclado y rueda del ratón):
  - todas las funciones por categorías, cada una con uno o varios atajos (clic para cambiar o quitar, + para añadir);
  - buscador, aviso de conflictos (y si una tecla ya la usa otra función, ofrece quitársela) y aviso si tapa una tecla fija;
  - esquemas: guardar con nombre, cargar, eliminar, importar y exportar (.json), y restaurar los de fábrica;
  - los menús muestran tus atajos.
- **La rueda del ratón sobre la partitura ya no actúa sola**: las alteraciones, la clave (8va), la armadura, las cifras del compás, las dinámicas, los reguladores y los cambios de instrumento van con **Alt + rueda**; la figura de la nota y el tipo de clave, con **Ctrl + rueda**. La rueda sola vuelve a desplazar. Todas las combinaciones se pueden cambiar (también a Mayús).
- **Resaltado y etiqueta**: al pulsar Alt (azul) o Ctrl (naranja), lo que hay bajo el ratón y responde a esa combinación se resalta, y una etiqueta dice qué hará la rueda (y qué hace con la otra tecla).
- El nombre de la nota en la barra de estado muestra los dobles sostenidos y bemoles.

## 0.8.0 — 2026-12-02
- **Cambios de compás a mitad de la obra** (3/4, 6/8, 5/8, lo que haga falta), con el botón **Compás** de la paleta o el menú del compás. Las barras, el metrónomo, la regla, el contador y el MIDI exportado los siguen. Al abrir un MIDI con varios compases, se conservan.
- **La rueda del ratón encima de la cabecera** (y de los cambios a mitad):
  - **clave**: con o sin 8va; con **Ctrl**, pasa por sol → do en 3.ª → do en 4.ª → fa;
  - **armadura**: un sostenido más o un bemol más;
  - **cifras del compás**, cada una por separado: la de arriba sube o baja de una en una; la de abajo se dobla o se parte (2, 4, 8, 16…).
- **Doble clic** en la clave, la armadura o el compás abre su menú.
- **Claves de do**: contralto (do en 3.ª) y tenor (do en 4.ª), para la pista o como cambio de clave.
- **Rueda sobre una nota**: ahora elige la alteración exacta, sin cambiar el nombre de la nota: doble bemol, bemol, natural, sostenido y doble sostenido.
- **Ctrl + rueda sobre una nota**: más larga o más corta (de redonda a semifusa), conservando el puntillo.
- La alteración de la primera nota ya no queda tapada por la cabecera.

## 0.7.0 — 2026-12-02
- **Marcas en la paleta.** Hay una tercera columna con submenús, cada uno con sus símbolos, y las marcas se ponen en el cursor:
  - **Clave**: cambio de clave a partir de un compás (sol, fa, sol 8va, fa 8va; en el gran pentagrama, el pentagrama de arriba o el de abajo). Doble clic en la clave del principio para cambiar la clave de la pista.
  - **Dinámicas** ppp … fff: cambian de verdad lo fuerte que suena (también al exportar a MIDI).
  - **Reguladores** < y >: el volumen cambia poco a poco hasta la dinámica siguiente.
  - **Pedal** Ped. / *: pedal de resonancia de verdad (controlador 64). Al abrir un MIDI, el pedal pasa a marcas.
  - **Barras**: doble, final, discontinua y repeticiones |: :| que se repiten de verdad al reproducir.
  - **Instrumento**: cambio de programa en cualquier punto de la pista, con su nombre (General MIDI, por familias). Se ve encima del pentagrama.
- **La rueda del ratón** encima de:
  - una nota: la sube (#) o la baja (b) un semitono;
  - una dinámica: más fuerte o más suave; un regulador: lo cambia entre < y >;
  - un cambio de instrumento: pasa al programa siguiente o al anterior.
- En cualquier marca: doble clic o clic derecho abre su menú, la goma la borra y arrastrándola se mueve.
- **Ctrl + rueda** cambia el tamaño de la zona que hay debajo del ratón (partitura, mezclador o barra superior), cada una por separado, y se recuerda. Ctrl + Mayús + rueda hace zoom solo a lo ancho.

## 0.6.0 — 2026-12-01
- **Buscar plugins ya no cierra el programa.**
  - Cada plugin se prueba en un proceso aparte. Si uno se cuelga o se cierra, se reintenta una vez; si vuelve a fallar, queda desactivado (en rojo) y la búsqueda sigue con el siguiente.
  - La ventana de plugins está en castellano y tiene los botones «Reintentar los que fallaron» y «Ver registro». En el registro sale qué plugin se probó, cuál falló y por qué.
- **El trabajo no se pierde**:
  - Guardado automático cada 30 segundos, aparte de tu archivo.
  - Si el programa se cierra de golpe, guarda las notas en el momento y vuelve a abrirse solo, ofreciendo recuperar.
  - Si se cerró al cargar un plugin, ofrece reintentarlo o abrir sin él. La pista suena entonces con el sintetizador interno, y al guardar ese plugin se conserva.
- **Actualizaciones**:
  - Pide siempre la información fresca, sin copias guardadas (caché) de Windows o de la web.
  - Si instalar sola falla, lo reintenta hasta 3 veces.
  - Nuevo registro (`actualizacion.log`, con «Ver registro» en Actualizaciones), y la ventana muestra la última comprobación.

## 0.5.2 — 2026-12-01
- **Teclas 1 a 5 = herramientas**, en el orden de la paleta: 1 Flecha, 2 Nota, 3 Goma, 4 Tijeras y 5 Pegamento.
  - Las figuras se eligen con el teclado numérico, o con Mayús + número si no tienes teclado numérico (Mayús+4 negra, Mayús+8 corchea…).
  - 8, 6 y 7 siguen eligiendo la figura también solos.
- **Contador con números de LEDs** (siete segmentos, con los segmentos apagados en sombra y resplandor) en el aspecto con relieve.
- **Paleta**:
  - Botones más grandes que ocupan todo el ancho de la ventana, sin el hueco de la derecha.
  - Los símbolos ya no se salen y quedan centrados de verdad.
- El brillo de los botones queda igual en botones anchos y estrechos, y los botones de Actualizaciones van a la medida de su texto.

## 0.5.1 — 2026-12-01
- **Relieve de goma**:
  - Los botones ya no tienen líneas de borde; ahora llevan sombra difuminada, volumen y un brillo suave arriba.
  - Al pulsarlos se hunden.
  - Lo mismo vale para Mute/Solo/Rec (más grandes), los botones de los diálogos y los mandos de los deslizadores.
- Los mandos giratorios son redondos de verdad (antes se veían ovalados) y un poco más grandes.
- Los iconos de la paleta quedan centrados en el botón.

## 0.5.0 — 2026-12-01
- **Aspecto con relieve (3D)**, activado de serie:
  - LEDs con brillo y reflejo, y mandos metálicos con sombra.
  - Botones con degradado y deslizadores con carril hundido.
  - Contador con cristal y dígitos que resplandecen.
  - Barras de título con degradado.
- El aspecto clásico de siempre sigue disponible en *Ver ▸ Aspecto con relieve (3D)*.

## 0.4.1 — 2026-12-01
- **Ctrl+X, Ctrl+C y Ctrl+V cortan, copian y pegan**, como en cualquier programa de Windows.
  - Clave pasa a Ctrl+Mayús+C, Escalar velocidad a Ctrl+Mayús+V y Salir a Alt+F4.
  - Los atajos de Midisoft (Mayús+Supr, Ctrl+Insert, Mayús+Insert) siguen funcionando.
  - Quien prefiera el teclado de Midisoft completo puede desmarcar la opción en *Opciones*.

## 0.4.0 — 2026-12-01
- **Actualizaciones dentro del programa**, como en los programas en Python:
  - Al abrir avisa si hay versión nueva, o la instala sola si lo eliges.
  - La ventana está en *Ayuda ▸ Buscar actualizaciones…* y permite volver a la versión anterior.
  - Comprueba la huella sha256 y guarda copias de las últimas 5 versiones.
  - Al reiniciar se vuelve a abrir lo que tenías, aunque no estuviera guardado.

## 0.3.0 — 2026-12-01
- El programa se llama ahora **MIDI Score Recording Session**. Su página de descarga es https://enderhugin.github.io/MIDIScoreRecordingSession/
- Los proyectos y los ajustes de las versiones con el nombre anterior (ScoreSession, Score Recording Session) se siguen abriendo, y el instalador quita esas versiones.
- **Cursor de reproducción** (el triángulo rojo de la regla), separado del cursor de escritura. Se mueve haciendo clic en la regla o con Rebobinar y Avanzar; clic derecho en Rebobinar lleva al principio.
- **Opciones > Reproducir**: seguir desde donde se detuvo, volver a donde empezó (el rebobinado automático de Midisoft, Ctrl+W) o empezar siempre desde el principio.
- Nueva opción **«Al escribir, llevar el cursor de reproducción a la nota»**, desactivada de serie.
- **Teclas de función de Midisoft**:
  - F2 parar, F3 rebobinar, F4 avanzar, F5 reproducir, F6 grabar, F7 pausa y F8 entrada por pasos.
  - Ctrl+F1 hace un MIDI Reset y Alt+Retroceso deshace.
  - El modo piano pasa a F12, y las figuras se eligen con los números o el teclado numérico.
- **Mezclador**:
  - Haz clic en el instrumento para elegir el plugin (Pianoteq, Philharmonik, Iconica…).
  - Haz clic en **FX** para poner hasta 4 efectos VST3 de inserción por pista, con bypass y su ventana. Se guardan con el proyecto.
  - Todas las columnas tienen ya el mismo fondo.

## 0.2.0 — 2026-12-01
- **Interfaz de Midisoft Recording Session / Studio**: paleta flotante (flecha, nota, goma, tijeras, pegamento; redonda a semifusa; sostenido, bemol, becuadro, puntillo y tresillo), ventana de parámetros de entrada por pasos, menús con los atajos originales y sus diálogos.
- **Ajustes de pista** (doble clic en el nombre): plugin VST3, sintetizador interno o un puerto MIDI con la lista General MIDI (por ejemplo el sintetizador GS de Windows).
- **Pistas**: insertar, borrar, mover, copiar, combinar, cambiar de canal y dividir por altura. **Música**: insertar y borrar compases, clave (con 8va), compás, armadura, tempo, escalar velocidad, transportar y cuantizar.
- **Lista MIDI** editable, mezclador con chorus, reverb, pan, mute, solo y rec, regla de compases, ligaduras y notas que se iluminan al sonar.
- **Grabación** en tiempo real desde un teclado MIDI, con metrónomo y compás de entrada; pausa y velocidad de reproducción en %.
- **Instalador para Windows** y página de descarga propia: se instala con un clic para tu usuario, con accesos directos, entrada en *Aplicaciones instaladas* y desinstalador.
- Icono nuevo (una hoja de partitura) y *Ayuda ▸ Invítame a un café en Ko-fi*.

## 0.1.0 — 2026-12-01
- Primera versión: partitura editable con el teclado del ordenador (letras y modo piano) y el ratón, plugins VST3 por pista, mezclador, teclado MIDI, proyectos `.sesion` e importación y exportación MIDI.
