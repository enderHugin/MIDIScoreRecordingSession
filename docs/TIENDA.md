<!-- TIENDA.md -->
# La versión de la tienda (Microsoft Store)

Desde la 0.99.17 cada versión de MIDI Score Recording Session sale también como **paquete de la Microsoft Store**
(MSIX), instalado y probado en un Windows antes de darla por terminada. No hay dos programas ni dos ramas: es **el
mismo programa**, que al arrancar sabe si Windows lo ha abierto desde un paquete de tienda y, si es así, se comporta
como pide la tienda.

Desde aquí no se envía nada a la tienda: aquí se deja el paquete hecho y probado.

## Qué cambia cuando el programa viene de la tienda

| Fuera de la tienda | Dentro de la tienda |
|---|---|
| Se actualiza solo desde la página del programa | **No se actualiza solo:** las versiones nuevas las reparte la tienda. Ayuda › Buscar actualizaciones… lo dice y no hace nada más |
| Los sonidos realistas (GeneralUser GS) se descargan al instalar | **Van dentro del paquete** |
| La transcripción de piano descarga su modelo y ONNX Runtime la primera vez | **Va dentro del paquete** y no se descarga nada. ONNX Runtime es un programa, y la tienda no deja descargar programas |
| Los tipos de archivo (.session; .mid, .midi, .kar y .rmi en «Abrir con») se apuntan en el registro de Windows | **Los declara el paquete.** El programa no toca el registro. En Configuración › Este equipo solo queda el botón que abre la página de Windows |
| El juego de iconos cambia la ventana, los accesos directos y los archivos | Cambia la ventana; el icono del menú Inicio y el de los archivos los pone el paquete |
| Carpeta del programa: la del instalador | **En la carpeta del programa no se escribe nada.** Los datos van en la carpeta del usuario, como siempre |

Lo demás es igual: partitura, piano roll, plugins VST3, sonidos propios, biblioteca, compartir, temas.

**Dónde quedan los datos.** Las obras están donde el usuario las guarda y nadie las toca. Los ajustes, los temas y
los sonidos propios están, como siempre, en la carpeta de datos del programa; pero a un programa de la tienda
Windows le da para eso una carpeta privada (`%LOCALAPPDATA%\Packages\<paquete>\LocalCache\Roaming\MIDIScoreRecordingSession`),
y **la borra al desinstalarlo**. Comprobado en la prueba. Decidido el 1/1/2027: se deja así; los temas y los sonidos
propios no se guardan en otro sitio para que sobrevivan a una desinstalación.

Lo que sigue descargando el programa dentro de la tienda es solo **contenido** (obras, sonidos, temas de la
biblioteca), nunca programas.

## Cómo sabe el programa dónde está

`src/util/Store.cpp`: Windows da una «identidad de paquete» a lo que arranca desde un MSIX
(`GetCurrentPackageFullName`), y además el paquete lleva un archivo `store.txt` junto al programa (la misma marca que
usan los demás programas de enderHugin). Con cualquiera de las dos cosas, `ss::store::packaged()` dice que sí. Para
probar ese comportamiento sin paquete, en cualquier sistema: variable de entorno `MSRS_TIENDA=1`.

Lo usan: `src/update/Updater.cpp` (actualizador apagado), `src/ui/PianoTranscriber.cpp` (modelo del paquete),
`src/ui/FileAssociations.cpp` e `src/ui/IconSets.cpp` (sin registro de Windows).

**Regla para los cambios nuevos:** nada de escribir junto al ejecutable, nada de descargar o instalar programas y nada
de apuntar en el registro de Windows sin mirar antes `store::packaged()`. La prueba de abajo lo comprueba en cada versión.

## Cómo se hace el paquete

1. `tools/store/hacer_msix.py` arma la carpeta: el programa, `sonidos/`, `transkun/`, los iconos en las medidas de
   Windows (salen de `resources/icon.png`), las licencias y el manifiesto.
2. El manifiesto sale de la plantilla `tools/store/AppxManifest.xml`. Nombre, editor, autor y título están en
   `tools/store/identidad.json`; la versión, en `VERSION`.
3. En Windows, `makepri` y `makeappx` (vienen con Windows) hacen `MIDIScoreRecordingSession.msix`.

Lo hace solo el trabajo «tienda» de `.github/workflows/pages.yml` en cada versión. El paquete queda guardado en
GitHub como resultado de esa compilación (`MIDIScoreRecordingSession-msix`); no se publica en la página.

## Cómo se prueba

`tools/store/probar.ps1`, en un Windows de GitHub, con el paquete firmado con un certificado de prueba:

1. Se instala.
2. **Autoprueba** del programa ya instalado (`--probar-tienda`): sabe que viene de la tienda, no se actualiza solo,
   no apunta en el registro, guarda los datos en la carpeta del usuario y lleva dentro los sonidos y la transcripción.
3. Se abre como lo abre el usuario y sigue abierto.
4. Una obra `.session` se abre con doble clic.
5. La búsqueda de plugins funciona (un plugin que se cierra no tumba el programa).
6. Transcribe una grabación de piano con lo que lleva dentro, y sale lo mismo que con el script de Python.
7. En la carpeta del programa no ha cambiado ni un archivo.
8. Se desinstala.

Después pasa el examen de Microsoft (Windows App Certification Kit).

## Lo que falta para poder enviarlo (no depende del programa)

- **Nombre e identidad del paquete.** Los de `identidad.json` son de prueba. Los definitivos los da Microsoft
  (Partner Center) al reservar el nombre.
- **Versión.** La tienda no admite versiones que empiecen por 0: el primer envío tiene que ser con la 1.0 o posterior.
  El paquete de prueba lleva la versión del programa tal cual (0.99.17.0).
- **Licencia.** Ver `README.md`.
- **Ficha** (textos, capturas, categoría, precio) y página de privacidad.
- **Idiomas.** El paquete se declara en español (es-ES).
