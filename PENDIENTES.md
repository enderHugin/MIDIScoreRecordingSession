<!-- PENDIENTES.md -->
# Lo que has pedido y en qué está

Esta lista es para que no se pierda nada de lo que dices. La actualizo con cada versión. Si falta algo, o algo que marco como hecho no lo está, dímelo y lo cambio aquí primero.

Estados: **hecho** (y en qué versión) · **a medias** (y qué falta) · **sin comprobar** (está hecho, pero no lo he podido probar donde lo usas) · **pendiente**.

## Abierto

- **Mezclador: «¿estás arreglando lo del lado derecho de las pistas?»** (18/12 19:25, con captura: seguía viéndose cortado). La pieza llenaba la columna entera y, con el panel de detrás, las esquinas y el borde derecho no se veían. **Hecho** (0.74.1): cada pista, una pieza entera como el Master, con aire entre pistas.
- **Rueda con modificadores: lo mismo en todos los símbolos** (18/12 19:34): «Ctrl+rueda sobre un símbolo determina su duración: en notas sí; ¿en silencios también, si cuadra?; sin duda en reguladores». **Hecho en parte** (0.74.1): Ctrl+rueda = duración en reguladores (de pulso en pulso) y en ligaduras de expresión (de nota en nota). **A decidir:** silencios (no son piezas sueltas: alargar uno es correr lo que viene detrás) y la revisión de coherencia propuesta (dinámicas con Mayús como la fuerza de las notas; tipo de clave con Alt en vez de Ctrl).
- **Batería de preguntas sobre percusión, símbolos, interpretación y tempo** (18/12 19:08, «súper importante, quédate con cada detalle»). Cada una por separado:
  1. ¿Tipo de pentagrama para percusión?
  2. ¿Autodetección y aplicación para el canal 10?
  3. ¿Tipo de símbolos de percusión (cabezas de nota)?
  4. ¿Qué símbolos nos faltan de todos los símbolos musicales posibles?
  5. ¿Se puede hacer que los símbolos tengan un efecto verdadero en cómo suena el instrumento?
  6. ¿Existe un modo estandarizado para controlar cómo se interpreta cada instrumento?
  7. Iconica: cada instrumento tiene varias posibilidades (articulaciones) por separado. ¿Se puede controlar Iconica a ese nivel por MIDI?
  8. Las variaciones de tempo a lo largo de una interpretación: ¿es estándar en partitura escribir «negra=~n» a lo largo de ella? («no lo creo»)
  9. ¿Podemos implementar ese nivel de control sobre el sonido final, sobre todo con un VST tipo Iconica?
  **Respuesta enviada; lo que se decida, a implementar.**
