// AudioInput.h
#pragma once
#include <juce_audio_basics/juce_audio_basics.h>
#include <functional>

namespace ss::audioinput
{
/** Lo que entra por el micrófono o la entrada de línea, para quien lo quiera grabar (el editor de
    muestras). El motor de audio llama a feed() en cada bloque; sin nadie escuchando, no hace nada. */
struct Sink
{
    virtual ~Sink() = default;
    /** En el hilo del audio: rápido, sin reservar memoria. */
    virtual void audioIn (const float* const* channels, int numChannels, int numSamples) = 0;
};

inline juce::SpinLock& lock() { static juce::SpinLock l; return l; }
inline Sink*& sink() { static Sink* s = nullptr; return s; }

inline void setSink (Sink* s)
{
    const juce::SpinLock::ScopedLockType sl (lock());
    sink() = s;
}

inline void feed (const float* const* channels, int numChannels, int numSamples)
{
    const juce::SpinLock::ScopedTryLockType sl (lock());
    if (sl.isLocked() && sink() != nullptr && numChannels > 0)
        sink()->audioIn (channels, numChannels, numSamples);
}

/** Abre la entrada de audio (si no lo estaba). Devuelve el error, o vacío; rate: a cuántas muestras
    por segundo llega. Lo pone el programa al arrancar. */
inline std::function<juce::String (double& rate)>& enable() { static std::function<juce::String (double&)> f; return f; }
/** Ya no se graba: en la web se cierra el micrófono (en el escritorio, la entrada sigue como está). */
inline std::function<void()>& disable() { static std::function<void()> f; return f; }
/** Si el micrófono no se pudo abrir después (en la web, el permiso llega más tarde): por qué. */
inline juce::String& lastError() { static juce::String e; return e; }
} // namespace ss::audioinput
