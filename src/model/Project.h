// Project.h
#pragma once
#include "Song.h"
#include <juce_events/juce_events.h>
#include <set>

namespace ss
{
enum class Tool { Select, Note, Eraser };

/** Documento abierto: canción + cursor + selección + historial + todas las operaciones de edición.
    La interfaz (ratón y teclado) solo llama a estas funciones. */
class Project : public juce::ChangeBroadcaster
{
public:
    Project();

    Song song;

    // --- Estado de edición ---
    std::set<uint32_t> selection;
    std::set<uint32_t> inputSelection; // notas recién escritas con el teclado
    /** true si la selección es la nota que se acaba de escribir: en ese caso, elegir otra
        figura afecta a la próxima nota y no a la ya escrita. */
    bool selectionIsFromInput() const { return ! selection.empty() && selection == inputSelection; }
    int currentTrack = 0;
    int cursorTick = 0;
    int lastPitch = 67;
    int lastChordTick = -1;
    int lastChordLength = kPPQ;

    int durationTicks = kPPQ; // figura elegida (sin puntillo ni tresillo)
    bool dotted = false;
    bool triplet = false;
    int pendingAccidental = 0; // alteración "de un solo uso" para la próxima nota: -1, 0 (ninguna), +1, 2 (becuadro)
    Tool tool = Tool::Note;
    bool pianoMode = false;    // false: letras A-G; true: teclado QWERTY como un piano
    int pianoOctave = 4;

    juce::File file;
    bool dirty = false;
    int structureVersion = 0; // cambia al añadir/quitar pistas o cambiar claves

    int inputLength() const noexcept;
    int gridTicks() const noexcept;
    Track* track() noexcept;
    const Track* track() const noexcept;

    void newSong();
    void setSong (Song&& newSong, const juce::File& source);
    void notifyChanged (bool modified = true);
    void structureChanged();

    // --- Historial ---
    void checkpoint();
    bool undo();
    bool redo();
    bool canUndo() const noexcept { return ! undoStack.empty(); }
    bool canRedo() const noexcept { return ! redoStack.empty(); }

    // --- Entrada de notas ---
    /** Escribe una nota por su letra (0 = Do ... 6 = Si). Devuelve la altura MIDI o -1. */
    int enterLetter (int letter, bool addToChord);
    /** Escribe una nota por su altura MIDI. */
    int enterPitch (int midi, bool addToChord);
    void enterRest();
    void backspace();

    // --- Navegación ---
    void moveCursor (int direction, bool extendSelection);
    void jumpToNote (int direction);
    void setCursor (int tick);
    void setCurrentTrack (int index);

    // --- Operaciones sobre la selección ---
    void deleteSelection();
    void transposeSelection (int semitones);
    void moveSelectionDiatonic (int steps);
    void shiftSelection (int ticks);
    void applyInputLengthToSelection();
    void applyAccidentalToSelection (int accidental); // -1 bemol, +1 sostenido, 2 becuadro
    void flipEnharmonicSelection();
    void selectNotesAt (int trackIndex, int fromTick, int toTick);
    void selectAllInTrack();
    void copySelection();
    void cutSelection();
    void paste();

    // --- Pistas ---
    void addTrack();
    void removeCurrentTrack();
    void setDuration (int ticks);
    void toggleDot();
    void toggleTriplet();

    /** Inserta una nota. Con overwrite, borra o recorta lo que había en ese pentagrama. */
    uint32_t insertNote (int trackIndex, int tick, int pitch, int length, int spelling, bool overwrite);
    void clearRange (int trackIndex, int staff, int tick, int length);

    template <typename Fn> void forEachSelected (Fn&& fn)
    {
        for (auto& t : song.tracks)
            for (auto& n : t.notes)
                if (selection.count (n.id) > 0)
                    fn (t, n);
    }

private:
    struct Snapshot
    {
        double tempo;
        int num, den, fifths;
        std::vector<std::pair<uint32_t, std::vector<Note>>> notes;
    };

    Snapshot makeSnapshot() const;
    void restore (const Snapshot& s);
    int applyPendingAccidental (int midi);

    std::vector<Snapshot> undoStack, redoStack;
    std::vector<Note> clipboard;
};
} // namespace ss
