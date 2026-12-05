// Transkun.cpp
#include "Transkun.h"
#include <juce_audio_formats/juce_audio_formats.h>
#include <juce_dsp/juce_dsp.h>
#include <algorithm>
#include <cmath>
#include <map>

namespace ss::transkun
{
//==============================================================================
bool Info::load (const juce::String& json, const juce::MemoryBlock& frontend, juce::String& error)
{
    const auto v = juce::JSON::parse (json);
    if (! v.isObject())
    {
        error = "transkun.json no se entiende";
        return false;
    }
    fs = (double) v["fs"];
    hopSize = (int) v["hopSize"];
    windowSize = (int) v["windowSize"];
    frames = (int) v["frames"];
    nMels = (int) v["nMels"];
    nChannels = (int) v["nChannels"];
    nSymbols = (int) v["nSymbols"];
    ctxSize = (int) v["ctxSize"];
    pairsChunk = (int) v["pairsChunk"];
    segmentSeconds = (double) v["segmentSizeInSecond"];
    stepSeconds = (double) v["segmentHopSizeInSecond"];
    logEps = (double) v["logEps"];
    symbols.clear();
    if (auto* arr = v["symbols"].getArray())
        for (auto& s : *arr)
            symbols.push_back ((int) s);
    const size_t nWin = (size_t) (nChannels * windowSize);
    const size_t nMel = (size_t) ((windowSize / 2 + 1) * nMels);
    if ((int) symbols.size() != nSymbols || frontend.getSize() != (nWin + nMel) * sizeof (float) || fs <= 0 || hopSize <= 0)
    {
        error = "Los archivos del modelo no cuadran entre sí (¿descarga a medias?)";
        return false;
    }
    windows.assign ((const float*) frontend.getData(), (const float*) frontend.getData() + nWin);
    freq2mels.assign ((const float*) frontend.getData() + nWin, (const float*) frontend.getData() + nWin + nMel);
    return true;
}

//==============================================================================
bool loadAudio (const juce::File& file, juce::AudioBuffer<float>& out, juce::String& error)
{
    juce::AudioFormatManager formats;
    formats.registerBasicFormats();
    std::unique_ptr<juce::AudioFormatReader> reader (formats.createReaderFor (file));
    if (reader == nullptr)
    {
        error = juce::String::fromUTF8 ("No se puede leer el audio (formato no reconocido): ") + file.getFileName();
        return false;
    }
    const int channels = (int) juce::jlimit (1u, 2u, reader->numChannels);
    const auto length = reader->lengthInSamples;
    if (length <= 0 || length > (juce::int64) reader->sampleRate * 60 * 60)
    {
        error = juce::String::fromUTF8 ("El audio está vacío o dura más de una hora");
        return false;
    }
    juce::AudioBuffer<float> in (channels, (int) length);
    reader->read (&in, 0, (int) length, 0, true, channels > 1);
    const double rate = reader->sampleRate;
    if (std::abs (rate - 44100.0) < 0.5)
    {
        out = std::move (in);
        return true;
    }
    // A 44,1 kHz (sinc con ventana: lo que importa al modelo está por debajo de 8 kHz)
    const double ratio = rate / 44100.0;
    const int outLen = (int) std::floor ((double) length / ratio);
    out.setSize (channels, outLen);
    for (int ch = 0; ch < channels; ++ch)
    {
        std::vector<float> src ((size_t) length + 256, 0.0f);
        std::copy (in.getReadPointer (ch), in.getReadPointer (ch) + length, src.begin());
        juce::WindowedSincInterpolator interp;
        interp.process (ratio, src.data(), out.getWritePointer (ch), outLen);
    }
    return true;
}

//==============================================================================
void Engine::features (const std::vector<std::vector<float>>& seg, std::vector<float>& out) const
{
    const int hop = info.hopSize, win = info.windowSize, nBins = win / 2 + 1;
    const int n = (int) seg[0].size();
    const int nFrame = (n + hop - 1) / hop + 1;
    const int lPad = win / 2;
    const int nCh = (int) seg.size();
    // Las muestras, ya con el relleno (como makeFrame de Transkun)
    auto sample = [&] (int ch, int pos) -> float
    {
        const int i = pos - lPad;
        return i >= 0 && i < n ? seg[(size_t) ch][(size_t) i] : 0.0f;
    };
    // Normalización de ganancia: media y desviación de todos los cuadros (que se solapan), como Transkun
    double sum = 0.0;
    const double count = (double) nCh * nFrame * win;
    for (int ch = 0; ch < nCh; ++ch)
        for (int t = 0; t < nFrame; ++t)
            for (int k = 0; k < win; ++k)
                sum += sample (ch, t * hop + k);
    const double mean = sum / count;
    double sq = 0.0;
    for (int ch = 0; ch < nCh; ++ch)
        for (int t = 0; t < nFrame; ++t)
            for (int k = 0; k < win; ++k)
            {
                const double d = sample (ch, t * hop + k) - mean;
                sq += d * d;
            }
    const float fmean = (float) mean;
    const float scale = (float) (1.0 / (std::sqrt (sq / (count - 1.0)) + 1e-8));

    // Banco mel: en cada banda solo unas pocas frecuencias pesan
    std::vector<int> lo ((size_t) info.nMels, nBins), hi ((size_t) info.nMels, 0);
    for (int b = 0; b < nBins; ++b)
        for (int m = 0; m < info.nMels; ++m)
            if (info.freq2mels[(size_t) (b * info.nMels + m)] != 0.0f)
            {
                lo[(size_t) m] = std::min (lo[(size_t) m], b);
                hi[(size_t) m] = std::max (hi[(size_t) m], b + 1);
            }

    juce::dsp::FFT fft (juce::roundToInt (std::log2 ((double) win)));
    std::vector<float> frame ((size_t) win), buf ((size_t) win * 2), power ((size_t) (info.nChannels * nBins));
    out.assign ((size_t) nFrame * (size_t) info.nMels * (size_t) info.nChannels, 0.0f);
    const float norm = 1.0f / (float) win; // "ortho": |X|² / N
    const double logEps = info.logEps, logOfEps = std::log (logEps);
    for (int t = 0; t < nFrame; ++t)
    {
        std::fill (power.begin(), power.end(), 0.0f);
        for (int ch = 0; ch < nCh; ++ch)
        {
            for (int k = 0; k < win; ++k)
                frame[(size_t) k] = (sample (ch, t * hop + k) - fmean) * scale;
            for (int w = 0; w < info.nChannels; ++w)
            {
                const float* wv = info.windows.data() + (size_t) (w * win);
                for (int k = 0; k < win; ++k)
                    buf[(size_t) k] = frame[(size_t) k] * wv[k];
                std::fill (buf.begin() + win, buf.end(), 0.0f);
                fft.performRealOnlyForwardTransform (buf.data(), true);
                float* p = power.data() + (size_t) (w * nBins);
                for (int b = 0; b < nBins; ++b)
                {
                    const float re = buf[(size_t) (2 * b)], im = buf[(size_t) (2 * b + 1)];
                    p[b] += (re * re + im * im) * norm / (float) nCh;
                }
            }
        }
        for (int w = 0; w < info.nChannels; ++w)
        {
            const float* p = power.data() + (size_t) (w * nBins);
            for (int m = 0; m < info.nMels; ++m)
            {
                float acc = 0.0f;
                for (int b = lo[(size_t) m]; b < hi[(size_t) m]; ++b)
                    acc += p[b] * info.freq2mels[(size_t) (b * info.nMels + m)];
                const double v = (std::log ((double) acc + logEps) - logOfEps) / (-logOfEps);
                out[((size_t) t * (size_t) info.nMels + (size_t) m) * (size_t) info.nChannels + (size_t) w] = (float) v;
            }
        }
    }
}

//==============================================================================
void Engine::viterbiBackward (const float* S, int T, int start, std::vector<std::pair<int, int>>& out)
{
    // S[e*T + b] (e > b): puntuación del intervalo b..e; S[t*T + t]: la de un solo cuadro
    std::vector<float> q ((size_t) T, 0.0f);
    std::vector<int> ptr ((size_t) T, -1);
    auto diag = [&] (int t) { return S[(size_t) t * (size_t) T + (size_t) t]; };
    q[(size_t) (T - 1)] = diag (T - 1) > 0 ? diag (T - 1) : 0.0f;
    for (int b = T - 2; b >= 0; --b)
    {
        // Primero "saltar" (puntuación del ruido = 0); en caso de empate gana el primero, como torch.max
        float best = q[(size_t) (b + 1)];
        int sel = -1;
        for (int e = b + 1; e < T; ++e)
        {
            const float c = q[(size_t) e] + S[(size_t) e * (size_t) T + (size_t) b];
            if (c > best)
            {
                best = c;
                sel = e;
            }
        }
        ptr[(size_t) b] = sel;
        q[(size_t) b] = best + (diag (b) > 0 ? diag (b) : 0.0f);
    }
    out.clear();
    int j = start;
    while (j < T - 1)
    {
        if (diag (j) > 0)
            out.emplace_back (j, j);
        if (ptr[(size_t) j] < 0)
            ++j;
        else
        {
            out.emplace_back (j, ptr[(size_t) j]);
            j = ptr[(size_t) j];
        }
    }
    if (diag (T - 1) > 0)
        out.emplace_back (T - 1, T - 1);
}

namespace
{
/** Media de la Bernoulli continua con estos logits (como torch.distributions.ContinuousBernoulli). */
double continuousBernoulliMean (float logit)
{
    double p = 1.0 / (1.0 + std::exp (-(double) logit));
    const double eps = 1.1920928955078125e-07;
    p = juce::jlimit (eps, 1.0 - eps, p);
    const bool unstable = p >= 0.499 && p <= 0.501;
    if (unstable)
    {
        const double x = p - 0.5;
        return 0.5 + (1.0 / 3.0 + 16.0 / 45.0 * x * x) * x;
    }
    return p / (2.0 * p - 1.0) + 1.0 / (std::log1p (-p) - std::log (p));
}
} // namespace

bool Engine::segment (const std::vector<std::vector<float>>& seg, std::vector<int>& startPos, int lastFrameIdx,
                      std::vector<Event>& events, std::vector<int>& lastP, juce::String& error)
{
    std::vector<float> feats;
    features (seg, feats);
    const int T = (int) (feats.size() / (size_t) (info.nMels * info.nChannels));
    const int D = info.ctxSize, nSym = info.nSymbols;
    std::vector<std::vector<float>> outs;
    if (! backend.run (0, feats.data(), { 1, T, info.nMels, info.nChannels }, outs, error))
        return false;
    if (outs.empty() || outs[0].size() != (size_t) nSym * (size_t) T * (size_t) D)
    {
        error = "El modelo devolvió un tamaño inesperado";
        return false;
    }
    const std::vector<float> ctx = std::move (outs[0]);

    std::vector<std::vector<std::pair<int, int>>> paths ((size_t) nSym);
    for (int c0 = 0; c0 < nSym; c0 += info.pairsChunk)
    {
        const int n = std::min (info.pairsChunk, nSym - c0);
        if (! backend.run (1, ctx.data() + (size_t) c0 * (size_t) T * (size_t) D, { n, T, D }, outs, error))
            return false;
        if (outs.empty() || outs[0].size() != (size_t) n * (size_t) T * (size_t) T)
        {
            error = "El modelo devolvió un tamaño inesperado";
            return false;
        }
        for (int s = 0; s < n; ++s)
            viterbiBackward (outs[0].data() + (size_t) s * (size_t) T * (size_t) T, T, startPos[(size_t) (c0 + s)],
                             paths[(size_t) (c0 + s)]);
    }

    size_t m = 0;
    for (auto& p : paths)
        m += p.size();
    events.clear();
    lastP.assign ((size_t) nSym, 0);
    if (m == 0)
        return true;

    std::vector<float> attr (m * (size_t) (3 * D));
    size_t r = 0;
    for (int p = 0; p < nSym; ++p)
        for (auto [a, b] : paths[(size_t) p])
        {
            const float* ca = ctx.data() + ((size_t) p * (size_t) T + (size_t) a) * (size_t) D;
            const float* cb = ctx.data() + ((size_t) p * (size_t) T + (size_t) b) * (size_t) D;
            float* row = attr.data() + r * (size_t) (3 * D);
            for (int d = 0; d < D; ++d)
            {
                row[d] = ca[d];
                row[D + d] = cb[d];
                row[2 * D + d] = ca[d] * cb[d];
            }
            ++r;
        }
    if (! backend.run (2, attr.data(), { (int64_t) m, 3 * D }, outs, error))
        return false;
    if (outs.size() < 2 || outs[0].size() != m * 128 || outs[1].size() != m * 4)
    {
        error = "El modelo devolvió un tamaño inesperado";
        return false;
    }
    const auto& vel = outs[0];
    const auto& of = outs[1];
    const double frameDur = info.hopSize / info.fs;
    size_t k = 0;
    for (int p = 0; p < nSym; ++p)
    {
        double lastEnd = 0.0;
        int curLastP = 0;
        for (auto [a, b] : paths[(size_t) p])
        {
            const float* vl = vel.data() + k * 128;
            const int velocity = (int) (std::max_element (vl, vl + 128) - vl);
            const float* o = of.data() + k * 4;
            const double offA = juce::jlimit (-0.5, 0.5, (continuousBernoulliMean (o[0]) - 0.5) / 0.99);
            const double offB = juce::jlimit (-0.5, 0.5, (continuousBernoulliMean (o[1]) - 0.5) / 0.99);
            Event e;
            e.start = (a + offA) * frameDur;
            e.end = (b + offB) * frameDur;
            e.hasOnset = a > 0 || o[2] > 0;
            e.hasOffset = b < lastFrameIdx || o[3] > 0;
            e.start = std::max (e.start, lastEnd);
            e.end = std::max (e.end, e.start + 1e-8);
            lastEnd = e.end;
            e.pitch = info.symbols[(size_t) p];
            e.velocity = velocity;
            events.push_back (e);
            if (e.hasOffset)
                curLastP = b;
            ++k;
        }
        lastP[(size_t) p] = curLastP;
    }
    std::stable_sort (events.begin(), events.end(), [] (const Event& x, const Event& y)
    {
        if (x.start != y.start) return x.start < y.start;
        if (x.end != y.end) return x.end < y.end;
        return x.pitch < y.pitch;
    });
    return true;
}

bool Engine::transcribe (const juce::AudioBuffer<float>& audio, std::vector<Note>& notes, juce::String& error,
                         std::function<bool (double)> progress)
{
    const double fs = info.fs;
    const int hop = info.hopSize;
    const double padBegin = info.segmentSeconds - info.stepSeconds;
    const int pad = (int) std::ceil (padBegin * fs);
    const int len = audio.getNumSamples();
    const int nCh = audio.getNumChannels();
    const int nSample = len + 2 * pad;
    const int stepSize = (int) std::ceil (info.stepSeconds * fs / hop) * hop;
    const int segSize = (int) std::ceil (info.segmentSeconds * fs);
    const int lastFrameIdx = juce::roundToInt ((double) segSize / hop);
    std::vector<int> startPos ((size_t) info.nSymbols, (int) std::floor (padBegin * fs / hop));

    std::map<int, std::vector<Event>> byType;
    std::vector<std::vector<float>> seg ((size_t) nCh, std::vector<float> ((size_t) segSize));
    std::vector<Event> ev;
    std::vector<int> lastP;
    const int nSegments = (nSample + stepSize - 1) / stepSize;
    int index = 0;
    for (int s0 = 0; s0 < nSample; s0 += stepSize, ++index)
    {
        if (progress && ! progress ((double) index / nSegments))
        {
            error = "Cancelado";
            return false;
        }
        for (int ch = 0; ch < nCh; ++ch)
        {
            auto& dst = seg[(size_t) ch];
            const float* src = audio.getReadPointer (ch);
            for (int k = 0; k < segSize; ++k)
            {
                const int i = s0 + k - pad; // posición en el audio sin relleno
                dst[(size_t) k] = (s0 + k < nSample && i >= 0 && i < len) ? src[i] : 0.0f;
            }
        }
        if (! segment (seg, startPos, lastFrameIdx, ev, lastP, error))
            return false;
        for (size_t p = 0; p < lastP.size(); ++p)
            startPos[p] = std::max (lastP[p] - stepSize / hop, 0);
        const double beginTime = s0 / fs - padBegin;
        for (auto& e : ev)
        {
            e.start = std::max (e.start + beginTime, 0.0);
            e.end = std::max (e.end + beginTime, e.start);
        }
        for (auto& e : ev)
        {
            auto& lst = byType[e.pitch];
            if (! lst.empty() && e.start < lst.back().end)
            {
                if (e.hasOnset)
                    lst.back() = e;
                else
                {
                    lst.back().hasOffset = e.hasOffset;
                    lst.back().end = std::max (e.end, lst.back().end);
                }
                continue;
            }
            if (e.hasOnset)
                lst.push_back (e);
        }
    }
    std::vector<Event> all;
    for (auto& [pitch, lst] : byType)
    {
        if (! lst.empty())
            lst.back().hasOffset = true;
        for (auto& e : lst)
            if (e.hasOffset)
                all.push_back (e);
    }
    // resolveOverlapping de Transkun
    auto order = [] (const Event& x, const Event& y)
    {
        if (x.start != y.start) return x.start < y.start;
        if (x.end != y.end) return x.end < y.end;
        return x.pitch < y.pitch;
    };
    std::stable_sort (all.begin(), all.end(), order);
    std::map<int, size_t> last;
    for (size_t i = 0; i < all.size(); ++i)
    {
        auto it = last.find (all[i].pitch);
        if (it != last.end() && all[it->second].end > all[i].start)
            all[it->second].end = all[i].start;
        last[all[i].pitch] = i;
    }
    std::stable_sort (all.begin(), all.end(), order);
    notes.clear();
    for (auto& e : all)
        if (e.start < e.end)
            notes.push_back ({ e.start, e.end, e.pitch, e.velocity });
    if (progress)
        progress (1.0);
    return true;
}
} // namespace ss::transkun
