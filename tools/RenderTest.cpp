// RenderTest.cpp
// Dibuja una partitura de ejemplo en un PNG, sin abrir ventanas. Sirve para comprobar
// el dibujo de la notación y las operaciones de edición desde la línea de comandos.
#include "../src/util/Seal.h"
#include "../src/util/FastBase64.h"
#include "../src/model/DynamicsFromPlaying.h"
#include "../src/model/TempoFromPlaying.h"
#include "audio/StreamAudio.h"
#include "transcribe/Transkun.h"
#include "transcribe/OnnxBackend.h"
#include "transcribe/PianoArrange.h"
#include "model/Project.h"
#include "model/SongIO.h"
#if __has_include(<valgrind/callgrind.h>)
 #include <valgrind/callgrind.h>
#else
 #define CALLGRIND_START_INSTRUMENTATION
 #define CALLGRIND_STOP_INSTRUMENTATION
#endif
#include "ui/ScoreCanvas.h"
#include "ui/PianoRoll.h"
#include "ui/Shortcuts.h"
#include "ui/Theme.h"
#include "audio/BasicSynth.h"
#include "audio/AudioExport.h"
#include "audio/RenderedPlayback.h"
#include "audio/RenderStream.h"
#include "model/SessionStream.h"
#include "transcribe/TempoFit.h"
#include "audio/SoundFromRecording.h"
#include "model/MusicXml.h"
#include "model/Agogics.h"
#include "net/CastServer.h"
#include <thread>
#include "audio/GmMap.h"
#include "ui/ScorePrint.h"
#include "model/Hyphenation.h"
#include "model/GeneralMidi.h"
#include <juce_gui_basics/juce_gui_basics.h>
#include "ui/UnsureReview.h"
#include "ui/IconSets.h"
#include "audio/Sampler.h"
#include "audio/AdditiveSynth.h"
#include "ui/AdditiveEditor.h"
#include "audio/Dx7Synth.h"
#include <iostream>
#include <set>

using namespace ss;

namespace
{
/** Separa la pista en una por instrumento, las junta, lo deshace todo, y lo deja separado: cada nota suena siempre con la misma fuerza. */
bool splitAndJoin (ss::Project& p, int index, const char* what)
{
    using namespace ss;
    if (p.song.tracks[(size_t) index].percussion == 0) return true;
    const auto forces = [&p]
    {
        std::map<uint32_t, int> out;
        for (auto& t : p.song.tracks)
        {
            const auto c = p.song.playContext (t);
            for (auto& n : t.notes) out[n.id] = p.song.playedVelocity (t, n, c);
        }
        return out;
    };
    int worst = 0;
    const auto same = [&worst] (const std::map<uint32_t, int>& a, const std::map<uint32_t, int>& b)
    {
        int off = a.size() == b.size() ? 0 : 1000;
        for (auto& [id, v] : a) if (auto it = b.find (id); it != b.end()) { if (const int e = std::abs (it->second - v); e > 0) { worst = juce::jmax (worst, e); if (e > 1) ++off; } } else ++off;
        return off;
    };
    const auto before = forces();
    const auto tracks = p.song.tracks.size();
    const auto id = p.song.tracks[(size_t) index].id;
    const int marks = (int) p.song.tracks[(size_t) index].marks.size();
    const auto ids = p.splitPercussion (index);
    if (ids.empty()) { std::cout << "  " << what << ": un solo instrumento" << std::endl; return true; }
    std::cout << "  " << what << " (" << marks << " marcas):";
    for (auto i : ids)
        if (auto* t = p.song.findTrack (i)) std::cout << " " << t->name << " " << t->notes.size() << (t->percussion == 1 ? "/1" : "/5") << " m" << t->marks.size() << ";";
    const int splitOff = same (before, forces());
    const auto apart = forces();
    std::vector<int> others;
    for (size_t i = 1; i < ids.size(); ++i) others.push_back (p.song.indexOfTrack (ids[i]));
    p.joinTracks (others, index);
    const int joinOff = same (before, forces());
    const bool one = p.song.tracks.size() == tracks && p.song.tracks[(size_t) index].id == id;
    const int marksAfter = (int) p.song.tracks[(size_t) index].marks.size();
    p.undo();
    const bool back = forces() == apart && p.song.tracks.size() == tracks + ids.size() - 1;
    p.undo();
    const bool start = forces() == before && p.song.tracks.size() == tracks;
    p.redo();
    const bool again = p.song.tracks.size() == tracks + ids.size() - 1 && p.song.tracks[(size_t) index + 1].id == ids[1];
    std::cout << " separadas distintas " << splitOff << ", unidas " << joinOff << " (lo mas, " << worst << "), marcas al unir " << marksAfter
              << (one ? "" : " NO UNA") << (back ? "" : " NO DESHACE") << (start ? "" : " NO VUELVE") << (again ? "" : " NO REHACE") << std::endl;
    return splitOff == 0 && joinOff == 0 && one && back && start && again;
}
} // namespace

