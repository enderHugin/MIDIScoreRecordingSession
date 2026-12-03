// SynthPatch.h
#pragma once
#include <juce_core/juce_core.h>
#include <vector>

namespace ss
{
/** Un sonido del sintetizador interno: onda aditiva (armónicos) + FM de dos operadores + envolvente ADSR. */
struct SynthPatch
{
    juce::String name;
    // Timbre
    float brightness = 0.45f;  // cuánto suenan los armónicos agudos (0 = seno puro)
    float hollow = 0.0f;       // quita los armónicos pares (1 = sonido hueco, tipo clarinete)
    float detune = 0.0f;       // segunda onda desafinada, en cents (0-25): efecto coro
    // FM
    float fmRatio = 1.0f;      // frecuencia del modulador respecto a la nota (0.5-8)
    float fmDepth = 0.0f;      // índice de modulación (0-10)
    float fmDecay = 0.5f;      // segundos que tarda la FM en apagarse (0 = siempre igual)
    // Envolvente
    float attack = 0.003f, decay = 1.2f, sustain = 0.0f, release = 0.25f; // segundos / nivel 0-1
    float keyTrack = 0.7f;     // las notas agudas caen antes (como un piano)
    // Salida
    float volume = 0.7f, velocity = 0.8f;
    /** "General MIDI": el sonido sale del programa de la pista (128 instrumentos) y el canal 10 es batería. */
    bool generalMidi = false;

    juce::var toVar() const;
    static SynthPatch fromVar (const juce::var&);
    juce::String toJson() const { return juce::JSON::toString (toVar(), true); }
    static SynthPatch fromJson (const juce::String& s) { return fromVar (juce::JSON::parse (s)); }
    bool saveTo (const juce::File&) const;
    static bool loadFrom (const juce::File&, SynthPatch& out);

    /** Un ciclo de la onda (para la tabla y para dibujarla). */
    std::vector<float> buildTable (int size) const;

    static const std::vector<SynthPatch>& builtIns();
    /** El sonido General MIDI (sigue el programa de la pista). */
    static SynthPatch generalMidiPatch();
    /** Una aproximación de cada instrumento General MIDI con este sintetizador. */
    static SynthPatch forGmProgram (int program);
};
} // namespace ss
