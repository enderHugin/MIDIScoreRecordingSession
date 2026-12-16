// StreamAudio.cpp
#include "StreamAudio.h"
#include <atomic>
#include <vector>

namespace ss::streamaudio
{
namespace
{
/** Cola de muestras estéreo (16 bits) de un escritor y un lector. */
struct Queue
{
    static constexpr int capacity = rate * 2; // 2 s
    juce::AbstractFifo fifo { capacity };
    std::vector<juce::int16> data = std::vector<juce::int16> ((size_t) capacity * 2);

    int write (const juce::int16* src, int frames)
    {
        int s1, n1, s2, n2;
        fifo.prepareToWrite (frames, s1, n1, s2, n2);
        if (n1 > 0) std::copy (src, src + n1 * 2, data.begin() + s1 * 2);
        if (n2 > 0) std::copy (src + n1 * 2, src + (n1 + n2) * 2, data.begin() + s2 * 2);
        fifo.finishedWrite (n1 + n2);
        return n1 + n2;
    }
    int read (juce::int16* dest, int frames)
    {
        int s1, n1, s2, n2;
        fifo.prepareToRead (frames, s1, n1, s2, n2);
        if (dest != nullptr)
        {
            if (n1 > 0) std::copy (data.begin() + s1 * 2, data.begin() + (s1 + n1) * 2, dest);
            if (n2 > 0) std::copy (data.begin() + s2 * 2, data.begin() + (s2 + n2) * 2, dest + n1 * 2);
        }
        fifo.finishedRead (n1 + n2);
        return n1 + n2;
    }
};

Queue captured, received;
std::atomic<bool> capturing { false }, playing { false };

// Captura: paso de la frecuencia del aparato a 24 kHz (lineal, suficiente para escuchar)
double capPos = 0.0;
float capLast[2] {};

// Reproducción: de 24 kHz a la del aparato, con un colchón para los saltos de la red
double playPos = 0.0;
float playA[2] {}, playB[2] {};
bool buffering = true;

inline juce::int16 toInt16 (float v) { return (juce::int16) juce::jlimit (-32767, 32767, (int) std::lround (v * 32767.0f)); }
} // namespace

void setCapturing (bool on)
{
    if (! on) captured.fifo.reset();
    capturing = on;
}

int readCaptured (juce::int16* dest, int maxFrames)
{
    return captured.read (dest, juce::jmin (maxFrames, captured.fifo.getNumReady()));
}

void setPlaying (bool on)
{
    playing = on;
}

void pushReceived (const juce::int16* samples, int frames)
{
    if (! playing) return;
    // Demasiado retraso acumulado (más de medio segundo): se tira lo viejo
    if (received.fifo.getNumReady() > rate / 2)
        received.read (nullptr, received.fifo.getNumReady() - rate / 5);
    received.write (samples, frames);
}

void capture (const float* const* outputs, int numOutputs, int numSamples, double deviceRate)
{
    if (! capturing || numOutputs <= 0 || deviceRate <= 0) return;
    const float* l = outputs[0];
    const float* r = numOutputs > 1 && outputs[1] != nullptr ? outputs[1] : outputs[0];
    if (l == nullptr) return;
    const double step = deviceRate / rate;  // muestras del aparato por cada una de 24 kHz
    juce::int16 out[2 * 512];
    int n = 0;
    // capPos: posición (en muestras de este bloque, empezando en -1 = la última del anterior)
    while (capPos < numSamples - 1)
    {
        const int i = (int) std::floor (capPos);
        const float f = (float) (capPos - i);
        const float l0 = i < 0 ? capLast[0] : l[i], r0 = i < 0 ? capLast[1] : r[i];
        const float l1 = l[i + 1], r1 = r[i + 1];
        out[n * 2] = toInt16 (l0 + (l1 - l0) * f);
        out[n * 2 + 1] = toInt16 (r0 + (r1 - r0) * f);
        if (++n == 512) { captured.write (out, n); n = 0; }
        capPos += step;
    }
    if (n > 0) captured.write (out, n);
    capPos -= numSamples;
    capLast[0] = l[numSamples - 1];
    capLast[1] = r[numSamples - 1];
}

void mixInto (float* const* outputs, int numOutputs, int numSamples, double deviceRate)
{
    if (! playing || numOutputs <= 0 || deviceRate <= 0) return;
    const int ready = received.fifo.getNumReady();
    if (buffering)
    {
        if (ready < rate * 3 / 20) return; // 150 ms de colchón antes de empezar
        buffering = false;
    }
    const double step = (double) rate / deviceRate;
    float* l = outputs[0];
    float* r = numOutputs > 1 ? outputs[1] : nullptr;
    for (int s = 0; s < numSamples; ++s)
    {
        while (playPos >= 1.0)
        {
            juce::int16 next[2];
            if (received.read (next, 1) == 0) { buffering = true; return; } // se acabó: espera a que llegue más
            playA[0] = playB[0]; playA[1] = playB[1];
            playB[0] = next[0] / 32768.0f; playB[1] = next[1] / 32768.0f;
            playPos -= 1.0;
        }
        const float f = (float) playPos;
        if (l != nullptr) l[s] += playA[0] + (playB[0] - playA[0]) * f;
        if (r != nullptr) r[s] += playA[1] + (playB[1] - playA[1]) * f;
        playPos += step;
    }
}
} // namespace ss::streamaudio