int main (int argc, char** argv)
{
    io::drumsApart() = std::getenv ("RENDERTEST_BATERIA_SEPARADA") != nullptr; // (se prueba aparte)
    // Diagnóstico: RENDERTEST_PARTITURA=obra.mid|.session|.musicxml dibuja sus pentagramas en el PNG y sale
    // (RENDERTEST_COMPAS: desde qué compás; RENDERTEST_ZOOM: tamaño)
    if (auto* path = std::getenv ("RENDERTEST_PARTITURA"); path != nullptr && argc > 1)
    {
        juce::ScopedJuceInitialiser_GUI init;
        Project project;
        juce::String error;
        const juce::File f (path);
        const bool ok = f.hasFileExtension ("mid") ? io::importMidi (f, project.song, error)
                      : io::isMusicXmlFile (f) ? io::importMusicXml (f, project.song, error) : io::loadProject (f, project.song, error);
        if (! ok) { std::cout << error << std::endl; return 1; }
        if (std::getenv ("RENDERTEST_SOLO_PERCUSION") != nullptr)
            project.song.tracks.erase (std::remove_if (project.song.tracks.begin(), project.song.tracks.end(),
                                                       [] (const Track& t) { return t.percussion == 0; }), project.song.tracks.end());
        if (std::getenv ("RENDERTEST_SEPARAR") != nullptr)
            for (int i = (int) project.song.tracks.size(); --i >= 0;)
                splitAndJoin (project, i, juce::String (project.song.tracks[(size_t) i].name).toRawUTF8());
        MusicFont font;
        ScoreCanvas canvas (project, font);
        if (auto* z = std::getenv ("RENDERTEST_ZOOM")) canvas.setScoreZoom (juce::String (z).getDoubleValue());
        canvas.setSize (1500, canvas.totalHeight());
        const int from = std::getenv ("RENDERTEST_COMPAS") != nullptr ? std::atoi (std::getenv ("RENDERTEST_COMPAS")) - 1 : 0;
        canvas.pxPerTick = 0.17;
        canvas.scrollTick = project.song.measureStart (from);
        juce::Image image (juce::Image::ARGB, canvas.getWidth(), juce::jmin (3000, canvas.getHeight()), true);
        {
            juce::Graphics g (image);
            canvas.paintEntireComponent (g, false);
        }
        const juce::File out = juce::File::getCurrentWorkingDirectory().getChildFile (juce::String (argv[1]));
        out.deleteFile();
        juce::FileOutputStream stream (out);
        juce::PNGImageFormat().writeImageToStream (image, stream);
        for (auto& t : project.song.tracks)
            std::cout << t.name << ": canal " << t.channel << ", percusion " << t.percussion << ", notas " << t.notes.size() << std::endl;
        return 0;
    }

    // Diagnóstico: RENDERTEST_MIDI=archivo.mid imprime las notas largas de cada pista y sale
    if (auto* path = std::getenv ("RENDERTEST_MIDI"))
    {
        juce::ScopedJuceInitialiser_GUI init;
        ss::Song song;
        juce::String error;
        if (auto* lv = std::getenv ("RENDERTEST_LEVEL")) ss::io::readingDefaults().level = std::atoi (lv);
        if (auto* kp = std::getenv ("RENDERTEST_KEEP")) ss::io::readingDefaults().keep = std::atoi (kp);
        if (! ss::io::importMidi (juce::File (path), song, error)) { std::cout << error << std::endl; return 1; }
        for (auto& t : song.tracks)
        {
            int longOnes = 0, maxLen = 0;
            for (auto& n : t.notes) { maxLen = std::max (maxLen, n.length); if (n.length >= 3840) ++longOnes; }
            int dyn = 0, hp = 0, acc = 0;
            for (auto& m : t.marks)
            {
                if (m.type == Mark::Type::Dynamic) ++dyn;
                if (m.type == Mark::Type::Crescendo || m.type == Mark::Type::Decrescendo) ++hp;
            }
            for (auto& n : t.notes) if ((n.articulation & (art::Accent | art::Marcato)) != 0) ++acc;
            std::cout << t.name << ": " << t.notes.size() << " notas, >= 2 compases: " << longOnes << ", la más larga: " << maxLen
                      << "; dinamicas leidas: " << dyn << ", reguladores " << hp << ", acentos " << acc << std::endl;
        }
        {
            const auto l = ss::dynamicsFromPlaying::loss (song);
            std::cout << "nivel " << song.reading.level << " conserva " << song.reading.keep << ": " << l.dynamics << " dinamicas, " << l.hairpins
                      << " reguladores (extra " << l.extras << "); pedales " << l.pedals << " (extra " << l.extraPedals << "); distintas " << l.changed << " / " << l.notes << ", media " << l.meanPercent << " %, max " << l.maxPercent << " %" << std::endl;
        }
        {
            const auto l = ss::tempoFromPlaying::loss (song);
            std::cout << "tempo: " << (l.has ? "" : "(sin tempo tocado) ") << l.marks << " simbolos (extra " << l.extras << "), max " << l.maxPercent
                      << " %, dura " << l.secondsNow << " s (original " << l.secondsOriginal << " s)" << std::endl;
            for (auto& m : song.tempoMarks)
                std::cout << "   c." << song.measureAt (m.tick) + 1 << " " << (m.kind == 0 ? "tempo " + juce::String (m.bpm, 1) : m.kind == 4 ? juce::String ("calderon") : m.text)
                          << (m.length > 0 ? " (" + juce::String (m.length / 480.0, 1) + " negras, x" + juce::String (m.amount, 2) + ")" : juce::String())
                          << (m.extra ? " [extra]" : "") << (m.showOnly ? " [solo representa]" : "") << std::endl;
        }
        if (auto* out = std::getenv ("RENDERTEST_MIDI_OUT"))
            ss::io::exportMidi (song, juce::File (out), error);
        return 0;
    }

    juce::ScopedJuceInitialiser_GUI init;
    const juce::File out (argc > 1 ? argv[1] : "render.png");

    Project project;
    project.song.keyFifths = 1; // Sol mayor
    auto& melody = project.song.addTrack (txt ("Melodía"), Clef::Treble);
    auto& bass = project.song.addTrack ("Bajo", Clef::Bass);
    juce::ignoreUnused (melody, bass);

    // Pista 0 (piano, gran pentagrama): escribimos con el "teclado" igual que lo haría el usuario.
    project.currentTrack = 0;
    project.setDuration (kPPQ);
    for (int letter : { 4, 3, 2, 1 })          // G F(#) E D (negras)
        project.enterLetter (letter, false);
    project.setDuration (kPPQ / 2);
    for (int letter : { 0, 1, 2, 3 })          // corcheas
        project.enterLetter (letter, false);
    project.setDuration (kPPQ * 2);
    project.enterLetter (4, false);            // blanca G
    project.enterLetter (2, true);             // + acorde
    project.enterLetter (6, true);
    project.toggleDot();
    project.setDuration (kPPQ);
    project.enterLetter (3, false);            // negra con puntillo
    project.toggleDot();
    project.setDuration (kPPQ / 2);
    project.pendingAccidental = -1;
    project.enterLetter (3, false);            // F natural→bemol... (prueba de alteración)
    project.insertNote (0, 0, 43, kPPQ * 4, 0, true);   // redonda en la clave de fa
    project.insertNote (0, kPPQ * 4, 48, kPPQ * 2, 0, true);
    project.insertNote (0, kPPQ * 6, 50, kPPQ * 2, 0, true);

    // Tresillos y semicorcheas en la melodía
    project.currentTrack = 1;
    project.cursorTick = 0;
    project.toggleTriplet();
    project.setDuration (kPPQ / 2);
    for (int letter : { 0, 2, 4 })
        project.enterLetter (letter, false);
    project.toggleTriplet();
    project.setDuration (kPPQ / 4);
    for (int letter : { 5, 6, 0, 1 })
        project.enterLetter (letter, false);
    project.setDuration (kPPQ / 8);
    project.enterLetter (2, false);
    project.enterLetter (3, false);
    project.setDuration (kPPQ);
    project.enterRest();
    project.enterLetter (2, false);

    project.currentTrack = 2;
    project.cursorTick = 0;
    project.lastPitch = 43;
    project.setDuration (kPPQ * 2);
    for (int letter : { 4, 0, 3, 4 })
        project.enterLetter (letter, false);

    project.currentTrack = 0;
    project.selection.clear();
    project.selectNotesAt (0, kPPQ * 4, kPPQ * 4 + 1);

    // Ida y vuelta por los formatos de archivo
    juce::String error;
    const auto tmp = juce::File::getSpecialLocation (juce::File::tempDirectory);
    Song reloaded;
    const bool okProject = io::saveProject (project.song, tmp.getChildFile ("t.sesion"), error)
                        && io::loadProject (tmp.getChildFile ("t.sesion"), reloaded, error);
    {   // tempo y velocidad de reproducción: se guardan y se recuperan
        Song a = project.song, b;
        a.tempo = 137.5;
        a.playbackScale = 0.8;
        const bool ok = io::saveProject (a, tmp.getChildFile ("tempo.session"), error)
                     && io::loadProject (tmp.getChildFile ("tempo.session"), b, error)
                     && std::abs (b.tempo - 137.5) < 1e-9 && std::abs (b.playbackScale - 0.8) < 1e-9;
        std::cout << "tempo guardado y recuperado: " << (ok ? "ok" : "FALLO") << std::endl;
    }
    {   // la entrada MIDI de cada pista (sus teclados), se guarda y se recupera
        Song a = project.song, b;
        if (! a.tracks.empty())
            a.tracks[0].midiInputs = { "SMK25II", "nanoKEY2 & co <1>" };
        const bool ok = ! a.tracks.empty() && io::saveProject (a, tmp.getChildFile ("entrada.session"), error)
                     && io::loadProject (tmp.getChildFile ("entrada.session"), b, error)
                     && b.tracks[0].midiInputs == a.tracks[0].midiInputs
                     && (b.tracks.size() < 2 || b.tracks[1].midiInputs.isEmpty());
        std::cout << "entrada MIDI de la pista guardada y recuperada: " << (ok ? "ok" : "FALLO") << std::endl;
    }
    {   // proyectos guardados con el nombre anterior del programa (raíz "ScoreSession")
        auto f = tmp.getChildFile ("t.sesion");
        f.replaceWithText (f.loadFileAsString().replace ("<MIDIScoreRecordingSession", "<ScoreSession")
                                              .replace ("</MIDIScoreRecordingSession>", "</ScoreSession>"));
        Song old;
        std::cout << "proyecto con el nombre anterior: "
                  << (io::loadProject (f, old, error) && old.tracks.size() == reloaded.tracks.size() ? "ok" : "FALLO") << std::endl;
    }
    Song imported;
    const bool okMidi = io::exportMidi (project.song, tmp.getChildFile ("t.mid"), error)
                     && io::importMidi (tmp.getChildFile ("t.mid"), imported, error);

    size_t originalNotes = 0, reloadedNotes = 0, importedNotes = 0;
    for (auto& t : project.song.tracks) originalNotes += t.notes.size();
    for (auto& t : reloaded.tracks) reloadedNotes += t.notes.size();
    for (auto& t : imported.tracks) importedNotes += t.notes.size();
    std::cout << "notas: " << originalNotes << "  proyecto: " << reloadedNotes << (okProject ? " ok" : " FALLO")
              << "  midi: " << importedNotes << (okMidi ? " ok" : " FALLO") << " " << error << std::endl;
    {
        // Al abrir un MIDI, cada pista con notas queda con su referencia (64: el matiz neutro) y se guarda en la sesión
        bool refs = okMidi;
        for (auto& t : imported.tracks)
            if (! t.notes.empty() && t.referenceVelocity != 1024)
                refs = false; // (con la lectura activada, que es como viene)
        imported.dynamicsNuance = 30;
        if (! imported.tracks.empty()) imported.tracks[0].referenceVelocity = 77;
        Song back;
        const auto f2 = tmp.getChildFile ("ref.session");
        refs = refs && io::saveProject (imported, f2, error) && io::loadProject (f2, back, error)
               && back.dynamicsNuance == 30 && ! back.tracks.empty() && back.tracks[0].referenceVelocity == 77;
        std::cout << "referencia sacada del MIDI y guardada: " << (refs ? "ok" : "FALLO") << std::endl;
    }
    {
        // Dinámicas leídas de lo tocado: un crescendo, un tramo suave con un acento, un salto a ff, un
        // diminuendo y acordes; al abrir el MIDI salen las marcas y todo suena exactamente igual
        Song played;
        played.addTrack ("Tocada", Clef::Treble);
        auto& pt = played.tracks[0];
        std::vector<int> vel;
        for (int i = 0; i < 16; ++i) vel.push_back (30 + i * 5);                    // crescendo 30 → 105
        for (int i = 0; i < 16; ++i) vel.push_back (i == 7 ? 92 : 48 + (i % 3));    // p con un acento
        for (int i = 0; i < 12; ++i) vel.push_back (108 + (i % 2) * 4);             // ff
        for (int i = 0; i < 16; ++i) vel.push_back (110 - i * 5);                   // diminuendo
        for (int i = 0; i < 8; ++i) vel.push_back (3 + i * 17);                     // extremos (3 ... 122; 1 y 2 no llegan: ppp con el matiz más suave da 3)
        int tick = 0;
        for (size_t i = 0; i < vel.size(); ++i)
        {
            Note n; n.id = played.newId(); n.start = tick; n.length = kPPQ / 2; n.pitch = 60 + (int) (i % 12); n.velocity = vel[i];
            pt.notes.push_back (n);
            if (i % 5 == 0) { Note c = n; c.id = played.newId(); c.pitch -= 12; c.velocity = juce::jmax (3, vel[i] - 15); pt.notes.push_back (c); }
            tick += kPPQ / 2;
        }
        pt.sortNotes();
        Song back;
        juce::String err;
        io::readingDefaults() = PlayingRead();
        io::readingDefaults().level = 3;
        const auto mf = tmp.getChildFile ("tocada.mid");
        bool ok = io::exportMidi (played, mf, err) && io::importMidi (mf, back, err) && ! back.tracks.empty();
        int exact = 0, total = 0, dyn = 0, hp = 0, acc = 0;
        if (ok)
        {
            auto& bt = back.tracks[0];
            const auto ctx = back.playContext (bt);
            std::vector<std::pair<int, int>> want, got;
            for (auto& n : pt.notes) want.push_back ({ n.start * 1000 + n.pitch, n.velocity });
            for (auto& n : bt.notes) got.push_back ({ n.start * 1000 + n.pitch, back.playedVelocity (bt, n, ctx) });
            std::sort (want.begin(), want.end());
            std::sort (got.begin(), got.end());
            total = (int) want.size();
            for (size_t i = 0; i < want.size() && i < got.size(); ++i)
                if (want[i] == got[i]) ++exact;
                else std::cout << "  no exacta: nota " << (want[i].first / 1000) / (kPPQ / 2) << " quiere " << want[i].second << " suena " << got[i].second << std::endl;
            for (auto& m : bt.marks)
            {
                if (m.type == Mark::Type::Dynamic) ++dyn;
                if (m.type == Mark::Type::Crescendo || m.type == Mark::Type::Decrescendo) ++hp;
            }
            for (auto& n : bt.notes) if ((n.articulation & (art::Accent | art::Marcato)) != 0) ++acc;
            std::cout << "  dinamicas leidas: " << dyn << " dinamicas, " << hp << " reguladores, " << acc << " acentos; exactas "
                      << exact << " / " << total << std::endl;
            juce::String line;
            for (auto& m : bt.marks)
                line << (m.type == Mark::Type::Dynamic ? juce::String (kDynamics[m.value].name)
                         : m.type == Mark::Type::Crescendo ? juce::String ("<") : juce::String (">")) << "@" << (m.tick / (kPPQ / 2)) << " ";
            std::cout << "  " << line << std::endl;
        }
        if (ok)
        {
            // Con efecto / solo representa: al cambiarlo nada suena distinto; al cambiar la dinámica que solo
            // representaba, pasa a mandar y se oye; volver a leer con otro detalle parte del original
            Project pr;
            pr.setSong (std::move (back), juce::File());
            auto& bt = pr.song.tracks[0];
            const auto before = dynamicsFromPlaying::sounding (pr.song, bt);
            uint32_t id = 0; int value = 0;
            for (auto& m : bt.marks) if (m.type == Mark::Type::Dynamic && id == 0) { id = m.id; value = m.value; }
            pr.setMarkEffect (0, id, false);
            const bool same1 = dynamicsFromPlaying::sounding (pr.song, pr.song.tracks[0]) == before && pr.findMark (0, id)->showOnly;
            pr.changeMark (0, id, Mark::Type::Dynamic, value == 7 ? 6 : value + 1);
            const bool woke = ! pr.findMark (0, id)->showOnly && dynamicsFromPlaying::sounding (pr.song, pr.song.tracks[0]) != before;
            PlayingRead partial; partial.level = 2;
            dynamicsFromPlaying::apply (pr.song, pr.song.tracks[0], partial);
            const auto lossPartial = dynamicsFromPlaying::loss (pr.song);
            bool extrasOnlyShow = true;
            for (auto& m : pr.song.tracks[0].marks) if (m.extra != m.showOnly) extrasOnlyShow = false;
            PlayingRead only; only.level = 1;
            dynamicsFromPlaying::apply (pr.song, pr.song.tracks[0], only);
            const auto lossOnly = dynamicsFromPlaying::loss (pr.song);
            PlayingRead clean; clean.level = 3; clean.keep = 0;
            dynamicsFromPlaying::apply (pr.song, pr.song.tracks[0], clean);
            const auto lossClean = dynamicsFromPlaying::loss (pr.song);
            PlayingRead off; off.level = 0;
            dynamicsFromPlaying::apply (pr.song, pr.song.tracks[0], off);
            const auto lossUndo = dynamicsFromPlaying::loss (pr.song);
            std::cout << "  parcial: " << lossPartial.dynamics + lossPartial.hairpins - lossPartial.extras << " normales, " << lossPartial.extras
                      << " extra, distintas " << lossPartial.changed << " (max " << lossPartial.maxPercent << " %); solo simbolos: media "
                      << lossClean.meanPercent << " %" << std::endl;
            std::cout << "simbolo con efecto / solo representa: " << (same1 && woke ? "ok" : "FALLO") << std::endl;
            std::cout << "lectura: parcial, sin mandar, solo simbolos y quitar: "
                      << (extrasOnlyShow && lossPartial.extras > 0 && lossPartial.maxPercent < 12.0 && lossOnly.changed == 0 && lossOnly.dynamics > 0
                          && lossClean.changed > 0 && lossUndo.changed == 0 && lossUndo.dynamics == 0 ? "ok" : "FALLO") << std::endl;
            io::readingDefaults() = PlayingRead();
        }
        std::cout << "dinamicas leidas del MIDI, sonando exactamente igual: "
                  << (ok && total > 0 && exact >= total - 2 && (dyn >= 4 && hp >= 2 && acc >= 1) ? "ok" : "FALLO") << std::endl;
    }
    {
        // El tempo de lo tocado, leído: suena igual; el símbolo que manda mueve su sección con su rubato
        using namespace ss;
        Project pr;
        auto& song = pr.song;
        song.tracks.emplace_back();
        song.tracks[0].id = song.newId();
        for (int b = 0; b < 4 * 48; ++b)
        {
            Note n; n.id = song.newId(); n.start = b * kPPQ; n.length = kPPQ; n.pitch = 60; n.velocity = 70;
            song.tracks[0].notes.push_back (n);
        }
        auto played = [] (int b)
        {
            const int measure = b / 4;
            double bpm = measure < 24 ? 100.0 : 140.0;
            if (measure >= 12 && measure < 16) bpm *= 1.0 - 0.45 * (b - 48) / 16.0; // un rit. de cuatro compases
            return bpm * (1.0 + 0.03 * std::sin (b * 1.7));                           // y el rubato de cada pulso
        };
        song.tempo = played (0);
        for (int b = 1; b < 4 * 48; ++b)
            song.tempoChanges[b * kPPQ] = { played (b), false };
        PlayingRead rd; rd.level = 2;
        song.reading = rd;
        tempoFromPlaying::apply (song, rd);
        const auto l2 = tempoFromPlaying::loss (song);
        int tempos = 0, rits = 0; uint32_t firstTempo = 0, rit = 0;
        for (auto& m : song.tempoMarks)
        {
            if (m.kind == (int) agogics::Mark::Tempo) { ++tempos; if (firstTempo == 0) firstTempo = m.id; }
            if (m.kind == (int) agogics::Mark::Rit && ! m.extra) { ++rits; rit = m.id; }
        }
        std::cout << "  tempo leido: " << l2.marks << " simbolos (" << tempos << " tempos, " << rits << " rit. normales), max " << l2.maxPercent << " %" << std::endl;
        // Que mande o no: suena igual
        pr.setTempoMarkEffect (rit, false);
        const auto lOff = tempoFromPlaying::loss (song);
        pr.setTempoMarkEffect (rit, true);
        const auto lOn = tempoFromPlaying::loss (song);
        // Cambiar el ♩= de la primera sección: todo lo suyo, en la misma proporción; la otra sección, igual
        double before = 0.0;
        for (auto& m : song.tempoMarks) if (m.id == firstTempo) before = m.bpm;
        const double a1 = song.tempoAt (5 * kPPQ), a2 = song.tempoAt (30 * 4 * kPPQ);
        for (int k = 0; k < 10; ++k) pr.changeTempoMark (firstTempo, 1);
        double after = 0.0;
        for (auto& m : song.tempoMarks) if (m.id == firstTempo) after = m.bpm;
        const bool moved = std::abs (song.tempoAt (5 * kPPQ) / a1 - after / before) < 0.001 && std::abs (song.tempoAt (30 * 4 * kPPQ) - a2) < 0.001;
        // Nivel 1: nada manda, suena igual; nivel 0: como el original, sin símbolos
        rd.level = 1; song.reading = rd; tempoFromPlaying::apply (song, rd);
        const auto l1 = tempoFromPlaying::loss (song);
        rd.level = 0; song.reading = rd; tempoFromPlaying::apply (song, rd);
        const auto l0 = tempoFromPlaying::loss (song);
        std::cout << "tempo leido de lo tocado, sonando igual: "
                  << (l2.has && tempos >= 2 && rits >= 1 && l2.maxPercent < 0.001 && lOff.maxPercent < 0.001 && lOn.maxPercent < 0.001 && moved
                      && l1.maxPercent < 0.001 && l1.marks > 0 && l0.maxPercent < 0.001 && l0.marks == 0 ? "ok" : "FALLO") << std::endl;
    }

    // Deshacer / rehacer
    const auto before = project.song.tracks[0].notes.size();
    project.deleteSelection();
    project.undo();
    std::cout << "deshacer: " << (project.song.tracks[0].notes.size() == before ? "ok" : "FALLO") << std::endl;
    project.selectNotesAt (0, kPPQ * 4, kPPQ * 4 + 1);

    // Operaciones de los menús Pista y Música, con deshacer
    if (juce::SystemStats::getEnvironmentVariable ("MSRS_TEXTURAS", {}).isNotEmpty())
    {
        // Hoja con todas las texturas (sobre gris), para verlas: MSRS_TEXTURAS=/ruta.png
        const int cell = 200, cols = 7, rows = (style::Shape::numTextures + cols - 1) / cols;
        juce::Image sheet (juce::Image::RGB, cols * cell, rows * (cell + 18), true);
        juce::Graphics g (sheet);
        for (int k = 1; k < style::Shape::customTexture; ++k)
        {
            const juce::Rectangle<int> r ((k % cols) * cell, (k / cols) * (cell + 18), cell - 4, cell);
            g.setColour (juce::Colour (0xff9a8f80));
            g.fillRect (r);
            g.setTiledImageFill (style::textureImage (k), r.getX(), r.getY(), 1.0f);
            g.fillRect (r);
            g.setColour (juce::Colours::white);
            g.setFont (juce::FontOptions (12.0f));
            g.drawText (juce::String (k) + " " + style::textureId (k), r.getX(), r.getBottom(), cell, 16, juce::Justification::left);
        }
        juce::File f (juce::SystemStats::getEnvironmentVariable ("MSRS_TEXTURAS", {}));
        f.deleteFile();
        juce::FileOutputStream os (f);
        juce::PNGImageFormat().writeImageToStream (sheet, os);
    }

    {
        // Sonido grabado: el MP3 no se adelanta ni se retrasa (un golpe en la muestra 30000 sale en la 30000)
        auto check = [] (bool ok, const std::string& what) { std::cout << what << ": " << (ok ? "ok" : "FALLO") << std::endl; };
        for (double rate : { 48000.0, 44100.0 })
        {
            const int n = (int) rate * 2;
            std::vector<float> l ((size_t) n, 0.0f), r ((size_t) n, 0.0f);
            for (int i = 0; i < 40; ++i) l[(size_t) (30000 + i)] = r[(size_t) (30000 + i)] = (i % 2 ? -0.9f : 0.9f) * (1.0f - i / 40.0f);
            auto src = std::make_shared<RenderedSound>();
            juce::String encError;
            const bool encoded = rendered::encode (l.data(), r.data(), n, rate, src->mp3, encError);
            src->sampleRate = rate;
            src->delay = rendered::mp3Delay();
            src->ticks = { 0.0, 1.0 };
            for (double device : { rate, rate > 46000.0 ? 44100.0 : 48000.0 })
            {
                auto pb = rendered::decode (src, device);
                int best = -1; float peak = 0;
                if (pb != nullptr)
                    for (size_t i = 0; i < pb->frames.size() / 2; ++i)
                        if (std::abs ((float) pb->frames[i * 2]) > peak) { peak = std::abs ((float) pb->frames[i * 2]); best = (int) i; }
                const int want = (int) std::lround (30000 * device / rate);
                if (juce::SystemStats::getEnvironmentVariable ("MSRS_JUNTAS", {}).isNotEmpty())
                    std::cout << "mp3 " << rate << " -> " << device << ": golpe en " << best << " (esperado " << want << ")" << std::endl;
                // 12 muestras: un cuarto de milisegundo (el cambio de frecuencia retrasa un poquito)
                check (encoded && pb != nullptr && std::abs (best - want) <= 12,
                       "sonido grabado a tiempo (" + std::to_string ((int) rate) + " Hz, tarjeta a " + std::to_string ((int) device) + ")");
            }
        }
        // Escuchar en Explorar: el MP3 decodificado a trozos mientras llega suena igual (y a la vez) que entero
        {
            juce::Random rnd (7);
            for (double rate : { 48000.0, 44100.0 })
            {
                const int n = (int) rate * 3;
                std::vector<float> l ((size_t) n), r ((size_t) n);
                for (int i = 0; i < n; ++i)
                {
                    const double t = i / rate;
                    l[(size_t) i] = (float) (0.3 * std::sin (t * 2.0 * juce::MathConstants<double>::pi * 440.0) + 0.15 * std::sin (t * 2.0 * juce::MathConstants<double>::pi * 1234.5));
                    r[(size_t) i] = (float) (0.3 * std::sin (t * 2.0 * juce::MathConstants<double>::pi * (660.0 + 200.0 * t)));
                }
                for (int i = 0; i < 40; ++i) l[(size_t) (60000 + i)] += (i % 2 ? -0.5f : 0.5f);
                auto src = std::make_shared<RenderedSound>();
                juce::String encError;
                rendered::encode (l.data(), r.data(), n, rate, src->mp3, encError);
                src->sampleRate = rate;
                src->delay = rendered::mp3Delay();
                src->block = 512;
                src->ticks.assign ((size_t) (n + 511) / 512, 0.0);
                for (double device : { rate, rate > 46000.0 ? 44100.0 : 48000.0 })
                {
                    auto whole = rendered::decode (src, device);
                    auto meta = std::make_shared<RenderedSound> (*src);
                    meta->mp3.reset();
                    rendered::StreamDecoder sd (meta, device);
                    const auto* bytes = static_cast<const uint8_t*> (src->mp3.getData());
                    for (size_t at = 0; at < src->mp3.getSize();)
                    {
                        const size_t k = juce::jmin (src->mp3.getSize() - at, (size_t) (300 + rnd.nextInt (9000)));
                        sd.add (bytes + at, k);
                        at += k;
                        if (rnd.nextInt (4) == 0) juce::Thread::sleep (1);
                    }
                    sd.finish();
                    for (int w = 0; w < 1000 && ! sd.complete(); ++w) juce::Thread::sleep (10);
                    const auto pb = sd.playback();
                    int bestOff = 99999;
                    double bestErr = 1.0e300, energy = 0.0;
                    const juce::int64 from = 8000, len = 40000;
                    const bool enough = whole != nullptr && sd.complete() && (juce::int64) whole->frames.size() / 2 > from + len + 3000
                                        && pb->framesReady() > from + len + 3000;
                    if (enough)
                    {
                        for (juce::int64 i = from; i < from + len; ++i) energy += std::pow ((double) whole->frames[(size_t) i * 2], 2.0);
                        for (int off = -2000; off <= 2000; ++off)
                        {
                            double err = 0.0;
                            for (juce::int64 i = from; i < from + len && err < bestErr; i += 3)
                                err += std::pow ((double) whole->frames[(size_t) i * 2] - (double) pb->frames[(size_t) (i + off) * 2], 2.0);
                            if (err < bestErr) { bestErr = err; bestOff = off; }
                        }
                    }
                    const double rel = enough ? std::sqrt (bestErr * 3.0 / juce::jmax (1.0, energy)) : 1.0;
                    const auto lenDiff = enough ? (juce::int64) whole->frames.size() / 2 - pb->framesReady() : 0;
                    if (juce::SystemStats::getEnvironmentVariable ("MSRS_JUNTAS", {}).isNotEmpty() || bestOff != 0 || rel > 0.01)
                        std::cout << "mp3 a trozos " << rate << " -> " << device << ": desfase " << bestOff << ", diferencia " << rel
                                  << ", largo entero-trozos " << lenDiff << std::endl;
                    check (enough && bestOff == 0 && rel < 0.01 && std::abs (lenDiff) < 2000,
                           "sonido grabado a trozos, igual que entero (" + std::to_string ((int) rate) + " Hz, tarjeta a " + std::to_string ((int) device) + ")");
                }
            }
        }
        // La huella de lo que suena sobrevive a guardar y abrir; cambiar una nota la cambia; el nombre, no
        Song song = project.song;
        std::vector<uint32_t> ids;
        for (auto& t : song.tracks) ids.push_back (t.id);
        auto snd = std::make_shared<RenderedSound>();
        snd->tracks = ids;
        snd->signature = soundSignature (song, ids);
        snd->ticks = { 0.0, 10.0, 20.0 };
        snd->block = 512;
        snd->mp3.append ("abc", 3);
        song.rendered = snd;
        check (song.renderedValid(), "sonido grabado: vale recién hecho");
        const auto f = juce::File::createTempFile (".session");
        juce::String ioError;
        Song back;
        song.themeJson = "{\"nombre\": \"Tema de prueba <con> &amp; cosas\"}";
        {
            // Un MP3 de verdad (algo largo), para leerlo a trozos
            juce::MemoryBlock big;
            juce::Random rnd (3);
            for (int i = 0; i < 300000; ++i) { const auto b = (uint8_t) rnd.nextInt (256); big.append (&b, 1); }
            auto withBig = std::make_shared<RenderedSound> (*snd);
            withBig->mp3 = big;
            song.rendered = withBig;
        }
        const bool io = io::saveProject (song, f, ioError) && io::loadProject (f, back, ioError);
        {
            // Escuchar en Explorar: el .session leído a trozos mientras llega (partitura y tema antes que el sonido)
            juce::MemoryBlock all;
            f.loadFileAsData (all);
            io::SessionStream ss;
            juce::MemoryBlock mp3;
            juce::Random rnd (11);
            bool scoreBeforeAudio = false;
            size_t got = 0, themeAt = 0;
            const auto* p = static_cast<const char*> (all.getData());
            for (size_t at = 0; at < all.getSize();)
            {
                const size_t k = juce::jmin (all.getSize() - at, (size_t) (1 + rnd.nextInt (5000)));
                const auto before = mp3.getSize();
                const auto news = ss.add (p + at, k, [&mp3] (const void* d, size_t n) { mp3.append (d, n); });
                if (news.score) scoreBeforeAudio = before == 0 && ss.score().themeJson == song.themeJson;
                got += k;
                if (themeAt == 0 && ss.themeJson().isNotEmpty()) themeAt = got;
                at += k;
            }
            ss.finish ([&mp3] (const void* d, size_t n) { mp3.append (d, n); });
            check (ss.hasScore() && ss.score().tracks.size() == song.tracks.size() && scoreBeforeAudio,
                   "obra a trozos: la partitura y su tema llegan antes que el sonido");
            check (ss.render() != nullptr && ss.renderValid() && ss.render()->ticks == song.rendered->ticks && mp3 == song.rendered->mp3,
                   "obra a trozos: su sonido grabado, igual y válido");
            check (ss.themeJson() == song.themeJson && themeAt > 0 && themeAt < (size_t) song.themeJson.getNumBytesAsUTF8() + 6000,
                   "obra a trozos: su tema llega lo primero");
        }
        f.deleteFile();
        song.rendered = snd;
        check (io && back.rendered != nullptr && back.renderedValid(), "sonido grabado: sigue valiendo al guardar y abrir");
        check (back.rendered != nullptr && std::abs (back.rendered->sampleAt (15.0) - 768.0) < 0.01, "sonido grabado: marcas de tiempo");
        back.addTrack ("nueva", Clef::Treble).notes.push_back ({});
        check (! back.renderedValid(), "sonido grabado: añadir una pista lo invalida (ya no es la obra que se grabó)");
        back.tracks.pop_back();
        check (back.renderedValid(), "sonido grabado: quitar la añadida lo devuelve");
        back.tracks[0].name = "otro nombre";
        check (back.renderedValid(), "sonido grabado: cambiar el nombre no lo invalida");
        if (! back.tracks[0].notes.empty()) back.tracks[0].notes[0].pitch += 1;
        check (! back.renderedValid(), "sonido grabado: cambiar una nota lo invalida");
        {
            // Una grabación de fuera (MuseScore, un intérprete): ni los instrumentos, ni la mezcla, ni corregir
            // una nota la invalidan (es lo que se grabó); cambiar los compases (una repetición), sí
            Song ext = project.song;
            auto rec = std::make_shared<RenderedSound>();
            rec->tracks = ids;
            rec->external = true;
            rec->signature = soundSignature (ext, ids, true);
            rec->ticks = { 0.0, 10.0, 20.0 };
            rec->block = 512;
            rec->mp3.append ("abc", 3);
            ext.rendered = rec;
            ext.tracks[0].volume *= 0.5f;
            ext.tracks[0].pluginXml = "<PLUGIN name=\"Otro\"/>";
            if (! ext.tracks[0].notes.empty()) ext.tracks[0].notes[0].pitch += 1;
            check (ext.renderedValid(), "grabación de fuera: instrumentos, mezcla y notas no la invalidan");
            // Guardada y abierta (aquí, con otra mezcla): sigue valiendo
            const auto g = juce::File::createTempFile (".session");
            Song reopened;
            const bool okIo = io::saveProject (ext, g, ioError) && io::loadProject (g, reopened, ioError);
            g.deleteFile();
            if (okIo && ! reopened.tracks.empty()) reopened.tracks[0].volume *= 0.3f;
            check (okIo && reopened.rendered != nullptr && reopened.rendered->external && reopened.renderedValid(),
                   "grabación de fuera: sigue valiendo al guardar y abrir");
            ext.barlines[2] = Barline::RepeatEnd;
            check (! ext.renderedValid(), "grabación de fuera: cambiar los compases (una repetición) la invalida");
        }
    }

    {
        // Mapa de tempo: segundos, MIDI de ida y vuelta (todos los cambios), sesión
        auto check = [] (bool ok, const std::string& what) { std::cout << what << ": " << (ok ? "ok" : "FALLO") << std::endl; };
        Song s;
        s.tempo = 60.0;                                   // negra = 1 s
        s.tempoChanges[kPPQ * 4] = { 120.0, true };       // desde el 5.º pulso, negra = 0,5 s
        s.tempoChanges[kPPQ * 8] = { 30.0, false };       // y luego negra = 2 s
        check (std::abs (s.secondsAt (kPPQ * 4) - 4.0) < 1e-9 && std::abs (s.secondsAt (kPPQ * 6) - 5.0) < 1e-9
                   && std::abs (s.secondsAt (kPPQ * 9) - 8.0) < 1e-9, "mapa de tempo: segundos");
        check (std::abs (s.tempoAt (kPPQ * 4 - 1) - 60.0) < 1e-9 && std::abs (s.tempoAt (kPPQ * 4) - 120.0) < 1e-9, "mapa de tempo: tempo en cada tick");
        auto& t = s.addTrack ("p", Clef::Treble);
        for (int i = 0; i < 12; ++i) { Note n; n.start = i * kPPQ; n.length = kPPQ / 2; n.pitch = 60 + i; t.notes.push_back (n); }
        const auto mid = juce::File::createTempFile (".mid"), ses = juce::File::createTempFile (".session");
        juce::String err;
        Song m, back;
        const bool okMidi = io::exportMidi (s, mid, err) && io::importMidi (mid, m, err);
        check (okMidi && std::abs (m.tempo - 60.0) < 0.01 && m.tempoChanges.size() == 2 && m.tempoChanges.count (kPPQ * 8) == 1
                   && std::abs (m.tempoChanges[kPPQ * 8].bpm - 30.0) < 0.01, "mapa de tempo: MIDI de ida y vuelta");
        const bool okSes = io::saveProject (s, ses, err) && io::loadProject (ses, back, err);
        check (okSes && back.tempoChanges.size() == 2 && ! back.tempoChanges[kPPQ * 8].written && back.tempoChanges[kPPQ * 4].written,
               "mapa de tempo: en la sesión (con lo que se ve y lo que no)");
        mid.deleteFile(); ses.deleteFile();
        {
            // Lo que se lee en el tempo tocado: 40 compases de 3/4 a ♩=120 con rubato pequeño (oculto); rit. en
            // los compases 9-10 (hasta ♩=70), a tempo en el 11; un calderón en el 16 (pulso 1, el triple); desde
            // el 24, otro tempo (♩=90)
            Song a;
            a.tempo = 120.0;
            a.timeSigNum = 3; a.timeSigDen = 4;
            auto& tr = a.addTrack ("p", Clef::Treble);
            const int bar = kPPQ * 3;
            for (int i = 0; i < 40 * 3; ++i) { Note n; n.start = i * kPPQ; n.length = kPPQ; n.pitch = 60 + i % 12; tr.notes.push_back (n); }
            juce::Random rnd (7);
            for (int i = 0; i < 40 * 3; ++i)
            {
                const int m = i / 3;
                double bpm = (m >= 23 ? 90.0 : 120.0) * (1.0 + (rnd.nextDouble() - 0.5) * 0.08);
                if (m == 8) bpm = 120.0 - (i % 3 + 1) * 12.0;
                if (m == 9) bpm = 80.0 - (i % 3) * 5.0;
                if (m == 15 && i % 3 == 0) bpm = 40.0;
                a.tempoChanges[i * kPPQ] = { bpm, false };
            }
            const auto marks = agogics::fromTempoMap (a);
            auto has = [&] (agogics::Mark::Kind k, int fromBar, int toBar, double bpm = 0.0)
            {
                for (auto& mk : marks)
                    if (mk.kind == k && mk.tick >= fromBar * bar && mk.tick < (toBar + 1) * bar
                        && (bpm <= 0.0 || std::abs (mk.bpm - bpm) < bpm * 0.08))
                        return true;
                return false;
            };
            check (has (agogics::Mark::Rit, 7, 8) && has (agogics::Mark::ATempo, 10, 11) && has (agogics::Mark::Fermata, 15, 15)
                       && has (agogics::Mark::Tempo, 0, 0, 120.0) && has (agogics::Mark::Tempo, 21, 24, 90.0) && marks.size() <= 7,
                   "tempo tocado: rit., a tempo, calderón y secciones (" + std::to_string (marks.size()) + " indicaciones)");
            Song plain;
            plain.tempo = 100.0;
            plain.addTrack ("p", Clef::Treble).notes.push_back ({});
            plain.tempoChanges[kPPQ * 8] = { 120.0, true };
            check (agogics::fromTempoMap (plain).empty(), "tempo tocado: con solo cambios escritos, nada");
        }
        // MusicXML: los instrumentos transpositores se guardan como suenan, y la percusión lleva su tecla
        {
            auto part = [] (const char* id, const char* transpose, int fifths, const char* note)
            {
                return juce::String ("<part id=\"") + id + "\"><measure number=\"1\"><attributes><divisions>1</divisions><key><fifths>" + juce::String (fifths)
                     + "</fifths></key><time><beats>4</beats><beat-type>4</beat-type></time>" + transpose + "</attributes><note>" + note
                     + "<duration>4</duration></note></measure></part>";
            };
            const juce::String xml = juce::String ("<?xml version=\"1.0\"?><score-partwise version=\"3.1\"><part-list>"
                "<score-part id=\"P1\"><part-name>Horn in F</part-name></score-part><score-part id=\"P2\"><part-name>Bass Clarinet</part-name></score-part>"
                "<score-part id=\"P3\"><part-name>Bass Drum</part-name><score-instrument id=\"P3-I37\"/><midi-instrument id=\"P3-I37\">"
                "<midi-channel>10</midi-channel><midi-unpitched>37</midi-unpitched></midi-instrument></score-part></part-list>")
                + part ("P1", "<transpose><diatonic>-4</diatonic><chromatic>-7</chromatic></transpose>", 1,
                        "<pitch><step>F</step><octave>4</octave></pitch>")
                + part ("P2", "<transpose><diatonic>-1</diatonic><chromatic>-2</chromatic><octave-change>-1</octave-change></transpose>", 2,
                        "<pitch><step>C</step><octave>4</octave></pitch>")
                + part ("P3", "", 0, "<unpitched/><instrument id=\"P3-I37\"/>") + "</score-partwise>";
            juce::TemporaryFile tf (".musicxml");
            tf.getFile().replaceWithText (xml);
            Song x;
            const bool read = io::importMusicXml (tf.getFile(), x, err) && x.tracks.size() == 3
                           && x.tracks[0].notes.size() == 1 && x.tracks[1].notes.size() == 1 && x.tracks[2].notes.size() == 1;
            check (read && x.keyFifths == 0 && x.tracks[0].notes[0].pitch == 58 && x.tracks[0].notes[0].spelling == -1
                        && x.tracks[1].notes[0].pitch == 46 && x.tracks[1].notes[0].spelling == -1
                        && x.tracks[2].notes[0].pitch == 36 && x.tracks[2].channel == 10,
                   "MusicXML: transpositores como suenan y percusion con su tecla");
        }
        // Un MIDI de verdad (MSRS_MIDI): su mapa de tempo
        const juce::File real (juce::SystemStats::getEnvironmentVariable ("MSRS_MIDI", {}));
        if (real.existsAsFile())
        {
            Song r;
            if (real.hasFileExtension ("mxl;musicxml;xml") ? io::importMusicXml (real, r, err) : io::importMidi (real, r, err))
            {
                std::cout << "MIDI " << real.getFileName() << ": tempo " << r.tempo << ", " << r.tempoChanges.size() << " cambios, "
                          << r.secondsAt (r.endTick()) << " s, " << r.tracks.size() << " pistas, " << r.numMeasures() << " compases" << std::endl;
                for (auto& [tk, c] : r.tempoChanges)
                    std::cout << "  " << r.formatPosition (tk) << " -> " << c.bpm << (c.written ? "" : " (no se ve)") << std::endl;
                const juce::File out (juce::SystemStats::getEnvironmentVariable ("MSRS_MIDI_SESION", {}));
                if (out != juce::File())
                {
                    r.keepRendered = true;
                    io::saveProject (r, out, err);
                }
            }
        }
    }

    if (auto* offSession = std::getenv ("MSRS_OFFSET_SESION"))
    {
        // Dónde empieza una grabación que sigue la partitura (MSRS_OFFSET_AUDIO)
        Song song;
        juce::String err;
        double offset = 0, conf = 0, secs = 0;
        const bool ok = io::loadProject (juce::File (juce::String (offSession)), song, err)
                     && soundrec::findOffset (song, juce::File (juce::String (std::getenv ("MSRS_OFFSET_AUDIO"))), offset, conf, secs, err);
        std::cout << "grabación sobre la partitura: " << (ok ? "ok" : "FALLO") << " " << err << " empieza a " << offset
                  << " s (claridad " << conf << "), dura " << secs << " s; la partitura " << soundrec::perfSecondsAt (song, song.endTick()) << " s" << std::endl;
    }
    if (auto* from = std::getenv ("MSRS_SONIDO_DE"))
    {
        // Una obra (MIDI, MusicXML o sesión) con una grabación como su sonido (como Archivo › Su sonido...)
        Song song;
        juce::String err;
        const juce::File f { juce::String (from) }, audio { juce::String (std::getenv ("MSRS_SONIDO_AUDIO")) };
        bool ok = f.hasFileExtension ("mxl;musicxml;xml") ? io::importMusicXml (f, song, err)
                : f.hasFileExtension ("mid;midi") ? io::importMidi (f, song, err) : io::loadProject (f, song, err);
        song.playbackScale = 1.0;
        std::vector<std::pair<double, double>> map;
        double quality = 0, secs = 0, onset = 0, conf = 0;
        ok = ok && soundrec::findWarp (song, audio, map, quality, secs, err);
        std::shared_ptr<RenderedSound> snd;
        if (ok)
        {
            std::vector<double> lead;
            for (auto& [a, b] : map) lead.push_back (b - a);
            std::sort (lead.begin(), lead.end());
            const double median = lead[lead.size() / 2], spread = lead[lead.size() * 9 / 10] - lead[lead.size() / 10];
            juce::String e2;
            const bool haveOnset = soundrec::findOffset (song, audio, onset, conf, secs, e2) && std::abs (onset - median) <= 0.25;
            std::cout << "su sonido: calidad " << quality << ", separación " << spread << " s, mediana " << median << ", ataques " << onset << std::endl;
            if (spread <= 0.25) snd = soundrec::build (song, audio, haveOnset ? onset : median, err);
            else
            {
                if (haveOnset) for (auto& m : map) m.second += onset - median;
                snd = soundrec::build (song, audio, map, err);
            }
        }
        if (snd != nullptr)
        {
            for (auto& t : song.tracks) if (! t.usesMidiOutput()) snd->tracks.push_back (t.id);
            snd->signature = soundSignature (song, snd->tracks, snd->external);
            song.rendered = snd;
            song.keepRendered = false;
            const bool saved = io::saveProject (song, juce::File (juce::String (std::getenv ("MSRS_SONIDO_SALIDA"))), err);
            std::cout << "su sonido: " << (saved && song.renderedValid() ? "ok" : "FALLO") << " " << err << ", " << snd->seconds() << " s" << std::endl;
        }
        else
            std::cout << "su sonido: FALLO " << err << std::endl;
    }
    if (auto* warpSession = std::getenv ("MSRS_WARP_SESION"))
    {
        // La grabación por partes (DTW de armonía): cuánto va por delante en cada momento
        Song song;
        juce::String err;
        std::vector<std::pair<double, double>> map;
        double quality = 0, secs = 0;
        const auto t0 = juce::Time::getMillisecondCounterHiRes();
        const bool ok = io::loadProject (juce::File (juce::String (warpSession)), song, err)
                     && soundrec::findWarp (song, juce::File (juce::String (std::getenv ("MSRS_WARP_AUDIO"))), map, quality, secs, err);
        std::cout << "grabación por partes: " << (ok ? "ok" : "FALLO") << " " << err << " calidad " << quality << ", " << map.size()
                  << " puntos, " << (juce::Time::getMillisecondCounterHiRes() - t0) / 1000.0 << " s" << std::endl;
        for (size_t k = 0; k < map.size(); k += 200)
            std::cout << "  partitura " << map[k].first << " s -> audio " << map[k].second << " (" << (map[k].second - map[k].first) << ")" << std::endl;
    }
    if (std::getenv ("MSRS_TELE") != nullptr)
    {
        // El sonido a la tele: el servidor, el MP3 en directo (un La 440 de prueba) y la medida del retraso
        juce::String err;
        const bool ok = cast::start (err);
        std::cout << "tele: servidor " << (ok ? juce::String ("ok") : "FALLO " + err) << " en el puerto " << cast::port() << std::endl;
        std::atomic<bool> feeding { true };
        std::thread feeder ([&feeding]
        {
            std::vector<float> l (480), r (480);
            double ph = 0.0;
            const float* ch[2] = { l.data(), r.data() };
            auto next = std::chrono::steady_clock::now();
            while (feeding)
            {
                for (int i = 0; i < 480; ++i) { l[(size_t) i] = r[(size_t) i] = 0.3f * (float) std::sin (ph); ph += 2.0 * juce::MathConstants<double>::pi * 440.0 / 48000.0; }
                cast::capture (ch, 2, 480, 48000.0);
                next += std::chrono::milliseconds (10);
                std::this_thread::sleep_until (next);
            }
        });
        juce::StreamingSocket sock;
        juce::MemoryOutputStream got;
        int during = 0;
        if (sock.connect ("127.0.0.1", cast::port(), 2000))
        {
            const juce::String req = "GET /sonido.mp3 HTTP/1.1\r\nHost: localhost\r\n\r\n";
            sock.write (req.toRawUTF8(), (int) req.getNumBytesAsUTF8());
            const auto until = juce::Time::getMillisecondCounter() + 3000;
            char buf[4096];
            while (juce::Time::getMillisecondCounter() < until)
                if (sock.waitUntilReady (true, 100) == 1)
                {
                    const int n = sock.read (buf, (int) sizeof (buf), false);
                    if (n <= 0) break;
                    got.write (buf, (size_t) n);
                }
            during = cast::listeners();
            // La «tele» dice que lleva 2 s sonando: el retraso es lo que va por delante el PC (≈ 1 s)
            juce::StreamingSocket pos;
            if (pos.connect ("127.0.0.1", cast::port(), 2000))
            {
                const juce::String q = "GET /pos?t=2.0 HTTP/1.1\r\nHost: localhost\r\n\r\n";
                pos.write (q.toRawUTF8(), (int) q.getNumBytesAsUTF8());
                pos.waitUntilReady (true, 2000);
                char b[256];
                pos.read (b, (int) sizeof (b), false);
            }
        }
        const double delay = cast::measuredDelay();
        sock.close();
        feeding = false;
        feeder.join();
        const auto data = got.getMemoryBlock();
        const auto* raw = (const char*) data.getData();
        const char sep[] = "\r\n\r\n";
        const auto* found = std::search (raw, raw + data.getSize(), sep, sep + 4);
        const int headerEnd = found < raw + data.getSize() ? (int) (found - raw) : -1;
        const auto text = juce::String::fromUTF8 (raw, juce::jmax (0, headerEnd));
        const auto bodySize = headerEnd > 0 ? (int) data.getSize() - headerEnd - 4 : 0;
        if (headerEnd > 0)
            juce::File ("/tmp/tele.mp3").replaceWithData ((const char*) data.getData() + headerEnd + 4, (size_t) bodySize);
        const bool headerOk = text.startsWith ("HTTP/1.1 200") && text.contains ("audio/mpeg");
        const auto* body = (const juce::uint8*) data.getData() + juce::jmax (0, headerEnd + 4);
        const bool syncOk = bodySize > 4 && body[0] == 0xff && (body[1] & 0xe0) == 0xe0;
        std::cout << "tele: MP3 en directo: " << (headerOk && syncOk && bodySize > 40000 && during == 1 ? "ok" : "FALLO")
                  << " (" << bodySize << " bytes en 3 s, escuchando " << during << ")" << std::endl;
        std::cout << "tele: retraso medido: " << (delay > 0.6 && delay < 1.5 ? "ok" : "FALLO") << " (" << delay << " s)" << std::endl;
        cast::stop();
    }
    if (auto* soundSession = std::getenv ("MSRS_SONIDO_VALE"))
    {
        // Una .session con su sonido grabado: si lo lleva, si es de fuera y si vale tal como está
        Song song;
        juce::String err;
        if (! io::loadProject (juce::File (juce::String::fromUTF8 (soundSession)), song, err))
            std::cout << "sonido: FALLO " << err << std::endl;
        else if (song.rendered == nullptr)
            std::cout << "sonido: no lleva" << std::endl;
        else
            std::cout << "sonido: " << song.rendered->mp3.getSize() << " bytes de MP3, " << juce::String (song.rendered->seconds(), 1) << " s, "
                      << (song.rendered->external ? "de fuera" : "de los instrumentos") << ", " << (song.renderedValid() ? "vale" : "NO VALE") << std::endl;
        if (std::getenv ("MSRS_SONIDO_TROZOS") != nullptr)
        {
            // El archivo leído a trozos (como al escucharlo desde Explorar)
            juce::MemoryBlock all;
            juce::File (juce::String::fromUTF8 (soundSession)).loadFileAsData (all);
            io::SessionStream ss;
            juce::MemoryBlock mp3;
            int scoreAt = -1, themeAt = -1, chunk = 0;
            const auto* p = static_cast<const char*> (all.getData());
            for (size_t at = 0; at < all.getSize(); at += 65536, ++chunk)
            {
                const auto news = ss.add (p + at, juce::jmin ((size_t) 65536, all.getSize() - at), [&mp3] (const void* d, size_t n) { mp3.append (d, n); });
                if (news.score) scoreAt = chunk;
                if (news.theme || (news.score && ss.score().themeJson.isNotEmpty())) themeAt = chunk;
            }
            ss.finish ([&mp3] (const void* d, size_t n) { mp3.append (d, n); });
            std::cout << "a trozos: partitura en el trozo " << scoreAt << ", tema en el " << themeAt << " de " << chunk
                      << ", sonido " << (ss.render() != nullptr ? (ss.renderValid() ? "válido" : "NO válido") : "no lleva")
                      << ", MP3 " << (song.rendered != nullptr && mp3 == song.rendered->mp3 ? "igual" : "DISTINTO")
                      << ", tema " << (ss.score().themeJson == song.themeJson ? "igual" : "DISTINTO") << std::endl;
        }
        if (std::getenv ("MSRS_SONIDO_TROZOS") != nullptr && song.rendered != nullptr)
        {
            // Su MP3 a trozos (Escuchar en Explorar) contra entero (al abrirla): mismo sitio, mismo sonido
            for (double device : { 44100.0, 48000.0 })
            {
                auto whole = rendered::decode (song.rendered, device);
                auto meta = std::make_shared<RenderedSound> (*song.rendered);
                meta->mp3.reset();
                rendered::StreamDecoder sd (meta, device);
                const auto* bytes = static_cast<const uint8_t*> (song.rendered->mp3.getData());
                for (size_t at = 0; at < song.rendered->mp3.getSize(); at += 7001)
                    sd.add (bytes + at, juce::jmin ((size_t) 7001, song.rendered->mp3.getSize() - at));
                sd.finish();
                for (int w = 0; w < 6000 && ! sd.complete(); ++w) juce::Thread::sleep (10);
                const auto pb = sd.playback();
                int bestOff = 99999;
                double bestErr = 1.0e300, energy = 0.0;
                const juce::int64 from = (juce::int64) (device * 20), len = (juce::int64) device;
                for (juce::int64 i = from; i < from + len; ++i) energy += std::pow ((double) whole->frames[(size_t) i * 2], 2.0);
                for (int off = -3000; off <= 3000; ++off)
                {
                    double err = 0.0;
                    for (juce::int64 i = from; i < from + len && err < bestErr; i += 3)
                        err += std::pow ((double) whole->frames[(size_t) i * 2] - (double) pb->frames[(size_t) (i + off) * 2], 2.0);
                    if (err < bestErr) { bestErr = err; bestOff = off; }
                }
                std::cout << "nivel entero " << whole->level << " trozos " << pb->level << " ganancia " << song.rendered->gain << std::endl;
                std::cout << "trozos, tarjeta a " << device << ": desfase " << bestOff << ", diferencia " << std::sqrt (bestErr * 3.0 / juce::jmax (1.0, energy))
                          << ", largo entero " << whole->frames.size() / 2 << " trozos " << pb->framesReady() << std::endl;
            }
        }
        if (auto* mp3Out = std::getenv ("MSRS_SONIDO_MP3"); mp3Out != nullptr && song.rendered != nullptr)
            juce::File (juce::String::fromUTF8 (mp3Out)).replaceWithData (song.rendered->mp3.getData(), song.rendered->mp3.getSize());
    }
    if (auto* agoSession = std::getenv ("MSRS_AGOGICAS"))
    {
        // Las indicaciones que se leen en el tempo de la interpretación (rit., a tempo, calderones...)
        Song song;
        juce::String err;
        if (! io::loadProject (juce::File (juce::String (agoSession)), song, err))
            std::cout << "agógica: FALLO " << err << std::endl;
        else
        {
            const auto marks = agogics::fromTempoMap (song);
            std::cout << "agógica: " << marks.size() << " indicaciones, " << song.tempoChanges.size() << " cambios de tempo" << std::endl;
            static const char* kinds[] = { "tempo", "rit", "accel", "a tempo", "calderón" };
            for (auto& m : marks)
                std::cout << "  compás " << song.measureAt (m.tick) + 1 << " pulso " << (m.tick - song.measureStart (song.measureAt (m.tick))) / song.beatAt (m.tick) + 1
                          << ": " << kinds[m.kind] << " " << m.text << (m.kind == agogics::Mark::Tempo ? " ≈" + juce::String (juce::roundToInt (m.bpm)) : juce::String())
                          << std::endl;
        }
    }
    if (auto* fitSession = std::getenv ("MSRS_TEMPOFIT_SESION"))
    {
        // El tempo de una grabación (sus notas transcritas, en JSON [inicio, fin, altura, velocidad]) sobre una partitura
        Song song;
        juce::String err;
        std::vector<transkun::Note> rec;
        if (auto v = juce::JSON::parse (juce::File (juce::String (std::getenv ("MSRS_TEMPOFIT_NOTAS"))).loadFileAsString()); v.isArray())
            for (auto& x : *v.getArray())
                rec.push_back ({ (double) x[0], (double) x[1], (int) x[2], (int) x[3] });
        tempofit::Result fr;
        const bool ok = io::loadProject (juce::File (juce::String (fitSession)), song, err) && tempofit::fit (song, rec, fr, err);
        std::cout << "tempo de la grabación: " << (ok ? "ok" : "FALLO") << " " << err << " acordes " << fr.scoreEvents << " / "
                  << fr.recordingEvents << ", emparejados " << fr.anchors << ", " << fr.changes.size() << " cambios, " << fr.seconds
                  << " s; con tempo fijo se desviaría " << fr.fixedError << " s" << std::endl;
        if (ok)
        {
            tempofit::apply (song, fr);
            std::cout << "  dura " << song.secondsAt (song.endTick()) << " s (tempo al empezar " << song.tempo << ")" << std::endl;
            if (auto* out = std::getenv ("MSRS_TEMPOFIT_SALIDA"))
                io::saveProject (song, juce::File (juce::String (out)), err);
        }
    }

    {
        // Texturas: al repetirse no se notan las juntas (el salto en el borde, como el de dentro)
        for (int k = 1; k < style::Shape::customTexture; ++k)
        {
            const auto& img = style::textureImage (k);
            const int w = img.getWidth(), h = img.getHeight();
            auto value = [&img] (int x, int y) { const auto c = img.getPixelAt (x, y); return (c.getBrightness() * 2.0f - 1.0f) * c.getFloatAlpha(); };
            // El salto entre la última columna y la primera, frente al mayor salto entre dos columnas de dentro
            // (lo mismo con las filas): si es mucho mayor, se ve una raya en cada junta
            double inX = 0, edgeX = 0, inY = 0, edgeY = 0;
            for (int x = 0; x < w; ++x)
            {
                double d = 0;
                for (int y = 0; y < h; ++y) d += std::abs (value ((x + 1) % w, y) - value (x, y));
                if (x == w - 1) edgeX = d; else inX = std::max (inX, d);
            }
            for (int y = 0; y < h; ++y)
            {
                double d = 0;
                for (int x = 0; x < w; ++x) d += std::abs (value (x, (y + 1) % h) - value (x, y));
                if (y == h - 1) edgeY = d; else inY = std::max (inY, d);
            }
            const bool ok = edgeX <= inX * 1.1 + 0.5 && edgeY <= inY * 1.1 + 0.5;
            if (! ok || juce::SystemStats::getEnvironmentVariable ("MSRS_JUNTAS", {}).isNotEmpty())
                std::cout << "textura " << k << " " << style::textureId (k) << " sin juntas: " << (ok ? "ok" : "FALLO")
                          << " (borde " << edgeX << "/" << inX << ", " << edgeY << "/" << inY << ")" << std::endl;
        }
        // Con zoom (y uno que no da un tamaño exacto): tampoco se notan las juntas; y el degradado se ve
        for (int k : { 3, 14, 30 })
            for (float zoom : { 0.37f, 1.0f, 2.3f })
            {
                juce::Image img (juce::Image::RGB, 700, 300, true);
                juce::Graphics g (img);
                g.fillAll (juce::Colour (0xff808080));
                style::TextureLook look;
                look.kind = k; look.amount = 1.0f; look.scale = zoom;
                style::drawTexture (g, img.getBounds().toFloat(), look);
                const int tw = juce::jmax (4, juce::roundToInt ((float) style::textureImage (k).getWidth() * zoom));
                std::vector<double> col (700, 0.0);
                for (int x = 0; x < 699; ++x)
                    for (int y = 0; y < 300; ++y)
                        col[(size_t) x] += std::abs (img.getPixelAt (x + 1, y).getBrightness() - img.getPixelAt (x, y).getBrightness());
                double inner = 0, edge = 0;
                for (int x = 0; x < 699; ++x)
                    if ((x + 1) % tw == 0) edge = std::max (edge, col[(size_t) x]); else inner = std::max (inner, col[(size_t) x]);
                const bool ok = edge <= inner * 1.15 + 0.5;
                if (! ok)
                    std::cout << "textura " << style::textureId (k) << " con zoom " << zoom << " sin juntas: FALLO (borde " << edge << "/" << inner << ")" << std::endl;
            }
        {
            juce::Image img (juce::Image::RGB, 300, 300, true);
            juce::Graphics g (img);
            g.fillAll (juce::Colours::black);
            style::TextureLook look;
            look.kind = 14; look.amount = 1.0f; look.from = juce::Colours::red; look.to = juce::Colours::blue; look.gradient = 0;
            style::drawTexture (g, img.getBounds().toFloat(), look);
            double rTop = 0, bTop = 0, rBottom = 0, bBottom = 0;
            for (int y = 0; y < 60; ++y)
                for (int x = 0; x < 300; ++x)
                {
                    const auto t = img.getPixelAt (x, y), b = img.getPixelAt (x, 299 - y);
                    rTop += t.getRed(); bTop += t.getBlue(); rBottom += b.getRed(); bBottom += b.getBlue();
                }
            std::cout << "textura: degradado (rojo arriba, azul abajo): " << (rTop > bTop * 3 && bBottom > rBottom * 3 ? "ok" : "FALLO") << std::endl;
        }
    }

    {
        // FM6: qué sonidos son de percusión, por el nombre
        auto check = [] (bool ok, const char* what) { std::cout << "FM6: " << what << ": " << (ok ? "ok" : "FALLO") << std::endl; };
        bool yes = true, no = false;
        for (auto* n : { "COWBELL", "E. DRUMS 3", "B.DR.LO-F", "K SNARE  7", "KickDrm.3", "AutoHi-Hat", "HAND CLAPS", "Claves", "CONGAS   2", "TIMPANI", "TOM2", "gong sorta", "Bass Drum1", "4BD-SD-TD" })
            if (! dx7bank::percussionByName (n)) { yes = false; std::cout << "  no lo es: " << n << std::endl; }
        for (auto* n : { "STEEL DRUM", "PERC ORGAN", "PERC-CLAV2", "PERCESTRA", "PLUCKEDRUM", "FANTOMES", "Trident", "ANALOG 1", "TUB BELLS", "Tamboura 4", "MARIMBA", "MUSICBLOCK", "E.PIANO 1", "CLAVINET", "BRIDE" })
            if (dx7bank::percussionByName (n)) { no = true; std::cout << "  lo es: " << n << std::endl; }
        check (yes && ! no, "percusion por el nombre");
    }

    {
        // Percusión: pentagrama propio en el canal 10, dónde y con qué figura va cada golpe, y que se guarda
        auto check = [] (bool ok, const char* what) { std::cout << "percusion: " << what << ": " << (ok ? "ok" : "FALLO") << std::endl; };
        const auto dir = juce::File::createTempFile ("perc");
        dir.createDirectory();
        juce::MidiFile midi;
        midi.setTicksPerQuarterNote (480);
        auto part = [&midi] (int channel, const std::vector<std::pair<int, int>>& hits) // {tick, nota}
        {
            juce::MidiMessageSequence seq;
            for (auto& [tick, pitch] : hits)
            {
                seq.addEvent (juce::MidiMessage::noteOn (channel, pitch, (juce::uint8) 90), tick);
                seq.addEvent (juce::MidiMessage::noteOff (channel, pitch), tick + 25);
            }
            seq.updateMatchedPairs();
            midi.addTrack (seq);
        };
        // Bombo en 1 y 3, caja en 2 y 4 (tocada un pelo tarde), charles en corcheas (el último de cada compás, abierto)
        std::vector<std::pair<int, int>> kit { { 0, 36 }, { 960, 36 }, { 487, 38 }, { 1440, 38 }, { 1920, 36 } };
        for (int i = 0; i < 9; ++i) kit.push_back ({ i * 240, i == 7 ? 46 : 42 });
        part (10, kit);
        part (10, { { 0, 81 }, { 960, 81 } });
        part (3, { { 0, 60 }, { 480, 64 } });
        {
            juce::FileOutputStream out (dir.getChildFile ("b.mid"));
            midi.writeTo (out);
        }
        Song song;
        juce::String error;
        check (io::importMidi (dir.getChildFile ("b.mid"), song, error) && song.tracks.size() == 3, "se importa");
        auto& drums = song.tracks[0];
        check (drums.percussion == 5 && song.tracks[1].percussion == 1 && song.tracks[2].percussion == 0, "canal 10: cinco lineas, una con un solo sonido");
        const percussion::Staff staff (drums);
        auto lookAt = [&] (const Song& so, int trackIndex)
        {
            juce::String text;
            const auto& t = so.tracks[(size_t) trackIndex];
            for (auto& w : percussion::write (so, t, percussion::Staff (t)))
                text << w.note.start << ":" << w.note.pitch << ":" << w.note.length << (w.sign == percussion::Sign::Open ? "o" : w.sign == percussion::Sign::Closed ? "+" : "") << " ";
            return text;
        };
        const auto wrote = lookAt (song, 0);
        std::cout << "  " << wrote << std::endl;
        check (wrote.contains ("0:36:480 ") && wrote.contains ("960:36:480 ") && wrote.contains ("1200:42:240 "), "la figura llega hasta el golpe siguiente de su voz");
        check (wrote.contains ("480:38:240 "), "lo tocado a la vez se escribe junto");
        check (wrote.contains ("1680:46:240o") && wrote.contains ("1920:42:480+"), "charles abierto y cerrado");
        check (drums.notes[1].length < 40, "lo que suena no cambia");
        const auto gaps = percussion::forRests (song, percussion::write (song, drums, staff));
        int covered = 0;
        bool holes = false;
        for (auto& n : gaps) { holes = holes || n.start > covered; covered = juce::jmax (covered, n.end()); }
        check (! holes, "sin silencios donde no los hay");
        check (staff.pitchAt (1) == 36 && staff.pitchAt (5) == 38 && staff.pitchAt (9) == 42 && staff.pitchAt (-1) == 44 && staff.pitchAt (10) == 49, "que sonido va en cada sitio");
        check (staff.nextAt (38, 1) == 40 && staff.nextAt (40, -1) == 38 && staff.looks[37].head == percussion::Cross, "otros en el mismo sitio");
        // Guardar y abrir; y una obra de antes, sin nada de esto, se abre igual y su huella no cambia
        drums.drumLooks[38] = { 4, percussion::Diamond, true };
        const auto file = dir.getChildFile ("b.session");
        const auto hash = soundSignature (song, { drums.id, song.tracks[1].id }, false);
        Song back;
        check (io::saveProject (song, file, error) && io::loadProject (file, back, error) && back.tracks[0].percussion == 5
               && back.tracks[1].percussion == 1 && back.tracks[0].drumLooks == drums.drumLooks && lookAt (back, 0) == lookAt (song, 0), "se guarda con la obra");
        check (soundSignature (back, { drums.id, song.tracks[1].id }, false) == hash, "su huella no cambia");
        auto old = file.loadFileAsString().replace (" perc=\"5\"", "").replace (" perc=\"1\"", "").replace (" hit=\"1\"", "");
        file.replaceWithText (old);
        check (io::loadProject (file, back, error) && back.tracks[0].percussion == 5 && back.tracks[1].percussion == 1
               && lookAt (back, 0) == lookAt (song, 0), "a las obras de antes se les pone");
        // Entrar y salir del canal 10
        auto& piano = back.tracks[2];
        piano.clef = Clef::Bass;
        Project::setTrackChannel (piano, 10);
        const bool in = piano.percussion == 5 && piano.clefFor (0, 0) == Clef::Percussion && piano.numStaves() == 1;
        Project::setTrackChannel (piano, 4);
        check (in && piano.percussion == 0 && piano.clefFor (0, 0) == Clef::Bass, "entrar y salir del canal 10");
        // Al abrirlo separado: una pista por instrumento, con la misma fuerza y escrito en el mismo sitio que en un pentagrama
        for (int level : { 0, 2 })
        {
            const auto before = io::readingDefaults();
            io::readingDefaults().level = level;
            Song together, apart;
            juce::String e;
            const auto file = dir.getChildFile ("b.mid");
            bool ok = io::importMidi (file, together, e);
            { const juce::ScopedValueSetter<bool> on (io::drumsApart(), true); ok = io::importMidi (file, apart, e) && ok; }
            io::readingDefaults() = before;
            juce::String names;
            for (auto& t : apart.tracks) names << t.name << (t.percussion == 1 ? "/1" : t.percussion == 5 ? "/5" : "") << " ";
            std::map<std::pair<int, int>, std::pair<int, int>> a, c; // {tick, sonido} -> {fuerza, dónde se escribe}
            const auto look = [] (const Song& so, auto& into)
            {
                for (auto& t : so.tracks)
                {
                    const auto ctx = so.playContext (t);
                    for (auto& n : t.notes) into[{ n.start, n.pitch }].first = so.playedVelocity (t, n, ctx);
                    if (t.percussion != 0)
                        for (auto& w : percussion::write (so, t, percussion::Staff (t)))
                            for (auto& n : t.notes) if (n.id == w.note.id) into[{ n.start, n.pitch }].second = w.note.start;
                }
            };
            look (together, a); look (apart, c);
            std::cout << "  " << names << std::endl;
            check (ok && a == c && names.startsWith ("Charles/1 Caja/1 Bombo/1 ") && apart.tracks.size() == together.tracks.size() + 2, "al abrir un MIDI, separada");
        }

        // Una pista por instrumento, y otra vez juntas: suena todo igual, con sus dinámicas (también con reguladores y con la
        // fuerza sin fijar)
        for (int reference : { 0, 1024 })
        {
            Project p;
            p.song = song;
            p.song.tracks.erase (p.song.tracks.begin() + 2);
            auto& t = p.song.tracks[0];
            t.notes.clear();
            t.referenceVelocity = reference;
            juce::Random r (5);
            for (int m = 0; m < 16; ++m)
                for (int i = 0; i < 8; ++i)
                {
                    const auto hit = [&] (int pitch, int v) { t.notes.push_back ({ p.song.newId(), m * 1920 + i * 240, 60, pitch, reference > 0 ? v * 9 : v }); };
                    hit (i == 7 ? 46 : i == 3 ? 44 : 42, 40 + r.nextInt (60));
                    if (i % 4 == 0) hit (m % 2 ? 35 : 36, 70 + r.nextInt (40));
                    if (i % 4 == 2) hit (m == 5 ? 37 : 38, 60 + r.nextInt (60));
                    if (m % 4 == 3 && i > 3) hit (std::array<int, 4> { 50, 47, 45, 41 }[(size_t) (i - 4)], 80 + r.nextInt (30));
                }
            t.notes.push_back ({ p.song.newId(), 8 * 1920, 60, 49, reference > 0 ? 1200 : 110 });
            t.sortNotes();
            auto mark = [&] (int tick, Mark::Type type, int value) { Mark k; k.id = p.song.newId(); k.tick = tick; k.type = type; k.value = value; t.marks.push_back (k); };
            mark (0, Mark::Type::Dynamic, 3);
            mark (4 * 1920, Mark::Type::Crescendo, 2 * 1920);
            mark (6 * 1920, Mark::Type::Dynamic, 6);
            mark (10 * 1920, Mark::Type::Decrescendo, 1920);
            mark (13 * 1920 + 480, Mark::Type::Dynamic, 2);
            t.sortMarks();
            percussion::adopt (t);
            check (splitAndJoin (p, 0, reference > 0 ? "con la fuerza de referencia" : "sin fijar"), "separar y unir suena igual");
        }
        dir.deleteRecursively();
    }

    {
        // Sonido del directo: 440 Hz a 48 kHz → 24 kHz (lo que viaja) → 44,1 kHz (quien mira)
        auto check = [] (bool ok, const char* what) { std::cout << what << ": " << (ok ? "ok" : "FALLO") << std::endl; };
        // Lo que se cifra para tus otros equipos: vectores de las normas, y que no se abra tocado ni con otra clave
        {
            namespace seal = ss::seal;
            seal::Key k;
            for (int i = 0; i < 32; ++i) k[(size_t) i] = (juce::uint8) i;
            juce::String plain ("Ladies and Gentlemen of the class of '99: If I could offer you only one tip for the future, sunscreen would be it.");
            juce::MemoryBlock b (plain.toRawUTF8(), plain.getNumBytesAsUTF8());
            seal::chacha20 (k, { 0, 0, 0, 0, 0, 0, 0, 0x4a, 0, 0, 0, 0 }, 1, static_cast<juce::uint8*> (b.getData()), b.getSize());
            check (juce::String::toHexString (b.getData(), 16, 0) == "6e2e359a2568f98041ba0728dd0d6981", "cifrado: ChaCha20 (RFC 8439)");
            const auto h = seal::hmac ("Jefe", 4, { { "what do ya want ", 16 }, { "for nothing?", 12 } });
            check (juce::String::toHexString (h.data(), 32, 0) == "5bdcc146bf60754e6a042426089575c75a003f089d2739839dec58b964ec3843", "cifrado: HMAC-SHA256 (RFC 4231)");
            const auto mine = seal::keyFrom ("clave"), other = seal::keyFrom ("otra");
            auto closed = seal::close (mine, "obra", juce::MemoryBlock (plain.toRawUTF8(), plain.getNumBytesAsUTF8()));
            juce::MemoryBlock back;
            check (seal::open (mine, "obra", closed, back) && back.toString() == plain, "cifrado: ida y vuelta");
            check (! seal::open (other, "obra", closed, back) && ! seal::open (mine, "ficha", closed, back), "cifrado: ni con otra clave ni como otra cosa");
            closed[50] = (char) (closed[50] ^ 1);
            check (! seal::open (mine, "obra", closed, back), "cifrado: tocado, no se abre");
        }
        streamaudio::setCapturing (true);
        std::vector<float> l (480), r (480);
        double phase = 0;
        for (int b = 0; b < 100; ++b) // 1 s
        {
            for (int i = 0; i < 480; ++i) { l[(size_t) i] = r[(size_t) i] = 0.5f * (float) std::sin (phase); phase += 2 * juce::MathConstants<double>::pi * 440.0 / 48000.0; }
            const float* outs[] = { l.data(), r.data() };
            streamaudio::capture (outs, 2, 480, 48000.0);
        }
        std::vector<juce::int16> got (48000);
        const int frames = streamaudio::readCaptured (got.data(), 24000);
        check (std::abs (frames - 24000) < 30, "directo: 1 s capturado son 24000 muestras");
        streamaudio::setPlaying (true);
        streamaudio::pushReceived (got.data(), frames);
        std::vector<float> ol (441), orr (441);
        int crossings = 0; float prev = 0; int total = 0;
        for (int b = 0; b < 90; ++b)
        {
            std::fill (ol.begin(), ol.end(), 0.0f); std::fill (orr.begin(), orr.end(), 0.0f);
            float* outs[] = { ol.data(), orr.data() };
            streamaudio::mixInto (outs, 2, 441, 44100.0);
            for (float v : ol) { if ((prev < 0) != (v < 0) && total > 0) ++crossings; prev = v; ++total; }
        }
        // 0,9 s a 440 Hz: unos 792 cruces por cero
        check (crossings > 760 && crossings < 820, "directo: se oye a la misma altura (440 Hz)");
        streamaudio::setPlaying (false);
        streamaudio::setCapturing (false);
    }

    {
        auto check = [] (bool ok, const char* what) { std::cout << what << ": " << (ok ? "ok" : "FALLO") << std::endl; };
        const auto tracks = project.song.tracks.size();
        project.copyTrack (1);
        check (project.song.tracks.size() == tracks + 1, "copiar pista");
        project.moveTrack (2, 0);
        project.combineTracks (0, 1);
        check (project.song.tracks.size() == tracks, "combinar pistas");
        project.undo(); project.undo(); project.undo();
        check (project.song.tracks.size() == tracks && project.song.tracks[1].name == txt ("Melodía"), "deshacer pistas");

        const int notesBefore = (int) project.song.tracks[0].notes.size();
        const int end = project.song.endTick();
        project.insertMeasures (0, 2);
        check (project.song.endTick() == end + 2 * project.song.ticksPerMeasure(), "insertar compases");
        project.deleteMeasures (0, 1);
        check (project.song.endTick() == end && (int) project.song.tracks[0].notes.size() == notesBefore, "borrar compases");

        project.selectMeasures (0, 0, false, { project.song.tracks[2].id });
        project.cutMeasures();
        project.pasteMeasuresAt (3, 2);
        {
            const int tpm = project.song.ticksPerMeasure();
            bool inFirst = false, inFourth = false;
            for (auto& n : project.song.tracks[2].notes)
            {
                inFirst |= n.start < tpm;
                inFourth |= n.start >= 3 * tpm && n.start < 4 * tpm;
            }
            check (! inFirst && inFourth, "tijeras y pegamento");
        }
        project.undo(); project.undo();

        project.splitByPitch (0, 60);
        check (project.song.tracks.size() == tracks + 1, "dividir por altura");
        project.undo();

        project.transpose (Scope::CurrentTrack, 12);
        project.quantize (Scope::AllTracks, kPPQ / 4, true, true);
        project.scaleVelocity (Scope::AllTracks, 50, 0);
        project.undo(); project.undo(); project.undo();
        check (project.song.tracks.size() == tracks, "transportar/cuantizar/velocidad + deshacer");

        project.stepEntry.tieToLast = true;
        project.currentTrack = 2;
        project.cursorTick = 20 * project.song.ticksPerMeasure();
        project.setDuration (kPPQ);
        project.enterPitch (50, false);
        const auto countAfterFirst = project.song.tracks[2].notes.size();
        project.enterPitch (50, false);
        check (project.song.tracks[2].notes.size() == countAfterFirst
               && project.song.tracks[2].notes.back().length == 2 * kPPQ, "ligar a la nota anterior");
        project.undo(); project.undo();
        project.stepEntry.tieToLast = false;
        project.currentTrack = 0;
        project.selection.clear();
        project.selectNotesAt (0, kPPQ * 4, kPPQ * 4 + 1);

        // Acentos del compás: fuerte, semifuerte, débil, contratiempo (4/4, 6/8, 12/8, 5/4)
        {
            Song ms;
            ms.timeSigNum = 4; ms.timeSigDen = 4;
            check (ms.metricKindAt (0) == metric::Strong && ms.metricKindAt (kPPQ) == metric::Weak
                   && ms.metricKindAt (2 * kPPQ) == metric::Semi && ms.metricKindAt (kPPQ / 2) == metric::Offbeat
                   && ms.metricKindAt (4 * kPPQ) == metric::Strong, "acentos del compas 4/4");
            ms.timeSigNum = 6; ms.timeSigDen = 8;
            check (ms.metricKindAt (0) == metric::Strong && ms.metricKindAt (kPPQ * 3 / 2) == metric::Weak
                   && ms.metricKindAt (kPPQ / 2) == metric::Offbeat, "acentos del compas 6/8");
            ms.timeSigNum = 12;
            check (ms.metricKindAt (3 * kPPQ) == metric::Semi && ms.metricKindAt (kPPQ * 3 / 2) == metric::Weak, "acentos del compas 12/8");
            ms.timeSigNum = 5; ms.timeSigDen = 4;
            check (ms.metricKindAt (3 * kPPQ) == metric::Semi && ms.metricKindAt (2 * kPPQ) == metric::Weak, "acentos del compas 5/4");
            Track mt; Note a; a.velocity = 90; mt.notes = { a, a };
            check (mt.handWritten(), "pista escrita a mano");
            mt.notes[1].velocity = 70;
            check (! mt.handWritten(), "pista tocada");
            ms.timeSigNum = 4; ms.timeSigDen = 4;
            auto saved = metric::settings();
            metric::settings().mode = 2;
            Note strong; strong.velocity = 100; strong.start = 0;
            Note off = strong; off.start = kPPQ / 2;
            const Song::PlayContext on { 90, true }, off2 { 90, false };
            check (ms.playContext (mt).metric && ms.playedVelocity (mt, strong, on) == 112
                   && ms.playedVelocity (mt, off, on) == 94 && ms.playedVelocity (mt, strong, off2) == 100, "acentos del compas suenan");
            mt.metricAccents = 0;
            check (! ms.metricAccentsOn (mt), "acentos del compas: la pista dice no");
            metric::settings() = saved;
        }

        // Marcas que suenan: dinámicas, reguladores, pedal, repeticiones; cambios de clave e instrumento
        const int tpm = project.song.ticksPerMeasure();
        auto& t0 = project.song.tracks[0];
        Note probe; probe.start = 0; probe.velocity = t0.typicalVelocity(); // (la típica suena justo a la dinámica)
        project.addMark (0, Mark::Type::Dynamic, 0, 1);       // pp
        check (t0.playedVelocity (probe) == kDynamics[1].velocity, "dinamica pp");
        project.addMark (0, Mark::Type::Dynamic, 0, 6);       // ff sustituye a pp en el mismo sitio
        check (t0.playedVelocity (probe) == kDynamics[6].velocity && t0.marks.size() == 1, "dinamica ff sustituye");
        project.addMark (0, Mark::Type::Crescendo, tpm, tpm);
        project.addMark (0, Mark::Type::Dynamic, 2 * tpm, 7); // fff al final del regulador
        Note mid = probe; mid.start = tpm + tpm / 2;
        const int v = t0.playedVelocity (mid);
        check (v > kDynamics[6].velocity && v < kDynamics[7].velocity, "regulador < gradual");
        project.addMark (0, Mark::Type::PedalDown, kPPQ, 0);
        project.addMark (0, Mark::Type::PedalUp, 3 * kPPQ, 0);
        check (t0.pedalDownAt (2 * kPPQ) && ! t0.pedalDownAt (4 * kPPQ), "pedal");

        project.setBarline (1, Barline::RepeatStart);
        project.setBarline (3, Barline::RepeatEnd);
        {
            const auto order = project.song.playOrder();
            // compases 1-3, vuelta al 2 (indice 1), 2-3 otra vez, y el resto
            check (order.size() == 2 && order[0].scoreEnd == 3 * tpm && order[1].scoreStart == tpm
                   && order[1].perfStart == 3 * tpm, "repeticion");
        }
        project.setClefChange (0, 0, 2, Clef::Bass);
        check (project.song.tracks[0].clefFor (0, 1) != Clef::Bass && project.song.tracks[0].clefFor (0, 2) == Clef::Bass,
               "cambio de clave");
        project.setProgramAt (0, 2 * tpm, 40); // violín
        check (project.programAt (0, 2 * tpm + 1) == 40 && project.programAt (0, 0) != 40, "cambio de instrumento");

        // Se guardan y se abren igual
        {
            auto f = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("marcas.sesion");
            juce::String err;
            Song back;
            const bool ok = io::saveProject (project.song, f, err) && io::loadProject (f, back, err);
            check (ok && back.tracks[0].marks.size() == project.song.tracks[0].marks.size()
                   && back.barlines.size() == 2 && back.tracks[0].clefChanges.size() == 1, "guardar marcas");
        }
        project.insertMeasures (0, 1);
        check (project.song.barlineAt (2) == Barline::RepeatStart && project.song.tracks[0].clefFor (0, 3) == Clef::Bass,
               "insertar compases mueve marcas");
        project.undo();

        // Cambios de compás a mitad de la obra
        {
            auto& song = project.song;
            const int base = song.ticksPerMeasure();
            project.setMeterAt (2, TimeSig { 3, 8 });
            const int t38 = TimeSig { 3, 8 }.ticks();
            check (song.measureStart (2) == 2 * base && song.measureStart (3) == 2 * base + t38
                   && song.measureAt (2 * base + t38 - 1) == 2 && song.measureAt (2 * base + t38) == 3
                   && song.timeSigAt (1) == song.baseTimeSig() && song.timeSigAt (5) == (TimeSig { 3, 8 }), "mapa de compases");
            project.setMeterAt (4, TimeSig { 3, 8 }); // redundante: no se guarda
            check (song.meterChanges.size() == 1, "cambio redundante");
            {
                auto f = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("compases.sesion");
                juce::String err;
                Song back;
                const bool ok = io::saveProject (song, f, err) && io::loadProject (f, back, err);
                check (ok && back.meterChanges == song.meterChanges, "guardar cambios de compás");
            }
            project.insertMeasures (0, 1);
            check (song.meterChanges.count (3) == 1 && song.timeSigAt (2) == song.baseTimeSig(), "insertar compases mueve el compás");
            project.undo();
            project.removeMeterChange (2);
            check (song.meterChanges.empty() && song.measureStart (3) == 3 * base, "quitar cambio de compás");
        }

        // Alteraciones exactas y claves de do
        {
            using namespace notation;
            const auto dd = spell (62, 0, kExactAlterBase + 2);   // Re = Do doble sostenido
            const auto bb = spell (57, 0, kExactAlterBase - 2);   // La = Si doble bemol
            check (dd.letter == 0 && dd.alter == 2 && bb.letter == 6 && bb.alter == -2, "doble sostenido y doble bemol");
            check (bottomLineStep (Clef::Alto, 0) == 3 * 7 + 3 && bottomLineStep (Clef::Tenor, 0) == 3 * 7 + 1, "claves de do");
        }
    }

    // Atajos personalizables
    {
        auto check = [] (bool ok, const char* what) { std::cout << what << ": " << (ok ? "ok" : "FALLO") << std::endl; };
        using KP = juce::KeyPress;
        Shortcuts sc;
        int ran = 0;
        auto add = [&] (const char* id, juce::Array<KP> keys)
        {
            Shortcuts::KeyAction a;
            a.id = id; a.name = id; a.category = "x"; a.defaults = keys; a.run = [&ran] { ++ran; };
            sc.actions.push_back (a);
        };
        const juce::ModifierKeys ctrl (juce::ModifierKeys::commandModifier), shift (juce::ModifierKeys::shiftModifier),
            cs (juce::ModifierKeys::commandModifier | juce::ModifierKeys::shiftModifier);
        add ("guardar_como", { KP ('S', cs, 0) });
        add ("sostenido", { KP ('+', {}, '+'), KP ('#', {}, '#') });
        add ("fusa", { KP ('3', shift, 0) });
        add ("redonda", { KP (KP::numberPad1) });
        bool roundTrip = true;
        for (auto& a : sc.actions)
            for (auto& k : a.defaults)
                roundTrip = roundTrip && Shortcuts::loadKey (Shortcuts::storeKey (k)) == k;
        check (roundTrip, "atajos: guardar y leer teclas");
        auto* f1 = sc.find (KP ('s', cs, 0));
        auto* f2 = sc.find (KP ('3', shift, '#'));        // Mayús+3 en un teclado inglés = #
        auto* f3 = sc.find (KP ('3', shift, (juce::juce_wchar) 0xb7)); // en uno español = ·
        check (f1 != nullptr && f1->id == "guardar_como" && f2 != nullptr && f2->id == "sostenido"
               && f3 != nullptr && f3->id == "fusa" && sc.find (KP ('S', ctrl, 0)) == nullptr, "atajos: buscar");
        check (sc.conflicts().isEmpty(), "atajos: sin conflictos");
        sc.setKeys ("redonda", { KP ('S', cs, 0) });
        check (sc.conflicts().size() == 1 && sc.whoUses (KP ('S', cs, 0), "redonda") == "guardar_como", "atajos: conflicto");
        sc.setWheelMods (WheelAction::NoteAlter, wheelmods::Shift);
        auto file = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("atajos-prueba.json");
        sc.saveTo (file, true);
        Shortcuts back;
        back.actions = sc.actions;
        back.loadFrom (file);
        check (back.keysFor ("redonda").size() == 1 && back.keysFor ("redonda")[0] == KP ('S', cs, 0)
               && back.wheelMods (WheelAction::NoteAlter) == wheelmods::Shift
               && back.wheelFor (WheelTarget::Note, wheelmods::Ctrl) == WheelAction::NoteDuration
               && back.wheelFor (WheelTarget::Clef, wheelmods::Alt) == WheelAction::ClefOctave
               && ! back.wheelFor (WheelTarget::Note, wheelmods::None), "atajos: esquema y rueda");
    }

    // Temas: tinte y exportar / importar con la imagen dentro
    {
        auto check = [] (bool ok, const char* what) { std::cout << what << ": " << (ok ? "ok" : "FALLO") << std::endl; };
        ZoneTint blue { 210.0f, 0.5f, 0.0f };
        const auto grey = blue.apply (juce::Colour (0xffd4d0c8));
        check (grey.getBlue() > grey.getRed() + 20 && blue.apply (juce::Colours::white) == juce::Colours::white
               && blue.apply (juce::Colours::black) == juce::Colours::black, "temas: tinte");
        {
            ZoneTint night { 225.0f, 0.3f, -0.6f, 0.4f };
            const auto f = night.apply (style::face), hi = night.apply (juce::Colours::white), lo = night.apply (juce::Colour (0xff808080));
            ZoneTint flat = night;
            flat.con = 0.0f;
            const bool contrastOk = (hi.getBrightness() - lo.getBrightness()) > (flat.apply (juce::Colours::white).getBrightness() - flat.apply (juce::Colour (0xff808080)).getBrightness());
            check (night.darkBackground() && night.ink().getBrightness() > 0.9f && f.getBrightness() < 0.5f && contrastOk
                   && ! blue.darkBackground() && blue.ink() == juce::Colours::black,
                   "temas: contraste y texto legible sobre fondo oscuro");
        }
        const auto dir = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("temas-prueba");
        dir.deleteRecursively();
        const auto images = dir.getChildFile ("imagenes"), other = dir.getChildFile ("otra");
        images.createDirectory();
        juce::Image img (juce::Image::RGB, 4, 4, true);
        juce::FileOutputStream os (images.getChildFile ("fondo.png"));
        juce::PNGImageFormat().writeImageToStream (img, os);
        os.flush();
        Theme t = Theme::builtIns()[2];
        t.imageFile = "fondo.png";
        t.imageOpacity = 0.5f;
        t.imageMode = Theme::Tile;
        t.link = { 1, 2, 1, 2, 0 }; // dos grupos (paletas+menú, mezclador+botones) y la regla suelta
        // (lo nuevo del relieve también va y vuelve: un brillo de los nuevos, el contorno y sus dos colores)
        t.shape.glossStyle = 6;
        t.shape.edgeStyle = 2;
        t.shape.glossColour = juce::Colour (0xffffd36b);
        t.shape.edgeColour = juce::Colour (0xff204080);
        const auto f = dir.getChildFile ("sepia.json");
        Theme back;
        const bool ok = t.saveTo (f, true, images) && Theme::loadFrom (f, other, back);
        check (ok && back.name == t.name && back.zones == t.zones && back.paper == t.paper && back.imageMode == Theme::Tile && back.shape == t.shape && back.icons == t.icons && back.link == t.link
               && other.getChildFile ("fondo.png").existsAsFile(), "temas: exportar e importar");
        // Temas de antes (un solo enlace, "enlazadas"): esas zonas pasan al grupo A
        const auto old = Theme::fromVar (juce::JSON::parse (R"({"nombre":"x","zonas":{},"enlazadas":["paletas","barra"]})"), images);
        check (old.link[0] == 1 && old.link[3] == 1 && old.link[1] == 0 && old.linkedTogether (ThemeZone::Palettes, ThemeZone::Toolbar),
               "temas: enlaces de versiones anteriores");
        check (back.shape.glossColour == juce::Colour (0xffffd36b) && back.shape.edgeColour == juce::Colour (0xff204080)
               && old.shape.glossColour == juce::Colour (0xffffffff) && old.shape.edgeColour == juce::Colour (0xff000000) && old.shape.edgeStyle == 0,
               "temas: el color del brillo y el del contorno se guardan; los temas de antes, blanco y negro");
        {
            // Los tres estados de una nota o un símbolo, cada uno con su color: seleccionado, bajo el ratón y sonando
            Theme s;
            s.selected = juce::Colour (0xff11aa33);
            s.hover = juce::Colour (0xffaa11cc);
            s.sounding = juce::Colour (0xffcc7711);
            const auto again = Theme::fromVar (s.toVar (false, images), images);
            check (again.selected == s.selected && again.hover == s.hover && again.sounding == s.sounding,
                   "temas: los colores de seleccionado, bajo el ratón y sonando se guardan");
            // Un tema de antes no traía el de lo seleccionado ni el de bajo el ratón: se ve como se veía (lo seleccionado
            // salía de «Lo elegido», aclarado si era oscuro; bajo el ratón, el rojo)
            auto before = s.toVar (false, images);
            if (auto* o = before["partitura"].getDynamicObject())
            {
                o->removeProperty ("seleccionado");
                o->removeProperty ("bajoElRaton");
            }
            auto accentIs = [&before] (const char* hex) { if (auto* a = before["acentos"].getDynamicObject()) a->setProperty ("seleccion", hex); };
            accentIs ("#000080");
            const auto navy = Theme::fromVar (before, images);
            accentIs ("#C98418");
            const auto amber = Theme::fromVar (before, images);
            check (navy.selected == juce::Colour (0xff0a5fd0) && navy.hover == juce::Colour (0xffd81e1e) && amber.selected == juce::Colour (0xffc98418),
                   "temas de antes: lo seleccionado sale de «Lo elegido» como se veía, y bajo el ratón, el rojo de siempre");
            bool builtInsSame = true;
            for (auto& b : Theme::builtIns())
                builtInsSame = builtInsSame && b.selected == Theme::selectedFromAccent (b.selection) && b.hover == juce::Colour (0xffd81e1e);
            check (builtInsSame, "temas de fábrica: lo seleccionado y lo de bajo el ratón se ven como antes");
        }
    }

    // base64 rápido: idéntico al de JUCE, en los dos sentidos
    {
        bool same = true;
        juce::Random rnd (7);
        for (int size : { 0, 1, 2, 3, 4, 5, 6, 7, 100, 1001, 65537 })
        {
            juce::MemoryBlock in ((size_t) size), out, theirs;
            for (int i = 0; i < size; ++i) in[i] = (char) rnd.nextInt (256);
            const auto text = ss::base64::encode (in);
            same = same && text == in.toBase64Encoding() && ss::base64::decode (text, out) && out == in
                   && theirs.fromBase64Encoding (text) && theirs == in;
            juce::MemoryBlock standard;
            ss::base64::appendStandard (standard, in.getData(), in.getSize());
            same = same && standard.toString() == juce::Base64::toBase64 (in.getData(), in.getSize());
        }
        std::cout << "base64 rapido, igual que el de JUCE: " << (same ? "ok" : "FALLO") << std::endl;
    }

    // Sintetizador interno: sonidos, que suene, y que se guarde con la obra (y el tema)
    {
        auto check = [] (bool ok, const char* what) { std::cout << what << ": " << (ok ? "ok" : "FALLO") << std::endl; };
        const auto& bell = SynthPatch::builtIns()[2];
        const auto back = SynthPatch::fromJson (bell.toJson());
        check (back.name == bell.name && back.fmRatio == bell.fmRatio && back.fmDepth == bell.fmDepth && back.decay == bell.decay,
               "sintetizador: sonido a JSON y vuelta");
        auto rms = [] (const SynthPatch& p)
        {
            BasicSynth synth;
            synth.setPatch (p);
            synth.prepareToPlay (48000.0, 512);
            juce::AudioBuffer<float> buf (2, 512);
            juce::MidiBuffer midi;
            midi.addEvent (juce::MidiMessage::noteOn (1, 60, (juce::uint8) 100), 0);
            double sum = 0;
            for (int block = 0; block < 20; ++block)
            {
                synth.processBlock (buf, midi);
                midi.clear();
                sum += buf.getRMSLevel (0, 0, 512);
            }
            return sum / 20;
        };
        const double piano = rms (SynthPatch::builtIns()[0]), fmBell = rms (bell), organ = rms (SynthPatch::builtIns()[3]);
        check (piano > 0.01 && fmBell > 0.005 && organ > 0.01, "sintetizador: suena (piano, campana FM, órgano)");
        BasicSynth a, b;
        a.setPatch (bell);
        juce::MemoryBlock state;
        a.getStateInformation (state);
        b.setStateInformation (state.getData(), (int) state.getSize());
        check (b.getPatch().name == bell.name, "sintetizador: estado");

        Song song;
        song.tracks.emplace_back();
        song.tracks[0].id = song.newId();
        song.tracks[0].synthPatch = bell.toJson();
        song.themeJson = juce::JSON::toString (Theme::builtIns()[3].toVar (false, {}));
        const auto f = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("sinte.session");
        juce::String err2;
        Song again;
        const bool ok = io::saveProject (song, f, err2) && io::loadProject (f, again, err2);
        check (ok && SynthPatch::fromJson (again.tracks[0].synthPatch).name == bell.name
               && Theme::fromVar (juce::JSON::parse (again.themeJson), {}).name == Theme::builtIns()[3].name,
               "obra .session: sonido y tema");
    }

    // General MIDI interno: 128 instrumentos, batería en el canal 10, y adivinar por el nombre
    {
        auto check = [] (bool ok, const char* what) { std::cout << what << ": " << (ok ? "ok" : "FALLO") << std::endl; };
        auto render = [] (int channel, int program, int note)
        {
            BasicSynth synth;
            synth.setPatch (SynthPatch::generalMidiPatch());
            synth.setGmProgram (program);
            synth.prepareToPlay (48000.0, 512);
            juce::AudioBuffer<float> buf (2, 512);
            juce::MidiBuffer midi;
            midi.addEvent (juce::MidiMessage::noteOn (channel, note, (juce::uint8) 100), 0);
            double sum = 0;
            for (int b = 0; b < 10; ++b) { synth.processBlock (buf, midi); midi.clear(); sum += buf.getRMSLevel (0, 0, 512); }
            return sum / 10;
        };
        bool allSound = true;
        for (int prog = 0; prog < 128; prog += 1)
            allSound = allSound && render (1, prog, 60) > 0.001;
        if (auto* tkDir = std::getenv ("RENDERTEST_TRANSKUN_DIR"))
        {
            // Transcribir con Transkun en C++ (para comparar con tools/transkun/reference_onnx.py)
            juce::File dir { juce::String (tkDir) };
            juce::String err;
            transkun::Info tinfo;
            juce::MemoryBlock fe;
            dir.getChildFile ("transkun-frontend.bin").loadFileAsData (fe);
            juce::AudioBuffer<float> audio;
            std::vector<transkun::Note> notes;
            const auto t0 = juce::Time::getMillisecondCounterHiRes();
            bool ok = tinfo.load (dir.getChildFile ("transkun.json").loadFileAsString(), fe, err)
                   && transkun::loadAudio (juce::File { juce::String (std::getenv ("RENDERTEST_TRANSKUN_WAV")) }, audio, err);
            if (ok)
            {
                auto backend = transkun::openBackend (dir, juce::File { juce::String (std::getenv ("RENDERTEST_TRANSKUN_LIB")) }, {}, err);
                ok = backend != nullptr;
                if (ok)
                {
                    transkun::Engine engine (tinfo, *backend);
                    ok = engine.transcribe (audio, notes, err, [] (double p) { std::printf ("  %.0f%%\n", p * 100); return true; });
                }
            }
            std::printf ("transkun: %s %d notas en %.1f s %s\n", ok ? "ok" : "FALLO", (int) notes.size(),
                         (juce::Time::getMillisecondCounterHiRes() - t0) / 1000.0, err.toRawUTF8());
            juce::String json ("[");
            for (size_t i = 0; i < notes.size(); ++i)
                json << (i ? "," : "") << "[" << juce::String (notes[i].start, 6) << "," << juce::String (notes[i].end, 6)
                     << "," << notes[i].pitch << "," << notes[i].velocity << "]";
            json << "]";
            if (auto* outPath = std::getenv ("RENDERTEST_TRANSKUN_OUT"))
                juce::File { juce::String (outPath) }.replaceWithText (json);
        }
        if (auto* rawPath = std::getenv ("RENDERTEST_ARRANGE_RAW"))
        {
            // El ajuste a compases (audio_a_midi_piano.py en C++) sobre un _crudo.mid
            std::vector<transkun::Note> raw;
            juce::String err;
            arrange::Result res;
            arrange::Options ao;
            ao.key = std::getenv ("RENDERTEST_ARRANGE_KEY") ? std::getenv ("RENDERTEST_ARRANGE_KEY") : "auto";
            ao.timeSig = std::getenv ("RENDERTEST_ARRANGE_SIG") ? std::getenv ("RENDERTEST_ARRANGE_SIG") : "4/4";
            ao.title = "prueba";
            if (auto* b = std::getenv ("RENDERTEST_ARRANGE_BPM")) ao.bpm = juce::String (b).getDoubleValue();
            if (auto* g = std::getenv ("RENDERTEST_ARRANGE_GRID")) ao.grid = g;
            const bool ok = arrange::readRawMidi (juce::File { juce::String (rawPath) }, raw, err)
                         && arrange::arrange (raw, ao, res, err);
            std::printf ("ajuste: %s %d compases, %s, %.0f/min %s\n", ok ? "ok" : "FALLO", res.measures,
                         arrange::keyName (res.key).toRawUTF8(), res.fixedBpm, err.toRawUTF8());
            if (ok)
            {
                const juce::String base (std::getenv ("RENDERTEST_ARRANGE_OUT"));
                for (auto [mf, suf] : { std::pair<juce::MidiFile*, const char*> { &res.variable, ".mid" },
                                        { &res.fixed, "_partitura.mid" }, { &res.raw, "_crudo.mid" } })
                {
                    juce::File f { base + suf };
                    f.deleteFile();
                    juce::FileOutputStream os (f);
                    mf->writeTo (os);
                }
            }
        }
        if (auto* pianoMidi = std::getenv ("RENDERTEST_PIANO_MIDI"))
        {
            // Un MIDI cualquiera, tocado con el piano (programa 0) del SoundFont o del FM: audio de prueba para transcribir
            juce::String sfError;
            if (auto* sf = std::getenv ("RENDERTEST_SF"))
                gmmap::loadSoundFont (juce::File (sf), sfError);
            juce::MidiFile mf;
            juce::FileInputStream in { juce::File { juce::String (pianoMidi) } };
            if (in.openedOk() && mf.readFrom (in))
            {
                mf.convertTimestampTicksToSeconds();
                juce::MidiMessageSequence all;
                for (int t = 0; t < mf.getNumTracks(); ++t)
                    all.addSequence (*mf.getTrack (t), 0.0);
                all.updateMatchedPairs();
                const double sr = 44100.0;
                const int total = (int) (sr * (all.getEndTime() + 3.0));
                juce::AudioBuffer<float> out (2, total);
                out.clear();
                BasicSynth synth;
                synth.setPatch (SynthPatch::generalMidiPatch (gmmap::soundFontFile() != juce::File()));
                synth.setGmProgram (0);
                synth.prepareToPlay (sr, 512);
                juce::AudioBuffer<float> block (2, 512);
                int ev = 0;
                for (int off = 0; off < total; off += 512)
                {
                    juce::MidiBuffer slice;
                    while (ev < all.getNumEvents() && (int) (all.getEventPointer (ev)->message.getTimeStamp() * sr) < off + 512)
                    {
                        auto m = all.getEventPointer (ev++)->message;
                        if (m.isNoteOnOrOff() || m.isController())
                        {
                            m.setChannel (1);
                            slice.addEvent (m, juce::jlimit (0, 511, (int) (m.getTimeStamp() * sr) - off));
                        }
                    }
                    block.clear();
                    synth.processBlock (block, slice);
                    for (int ch = 0; ch < 2; ++ch)
                        out.addFrom (ch, off, block, ch, 0, juce::jmin (512, total - off));
                }
                juce::File wavFile { juce::String (std::getenv ("RENDERTEST_PIANO_WAV")) };
                wavFile.deleteFile();
                juce::WavAudioFormat wav;
                if (auto w = std::unique_ptr<juce::AudioFormatWriter> (wav.createWriterFor (new juce::FileOutputStream (wavFile), sr, 2, 16, {}, 0)))
                    w->writeFromAudioSampleBuffer (out, 0, total);
            }
            gmmap::clearSoundFont();
        }
        if (auto* demo = std::getenv ("RENDERTEST_DEMO"))
        {
            juce::String sfError;
            if (auto* sf = std::getenv ("RENDERTEST_SF"))
                gmmap::loadSoundFont (juce::File (sf), sfError);
            // Muestra para escuchar: una frase con varios instrumentos del General MIDI interno
            const int progs[] = { 0, 4, 24, 25, 40, 42, 48, 52, 56, 60, 65, 68, 71, 73, 33, 46 };
            const int phrase[] = { 60, 64, 67, 72, 67, 64, 60 };
            const double sr = 44100.0;
            juce::AudioBuffer<float> all (2, (int) (sr * 3.2 * 16));
            all.clear();
            int pos = 0;
            for (int prog : progs)
            {
                BasicSynth synth;
                synth.setPatch (SynthPatch::generalMidiPatch (gmmap::soundFontFile() != juce::File()));
                synth.setGmProgram (prog);
                synth.prepareToPlay (sr, 512);
                juce::MidiBuffer midi;
                const int step = (int) (sr * 0.32);
                for (int n = 0; n < 7; ++n)
                {
                    const int note = phrase[n] - (prog >= 32 && prog < 40 ? 24 : 0);
                    midi.addEvent (juce::MidiMessage::noteOn (1, note, (juce::uint8) (70 + 8 * (n % 3))), n * step);
                    midi.addEvent (juce::MidiMessage::noteOff (1, note), n * step + (n == 6 ? step * 2 : step - 800));
                }
                juce::AudioBuffer<float> block (2, 512);
                for (int off = 0; off < (int) (sr * 3.2); off += 512)
                {
                    juce::MidiBuffer slice;
                    for (const auto m : midi)
                        if (m.samplePosition >= off && m.samplePosition < off + 512)
                            slice.addEvent (m.getMessage(), m.samplePosition - off);
                    block.clear();
                    synth.processBlock (block, slice);
                    for (int ch = 0; ch < 2; ++ch)
                        all.addFrom (ch, pos + off, block, ch, 0, juce::jmin (512, all.getNumSamples() - pos - off));
                }
                pos += (int) (sr * 3.2);
            }
            juce::File out (demo);
            out.deleteFile();
            juce::WavAudioFormat wav;
            if (auto w = std::unique_ptr<juce::AudioFormatWriter> (wav.createWriterFor (new juce::FileOutputStream (out), sr, 2, 16, {}, 0)))
                w->writeFromAudioSampleBuffer (all, 0, all.getNumSamples());
            gmmap::clearSoundFont();
        }
        check (allSound, "General MIDI interno: los 128 suenan");
        {
            // Con vibrato, filtro, ruido y golpe: sin saturar ni dar valores raros, en grave, medio y agudo
            bool sane = true;
            for (int prog = 0; prog < 128 && sane; ++prog)
                for (int note : { 36, 60, 96 })
                {
                    BasicSynth synth;
                    synth.setPatch (SynthPatch::generalMidiPatch());
                    synth.setGmProgram (prog);
                    synth.prepareToPlay (48000.0, 512);
                    juce::AudioBuffer<float> buf (2, 512);
                    juce::MidiBuffer midi;
                    midi.addEvent (juce::MidiMessage::noteOn (1, note, (juce::uint8) 127), 0);
                    float peak = 0.0f;
                    for (int b = 0; b < 60; ++b)
                    {
                        synth.processBlock (buf, midi);
                        midi.clear();
                        for (int ch = 0; ch < 2; ++ch)
                            for (int k = 0; k < 512; ++k)
                            {
                                const float v = buf.getSample (ch, k);
                                if (! std::isfinite (v)) sane = false;
                                peak = std::max (peak, std::abs (v));
                            }
                    }
                    if (peak > 0.95f)
                    {
                        std::cout << "  programa " << prog << " nota " << note << " pico " << peak << std::endl;
                        sane = false;
                    }
                }
            check (sane, "General MIDI interno: sonidos realistas sin saturar");
        }
        check (render (10, 0, 36) > 0.01 && render (10, 0, 38) > 0.01 && render (10, 0, 42) > 0.001 && render (10, 0, 49) > 0.001,
               "General MIDI interno: batería (bombo, caja, charles, platos)");
        {
            // Juegos de batería: el mismo golpe suena distinto en cada uno
            const int kits[] = { 0, 8, 16, 24, 25, 32, 40, 48 };
            std::set<long> kicks, snares;
            for (int k : kits)
            {
                kicks.insert (std::lround (render (10, k, 36) * 1.0e5));
                snares.insert (std::lround (render (10, k, 38) * 1.0e5));
            }
            check (kicks.size() >= 6 && snares.size() >= 6, "General MIDI interno: juegos de batería distintos");
        }
        bool drums = false;
        const int flute = guessProgramFromName ("Flute (Classic)", drums);
        const bool f1 = flute == 73 && ! drums;
        const int kit = guessProgramFromName ("Electric Drum Kit", drums);
        const bool f2 = kit == 24 && drums;
        const int horn = guessProgramFromName ("French Horn (Classic)", drums);
        const int cello = guessProgramFromName ("Violonchelo", drums);
        const int steel = guessProgramFromName ("Steel Drums", drums);
        check (f1 && f2 && horn == 60 && cello == 42 && steel == 114 && ! drums && validDrumKit (118) == 0 && validDrumKit (25) == 25,
               "General MIDI: instrumento por el nombre y juegos de batería");
    }

    // Letra: guardar, exportar e importar (también la de los karaoke, sin guiones)
    {
        auto check = [] (bool ok, const char* what) { std::cout << what << ": " << (ok ? "ok" : "FALLO") << std::endl; };
        auto dir = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("ss_lyrics");
        dir.createDirectory();
        Song song;
        auto& t = song.addTrack ("Voz", Clef::Treble);
        for (int i = 0; i < 4; ++i)
        {
            Note n; n.id = song.newId(); n.start = i * kPPQ; n.length = kPPQ; n.pitch = 60 + i;
            t.notes.push_back (n);
        }
        t.setLyric (0, "Can-", song.newId());
        t.setLyric (kPPQ, "ta", song.newId());
        t.setLyric (2 * kPPQ, txt ("canción"), song.newId());
        song.lyricFontName = "Serif";
        song.lyricFontSize = 120;
        juce::String err;
        Song back, fromMidi;
        const bool saved = io::saveProject (song, dir.getChildFile ("l.session"), err) && io::loadProject (dir.getChildFile ("l.session"), back, err);
        const bool exported = io::exportMidi (song, dir.getChildFile ("l.mid"), err) && io::importMidi (dir.getChildFile ("l.mid"), fromMidi, err);
        auto same = [] (const Song& a) { const auto& l = a.tracks[0].lyrics; return l.size() == 3 && l[0].text == "Can-" && l[1].text == "ta" && l[2].text == txt ("canción") && l[2].tick == 2 * kPPQ; };
        check (saved && same (back) && back.lyricFontName == "Serif" && back.lyricFontSize == 120 && exported && same (fromMidi),
               "letra: guardar, exportar e importar MIDI");

        // Karaoke: la letra va en una pista sin notas, y las sílabas sin espacio detrás siguen
        juce::MidiFile mf;
        mf.setTicksPerQuarterNote (kPPQ);
        juce::MidiMessageSequence words, notes;
        const char* syl[] = { "Hel", "lo ", "/world" };
        for (int i = 0; i < 3; ++i)
        {
            words.addEvent (juce::MidiMessage::textMetaEvent (5, syl[i]), i * kPPQ);
            notes.addEvent (juce::MidiMessage::noteOn (1, 60 + i, (juce::uint8) 90), i * kPPQ);
            notes.addEvent (juce::MidiMessage::noteOff (1, 60 + i), i * kPPQ + 400);
        }
        mf.addTrack (words);
        mf.addTrack (notes);
        {
            juce::FileOutputStream os (dir.getChildFile ("k.mid"));
            os.setPosition (0); os.truncate();
            mf.writeTo (os);
        }
        Song kar;
        const bool kok = io::importMidi (dir.getChildFile ("k.mid"), kar, err);
        const auto& kl = kar.tracks.empty() ? std::vector<Lyric>() : kar.tracks[0].lyrics;
        check (kok && kl.size() == 3 && kl[0].text == "Hel-" && kl[1].text == "lo" && kl[2].text == "world",
               "letra: karaoke (pista aparte y sílabas unidas)");
        dir.deleteRecursively();
    }

    // Separación en sílabas
    {
        auto check = [] (bool ok, const char* what) { std::cout << what << ": " << (ok ? "ok" : "FALLO") << std::endl; };
        using hyphen::Language;
        auto h = [] (const char* w, Language l) { return hyphen::syllables (juce::String::fromUTF8 (w), l).joinIntoString ("-"); };
        const char* es[][2] = { { "canción", "can-ción" }, { "construcción", "cons-truc-ción" }, { "ahora", "a-ho-ra" },
                                { "poesía", "po-e-sí-a" }, { "aire", "ai-re" }, { "guitarra", "gui-ta-rra" }, { "instante", "ins-tan-te" },
                                { "rey", "rey" }, { "ayer", "a-yer" }, { "pingüino", "pin-güi-no" }, { "queso", "que-so" },
                                { "llueve,", "llue-ve," }, { "¡Hola!", "¡Ho-la!" }, { "chocolate", "cho-co-la-te" }, { "país", "pa-ís" } };
        bool okEs = true;
        for (auto& p : es)
            if (h (p[0], Language::Spanish) != juce::String::fromUTF8 (p[1]))
            {
                okEs = false;
                std::cout << "  " << p[0] << " -> " << h (p[0], Language::Spanish) << std::endl;
            }
        check (okEs, "sílabas: español");
        const bool okIt = h ("pasta", Language::Italian) == "pa-sta" && h ("bello", Language::Italian) == "bel-lo"
                          && h ("figlio", Language::Italian) == "fi-glio" && h ("bagno", Language::Italian) == "ba-gno";
        if (! okIt) std::cout << "  " << h ("pasta", Language::Italian) << " " << h ("bello", Language::Italian) << " " << h ("figlio", Language::Italian) << " " << h ("bagno", Language::Italian) << std::endl;
        check (okIt, "sílabas: italiano");
        std::cout << "  en: " << h ("beautiful", Language::English) << " " << h ("together", Language::English) << " " << h ("remember", Language::English)
                  << " | de: " << h ("Wunderbar", Language::German) << " " << h ("Freundschaft", Language::German)
                  << " | fr: " << h ("chanson", Language::French) << " " << h ("liberté", Language::French) << std::endl;
        check (h ("beautiful", Language::English).contains ("-") && h ("Wunderbar", Language::German).contains ("-"), "sílabas: patrones (inglés, alemán)");
        const auto t = hyphen::tokens (hyphen::hyphenate (juce::String::fromUTF8 ("Es-ta es la canción _ de~a"), Language::Spanish));
        check (t.joinIntoString ("|") == juce::String::fromUTF8 ("Es-|ta|es|la|can-|ción||de\xe2\x80\xbf" "a"), "letra completa: reparto en notas");
    }

    // Letra: correr sílabas (hueco, atrás, borrar y traer) y poner letra completa
    {
        auto check = [] (bool ok, const char* what) { std::cout << what << ": " << (ok ? "ok" : "FALLO") << std::endl; };
        Song song;
        auto& t = song.addTrack ("Voz", Clef::Treble);
        for (int i = 0; i < 6; ++i)
        {
            Note n; n.id = song.newId(); n.start = i * kPPQ; n.length = kPPQ; n.pitch = 60;
            t.notes.push_back (n);
        }
        auto id = [&song] { return song.newId(); };
        t.placeLyrics (0, hyphen::tokens ("a b c d"), true, id);
        auto line = [&t]
        {
            juce::StringArray s;
            for (auto& l : t.lyrics) s.add (juce::String (l.tick / kPPQ) + ":" + l.text);
            return s.joinIntoString (" ");
        };
        const auto s0 = line();
        t.shiftLyrics (kPPQ, 1, id);            // hueco en la 2.ª nota
        const auto s1 = line();
        t.shiftLyrics (2 * kPPQ, -1, id);       // y se deshace
        const auto s2 = line();
        t.deleteLyricRipple (kPPQ, id);         // borrar "b" y traer c, d
        const auto s3 = line();
        t.shiftLyrics (kPPQ, -1, id);           // c sobre a: misma nota
        const auto s4 = line();
        t.placeLyrics (4 * kPPQ, hyphen::tokens ("x y z"), true, id); // sobra una: más allá de la última nota
        const auto s5 = line();
        const bool ok = s0 == "0:a 1:b 2:c 3:d" && s1 == "0:a 2:b 3:c 4:d" && s2 == s0 && s3 == "0:a 1:c 2:d"
                        && s4 == juce::String::fromUTF8 ("0:a\xe2\x80\xbf" "c 1:d") && s5 == juce::String::fromUTF8 ("0:a\xe2\x80\xbf" "c 1:d 4:x 5:y 6:z");
        if (! ok) std::cout << (s0 == "0:a 1:b 2:c 3:d") << (s1 == "0:a 2:b 3:c 4:d") << (s2 == s0) << (s3 == "0:a 1:c 2:d") << (s4 == juce::String::fromUTF8 ("0:a\xe2\x80\xbf" "c 1:d")) << std::endl;
        if (! ok) std::cout << "  " << s0 << " | " << s1 << " | " << s2 << " | " << s3 << " | " << s4 << " | " << s5 << std::endl;
        check (ok, "letra: correr, borrar y poner letra completa");
    }

    // Articulaciones y legato: cuánto suenan; glissando: pitch bend hasta la nota siguiente
    {
        auto check = [] (bool ok, const char* what) { std::cout << what << ": " << (ok ? "ok" : "FALLO") << std::endl; };
        Song song;
        auto& t = song.addTrack ("A", Clef::Treble);
        for (int i = 0; i < 6; ++i)
        {
            Note n; n.id = song.newId(); n.start = i * kPPQ; n.length = kPPQ; n.pitch = 60 + i * 2; n.fill = 90;
            t.notes.push_back (n);
        }
        t.notes[0].articulation = art::Staccato;
        t.notes[1].articulation = art::Staccato | art::Tenuto;
        t.notes[2].articulation = art::Accent;
        Mark slur; slur.id = song.newId(); slur.type = Mark::Type::Slur; slur.tick = 3 * kPPQ; slur.value = 2 * kPPQ;
        t.marks.push_back (slur);
        const bool lengths = t.playedLength (t.notes[0]) == kPPQ / 2 && t.playedLength (t.notes[1]) == kPPQ * 3 / 4
                             && t.playedVelocity (t.notes[2]) > t.notes[2].velocity && t.playedLength (t.notes[3]) > kPPQ
                             && t.playedLength (t.notes[5]) == kPPQ * 9 / 10;
        t.notes[4].gliss = true;
        int bends = 0, last = -1;
        io::glissEvents (t, t.notes[4], 1, [&] (double, const juce::MidiMessage& m) { ++bends; last = m.getPitchWheelValue(); });
        BasicSynth synth;
        synth.prepareToPlay (48000.0, 512);
        juce::AudioBuffer<float> buf (2, 512);
        juce::MidiBuffer midi;
        for (auto& m : io::glissSetup (1)) midi.addEvent (m, 0);
        synth.processBlock (buf, midi);
        check (lengths && bends > 8 && last == 8192 && synth.getBendRange() == io::kGlissBendRange,
               "articulaciones, legato y glissando (cómo suenan)");
    }

    // Mapa General MIDI: sonido propio, exportar e importar; SoundFont (.sf2)
    {
        auto check = [] (bool ok, const char* what) { std::cout << what << ": " << (ok ? "ok" : "FALLO") << std::endl; };
        auto custom = SynthPatch::builtIns()[2];
        gmmap::setPatch (40, custom);
        const auto dir = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("ss_gmmap");
        dir.createDirectory();
        const auto f = dir.getChildFile ("mapa.json");
        const bool exported = gmmap::exportTo (f);
        gmmap::resetAll();
        const bool resetOk = ! gmmap::isCustom (40);
        juce::String err;
        const bool imported = gmmap::importFrom (f, err) && gmmap::isCustom (40) && ! gmmap::isCustom (41)
                              && juce::approximatelyEqual (gmmap::patchFor (40).fmRatio, custom.fmRatio);
        gmmap::resetAll();
        check (exported && resetOk && imported, "mapa GM: sonido propio, exportar e importar");

        {
            // El set de cada pista: lo nuevo, OPL; una obra de antes (sin el set), SF2; y lo elegido se guarda
            const auto fresh = SynthPatch::newTrackPatch();
            auto old = SynthPatch::generalMidiPatch().toVar();
            old.getDynamicObject()->removeProperty ("set");
            const bool sets = fresh.generalMidi && ! fresh.recorded && SynthPatch::fromVar (old).recorded
                              && SynthPatch::fromJson (SynthPatch::generalMidiPatch (true).toJson()).recorded
                              && ! SynthPatch::fromJson (fresh.toJson()).recorded && ! BasicSynth().isRecorded();
            check (sets, "General MIDI: lo nuevo con OPL, lo de antes con SF2, y se guarda en la pista");
        }
        const juce::File sf2 ("/tmp/tsf/florestan-subset.sf2");
        if (sf2.existsAsFile())
        {
            const bool loaded = gmmap::loadSoundFont (sf2, err);
            BasicSynth synth;
            const bool oplFirst = ! synth.usesSoundFont();
            synth.setPatch (SynthPatch::generalMidiPatch (true));
            synth.prepareToPlay (48000.0, 512);
            synth.setGmProgram (0);
            juce::AudioBuffer<float> buf (2, 512);
            juce::MidiBuffer midi;
            midi.addEvent (juce::MidiMessage::noteOn (1, 60, (juce::uint8) 100), 0);
            double sum = 0;
            for (int b = 0; b < 20; ++b) { synth.processBlock (buf, midi); midi.clear(); sum += buf.getRMSLevel (0, 0, 512); }
            check (loaded && oplFirst && synth.usesSoundFont() && sum > 0.01, "SoundFont (.sf2): carga y suena");
            gmmap::clearSoundFont();
        }
        dir.deleteRecursively();
    }

    // Partitura en PDF (RENDERTEST_PDF=archivo.mid la imprime en /tmp/partitura.pdf)
    {
        auto check = [] (bool ok, const char* what) { std::cout << what << ": " << (ok ? "ok" : "FALLO") << std::endl; };
        Song song;
        const auto src = juce::SystemStats::getEnvironmentVariable ("RENDERTEST_PDF", {});
        juce::String err;
        if (src.isNotEmpty())
            io::importMidi (juce::File (src), song, err);
        else
        {
            auto& t = song.addTrack ("Voz", Clef::Treble);
            for (int i = 0; i < 64; ++i)
            {
                Note n; n.id = song.newId(); n.start = i * kPPQ / 2; n.length = kPPQ / 2; n.pitch = 60 + (i * 5) % 14;
                t.notes.push_back (n);
                if (i % 2 == 0) t.setLyric (n.start, i % 4 == 0 ? "la-" : "ra", song.newId());
            }
            // Articulaciones, glissando y ligadura de expresión
            const int arts[] = { art::Staccato, art::Staccato | art::Tenuto, art::Tenuto, art::Accent, art::Marcato, art::Staccatissimo };
            for (int i = 0; i < 6; ++i) t.notes[(size_t) i].articulation = arts[i];
            t.notes[8].gliss = true;
            Mark slur; slur.id = song.newId(); slur.type = Mark::Type::Slur; slur.tick = t.notes[10].start; slur.value = t.notes[14].start - slur.tick;
            t.marks.push_back (slur);
            auto& p = song.addTrack ("Piano", Clef::Grand);
            for (int i = 0; i < 32; ++i)
            {
                Note n; n.id = song.newId(); n.start = i * kPPQ; n.length = kPPQ; n.pitch = 48 + (i * 3) % 12;
                p.notes.push_back (n);
            }
        }
        MusicFont font;
        PrintOptions o;
        o.title = txt ("Prueba de impresión");
        o.composer = "MIDI Score Recording Session";
        const auto out = juce::File (src.isNotEmpty() ? "/tmp/partitura.pdf" : "/tmp/rt_partitura.pdf");
        int pages = 0;
        const bool ok = exportScorePdf (song, font, o, out, err, &pages);
        juce::MemoryBlock data;
        out.loadFileAsData (data);
        check (ok && pages >= 1 && data.getSize() > 2000 && juce::String::fromUTF8 ((const char*) data.getData(), 5) == "%PDF-",
               "partitura en PDF");
        if (! ok) std::cout << err << std::endl;
    }

    // Exportar audio: WAV y MP3
    {
        auto check = [] (bool ok, const char* what) { std::cout << what << ": " << (ok ? "ok" : "FALLO") << std::endl; };
        auto dir = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("ss_audio_export");
        dir.createDirectory();
        auto writeTone = [] (const juce::File& f, ss::AudioFileSink::Format fmt, int kbps, double seconds, float amp)
        {
            ss::AudioFileSink sink;
            juce::String err;
            if (! sink.open (f, fmt, 44100.0, kbps, err)) return juce::int64 (-1);
            std::vector<float> l (500), r (500);
            double ph = 0.0;
            for (int done = 0; done < (int) (44100 * seconds); done += 500)
            {
                for (int i = 0; i < 500; ++i, ph += 440.0 / 44100.0)
                    l[(size_t) i] = r[(size_t) i] = amp * (float) std::sin (ph * juce::MathConstants<double>::twoPi);
                sink.write (l.data(), r.data(), 500);
            }
            sink.close();
            return sink.clippedSamples();
        };
        auto wav = dir.getChildFile ("t.wav");
        const bool clipOk = writeTone (wav, ss::AudioFileSink::Format::wav16, 0, 2.0, 1.2f) > 0;
        juce::WavAudioFormat wf;
        std::unique_ptr<juce::AudioFormatReader> reader (wf.createReaderFor (wav.createInputStream().release(), true));
        check (reader != nullptr && reader->numChannels == 2 && reader->lengthInSamples == 88500 && reader->bitsPerSample == 16 && clipOk,
               "Exportar audio: WAV de 16 bits (y avisa de los recortes)");
        auto mp3 = dir.getChildFile ("t.mp3");
        writeTone (mp3, ss::AudioFileSink::Format::mp3, 192, 2.0, 0.5f);
        juce::MemoryBlock data;
        mp3.loadFileAsData (data);
        const auto* b = (const juce::uint8*) data.getData();
        // 2 s a 192 kbps = unos 48 KB; cabecera MPEG-1 capa III: FF FB
        check (data.getSize() > 40000 && data.getSize() < 56000 && b[0] == 0xFF && (b[1] & 0xFE) == 0xFA,
               "Exportar audio: MP3 de 192 kbps");
        dir.deleteRecursively();
    }

    // Importar MIDI: finales antes que principios (note-off antes que note-on) y teclas repetidas
    {
        auto check = [] (bool ok, const char* what) { std::cout << what << ": " << (ok ? "ok" : "FALLO") << std::endl; };
        juce::MidiMessageSequence seq;
        auto at = [] (juce::MidiMessage m, double t) { m.setTimeStamp (t); return m; };
        // Acorde de 480 ticks (dos notas) y, en el mismo instante, una nota de duración cero escrita al revés
        seq.addEvent (at (juce::MidiMessage::noteOn (1, 60, (juce::uint8) 80), 0));
        seq.addEvent (at (juce::MidiMessage::noteOn (1, 64, (juce::uint8) 80), 0));
        seq.addEvent (at (juce::MidiMessage::noteOff (1, 67), 0));
        seq.addEvent (at (juce::MidiMessage::noteOn (1, 67, (juce::uint8) 80), 0));
        seq.addEvent (at (juce::MidiMessage::noteOff (1, 60), 480));
        seq.addEvent (at (juce::MidiMessage::noteOff (1, 64), 480));
        // El mismo Sol 20 compases después
        seq.addEvent (at (juce::MidiMessage::noteOff (1, 67), 38400));
        seq.addEvent (at (juce::MidiMessage::noteOn (1, 67, (juce::uint8) 80), 38400));
        // Una nota suelta de duración cero
        seq.addEvent (at (juce::MidiMessage::noteOff (1, 72), 40000));
        seq.addEvent (at (juce::MidiMessage::noteOn (1, 72, (juce::uint8) 80), 40000));
        // Tecla repetida antes de soltarla
        seq.addEvent (at (juce::MidiMessage::noteOn (1, 50, (juce::uint8) 80), 41000));
        seq.addEvent (at (juce::MidiMessage::noteOn (1, 50, (juce::uint8) 80), 41100));
        seq.addEvent (at (juce::MidiMessage::noteOff (1, 50), 41200));
        seq.addEvent (at (juce::MidiMessage::noteOff (1, 50), 41300));
        juce::MidiFile mf;
        mf.setTicksPerQuarterNote (480);
        mf.addTrack (seq);
        const auto f = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("cero.mid");
        f.deleteFile();
        {
            juce::FileOutputStream os (f);
            mf.writeTo (os);
        }
        Song imported;
        juce::String err3;
        const bool ok = io::importMidi (f, imported, err3) && ! imported.tracks.empty();
        auto lengthOf = [&] (int pitch, int start)
        {
            for (auto& t : imported.tracks)
                for (auto& n : t.notes)
                    if (n.pitch == pitch && n.start == start) return n.length;
            return -1;
        };
        auto unsureAt = [&] (int pitch, int start)
        {
            for (auto& t : imported.tracks)
                for (auto& n : t.notes)
                    if (n.pitch == pitch && n.start == start) return n.unsure;
            return false;
        };
        // Como un reproductor: el final suelto no hace nada; la nota suena hasta el siguiente final
        // de esa tecla (o hasta el final de la pista) y queda marcada como dudosa. Nada inventado.
        check (ok && lengthOf (67, 0) == 38400 && unsureAt (67, 0) && lengthOf (60, 0) == 480 && ! unsureAt (60, 0)
               && lengthOf (67, 38400) == 2900 && unsureAt (67, 38400) && lengthOf (72, 40000) == 1300 && unsureAt (72, 40000)
               && lengthOf (50, 41000) == 100 && lengthOf (50, 41100) == 200 && ! unsureAt (50, 41000),
               "importar MIDI: como un reproductor, sin duraciones inventadas");
    }

    {
        // Notas dudosas: el corte automático y las opciones de la revisión salen del propio archivo
        auto check = [] (bool ok, const char* what) { std::cout << what << ": " << (ok ? "ok" : "FALLO") << std::endl; };
        Song s;
        s.tracks.emplace_back();
        auto& t = s.tracks.back();
        auto mk = [&] (int pitch, int start, int length, bool unsure)
        {
            Note n; n.id = s.newId(); n.pitch = pitch; n.start = start; n.length = length; n.unsure = unsure;
            t.notes.push_back (n);
            return n;
        };
        const Note a = mk (60, 0, kPPQ * 20, true);      // dudosa, en acorde con una de negra
        mk (64, 0, kPPQ, false);
        mk (67, 0, kPPQ * 3, false);
        mk (62, kPPQ * 2, kPPQ, false);                   // siguiente comienzo: 2 negras después
        const Note last = mk (65, kPPQ * 8, kPPQ * 5, true); // la última: no hay siguiente
        const auto opts = UnsureReview::optionsFor (s, t, a, a.length);
        std::set<int> lens;
        for (auto& o : opts) lens.insert (o.length);
        check (UnsureReview::untilNextOnset (t, a) == kPPQ * 2 && UnsureReview::untilNextOnset (t, last) == kPPQ * 5
               && opts.size() == lens.size() && opts[0].length == kPPQ * 20 && opts[1].length == kPPQ * 2
               && opts[2].length == kPPQ * 3 && lens.count (kPPQ / 4) == 1,
               "notas dudosas: corte hasta la siguiente nota y opciones sin repetir");
    }

    // Para ver en la imagen: un cambio de compás, una clave de do y un doble sostenido
    project.setMeterAt (2, TimeSig { 3, 8 });
    if (! project.song.tracks.empty() && ! project.song.tracks[0].notes.empty())
    {
        for (auto& n : project.song.tracks[0].notes)
            if (n.start == kPPQ) { n.pitch = 74; n.spelling = notation::kExactAlterBase + 2; }  // Do## 5
            else if (n.start == 0 && n.length == 4 * kPPQ) { n.pitch = 62; n.spelling = notation::kExactAlterBase + 2; }
    }
    if (project.song.tracks.size() > 1)
        project.setClef (1, Clef::Alto);
    // Una nota más larga que el compás (redonda en el 3/8 y blanca con puntillo cruzando la barra)
    if (! project.song.tracks.empty())
    {
        Note n;
        n.id = project.song.newId();
        n.start = project.song.measureStart (2) + kPPQ / 2;
        n.length = kPPQ * 4;
        n.pitch = 67;
        project.song.tracks[0].notes.push_back (n);
        project.song.tracks[0].sortNotes();
    }

    // Medida de rendimiento (RENDERTEST_BENCH=obra.mid): cuánto tarda en dibujarse entera y una franja
    const auto bench = juce::SystemStats::getEnvironmentVariable ("RENDERTEST_BENCH", {});
    if (bench.isNotEmpty())
    {
        juce::String e;
        io::importMidi (juce::File (bench), project.song, e);
        project.currentTrack = 0;
    }

    MusicFont font;
    ScoreCanvas canvas (project, font);
    canvas.setSize (1400, canvas.totalHeight());
    canvas.pxPerTick = 0.16;
    {
        // Las muescas de la regla: ninguna más pequeña que la figura, y siempre cabe entera (en corcheas = 240)
        const auto num0 = project.song.timeSigNum, den0 = project.song.timeSigDen;
        const auto changes = std::exchange (project.song.meterChanges, {});
        auto slots = [&] (int num, int den, int figure, std::vector<int> want, const char* what)
        {
            project.song.timeSigNum = num; project.song.timeSigDen = den;
            const auto got = canvas.slotsFor (0, figure);
            juce::StringArray s; for (int t : got) s.add (juce::String (t / 480.0));
            std::cout << "muescas, " << what << ": " << (got == want ? "ok" : "FALLO") << " (" << s.joinIntoString (" ") << ")" << std::endl;
        };
        slots (4, 4, 1920, { 0 }, "redonda en 4/4");
        slots (4, 4, 960, { 0, 960 }, "blanca en 4/4, en 1 y 3");
        slots (4, 4, 480, { 0, 480, 960, 1440 }, "negra en 4/4");
        slots (4, 4, 720, { 0, 960 }, "negra con puntillo en 4/4");
        slots (4, 4, 360, { 0, 480, 960, 1440 }, "corchea con puntillo en 4/4");
        slots (4, 4, 320, { 0, 320, 640, 960, 1280, 1600 }, "tresillo de negras en 4/4");
        slots (3, 4, 960, { 0 }, "blanca en 3/4");
        slots (3, 4, 1440, { 0 }, "blanca con puntillo en 3/4");
        slots (6, 8, 720, { 0, 720 }, "negra con puntillo en 6/8");
        slots (6, 8, 480, { 0, 720 }, "negra en 6/8");
        slots (6, 8, 240, { 0, 240, 480, 720, 960, 1200 }, "corchea en 6/8");
        slots (7, 8, 480, { 0, 480, 960 }, "negra en 7/8");
        slots (2, 4, 1920, { 0 }, "redonda en 2/4 (no cabe: al principio)");
        project.song.timeSigNum = num0; project.song.timeSigDen = den0; project.song.meterChanges = changes;
        const bool f = ScoreCanvas::figureOf (480) == 480 && ScoreCanvas::figureOf (430) == 480 && ScoreCanvas::figureOf (720) == 720
                       && ScoreCanvas::figureOf (320) == 320 && ScoreCanvas::figureOf (300) == 240 && ScoreCanvas::figureOf (12) == 60;
        std::cout << "figura de una duración: " << (f ? "ok" : "FALLO") << std::endl;
    }
    if (bench.isNotEmpty())
    {
        canvas.setSize (1366, juce::jmin (900, canvas.totalHeight()));
        double playhead = 0.0;
        canvas.getPlayhead = [&] { return playhead; };
        juce::Image img (juce::Image::ARGB, canvas.getWidth(), canvas.getHeight(), true);
        auto time = [&] (int runs, juce::Rectangle<int> clip)
        {
            const double t0 = juce::Time::getMillisecondCounterHiRes();
            for (int k = 0; k < runs; ++k)
            {
                playhead = canvas.scrollTick + 200.0 * k;
                juce::Graphics g (img);
                g.reduceClipRegion (clip);
                canvas.paintEntireComponent (g, false);
            }
            return (juce::Time::getMillisecondCounterHiRes() - t0) / runs;
        };
        canvas.scrollTick = project.song.measureStart (juce::SystemStats::getEnvironmentVariable ("RENDERTEST_BENCH_MEASURE", "4").getIntValue());
        std::cout << "dibujo entero: " << time (20, canvas.getLocalBounds()) << " ms" << std::endl;
        CALLGRIND_START_INSTRUMENTATION;
        std::cout << "franja de 60 px: " << time (60, { 640, 0, 60, canvas.getHeight() }) << " ms" << std::endl;
        CALLGRIND_STOP_INSTRUMENTATION;
        // Lo pintado a franjas tiene que ser igual que lo pintado entero
        playhead = -1.0;
        canvas.getPlayhead = nullptr;
        juce::Image whole (juce::Image::ARGB, canvas.getWidth(), canvas.getHeight(), true), strips = whole.createCopy();
        { juce::Graphics g (whole); canvas.paintEntireComponent (g, false); }
        for (int x = 0; x < canvas.getWidth(); x += 37)
        {
            juce::Graphics g (strips);
            g.reduceClipRegion (x, 0, 37, canvas.getHeight());
            canvas.paintEntireComponent (g, false);
        }
        int diff = 0;
        for (int y = 0; y < whole.getHeight(); ++y)
            for (int x = 0; x < whole.getWidth(); ++x)
                diff += whole.getPixelAt (x, y) != strips.getPixelAt (x, y) ? 1 : 0;
        std::cout << "pixeles distintos pintando a franjas: " << diff << std::endl;
        juce::PNGImageFormat png;
        juce::FileOutputStream a (juce::File ("/tmp/bench_entera.png")); a.setPosition (0); a.truncate(); png.writeImageToStream (whole, a);
        juce::FileOutputStream b (juce::File ("/tmp/bench_franjas.png")); b.setPosition (0); b.truncate(); png.writeImageToStream (strips, b);
        return 0;
    }

    {
        // Instrumento de muestras: los archivos de prueba de tools/muestras/hacer_pruebas.py (si están en /tmp/smp)
        const juce::File dir ("/tmp/smp");
        if (dir.isDirectory())
        {
            bool all = true;
            for (auto& f : dir.findChildFiles (juce::File::findFiles, false))
            {
                ss::SampleInstrument inst;
                juce::String why;
                const bool ok = ss::SampleInstrument::load (f, inst, why);
                juce::String line = f.getFileName() + ": ";
                if (! ok)
                {
                    std::cout << "muestras " << line << "FALLO " << why << std::endl;
                    all = false;
                    continue;
                }
                for (auto& smp : inst.samples)
                    line << "[" << smp.name << " " << smp.length() << " x" << smp.data.getNumChannels() << " " << (int) smp.rate << "Hz raiz "
                         << smp.rootNote << " bucle " << (int) smp.loop << " " << smp.loopStart << "-" << smp.loopEnd
                         << " sost " << (int) smp.sustainLoop << " pico " << juce::String (smp.data.getMagnitude (0, smp.length()), 2) << "] ";
                line << "teclas 48->" << inst.keyMap[48] << " 84->" << inst.keyMap[84] << " env " << (int) inst.envelope.points.size();
                // Guardar y leer: lo mismo
                ss::SampleInstrument back;
                const auto mem = inst.toMemory();
                const bool same = ss::SampleInstrument::fromMemory (mem.getData(), mem.getSize(), back)
                                  && back.samples.size() == inst.samples.size()
                                  && back.samples.front().length() == inst.samples.front().length()
                                  && back.samples.front().loopEnd == inst.samples.front().loopEnd
                                  && std::abs (back.samples.front().data.getSample (0, 100) - inst.samples.front().data.getSample (0, 100)) < 0.001f;
                // Que suene: 3 s con la tecla pulsada (con bucle, sigue sonando al final)
                ss::Sampler sampler;
                sampler.setInstrument (inst);
                sampler.prepareToPlay (44100.0, 512);
                juce::AudioBuffer<float> buf (2, 512);
                float firstRms = 0, lastRms = 0;
                for (int b = 0; b < 260; ++b)
                {
                    juce::MidiBuffer midi;
                    if (b == 0) midi.addEvent (juce::MidiMessage::noteOn (1, 60, (juce::uint8) 100), 0);
                    sampler.processBlock (buf, midi);
                    const float rms = buf.getRMSLevel (0, 0, 512);
                    if (b == 5) firstRms = rms;
                    if (b == 255) lastRms = rms;
                }
                const bool loops = inst.samples.front().loop != ss::SampleInstrument::Loop::Off;
                const bool sounds = firstRms > 0.01f && (! loops || inst.envelope.active() || lastRms > 0.01f);
                line << " guardar " << (same ? "ok" : "FALLO") << " suena " << (sounds ? "ok" : "FALLO") << " (" << juce::String (firstRms, 3) << ", " << juce::String (lastRms, 3) << ")";
                all &= same && sounds;
                std::cout << "muestras " << line << std::endl;
            }
            // Como en la captura: bucle normal dentro, el de sostenido pasado el Fin (no vale): con la tecla
            // pulsada tiene que seguir sonando (cuenta el normal); y probar una muestra sin teclas suena
            {
                ss::SampleInstrument inst;
                ss::SampleInstrument::Sample smp;
                smp.data.setSize (1, 97186);
                for (int i = 0; i < smp.data.getNumSamples(); ++i)
                    smp.data.setSample (0, i, 0.5f * std::sin ((float) i * 0.05f));
                smp.rate = 44100.0;
                smp.start = 11529; smp.end = 30013;
                smp.loop = ss::SampleInstrument::Loop::Forward; smp.loopStart = 15721; smp.loopEnd = 22200;
                smp.sustainLoop = ss::SampleInstrument::Loop::PingPong; smp.sustainStart = 26869; smp.sustainEnd = 39922;
                inst.samples.push_back (smp);
                inst.samples.push_back (smp);
                inst.setKeys (0, 0, 127); // la segunda, sin teclas
                ss::Sampler sampler;
                sampler.setInstrument (inst);
                sampler.prepareToPlay (44100.0, 512);
                juce::AudioBuffer<float> buf (2, 512);
                float lastRms = 0;
                sampler.auditionSample (1, 60, 0); // la que no tiene teclas
                for (int b = 0; b < 200; ++b)
                {
                    juce::MidiBuffer midi;
                    sampler.processBlock (buf, midi);
                    if (b == 190) lastRms = buf.getRMSLevel (0, 0, 512);
                }
                const bool ok = lastRms > 0.05f;
                std::cout << "muestras bucle pasado el Fin y muestra sin teclas: " << (ok ? "ok" : "FALLO") << " (" << lastRms << ")" << std::endl;
                all &= ok;
            }
            std::cout << "muestras: " << (all ? "ok" : "FALLO") << std::endl;
            // La ventana del instrumento, con el XI de prueba (en /tmp/smp_editor.png)
            ss::SampleInstrument inst;
            juce::String why;
            if (ss::SampleInstrument::load (dir.getChildFile ("prueba.xi"), inst, why))
            {
                ss::Sampler sampler;
                sampler.setInstrument (inst);
                std::unique_ptr<juce::AudioProcessorEditor> ed (sampler.createEditor());
                ed->setSize (1040, 670);
                auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 1.0f);
                juce::File ("/tmp/smp_editor.png").deleteFile();
                juce::FileOutputStream so (juce::File ("/tmp/smp_editor.png"));
                juce::PNGImageFormat().writeImageToStream (img, so);
            }
        }
    }

    {
        // El instrumento aditivo: cada sonido de fábrica suena sin pasarse, y su ventana se dibuja (en /tmp/aditivo_editor.png)
        bool all = true;
        int count = 0;
        for (auto& bank : ss::additivebank::factoryBanks())
            for (auto& p : bank.patches)
            {
                ss::AdditiveSynth s;
                s.setPatch (p, false);
                s.setPlayConfigDetails (0, 2, 48000.0, 512);
                s.prepareToPlay (48000.0, 512);
                float peak = 0.0f;
                for (int b = 0; b < 60; ++b)
                {
                    juce::AudioBuffer<float> out (2, 512);
                    juce::MidiBuffer midi;
                    if (b == 0)
                        for (size_t z = 0; z < p.zones.size() && z < 3; ++z)
                            midi.addEvent (juce::MidiMessage::noteOn (1, p.percussion ? p.zones[z].low : juce::roundToInt (p.zones[z].root), (juce::uint8) 100), 0);
                    s.processBlock (out, midi);
                    peak = juce::jmax (peak, out.getMagnitude (0, 512));
                }
                const bool ok = peak > 0.01f && peak < 1.0f;
                if (! ok) std::cout << "aditivo " << p.name << ": FALLO (pico " << peak << ")" << std::endl;
                all &= ok;
                ++count;
            }
        std::cout << "aditivo, " << count << " sonidos de fabrica: " << (all && count > 0 ? "ok" : "FALLO") << std::endl;
        ss::AdditiveSynth synth;
        std::unique_ptr<juce::AudioProcessorEditor> ed (synth.createEditor());
        auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 1.0f);
        juce::File ("/tmp/aditivo_editor.png").deleteFile();
        juce::FileOutputStream so (juce::File ("/tmp/aditivo_editor.png"));
        juce::PNGImageFormat().writeImageToStream (img, so);
        // Las ventanas de los demás instrumentos del programa y la del aditivo con curva, para verlas juntas
        auto shot = [] (juce::AudioProcessor& p, const char* path)
        {
            std::unique_ptr<juce::AudioProcessorEditor> e (p.createEditor());
            if (e == nullptr) return;
            const auto image = e->createComponentSnapshot (e->getLocalBounds(), true, 1.0f);
            juce::File (path).deleteFile();
            juce::FileOutputStream out { juce::File (path) };
            juce::PNGImageFormat().writeImageToStream (image, out);
        };
        ss::additiveview::curve() = true;
        shot (synth, "/tmp/aditivo_curva.png");
        ss::additiveview::curve() = false;
        ss::Dx7Synth fm6;
        shot (fm6, "/tmp/fm6_editor.png");
        ss::BasicSynth fm;
        fm.setPatch (ss::SynthPatch::builtIns().front());
        shot (fm, "/tmp/fm_editor.png");
        ss::Sampler emptySampler;
        shot (emptySampler, "/tmp/smp_vacio.png");
    }

    {
        {
            // El piano roll: la misma música que la partitura, en su mismo sitio a lo ancho y con sus mismas normas
            auto check = [] (bool ok, const char* what) { std::cout << what << ": " << (ok ? "ok" : "FALLO") << std::endl; };
            ss::Project pr;
            if (pr.song.tracks.empty())
                pr.song.addTrack ("Piano", ss::Clef::Treble);
            pr.currentTrack = 0;
            pr.song.tracks[0].notes.clear();
            auto add = [&] (int start, int pitch, int length)
            {
                ss::Note n;
                n.id = pr.song.newId();
                n.start = start; n.pitch = pitch; n.length = length; n.velocity = 80; n.fill = 100;
                pr.song.tracks[0].notes.push_back (n);
                return n.id;
            };
            const auto a = add (0, 60, 480), b = add (480, 64, 480), c = add (960, 67, 960);
            pr.song.tracks[0].sortNotes();
            ss::MusicFont rollFont;
            ss::ScoreCanvas sc (pr, rollFont);
            sc.setSize (1200, 400);
            sc.pxPerTick = 0.16;
            ss::PianoRoll roll (pr, sc);
            roll.setSize (1200, 520);
            roll.showTrackNotes();
            using MK = juce::ModifierKeys;
            const MK left (MK::leftButtonModifier), shift (MK::leftButtonModifier | MK::shiftModifier), alt (MK::leftButtonModifier | MK::altModifier);
            auto note = [&] (uint32_t id) { const auto* n = pr.song.tracks[0].findNote (id); return n != nullptr ? *n : ss::Note(); };
            auto has = [&] (uint32_t id) { return pr.song.tracks[0].findNote (id) != nullptr; };
            auto centre = [&] (uint32_t id) { return roll.noteBounds (note (id)).getCentre(); };
            const float quarter = (float) (480 * sc.pxPerTick), row = roll.rowHeight();

            check (std::abs (roll.noteBounds (note (b)).getX() - sc.xForTick (480)) < 0.01f && roll.pitchAtY (roll.yForPitch (64) + 2.0f) == 64
                   && roll.keysWidth() == sc.clefZoneWidth(),
                   "piano roll: cada nota, a lo ancho donde en la partitura (la misma regla), y en su tecla");
            {
                juce::Image shot (juce::Image::ARGB, roll.getWidth(), roll.getHeight(), true);
                { juce::Graphics sg (shot); roll.paintEntireComponent (sg, false); }
                const auto inside = shot.getPixelAt ((int) centre (c).x + 40, (int) centre (c).y), paper = shot.getPixelAt ((int) centre (c).x + 40, (int) centre (c).y - (int) (row * 5));
                check (inside != paper, "piano roll: las notas se pintan como barras");
                juce::File ("/tmp/pianoroll.png").deleteFile();
                juce::FileOutputStream shotOut (juce::File ("/tmp/pianoroll.png"));
                juce::PNGImageFormat().writeImageToStream (shot, shotOut);
            }

            {
                // En papel oscuro (un tema con la partitura oscura): la hoja, para verla (/tmp/pianoroll_oscuro.png)
                const auto coloursBefore = sc.colours;
                sc.setBackground (juce::Colour (0xff1e2126), {}, 0.0f, 0);
                sc.setScoreColours (juce::Colour (0xff8a8f98), juce::Colour (0xffe6e8ec), juce::Colour (0xffe6e8ec));
                juce::Image shot (juce::Image::ARGB, roll.getWidth(), roll.getHeight(), true);
                { juce::Graphics sg (shot); roll.paintEntireComponent (sg, false); }
                const auto r = roll.noteBounds (note (c));
                const auto bar = shot.getPixelAt ((int) r.getRight() - 8, (int) r.getCentreY());
                const auto whiteLane = shot.getPixelAt ((int) r.getRight() + 30, (int) roll.yForPitch (65) + 3); // Fa: tecla blanca
                const auto blackLane = shot.getPixelAt ((int) r.getRight() + 30, (int) roll.yForPitch (66) + 3); // Fa#: negra
                auto apart = [] (juce::Colour x, juce::Colour y)
                {
                    return std::abs (x.getRed() - y.getRed()) + std::abs (x.getGreen() - y.getGreen()) + std::abs (x.getBlue() - y.getBlue());
                };
                check (apart (bar, whiteLane) > 150 && apart (whiteLane, blackLane) >= 6 && whiteLane.getPerceivedBrightness() < 0.3f,
                       "piano roll: en papel oscuro, las barras y los carriles de las teclas negras se distinguen");
                juce::File ("/tmp/pianoroll_oscuro.png").deleteFile();
                juce::FileOutputStream shotOut (juce::File ("/tmp/pianoroll_oscuro.png"));
                juce::PNGImageFormat().writeImageToStream (shot, shotOut);
                sc.setBackground (juce::Colours::white, {}, 0.0f, 0);
                sc.colours = coloursBefore;
            }

            {
                // Los colores salen del tema, de los mismos datos que usa la partitura
                roll.showTrackNotes();
                auto shotNow = [&]
                {
                    juce::Image shot (juce::Image::ARGB, roll.getWidth(), roll.getHeight(), true);
                    juce::Graphics sg (shot);
                    roll.paintEntireComponent (sg, false);
                    return shot;
                };
                auto near = [] (juce::Colour x, juce::Colour y)
                {
                    return std::abs (x.getRed() - y.getRed()) + std::abs (x.getGreen() - y.getGreen()) + std::abs (x.getBlue() - y.getBlue()) < 14;
                };
                const auto coloursBefore = sc.colours;
                const auto lookBefore = sc.trackScoreLook;
                const juce::Colour paper (0xfff3ead2), staff (0xff7a5a30), ink (0xff402a10); // papel hueso, pentagrama y notas sepia
                sc.setBackground (paper, {}, 0.0f, 0);
                sc.setScoreColours (staff, ink, ink);
                const auto r = roll.noteBounds (note (c));
                const int bx = (int) r.getRight() - 8, by = (int) r.getCentreY();        // dentro de una barra
                const int ex = (int) r.getRight() + 30;                                    // donde no hay nada
                const int whiteY = (int) roll.yForPitch (65) + 3, blackY = (int) roll.yForPitch (66) + 3; // Fa y Fa#
                {
                    const auto shot = shotNow();
                    const auto row = sc.rowColour(); // el velo de la pista en edición sobre el papel, como en la partitura
                    check (near (shot.getPixelAt (ex, whiteY), row) && ! near (row, paper),
                           "piano roll: el fondo es el de la pista en edición en la partitura (el papel del tema con su velo)");
                    check (near (shot.getPixelAt (4, whiteY), paper) && near (shot.getPixelAt (4, blackY), ink),
                           "piano roll: las teclas, con el papel y la tinta de las notas del tema");
                    const float strength = 0.30f + 0.70f * (float) note (c).velocity / 127.0f;
                    check (near (shot.getPixelAt (bx, by), row.interpolatedWith (ink, strength)),
                           "piano roll: las barras, de la tinta de las notas del tema (más viva cuanto más fuerte)");
                    const auto blackLane = shot.getPixelAt (ex, blackY);
                    check (near (blackLane, row.interpolatedWith (ink, 0.06f)) && blackLane != shot.getPixelAt (ex, whiteY),
                           "piano roll: las filas de las teclas negras, oscurecidas con esa tinta");
                }
                {
                    // Una pista con color propio: su tono, con la saturación y el brillo que el tema da a esas pistas
                    pr.song.tracks[0].colour = 0xff2060e0;
                    sc.trackScoreLook = {};
                    const auto vivid = shotNow().getPixelAt (bx, by);
                    sc.trackScoreLook.sat = 0.0f;
                    const auto grey = shotNow().getPixelAt (bx, by);
                    check (vivid.getBlue() > vivid.getRed() + 60 && std::abs (grey.getBlue() - grey.getRed()) < 24,
                           "piano roll: en una pista con color, las barras llevan su tono con la saturación del tema");
                    sc.trackScoreLook = {};
                    // Un color que no se distinguiría del papel (amarillo claro sobre hueso): se oscurece lo justo
                    pr.song.tracks[0].colour = 0xfffff2a0;
                    const auto pale = shotNow().getPixelAt (bx, by);
                    check (pale.getPerceivedBrightness() < paper.getPerceivedBrightness() - 0.12f,
                           "piano roll: un color de pista casi como el papel se oscurece hasta verse");
                    // Lo elegido, en una pista con color: con el contorno de la tinta (aunque el color de la pista
                    // se parezca al de lo elegido, se distingue)
                    pr.song.tracks[0].colour = sc.colours.accent.getARGB();
                    pr.selection = { c };
                    const auto chosen = shotNow();
                    pr.clearSelection();
                    check (near (chosen.getPixelAt ((int) r.getCentreX(), (int) std::round (r.getY())), ink) && near (chosen.getPixelAt (bx, by), sc.colours.accent),
                           "piano roll: en una pista con color, lo elegido lleva el contorno de la tinta de las notas");
                    pr.song.tracks[0].colour = 0;
                    sc.trackScoreLook = lookBefore;
                }
                {
                    // La textura del papel y la imagen de detrás de la partitura, también aquí
                    const auto flat = shotNow();
                    style::TextureLook tex;
                    tex.kind = 1;
                    tex.amount = 0.8f;
                    sc.setPaperTexture (tex);
                    const auto textured = shotNow();
                    sc.setPaperTexture ({});
                    int changed = 0;
                    for (int y = whiteY - 2; y < whiteY + 6; ++y)
                        for (int x = ex; x < ex + 40; ++x)
                            changed += textured.getPixelAt (x, y) != flat.getPixelAt (x, y) ? 1 : 0;
                    check (changed > 40, "piano roll: la textura del papel del tema se ve también en el piano roll");
                    juce::Image green (juce::Image::RGB, 64, 64, true);
                    { juce::Graphics ig (green); ig.fillAll (juce::Colour (0xff10c040)); }
                    sc.setBackground (paper, green, 0.5f, 0);
                    const auto withImage = shotNow().getPixelAt (ex, whiteY);
                    sc.setBackground (paper, {}, 0.0f, 0);
                    check (withImage.getGreen() > withImage.getRed() + 40, "piano roll: y la imagen de detrás de la partitura");
                }
                {
                    // Papel oscuro y notas claras: las teclas blancas siguen siendo las claras (un piano se lee igual)
                    const juce::Colour darkPaper (0xff1e2126), lightInk (0xffe6e8ec);
                    sc.setBackground (darkPaper, {}, 0.0f, 0);
                    sc.setScoreColours (juce::Colour (0xff8a8f98), lightInk, lightInk);
                    const auto shot = shotNow();
                    check (near (shot.getPixelAt (4, whiteY), lightInk) && near (shot.getPixelAt (4, blackY), darkPaper),
                           "piano roll: con papel oscuro y notas claras, las teclas blancas son las claras");
                }
                sc.setBackground (juce::Colours::white, {}, 0.0f, 0);
                sc.colours = coloursBefore;
            }

            // La nota: un clic pone una de la figura elegida, en la casilla donde se pulsa y en esa tecla
            pr.tool = ss::Tool::Note;
            pr.setDuration (ss::kPPQ);
            {
                const juce::Point<float> at (sc.xForTick (1920 + 300), roll.yForPitch (72) + row * 0.5f);
                const auto before = pr.song.tracks[0].notes.size();
                roll.pressAt (at, left);
                roll.releaseAt (at, left);
                const auto& ns = pr.song.tracks[0].notes;
                const auto it = std::find_if (ns.begin(), ns.end(), [] (const ss::Note& n) { return n.pitch == 72; });
                check (ns.size() == before + 1 && it != ns.end() && it->start == 1920 && it->length == 480 && pr.selection.count (it->id) == 1
                       && pr.cursorTick == 2400, "piano roll: un clic con la nota pone una de la figura elegida, en su casilla");
                pr.undo();
                check (pr.song.tracks[0].notes.size() == before, "piano roll: y se deshace");
            }

            // La flecha: arrastrar mueve (a los lados, por las muescas de su figura; arriba y abajo, por teclas)
            pr.tool = ss::Tool::Select;
            {
                const auto from = centre (a);
                roll.pressAt (from, left);
                roll.dragTo (from + juce::Point<float> (quarter, -2.0f * row), left);
                roll.releaseAt (from + juce::Point<float> (quarter, -2.0f * row), left);
                check (note (a).start == 480 && note (a).pitch == 62, "piano roll: arrastrar una nota la mueve en el tiempo y de tecla");
                pr.undo();
                check (note (a).start == 0 && note (a).pitch == 60, "piano roll: el arrastre se deshace de una vez");
            }
            {
                // Mayús pulsada después del clic: la mitad de la muesca (como en la partitura)
                const auto from = centre (a);
                roll.pressAt (from, left);
                roll.dragTo (from + juce::Point<float> (quarter * 0.5f, 0.0f), shift);
                roll.releaseAt (from + juce::Point<float> (quarter * 0.5f, 0.0f), shift);
                check (note (a).start == 240 && note (a).pitch == 60, "piano roll: con Mayús después del clic, la mitad de la muesca");
                pr.undo();
            }
            {
                // Alt pulsada después del clic: una copia (la original se queda)
                const auto from = centre (a);
                const auto before = pr.song.tracks[0].notes.size();
                roll.pressAt (from, left);
                roll.dragTo (from + juce::Point<float> (quarter * 2.0f, 0.0f), alt);
                roll.releaseAt (from + juce::Point<float> (quarter * 2.0f, 0.0f), alt);
                const auto& ns = pr.song.tracks[0].notes;
                const auto copies = std::count_if (ns.begin(), ns.end(), [] (const ss::Note& n) { return n.pitch == 60 && n.start == 960; });
                check (ns.size() == before + 1 && note (a).start == 0 && copies == 1, "piano roll: con Alt después del clic, una copia");
                pr.undo();
                check (pr.song.tracks[0].notes.size() == before, "piano roll: la copia se deshace");
            }
            {
                // Mayús arrastrando hacia arriba: solo cambia de tecla
                const auto from = centre (a);
                roll.pressAt (from, left);
                roll.dragTo (from + juce::Point<float> (6.0f, -3.0f * row), shift);
                roll.releaseAt (from + juce::Point<float> (6.0f, -3.0f * row), shift);
                check (note (a).start == 0 && note (a).pitch == 63, "piano roll: Mayús y arrastrar hacia arriba, solo la altura");
                pr.undo();
            }
            {
                // Del final de la barra se tira: más larga, por las muescas de la figura de la paleta
                const auto r = roll.noteBounds (note (b));
                const juce::Point<float> from (r.getRight() - 2.0f, r.getCentreY());
                roll.pressAt (from, left);
                roll.dragTo (from + juce::Point<float> (quarter, 0.0f), left);
                roll.releaseAt (from + juce::Point<float> (quarter, 0.0f), left);
                check (note (b).length == 960 && note (b).start == 480, "piano roll: tirar del final de una barra la alarga");
                pr.undo();
                check (note (b).length == 480, "piano roll: y se deshace");
            }
            {
                // El recuadro elige las que toca
                pr.clearSelection();
                const juce::Point<float> from (sc.xForTick (0) - 5.0f, roll.yForPitch (66)), to (sc.xForTick (900), roll.yForPitch (59) + row);
                roll.pressAt (from, left);
                roll.dragTo (to, left);
                roll.releaseAt (to, left);
                check (pr.selection == std::set<uint32_t> { a, b }, "piano roll: el recuadro elige las notas que toca");
                pr.clearSelection();
            }
            {
                // El carril de la fuerza: pulsar a media altura sobre la barra de una nota
                const float laneTop = (float) roll.notesHeight(), laneH = (float) roll.laneHeight();
                const juce::Point<float> at (sc.xForTick (480) + 1.0f, laneTop + laneH * 0.5f);
                roll.pressAt (at, left);
                roll.releaseAt (at, left);
                check (std::abs (note (b).velocity - 64) <= 3 && note (a).velocity == 80, "piano roll: la fuerza se dibuja en el carril de abajo");
                pr.undo();
                check (note (b).velocity == 80, "piano roll: y se deshace");
                // Con notas elegidas, solo ellas
                pr.selection = { a };
                roll.pressAt (at, left);
                roll.releaseAt (at, left);
                check (note (b).velocity == 80, "piano roll: con notas elegidas, el carril solo cambia esas");
                pr.clearSelection();
            }
            {
                // La rueda sobre una nota, con las combinaciones de la partitura: Ctrl, más larga; Alt, un semitono
                check (roll.wheelAt (centre (a), MK (MK::ctrlModifier), 0.0f, 1.0f) && note (a).length == 960, "piano roll: Ctrl+rueda sobre una nota, más larga");
                pr.undo();
                check (roll.wheelAt (centre (a), MK (MK::altModifier), 0.0f, 1.0f) && note (a).pitch == 61, "piano roll: Alt+rueda sobre una nota, un semitono");
                pr.undo();
                const float before = roll.yForPitch (60);
                check (roll.wheelAt ({ 600.0f, 100.0f }, MK(), 0.0f, 1.0f) && roll.yForPitch (60) > before, "piano roll: la rueda sola sube y baja por el teclado");
            }
            {
                // La goma
                pr.tool = ss::Tool::Eraser;
                roll.showTrackNotes();
                roll.pressAt (centre (c), left);
                roll.releaseAt (centre (c), left);
                check (! has (c) && has (a) && has (b), "piano roll: la goma borra la nota que se pulsa");
                pr.undo();
                pr.tool = ss::Tool::Select;
            }
            {
                // Alt ANTES del clic y arrastrar desde una nota: glissando, con las condiciones de la partitura
                roll.showTrackNotes();
                roll.pressAt (centre (a), alt);
                roll.dragTo (centre (b), alt);
                roll.releaseAt (centre (b), alt);
                check (note (a).gliss && pr.selection == std::set<uint32_t> { a, b },
                       "piano roll: Alt antes del clic y arrastrar hasta la nota siguiente, glissando");
                pr.undo();
                check (! note (a).gliss, "piano roll: y se deshace");
                // Hasta donde no hay nota: se pone una nueva (con la fuerza de la de salida)
                const auto before = pr.song.tracks[0].notes.size();
                const juce::Point<float> empty (sc.xForTick (1920) + 3.0f, roll.yForPitch (72) + row * 0.5f);
                roll.pressAt (centre (c), alt);
                roll.dragTo (empty, alt);
                roll.releaseAt (empty, alt);
                const auto& ns = pr.song.tracks[0].notes;
                const auto made = std::find_if (ns.begin(), ns.end(), [] (const ss::Note& n) { return n.pitch == 72 && n.start == 1920; });
                check (ns.size() == before + 1 && note (c).gliss && made != ns.end() && made->velocity == 80,
                       "piano roll: soltado donde no hay nota, pone una y el glissando llega a ella");
                pr.undo();
                // Hacia atrás no hay glissando
                roll.pressAt (centre (b), alt);
                roll.dragTo (centre (a), alt);
                roll.releaseAt (centre (a), alt);
                check (! note (b).gliss && pr.song.tracks[0].notes.size() == before, "piano roll: hacia una nota anterior, no hay glissando");
                pr.clearSelection();
            }
            {
                // Reproduciendo: la nota que suena cambia al color de lo que suena, y su tecla se enciende
                roll.showTrackNotes();
                auto shotNow = [&]
                {
                    juce::Image shot (juce::Image::ARGB, roll.getWidth(), roll.getHeight(), true);
                    juce::Graphics sg (shot);
                    roll.paintEntireComponent (sg, false);
                    return shot;
                };
                const auto r = roll.noteBounds (note (b));
                const int nx = (int) r.getRight() - 8, ny = (int) r.getCentreY(), kx = roll.keysWidth() - 6;
                const auto still = shotNow();
                sc.getPlayhead = [] { return 600.0; };
                const auto playing = shotNow();
                sc.getPlayhead = nullptr;
                auto near = [] (juce::Colour x, juce::Colour y)
                {
                    return std::abs (x.getRed() - y.getRed()) + std::abs (x.getGreen() - y.getGreen()) + std::abs (x.getBlue() - y.getBlue()) < 12;
                };
                check (near (playing.getPixelAt (nx, ny), sc.colours.sounding) && ! near (still.getPixelAt (nx, ny), sc.colours.sounding),
                       "piano roll: al reproducir, la nota que suena se pinta del color de lo que suena");
                check (playing.getPixelAt (kx, ny) != still.getPixelAt (kx, ny), "piano roll: y su tecla se enciende en el teclado");
                const int px = (int) sc.xForTick (600.0);
                check (playing.getPixelAt (px, 8) != still.getPixelAt (px, 8), "piano roll: la línea de por dónde va la reproducción");
            }
            {
                // Al cambiar el alto (la ventana, el mezclador que se abre), lo que estaba en medio sigue en medio
                roll.showTrackNotes();
                const float before = roll.yForPitch (64) - (float) roll.notesHeight() * 0.5f;
                roll.setSize (1200, 700);
                const float after = roll.yForPitch (64) - (float) roll.notesHeight() * 0.5f;
                check (std::abs (before - after) < 1.0f, "piano roll: al cambiar el alto, lo que estaba en medio sigue en medio");
                roll.setSize (1200, 520);
            }
            {
                // Con el dedo (Android, iPad): un toque con la nota pone una, como un clic; arrastrar en un hueco
                // desplaza la vista (no hace recuadro)
                pr.tool = ss::Tool::Note;
                pr.setDuration (ss::kPPQ);
                roll.showTrackNotes();
                const auto before = pr.song.tracks[0].notes.size();
                const juce::Point<float> at (sc.xForTick (2880) + 10.0f, roll.yForPitch (62) + row * 0.5f);
                roll.pressAt (at, left, true);
                roll.releaseAt (at, left);
                check (pr.song.tracks[0].notes.size() == before + 1, "piano roll: con el dedo, un toque con la nota pone una");
                pr.undo();
                pr.tool = ss::Tool::Select;
                const double scrollBefore = sc.scrollTick;
                const float yBefore = roll.yForPitch (60);
                const juce::Point<float> from (sc.xForTick (2880), roll.yForPitch (70) + 3.0f), to = from + juce::Point<float> (-120.0f, 40.0f);
                roll.pressAt (from, left, true);
                roll.dragTo (from + (to - from) * 0.5f, left);
                roll.dragTo (to, left);
                roll.releaseAt (to, left);
                check (sc.scrollTick > scrollBefore + 100.0 && std::abs (roll.yForPitch (60) - yBefore - 40.0f) < 2.0f && pr.selection.empty(),
                       "piano roll: con el dedo, arrastrar en un hueco desplaza la vista");
                sc.scrollTick = scrollBefore;
                roll.showTrackNotes();
            }
            {
                // Los tres estados de una nota o un símbolo, cada uno con su color del tema: seleccionado, bajo el
                // ratón y sonando. Aquí y en la partitura.
                const auto coloursBefore = sc.colours;
                const juce::Colour chosen (0xff11aa33), over (0xffaa11cc), sound (0xffcc7711);
                sc.setStateColours (chosen, over, sound);
                roll.showTrackNotes();
                auto near = [] (juce::Colour x, juce::Colour y)
                {
                    return std::abs (x.getRed() - y.getRed()) + std::abs (x.getGreen() - y.getGreen()) + std::abs (x.getBlue() - y.getBlue()) < 14;
                };
                auto rollShot = [&]
                {
                    juce::Image shot (juce::Image::ARGB, roll.getWidth(), roll.getHeight(), true);
                    juce::Graphics sg (shot);
                    roll.paintEntireComponent (sg, false);
                    return shot;
                };
                const auto r = roll.noteBounds (note (c));
                const int bx = (int) r.getRight() - 8, by = (int) r.getCentreY();
                const juce::Point<float> away (300.0f, (float) roll.getHeight() - 5.0f); // (en el carril de la fuerza: sobre ninguna nota)
                roll.hoverAt (centre (c), MK());
                const auto hovered = rollShot();
                roll.hoverAt (away, MK());
                const auto plain = rollShot();
                check (near (hovered.getPixelAt (bx, by), over) && ! near (plain.getPixelAt (bx, by), over),
                       "piano roll: la nota bajo el ratón, del color de «bajo el ratón» del tema");
                check (hovered.getPixelAt (4, by) != plain.getPixelAt (4, by) && hovered.getPixelAt (4, by).getBlue() > hovered.getPixelAt (4, by).getGreen(),
                       "piano roll: y la tecla de su fila, teñida de ese color");
                pr.selection = { c };
                const auto picked = rollShot().getPixelAt (bx, by);
                pr.clearSelection();
                sc.getPlayhead = [] { return 1000.0; };
                const auto playing = rollShot().getPixelAt (bx, by);
                sc.getPlayhead = nullptr;
                check (near (picked, chosen) && near (playing, sound), "piano roll: la seleccionada y la que suena, con sus colores del tema");

                // En la partitura: una nota bajo el ratón y un símbolo bajo el ratón se ven del mismo color (el
                // símbolo ya no se pone como si estuviera seleccionado)
                ss::Mark mark;
                mark.id = pr.song.newId();
                mark.tick = 2400; // (donde no hay notas)
                mark.type = ss::Mark::Type::Dynamic;
                mark.value = 3;
                pr.song.tracks[0].marks.push_back (mark);
                auto scoreCount = [&] (juce::Colour wanted)
                {
                    juce::Image shot (juce::Image::ARGB, sc.getWidth(), sc.getHeight(), true);
                    { juce::Graphics sg (shot); sc.paintEntireComponent (sg, false); }
                    int count = 0;
                    const juce::Image::BitmapData data (shot, juce::Image::BitmapData::readOnly);
                    for (int y = 0; y < data.height; ++y)
                        for (int x = 0; x < data.width; ++x)
                            count += near (data.getPixelColour (x, y), wanted) ? 1 : 0;
                    return count;
                };
                auto moveTo = [&] (juce::Point<float> at)
                {
                    const auto now = juce::Time::getCurrentTime();
                    sc.mouseMove (juce::MouseEvent (juce::Desktop::getInstance().getMainMouseSource(), at, MK(), 0.0f, 0.0f, 0.0f, 0.0f, 0.0f,
                                                    &sc, &sc, now, at, now, 0, false));
                };
                // (el ratón baja por la columna de la nota, y luego por la del símbolo, hasta dar con cada uno)
                auto foundIn = [&] (float x)
                {
                    int best = 0;
                    for (float y = 4.0f; y < (float) sc.getHeight() && best < 12; y += 3.0f)
                    {
                        moveTo ({ x, y });
                        best = juce::jmax (best, scoreCount (over));
                    }
                    return best;
                };
                moveTo ({ 2.0f, 2.0f });
                const int none = scoreCount (over);
                const int onNote = foundIn (sc.xForTick (960) + 4.0f);
                const int onMark = foundIn (sc.xForTick (2400) + 6.0f);
                moveTo ({ 2.0f, 2.0f });
                check (none == 0 && onNote >= 12, "partitura: la nota bajo el ratón, del color de «bajo el ratón» del tema");
                check (onMark >= 12, "partitura: un símbolo bajo el ratón, de ese mismo color (no como si estuviera seleccionado)");
                pr.song.tracks[0].marks.clear();
                sc.colours = coloursBefore;
            }
        }
        // Los tipos de brillo y de borde del tema, en una hoja (/tmp/relieve.png): una fila por brillo, una columna por borde
        auto check = [] (bool ok, const char* what) { std::cout << what << ": " << (ok ? "ok" : "FALLO") << std::endl; };
        const auto before = ss::style::shape();
        const bool reliefBefore = ss::style::relief();
        ss::style::setRelief (true);
        const int cw = 150, ch = 46;
        juce::Image sheet (juce::Image::ARGB, cw * ss::style::Shape::numEdgeStyles, ch * ss::style::Shape::numGlossStyles, true);
        {
            juce::Graphics sg (sheet);
            sg.fillAll (juce::Colour (0xffd4d0c8));
            for (int gloss = 0; gloss < ss::style::Shape::numGlossStyles; ++gloss)
                for (int edge = 0; edge < ss::style::Shape::numEdgeStyles; ++edge)
                {
                    auto s = before;
                    s.glossStyle = gloss;
                    s.edgeStyle = edge;
                    s.gloss = 0.7f;
                    s.bevelOpacity = 0.6f;
                    s.bevelWidth = 1.5f;
                    ss::style::setShape (s);
                    const juce::Rectangle<float> cell ((float) (edge * cw), (float) (gloss * ch), (float) cw, (float) ch);
                    ss::style::rubberBody (sg, cell.reduced (6.0f).withTrimmedRight (44.0f), juce::Colour (0xff3a6ea5), 6.0f, false, false);
                    ss::style::knob (sg, cell.withTrimmedLeft ((float) cw - 44.0f).withSizeKeepingCentre (32.0f, 32.0f), 0.6f);
                }
        }
        // El color del brillo y el del contorno, cada uno por su lado: otra hoja (/tmp/relieve_color.png), con el
        // contorno en todas; una fila por brillo, una columna por pareja de colores (brillo, contorno)
        static const juce::uint32 pairs[][2] = { { 0xffffffff, 0xff000000 }, { 0xffffd36b, 0xff5a2d0c }, { 0xff8fe9ff, 0xff0b2a5c },
                                                 { 0xffff9ad5, 0xffffffff }, { 0xffffffff, 0xffd21f1f } };
        const int numPairs = (int) (sizeof (pairs) / sizeof (pairs[0]));
        juce::Image colourSheet (juce::Image::ARGB, cw * numPairs, ch * ss::style::Shape::numGlossStyles, true);
        {
            juce::Graphics sg (colourSheet);
            sg.fillAll (juce::Colour (0xffd4d0c8));
            for (int gloss = 0; gloss < ss::style::Shape::numGlossStyles; ++gloss)
                for (int pair = 0; pair < numPairs; ++pair)
                {
                    auto s = before;
                    s.glossStyle = gloss;
                    s.edgeStyle = 2;
                    s.gloss = 0.7f;
                    s.bevelOpacity = 0.9f;
                    s.bevelWidth = 1.5f;
                    s.glossColour = juce::Colour (pairs[pair][0]);
                    s.edgeColour = juce::Colour (pairs[pair][1]);
                    ss::style::setShape (s);
                    const juce::Rectangle<float> cell ((float) (pair * cw), (float) (gloss * ch), (float) cw, (float) ch);
                    ss::style::rubberBody (sg, cell.reduced (6.0f).withTrimmedRight (44.0f), juce::Colour (0xff3a6ea5), 6.0f, false, false);
                    ss::style::knob (sg, cell.withTrimmedLeft ((float) cw - 44.0f).withSizeKeepingCentre (32.0f, 32.0f), 0.6f);
                }
        }
        {
            // Y que de verdad van por separado: con otro color de brillo cambia lo de dentro y no la línea del contorno;
            // con otro color de contorno cambia la línea y no lo de dentro
            auto render = [&before] (juce::uint32 gloss, juce::uint32 edge)
            {
                auto s = before;
                s.glossStyle = 5; // cristal: la mitad de arriba
                s.edgeStyle = 2;
                s.gloss = 0.8f;
                s.bevelOpacity = 1.0f;
                s.bevelWidth = 2.0f;
                s.bevelFade = 0.0f;
                s.texture = 0;
                s.glossColour = juce::Colour (gloss);
                s.edgeColour = juce::Colour (edge);
                ss::style::setShape (s);
                juce::Image im (juce::Image::ARGB, 120, 40, true);
                juce::Graphics ig (im);
                ig.fillAll (juce::Colour (0xffd4d0c8));
                ss::style::rubberBody (ig, juce::Rectangle<float> (10.0f, 6.0f, 100.0f, 28.0f), juce::Colour (0xff3a6ea5), 6.0f, false, false);
                return im;
            };
            const auto plain = render (0xffffffff, 0xff000000), redGloss = render (0xffff0000, 0xff000000), greenEdge = render (0xffffffff, 0xff00ff00);
            const auto inP = plain.getPixelAt (40, 11), inR = redGloss.getPixelAt (40, 11), inG = greenEdge.getPixelAt (40, 11); // dentro, en el brillo
            // (el cuerpo del botón empieza dos píxeles más adentro que su sitio: la línea, de 2 de grosor, va de x = 12 a 14)
            const auto edP = plain.getPixelAt (13, 22), edR = redGloss.getPixelAt (13, 22), edG = greenEdge.getPixelAt (13, 22); // en la línea, bajo el brillo
            check (inR.getGreen() + 20 < inP.getGreen() && inR.getRed() + 4 >= inP.getRed() && inG == inP,
                   "relieve: el color del brillo tiñe el brillo, y el del contorno no lo toca");
            check (edG.getGreen() > 150 && edG.getRed() < 90 && edP.getGreen() < 90 && edR == edP,
                   "relieve: el color del contorno tiñe la línea, y el del brillo no la toca");
            // (blanco y negro: lo de siempre; un tema sin esos colores se ve igual que antes de que existieran)
            auto s = before;
            check (s.glossColour == juce::Colour (0xffffffff) && s.edgeColour == juce::Colour (0xff000000), "relieve: de fábrica, brillo blanco y contorno negro");
        }
        ss::style::setShape (before);
        ss::style::setRelief (reliefBefore);
        juce::File ("/tmp/relieve.png").deleteFile();
        juce::FileOutputStream out (juce::File ("/tmp/relieve.png"));
        juce::PNGImageFormat().writeImageToStream (sheet, out);
        juce::File ("/tmp/relieve_color.png").deleteFile();
        juce::FileOutputStream outColour (juce::File ("/tmp/relieve_color.png"));
        juce::PNGImageFormat().writeImageToStream (colourSheet, outColour);
        std::cout << "relieve, " << ss::style::Shape::numGlossStyles << " brillos por " << ss::style::Shape::numEdgeStyles << " bordes: ok" << std::endl;
    }

    {
        // Los juegos de iconos: cada SVG se entiende y dibuja algo (hoja de muestra en /tmp/iconos_juce.png)
        const auto& sets = ss::iconsets::builtInData();
        const int cell = 72;
        juce::Image sheet (juce::Image::ARGB, cell * 6, cell * (int) (sets.size() + 1), true);
        juce::Graphics sg (sheet);
        sg.fillAll (juce::Colour (0xffe8ecef));
        bool ok = true;
        for (int row = 0; row <= (int) sets.size(); ++row)
        {
            const juce::String id = row == 0 ? juce::String() : juce::String (sets[(size_t) row - 1].id);
            int col = 0;
            for (auto kind : { ss::iconsets::Kind::App, ss::iconsets::Kind::Mid, ss::iconsets::Kind::Session })
            {
                auto big = ss::iconsets::render (id, kind, 64);
                int opaque = 0;
                for (int y = 0; y < 64; y += 2)
                    for (int x = 0; x < 64; x += 2)
                        opaque += big.getPixelAt (x, y).getAlpha() > 128;
                ok &= opaque > 60;
                sg.drawImageAt (big, col * cell + 4, row * cell + 4);
                sg.drawImageAt (ss::iconsets::render (id, kind, 16), 3 * cell + col * 24 + 4, row * cell + 28);
                ++col;
            }
        }
        juce::File ("/tmp/iconos_juce.png").deleteFile();
        juce::FileOutputStream so (juce::File ("/tmp/iconos_juce.png"));
        juce::PNGImageFormat().writeImageToStream (sheet, so);
        std::cout << "juegos de iconos: " << (ok ? "ok" : "FALLO") << std::endl;
    }

    // Reguladores entre dos dinámicas (ppp < fff): la fuerza con que suena cada nota
    {
        auto check = [] (bool ok, const char* what) { std::cout << what << ": " << (ok ? "ok" : "FALLO") << std::endl; };
        auto scenario = [] (const char* name, std::vector<Mark> marks)
        {
            Song song;
            auto& t = song.addTrack ("P", Clef::Treble);
            for (int i = 0; i < 7; ++i)
            {
                Note n; n.id = song.newId(); n.start = i * kPPQ; n.length = kPPQ; n.pitch = 60; n.velocity = 80;
                t.notes.push_back (n);
            }
            for (auto m : marks) { m.id = song.newId(); t.marks.push_back (m); }
            t.sortMarks();
            std::vector<int> v;
            std::cout << "  " << name << ":";
            for (auto& n : t.notes) { v.push_back (t.playedVelocity (n)); std::cout << " " << v.back(); }
            std::cout << std::endl;
            return v;
        };
        auto mk = [] (Mark::Type type, int tick, int value) { Mark m; m.type = type; m.tick = tick; m.value = value; return m; };
        using T = Mark::Type;
        auto rising = [] (const std::vector<int>& v, int from, int to)
        {
            for (int i = from; i < to; ++i) if (v[(size_t) i + 1] <= v[(size_t) i]) return false;
            return true;
        };
        // ppp, el regulador hasta la nota 4 y fff en ella
        const auto a = scenario ("ppp < fff", { mk (T::Dynamic, 0, 0), mk (T::Crescendo, 0, 4 * kPPQ), mk (T::Dynamic, 4 * kPPQ, 7) });
        // Lo mismo, con el regulador puesto antes que la dinámica (mismo tick)
        const auto b = scenario ("< ppp ... fff (regulador antes)", { mk (T::Crescendo, 0, 4 * kPPQ), mk (T::Dynamic, 0, 0), mk (T::Dynamic, 4 * kPPQ, 7) });
        // fff debajo de la última nota del regulador (el regulador llega hasta el final de esa nota)
        const auto c = scenario ("ppp < fff (fff dentro)", { mk (T::Dynamic, 0, 0), mk (T::Crescendo, 0, 4 * kPPQ), mk (T::Dynamic, 3 * kPPQ, 7) });
        // Sin dinámica de llegada: después del regulador se queda en lo alcanzado
        const auto d = scenario ("p < (sin llegada)", { mk (T::Dynamic, 0, 2), mk (T::Crescendo, 0, 3 * kPPQ) });
        // fff > ppp
        const auto e = scenario ("fff > ppp", { mk (T::Dynamic, 0, 7), mk (T::Decrescendo, 0, 4 * kPPQ), mk (T::Dynamic, 4 * kPPQ, 0) });
        // fff de llegada un compás después del final del regulador: se llega al final del regulador y se mantiene
        const auto f = scenario ("ppp < ... fff (más tarde)", { mk (T::Dynamic, 0, 0), mk (T::Crescendo, 0, 2 * kPPQ), mk (T::Dynamic, 5 * kPPQ, 7) });
        // (todas las notas a la misma fuerza: suenan justo a la dinámica, ppp = 20 ... fff = 122)
        check (rising (a, 0, 4) && a[4] == 122 && a[0] == 20, "regulador ppp < fff");
        check (rising (b, 0, 4) && b[4] == 122 && b[0] == 20, "regulador ppp < fff (puesto antes que la dinámica)");
        check (rising (c, 0, 3) && c[3] == 122 && c[0] == 20, "regulador ppp < fff (fff dentro del regulador)");
        check (rising (d, 0, 3) && d[3] == d[4] && d[4] == d[6], "regulador sin llegada: se queda en lo alcanzado");
        check (e[0] == 122 && e[4] == 20 && e[3] < e[1], "regulador fff > ppp");
        check (rising (f, 0, 2) && f[2] == f[3] && f[3] == f[4] && f[2] == 122, "regulador: llega al acabar y se mantiene hasta la dinámica");
        // Dinámica que manda y nota que matiza: f, la típica suena a f; el doble de fuerte, un 41 % más; ff y fff no se pisan
        {
            Track mt;
            for (int i = 0; i < 5; ++i) { Note n; n.start = i * kPPQ; n.length = kPPQ; n.velocity = 60; mt.notes.push_back (n); }
            mt.notes[1].velocity = 120; mt.notes[2].velocity = 30;
            Mark f; f.type = T::Dynamic; f.tick = 0; f.value = 5; mt.marks.push_back (f);
            const int typ = mt.playedVelocity (mt.notes[0]), loud = mt.playedVelocity (mt.notes[1]), soft = mt.playedVelocity (mt.notes[2]);
            std::cout << "  f (tipica 60, 120, 30): " << typ << " " << loud << " " << soft << std::endl;
            Track ff = mt, fff = mt;
            ff.marks[0].value = 6; fff.marks[0].value = 7;
            check (typ == 86 && loud == 122 && soft == 61, "la dinamica manda y la nota matiza");
            check (ff.playedVelocity (ff.notes[0]) == 104 && fff.playedVelocity (fff.notes[0]) == 122, "ff y fff no se pisan");
            Track none = mt; none.marks.clear();
            check (none.playedVelocity (none.notes[1]) == 120, "sin dinamica, como esta");
            // Cuánto matiza (de la sesión) y la referencia fijada (sacada del MIDI): no se mueve al cambiar notas
            check (mt.playedVelocity (mt.notes[1], 1.0, -1, 0) == 86 && mt.playedVelocity (mt.notes[1], 1.0, -1, 100) == 127
                   && mt.playedVelocity (mt.notes[2], 1.0, -1, 100) == 43, "cuanto matiza la nota");
            Track fixed = mt; fixed.referenceVelocity = 60;
            for (auto& n : fixed.notes) n.velocity = 100;
            check (fixed.typicalVelocity() == 60 && fixed.playedVelocity (fixed.notes[0]) == 111, "referencia fijada");
            check (mt.deducedVelocity (true) == 66 && mt.deducedVelocity (false) == 60, "referencia: media y mediana");
        }
    }

    juce::Image image (juce::Image::ARGB, canvas.getWidth(), canvas.getHeight(), true);
    {
        juce::Graphics g (image);
        canvas.paintEntireComponent (g, false);
    }

    out.deleteFile();
    juce::FileOutputStream stream (out);
    juce::PNGImageFormat png;
    if (! png.writeImageToStream (image, stream))
        return 1;
    std::cout << "imagen: " << out.getFullPathName() << std::endl;
    return 0;
}
