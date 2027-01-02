// Project.h
#pragma once
#include "Song.h"
#include <utility>
#include <juce_events/juce_events.h>
#include <set>

namespace ss
{
/** Hairpin: el regulador que se arrastra en la partitura (de un solo uso: puesto uno, vuelve la de antes). */
enum class Tool { Select, Note, Eraser, Scissors, Glue, Copy, Hairpin };

/** Ámbito de las operaciones de Música (transportar, cuantizar, escalar velocidad). */
enum class Scope { Selection, CurrentTrack, AllTracks };

/** Opciones del menú Opciones (como en Midisoft). */
/** Desde dónde empieza la reproducción al pulsar Reproducir. */
enum class PlayFrom
{
    Resume,      // desde donde se detuvo la última vez (seguir)
    LastStart,   // desde donde empezó la última reproducción ("Auto Rewind" de Midisoft)
    SongStart    // siempre desde el principio de la partitura
};

struct Options
{
    PlayFrom playFrom = PlayFrom::LastStart;
    bool playFollowsEdit = false; // al escribir o hacer clic en la partitura, el cursor de reproducción va allí
    bool metronome = false;
    bool metronomeOnlyRecording = false; // solo al grabar (si no, también al reproducir)
    int metronomeSound = 0;              // 0 clic, 1 madera, 2 suave
    int metronomeVolume = 100;           // %
    bool metronomeAccent = true;         // el primer tiempo del compás, más agudo y más fuerte
    bool splitAtMiddleC = false;
    bool showStepEntry = true;
    bool midiThru = true;
    bool leadIn = false;
    /** Al grabar, las notas se escriben ya ajustadas: 0 no; si no, 1 + la rejilla (recordGrids). Se oyen al tocarlas,
        sin esperar. Y si se ajusta también dónde acaban. */
    int recordQuantize = 0;
    bool recordQuantizeEnds = true;
    static int recordGrid (int choice) noexcept
    {
        static constexpr int grids[] = { kPPQ, kPPQ / 2, kPPQ / 3, kPPQ / 4, kPPQ / 6, kPPQ / 8 };
        return choice >= 1 && choice <= 6 ? grids[choice - 1] : 0;
    }
    bool followNotes = true;
    bool wheelUpForward = false; // la rueda, moviendo la partitura en el tiempo: arriba avanza (si no, abajo, lo habitual)
    bool rulerZoomInverted = false; // arrastrar desde la regla: arriba amplía (si no, abajo, como en Nuendo)
    bool showMeters = true;
    bool showAgogics = true; // rit., a tempo, calderones... leídos del tempo de la interpretación
    /** El «♩≈ N» de cada sección del tempo tocado (es el resultado, no lo que se manda): 0 nunca, 1 al
        pasar el ratón por la palabra que lleva a él (o por su sitio), 2 siempre. */
    int agogicTempo = 1;
    bool paletteFiguresAlways = false; // la columna de figuras siempre (si no, solo con la nota, como el original)
    /** Ctrl+X / Ctrl+C / Ctrl+V cortan, copian y pegan (como hoy en Windows). Desactivado: los atajos de
        Midisoft (Ctrl+X salir, Ctrl+C clave, Ctrl+V escalar velocidad; Mayús+Supr, Ctrl+Insert, Mayús+Insert). */
    bool modernClipboardKeys = true;
    /** Cada pista tiene su propio instrumento (plugin o sintetizador interno), así que se lo toca por el
        canal 1, sea cual sea el canal de la pista. El canal de la pista se usa con los puertos MIDI
        (un mismo sintetizador para varias pistas) y al exportar el MIDI. */
    bool ownInstrumentOnChannel1 = true;
    /** Acentos del compás al tocar (ver metric::Settings): 0 nunca, 1 solo en las pistas escritas a mano,
        2 en todas; y cuánto (en %) en el tiempo fuerte, semifuerte, débil y a contratiempo. */
    int metricMode = 0;
    std::array<int, 4> metricPercent { { 12, 6, 0, -6 } };
};

/** Parámetros de entrada por pasos (ventana "Step Entry Parameters"). */
struct StepEntry
{
    bool tieToLast = false;
    int fill = 90;              // % de duración que suena: staccato 50, normal 90, legato 100
    bool velocityFromMidi = true;
    int velocityOn = 64;
    int velocityOff = 64;
};

/** Selección de compases (Edición > Seleccionar compases, o con las tijeras). */
struct MeasureSelection
{
    int from = -1, to = -1;           // compases, empezando en 0, ambos incluidos
    std::set<uint32_t> trackIds;      // vacío = todas las pistas
    bool active() const noexcept { return from >= 0 && to >= from; }
    bool includes (uint32_t trackId) const { return trackIds.empty() || trackIds.count (trackId) > 0; }
};

/** Documento abierto: canción + cursor + selección + historial + todas las operaciones de edición.
    La interfaz (ratón y teclado) solo llama a estas funciones. */
class Project : public juce::ChangeBroadcaster
{
public:
    Project();