- **(Mandado el 16/12 a otro sitio por error; llegó el 18/12 17:28) «Que no se quede atascado al dar a Reproducir: asignar sola una salida, con prioridad a la de menos latencia, si no está la que debería sonar»**. Antes solo se avisaba y se abría la configuración. **Hecho** (0.73.0): se elige sola (ASIO, Windows Audio de baja latencia, Windows Audio, DirectSound...), sin sustituir a la tuya. **Sin comprobar en Windows** (aquí no hay tarjeta de sonido para provocarlo).
- **(Misma petición) «Si el mismo usuario comparte más de una sesión: elegir cuál ver, y un salto automático (activable) a la última en que interactuó»**; precisado el 18/12 18:16: «un solo "ana"; si tiene más de un dispositivo, se listan con su nombre de dispositivo y eliges cuál, o una casilla "elegir automáticamente" que cambie al dispositivo con actividad». Antes salía cada sesión aparte en la lista de En directo, sin más. **Hecho** (0.73.0): «Ana» una vez y debajo sus dispositivos (en la ventana de En directo, en el menú del ojo y arriba en la ventana de mirar), con «Elegir automáticamente» (puesto de serie; elegir un dispositivo a mano lo quita). Probado aquí con un servidor de mensajes local y dos sesiones simuladas de la misma cuenta, y que quien comparte avisa de lo que hace.
- **Mezclador: «el borde curvado (lado derecho) de las pistas queda recortado antes de tiempo»** (18/12 18:31). **Hecho** (0.73.0): cada pista, entera, con sus dos bordes redondeados.
- **Temas: «¿por qué estos botones no obedecen al redondeo?»** (18/12 18:34; sin relieve y Redondeo 0, los botones de las ventanas seguían redondeados). **Hecho** (0.73.0): botones, listas desplegables y «Explorar» siguen el Redondeo, con relieve o sin él.
- **Temas: «¿debería notarse algo al variar "Volumen"?» (con «Bisel»)** (18/12 18:35). Con bisel, el volumen solo cambiaba el hundido al pulsar (y apenas). **Hecho** (0.73.0): ahí se llama «Hundido al pulsar» y se nota más. **Si prefieres que con bisel el Volumen haga otra cosa (p. ej. que marque más o menos el borde), dímelo.**
- **Temas: «el brillo de la pestaña abierta debería continuar bajando por la pestaña seleccionada»** (18/12 18:39). **Hecho** (0.73.0): pestaña elegida y página, una sola pieza con el volumen, el bisel, la textura y el brillo repartidos por toda ella.
- **A la tele sin la página de Chrome: «¿se puede integrar o invisibilizar esa interacción con Chrome?»** (18/12 18:32). **Hecho** (0.74.0): el programa busca los Chromecast y las teles DLNA en la wifi, y habla directamente con el Chromecast (TLS al puerto 8009, receptor genérico gratuito de Google, el MP3 en directo y la posición para el retraso), sin página. Probado aquí con un Chromecast simulado (búsqueda, conexión, receptor, sonido, retraso medido, parar). **Sin comprobar con tu Chromecast de verdad.** En la web no es posible (el navegador no deja abrir esas conexiones): allí sigue Enviar pestaña desde el menú de Chrome (corrijo lo que te dije de un selector sobre el sonido: el de la web no puede mandar nuestro sonido en directo).
- **Venta de .session con comisión** (18/12 18:50): «venta por descarga, llevándome una comisión por las ventas de otros, imposibilitando la reventa si no cumple la normativa de copyright, manejando automáticamente derechos de autor, de forma sencilla». **Propuesta enviada; a la espera de tu decisión** (vía sencilla con afiliados de una plataforma que cobra por ti, o intermediario de verdad con Stripe Connect y lo que obliga).
- **Web en Android: el primer toque en Reproducir no suena (botón hundido sin avanzar; al segundo sí)** (18/12 17:28). **Hecho** (0.73.0): en el móvil el toque solo cuenta para el navegador al soltar el dedo; ahora el sonido se enciende también entonces. No pude reproducirlo aquí (el Chrome de pruebas no aplica esa regla): **comprobar en tu Android**.
- **Barra de progreso al volver a publicar una obra con su sonido grabado (p. ej. por cambiarle el tema); y al hacer clic en otra obra mientras suena una, «no reacciona y no se sabe por qué ni cuánto queda»** (18/12 14:19). **Hecho** (0.72.2): barra al subir (en Publicar y, al guardar una obra de tu nube, en la barra de estado); clic en otra obra mientras suena una = suena esa, con la barra diciendo de cuál es y cómo va; y no se cargan los instrumentos que cubre su grabación (un Pianoteq tardaba segundos). Probado aquí con subida y bajada lentas. **Sin comprobar en Windows y en la web contra GitHub de verdad.**
- **Al abrir el enlace de una obra, a veces se queda el tema de la sincronización en vez del suyo** (18/12 14:00). **Hecho** (0.72.1): reproducido aquí (la obra llega, a los 3 s llega tu tema de otro dispositivo y se le pone encima) y comprobado que ya no pasa: tu tema se guarda como el tuyo, pero la obra abierta sigue con el suyo. Igual con la disposición (barra, mezclador, tamaños).
- **Escuchar desde Explorar: que no tarde tanto (bajar en segundo plano al hacer clic, o a trozos), el tema primero, una barra de progreso, y que no se vea de fondo una partitura que no es la que suena** (18/12 01:17). **Hecho** (0.72.0): precarga al elegirla, suena a trozos mientras llega (espera lo justo si va lenta), barra de progreso, tema al principio del .session (y en las de antes se pide el final aparte), y mientras suena se ve su partitura con su tema; al parar vuelve la tuya. Probado aquí con descarga lenta y cortes, midiendo lo que sale por el audio. **Sin comprobar en Windows y en la web contra GitHub de verdad.** Para que las tuyas tengan el tema al principio, vuelve a publicarlas con la 0.72.
- **A la tele: «no funciona; el icono de emitir no se ve en la página; ¿no se puede sin esa página de Chrome?»** (18/12 02:11); «es un Chromecast de los primeros; lo de cam-ui funciona bien» (15:28). Mirado en tu Chrome: Chrome sí encuentra el Chromecast, pero el icono se quedaba escondido (el script de Google lo esconde mientras busca y no lo volvía a enseñar). **Hecho** (0.72.3): la página lo vuelve a enseñar, y tiene además un botón «Elegir la tele». **Sin comprobar en tu tele.** (Sigue con la página de Chrome, como en cam-ui.)
- **Escuchar desde Explorar: suena con los instrumentos del equipo y, a la vez, la obra abierta** (18/12 00:16). **Hecho** (0.71.2): suena su sonido grabado y la obra abierta calla (notas y grabación); medido en la salida de audio. En tu biblioteca, «Vals del adios» y «Vals del adios II» no llevan sonido grabado (se publicaron sin él): esas suenan con los instrumentos, y ahora lo dice. Lo llevan «III», las dos de Berk y la de Claudio A.
- **¿La llave va en la misma URL?** (18/12 00:16). Respondido: sí, detrás de «#».
- **La web no arranca: «WebAssembly.Table.get(): Argument 0 must be convertible to a valid number»** (17/12 21:42, captura). Causa, vista en la copia guardada de tu Chrome: la página de la 0.63.0 con el programa de la 0.71.0 bajo su nombre (una descarga de entonces a medias, completada hoy con lo que había en la web). **Hecho** (0.71.1): huella de cada archivo y clave por compilación; si no coincide, se baja todo otra vez solo; «Reintentar» borra la copia. Probado aquí con tu caso reproducido (página vieja + programa nuevo) y con un .wasm estropeado.
- **Privacidad sin Cloudflare y sin cambiar el enlace** (17/12 21:42: «¿el enlace es a un archivo y no a un sistema que controle la descarga? ¿no se puede sin renovar enlaces y sin CF?»). Respondido (17/12 ~22:15): sí se puede, con dos llaves (la del enlace y la tuya). **Pendiente de que digas si lo hago así.**
- **Cómo publicar las .session que te mandé sin estropearlas** (17/12 21:42). Respondido: con la 0.70.2 o posterior, Archivo › Nube / Social › «Publicar esta obra...» con «Con su sonido grabado».
- **Sonido (e imagen) a la tele: AllShare/DLNA, Chromecast, AirPlay** (17/12 15:57, «usar el altavoz de la tele»; 19:00 «Chromecast, como en cam-ui, sin pagar 5 €»). **Hecho el sonido** (0.70.0): MP3 en directo servido por el programa; Chromecast con el receptor genérico de Google (página en Chrome/Edge por localhost, como cam-ui) y DLNA; el PC se calla; el cursor se retrasa lo medido. **Sin comprobar** con una tele de verdad (aquí no hay Chromecast ni DLNA; probado el servidor y el MP3 con un La 440). **Pendiente:** la imagen (H.264 con Media Foundation de Windows, sin ffmpeg, en HLS como cam-ui); AirPlay (solo sonido) después.
- **Metrónomo: dónde se enciende y dónde se configura** (17/12 20:58). Se encendía en Opciones › Reproducción › Metrónomo (Ctrl+M) y no tenía ajustes. **Hecho** (0.71.0): ventana con cuándo, sonido, volumen, acento y compás de entrada.
- **Paleta: figuras solo con la nota, como el original** (aceptado si Studio 4 también lo hacía: lo hace; 20:58 «no contestaste»: se quedó en el tintero). **Hecho** (0.71.0), con opción para tenerlas siempre.
- **Tresillos: cómo se escriben en Recording Session 1.x y Studio 4, y si se parece a lo nuestro** (17/12 21:09). **Parado: falta leer la ayuda original.** Encontrada la ayuda de Recording Session (session.hlp, 324 páginas, en un CD de Gravis Ultrasound de 1994, en discmaster.textfiles.com, convertida a PDF), pero el sitio no deja leerla de forma automática y el modo automático bloqueó abrirla en tu Chrome. **Lo decides tú:** que la abra en tu Chrome, o pásame el PDF o el .hlp (y el de Studio 4, si lo tienes). Lo nuestro: «3» en la paleta o T, se queda puesto; cada nota nueva dura 2/3 de su figura y la rejilla va a 2/3; con notas elegidas las convierte; se dibuja un «3» en cada nota (sin corchete de grupo).
- **Privacidad de lo publicado (diseño, para decidir):** ver el mensaje del 17/12 ~21:40.
- **Publicar las .session con grabación de fuera (Berk con el MP3 de MuseScore, el vals con el original)** (17/12 20:36: «el PC local querrá interferir... descartándolo o creando el suyo»). **Hecho** (0.70.2): una grabación de fuera no se vuelve a grabar ni se invalida por instrumentos, mezcla o notas; se publica con Archivo › Nube / Social › «Publicar esta obra...».
- **Privacidad de lo publicado: Pública / Solo con el enlace / Solo yo** (17/12 20:36), en el servidor y con el mismo enlace siempre (lo que haya ahora decide qué puede hacer quien lo tiene). 20:41: mejor que salga en Explorar «con restricciones», y más adelante preescucha y compra. **Pendiente: diseño, para enseñártelo antes de hacerlo.**
- **Contador de LEDs alineado con los botones; quitar el título «Partitura»** (17/12 20:18). **Hecho** (0.70.1).
- **Entrada MIDI que no funciona y no se ve** (17/12 17:06, Dispositivos: «MidiPort» casi invisible). **Hecho** (0.69.0): listas legibles, pilotos In/Out en la barra y monitor de lo que llega en Dispositivos, con «Abrir otra vez». En tu captura «MidiPort» salía **apagada** (JUCE la pinta más tenue cuando no está abierta): la causa más probable es que la tenga otro programa (la web en Chrome también abre las entradas MIDI). **Sin comprobar** en Windows con tu MidiPort.
- **Lista del 17/12 16:30:**
  - **Tamaño por defecto de mezclador, botonera y paleta, con las proporciones de los originales.** **Hecho** (0.68.0, corregido en 0.70.0 tras «a 100 % tiene que parecerse, sin escalar»): todo a 100 % y la barra más estrecha (botón 42 en vez de 48): paleta 0,9 y mezclador 1,8 veces un botón de la barra.
  - **Contador de LEDs: las etiquetas de abajo ocupan mucho y dejan el panel medio vacío.** **Hecho** (0.68.0): etiquetas fuera, debajo y pequeñas; cifras a todo el panel.
  - **¿Están las paletas como en Recording Session 1.x / Studio 4?** Revisado con capturas de los dos (19:03: «mira también Studio 4»). RS 1.x: flecha, nota, goma, tijeras, pegamento. Studio 4: flecha, nota, tijeras, pegamento y una curva (para dibujar controladores); sin goma. En los dos, la columna de figuras (y sostenido, bemol, becuadro, puntillo; Studio 4 hasta la semifusa) sale al lado al elegir la nota. Lo nuestro: el mismo orden; «goma» (de RS), «copiar», deshacer/rehacer y la tercera columna son añadidos; nos falta la curva de Studio 4. El editor de teclas de Studio 4 llevaba su propia fila de herramientas (flecha, tijeras, pegamento y figuras) y una lista de eventos MIDI debajo: referencia para el piano roll. Figuras solo con la nota: **hecho** (0.71.0). **Sin decidir**: añadir la curva de controladores.
  - **¿Hemos trabajado ya en el piano roll?** No: sigue **pendiente** (abajo, «Editor de teclas al estilo Nuendo»).
