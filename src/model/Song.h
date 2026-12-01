// Song.h
#pragma once
#include <juce_core/juce_core.h>
#include <cstdint>
#include <vector>

namespace ss
{
/** Texto con acentos o eñes (los literales del código fuente están en UTF-8). */
inline juce::String txt (const char* utf8) { return juce::String::fromUTF8 (utf8); }

/** Resolución interna: pulsos por negra. */
constexpr int kPPQ = 480;

/** Claves como en Midisoft (sol, fa, sol 8va, fa 8va) más el gran pentagrama de piano. */
enum class Clef { Treble = 0, Bass = 1, Grand = 2, Treble8va = 3, Bass8va = 4 };

struct Note
{
    uint32_t id = 0;
    int start = 0;       // en ticks
    int length = kPPQ;   // duración escrita, en ticks
    int pitch = 60;      // número MIDI
    int velocity = 90;   // velocidad de ataque (note on)
    int velocityOff = 64;
    int fill = 100;      // % de la duración que suena (staccato < 100 <= legato)
    int spelling = 0;    // 0 = automática, +1 = con sostenidos, -1 = con bemoles

    int end() const noexcept { return start + length; }
    int soundingLength() const noexcept { return juce::jmax (1, length * fill / 100); }
};

/** Eventos MIDI que no son notas (lista MIDI): controladores, cambios de programa, etc. */
struct MidiEvent
{
    enum class Type { Controller = 0, ProgramChange, ChannelAftertouch, KeyAftertouch, PitchBend };

    uint32_t id = 0;
    int tick = 0;
    Type type = Type::Controller;
    int data1 = 0; // controlador, programa, nota o valor (según el tipo)
    int data2 = 0; // valor
};

struct Track
{
    uint32_t id = 0;
    juce::String name;
    Clef clef = Clef::Treble;
    int channel = 1;
    float volume = 0.8f;
    float pan = 0.0f;   // -1 izquierda ... +1 derecha
    int reverb = 40;    // 0..127 (controlador 91)
    int chorus = 0;     // 0..127 (controlador 93)
    bool mute = false;
    bool solo = false;
    bool record = false;
    std::vector<Note> notes;       // ordenadas por inicio y altura
    std::vector<MidiEvent> events; // ordenados por tick

    /** Salida: vacía = instrumento de la pista (plugin o sintetizador interno);
        si no, identificador de un puerto MIDI (p. ej. "Microsoft GS Wavetable Synth"). */
    juce::String midiOutput;
    juce::String midiOutputName;
    int program = 0;      // programa General MIDI (0-127); -1 = no enviar
    int bank = 0;
    bool gsBankSelect = true;

    // Solo se usan al guardar/abrir. El instrumento "vivo" está en el motor de audio.
    juce::String pluginXml;
    juce::MemoryBlock pluginState;

    /** Efectos de inserción (plugins VST3 de efecto tras el instrumento), también solo al guardar/abrir. */
    struct InsertEffect
    {
        int slot = 0;
        juce::String pluginXml;
        juce::MemoryBlock state;
        bool bypass = false;
    };
    static constexpr int numInserts = 4;
    std::vector<InsertEffect> inserts;

    void sortNotes();
    void sortEvents();
    Note* findNote (uint32_t noteId);
    const Note* findNote (uint32_t noteId) const;

    /** 0 = pentagrama superior (o único), 1 = inferior del gran pentagrama. */
    int staffForPitch (int pitch) const noexcept { return clef == Clef::Grand && pitch < 60 ? 1 : 0; }
    int numStaves() const noexcept { return clef == Clef::Grand ? 2 : 1; }
    /** Las claves 8va suenan una octava por encima de lo escrito. */
    int displayOffset() const noexcept { return clef == Clef::Treble8va || clef == Clef::Bass8va ? -12 : 0; }
    bool usesMidiOutput() const noexcept { return midiOutput.isNotEmpty(); }
};

struct Song
{
    double tempo = 100.0;
    int timeSigNum = 4;
    int timeSigDen = 4;
    int keyFifths = 0; // -7..7 (bemoles negativos, sostenidos positivos)
    std::vector<Track> tracks;
    uint32_t nextId = 1;

    uint32_t newId() noexcept { return nextId++; }
    int ticksPerMeasure() const noexcept { return timeSigNum * kPPQ * 4 / timeSigDen; }
    int ticksPerBeat() const noexcept { return kPPQ * 4 / timeSigDen; }
    int endTick() const;
    int numMeasures() const noexcept { return juce::jmax (1, (endTick() + ticksPerMeasure() - 1) / ticksPerMeasure()); }

    Track* findTrack (uint32_t trackId);
    int indexOfTrack (uint32_t trackId) const;
    Track& addTrack (const juce::String& name, Clef clef);
    /** "Compás:Tiempo:Tick" como en el contador de Midisoft (empezando en 1:1:0). */
    juce::String formatPosition (int tick) const;
};
} // namespace ss