    Song song;

    // --- Estado de edición ---
    std::set<uint32_t> selection;
    std::set<uint32_t> selectedTracks;   // pistas elegidas a la vez en el mezclador (por su id; vacío = solo la actual)
    std::set<uint32_t> inputSelection; // notas recién escritas con el teclado
    /** true si la selección es la nota que se acaba de escribir: en ese caso, elegir otra
        figura afecta a la próxima nota y no a la ya escrita. */
    bool selectionIsFromInput() const { return ! selection.empty() && selection == inputSelection; }
    int currentTrack = 0;
    int cursorTick = 0;
    /** Cursor de reproducción (triángulo rojo de la regla): donde empieza Reproducir. */
    int playTick = 0;
    int lastPitch = 67;
    int lastChordTick = -1;
    int lastChordLength = kPPQ;

    int durationTicks = kPPQ; // figura elegida (sin puntillo ni tresillo)
    bool dotted = false;
    bool triplet = false;
    int pendingAccidental = 0; // alteración "de un solo uso" para la próxima nota: -1, 0 (ninguna), +1, 2 (becuadro)
    Tool tool = Tool::Note;
    Tool toolBeforeHairpin = Tool::Note; // la herramienta a la que se vuelve al poner (o dejar) el regulador
    bool pianoMode = false;    // false: letras A-G; true: teclado QWERTY como un piano
    int pianoOctave = 4;

    Options options;
    StepEntry stepEntry;
    MeasureSelection measures;

    juce::File file;
    bool dirty = false;
    int structureVersion = 0; // cambia al añadir/quitar pistas o cambiar claves
    int songSerial = 0;       // cambia al abrir otra obra o empezar una nueva (lo que recordaba la anterior ya no vale)

    int inputLength() const noexcept;
    int gridTicks() const noexcept;
    Track* track() noexcept;
    const Track* track() const noexcept;

    void newSong();
    void setSong (Song&& newSong, const juce::File& source);
    void notifyChanged (bool modified = true);
    /** Solo ha cambiado un nivel del mezclador (moviendo un mando): quien dibuja la partitura no tiene que rehacerla. */
    void notifyLevels();
    /** ¿Ha cambiado algo más que niveles desde la última vez que se preguntó? (lo pregunta MainComponent) */
    bool takeFullChange() { return std::exchange (fullChange, false); }
    void structureChanged();
    bool fullChange = false; // (ver takeFullChange)

    // --- Historial ---
    void checkpoint();
    bool undo();
    bool redo();
    /** Deshace lo último sin dejarlo para rehacer (un arrastre que se cancela con Esc). */
    bool cancelEdit();
    bool canUndo() const noexcept { return ! undoStack.empty(); }
    /** Cómo estaba la obra antes del último cambio (lo que devolvería Deshacer), o nullptr. */
    const Song* lastUndoState() const noexcept { return undoStack.empty() ? nullptr : &undoStack.back(); }
    /** Volver a un estado guardado antes (se puede deshacer). */
    void restoreState (const Song& s) { checkpoint(); restore (s); notifyChanged(); }
    bool canRedo() const noexcept { return ! redoStack.empty(); }