- **Lista del 17/12 15:52** (con el vals sonando en tema oscuro):
  - ¿La transcripción audio→partitura respeta las variaciones de tempo? Respondido (0.67.0): sí, con el tempo pulso a pulso desde 0.65; en rit. muy marcados puede ganar o perder un pulso; para una obra cuya partitura ya está bien, lo exacto es Música › Tempo de una grabación.
  - ¿Cómo se ven en la partitura? **Hecho** (0.67.0): rit., poco/molto rit., accel., a tempo, calderones y «♩ ≈ N» de cada sección, leídos del tempo tocado (en cursiva y más suaves que lo escrito). Ver › «Indicaciones del tempo tocado» los quita.
  - **Mano derecha sin vúmetro abajo.** **Hecho** (0.67.0): la pista elegida, sonando lo grabado, se quedaba apagada.
  - **Color de la nota que suena (siempre rojo), editable en el tema.** **Hecho** (0.67.0): Temas › Partitura y fondo › «Al sonar»: nota que suena y línea de reproducción.
  - **Degradado que deja ver la textura (no solo blanco) y zoom de cada textura.** **Hecho** (0.67.0): en las piezas (Relieve y forma) y en el papel (Partitura y fondo). **Sin comprobar** en Windows (dibujo por la tarjeta).
  - **Los cambios en el tema no habilitan «Actualizar».** **Hecho** (0.67.0): al abrir Temas no quedaba elegido el tema en uso, y «Actualizar» solo se encendía con uno elegido en la lista.

