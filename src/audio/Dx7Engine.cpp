// Dx7Engine.cpp
#define _USE_MATH_DEFINES // (M_PI, en Windows)
#include "Dx7Engine.h"
#include <algorithm>
#include <bitset>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <iostream> // (todo lo que incluye el motor, aquí antes: él se incluye dentro de un espacio de nombres)
#include <math.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#if defined(__APPLE__)
 #include <libkern/OSAtomic.h>
#endif
#if defined(__clang__)
 #pragma clang diagnostic push
 #pragma clang diagnostic ignored "-Weverything"
#elif defined(__GNUC__)
 #pragma GCC diagnostic push
 #pragma GCC diagnostic ignored "-Wall"
 #pragma GCC diagnostic ignored "-Wextra"
 #pragma GCC diagnostic ignored "-Wconversion"
 #pragma GCC diagnostic ignored "-Wsign-conversion"
 #pragma GCC diagnostic ignored "-Wshadow"
 #pragma GCC diagnostic ignored "-Wold-style-cast"
#elif defined(_MSC_VER)
 #pragma warning (push, 0)
#endif
// Todo el motor, en su propio espacio de nombres (usa nombres muy corrientes: Env, Lfo, N, min, max...)
namespace ss::msfa
{
#include "../../third_party/msfa/synth.h"
#include "../../third_party/msfa/sin.cc"
#include "../../third_party/msfa/exp2.cc"
#include "../../third_party/msfa/freqlut.cc"
#include "../../third_party/msfa/lfo.cc"
#include "../../third_party/msfa/pitchenv.cc"
#include "../../third_party/msfa/env.cc"
#include "../../third_party/msfa/fm_op_kernel.cc"
#include "../../third_party/msfa/fm_core.cc"
#include "../../third_party/msfa/dx7note.cc"
} // namespace ss::msfa
#undef N_SAMPLES
#if defined(__clang__)
 #pragma clang diagnostic pop
#elif defined(__GNUC__)
 #pragma GCC diagnostic pop
#elif defined(_MSC_VER)
 #pragma warning (pop)
#endif

namespace ss
{
namespace
{
/** Las conexiones de cada algoritmo, tal como las usa el motor. */
struct Core : msfa::FmCore
{
    static int flags (int algorithm, int index) { return algorithms[algorithm & 31].ops[index]; }
};
} // namespace

struct Dx7Engine::Impl
{
    struct Note
    {
        msfa::Dx7Note dx;
        int key = -1;
        bool held = false, pedal = false;
        unsigned age = 0;
    };
    std::vector<std::unique_ptr<Note>> notes;
    Core core;
    msfa::Controllers ctrl;
    msfa::Lfo lfo {};
    Dx7Voice voice;
    bool pedalDown = false;
    unsigned ageCounter = 0;
    std::array<float, msfa::N> ready {};   // lo calculado y aún sin entregar (el motor va de 64 en 64)
    int readyAt = msfa::N;
    bool readySounds = false;