    // --- Entrada de notas ---
    /** Escribe una nota por su letra (0 = Do ... 6 = Si). Devuelve la altura MIDI o -1. */
    int enterLetter (int letter, bool addToChord);
    /** Escribe una nota por su altura MIDI (velocity < 0 = usar los parámetros de entrada). */
    int enterPitch (int midi, bool addToChord, int velocity = -1);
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
    /** Todos los eventos de la pista actual; con add, sumados a lo ya seleccionado. */
    void selectAllInTrack (bool add = false);
    void copySelection();
    void cutSelection();
    /** Cómo pegar lo copiado (de una o varias pistas): encima, en la pista del cursor y las
        siguientes (las que falten se crean), o todo en pistas nuevas tras la del cursor. */
    enum class PasteMode { Over, NewTracks };
    void paste (PasteMode mode = PasteMode::Over);
    /** Lo que pasaría al pegar encima: si ya hay notas en esa zona de alguna pista de destino, o si
        alguna es de otro instrumento que la pista de donde se copió. */
    struct PasteCheck { bool overlap = false, otherInstrument = false; int tracks = 0; };
    PasteCheck checkPaste() const;
    bool canPaste() const { return measureClip.measures > 0 || ! clipboard.empty() || ! clipboardMarks.empty(); }
    bool pastingMeasures() const { return measureClip.measures > 0; }

    // --- Selección de compases y pistas, tijeras y pegamento ---
    void selectMeasures (int from, int to, bool addToSelection, const std::set<uint32_t>& trackIds = {});
    void selectTracks (const std::set<int>& trackIndices);
    void clearSelection();
    void cutMeasures();
    void copyMeasures();
    /** Pega lo copiado/cortado empezando en el compás y la pista indicados. */
    void pasteMeasuresAt (int measure, int trackIndex);

    // --- Menú Música ---
    void insertMeasures (int atMeasure, int count);
    void deleteMeasures (int from, int to);
    void setClef (int trackIndex, Clef clef);
    /** Cambio de clave desde un compás (Clef::Grand no vale aquí). */
    /** Claves 8va / 8vb automáticas en todas las pistas (los pasajes muy agudos o graves). */
    void autoOctaveClefs();
    /** Lleva las notas seleccionadas a pistas nuevas (una por pista de origen, con su configuración). */
    void moveSelectionToNewTracks();
    /** Copia la pista entera (configuración y contenido) y la pone en la posición dada. */
    void duplicateTrack (int index, int position);
    void setClefChange (int trackIndex, int staff, int measure, Clef clef);
    void removeClefChange (int trackIndex, int staff, int measure);
    /** Marcas: dinámicas, reguladores y pedal. Devuelve el id de la nueva marca. */
    uint32_t addMark (int trackIndex, Mark::Type type, int tick, int value);
    void removeMark (int trackIndex, uint32_t markId);
    void changeMark (int trackIndex, uint32_t markId, Mark::Type type, int value);
    /** Dinámicas y reguladores: con efecto, o solo representa lo leído. Al cambiar, nada suena distinto:
        cada nota guarda el matiz que haga falta (y desde ahí, lo que se cambie en el símbolo sí se oye). */
    void setMarkEffect (int trackIndex, uint32_t markId, bool effect);
    /** Los símbolos del tempo leído: que mande o solo represente (suena igual), y cambiarlo (el ♩= de una
        sección, de uno en uno; un rit. o un accel., cuánto): lo que abarca se mueve con él, con su rubato. */
    void setTempoMarkEffect (uint32_t markId, bool effect);
    void changeTempoMark (uint32_t markId, int dir);
    Mark* findMark (int trackIndex, uint32_t markId);
    void setBarline (int measure, Barline type);
    /** Articulación a las notas seleccionadas: la pone, o la quita si todas la tenían (0 = quitarlas todas).
        Staccato/staccatissimo y acento/marcato se excluyen entre sí. Devuelve false si no hay selección. */
    bool toggleArticulation (int flag);
    /** Glissando hasta la nota siguiente en las notas seleccionadas (o quitarlo). */
    bool toggleGliss();
    /** Ligadura de expresión (legato) de la primera a la última nota seleccionada de cada pista. */
    bool addSlurOverSelection();
    /** Cambio de instrumento (programa) en un punto de la pista; sustituye al que hubiera en ese tick. */
    uint32_t setProgramAt (int trackIndex, int tick, int program);
    void removeEvent (int trackIndex, uint32_t eventId);
    /** Programa que suena en ese punto (el último cambio antes, o el de la pista). */
    int programAt (int trackIndex, int tick) const;
    void setTimeSignature (int num, int den);
    /** Compás desde un compás (0 = el del principio). Si coincide con el anterior, el cambio se quita. */
    void setMeterAt (int measure, TimeSig ts);
    void removeMeterChange (int measure);
    /** El compás donde empieza el tramo con el mismo compás que contiene "measure" (0 o un cambio). */
    int meterSegmentStart (int measure) const;
    /** Igual para la clave de un pentagrama (-1 si no hay cambios antes: rige la clave de la pista). */
    int clefSegmentStart (int trackIndex, int staff, int measure) const;
    void setKeySignature (int fifths);
    void setTempo (double bpm);
    /** Cambio de tempo desde ese tick (en 0: el de la obra). Si queda igual que el de antes, se quita. */
    void setTempoAt (int tick, double bpm);
    void removeTempoChange (int tick);
    std::vector<Note*> notesInScope (Scope scope);
    void scaleVelocity (Scope scope, int percent, int add);
    void transpose (Scope scope, int semitones);
    void quantize (Scope scope, int grid, bool starts, bool durations);

