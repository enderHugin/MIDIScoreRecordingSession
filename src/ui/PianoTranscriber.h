// PianoTranscriber.h
#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include <functional>

namespace ss::transcribe
{
/** Opciones de la transcripción (las del script audio_a_midi_piano.py). */
struct Options
{
    juce::File audio;
    juce::String key = "auto";   // "auto", "Bm", "F#"...
    juce::String timeSig = "4/4";
    double bpm = 0.0;            // 0 = lo busca solo
    juce::String grid = "auto";  // "auto", "4", "2", "3", "6"
    bool pedalLegato = true;
};

/** Grabación de piano (mp3, wav, flac...) a partitura: pide el archivo y las opciones, y lo
    transcribe en segundo plano con Python + Transkun (las librerías se instalan, si faltan, en un
    entorno aparte dentro de la carpeta del programa). Al terminar llama a openMidi con el MIDI de
    tempo fijo (el que encaja en una partitura). Solo escritorio. */
void start (juce::Component* parent, juce::ApplicationProperties& settings, const juce::File& stateDir,
            const juce::String& defaultTimeSig, std::function<void (const juce::File&)> openMidi);

/** Cierra la ventana (si la hay) y para lo que esté haciendo: al salir del programa. */
void shutdown();

/** El script, tal cual va dentro del programa (para usarlo por separado). */
juce::File writeScript (const juce::File& stateDir);
} // namespace ss::transcribe
