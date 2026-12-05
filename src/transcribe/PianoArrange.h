// PianoArrange.h
#pragma once
#include <juce_audio_basics/juce_audio_basics.h>
#include "Transkun.h"

/** De las notas que salen de Transkun a una partitura: separa las manos, busca el pulso (con rubato),
    coloca los compases, cuantiza y escribe los MIDI. Es audio_a_midi_piano.py pasado a C++, paso a
    paso (mismas constantes, mismos desempates), para que dé lo mismo que el script. */
namespace ss::arrange
{
struct Options
{
    juce::String key = "auto";     // "auto", "Bm", "F#"...
    juce::String timeSig = "4/4";
    double bpm = 0;                // 0 = lo busca solo
    juce::String grid = "auto";    // "auto", "2", "3", "4", "6"
    bool pedalLegato = true;
    juce::String title;
};

struct Result
{
    juce::MidiFile variable, fixed, raw; // tempo de la grabación / tempo fijo (para la partitura) / sin cuantizar
    juce::String key;                    // la tonalidad usada ("Bm"...)
    double fixedBpm = 0;
    int measures = 0, tripletBeats = 0, notes = 0, pedals = 0;
};

/** false + error si no se puede (pocas notas, sin pulso...). */
bool arrange (const std::vector<transkun::Note>& notes, const Options& options, Result& result, juce::String& error);

/** Las notas de un _crudo.mid (para repetir el ajuste sin volver a transcribir). */
bool readRawMidi (const juce::File& file, std::vector<transkun::Note>& notes, juce::String& error);

/** "Bm", "Si menor", "F#"... -> "Bm"; "" si es automática; error si no se entiende. */
juce::String parseKey (const juce::String& text, bool& ok);
juce::String keyName (const juce::String& key); // "Si menor (Bm)"
} // namespace ss::arrange
