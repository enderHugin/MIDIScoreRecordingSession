// Transkun.h
#pragma once
#include <juce_audio_basics/juce_audio_basics.h>
#include <functional>
#include <vector>

/** Transcripción de piano con Transkun 2.0 (Yujia Yan, licencia MIT), sin Python: el modelo va en
    ONNX (exportado con tools/transkun/export_onnx.py) y todo lo demás, aquí. Sigue paso a paso
    tools/transkun/reference_onnx.py, que a su vez da las mismas notas que el Transkun original. */
namespace ss::transkun
{
/** Una nota (pitch 21-108) o un pedal (pitch -64 = resonancia, -67 = una corda), en segundos. */
struct Note
{
    double start = 0, end = 0;
    int pitch = 0, velocity = 0;
};

/** Quien ejecuta los modelos ONNX: ONNX Runtime en el escritorio, onnxruntime-web en el navegador.
    model: 0 = backbone, 1 = pairs, 2 = heads. Las salidas se dejan en outs, en orden. */
class Backend
{
public:
    virtual ~Backend() = default;
    virtual bool run (int model, const float* input, const std::vector<int64_t>& shape,
                      std::vector<std::vector<float>>& outs, juce::String& error) = 0;
};

/** Los tamaños y las tablas de la parte que hace el programa (transkun.json y transkun-frontend.bin). */
struct Info
{
    double fs = 44100;
    int hopSize = 1024, windowSize = 4096, frames = 691, nMels = 229, nChannels = 6, nSymbols = 90, ctxSize = 256,
        pairsChunk = 10;
    double segmentSeconds = 16, stepSeconds = 8, logEps = 1e-5;
    std::vector<int> symbols;
    std::vector<float> windows;   // [nChannels][windowSize]
    std::vector<float> freq2mels; // [windowSize/2+1][nMels]

    bool load (const juce::String& json, const juce::MemoryBlock& frontend, juce::String& error);
};

/** Lee un audio (wav, flac, ogg, mp3, aiff...) y lo deja a 44,1 kHz, 1 o 2 canales. */
bool loadAudio (const juce::File& file, juce::AudioBuffer<float>& out, juce::String& error);

class Engine
{
public:
    Engine (const Info& info, Backend& backend) : info (info), backend (backend) {}

    /** progress (0-1) devuelve false para cancelar. */
    bool transcribe (const juce::AudioBuffer<float>& audio44k, std::vector<Note>& notes, juce::String& error,
                     std::function<bool (double)> progress = {});

    // Por partes (para las pruebas)
    void features (const std::vector<std::vector<float>>& segment, std::vector<float>& out) const;
    static void viterbiBackward (const float* S, int T, int start, std::vector<std::pair<int, int>>& out);

private:
    const Info& info;
    Backend& backend;
    struct Event { double start, end; int pitch, velocity; bool hasOnset, hasOffset; };
    bool segment (const std::vector<std::vector<float>>& seg, std::vector<int>& startPos, int lastFrameIdx,
                  std::vector<Event>& events, std::vector<int>& lastP, juce::String& error);
};
} // namespace ss::transkun
