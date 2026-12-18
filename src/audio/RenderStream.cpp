// RenderStream.cpp
#include "RenderStream.h"
#define MINIMP3_IMPLEMENTATION
#define MINIMP3_FLOAT_OUTPUT
#define MINIMP3_ONLY_MP3
#include "../../third_party/minimp3/minimp3.h"

namespace ss::rendered
{
int StreamDecoder::extraDelay()
{
    return 0;
}

StreamDecoder::StreamDecoder (std::shared_ptr<const RenderedSound> meta, double rate)
    : juce::Thread ("sonido grabado (a trozos)"), sourceRate (meta != nullptr ? meta->sampleRate : 48000.0), deviceRate (rate)
{
    out = std::make_shared<AudioEngine::RenderPlayback>();
    out->source = meta;
    out->rate = deviceRate;
    out->level = meta != nullptr && meta->gain > 0.0001f ? 1.0f / meta->gain : 1.0f;
    // Todo el sitio desde el principio (el motor lo lee mientras se llena: no puede moverse de sitio):
    // lo que dicen sus marcas de tiempo, y un poco más (el MP3 acaba algo después)
    const double seconds = meta != nullptr ? meta->seconds() : 0.0;
    const auto frames = (size_t) std::ceil ((seconds + 3.0) * deviceRate);
    out->frames.assign (frames * 2, 0);
    out->ready.store (0);
    toSkip = juce::jmax (0, meta != nullptr ? meta->delay : 0) + extraDelay();
    if (sourceRate <= 0.0 || deviceRate <= 0.0)
        broken = true;
    startThread();
}

StreamDecoder::~StreamDecoder()
{
    signalThreadShouldExit();
    more.signal();
    stopThread (4000);
}

void StreamDecoder::add (const void* data, size_t bytes)
{
    if (bytes == 0) return;
    {
        const std::lock_guard<std::mutex> sl (lock);
        const auto* p = static_cast<const uint8_t*> (data);
        pending.insert (pending.end(), p, p + bytes);
    }
    more.signal();
}

void StreamDecoder::finish()
{
    finished = true;
    more.signal();
}

double StreamDecoder::readySeconds() const noexcept
{
    return deviceRate > 0.0 ? (double) out->framesReady() / deviceRate : 0.0;
}

double StreamDecoder::totalSeconds() const noexcept
{
    return out->source != nullptr ? out->source->seconds() : 0.0;
}

void StreamDecoder::run()
{
    mp3dec_t dec;
    mp3dec_init (&dec);
    std::vector<uint8_t> buf;
    size_t pos = 0;
    std::vector<float> pcm (MINIMP3_MAX_SAMPLES_PER_FRAME);
    const double ratio = sourceRate / deviceRate; // muestras del MP3 por muestra de la tarjeta
    const bool resample = std::abs (ratio - 1.0) > 1.0e-9;
    juce::LagrangeInterpolator interpL, interpR;
    std::vector<float> inL, inR, outL (8192), outR (8192), l, r;
    auto& frames = out->frames;
    const auto capacity = (juce::int64) (frames.size() / 2);
    juce::int64 written = 0;
    bool seenFrame = false;

    auto push = [&] (const float* a, const float* b, int n)
    {
        for (int i = 0; i < n && written < capacity; ++i, ++written)
        {
            frames[(size_t) written * 2]     = (int16_t) juce::jlimit (-32768, 32767, juce::roundToInt (a[i] * 32767.0f));
            frames[(size_t) written * 2 + 1] = (int16_t) juce::jlimit (-32768, 32767, juce::roundToInt (b[i] * 32767.0f));
        }
        out->ready.store (written, std::memory_order_release);
    };
    // Lo leído, a la frecuencia de la tarjeta (con la misma conversión que al abrir la obra)
    auto convert = [&] (const float* a, const float* b, int m, bool last)
    {
        if (! resample)
        {
            push (a, b, m);
            return;
        }
        inL.insert (inL.end(), a, a + m);
        inR.insert (inR.end(), b, b + m);
        if (last)
        {
            inL.resize (inL.size() + 8, 0.0f);
            inR.resize (inR.size() + 8, 0.0f);
        }
        for (;;)
        {
            const int avail = (int) inL.size();
            const int produce = juce::jmin ((int) outL.size(), (int) std::floor ((avail - (last ? 8 : 4)) / ratio));
            if (produce <= 0)
                break;
            const int used = interpL.process (ratio, inL.data(), outL.data(), produce, avail, 0);
            interpR.process (ratio, inR.data(), outR.data(), produce, avail, 0);
            push (outL.data(), outR.data(), produce);
            inL.erase (inL.begin(), inL.begin() + juce::jmin (used, avail));
            inR.erase (inR.begin(), inR.begin() + juce::jmin (used, avail));
        }
    };

    while (! threadShouldExit() && ! broken.load())
    {
        {
            const std::lock_guard<std::mutex> sl (lock);
            if (! pending.empty())
            {
                if (pos > 0)
                {
                    buf.erase (buf.begin(), buf.begin() + (std::ptrdiff_t) pos);
                    pos = 0;
                }
                buf.insert (buf.end(), pending.begin(), pending.end());
                pending.clear();
            }
        }
        const bool last = finished.load();
        const size_t avail = buf.size() - pos;
        // Con menos de unos cuantos cuadros, se espera a que llegue más (un cuadro a medias se leería mal)
        if (! last && avail < 16384)
        {
            more.wait (100);
            continue;
        }
        mp3dec_frame_info_t info {};
        const int samples = mp3dec_decode_frame (&dec, buf.data() + pos, (int) avail, pcm.data(), &info);
        if (info.frame_bytes == 0)
        {
            if (last)
                break;          // no queda ningún cuadro entero
            more.wait (100);    // hace falta más
            continue;
        }
        const bool firstFrame = ! seenFrame;
        seenFrame = true;
        // El primer cuadro puede ser solo la etiqueta Xing/Info/VBRI (MuseScore, LAME): no es sonido, y JUCE
        // (con el que se midió su desfase al guardarla) se lo salta; si no, iría 1152 muestras tarde
        bool tagFrame = false;
        if (firstFrame)
        {
            const auto* f = buf.data() + pos + info.frame_offset; // donde empieza el cuadro (tras lo que no lo era)
            const int look = juce::jmin (info.frame_bytes - info.frame_offset, 64);
            for (int i = 4; i + 4 <= look && ! tagFrame; ++i)
                tagFrame = (memcmp (f + i, "Xing", 4) == 0 || memcmp (f + i, "Info", 4) == 0 || memcmp (f + i, "VBRI", 4) == 0);
        }
        pos += (size_t) info.frame_bytes;
        if (samples <= 0 || tagFrame)
            continue;
        l.resize ((size_t) samples);
        r.resize ((size_t) samples);
        for (int i = 0; i < samples; ++i)
        {
            l[(size_t) i] = pcm[(size_t) (i * info.channels)];
            r[(size_t) i] = pcm[(size_t) (i * info.channels + (info.channels > 1 ? 1 : 0))];
        }
        int start = 0;
        if (toSkip > 0)
        {
            start = (int) juce::jmin ((juce::int64) samples, toSkip);
            toSkip -= start;
        }
        if (samples > start)
            convert (l.data() + start, r.data() + start, samples - start, false);
    }
    if (! threadShouldExit())
    {
        convert (nullptr, nullptr, 0, true);
        out->ready.store (written, std::memory_order_release);
        drained = true;
    }
}
} // namespace ss::rendered
