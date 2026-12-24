// PreviewStream.cpp
#include "PreviewStream.h"

namespace ss
{
PreviewStream::PreviewStream (const library::Entry& e, const juce::String& url, const juce::StringPairArray& headers,
                              const juce::String& tailUrl, double rate, const juce::File& dest, uint32_t trackIdsOr)
    : entry (e), deviceRate (rate), idsOr (trackIdsOr), saveTo (dest)
{
    startedAt = lastArrival = juce::Time::getMillisecondCounter();
    main = web::download (url, headers);
    main->onData = [this] (const char* d, size_t n, juce::int64 t) { arrived (d, n, t); };
    main->onEnd = [this] (int status) { ended (status); };

    // Las guardadas antes de la 0.72 llevan el tema al final: se pide aparte el último trozo, para
    // tenerlo enseguida (lo que se ve y suena, con su tema desde el principio)
    constexpr juce::int64 tailSize = 196608;
    if (tailUrl.isNotEmpty() && entry.size > tailSize * 2)
    {
        juce::StringPairArray h;
        h.set ("Range", "bytes=" + juce::String (entry.size - tailSize) + "-");
        tail = web::download (tailUrl, h);
        tail->onData = [this] (const char* d, size_t n, juce::int64)
        {
            tailBytes.append (d, n);
            if (tailBytes.size() > (size_t) tailSize + 65536) // no hizo caso del trozo: era la obra entera
            {
                tail->cancel();
                return;
            }
            const auto open = tailBytes.find ("<Theme>");
            const auto close = open != std::string::npos ? tailBytes.find ("</Theme>", open) : std::string::npos;
            if (close == std::string::npos || tailTheme.isNotEmpty())
                return;
            const auto xml = tailBytes.substr (open, close + 8 - open);
            if (auto xt = juce::parseXML (juce::String::fromUTF8 (xml.data(), (int) xml.size())))
            {
                tailTheme = xt->getAllSubText().trim();
                tail->cancel();
                if (tailTheme.isNotEmpty() && parser.themeJson().isEmpty())
                    changed();
            }
        };
    }
}

void PreviewStream::startDecoder()
{
    // Las pistas que cubre, con los números con que suenan aquí (si no, sonarían también sus instrumentos)
    auto meta = std::make_shared<RenderedSound> (*parser.render());
    for (auto& id : meta->tracks)
        id |= idsOr;
    decoder = std::make_unique<rendered::StreamDecoder> (meta, deviceRate);
}

PreviewStream::~PreviewStream()
{
    if (main != nullptr) main->cancel();
    if (tail != nullptr) tail->cancel();
}

juce::String PreviewStream::themeJson() const
{
    return parser.themeJson().isNotEmpty() ? parser.themeJson() : tailTheme;
}

bool PreviewStream::recordingPending() const noexcept
{
    return ! broken && (! parser.hasScore() || parser.renderComing());
}

std::shared_ptr<const AudioEngine::RenderPlayback> PreviewStream::playback() const
{
    return decoder != nullptr ? decoder->playback() : nullptr;
}

double PreviewStream::loadedFraction() const noexcept
{
    if (finished) return 1.0;
    // (el tamaño de la lista es el exacto; el que dice el servidor puede ser el de comprimida)
    const auto all = totalBytes();
    return all > 0 ? juce::jlimit (0.0, 1.0, (double) received / (double) all) : 0.0;
}

double PreviewStream::secondsLeft() const
{
    const double bps = bytesPerSecond();
    const auto all = totalBytes();
    return bps > 0.0 && all > 0 ? (double) juce::jmax ((juce::int64) 0, all - received) / bps : -1.0;
}

bool PreviewStream::stalled() const
{
    return ! finished && ! broken && juce::Time::getMillisecondCounter() - lastArrival > 3000;
}

void PreviewStream::justSave()
{
    onlySaving = true;
    decoder.reset();
    if (tail != nullptr) tail->cancel();
}

double PreviewStream::bytesPerSecond() const
{
    if (speed.size() < 2) return 0.0;
    const auto ms = speed.back().first - speed.front().first;
    if (ms < 300) return 0.0;
    return (double) (speed.back().second - speed.front().second) * 1000.0 / (double) ms;
}

void PreviewStream::arrived (const char* data, size_t size, juce::int64 t)
{
    if (broken || finished) return;
    received += (juce::int64) size;
    if (t > 0) total = t;
    const auto now = juce::Time::getMillisecondCounter();
    lastArrival = now;
    speed.push_back ({ now, received });
    while (speed.size() > 2 && now - speed.front().first > 4000)
        speed.pop_front();
    if (onlySaving)
    {
        parser.append (data, size);
        changed();
        return;
    }
    auto mp3 = [this] (const void* d, size_t n)
    {
        // Su sonido grabado empieza a llegar: si corresponde a la partitura, a decodificarse
        if (decoder == nullptr && parser.render() != nullptr && parser.renderValid())
            startDecoder();
        if (decoder != nullptr)
            decoder->add (d, n);
    };
    const auto news = parser.add (data, size, mp3);
    if (parser.failed())
    {
        broken = true;
        problem = juce::String::fromUTF8 ("No es una obra que se pueda leer.");
        if (main != nullptr) main->cancel();
    }
    if (parser.themeJson().isNotEmpty() && tail != nullptr)
        tail->cancel(); // su tema venía al principio: lo de atrás ya no hace falta
    changed();
}

void PreviewStream::ended (int status)
{
    if (broken || finished) return;
    if (status < 200 || status >= 300 || received == 0 || (total > 0 && received < total)
        || ! parser.looksWhole()) // (en la web, cortada a medias puede acabar como si nada)
    {
        broken = true;
        problem = received > 0 ? juce::String::fromUTF8 ("La descarga se cortó a medias.")
                : status == 0 ? juce::String::fromUTF8 ("No hay conexión.") : juce::String::fromUTF8 ("No se pudo bajar (") + juce::String (status) + ").";
        changed();
        return;
    }
    auto mp3 = [this] (const void* d, size_t n)
    {
        if (decoder == nullptr && parser.render() != nullptr && parser.renderValid())
            startDecoder();
        if (decoder != nullptr)
            decoder->add (d, n);
    };
    if (! onlySaving)
        parser.finish (mp3);
    if (decoder != nullptr)
        decoder->finish();
    if (! onlySaving && (parser.failed() || ! parser.hasScore()))
    {
        broken = true;
        problem = juce::String::fromUTF8 ("No es una obra que se pueda leer.");
        changed();
        return;
    }
    finished = true;
    // Entera: guardada, para abrirla sin bajarla otra vez
    saveTo.getParentDirectory().createDirectory();
    saveTo.replaceWithData (parser.bytes().data(), parser.bytes().size());
    if (tail != nullptr) tail->cancel();
    changed();
}

bool PreviewStream::canPlayFrom (double seconds) const
{
    if (broken || ! scoreReady() || recordingPending())
        return false;
    if (decoder == nullptr || decoder->complete())
        return true; // sin sonido grabado (con los instrumentos), o ya entero
    const double ahead = readySeconds() - seconds;
    if (ahead < 1.5)
        return false;
    const double all = totalSeconds(), bps = bytesPerSecond();
    if (all <= 0.0 || bps <= 0.0 || parser.mp3Size() <= 0)
        return ahead >= 4.0;
    // Cuántos segundos de grabación llegan por segundo: si menos de uno, se espera lo justo para que la
    // descarga acabe antes de que lo que suena la alcance
    const double textPerSecond = (double) parser.mp3Size() * 8.0 / 6.0 / all;
    const double rate = bps / textPerSecond;
    const double need = rate >= 1.15 ? 1.5 : juce::jmax (1.5, (1.0 - rate) * (all - seconds) * 1.15 + 1.0);
    return ahead >= need;
}
} // namespace ss
