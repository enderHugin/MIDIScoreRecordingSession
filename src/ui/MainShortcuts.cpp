// MainShortcuts.cpp
// Atajos de teclado y de la rueda del ratón: la lista, cómo se lanzan y el editor.
#include "MainComponent.h"
#include "Style.h"
#include "ShortcutEditor.h"

namespace ss
{
namespace
{
using KP = juce::KeyPress;
const juce::ModifierKeys none, ctrl (juce::ModifierKeys::commandModifier), shift (juce::ModifierKeys::shiftModifier),
    alt (juce::ModifierKeys::altModifier), ctrlShift (juce::ModifierKeys::commandModifier | juce::ModifierKeys::shiftModifier);
KP key (int code, juce::ModifierKeys m = {}) { return KP (code, m, 0); }
KP ch (char c) { return KP ((int) c, juce::ModifierKeys(), (juce::juce_wchar) c); }
} // namespace

void MainComponent::registerShortcuts()
{
    auto& list = shortcuts.actions;
    list.clear();
    auto cmd = [&] (const char* cat, const char* id, int command, const char* name, juce::Array<KP> keys = {})
    {
        Shortcuts::KeyAction a;
        a.id = id; a.category = txt (cat); a.name = txt (name); a.defaults = keys; a.command = command;
        a.run = [this, command] { invoke (command); };
        list.push_back (std::move (a));
    };
    auto fn = [&] (const char* cat, const char* id, const char* name, juce::Array<KP> keys, std::function<void()> run)
    {
        Shortcuts::KeyAction a;
        a.id = id; a.category = txt (cat); a.name = txt (name); a.defaults = keys; a.run = std::move (run);
        list.push_back (std::move (a));
    };
    auto edit = [&] (const char* cat, const char* id, const char* name, juce::Array<KP> keys)
    {
        fn (cat, id, name, keys, [this, id] { canvas.runAction (id); });
    };
    auto fixed = [&] (const char* cat, const char* id, const char* name, const char* keysText)
    {
        Shortcuts::KeyAction a;
        a.id = id; a.category = txt (cat); a.name = txt (name); a.fixed = true; a.fixedText = txt (keysText);
        list.push_back (std::move (a));
    };

    const char* file = "Archivo";
    cmd (file, "archivo.nuevo", cmdNew, "Nuevo", { key ('N', ctrl) });
    cmd (file, "archivo.abrir", cmdOpen, "Abrir...", { key ('O', ctrl) });
    cmd (file, "archivo.guardar", cmdSave, "Guardar", { key ('S', ctrl) });
    cmd (file, "archivo.guardar_como", cmdSaveAs, "Guardar como...", { key ('S', ctrlShift) });
    cmd (file, "archivo.biblioteca_abrir", cmdLibraryOpen, "Nube / Social: explorar obras publicadas...");
    cmd (file, "archivo.enlace_obra", cmdCopyWorkLink, "Nube / Social: copiar enlace para escuchar esta obra");
    cmd (file, "archivo.biblioteca_guardar", cmdLibrarySave, "Nube / Social: publicar esta obra...");
    cmd (file, "archivo.importar_midi", cmdImportMidi, "Importar MIDI...");
    cmd (file, "archivo.transcribir_piano", cmdTranscribePiano, "Transcribir grabación de piano (audio a partitura)...");
    cmd (file, "archivo.exportar_midi", cmdExportMidi, "Exportar MIDI...");
    cmd (file, "archivo.exportar_audio", cmdExportAudio, "Exportar audio (WAV o MP3)...");
    cmd (file, "archivo.exportar_pdf", cmdExportPdf, "Guardar la partitura en PDF...");
    cmd (file, "archivo.imprimir", cmdPrint, "Imprimir...");
    cmd (file, "archivo.salir", cmdQuit, "Salir");

    const char* editM = "Edici\xc3\xb3n";
    cmd (editM, "edicion.deshacer", cmdUndo, "Deshacer", { key ('Z', ctrl), key (KP::backspaceKey, alt) });
    cmd (editM, "edicion.rehacer", cmdRedo, "Rehacer", { key ('Y', ctrl), key ('Z', ctrlShift) });
    cmd (editM, "edicion.seleccionar_todo", cmdSelectAll, "Seleccionar todo", { key ('A', ctrl) });
    cmd (editM, "edicion.revisar_dudosas", cmdReviewUnsure, "Revisar las notas de duraci\xc3\xb3n dudosa...");
    cmd (editM, "edicion.seleccionar_dudosas", cmdSelectUnsure, "Seleccionar notas de duraci\xc3\xb3n dudosa");
    cmd (editM, "edicion.seleccionar_compases", cmdSelectMeasures, "Seleccionar compases...");
    cmd (editM, "edicion.seleccionar_pistas", cmdSelectTracks, "Seleccionar pistas...");
    cmd (editM, "edicion.cortar", cmdCut, "Cortar");
    cmd (editM, "edicion.copiar", cmdCopy, "Copiar");
    cmd (editM, "edicion.pegar", cmdPaste, "Pegar");
    cmd (editM, "edicion.borrar", cmdDelete, "Borrar (notas o compases seleccionados)", { key (KP::deleteKey) });

    const char* transport = "Transporte";
    fn (transport, "transporte.reproducir_parar", "Reproducir / parar", { key (KP::spaceKey) }, [this] { togglePlay(); });
    fn (transport, "transporte.parar", "Parar", { key (KP::F2Key) }, [this] { stopPlayback(); });
    fn (transport, "transporte.rebobinar", "Rebobinar un comp\xc3\xa1s", { key (KP::F3Key) }, [this] { moveByMeasures (-1); });
    fn (transport, "transporte.principio", "Al principio", { key (KP::F3Key, shift) }, [this] { rewindToStart(); });
    fn (transport, "transporte.avanzar", "Avanzar un comp\xc3\xa1s", { key (KP::F4Key) }, [this] { moveByMeasures (1); });
    fn (transport, "transporte.reproducir", "Reproducir", { key (KP::F5Key) }, [this] { if (! engine.isPlaying()) startPlayback(); });
    fn (transport, "transporte.grabar", "Grabar / detener la grabación", { key (KP::F6Key), ch ('*'), key (KP::numberPadMultiply) }, [this] { toggleRecord(); });
    fn (transport, "transporte.pausa", "Pausa", { key (KP::F7Key) }, [this] { pausePlayback(); });
    fn (transport, "transporte.paso", "Entrada paso a paso", { key (KP::F8Key) }, [this] { toggleStep(); });
    fn (transport, "transporte.midi_reset", "MIDI Reset (silenciar todo)", { key (KP::F1Key, ctrl) }, [this] { engine.midiReset(); });

    const char* tools = "Herramientas";
    edit (tools, "herramienta.seleccionar", "Seleccionar", { key ('1'), key ('V') });
    edit (tools, "herramienta.nota", "Nota", { key ('2'), key ('N') });
    edit (tools, "herramienta.goma", "Goma", { key ('3'), key ('X') });
    edit (tools, "herramienta.tijeras", "Tijeras", { key ('4'), key ('K') });
    edit (tools, "herramienta.pegamento", "Pegamento", { key ('5'), key ('P') });
    edit (tools, "herramienta.copiar", "Copiar compases", {});

    const char* figs = "Figuras";
    edit (figs, "figura.redonda", "Redonda", { key (KP::numberPad1), key ('1', shift) });
    edit (figs, "figura.blanca", "Blanca", { key (KP::numberPad2), key ('2', shift) });
    edit (figs, "figura.negra", "Negra", { key (KP::numberPad4), key ('4', shift) });
    edit (figs, "figura.corchea", "Corchea", { key (KP::numberPad8), key ('8'), key ('8', shift) });
    edit (figs, "figura.semicorchea", "Semicorchea", { key (KP::numberPad6), key ('6'), key ('6', shift) });
    edit (figs, "figura.fusa", "Fusa", { key (KP::numberPad3), key ('3', shift) });
    edit (figs, "figura.semifusa", "Semifusa", { key (KP::numberPad7), key ('7'), key ('7', shift) });
    edit (figs, "figura.puntillo", "Puntillo", { ch ('.'), key (KP::numberPadDecimalPoint) });
    edit (figs, "figura.tresillo", "Tresillo", { key ('T') });
    edit (figs, "nota.silencio", "Silencio (avanza el cursor)", { key ('0'), key (KP::numberPad0) });
    edit (figs, "nota.ligar", "Ligar a la nota anterior", { key ('L') });

    const char* acc = "Alteraciones";
    edit (acc, "alteracion.sostenido", "Sostenido", { ch ('+'), ch ('#'), key (KP::numberPadAdd) });
    edit (acc, "alteracion.bemol", "Bemol", { ch ('-'), key (KP::numberPadSubtract) });
    edit (acc, "alteracion.becuadro", "Becuadro", { ch ('=') });
    edit (acc, "alteracion.enarmonico", "Cambiar a la nota enarm\xc3\xb3nica", { key ('J') });

    // (los ids son los de antes de reordenar los menús: los atajos guardados siguen valiendo)
    const char* play = "Reproducir y grabar";
    const char* opt = "Configuraci\xc3\xb3n";
    cmd (play, "opciones.rebobinado_automatico", cmdAutoRewind, "Reproducir: volver a donde empez\xc3\xb3", { key ('W', ctrl) });
    cmd (play, "opciones.seguir", cmdPlayResume, "Reproducir: seguir desde donde se detuvo");
    cmd (play, "opciones.desde_principio", cmdPlaySongStart, "Reproducir: siempre desde el principio");
    cmd (play, "opciones.bucle", cmdLoopPlay, "Reproducir en bucle");
    cmd (play, "opciones.quitar_bucle", cmdLoopClear, "Quitar el bucle");
    cmd (play, "opciones.metronomo", cmdMetronome, "Metr\xc3\xb3nomo", { key ('M', ctrl) });
    cmd (play, "opciones.dividir", cmdSplitInput, "Dividir la entrada en el Do central", { key ('B', ctrl) });
    cmd (play, "opciones.midi_thru", cmdMidiThru, "MIDI Thru");
    cmd (opt, "opciones.canal1", cmdOwnChannel1, "Plugins y sintetizador interno por el canal 1");
    cmd (opt, "opciones.bateria_separada", cmdDrumsApart, "Al abrir un MIDI, la batería separada en pistas");
    cmd (opt, "opciones.importar_gs", cmdMidiImportPort, "Al importar MIDI, usar el sintetizador GS de Windows");
    cmd (play, "opciones.compas_entrada", cmdLeadIn, "Comp\xc3\xa1s de entrada al grabar");
    cmd (play, "opciones.piano", cmdKeyboardMode, "Teclado del ordenador como piano", { key (KP::F12Key) });
    cmd (opt, "opciones.atajos", cmdShortcuts, "Atajos de teclado y rueda del rat\xc3\xb3n...");

    const char* view = "Ver";
    cmd (view, "ver.partitura", cmdViewScore, "Partitura", { key ('1', ctrl) });
    cmd (view, "ver.mezclador", cmdViewMixer, "Mezclador", { key ('2', ctrl) });
    cmd (view, "ver.lista_midi", cmdViewMidiList, "Lista MIDI", { key ('3', ctrl) });
    cmd (view, "ver.piano_roll", cmdViewPianoRoll, "Piano roll", { key ('4', ctrl) });
    // (ids de antes: los atajos guardados siguen valiendo)
    cmd (view, "opciones.pasos", cmdShowStepEntry, "Mostrar par\xc3\xa1metros de entrada por pasos");
    cmd (view, "opciones.seguir_notas", cmdFollowNotes, "Seguir las notas en la partitura");
    cmd (view, "opciones.vumetros", cmdShowMeters, "Mostrar v\xc3\xbametros");
    cmd (view, "opciones.paleta_flotante", cmdFloatingPalette, "Paleta flotante");
    cmd (view, "ver.directo", cmdLiveUsers, "Nube / Social: ver en directo a otros...");
    cmd (view, "ver.compartir_directo", cmdLiveShare, "Compartir lo que compongo, en directo");
    cmd (view, "ver.pantalla_completa", cmdFullScreen, "Pantalla completa", { key (KP::F11Key) });
    cmd (view, "ver.barra_encogida", cmdCompactToolbar, "Barra de botones encogida");
    cmd (view, "ver.mezclador_encogido", cmdCompactMixer, "Mezclador encogido");
    cmd (view, "ver.relieve", cmdRelief, "Aspecto con relieve (3D)");
    cmd (view, "ver.temas", cmdThemes, "Temas (colores, forma y fondo)...");
    cmd (opt, "ver.tema_obra", cmdSongTheme, "Al abrir una obra, usar su tema");
    cmd (opt, "ver.disposicion_obra", cmdSongLayout, "Restaurar paletas, mezclador y botones como se guardaron en la sesión");
    cmd (opt, "ver.audio", cmdAudioSettings, "Dispositivos de audio y MIDI...");
    cmd (opt, "ver.plugins", cmdScanPlugins, "Plugins VST3...");
    cmd (opt, "ver.mapa_gm", cmdGmMap, "Sonidos General MIDI (mapa y SoundFont)...");
    cmd (opt, "ver.asociaciones", cmdFileAssociations, "Tipos de archivo (abrir con doble clic)...");

    const char* track = "Pista";
    cmd (track, "pista.insertar", cmdTrackInsert, "Insertar nueva...", { key ('I', ctrl) });
    cmd (track, "pista.borrar", cmdTrackDelete, "Borrar...", { key ('D', ctrl) });
    cmd (track, "pista.mover", cmdTrackMove, "Mover...");
    cmd (track, "pista.copiar", cmdTrackCopy, "Copiar...");
    cmd (track, "pista.combinar", cmdTrackCombine, "Unir dos pistas...");
    cmd (track, "pista.canal", cmdTrackRechannel, "Cambiar canal...");
    cmd (track, "pista.dividir", cmdTrackSplit, "Dividir por altura...");
    cmd (track, "pista.separar_percusion", cmdPercussionSplit, "Separar la percusión: una pista por instrumento");
    cmd (track, "pista.ajustes", cmdTrackSettings, "Ajustes de la pista...");
    cmd (track, "pista.instrumento", cmdOpenEditor, "Ventana del instrumento");

    const char* music = "M\xc3\xbasica";
    cmd (music, "musica.insertar_compas", cmdInsertMeasure, "Insertar comp\xc3\xa1s...");
    cmd (music, "musica.borrar_compas", cmdDeleteMeasure, "Borrar comp\xc3\xa1s...");
    cmd (music, "musica.clave", cmdClef, "Clave...");
    cmd (music, "musica.claves_octava", cmdAutoOctaveClefs, "Claves 8va / 8vb autom\xc3\xa1ticas");
    cmd (music, "musica.compas", cmdTimeSignature, "Comp\xc3\xa1s...", { key ('G', ctrl) });
    cmd (music, "musica.armadura", cmdKeySignature, "Armadura...", { key ('K', ctrl) });
    cmd (music, "musica.tempo", cmdTempo, "Tempo...", { key ('E', ctrl) });
    cmd (music, "musica.tempo_grabacion", cmdTempoFromRecording, "Tempo de una grabación (rubato)...");
    cmd (music, "musica.escalar_velocidad", cmdScaleVelocity, "Escalar velocidad...");
    cmd (music, "musica.articulacion", cmdArticulation, "Articulaci\xc3\xb3n (men\xc3\xba)...");
    cmd (music, "musica.legato", cmdSlur, "Ligadura de expresi\xc3\xb3n (legato) sobre la selecci\xc3\xb3n", { key ('L', shift) });
    cmd (music, "musica.glissando", cmdGliss, "Glissando hasta la nota siguiente", { key ('G', ctrlShift) });
    cmd (music, "musica.letra", cmdLyrics, "Escribir letra", { key ('L', ctrl) });
    cmd (music, "musica.letra_completa", cmdFullLyrics, "Poner letra completa...", { key ('L', ctrlShift) });
    cmd (music, "musica.fuente_letra", cmdLyricFont, "Fuente de la letra...");
    cmd (music, "musica.transportar", cmdTranspose, "Transportar...", { key ('T', ctrl) });
    cmd (music, "musica.cuantizar", cmdQuantize, "Cuantizar...", { key ('Q', ctrl) });

    const char* help = "Ayuda";
    cmd (help, "ayuda.atajos", cmdHelp, "Atajos de teclado (resumen)", { key (KP::F1Key) });
    cmd (help, "ayuda.equivalencias", cmdReference, "Equivalencias con Midisoft");
    cmd (help, "ayuda.actualizaciones", cmdUpdates, "Buscar actualizaciones...");

    registerValueActions(); // lo demás que se puede cambiar: MainActions.cpp

    const char* fixedCat = "Teclas fijas (no se pueden cambiar)";
    fixed (fixedCat, "fijo.notas", "Escribir notas Do Re Mi Fa Sol La Si (May\xc3\xbas: al acorde)", "C D E F G A B");
    fixed (fixedCat, "fijo.altura", "Subir / bajar las notas seleccionadas (Ctrl: octava; Alt: por la escala)", "\xe2\x86\x91 \xe2\x86\x93");
    fixed (fixedCat, "fijo.cursor", "Mover el cursor (May\xc3\xbas: seleccionar; Ctrl: de nota en nota; Alt: mover lo seleccionado)", "\xe2\x86\x90 \xe2\x86\x92");
    fixed (fixedCat, "fijo.inicio_fin", "Al principio / al final", "Inicio, Fin");
    fixed (fixedCat, "fijo.pagina", "P\xc3\xa1gina anterior / siguiente (piano: octava)", "Re P\xc3\xa1g, Av P\xc3\xa1g");
    fixed (fixedCat, "fijo.pista", "Pista siguiente / anterior", "Tab, May\xc3\xbas+Tab");
    fixed (fixedCat, "fijo.deseleccionar", "Quitar la selecci\xc3\xb3n", "Esc");
    fixed (fixedCat, "fijo.retroceso", "Borrar la nota anterior", "Retroceso");
    fixed (fixedCat, "fijo.actualizaciones", "Actualizaciones (atajo de todos los programas)", "Ctrl+Alt+May\xc3\xbas+F12");

    applyClipboardDefaults (false);
    shortcuts.loadFrom (stateFile ("atajos.json"));
    shortcuts.onChanged = [this]
    {
        shortcuts.saveTo (stateFile ("atajos.json"), true);
        menuItemsChanged();
    };
    mouseShortcut = [this] (const juce::MouseEvent& e, const juce::MouseWheelDetails* wheel) { return handleMouseShortcut (e, wheel); };
    listenToExtraButtons (true);
}

void MainComponent::applyClipboardDefaults (bool dropOverrides)
{
    // Los atajos de Midisoft (Mayús+Supr, Ctrl+Insert, Mayús+Insert) valen siempre;
    // con la opción de Windows, además Ctrl+X/C/V, y Clave y Escalar velocidad pasan a Ctrl+Mayús+C/V.
    const bool modern = project.options.modernClipboardKeys;
    shortcuts.setDefaults ("edicion.cortar", modern ? juce::Array<KP> { key ('X', ctrl), key (KP::deleteKey, shift) }
                                                    : juce::Array<KP> { key (KP::deleteKey, shift) }, dropOverrides);
    shortcuts.setDefaults ("edicion.copiar", modern ? juce::Array<KP> { key ('C', ctrl), key (KP::insertKey, ctrl) }
                                                    : juce::Array<KP> { key (KP::insertKey, ctrl) }, dropOverrides);
    shortcuts.setDefaults ("edicion.pegar", modern ? juce::Array<KP> { key ('V', ctrl), key (KP::insertKey, shift) }
                                                   : juce::Array<KP> { key (KP::insertKey, shift) }, dropOverrides);
    shortcuts.setDefaults ("musica.clave", { key ('C', modern ? ctrlShift : ctrl) }, dropOverrides);
    shortcuts.setDefaults ("musica.escalar_velocidad", { key ('V', modern ? ctrlShift : ctrl) }, dropOverrides);
    shortcuts.setDefaults ("archivo.salir", modern ? juce::Array<KP> { key (KP::F4Key, alt) }
                                                   : juce::Array<KP> { key ('X', ctrl), key (KP::F4Key, alt) }, dropOverrides);
    if (dropOverrides && shortcuts.onChanged)
        shortcuts.onChanged();
}

bool MainComponent::handleShortcut (const juce::KeyPress& k)
{
    const auto m = k.getModifiers();
    // Con el teclado como piano, las teclas de escribir son notas (salvo el teclado numérico y las especiales)
    if (project.pianoMode && ! m.isCommandDown() && ! m.isAltDown())
    {
        const int c = k.getKeyCode();
        const bool special = (c >= KP::F1Key && c <= KP::F12Key) || c == KP::spaceKey || c == KP::deleteKey
                             || c == KP::insertKey || c == KP::backspaceKey || c == KP::escapeKey
                             || (c >= KP::numberPad0 && c <= KP::numberPad9) || c == KP::numberPadAdd
                             || c == KP::numberPadSubtract || c == KP::numberPadMultiply || c == KP::numberPadDivide
                             || c == KP::numberPadDecimalPoint || c == KP::numberPadEquals
                             || k.getTextCharacter() == '*'; // (grabar: no es ninguna nota)
        if (! special)
            return false;
    }
    if (const auto* a = shortcuts.find (k))
    {
        // Las que alternan, una vez por pulsación (no con la repetición de la tecla mantenida)
        static const juce::StringArray toggles { "transporte.reproducir_parar", "transporte.grabar", "transporte.pausa", "transporte.paso" };
        if (toggles.contains (a->id))
        {
            if (heldToggleKey == k.getKeyCode() && juce::KeyPress::isKeyCurrentlyDown (heldToggleKey))
                return true;
            heldToggleKey = k.getKeyCode();
        }
        a->run();
        return true;
    }
    return false;
}

} // namespace ss