    // --- Menú Pista ---
    void addTrack();
    void insertTrack (const juce::String& name, Clef clef, int position);
    void removeCurrentTrack();
    void deleteTrack (int index);
    void moveTrack (int from, int to);
    void copyTrack (int index);
    void combineTracks (int source, int destination);
    /** Varias, en una (las otras desaparecen). */
    void joinTracks (std::vector<int> sources, int destination);
    /** Una pista de percusión, en una por instrumento. Devuelve las que han salido (la primera, la de antes); vacío: no había nada que separar. */
    std::vector<uint32_t> splitPercussion (int index);
    /** El canal de una pista; en el 10 (percusión) se escribe en su pentagrama, y al salir de él vuelve a su clave. */
    static void setTrackChannel (Track&, int channel);
    void rechannelTrack (int index, int channel);
    void splitByPitch (int index, int splitPitch);
    void setDuration (int ticks);
    void toggleDot();
    void toggleTriplet();

    /** Inserta una nota. Con overwrite, borra o recorta lo que había en ese pentagrama. */
    uint32_t insertNote (int trackIndex, int tick, int pitch, int length, int spelling, bool overwrite);
    void clearRange (int trackIndex, int staff, int tick, int length);

    template <typename Fn> void forEachSelectedMark (Fn&& fn)
    {
        for (int ti = 0; ti < (int) song.tracks.size(); ++ti)
            for (auto& m : song.tracks[(size_t) ti].marks)
                if (selection.count (m.id) > 0)
                    fn (ti, m);
    }

    template <typename Fn> void forEachSelected (Fn&& fn)
    {
        for (auto& t : song.tracks)
            for (auto& n : t.notes)
                if (selection.count (n.id) > 0)
                    fn (t, n);
    }

private:
    using Snapshot = Song;

    Snapshot makeSnapshot() const;
    void restore (const Snapshot& s);
    int applyPendingAccidental (int midi);

    std::vector<Snapshot> undoStack, redoStack;
    std::vector<Note> clipboard;
    std::vector<Mark> clipboardMarks;          // dinámicas, reguladores, pedal y ligaduras copiadas
    // De qué pista venía cada cosa copiada (0 = la primera de las copiadas, 1 = la siguiente...) y
    // cómo eran esas pistas (instrumento, canal, clave...; sin notas), para pegar en pistas que se
    // correspondan o crear las que falten
    std::vector<int> clipboardNoteTrack, clipboardMarkTrack;
    std::vector<Track> clipboardTracks;

    struct MeasureClip
    {
        int measures = 0;
        int length = 0;                        // en ticks (los compases pueden ser de distinta longitud)
        std::vector<std::vector<Note>> tracks; // notas relativas al primer compás, por pista
    } measureClip;
};
} // namespace ss
