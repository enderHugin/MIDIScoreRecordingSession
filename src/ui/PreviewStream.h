// PreviewStream.h
#pragma once
#include "Library.h"
#include "WebRequest.h"
#include "../model/SessionStream.h"
#include "../audio/RenderStream.h"
#include <deque>

namespace ss
{
/** Una obra de Explorar bajándose para escucharla: empieza al elegirla (precarga) y puede sonar antes de
    acabar de bajar. Va leyendo el .session a medida que llega: la partitura y el tema primero, y su
    sonido grabado decodificándose mientras tanto. Al acabar, se guarda en saveTo (para abrirla sin
    bajarla otra vez). Todo en el hilo de mensajes. */
class PreviewStream
{
public:
    /** trackIdsOr: cómo se renumeran sus pistas al sonar junto a las tuyas (las que cubre su sonido
        grabado, igual: si no, sonarían también sus instrumentos). */
    PreviewStream (const library::Entry&, const juce::String& url, const juce::StringPairArray& headers,
                   const juce::String& tailUrl, double deviceRate, const juce::File& saveTo, uint32_t trackIdsOr);
    ~PreviewStream();

    const library::Entry entry;
    /** Algo nuevo: la partitura, el tema, más datos, el final o un error. */
    std::function<void()> onChange;

    bool scoreReady() const noexcept { return parser.hasScore(); }
    /** La partitura (sin su sonido grabado), con su tema en cuanto llega. */
    const Song& song() const noexcept { return parser.score(); }
    /** Su tema (puede llegar antes que la partitura, si va al final del archivo: se pide aparte). */
    juce::String themeJson() const;
    /** Lleva sonido grabado que corresponde a la partitura (si lo lleva y no, suena con los instrumentos). */
    bool hasRecording() const noexcept { return decoder != nullptr; }
    /** Lleva sonido grabado, pero ya no corresponde a la partitura (suena con los instrumentos). */
    bool recordingStale() const noexcept { return parser.render() != nullptr && ! parser.renderValid(); }
    /** Aún no se sabe si lo lleva (la partitura ya, sus datos todavía no). */
    bool recordingPending() const noexcept;
    std::shared_ptr<const AudioEngine::RenderPlayback> playback() const;
    double totalSeconds() const noexcept { return decoder != nullptr ? decoder->totalSeconds() : 0.0; }
    /** Su sonido grabado ya está entero, listo para sonar. */
    bool recordingComplete() const noexcept { return decoder != nullptr && decoder->complete(); }
    double readySeconds() const noexcept { return decoder != nullptr ? decoder->readySeconds() : 0.0; }
    /** De 0 a 1: lo bajado. */
    double loadedFraction() const noexcept;
    juce::int64 receivedBytes() const noexcept { return received; }
    /** Lo que ocupa entera (0: no se sabe). */
    juce::int64 totalBytes() const noexcept { return entry.size > 0 ? entry.size : juce::jmax ((juce::int64) 0, total); }
    /** Lo que falta, a la velocidad de los últimos segundos (-1: aún no se sabe). */
    double secondsLeft() const;
    /** Lleva unos segundos sin llegar nada. */
    bool stalled() const;
    /** Desde ahora, solo bajarla (se va a abrir): ni se lee ni se decodifica por el camino. */
    void justSave();
    bool complete() const noexcept { return finished && ! broken; }
    bool failed() const noexcept { return broken; }
    juce::String error() const { return problem; }
    juce::File file() const { return saveTo; }
    /** ¿Puede sonar ya desde ahí (segundos de la grabación) sin cortarse, a la velocidad a la que llega? */
    bool canPlayFrom (double seconds) const;

private:
    std::shared_ptr<web::Download> main, tail;
    io::SessionStream parser;
    std::unique_ptr<rendered::StreamDecoder> decoder;
    juce::String tailTheme;
    std::string tailBytes;
    juce::int64 received = 0, total = -1;
    double deviceRate;
    uint32_t idsOr = 0;
    void startDecoder();
    juce::File saveTo;
    bool finished = false, broken = false;
    juce::String problem;
    std::deque<std::pair<juce::uint32, juce::int64>> speed; // (ms, bytes recibidos): la velocidad
    juce::uint32 startedAt = 0, lastArrival = 0;
    bool onlySaving = false;
    void arrived (const char* data, size_t size, juce::int64 total);
    void ended (int status);
    void changed() { if (onChange) onChange(); }
    double bytesPerSecond() const;
};
} // namespace ss
