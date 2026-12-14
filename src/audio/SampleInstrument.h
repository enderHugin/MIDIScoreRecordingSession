// SampleInstrument.h
#pragma once
#include <juce_audio_formats/juce_audio_formats.h>
#include <array>
#include <vector>

namespace ss
{
/** Un instrumento de muestras (sonidos grabados): una o varias muestras, cada una con su bucle y su nota,
    y un mapa que dice qué muestra suena en cada tecla. Se lee de WAV, AIFF, FLAC, OGG, MP3, IFF/8SVX,
    S3I (Scream Tracker 3), XI (FastTracker 2), ITS e ITI (Impulse Tracker), y se guarda dentro de la obra. */
struct SampleInstrument
{
    enum class Loop { Off, Forward, PingPong, Backward };

    struct Sample
    {
        juce::String name;
        juce::AudioBuffer<float> data;   // 1 o 2 canales
        double rate = 44100.0;           // muestras por segundo a la nota base
        int rootNote = 60;               // nota MIDI que suena a su altura natural
        float tuneCents = 0.0f;          // afinación fina (+ = más agudo)
        float volume = 1.0f;             // 0..2
        float pan = 0.0f;                // -1..1
        int start = 0, end = 0;          // lo que suena (end exclusivo; 0 = hasta el final)
        Loop loop = Loop::Off;
        int loopStart = 0, loopEnd = 0;  // end exclusivo
        // Bucle mientras se mantiene la tecla (Impulse Tracker); al soltar, el bucle normal
        Loop sustainLoop = Loop::Off;
        int sustainStart = 0, sustainEnd = 0;
        int bits = 16;                   // con cuántos bits se guarda (8, 16 o 24)

        int length() const { return data.getNumSamples(); }
        int playEnd() const { return end > start && end <= length() ? end : length(); }
    };

    /** Envolvente de volumen por puntos (la de los trackers); si no hay puntos, la ADSR. */
    struct Envelope
    {
        std::vector<std::pair<float, float>> points; // (segundos, nivel 0..1)
        int sustain = -1, loopStart = -1, loopEnd = -1;
        bool active() const { return points.size() >= 2; }
    };

    juce::String name;
    std::vector<Sample> samples;
    std::array<int, 128> keyMap {};       // muestra de cada tecla (-1 = no suena)
    std::array<int, 128> keyNote {};      // la nota que toca esa tecla (normalmente la misma)
    float attack = 0.002f, decay = 0.0f, sustain = 1.0f, release = 0.25f; // ADSR (decay 0 = sin caída)
    Envelope envelope;
    float fadeOut = 0.0f;                 // tras soltar, cuánto baja por segundo (0 = nada; con envolvente)
    float gain = 1.0f;

    SampleInstrument();
    /** Una muestra para todas las teclas. */
    void mapAllKeysTo (int sampleIndex);
    /** El rango de teclas de cada muestra, para mostrarlo (la primera y la última tecla que la usan). */
    juce::Range<int> keysOf (int sampleIndex) const;
    void setKeys (int sampleIndex, int lowKey, int highKey);

    /** Guardar en la obra (el sonido, comprimido sin pérdida en FLAC) y leerlo. */
    juce::MemoryBlock toMemory() const;
    static bool fromMemory (const void* data, size_t size, SampleInstrument& out);

    /** Leer un archivo (cualquiera de los formatos de arriba). error explica por qué no se pudo. */
    static bool load (const juce::File& file, SampleInstrument& out, juce::String& error);
    /** Una sola muestra de un archivo de sonido (para añadirla a un instrumento). */
    static bool loadSample (const juce::File& file, Sample& out, juce::String& error);
    /** Los formatos que se pueden abrir, para el diálogo de archivos. */
    static juce::String fileFilter();

    /** Guardar una muestra como WAV (con su bucle y su nota en el archivo). */
    static bool saveWav (const Sample& s, const juce::File& file);

    // Ediciones de una muestra
    static void reverse (Sample& s);
    static void normalise (Sample& s);
    static void trim (Sample& s);           // quita lo que hay antes de start y después de end
    static void fade (Sample& s, bool in);  // fundido de entrada o de salida en start..end
};
} // namespace ss
