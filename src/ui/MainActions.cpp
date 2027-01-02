// MainActions.cpp
// Todo lo que se puede cambiar en el programa, como funciones a las que ponerles una tecla, la rueda o un botón del
// ratón: salen en Configuración › Atajos y rueda (sin atajo de fábrica, salvo las de siempre).
#include "MainComponent.h"
#include "ThemeEditor.h"
#include "../model/GeneralMidi.h"
#include "../audio/GmMap.h"

namespace ss
{
void MainComponent::checkpointOnce (const juce::String& what)
{
    const auto now = juce::Time::getMillisecondCounter();
    if (what != lastStepped || now - lastSteppedAt > 1500)
        project.checkpoint();
    lastStepped = what;
    lastSteppedAt = now;
}

void MainComponent::stepTheme (int dir)
{
    // Los tuyos (por nombre) y los de fábrica, uno detrás de otro
    juce::StringArray names;
    for (auto& f : themesFolder().findChildFiles (juce::File::findFiles, false, "*.json"))
        names.add ("tuyo:" + f.getFileNameWithoutExtension());
    names.sortNatural();
    for (auto& t : Theme::builtIns())
        names.add ("fabrica:" + t.name);
    int at = -1;
    for (int i = 0; i < names.size() && at < 0; ++i)
        if (names[i].fromFirstOccurrenceOf (":", false, false) == theme.name)
            at = i;
    const int next = at < 0 ? 0 : (at + dir + names.size()) % names.size();
    Theme t;
    if (names.isEmpty() || ! findTheme (names[next], t))
        return;
    if (themeEditor != nullptr) // (con la ventana de temas abierta, se elige allí)
    {
        showThemeEditor();
        return;
    }
    theme = t;
    applyTheme();
    themeSaveDue = juce::Time::getMillisecondCounter() + 800;
    canvas.onNotice (txt ("Tema: ") + theme.name);
}

void MainComponent::registerValueActions()
{
    const char* category = "";
    auto add = [&] (const juce::String& id, const juce::String& name, std::function<void()> run, bool edits)
    {
        Shortcuts::KeyAction a;
        a.id = id; a.category = txt (category); a.name = name;
        a.run = std::move (run); // (con el candado cerrado también: si cambia algo de lo grabado, se avisa después)
        juce::ignoreUnused (edits);
        shortcuts.actions.push_back (std::move (a));
    };
    auto edit = [&] (const char* id, const char* name, std::function<void()> run) { add (id, txt (name), std::move (run), true); };
    auto view = [&] (const char* id, const char* name, std::function<void()> run) { add (id, txt (name), std::move (run), false); };
    // Dos contrarias: subir / bajar, siguiente / anterior...
    auto pair = [&] (const char* id, const char* name, const char* up, const char* down, bool edits, std::function<void (int)> run)
    {
        const juce::String more = juce::String (id) + ".mas", less = juce::String (id) + ".menos";
        add (more, txt (name) + ": " + txt (up), [run] { run (1); }, edits);
        shortcuts.actions.back().opposite = less;
        add (less, txt (name) + ": " + txt (down), [run] { run (-1); }, edits);
        shortcuts.actions.back().opposite = more;
    };
    auto command = [&] (const char* id, int cmd, const char* name)
    {
        view (id, name, [this, cmd] { invoke (cmd); });
        shortcuts.actions.back().command = cmd;
    };
    auto notice = [this] (const juce::String& s) { if (canvas.onNotice) canvas.onNotice (s); };
    auto percent = [] (double v) { return juce::String (juce::roundToInt (v * 100.0)) + " %"; };
    auto topPitch = [this]
    {
        int pitch = -1;
        project.forEachSelected ([&] (Track&, Note& n) { pitch = juce::jmax (pitch, n.pitch); });
        return pitch;
    };

    //============================================================================== lo elegido en la partitura
    category = "Notas elegidas";
    auto transposeBy = [this, topPitch, notice] (int semitones)
    {
        if (project.selection.empty()) { notice (txt ("Elige antes las notas")); return; }
        project.transposeSelection (semitones);
        canvas.editedFromKeyboard (topPitch());
    };
    pair ("notas.octava", "Octava", "subir", "bajar", true, [transposeBy] (int d) { transposeBy (12 * d); });
    pair ("notas.semitono", "Semitono", "subir", "bajar", true, [transposeBy] (int d) { transposeBy (d); });
    pair ("notas.tono", "Tono entero", "subir", "bajar", true, [transposeBy] (int d) { transposeBy (2 * d); });
    pair ("notas.tercera", "Tercera menor (3 semitonos)", "subir", "bajar", true, [transposeBy] (int d) { transposeBy (3 * d); });
    pair ("notas.quinta", "Quinta justa (7 semitonos)", "subir", "bajar", true, [transposeBy] (int d) { transposeBy (7 * d); });
    pair ("notas.escala", "Un grado de la escala", "subir", "bajar", true, [this, topPitch] (int d)
    {
        if (project.selection.empty()) return;
        project.moveSelectionDiatonic (d);
        canvas.editedFromKeyboard (topPitch());
    });
    pair ("notas.mover", "Mover en el tiempo (lo que marque la figura elegida)", "más tarde", "antes", true, [this] (int d)
    {
        project.shiftSelection (d * project.gridTicks());
        canvas.editedFromKeyboard();
    });
    auto selected = [&] (const char* id, const char* name, const char* up, const char* down, WheelAction a)
    {
        pair (id, name, up, down, true, [this, a] (int d) { canvas.changeSelected (a, d); });
    };
    selected ("notas.fuerza", "Fuerza (velocidad)", "+5", "-5", WheelAction::NoteVelocity);
    selected ("notas.figura", "Figura", "más larga", "más corta", WheelAction::NoteDuration);
    selected ("notas.estirar", "Duración y distancia entre ellas", "el doble", "la mitad", WheelAction::NoteStretch);
    selected ("notas.suena", "Cuánto suena (staccato ... legato)", "+5 %", "-5 %", WheelAction::NoteFill);
    selected ("notas.alteracion", "Alteración (bb, b, becuadro, #, x)", "la siguiente", "la anterior", WheelAction::NoteAlter);
    selected ("notas.articulacion", "Articulación", "la siguiente", "la anterior", WheelAction::NoteArticulation);
    struct A { const char* id; const char* name; int flag; };
    for (auto& a : { A { "articulacion.staccato", "Staccato", art::Staccato }, A { "articulacion.staccatissimo", "Staccatissimo", art::Staccatissimo },
                     A { "articulacion.portato", "Portato", art::Staccato | art::Tenuto }, A { "articulacion.tenuto", "Tenuto", art::Tenuto },
                     A { "articulacion.acento", "Acento", art::Accent }, A { "articulacion.marcato", "Marcato", art::Marcato },
                     A { "articulacion.ninguna", "Sin articulación", 0 } })
        edit (a.id, a.name, [this, flag = a.flag] { project.toggleArticulation (flag); });

    category = "Cursor y selección";
    pair ("cursor.mover", "Cursor", "a la derecha", "a la izquierda", false, [this] (int d) { project.moveCursor (d, false); canvas.editedFromKeyboard(); });
    pair ("cursor.seleccionar", "Ampliar la selección", "a la derecha", "a la izquierda", false, [this] (int d) { project.moveCursor (d, true); canvas.editedFromKeyboard(); });
    pair ("cursor.nota", "Saltar a la nota", "siguiente", "anterior", false, [this, topPitch] (int d) { project.jumpToNote (d); canvas.editedFromKeyboard (topPitch()); });
    view ("cursor.principio", "Cursor al principio", [this] { project.setCursor (0); canvas.scrollTick = 0; canvas.editedFromKeyboard(); });
    view ("cursor.final", "Cursor al final", [this] { project.setCursor (project.song.endTick()); canvas.editedFromKeyboard(); });
    view ("seleccion.pista", "Seleccionar todo lo de la pista", [this] { project.selectAllInTrack (false); canvas.repaint(); });
    view ("seleccion.compas", "Seleccionar el compás del cursor", [this]
    {
        const int m = project.song.measureAt (project.cursorTick);
        project.selectMeasures (m, m, false);
    });
    view ("seleccion.quitar", "Quitar la selección", [this]
    {
        project.clearSelection();
        project.pendingAccidental = 0;
        project.notifyChanged (false);
        canvas.repaint();
    });
    edit ("edicion.pegar_encima", "Pegar encima de lo que haya", [this] { project.paste (Project::PasteMode::Over); });
    edit ("edicion.pegar_pistas", "Pegar en pistas nuevas", [this] { project.paste (Project::PasteMode::NewTracks); });
    edit ("edicion.nota_anterior", "Borrar la nota anterior al cursor", [this] { project.backspace(); canvas.editedFromKeyboard(); });

    //============================================================================== escribir
    category = "Al escribir notas";
    pair ("escribir.figura", "Figura para la próxima nota", "más larga", "más corta", false, [this] (int d)
    {
        project.setDuration (juce::jlimit (kPPQ / 16, kPPQ * 4, d > 0 ? project.durationTicks * 2 : project.durationTicks / 2));
        canvas.repaint();
    });
    pair ("escribir.fuerza", "Fuerza de lo que se escribe", "+5", "-5", false, [this, notice] (int d)
    {
        project.stepEntry.velocityOn = juce::jlimit (1, 127, project.stepEntry.velocityOn + 5 * d);
        project.notifyChanged (false);
        notice (txt ("Fuerza al escribir: ") + juce::String (project.stepEntry.velocityOn));
    });
    pair ("escribir.suena", "Cuánto suena lo que se escribe", "+5 %", "-5 %", false, [this, notice] (int d)
    {
        project.stepEntry.fill = juce::jlimit (5, 100, project.stepEntry.fill + 5 * d);
        project.notifyChanged (false);
        notice (txt ("Al escribir, cada nota suena el ") + juce::String (project.stepEntry.fill) + " %");
    });
    pair ("escribir.octava_piano", "Octava del teclado del ordenador como piano", "subir", "bajar", false, [this] (int d)
    {
        project.pianoOctave = juce::jlimit (0, 8, project.pianoOctave + d);
        project.notifyChanged (false);
    });
    view ("herramienta.regulador", "Herramienta: regulador", [this]
    {
        if (project.tool == Tool::Hairpin) project.tool = project.toolBeforeHairpin;
        else { project.toolBeforeHairpin = project.tool; project.tool = Tool::Hairpin; }
        project.notifyChanged (false);
        canvas.repaint();
    });

    //============================================================================== símbolos
    category = "Dinámicas y símbolos";
    for (int i = 0; i < kNumDynamics; ++i)
        add ("dinamica." + juce::String (kDynamics[i].name), txt ("Poner ") + kDynamics[i].name + txt (" en el cursor"),
             [this, i] { project.addMark (project.currentTrack, Mark::Type::Dynamic, project.cursorTick, i); }, true);
    auto overSelection = [this] (auto put)
    {
        int from = project.cursorTick, to = from + project.song.measureLength (project.song.measureAt (from));
        if (! project.selection.empty())
        {
            int a = std::numeric_limits<int>::max(), b = 0;
            project.forEachSelected ([&] (Track&, Note& n) { a = juce::jmin (a, n.start); b = juce::jmax (b, n.end()); });
            if (b > a) { from = a; to = b; }
        }
        put (from, to);
    };
    auto hairpin = [this, overSelection] (Mark::Type type)
    {
        overSelection ([&] (int from, int to) { project.addMark (project.currentTrack, type, from, juce::jmax (project.song.beatAt (from), to - from)); });
    };
    edit ("regulador.crescendo", "Poner crescendo < (en lo elegido, o un compás)", [hairpin] { hairpin (Mark::Type::Crescendo); });
    edit ("regulador.diminuendo", "Poner diminuendo > (en lo elegido, o un compás)", [hairpin] { hairpin (Mark::Type::Decrescendo); });
    edit ("pedal.pisar", "Pedal: pisar en el cursor", [this] { project.addMark (project.currentTrack, Mark::Type::PedalDown, project.cursorTick, 0); });
    edit ("pedal.soltar", "Pedal: soltar en el cursor", [this] { project.addMark (project.currentTrack, Mark::Type::PedalUp, project.cursorTick, 0); });
    edit ("pedal.seleccion", "Pedal en lo elegido (pisar al principio, soltar al final)", [this, overSelection]
    {
        overSelection ([&] (int from, int to)
        {
            project.addMark (project.currentTrack, Mark::Type::PedalDown, from, 0);
            project.addMark (project.currentTrack, Mark::Type::PedalUp, to, 0);
        });
    });
    selected ("simbolo.dinamica", "Dinámica elegida", "más fuerte", "más suave", WheelAction::Dynamic);
    selected ("simbolo.regulador", "Regulador elegido", "crescendo", "diminuendo", WheelAction::Hairpin);
    selected ("simbolo.regulador_largo", "Regulador elegido", "más largo", "más corto", WheelAction::HairpinLength);
    selected ("simbolo.ligadura_larga", "Ligadura de expresión elegida", "hasta la nota siguiente", "hasta la anterior", WheelAction::SlurLength);
    selected ("simbolo.dinamica_efecto", "Dinámica elegida", "con efecto", "solo representa", WheelAction::DynamicEffect);
    selected ("simbolo.regulador_efecto", "Regulador elegido", "con efecto", "solo representa", WheelAction::HairpinEffect);
    struct Menu { const char* id; const char* name; std::function<void()> open; };
    for (auto& m : std::vector<Menu> {
             { "menu.dinamica", "Menú de dinámicas", [this] { showDynamicMenu (project.currentTrack, 0, nullptr); } },
             { "menu.regulador", "Menú de reguladores", [this] { showHairpinMenu (project.currentTrack, 0, nullptr); } },
             { "menu.pedal", "Menú del pedal", [this] { showPedalMenu (project.currentTrack, 0, nullptr); } },
             { "menu.barras", "Menú de barras y repeticiones", [this] { showBarlineMenu (project.song.measureAt (project.cursorTick), nullptr); } },
             { "menu.clave", "Menú de claves desde el cursor", [this] { showClefMenu (project.currentTrack, -1, project.song.measureAt (project.cursorTick), nullptr); } },
             { "menu.compas", "Menú de compases desde el cursor", [this] { showMeterMenu (project.song.measureAt (project.cursorTick), nullptr); } },
             { "menu.instrumento", "Menú de cambio de instrumento en el cursor", [this] { showProgramMenu (project.currentTrack, 0, nullptr); } } })
        edit (m.id, m.name, m.open);

    //============================================================================== clave, armadura, compás, barras
    category = "Clave, armadura, compás y barras";
    struct C { const char* id; const char* name; Clef clef; };
    for (auto& c : { C { "clave.sol", "Clave de sol desde el cursor", Clef::Treble }, C { "clave.fa", "Clave de fa desde el cursor", Clef::Bass },
                     C { "clave.do3", "Clave de do en 3.ª desde el cursor", Clef::Alto }, C { "clave.do4", "Clave de do en 4.ª desde el cursor", Clef::Tenor },
                     C { "clave.sol8va", "Clave de sol 8va desde el cursor", Clef::Treble8va }, C { "clave.sol8vb", "Clave de sol 8vb desde el cursor", Clef::Treble8vb },
                     C { "clave.fa8va", "Clave de fa 8va desde el cursor", Clef::Bass8va }, C { "clave.fa8vb", "Clave de fa 8vb desde el cursor", Clef::Bass8vb } })
        edit (c.id, c.name, [this, clef = c.clef]
        {
            auto* t = project.track();
            if (t == nullptr) return;
            const int m = project.song.measureAt (project.cursorTick);
            if ((m == 0 && t->numStaves() == 1) || t->percussion != 0) { project.setClef (project.currentTrack, clef); return; }
            // En un gran pentagrama, el de la nota elegida (o el de arriba)
            int staff = 0;
            for (auto& n : t->notes)
                if (project.selection.count (n.id) > 0) { staff = t->staffForPitch (n.pitch); break; }
            project.setClefChange (project.currentTrack, staff, m, clef);
        });
    edit ("clave.gran", "Gran pentagrama (piano) en la pista", [this] { project.setClef (project.currentTrack, Clef::Grand); });
    edit ("clave.percusion", "Percusión de cinco líneas en la pista", [this] { project.setClef (project.currentTrack, Clef::Percussion); });
    edit ("clave.percusion1", "Percusión de una línea en la pista", [this] { project.setClef (project.currentTrack, Clef::PercussionLine); });
    pair ("armadura.quintas", "Armadura", "un sostenido más", "un bemol más", true, [this] (int d)
        { project.setKeySignature (juce::jlimit (-7, 7, project.song.keyFifths + d)); });
    struct TS { int num, den; };
    for (auto& ts : { TS { 2, 4 }, TS { 3, 4 }, TS { 4, 4 }, TS { 5, 4 }, TS { 6, 4 }, TS { 2, 2 }, TS { 3, 2 }, TS { 3, 8 }, TS { 5, 8 }, TS { 6, 8 }, TS { 7, 8 }, TS { 9, 8 }, TS { 12, 8 } })
        add ("compas." + juce::String (ts.num) + "_" + juce::String (ts.den), txt ("Compás de ") + juce::String (ts.num) + "/" + juce::String (ts.den) + txt (" desde el cursor"),
             [this, ts] { project.setMeterAt (project.song.measureAt (project.cursorTick), TimeSig { ts.num, ts.den }); }, true);
    pair ("compas.arriba", "Cifra de arriba del compás", "+1", "-1", true, [this] (int d)
    {
        const int m = project.song.measureAt (project.cursorTick);
        auto ts = project.song.timeSigAt (m);
        ts.num = juce::jlimit (1, 32, ts.num + d);
        project.setMeterAt (juce::jmax (0, project.meterSegmentStart (m)), ts);
    });
    struct B { const char* id; const char* name; Barline type; };
    for (auto& b : { B { "barra.simple", "Barra simple", Barline::Single }, B { "barra.doble", "Barra doble", Barline::Double }, B { "barra.final", "Barra final", Barline::Final },
                     B { "barra.discontinua", "Barra discontinua", Barline::Dashed }, B { "barra.repetir_inicio", "Inicio de repetición |:", Barline::RepeatStart },
                     B { "barra.repetir_fin", "Fin de repetición :|", Barline::RepeatEnd }, B { "barra.repetir_ambos", "Fin e inicio de repetición :|:", Barline::RepeatBoth } })
        edit (b.id, b.name, [this, type = b.type] { project.setBarline (project.song.measureAt (project.cursorTick), type); });
    edit ("compases.insertar_uno", "Insertar un compás en el cursor", [this] { project.insertMeasures (project.song.measureAt (project.cursorTick), 1); });
    edit ("compases.borrar_uno", "Borrar el compás del cursor", [this]
    {
        const int m = project.song.measureAt (project.cursorTick);
        project.deleteMeasures (m, m);
    });

    //============================================================================== tempo
    category = "Tempo";
    pair ("tempo.obra", "Tempo de la obra", "+1", "-1", true, [this, notice] (int d)
    {
        project.setTempo (juce::jlimit (10.0, 400.0, project.song.tempo + d));
        notice (txt ("Tempo: ") + juce::String (juce::roundToInt (project.song.tempo)));
    });
    pair ("tempo.obra5", "Tempo de la obra", "+5", "-5", true, [this, notice] (int d)
    {
        project.setTempo (juce::jlimit (10.0, 400.0, project.song.tempo + 5 * d));
        notice (txt ("Tempo: ") + juce::String (juce::roundToInt (project.song.tempo)));
    });
    auto playbackSpeed = [this, notice, percent] (double scale)
    {
        scale = juce::jlimit (0.25, 4.0, scale);
        transport.setTempoScale (scale);
        transport.onTempoScale (scale);
        notice (txt ("Velocidad de reproducción: ") + percent (scale));
    };
    pair ("tempo.reproduccion", "Velocidad de reproducción", "+5 %", "-5 %", false, [this, playbackSpeed] (int d) { playbackSpeed (engine.getTempoScale() + 0.05 * d); });
    view ("tempo.reproduccion_normal", "Velocidad de reproducción: 100 %", [playbackSpeed] { playbackSpeed (1.0); });

    //============================================================================== mezclador
    category = "Mezclador: pista actual (o las elegidas)";
    // Si la actual está entre varias elegidas, a todas (como con el ratón)
    auto eachTrack = [this] (const std::function<void (Track&)>& fn)
    {
        auto* me = project.track();
        if (me == nullptr) return;
        const bool several = project.selectedTracks.size() > 1 && project.selectedTracks.count (me->id) > 0;
        for (auto& t : project.song.tracks)
            if (&t == me || (several && project.selectedTracks.count (t.id) > 0))
                fn (t);
    };
    auto level = [&] (const char* id, const char* name, const char* up, const char* down, std::function<void (Track&, int)> change, std::function<juce::String (const Track&)> say)
    {
        pair (id, name, up, down, true, [this, eachTrack, change, say, notice, key = juce::String (id)] (int d)
        {
            checkpointOnce (key);
            eachTrack ([&] (Track& t) { change (t, d); });
            project.notifyLevels();
            if (const auto* t = project.track()) notice (t->name + ": " + say (*t));
        });
    };
    auto sayVolume = [percent] (const Track& t) { return txt ("volumen ") + percent (t.volume); };
    level ("pista.volumen", "Volumen", "+5 %", "-5 %", [] (Track& t, int d) { t.volume = juce::jlimit (0.0f, 1.2f, t.volume + 0.05f * (float) d); }, sayVolume);
    level ("pista.volumen_fino", "Volumen", "+1 %", "-1 %", [] (Track& t, int d) { t.volume = juce::jlimit (0.0f, 1.2f, t.volume + 0.01f * (float) d); }, sayVolume);
    level ("pista.pan", "Panorama", "a la derecha", "a la izquierda", [] (Track& t, int d) { t.pan = juce::jlimit (-1.0f, 1.0f, t.pan + 0.05f * (float) d); },
           [percent] (const Track& t) { return std::abs (t.pan) < 0.005f ? txt ("en el centro") : percent (std::abs (t.pan)) + (t.pan > 0 ? txt (" a la derecha") : txt (" a la izquierda")); });
    level ("pista.reverb", "Reverb", "más", "menos", [] (Track& t, int d) { t.reverb = juce::jlimit (0, 127, t.reverb + 5 * d); },
           [] (const Track& t) { return "reverb " + juce::String (t.reverb); });
    level ("pista.chorus", "Chorus", "más", "menos", [] (Track& t, int d) { t.chorus = juce::jlimit (0, 127, t.chorus + 5 * d); },
           [] (const Track& t) { return "chorus " + juce::String (t.chorus); });
    edit ("pista.volumen_normal", "Volumen de fábrica (80 %)", [this, eachTrack] { project.checkpoint(); eachTrack ([] (Track& t) { t.volume = 0.8f; }); project.notifyLevels(); });
    edit ("pista.pan_centro", "Panorama al centro", [this, eachTrack] { project.checkpoint(); eachTrack ([] (Track& t) { t.pan = 0.0f; }); project.notifyLevels(); });
    auto flag = [&] (const char* id, const char* name, bool Track::* field)
    {
        edit (id, name, [this, eachTrack, field]
        {
            auto* me = project.track();
            if (me == nullptr) return;
            const bool on = ! (me->*field);
            eachTrack ([&] (Track& t) { t.*field = on; });
            project.notifyChanged();
        });
    };
    flag ("pista.silenciar", "Silenciar (Mute), sí / no", &Track::mute);
    flag ("pista.solo", "Solo, sí / no", &Track::solo);
    flag ("pista.grabar", "Grabar en la pista (Rec), sí / no", &Track::record);
    edit ("pistas.sin_silenciar", "Quitar todos los Mute", [this] { for (auto& t : project.song.tracks) t.mute = false; project.notifyChanged(); });
    edit ("pistas.sin_solo", "Quitar todos los Solo", [this] { for (auto& t : project.song.tracks) t.solo = false; project.notifyChanged(); });
    pair ("pista.programa", "Instrumento General MIDI", "el siguiente", "el anterior", true, [this, notice] (int d)
    {
        if (const auto* t = project.track())
        {
            const int now = juce::jmax (0, t->program);
            int program = juce::jlimit (0, 127, now + d);
            // Con un SF2, al siguiente que traiga
            if (const auto presets = usesSoundFont (*t) ? soundFontPresetsOf (t->id, t->channel == 10) : std::vector<gmmap::SoundFontPreset>(); ! presets.empty())
            {
                program = now;
                if (d > 0) { for (auto& p : presets) if (p.program > now) { program = p.program; break; } }
                else       { for (auto& p : presets) if (p.program < now) program = p.program; }
            }
            const auto id = t->id;
            applyInstrumentChoice (id, 1000 + program);
            if (const auto* after = project.song.findTrack (id))
                notice (juce::String (program + 1) + "  " + programLabel (*after, program));
        }
    });
    pair ("pista.tono_color", "Tono del color de la pista", "+10º", "-10º", true, [this] (int d) { actions.shiftHue (project.currentTrack, d); });
    edit ("pista.sin_color", "Quitar el color de la pista", [this] { actions.resetHue (project.currentTrack); });
    edit ("pista.fx", "Efectos de la pista (menú o elegir uno)", [this] { showInsertMenu (project.currentTrack, false); });
    edit ("pista.fx_abrir", "Abrir las ventanas de sus efectos", [this] { openAllInserts (project.currentTrack); });

    category = "Pistas";
    pair ("pistas.elegir", "Pista", "la siguiente", "la anterior", false, [this] (int d) { project.setCurrentTrack (project.currentTrack + d); canvas.repaint(); });
    for (int i = 1; i <= 16; ++i)
        add ("pistas.ir_a_" + juce::String (i), txt ("Ir a la pista ") + juce::String (i), [this, i]
        {
            if (i <= (int) project.song.tracks.size()) { project.setCurrentTrack (i - 1); canvas.repaint(); }
        }, false);
    pair ("pistas.mover", "Mover la pista", "una más abajo", "una más arriba", true, [this] (int d)
    {
        const int to = project.currentTrack + d;
        if (to >= 0 && to < (int) project.song.tracks.size()) project.moveTrack (project.currentTrack, to);
    });
    edit ("pistas.duplicar", "Duplicar la pista", [this] { if (project.track() != nullptr) project.duplicateTrack (project.currentTrack, project.currentTrack + 1); });

    category = "Mezclador: Master";
    auto masterLevel = [&] (const char* id, const char* name, int which)
    {
        pair (id, name, "+5 %", "-5 %", false, [this, which, notice, percent, text = txt (name)] (int d)
        {
            auto& s = master.control (which);
            s.setValue (s.getValue() + 0.05 * d, juce::sendNotificationSync);
            notice (text + ": " + percent (s.getValue()));
        });
    };
    masterLevel ("master.volumen", "Volumen general", 0);
    masterLevel ("master.reverb", "Reverb general", 1);
    masterLevel ("master.chorus", "Chorus general", 2);
    view ("master.volumen_normal", "Volumen general: 100 %", [this] { master.control (0).setValue (1.0, juce::sendNotificationSync); });
    view ("master.fx", "Efectos del Master (menú o elegir uno)", [this] { showInsertMenuFor (AudioEngine::masterId, false); });

    //============================================================================== vista
    category = "Vista: tamaño y desplazamiento";
    pair ("vista.ancho", "Zoom a lo ancho de la partitura", "ampliar", "reducir", false, [this] (int d) { canvas.zoom (d > 0 ? 1.15 : 1.0 / 1.15, (float) canvas.getWidth() * 0.5f); });
    struct Z { const char* id; const char* name; const char* zone; };
    for (auto& z : { Z { "vista.partitura", "Tamaño de la partitura", "partitura" }, Z { "vista.mezclador", "Tamaño del mezclador", "mezclador" },
                     Z { "vista.barra", "Tamaño de los botones de arriba", "barra" }, Z { "vista.paleta", "Tamaño de la paleta", "paleta" } })
        pair (z.id, z.name, "más grande", "más pequeño", false, [this, zone = juce::String (z.zone), text = txt (z.name)] (int d)
        {
            setZoneZoom (zone, zoneZoom (zone) * (d > 0 ? 1.1 : 1.0 / 1.1));
            showZoomNotice (text, zoneZoom (zone));
            if (themeEditor != nullptr) themeEditor->refreshZooms();
        });
    pair ("vista.desplazar", "Mover la partitura en el tiempo", "hacia delante", "hacia atrás", false, [this] (int d) { canvas.scrollBy (0.15 * d); });
    pair ("vista.pagina", "Página", "la siguiente", "la anterior", false, [this] (int d) { canvas.scrollBy (0.8 * d); });
    command ("vista.tamanos_fabrica", cmdDefaultSizes, "Tamaños de fábrica");
    pair ("vista.tema", "Tema", "el siguiente", "el anterior", false, [this] (int d) { stepTheme (d); });

    //============================================================================== lo que está en los menús y en Configuración
    category = "Escuchar y sonido";
    command ("sonido.modo_escucha", cmdListenLock, "Modo escucha (candado), sí / no");
    command ("sonido.guardar_grabado", cmdKeepRendered, "Al guardar, grabar también cómo suena, sí / no");
    command ("sonido.dentro_ninguno", cmdCarryNone, "Sonidos dentro del archivo: ninguno");
    command ("sonido.dentro_usados", cmdCarryUsed, "Sonidos dentro del archivo: los que usa");
    command ("sonido.dentro_enteros", cmdCarryWhole, "Sonidos dentro del archivo: los SF2 enteros");
    command ("sonido.exportar_grabado", cmdExportRendered, "Guardar en MP3 el sonido grabado de la obra...");
    command ("sonido.de_grabacion", cmdSoundFromRecording, "Poner de sonido una grabación...");
    command ("sonido.tele", cmdCastToTv, "Sonido en la tele o en otro aparato...");
    command ("sonido.metronomo", cmdMetronomeSettings, "Ajustes del metrónomo...");
    command ("sonido.entrada_midi", cmdInputSettings, "Teclados MIDI: transposición y cuantizar al grabar...");
    command ("sonido.acentos", cmdMetricAccents, "Acentos del compás al tocar...");
    command ("sonido.dinamicas", cmdDynamicsBlend, "Cuánto mandan las dinámicas...");
    command ("sonido.lectura", cmdPlayingRead, "Lectura de lo tocado...");
    command ("sonido.al_apuntar", cmdSoundOnAim, "Al apuntar una nota nueva, oírla en cada altura, sí / no");
    command ("sonido.instrumento", cmdInstrumentChooser, "Elegir el instrumento de la pista...");

    view ("midi.aparatos", "Aparatos MIDI conectados y su actividad (menú de la barra de estado)", [this] { showMidiDevicesMenu(); });

    category = "Archivos y nube";
    view ("nube.compartir_trabajo", "Compartir este trabajo entre mis equipos, sí / no", [this] { toggleWorkSharing(); });
    command ("archivo.copias", cmdBackups, "Copias de seguridad...");
    command ("archivo.partitura_imagen", cmdImportScoreImage, "Leer una partitura de una imagen o un PDF...");
    command ("nube.mias", cmdLibraryMine, "Nube: mis obras...");
    command ("nube.cuenta", cmdCloudAccount, "Nube: mi cuenta...");
    command ("nube.memoria", cmdWorksCache, "Nube: obras guardadas en este equipo...");

    category = "Opciones";
    command ("opcion.cursor_sigue", cmdPlayFollowsEdit, "Al escribir, llevar el cursor de reproducción a la nota, sí / no");
    command ("opcion.portapapeles", cmdModernKeys, "Ctrl+X / C / V para cortar, copiar y pegar, sí / no");
    command ("opcion.agogica", cmdShowAgogics, "Indicaciones del tempo tocado, sí / no");
    command ("opcion.agogica_siempre", cmdAgogicTempoAlways, "Tempo de cada sección: verlo siempre");
    command ("opcion.agogica_pasar", cmdAgogicTempoHover, "Tempo de cada sección: verlo al pasar el ratón");
    command ("opcion.agogica_nunca", cmdAgogicTempoNever, "Tempo de cada sección: no verlo");
    command ("opcion.pegar_preguntar", cmdPasteAsk, "Al pegar sobre notas: preguntar");
    command ("opcion.pegar_encima", cmdPasteOver, "Al pegar sobre notas: encima");
    command ("opcion.pegar_nuevas", cmdPasteNew, "Al pegar sobre notas: en pistas nuevas");
    command ("opcion.pista_preguntar", cmdTrackCloseAsk, "Al cerrar una pista sin aplicar: preguntar");
    command ("opcion.pista_aplicar", cmdTrackCloseApply, "Al cerrar una pista sin aplicar: aplicarlo");
    command ("opcion.pista_descartar", cmdTrackCloseDiscard, "Al cerrar una pista sin aplicar: descartarlo");
    command ("opcion.paleta_figuras", cmdPaletteFigures, "Paleta: figuras siempre a la vista, sí / no");
    command ("opcion.tarjeta", cmdGpuDrawing, "Dibujar con la tarjeta gráfica, sí / no");
   #if JUCE_WASM
    command ("opcion.letras_navegador", cmdBrowserText, "Letras dibujadas por el navegador, sí / no");
   #endif
    view ("opcion.rueda", "Invertir la rueda al moverse por la obra, sí / no", [this] { project.options.wheelUpForward = ! project.options.wheelUpForward; saveOptions(); });
    view ("opcion.zoom_regla", "Invertir el zoom al arrastrar desde la regla, sí / no", [this] { project.options.rulerZoomInverted = ! project.options.rulerZoomInverted; saveOptions(); });

    category = "Abrir Configuración por...";
    for (auto& s : configSections())
        add ("configuracion." + s.id, s.title, [this, id = s.id] { showConfig (id); }, false);

    category = "Ayuda";
    command ("ayuda.registro", cmdShowLog, "Ver el archivo de registro");
    command ("ayuda.acerca", cmdAbout, "Acerca de...");
    command ("ayuda.kofi", cmdKofi, "Invitar a un café (Ko-fi)");
}

//==============================================================================
bool MainComponent::runMouseShortcut (int code, juce::ModifierKeys mods)
{
    const int flags = mods.getRawFlags() & (juce::ModifierKeys::shiftModifier | juce::ModifierKeys::ctrlModifier
                                            | juce::ModifierKeys::altModifier | juce::ModifierKeys::commandModifier);
    const auto* a = shortcuts.find (juce::KeyPress (code, juce::ModifierKeys (flags), 0));
    if (a == nullptr)
        return false;
    a->run();
    return true;
}

bool MainComponent::handleMouseShortcut (const juce::MouseEvent& e, const juce::MouseWheelDetails* wheel)
{
    // Lo del dedo no son atajos; y solo en la ventana principal (las muestras de otras ventanas también son partituras)
    if (e.source.isTouch() || e.eventComponent == nullptr || (e.eventComponent != this && ! isParentOf (e.eventComponent)))
        return false;
    const int code = mousekeys::codeFor (e, wheel);
    if (code == 0)
        return false;
    // Lo mismo llega a varios (quien está debajo, los que lo contienen): se hace una vez
    if (e.eventTime == lastMouseShortcut && lastMouseShortcutWheel == (wheel != nullptr))
        return lastMouseShortcutRan;
    lastMouseShortcut = e.eventTime;
    lastMouseShortcutWheel = wheel != nullptr;
    lastMouseShortcutRan = false;
    const int flags = e.mods.getRawFlags() & (juce::ModifierKeys::shiftModifier | juce::ModifierKeys::ctrlModifier
                                              | juce::ModifierKeys::altModifier | juce::ModifierKeys::commandModifier);
    if (shortcuts.find (juce::KeyPress (code, juce::ModifierKeys (flags), 0)) == nullptr)
        return false;
    lastMouseShortcutRan = true;
    if (wheel != nullptr)
    {
        // Un panel táctil manda muchos trocitos (y sigue solo al soltar): un paso cada tanto
        if (wheel->isInertial)
            return true;
        if (wheel->isSmooth)
        {
            const float d = std::abs (wheel->deltaX) > std::abs (wheel->deltaY) ? wheel->deltaX : wheel->deltaY;
            if (smoothWheel * d < 0.0f) smoothWheel = 0.0f;
            smoothWheel += d;
            if (std::abs (smoothWheel) < 0.12f)
                return true;
            smoothWheel = 0.0f;
        }
    }
    runMouseShortcut (code, e.mods);
    return true;
}
} // namespace ss