- **Cambios de tempo** (17/12 12:56: Berk no sonaba bien). **Hecho** (0.65.0): mapa de tempo completo.
- **Rubato de una grabación sobre una partitura** (el vals «robótico»). **Hecho** (0.65.0): Música › Tempo de una grabación. **Pendiente**: rehacer su sonido grabado con Pianoteq (volver a publicarlo desde el PC).
- **Registro oculto, en Acerca de con Ctrl+Alt+Win+Mayús+F12** (17/12 12:58). **Hecho** (0.65.0). El atajo de las actualizaciones «no parece funcionar bien»: **sin comprobar** en Windows (ahora vale con o sin Win; también desde Acerca de).
- **Una grabación como su sonido** (17/12 13:35, MuseScore: MIDI + MP3 de «This is Berk»): el MP3 dentro del .session, sincronizado con la partitura. **Hecho** (0.66.0). Entregados: «This is Berk - How to Train Your Dragon.session» (MusicXML de MuseScore + su MP3, empieza a 0,06 s; falta el tema) y «Vals del adios - con la grabacion original.session» (tu partitura corregida + el MP3 original con su rubato). **Sin comprobar**: cómo suena de verdad (aquí no hay altavoces).

- **Enlace y «Recuperar el trabajo»** (17/12 12:05): al abrir un enlace saltaba recuperar/descartar. **Hecho** (0.64.0): la pestaña del enlace es una sesión aparte, sin recuperar ni guardar nada en el navegador.
- **En directo: desde qué aparato emite** (17/12 12:08). **Hecho** (0.64.0).
- **Abrir mis obras y Explorar, en una sola** (17/12 12:17). **Hecho** (0.64.0): «Explorar obras publicadas», con lo tuyo primero y sus botones solo en lo tuyo.
- **Pestañas a la vez en la web** (visto al arreglar lo del enlace): dos pestañas normales del programa comparten el almacén del navegador y cada una lo guarda con lo suyo cada 4 s; la que lleva más tiempo abierta podría borrar lo que guardó la otra (guardados automáticos, temas). **Pendiente** de decidir (avisar de que ya hay otra pestaña, o que solo una guarde).

