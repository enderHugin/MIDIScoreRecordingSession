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

enum class Clef { Treble = 0, Bass = 1, Grand = 2 };

struct Note
{
    uint32_t id = 0;
    int start = 0;      // en ticks
    int length = kPPQ;  // en ticks
    int pitch = 60;     // número MIDI
    int velocity = 90;
    int spelling = 0;   // 0 = automática, +1 = con sostenidos, -1 = con bemoles

    int end() const noexcept { return start + length; }
};

struct Track
{
    uint32_t id = 0;
    juce::String name;
    Clef clef = Clef::Treble;
    int channel = 1;
    float volume = 0.8f;
    float pan = 0.0f; // -1 izquierda ... +1 derecha
    bool mute = false;
    bool solo = false;
    std::vector<Note> notes; // ordenadas por inicio y altura

    // Solo se usan al guardar/abrir. El instrumento "vivo" está en el motor de audio.
    juce::String pluginXml;
    juce::MemoryBlock pluginState;

    void sortNotes();
    Note* findNote (uint32_t noteId);
    const Note* findNote (uint32_t noteId) const;

    /** 0 = pentagrama superior (o único), 1 = inferior del gran pentagrama. */
    int staffForPitch (int pitch) const noexcept { return clef == Clef::Grand && pitch < 60 ? 1 : 0; }
    int numStaves() const noexcept { return clef == Clef::Grand ? 2 : 1; }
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

    Track* findTrack (uint32_t trackId);
    int indexOfTrack (uint32_t trackId) const;
    Track& addTrack (const juce::String& name, Clef clef);
};
} // namespace ss
