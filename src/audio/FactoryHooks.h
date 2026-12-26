// FactoryHooks.h
#pragma once
#include "Dx7Synth.h"
#include "SynthPatch.h"
#include <juce_events/juce_events.h>
#include <functional>

/** Lo que las ventanas de los sonidos necesitan de los sonidos de fábrica (los que traen los programas de todos). Los
    cambia solo su dueño, con su cuenta; quién es y cómo se guardan lo pone la ventana principal (FactorySounds). */
namespace ss::factory
{
struct Hooks
{
    std::function<bool()> mine;                                               // ¿los puede cambiar quien está aquí?
    std::function<void (const SynthPatch&)> saveFm;                           // un sonido FM, a los de fábrica (pregunta)
    std::function<void (const Dx7Voice&, int bank)> saveFm6;                  // un sonido, a un banco de fábrica (-1: uno nuevo)
    std::function<void (const juce::String& name, const std::vector<Dx7Voice>&)> saveFm6Bank;
    std::function<void (int bank, int row)> removeFm6;
};
inline Hooks& hooks()
{
    static Hooks h;
    return h;
}
inline bool mine() { return hooks().mine && hooks().mine(); }

/** Avisa cuando los de fábrica pasan a ser otros (para rehacer las listas abiertas). */
inline juce::ChangeBroadcaster& changes()
{
    static auto* b = new juce::ChangeBroadcaster(); // (no se borra: hay ventanas que se cierran después de main)
    return *b;
}
} // namespace ss::factory
