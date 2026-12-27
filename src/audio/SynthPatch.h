// SynthPatch.h
#pragma once
#include <atomic>
#include <juce_core/juce_core.h>
#include <memory>
#include <vector>

namespace ss
{
namespace gmmap { struct OwnMap; }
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
    // Realismo (todo a 0 = como antes)
    float vibDepth = 0.0f;     // vibrato, en cents (0-60)
    float vibRate = 5.5f;      // vibrato, veces por segundo (2-9)
    float vibDelay = 0.3f;     // segundos hasta que entra el vibrato (0-2)
    float cutoff = 0.0f;       // filtro: armónicos que pasan (0 = sin filtro, 1-40)
    float filterEnv = 0.0f;    // armónicos de más al empezar la nota, que se van (0-40)
    float filterDecay = 0.3f;  // segundos que tarda en cerrarse el filtro (0.01-4)
    float filterVel = 0.0f;    // cuánto abre el filtro tocar fuerte (0-1)
    float noise = 0.0f;        // soplo, arco o macillo: ruido filtrado (0-1)
    float noiseDecay = 0.05f;  // segundos que dura el ruido (0 = mientras suena la nota)
    float punch = 0.0f;        // golpe inicial que cae deprisa (piano, guitarra) (0-1)
    float scoop = 0.0f;        // la nota entra un poco baja y sube (metales, voz), en cents (0-100)
    float stereo = 0.0f;       // abre el sonido en estéreo: graves a un lado, agudos al otro (0-1)
    // Salida
    float volume = 0.7f, velocity = 0.8f;
    /** "General MIDI": el sonido sale del programa de la pista (128 instrumentos) y el canal 10 es batería. */
    bool generalMidi = false;
    /** Con qué set suena el General MIDI de esta pista: el SF2 (sonidos grabados) o el OPL (este sintetizador). */
    bool recorded = false;
    /** El SF2 de esta pista: la huella del archivo (24 cifras; vacía: el de Configuración), su nombre, y la huella del
        recorte que trae la obra, si solo trae lo que usa (soundfonts::Ref). */
    juce::String soundFont, soundFontName, soundFontPart;
    /** Los sonidos OPL que trae la obra (vacío: los del mapa de este equipo). */
    std::shared_ptr<const gmmap::OwnMap> own;

    juce::var toVar() const;
    static SynthPatch fromVar (const juce::var&);
    juce::String toJson() const { return juce::JSON::toString (toVar(), true); }
    static SynthPatch fromJson (const juce::String& s) { return fromVar (juce::JSON::parse (s)); }
    bool saveTo (const juce::File&) const;
    static bool loadFrom (const juce::File&, SynthPatch& out);

    /** Un ciclo de la onda (para la tabla y para dibujarla). */
    std::vector<float> buildTable (int size) const;

    static const std::vector<SynthPatch>& builtIns();
    /** Otros de fábrica (FactorySounds); con una lista vacía, los del programa. Desde el hilo de mensajes. */
    static void setBuiltIns (std::vector<SynthPatch>);
    /** El sonido General MIDI (sigue el programa de la pista), con el set OPL o con el SF2. */
    static SynthPatch generalMidiPatch (bool withRecorded = false);
    /** El de una pista nueva o de un MIDI importado: el set de serie (Configuración > Sonidos General MIDI). */
    static SynthPatch newTrackPatch() { return generalMidiPatch (newTracksRecorded.load()); }
    static std::atomic<bool> newTracksRecorded;  // de serie, no: OPL
    /** Las obras de antes de la 0.90 no dicen el set: suenan con el que sonaban en este equipo (de serie, el SF2). */
    static std::atomic<bool> oldWorksRecorded;
    /** Una aproximación de cada instrumento General MIDI con este sintetizador. */
    static SynthPatch forGmProgram (int program);
};
} // namespace ss
