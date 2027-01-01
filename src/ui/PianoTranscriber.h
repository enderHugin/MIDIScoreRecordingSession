// PianoTranscriber.h
#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include <functional>
#include "../transcribe/Transkun.h"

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
    /** Solo para sacar el tempo de una grabación (la obra ya está escrita): sus notas, a esta función. */
    std::function<juce::String (const std::vector<transkun::Note>&)> forTempo; // devuelve lo que pasó (para la ventana)
};

/** Grabación de piano (mp3, wav, flac...) a partitura: pide el archivo y las opciones, y lo
    transcribe en segundo plano con Transkun en ONNX (src/transcribe/), sin Python, en el escritorio
    y en la web. El modelo se descarga la primera vez, con permiso. Al terminar llama a openMidi con
    el MIDI de tempo fijo (el que encaja en una partitura). */
void start (juce::Component* parent, juce::ApplicationProperties& settings, const juce::File& stateDir,
            const juce::String& defaultTimeSig, std::function<void (const juce::File&)> openMidi);

/** El tempo de una grabación de la obra que ya está escrita (el rubato): pide el audio (o un
    _crudo.mid), lo transcribe y pasa sus notas (en segundos) a done, en el hilo de mensajes. */
void startForTempo (juce::Component* parent, juce::ApplicationProperties& settings, const juce::File& stateDir,
                    std::function<juce::String (const std::vector<transkun::Note>&, const juce::File& audio)> done);

/** Si está transcribiendo o descargando el modelo (para no reiniciar el programa en medio). */
bool isWorking();

/** Cierra la ventana (si la hay) y para lo que esté haciendo: al salir del programa. */
void shutdown();

/** Carpeta del modelo que trae el propio programa junto al ejecutable (transkun/), y la primera pieza que le
    falta (vacío si está completo). La versión de la tienda usa solo ese: no descarga nada. */
juce::File bundledModel();
juce::String missingBundledFile();
} // namespace ss::transcribe
