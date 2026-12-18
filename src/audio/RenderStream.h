// RenderStream.h
#pragma once
#include "AudioEngine.h"
#include <atomic>
#include <mutex>
#include <vector>

namespace ss::rendered
{
/** El sonido grabado decodificándose a medida que llega (Escuchar en Explorar, sin esperar a bajarlo
    entero): se le van dando trozos del MP3 y va llenando las muestras a la frecuencia de la tarjeta.
    playback() se puede dar al motor desde el principio: suena hasta donde haya llegado (ready). */
class StreamDecoder : private juce::Thread
{
public:
    /** meta: el sonido grabado sin el MP3 (frecuencia, marcas de tiempo, desfase, ganancia). */
    StreamDecoder (std::shared_ptr<const RenderedSound> meta, double deviceRate);
    ~StreamDecoder() override;

    /** Más MP3 (cualquier hilo). */
    void add (const void* data, size_t bytes);
    /** Ya no llega más: se decodifica lo que queda. */
    void finish();

    std::shared_ptr<const AudioEngine::RenderPlayback> playback() const { return out; }
    /** Segundos listos para sonar, y los que tendrá en total (por sus marcas de tiempo). */
    double readySeconds() const noexcept;
    double totalSeconds() const noexcept;
    /** Ya decodificado entero. */
    bool complete() const noexcept { return finished.load() && drained.load(); }
    bool failed() const noexcept { return broken.load(); }

    /** Lo que el decodificador de aquí (minimp3) se adelanta respecto al de JUCE (con el que se mide
        el desfase guardado): se quitan también, para que suene exactamente igual que al abrirla. */
    static int extraDelay();

private:
    void run() override;
    std::shared_ptr<AudioEngine::RenderPlayback> out;
    std::mutex lock;
    std::vector<uint8_t> pending;           // lo llegado y aún sin decodificar
    std::atomic<bool> finished { false }, drained { false }, broken { false };
    juce::WaitableEvent more;
    double sourceRate = 48000.0, deviceRate = 48000.0;
    juce::int64 toSkip = 0;
};
} // namespace ss::rendered