- **Tema por defecto** (17/12 01:31): elegir un tema que se pone al abrir sin una sesión (al importar un .mid o al empezar de cero). **Hecho** (0.63.0): clic derecho en la lista de Temas o Ver › Aspecto.
- **Editor de teclas (piano roll) al estilo Nuendo.** **Pendiente.**
- **Correo/mensaje a Raymond Bily (Midisoft)**: ofrecí reescribirlo como mensaje corto para LinkedIn. **Pendiente** de que me digas.
- **Sonido grabado de la obra** (17/12, «YouTube con partitura»): al publicar (o guardar con «Guardar con su sonido grabado»), la obra se graba con tus instrumentos y efectos (MP3 dentro del .session) y en cualquier equipo suena así, nota a nota con la partitura, con el Play de siempre; modo escucha con candado; añadir pistas suena encima; cambiar lo grabado pasa a tus sonidos (deshacer lo devuelve). **Hecho** (0.63.0). **Sin comprobar**: con Pianoteq de verdad en Windows y en el iPad. Para que el enlace del Vals suene con tu Pianoteq, hay que volver a publicarlo con la 0.63.0.
- **Enlace para escuchar una obra** (17/12): «Copiar enlace» al publicar y en Explorar. **Hecho** (0.62.0); en la web no abría (0.62.1, arreglado: cabeceras que el navegador bloqueaba). Sin ventanita «Escuchar»: se escucha con el Play normal (0.63.0).
- **Texturas con juntas verticales** (17/12). **Hecho** (0.62.0), con una prueba que lo comprueba en todas.
- Efectos en el master y hasta 8 por pista (0.61.0); Alt + rueda en lo blanco = desplazarse (0.61.0).
- Mezclador: selección con el color en el nombre del instrumento (0.60.2); fuera la franja del fondo (0.60.1). Pestañas sin doble oscurecido (0.60.1). Ojo del directo siempre, con su menú (0.60.1, 0.60.3). **Sin comprobar** en Windows.

