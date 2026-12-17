// RenderedPlayback.h
#pragma once
#include "AudioEngine.h"
#include <atomic>

namespace ss::rendered
{
/** Muestras que el MP3 (codificado con shine y leído con JUCE) añade al principio. */
int mp3Delay();

/** Convierte el sonido grabado (MP3) en muestras listas para sonar a la frecuencia de la tarjeta
    (16 bits, estéreo). Tarda: en otro hilo. cancel: para dejarlo a medias. */
std::shared_ptr<AudioEngine::RenderPlayback> decode (std::shared_ptr<const RenderedSound> source, double deviceRate,
                                                     const std::atomic<bool>* cancel = nullptr);

/** Codifica estéreo en MP3 (192 kbps) a memoria. */
bool encode (const float* left, const float* right, int64_t numSamples, double rate, juce::MemoryBlock& mp3, juce::String& error);
} // namespace ss::rendered
