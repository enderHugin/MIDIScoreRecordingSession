// RenderedPlayback.cpp
#include "RenderedPlayback.h"
#include "AudioExport.h"

namespace ss::rendered
{
int mp3Delay()
{
    // shine (576 muestras de su ventana) + el decodificador de JUCE (529): medido en RenderTest
    // (un golpe en la muestra 30000 sale en la 31058, a 44,1 y a 48 kHz)
    return 1058;
}

std::shared_ptr<AudioEngine::RenderPlayback> decode (std::shared_ptr<const RenderedSound> source, double deviceRate,
                                                     const std::atomic<bool>* cancel)
{
    if (source == nullptr || source->mp3.getSize() == 0 || deviceRate <= 0)
        return {};
    juce::MP3AudioFormat format;
    std::unique_ptr<juce::AudioFormatReader> reader (format.createReaderFor (
        new juce::MemoryInputStream (source->mp3.getData(), source->mp3.getSize(), false), true));
    if (reader == nullptr)
        return {};
    auto out = std::make_shared<AudioEngine::RenderPlayback>();
    out->source = source;
    out->rate = deviceRate;
    out->level = source->gain > 0.0001f ? 1.0f / source->gain : 1.0f;
    const double ratio = source->sampleRate / deviceRate; // muestras del MP3 por muestra de la tarjeta
    const bool resample = std::abs (ratio - 1.0) > 1.0e-9;
    out->frames.reserve ((size_t) ((double) reader->lengthInSamples / ratio * 2.0) + 4096);

    constexpr int chunk = 32768;
    juce::AudioBuffer<float> buf (2, chunk);
    std::vector<float> inL, inR;                   // lo leído que falta por convertir
    std::vector<float> outL (chunk * 2 + 16), outR (chunk * 2 + 16);
    juce::LagrangeInterpolator interpL, interpR;
    juce::int64 pos = 0, toSkip = juce::jmax (0, source->delay);
    auto push = [&out] (const float* l, const float* r, int n)
    {
        for (int i = 0; i < n; ++i)
        {
            out->frames.push_back ((int16_t) juce::jlimit (-32768, 32767, juce::roundToInt (l[i] * 32767.0f)));
            out->frames.push_back ((int16_t) juce::jlimit (-32768, 32767, juce::roundToInt (r[i] * 32767.0f)));
        }
    };
    for (;;)
    {
        if (cancel != nullptr && cancel->load())
            return {};
        const int n = (int) juce::jmin ((juce::int64) chunk, reader->lengthInSamples - pos);
        if (n <= 0)
            break;
        buf.clear();
        reader->read (&buf, 0, n, pos, true, true);
        pos += n;
        const int skip = (int) juce::jmin ((juce::int64) n, toSkip);
        toSkip -= skip;
        const float* l = buf.getReadPointer (0) + skip;
        const float* r = buf.getReadPointer (reader->numChannels > 1 ? 1 : 0) + skip;
        const int m = n - skip;
        if (! resample)
        {
            push (l, r, m);
            continue;
        }
        inL.insert (inL.end(), l, l + m);
        inR.insert (inR.end(), r, r + m);
        const int avail = (int) inL.size();
        const int produce = juce::jmin ((int) outL.size(), (int) std::floor ((avail - 4) / ratio));
        if (produce <= 0)
            continue;
        const int used = interpL.process (ratio, inL.data(), outL.data(), produce, avail, 0);
        interpR.process (ratio, inR.data(), outR.data(), produce, avail, 0);
        push (outL.data(), outR.data(), produce);
        inL.erase (inL.begin(), inL.begin() + juce::jmin (used, avail));
        inR.erase (inR.begin(), inR.begin() + juce::jmin (used, avail));
    }
    if (resample && ! inL.empty())
    {
        const int avail = (int) inL.size();
        inL.resize ((size_t) avail + 8, 0.0f);
        inR.resize ((size_t) avail + 8, 0.0f);
        const int produce = juce::jmin ((int) outL.size(), (int) std::floor (avail / ratio));
        if (produce > 0)
        {
            interpL.process (ratio, inL.data(), outL.data(), produce, (int) inL.size(), 0);
            interpR.process (ratio, inR.data(), outR.data(), produce, (int) inR.size(), 0);
            push (outL.data(), outR.data(), produce);
        }
    }
    out->frames.shrink_to_fit();
    return out;
}

bool encode (const float* left, const float* right, int64_t numSamples, double rate, juce::MemoryBlock& mp3, juce::String& error)
{
    juce::TemporaryFile temp (".mp3");
    {
        AudioFileSink sink;
        if (! sink.open (temp.getFile(), AudioFileSink::Format::mp3, rate, 192, error))
            return false;
        for (int64_t p = 0; p < numSamples; p += 4096)
        {
            const int n = (int) juce::jmin ((int64_t) 4096, numSamples - p);
            if (! sink.write (left + p, right + p, n)) { error = "No se pudo codificar el sonido."; return false; }
        }
        if (! sink.close()) { error = "No se pudo terminar el sonido."; return false; }
    }
    mp3.reset();
    return temp.getFile().loadFileAsData (mp3) && mp3.getSize() > 0;
}
} // namespace ss::rendered