- **El programa entero se congela con HALion Sonic abierto** («No responde», 15/12 16:28). **Pendiente.** No sé todavía qué lo dispara: me falta saber qué hacías justo antes (abrir el instrumento, tocar, reproducir, escuchar algo en Social...) y si se recupera solo esperando.
- **La ventana se queda pegada al ratón** al moverla en Windows (vídeo de las 13:46). **Sin comprobar** (0.57.4): ya no se recolocan las ventanas mientras hay un botón pulsado. Dime si te vuelve a pasar.
- **Mayús + rueda no cambiaba la fuerza (velocidad)** en Windows. **Sin comprobar** (0.57.4): aquí cambia, y ahora además lo dice en la barra de estado y suena la nota. Si en Windows sigue sin cambiar, el problema es otro.
- **Directo como pantalla compartida (WebRTC)** (16/12). **Hecho** emitir y mirar desde el programa y desde la web (0.58.0, 0.60.0). Probado aquí: programa→programa, programa→web y web→web (Linux). **Sin comprobar**: el sonido de verdad (aquí no hay tarjeta de sonido), emitir desde el iPad, y la captura por ventanas en Windows (0.58.1). Falta: en Linux/Mac las ventanas flotantes (paleta) no salen al emitir desde el programa.
- **La valoración no funciona** (15:48). **Sin comprobar** (0.57.6): aquí sí funciona; he arreglado lo que podía fallar con GitHub de verdad. Si sigue fallando, dime qué hace: si las estrellas no se encienden (grises), si se encienden y vuelven, o qué mensaje sale abajo.
- **«Se nos quedan cosas en el tintero»** (15:44). **Pendiente**: no sé a qué te referías.
- **Signo de Nube / Social en todo lo que es con los demás.** Hecho en Temas › Explorar, el elegidor de instrumentos, el submenú de Archivo y «Mirar» (0.60.0). El aviso «EN DIRECTO» se queda rojo a propósito (es un aviso de «en el aire»); dime si lo quieres también con el signo.
- El directo anterior (sincronizar la obra y la reproducción) se abandona (16/12): su fallo de «disco rayado» ya no aplica.
- **Frecuencia de muestreo de entrada y salida.** Hecho que no dé error (0.53.4: la entrada para grabar va aparte, a su propia frecuencia). La de salida se cambia en Configuración › Dispositivos de audio y MIDI..., en «Sample rate», si el aparato lo permite. Con «Windows Audio» la fija Windows (Configuración de sonido › el dispositivo › Formato); en «Exclusive Mode» o con ASIO se elige ahí mismo. Lo explica una nota en esa ventana.

- **En el iPad, «A otro dispositivo (QR)» no abría nada y el token no se podía pegar** (16:54). **Sin comprobar** (0.57.8): hay botón «Pegar»; y el QR, si en ese aparato no hay cuenta, explica que se abre en el aparato ya conectado. No lo puedo probar en un iPad.

## Hecho

- Nube / Social como submenú de Archivo con cada cosa en su entrada; la ventana queda solo para el directo y bloquea la principal (0.59.3, 0.59.4). Nubecita en «Guardar» cuando la obra está en tu nube (0.59.3).
- Pestañas: la elegida baja y se une a su página; botones y pestañas de las ventanas con el color de «Ventanas» (0.59.2).
- Texturas: maderas de instrumento, papeles de partitura, granos y metales, por familias (0.59.3, 0.59.4).
- Borrador del correo a Midisoft (16/12): falta que lo revises y encontrar a quién mandarlo.

