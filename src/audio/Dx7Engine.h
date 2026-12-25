// Dx7Engine.h
#pragma once
#include "Dx7Voice.h"
#include <memory>

namespace ss
{
/** Toca un sonido de seis operadores (el motor de third_party/msfa, el que lleva Dexed): varias notas a la vez,
    pedal, rueda de tono y rueda de modulación. Sin cerrojos: todo desde el hilo de audio. */
class Dx7Engine
{
public:
    Dx7Engine();
    ~Dx7Engine();
    void prepare (double sampleRate, int maxVoices);
    /** Otro sonido: con same (retocado), lo que suena cambia; si no, se calla. */
    void setVoice (const Dx7Voice&, bool same);
    void noteOn (int note, int velocity);   // 1 a 127
    void noteOff (int note);
    void setPedal (bool down);
    void setBend (int wheel14bits, int semitones);
    void setModWheel (int value);
    void releaseAll();
    void silence();
    /** Suma n muestras (mono) en out. false si no hay nada sonando (no toca out). */
    bool render (float* out, int n);
    int activeNotes() const;

    /** Cómo se conectan los operadores en un algoritmo (0 a 31). Índices 1 a 6, como los llama Yamaha. */
    struct Wiring
    {
        std::vector<int> modulators[7];     // los que modulan a cada uno
        bool carrier[7] = {};               // suena (los demás solo modulan)
        int feedbackFrom = 0, feedbackTo = 0;
    };
    static Wiring wiring (int algorithm);

private:
    struct Impl;
    std::unique_ptr<Impl> impl;
};
} // namespace ss
