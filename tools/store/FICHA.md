<!-- FICHA.md -->
# Para la ficha de la Microsoft Store (borrador)

Los textos de la ficha, la categoría, las capturas, el precio y la página de privacidad los pone quien haga el
envío. Aquí queda lo que se sabe del programa y hace falta para rellenarla.

## Qué es
Secuenciador MIDI centrado en la partitura: se escribe y se edita la música sobre el pentagrama, con ratón y teclado,
y también en un piano roll. Graba de un teclado MIDI, suena con sus propios sonidos o con plugins VST3, y abre y
guarda archivos MIDI.

## Notas para certificación (inglés)
MIDI Score Recording Session is a score-centred MIDI sequencer (a Win32 desktop program written in C++ with JUCE).
No sign-in is needed. On first run it opens an empty score.

- **runFullTrust:** it is a classic desktop program: it uses MIDI and audio devices, hosts VST3 plug-ins that the
  user has installed, and opens the user's own files anywhere on disk.
- **No code is downloaded or updated outside the Store.** The self-updater of the non-Store build is switched off
  when the program runs from the package. The piano transcription model and ONNX Runtime ship inside the package.
  The program only downloads content (songs, sounds and themes from its library) when the user asks for it.
- **Plug-ins:** VST3 plug-ins are third-party programs installed by the user; the program loads them on request
  and scans each one in a separate helper process (its own executable), so a faulty plug-in cannot crash it. That is
  why the certification kit reports references to process-launch APIs (optional "Blocked executables" test).
- **File types:** `.session` (its own documents) and `.mid`, `.midi`, `.kar`, `.rmi` (offered in "Open with").
- **Data:** settings are stored in the per-user app data folder. Nothing is written to the install folder.

## Lo que lleva dentro, de otros autores (con su licencia en el paquete)
- GeneralUser GS 2.0.3, de S. Christian Collins: `sonidos/`.
- Transkun 2.0, de Yujia Yan (MIT), y ONNX Runtime 1.22, de Microsoft (MIT): `transkun/`.
- Fuente Bravura, de Steinberg (SIL OFL): dentro del programa.
- El resto de piezas, en el apartado «Licencias» de `README.md`.