- Abrir/Guardar tras «Cambios sin guardar» sin diálogo (Windows) (0.59.1). **Sin comprobar** en Windows (en Linux salía bien; la causa probable: el diálogo se abría desde dentro de la pregunta y se cerraba con ella).
- Nube / Social; Guardar actualiza tu obra en la nube; copia tuya si es de otro (0.59.0). **Sin comprobar** con GitHub de verdad.
- Mezclador estilo Nuendo: Ctrl/Alt+clic en Mute/Solo/Rec, varias pistas elegidas (Ctrl/Mayús+clic), mandos conjuntos, Alt+Mayús = Q-Link a todas, Ctrl+A de las elegidas, doble clic en el fondo = verla en la partitura (0.59.0). **Sin comprobar** con varias pistas.
- Doble clic en espacio vacío de una pista = todos sus eventos (0.59.0).
- Elegidor de instrumentos: flechas y búsqueda tecleando nombre o número (0.59.0).
- Ocho texturas más (0.59.0). Pestaña abierta destacada (entera, negrita, borde, sin raya) (0.59.0).
- Registro (registro.log) y vigilante de bloqueos (0.58.2). Aviso sin salida de audio (0.58.2).

- Ventanas de plugins (HALion, VST) encima de la ventana que las abre (0.57.10). **Sin comprobar** en Windows. Puede que fuera también la causa de la «congelación» con HALion (una ventana que bloquea, escondida detrás): si vuelve a pasar, dímelo.
- Pestañas sin oscurecer: la elegida unida a su contenido, las demás con raya (0.57.10).

- Web: carga desde la copia guardada (al momento tras la primera vez), versión nueva en segundo plano con aviso, barra de la primera descarga con MB (0.57.9). Lo que no se puede: abrir una parte antes que el resto (la aplicación es una sola pieza).

- Los temas eliminados ya no vuelven: lo borrado se sincroniza entre aparatos (0.57.8). (Los .session solo guardan el tema en uso, no todos.)
- Tus temas compartidos aparecen en «Tuyos» en todos tus aparatos (0.57.8).
- Pestañas: la actual, del color de un botón; las demás, más oscuras (0.57.8; en la 0.57.4 lo había entendido al revés).

- Notas largas: se cogen por cualquier parte de lo que duran; franja y cabeza encima bajo el ratón (0.57.5, 0.57.6).
- Escuchar en Social ya no suena a la vez con tu obra (0.57.6).
- Contador LED: tono e invertido, en el tema (0.57.7).
- Ventana Social con tu nombre editable, cuenta, obras, ajustes y directo (0.57.4).
- Editor de temas: «Actualizar» solo con cambios; renombrar = seleccionar y luego clic; «Resetear» distinto; textura de partitura con «Invertida» e «Imagen...» (0.57.4).
- Color propio para las ventanas en el tema («Ventanas») (0.57.4).
- En directo: se reconecta solo si quien compone se desconecta; oyes la obra entera y la zona que se repite (0.57.3).
- Tus otros aparatos en la lista de directo, sin duplicados (0.57.2).
- Lista de temas por grupos (Tuyos en negrita, De otros en cursiva con avatar y nombre, De fábrica), plegables y recordados (0.57.1).
- Social: nombre y signo; versiones con aviso, vista previa y «Actualizar / Quedarme con la mía»; limbo «Sin dueño» que se limpia solo, con «Recuperarlo» para el autor; renombrar con clic; tamaño de cada zona guardado en el tema y Ctrl+rueda avisando del %; «Resetear» = plano clásico; botones Actualizar, Guardar como, Importar, Exportar y Explorar (0.57.0).
- Casilla «Compartir» en cada tema tuyo, con confirmación (0.56.0).
- Ajustes iguales en todos tus aparatos (0.55.0).
- Llevar la cuenta a otro aparato con un QR (0.54.0).
- Ventanas centradas en Windows y entrada de grabación aparte (0.53.4).
