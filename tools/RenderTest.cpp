// RenderTest.cpp
// Dibuja una partitura de ejemplo en un PNG, sin abrir ventanas. Sirve para comprobar
// el dibujo de la notación y las operaciones de edición desde la línea de comandos.
#include "model/Project.h"
#include "model/SongIO.h"
#include "ui/ScoreCanvas.h"
#include <juce_gui_basics/juce_gui_basics.h>
#include <iostream>

using namespace ss;

int main (int argc, char** argv)
{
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
    Song imported;
    const bool okMidi = io::exportMidi (project.song, tmp.getChildFile ("t.mid"), error)
                     && io::importMidi (tmp.getChildFile ("t.mid"), imported, error);

    size_t originalNotes = 0, reloadedNotes = 0, importedNotes = 0;
    for (auto& t : project.song.tracks) originalNotes += t.notes.size();
    for (auto& t : reloaded.tracks) reloadedNotes += t.notes.size();
    for (auto& t : imported.tracks) importedNotes += t.notes.size();
    std::cout << "notas: " << originalNotes << "  proyecto: " << reloadedNotes << (okProject ? " ok" : " FALLO")
              << "  midi: " << importedNotes << (okMidi ? " ok" : " FALLO") << " " << error << std::endl;

    // Deshacer / rehacer
    const auto before = project.song.tracks[0].notes.size();
    project.deleteSelection();
    project.undo();
    std::cout << "deshacer: " << (project.song.tracks[0].notes.size() == before ? "ok" : "FALLO") << std::endl;
    project.selectNotesAt (0, kPPQ * 4, kPPQ * 4 + 1);

    MusicFont font;
    ScoreCanvas canvas (project, font);
    canvas.setSize (1400, canvas.totalHeight());
    canvas.pxPerTick = 0.16;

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