    Impl()
    {
        ctrl.core = &core;
        ctrl.pitch_cc = 0x2000;
        ctrl.pitch_range_up = ctrl.pitch_range_dn = 2;
        ctrl.pitch_step = 0;
        ctrl.masterTune = 0;
        ctrl.aftertouch_cc = ctrl.breath_cc = ctrl.foot_cc = ctrl.modwheel_cc = 0;
        ctrl.wheel.range = 50;     // la rueda de modulación: vibrato
        ctrl.wheel.pitch = true;
        ctrl.refresh();
    }
};

Dx7Engine::Dx7Engine() : impl (std::make_unique<Impl>())
{
    static const bool tables = [] { msfa::Exp2::init(); msfa::Tanh::init(); msfa::Sin::init(); return true; }();
    (void) tables;
    prepare (44100.0, 16);
}

Dx7Engine::~Dx7Engine() = default;

void Dx7Engine::prepare (double rate, int maxVoices)
{
    // (las tablas de frecuencia son comunes a todos: en el programa, todas las pistas van a la misma)
    msfa::Freqlut::init (rate);
    msfa::Lfo::init (rate);
    msfa::PitchEnv::init (rate);
    msfa::Env::init_sr (rate);
    impl->notes.clear();
    for (int i = 0; i < maxVoices; ++i)
        impl->notes.push_back (std::make_unique<Impl::Note>());
    impl->readyAt = msfa::N;
    setVoice (impl->voice, false);
}

void Dx7Engine::setVoice (const Dx7Voice& v, bool same)
{
    impl->voice = v;
    impl->voice.clamp();
    impl->lfo.reset (impl->voice.data.data() + Dx7Voice::LfoSpeed);
    if (! same)
        silence();
    else
        for (auto& n : impl->notes)
            if (n->key >= 0 && n->held)
                n->dx.update (impl->voice.data.data(), std::clamp (n->key + impl->voice.data[Dx7Voice::Transpose] - 24, 0, 127), 100);
}

void Dx7Engine::noteOn (int key, int velocity)
{
    auto& im = *impl;
    // La misma tecla otra vez: la de antes se suelta
    for (auto& n : im.notes)
        if (n->key == key && (n->held || n->pedal))
        {
            n->held = n->pedal = false;
            n->dx.keyup();
        }
    // Una libre; si no hay, la que más tiempo lleva soltada; y si no, la más antigua
    Impl::Note* pick = nullptr;
    for (auto& n : im.notes)
        if (n->key < 0) { pick = n.get(); break; }
    if (pick == nullptr)
        for (auto& n : im.notes)
        {
            const bool loose = ! n->held && ! n->pedal, pickLoose = pick != nullptr && ! pick->held && ! pick->pedal;
            if (pick == nullptr || (loose && ! pickLoose) || (loose == pickLoose && n->age < pick->age))
                pick = n.get();
        }
    if (pick == nullptr)
        return;
    im.lfo.keydown();
    pick->key = key;
    pick->held = true;
    pick->pedal = false;
    pick->age = ++im.ageCounter;
    pick->dx.init (im.voice.data.data(), std::clamp (key + im.voice.data[Dx7Voice::Transpose] - 24, 0, 127), velocity, &im.ctrl);
    if (im.voice.data[Dx7Voice::KeySync])
        pick->dx.oscSync();
}

void Dx7Engine::noteOff (int key)
{
    for (auto& n : impl->notes)
        if (n->key == key && n->held)
        {
            n->held = false;
            if (impl->pedalDown) n->pedal = true;
            else                 n->dx.keyup();
        }
}

void Dx7Engine::setPedal (bool down)
{
    impl->pedalDown = down;
    if (! down)
        for (auto& n : impl->notes)
            if (n->pedal)
            {
                n->pedal = false;
                n->dx.keyup();
            }
}

void Dx7Engine::setBend (int wheel, int semitones)
{
    impl->ctrl.pitch_cc = wheel;
    impl->ctrl.pitch_range_up = impl->ctrl.pitch_range_dn = semitones;
}

void Dx7Engine::setModWheel (int value)
{
    impl->ctrl.modwheel_cc = value;
    impl->ctrl.refresh();
}

void Dx7Engine::releaseAll()
{
    for (auto& n : impl->notes)
        if (n->held || n->pedal)
        {
            n->held = n->pedal = false;
            n->dx.keyup();
        }
}

void Dx7Engine::silence()
{
    for (auto& n : impl->notes)
    {
        n->key = -1;
        n->held = n->pedal = false;
    }
}

int Dx7Engine::activeNotes() const
{
    return (int) std::count_if (impl->notes.begin(), impl->notes.end(), [] (const auto& n) { return n->key >= 0; });
}

bool Dx7Engine::render (float* out, int n)
{
    auto& im = *impl;
    bool any = false;
    for (int i = 0; i < n;)
    {
        if (im.readyAt >= msfa::N)
        {
            // Otro trozo de 64: se suman las notas en enteros, como hace el motor
            alignas (16) std::int32_t sum[msfa::N] = {};
            const auto lfo = im.lfo.getsample(), delay = im.lfo.getdelay();
            im.readySounds = false;
            for (auto& note : im.notes)
            {
                if (note->key < 0) continue;
                alignas (16) std::int32_t one[msfa::N] = {};
                note->dx.compute (one, lfo, delay, &im.ctrl);
                for (int k = 0; k < msfa::N; ++k) sum[k] += one[k] >> 4; // (>> 4: que quepan muchas notas)
                im.readySounds = true;
                if (! note->dx.isPlaying())
                    note->key = -1;
            }
            for (int k = 0; k < msfa::N; ++k)
                im.ready[(size_t) k] = (float) sum[k] * (1.0f / 16777216.0f);
            im.readyAt = 0;
        }
        const int m = std::min (n - i, (int) msfa::N - im.readyAt);
        if (im.readySounds)
        {
            any = true;
            for (int k = 0; k < m; ++k) out[i + k] += im.ready[(size_t) (im.readyAt + k)];
        }
        im.readyAt += m;
        i += m;
    }
    return any;
}

Dx7Engine::Wiring Dx7Engine::wiring (int algorithm)
{
    // El motor escribe cada operador en una de dos líneas o en la salida; el que lee una línea recibe a los que
    // la escribieron desde la última vez que se empezó de nuevo
    Wiring w;
    std::vector<int> line[3];
    for (int i = 0; i < 6; ++i)
    {
        const int f = Core::flags (algorithm, i), op = 6 - i, in = (f >> 4) & 3, out = f & 3;
        if (in != 0) w.modulators[op] = line[in];
        if ((f & msfa::FB_IN) != 0)  w.feedbackTo = op;
        if ((f & msfa::FB_OUT) != 0) w.feedbackFrom = op;
        if (out == 0) w.carrier[op] = true;
        else
        {
            if ((f & msfa::OUT_BUS_ADD) == 0) line[out].clear();
            line[out].push_back (op);
        }
    }
    return w;
}
} // namespace ss
