// AudioExport.h
#pragma once
#include <juce_audio_formats/juce_audio_formats.h>
#include <memory>

namespace ss
{
/** Escribe audio estéreo a un archivo: WAV (16 o 24 bits) o MP3 (con shine, a velocidad fija). */
class AudioFileSink
{
public:
    enum class Format { wav16, wav24, mp3, wavFloat }; // wavFloat: 32 bits en coma flotante, sin recortar (archivo intermedio)

    AudioFileSink();
    ~AudioFileSink();

    /** Abre el archivo. Para MP3 la frecuencia debe ser 32000, 44100 o 48000 y kbps uno de los del estándar. */
    bool open (const juce::File& file, Format format, double sampleRate, int mp3Kbps, juce::String& error);
    /** Añade numSamples muestras de los dos canales (se recortan a ±1). */
    bool write (const float* left, const float* right, int numSamples);
    /** Termina y cierra el archivo. */
    bool close();

    /** Muestras que hubo que recortar porque pasaban de ±1. */
    juce::int64 clippedSamples() const noexcept { return clipped; }

    static bool mp3SampleRateOk (double sampleRate);

private:
    struct Mp3;
    Format format = Format::wav16;
    std::unique_ptr<juce::AudioFormatWriter> wavWriter;
    std::unique_ptr<Mp3> mp3;
    juce::int64 clipped = 0;
    juce::HeapBlock<float> tmpL, tmpR;
    int tmpSize = 0;
};
} // namespace ss
