// AdditiveEngine.h
#pragma once
#include <cstdint>
#include <memory>
#include <vector>
#include "AdditivePatch.h"

namespace ss
{
/** El motor del instrumento aditivo: cada voz, sus parciales (un oscilador cada uno, con el nivel que le toca en
    cada momento) y lo que pide de cada banda de ruido; el ruido se hace una vez para todas las voces. Sin nada
    de JUCE por debajo más que el sonido (AdditivePatch): vale igual en el programa y en las pruebas. */
class AdditiveEngine
{
public:
    AdditiveEngine();

    void prepare (double sampleRate, int voices);
    /** Otro sonido. retouched: el mismo, retocado: lo que suena sigue sonando, ya cambiado. */
    void setPatch (std::shared_ptr<const AdditivePatch>, bool retouched);
    void noteOn (int note, int velocity);
    void noteOff (int note);
    void setBend (int value14, int rangeSemitones);
    void setPedal (bool down);
    void setModWheel (int value);
    void silence();
    void releaseAll();
    /** Suma a left y right lo que suena. Devuelve si ha sonado algo. */
    bool render (float* left, float* right, int numSamples);
    int activeVoices() const;

    static constexpr int block = 32, maxVoices = 32;

private:
    static constexpr int P = AdditivePatch::maxPartials, B = AdditivePatch::numBands;
    struct Voice
    {
        bool active = false, held = false, pedalHeld = false, released = false;
        int note = 60;
        float velocity = 1.0f, gain = 1.0f, fade = 1.0f;
        double time = 0.0, age = 0.0;
        int zoneA = 0, zoneB = 0;
        float mix = 0.0f, pitch = 60.0f;
        int partials = 0;
        std::uint32_t order = 0;
        std::shared_ptr<const AdditivePatch> patch;
        float x[P], y[P], c[P], s[P], amp[P], step[P], freq[P], ratio[P], tilt[P];
    };
    void control();
    void controlVoice (Voice&, float* bandPower);
    static void runVoice (Voice&, float* out, int count) noexcept;
    void runNoise (float* left, float* right, int count, bool warmUp) noexcept;
    void runEcho (float* left, float* right, int count) noexcept;
    void startVoice (Voice&, int note, int velocity);
    void designBands();

    std::vector<Voice> voices;
    std::shared_ptr<const AdditivePatch> patch;
    double rate = 44100.0;
    int blockPos = 0;
    std::uint32_t counter = 0;
    bool pedal = false;
    float bendCents = 0.0f, modWheel = 0.0f;
    double lfoPhase = 0.0;
    float drift = 0.0f, driftTarget = 0.0f;
    int driftCountdown = 0;
    std::uint32_t seed = 0x2545f491u;

    // El ruido: una fila de filtros por canal (dos etapas cada banda), y cuánto se pide ahora de cada banda
    float fb0[B] {}, fb2[B] {}, fa1[B] {}, fa2[B] {}, bandScale[B] {};
    float bandGain[B] {}, bandStep[B] {};
    float z[2][4][B] {};                  // por canal: z1 y z2 de cada etapa
    std::uint32_t seedA[B] {}, seedB[B] {};
    bool noiseRunning = false;
    float mono[block] {}, noiseL[block] {}, noiseR[block] {};

    std::vector<float> echoL, echoR;
    int echoPos = 0, echoTail = 0;
    float echoLowL = 0.0f, echoLowR = 0.0f;
};
} // namespace ss
