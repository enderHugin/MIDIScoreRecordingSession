// SoundFromRecording.cpp
#include "SoundFromRecording.h"
#include "RenderedPlayback.h"
#include <juce_dsp/juce_dsp.h>
#include <cmath>
#include <array>
#include <functional>

namespace ss::soundrec
{
namespace
{
constexpr double frameRate = 100.0; // la envolvente de ataques: 10 ms por paso

/** El mapa de tempo de la interpretación (con las repeticiones): (tick de la interpretación, segundos, negras/min). */
struct Breakpoint { double perfTick, seconds, bpm; };
std::vector<Breakpoint> timeline (const Song& song)
{
    std::vector<std::pair<double, double>> perfTempo; // (perf tick, bpm)
    const auto segments = song.playOrder();
    if (segments.empty())
    {
        perfTempo.push_back ({ 0.0, song.tempo });
        for (auto& [t, c] : song.tempoChanges) perfTempo.push_back ({ (double) t, c.bpm });
    }
    for (auto& seg : segments)
    {
        perfTempo.push_back ({ (double) seg.perfStart, song.tempoAt (seg.scoreStart) });
        for (auto it = song.tempoChanges.upper_bound (seg.scoreStart); it != song.tempoChanges.end() && it->first < seg.scoreEnd; ++it)
            perfTempo.push_back ({ (double) (seg.perfStart + it->first - seg.scoreStart), it->second.bpm });
    }
    std::stable_sort (perfTempo.begin(), perfTempo.end(), [] (const auto& a, const auto& b) { return a.first < b.first; });
    const double scale = juce::jmax (0.05, song.playbackScale);
    std::vector<Breakpoint> out;
    double sec = 0.0;
    for (size_t i = 0; i < perfTempo.size(); ++i)
    {
        if (! out.empty())
            sec += (perfTempo[i].first - out.back().perfTick) * 60.0 / (out.back().bpm * scale * kPPQ);
        out.push_back ({ perfTempo[i].first, sec, juce::jmax (1.0, perfTempo[i].second) });
    }
    return out;
}

double secondsAtPerf (const std::vector<Breakpoint>& tl, double perfTick, double scale)
{
    auto it = std::upper_bound (tl.begin(), tl.end(), perfTick, [] (double v, const Breakpoint& b) { return v < b.perfTick; });
    const auto& b = it == tl.begin() ? tl.front() : *std::prev (it);
    return b.seconds + (perfTick - b.perfTick) * 60.0 / (b.bpm * scale * kPPQ);
}

double perfTickAtSeconds (const std::vector<Breakpoint>& tl, double seconds, double scale)
{
    auto it = std::upper_bound (tl.begin(), tl.end(), seconds, [] (double v, const Breakpoint& b) { return v < b.seconds; });
    const auto& b = it == tl.begin() ? tl.front() : *std::prev (it);
    return b.perfTick + (seconds - b.seconds) * b.bpm * scale * kPPQ / 60.0;
}
} // namespace

double perfSecondsAt (const Song& song, int scoreTick)
{
    const auto tl = timeline (song);
    for (auto& seg : song.playOrder())
        if (scoreTick >= seg.scoreStart && scoreTick < seg.scoreEnd)
            return secondsAtPerf (tl, seg.perfStart + scoreTick - seg.scoreStart, juce::jmax (0.05, song.playbackScale));
    return secondsAtPerf (tl, scoreTick, juce::jmax (0.05, song.playbackScale));
}

bool findOffset (const Song& song, const juce::File& audio, double& offset, double& confidence, double& audioSeconds,
                 juce::String& error, const std::atomic<bool>* cancel)
{
    offset = 0.0; confidence = 0.0; audioSeconds = 0.0;
    juce::AudioFormatManager formats;
    formats.registerBasicFormats();
    std::unique_ptr<juce::AudioFormatReader> reader (formats.createReaderFor (audio));
    if (reader == nullptr || reader->lengthInSamples <= 0)
    {
        error = juce::String::fromUTF8 ("No se puede leer el audio: ") + audio.getFileName();
        return false;
    }
    const double rate = reader->sampleRate;
    audioSeconds = (double) reader->lengthInSamples / rate;
    // 1) Ataques en el audio: cuánto crece el espectro (en escala logarítmica) de un paso al siguiente
    constexpr int order = 11, size = 1 << order; // 2048
    const int hop = juce::jmax (1, juce::roundToInt (rate / frameRate));
    juce::dsp::FFT fft (order);
    std::vector<float> window ((size_t) size), frame ((size_t) size * 2), prevMag ((size_t) size / 2, 0.0f);
    for (int i = 0; i < size; ++i) window[(size_t) i] = 0.5f - 0.5f * std::cos (juce::MathConstants<float>::twoPi * (float) i / (float) size);
    std::vector<float> audioEnv;
    juce::AudioBuffer<float> chunk ((int) juce::jmin (2u, reader->numChannels), 1 << 16);
    std::vector<float> mono;
    juce::int64 pos = 0;
    size_t consumed = 0;
    while (pos < reader->lengthInSamples)
    {
        if (cancel != nullptr && cancel->load()) return false;
        const int n = (int) juce::jmin ((juce::int64) chunk.getNumSamples(), reader->lengthInSamples - pos);
        reader->read (&chunk, 0, n, pos, true, chunk.getNumChannels() > 1);
        pos += n;
        for (int i = 0; i < n; ++i)
        {
            float v = chunk.getSample (0, i);
            if (chunk.getNumChannels() > 1) v = 0.5f * (v + chunk.getSample (1, i));
            mono.push_back (v);
        }
        while (mono.size() - consumed >= (size_t) size)
        {
            std::fill (frame.begin(), frame.end(), 0.0f);
            for (int i = 0; i < size; ++i) frame[(size_t) i] = mono[consumed + (size_t) i] * window[(size_t) i];
            fft.performFrequencyOnlyForwardTransform (frame.data());
            float flux = 0.0f;
            for (int k = 2; k < size / 2; ++k)
            {
                const float m = std::log1p (100.0f * frame[(size_t) k]);
                flux += juce::jmax (0.0f, m - prevMag[(size_t) k]);
                prevMag[(size_t) k] = m;
            }
            audioEnv.push_back (flux);
            consumed += (size_t) hop;
        }
        if (consumed > (size_t) (1 << 20)) { mono.erase (mono.begin(), mono.begin() + (std::ptrdiff_t) consumed); consumed = 0; }
    }
    // (el paso k cubre el audio desde k*hop; su centro, media ventana después)
    const double frameShift = (size * 0.5) / rate;
    // 2) Notas que empiezan en la partitura, a su segundo (con el mapa de tempo y las repeticiones)
    const auto tl = timeline (song);
    const double scale = juce::jmax (0.05, song.playbackScale);
    std::map<int, int> onsets; // tick de la interpretación -> cuántas notas
    for (auto& seg : song.playOrder())
        for (auto& t : song.tracks)
            for (auto& note : t.notes)
                if (note.start >= seg.scoreStart && note.start < seg.scoreEnd)
                    ++onsets[seg.perfStart + note.start - seg.scoreStart];
    if (onsets.empty() || audioEnv.size() < 50)
    {
        error = juce::String::fromUTF8 ("La obra no tiene notas, o el audio es demasiado corto.");
        return false;
    }
    const double scoreSeconds = secondsAtPerf (tl, onsets.rbegin()->first, scale) + 1.0;
    std::vector<float> scoreEnv ((size_t) (scoreSeconds * frameRate) + 8, 0.0f);
    for (auto& [tick, count] : onsets)
    {
        const auto f = (size_t) std::lround (secondsAtPerf (tl, tick, scale) * frameRate);
        if (f < scoreEnv.size()) scoreEnv[f] += std::log2 (1.0f + (float) count);
    }
    // Un poco borrosas (±20 ms): los ataques del audio no caen justo en su paso
    auto smooth = [] (std::vector<float>& v)
    {
        std::vector<float> o (v.size(), 0.0f);
        for (size_t i = 0; i < v.size(); ++i)
            for (int d = -2; d <= 2; ++d)
                if ((int) i + d >= 0 && (size_t) ((int) i + d) < v.size())
                    o[i] += v[(size_t) ((int) i + d)] * (d == 0 ? 0.4f : std::abs (d) == 1 ? 0.2f : 0.1f);
        v = std::move (o);
    };
    // El audio: sin su nivel medio (los ataques sobre lo que suena), y comprimido (que unos pocos golpes no manden)
    {
        std::vector<float> e (audioEnv.size());
        for (size_t i = 0; i < audioEnv.size(); ++i)
        {
            const size_t a = i >= 50 ? i - 50 : 0, b = juce::jmin (audioEnv.size(), i + 50);
            float mean = 0.0f;
            for (size_t k = a; k < b; ++k) mean += audioEnv[k];
            mean /= (float) (b - a);
            e[i] = std::sqrt (juce::jmax (0.0f, audioEnv[i] - mean));
        }
        audioEnv = std::move (e);
    }
    smooth (scoreEnv);
    // 3) Dónde encajan mejor: de 10 s antes a 20 s después (pasos de 10 ms), y luego afinado
    auto score = [&] (int lag) // audio[k + lag] frente a partitura[k]
    {
        double s = 0.0;
        for (size_t k = 0; k < scoreEnv.size(); ++k)
        {
            const auto a = (juce::int64) k + lag;
            if (a >= 0 && a < (juce::int64) audioEnv.size()) s += scoreEnv[k] * audioEnv[(size_t) a];
        }
        return s;
    };
    int bestLag = 0;
    double best = -1.0, sum = 0.0, sum2 = 0.0;
    int count = 0;
    for (int lag = -(int) (10 * frameRate); lag <= (int) (20 * frameRate); ++lag)
    {
        if (cancel != nullptr && cancel->load()) return false;
        const double s = score (lag);
        sum += s; sum2 += s * s; ++count;
        if (s > best) { best = s; bestLag = lag; }
    }
    const double mean = sum / count, sd = std::sqrt (juce::jmax (1e-12, sum2 / count - mean * mean));
    confidence = juce::jlimit (0.0, 1.0, ((best - mean) / sd - 3.0) / 7.0); // 3 desviaciones: dudoso; 10: clarísimo
    offset = bestLag / frameRate + frameShift;
    return true;
}

namespace
{
std::shared_ptr<RenderedSound> buildWith (const Song& song, const juce::File& audio, std::function<double (double)> scoreSecondsAt,
                                          juce::String& error)
{
    juce::AudioFormatManager formats;
    formats.registerBasicFormats();
    std::unique_ptr<juce::AudioFormatReader> reader (formats.createReaderFor (audio));
    if (reader == nullptr || reader->lengthInSamples <= 0)
    {
        error = juce::String::fromUTF8 ("No se puede leer el audio: ") + audio.getFileName();
        return {};
    }
    auto r = std::make_shared<RenderedSound>();
    r->sampleRate = reader->sampleRate;
    r->block = 512;
    r->external = true;
    r->delay = 0; // los segundos se midieron sobre el audio tal como se lee aquí
    if (audio.hasFileExtension ("mp3"))
    {
        if (! audio.loadFileAsData (r->mp3))
        {
            error = juce::String::fromUTF8 ("No se pudo leer ") + audio.getFileName();
            return {};
        }
    }
    else
    {
        // Otro formato: a MP3 (para que quepa en la sesión)
        const auto n = reader->lengthInSamples;
        juce::AudioBuffer<float> all (2, (int) n);
        reader->read (&all, 0, (int) n, 0, true, true);
        if (reader->numChannels < 2) all.copyFrom (1, 0, all, 0, 0, (int) n);
        if (! rendered::encode (all.getReadPointer (0), all.getReadPointer (1), n, reader->sampleRate, r->mp3, error))
            return {};
    }
    // La posición de la partitura al principio de cada bloque
    const auto tl = timeline (song);
    const double scale = juce::jmax (0.05, song.playbackScale);
    const auto blocks = (size_t) ((reader->lengthInSamples + r->block - 1) / r->block);
    r->ticks.resize (blocks);
    for (size_t k = 0; k < blocks; ++k)
        r->ticks[k] = perfTickAtSeconds (tl, scoreSecondsAt ((double) k * r->block / r->sampleRate), scale);
    return r;
}
} // namespace

std::shared_ptr<RenderedSound> build (const Song& song, const juce::File& audio, double offset, juce::String& error)
{
    return buildWith (song, audio, [offset] (double a) { return a - offset; }, error);
}

std::shared_ptr<RenderedSound> build (const Song& song, const juce::File& audio, const std::vector<std::pair<double, double>>& map,
                                      juce::String& error)
{
    if (map.size() < 2)
        return build (song, audio, 0.0, error);
    // Del segundo del audio al de la partitura (entre puntos, en línea recta; fuera, a velocidad 1)
    return buildWith (song, audio, [&map] (double a)
    {
        if (a <= map.front().second) return map.front().first + (a - map.front().second);
        if (a >= map.back().second) return map.back().first + (a - map.back().second);
        auto it = std::upper_bound (map.begin(), map.end(), a, [] (double v, const auto& p) { return v < p.second; });
        const auto& q = *it; const auto& p = *std::prev (it);
        return p.first + (a - p.second) * (q.first - p.first) / juce::jmax (1e-6, q.second - p.second);
    }, error);
}

namespace
{
/** Los 12 sonidos (do, do#...) de cada décima de segundo del audio. */
bool audioChroma (const juce::File& audio, std::vector<std::array<float, 12>>& out, double& seconds, juce::String& error,
                  const std::atomic<bool>* cancel)
{
    juce::AudioFormatManager formats;
    formats.registerBasicFormats();
    std::unique_ptr<juce::AudioFormatReader> reader (formats.createReaderFor (audio));
    if (reader == nullptr || reader->lengthInSamples <= 0)
    {
        error = juce::String::fromUTF8 ("No se puede leer el audio: ") + audio.getFileName();
        return false;
    }
    const double rate = reader->sampleRate;
    seconds = (double) reader->lengthInSamples / rate;
    constexpr int order = 13, size = 1 << order; // 8192: resolución para los graves
    const int hop = juce::roundToInt (rate * 0.1);
    juce::dsp::FFT fft (order);
    std::vector<float> window ((size_t) size), frame ((size_t) size * 2);
    for (int i = 0; i < size; ++i) window[(size_t) i] = 0.5f - 0.5f * std::cos (juce::MathConstants<float>::twoPi * (float) i / (float) size);
    std::vector<int> binClass ((size_t) size / 2, -1);
    for (int k = 1; k < size / 2; ++k)
    {
        const double f = k * rate / size;
        if (f < 55.0 || f > 4200.0) continue;
        const double midi = 69.0 + 12.0 * std::log2 (f / 440.0);
        binClass[(size_t) k] = ((int) std::lround (midi) % 12 + 12) % 12;
    }
    const auto frames = (juce::int64) std::floor ((double) reader->lengthInSamples / hop);
    out.assign ((size_t) frames, {});
    juce::AudioBuffer<float> buf ((int) juce::jmin (2u, reader->numChannels), size);
    for (juce::int64 f = 0; f < frames; ++f)
    {
        if (cancel != nullptr && cancel->load()) return false;
        const juce::int64 start = f * hop + hop / 2 - size / 2; // centrado en su décima
        buf.clear();
        const juce::int64 from = juce::jmax ((juce::int64) 0, start);
        const int skip = (int) (from - start);
        const int n = (int) juce::jmin ((juce::int64) size - skip, reader->lengthInSamples - from);
        if (n > 0) reader->read (&buf, skip, n, from, true, buf.getNumChannels() > 1);
        std::fill (frame.begin(), frame.end(), 0.0f);
        for (int i = 0; i < size; ++i)
        {
            float v = buf.getSample (0, i);
            if (buf.getNumChannels() > 1) v = 0.5f * (v + buf.getSample (1, i));
            frame[(size_t) i] = v * window[(size_t) i];
        }
        fft.performFrequencyOnlyForwardTransform (frame.data());
        auto& c = out[(size_t) f];
        for (int k = 1; k < size / 2; ++k)
            if (binClass[(size_t) k] >= 0)
                c[(size_t) binClass[(size_t) k]] += std::log1p (frame[(size_t) k]);
    }
    return true;
}

void normalise (std::array<float, 12>& c)
{
    float sum = 0.0f;
    for (auto v : c) sum += v * v;
    const float k = sum > 1e-9f ? 1.0f / std::sqrt (sum) : 0.0f;
    for (auto& v : c) v *= k;
}
} // namespace

bool findWarp (const Song& song, const juce::File& audio, std::vector<std::pair<double, double>>& map, double& quality,
               double& audioSeconds, juce::String& error, const std::atomic<bool>* cancel)
{
    map.clear();
    quality = 0.0;
    std::vector<std::array<float, 12>> A;
    if (! audioChroma (audio, A, audioSeconds, error, cancel))
        return false;
    // La partitura, cada 0,1 s (con su mapa de tempo y repeticiones): las notas que suenan; las que
    // empiezan ahí, más (el ataque es lo que más se oye)
    const auto tl = timeline (song);
    const double scale = juce::jmax (0.05, song.playbackScale);
    double scoreSeconds = 0.0;
    struct Sounding { double from, to; int pc; float w; };
    std::vector<Sounding> sounding;
    for (auto& seg : song.playOrder())
        for (auto& t : song.tracks)
        {
            if (t.channel == 10) continue;
            for (auto& note : t.notes)
                if (note.start >= seg.scoreStart && note.start < seg.scoreEnd)
                {
                    const double p0 = seg.perfStart + note.start - seg.scoreStart;
                    const double a = secondsAtPerf (tl, p0, scale), b = secondsAtPerf (tl, p0 + juce::jmax (1, note.length), scale);
                    sounding.push_back ({ a, b, (note.pitch % 12 + 12) % 12, 0.3f + note.velocity / 127.0f });
                    scoreSeconds = juce::jmax (scoreSeconds, b);
                }
        }
    if (sounding.empty() || A.size() < 20)
    {
        error = juce::String::fromUTF8 ("La obra no tiene notas, o el audio es demasiado corto.");
        return false;
    }
    std::vector<std::array<float, 12>> S ((size_t) std::ceil (scoreSeconds * 10.0) + 1, std::array<float, 12> {});
    for (auto& n : sounding)
    {
        const int f0 = (int) std::floor (n.from * 10.0), f1 = juce::jmax (f0 + 1, (int) std::ceil (n.to * 10.0));
        for (int f = juce::jmax (0, f0); f < f1 && f < (int) S.size(); ++f)
            S[(size_t) f][(size_t) n.pc] += n.w * (f == f0 ? 2.0f : 1.0f / (1.0f + 0.15f * (float) (f - f0)));
    }
    for (auto& c : S) normalise (c);
    for (auto& c : A) normalise (c);

    // DTW en una franja (±40 s alrededor de la diagonal): pasos diagonal, solo partitura y solo audio
    const int n = (int) S.size(), m = (int) A.size();
    const int band = juce::jmax (400, std::abs (n - m) + 200);
    auto lo = [&] (int i) { return juce::jmax (1, (int) ((juce::int64) i * m / n) - band); };
    auto hi = [&] (int i) { return juce::jmin (m, (int) ((juce::int64) i * m / n) + band); };
    constexpr float inf = 1.0e30f;
    std::vector<float> prev ((size_t) m + 1, inf), cur ((size_t) m + 1, inf);
    std::vector<std::vector<uint8_t>> dir ((size_t) n + 1);
    std::vector<int> dirFrom ((size_t) n + 1, 1);
    // Antes de la partitura, el audio puede llevar lo que sea (silencio, ruido): empezar donde sea, al principio
    for (int j = 0; j <= m; ++j) prev[(size_t) j] = j <= 100 ? 0.0f : inf;
    for (int i = 1; i <= n; ++i)
    {
        if (cancel != nullptr && cancel->load()) return false;
        const int a = lo (i), b = hi (i);
        std::fill (cur.begin(), cur.end(), inf);
        dir[(size_t) i].assign ((size_t) (b - a + 1), 0);
        dirFrom[(size_t) i] = a;
        for (int j = a; j <= b; ++j)
        {
            const auto& x = S[(size_t) i - 1]; const auto& y = A[(size_t) j - 1];
            float dot = 0.0f;
            for (int k = 0; k < 12; ++k) dot += x[(size_t) k] * y[(size_t) k];
            const float c = 1.0f - dot;
            const float d = prev[(size_t) j - 1], u = prev[(size_t) j] + 0.5f * c, l = cur[(size_t) j - 1] + 0.5f * c;
            float best = d + c; uint8_t w = 0;
            if (u + c < best) { best = u + c; w = 1; }
            if (l + c < best) { best = l + c; w = 2; }
            cur[(size_t) j] = best;
            dir[(size_t) i][(size_t) (j - a)] = w;
        }
        std::swap (prev, cur);
    }
    // El final: la partitura acaba; el audio puede seguir (la reverberación, aplausos)
    int i = n, j = 1;
    for (int k = 1; k <= m; ++k)
        if (prev[(size_t) k] < prev[(size_t) j]) j = k;
    std::vector<std::pair<int, int>> path;
    while (i > 0 && j > 0)
    {
        path.push_back ({ i - 1, j - 1 });
        const int a = dirFrom[(size_t) i];
        if (j < a || j - a >= (int) dir[(size_t) i].size()) break;
        const uint8_t w = dir[(size_t) i][(size_t) (j - a)];
        if (w == 0) { --i; --j; } else if (w == 1) --i; else --j;
    }
    std::reverse (path.begin(), path.end());
    // Cada décima de la partitura: la media de las del audio con que va; luego, suavizado (±1 s) y creciente
    std::vector<double> audioAt ((size_t) n, -1.0);
    {
        std::vector<double> sum ((size_t) n, 0.0); std::vector<int> cnt ((size_t) n, 0);
        double match = 0.0;
        for (auto& [si, aj] : path)
        {
            sum[(size_t) si] += aj; ++cnt[(size_t) si];
            float dot = 0.0f;
            for (int k = 0; k < 12; ++k) dot += S[(size_t) si][(size_t) k] * A[(size_t) aj][(size_t) k];
            match += dot;
        }
        quality = path.empty() ? 0.0 : juce::jlimit (0.0, 1.0, (match / (double) path.size() - 0.5) / 0.4);
        for (int k = 0; k < n; ++k) if (cnt[(size_t) k] > 0) audioAt[(size_t) k] = sum[(size_t) k] / cnt[(size_t) k];
    }
    std::vector<double> smoothed ((size_t) n, -1.0);
    for (int k = 0; k < n; ++k)
    {
        double s = 0.0; int c = 0;
        for (int d = -10; d <= 10; ++d)
            if (k + d >= 0 && k + d < n && audioAt[(size_t) (k + d)] >= 0.0) { s += audioAt[(size_t) (k + d)] - d; ++c; } // (cada décima de partitura, una más de audio)
        if (c > 0) smoothed[(size_t) k] = s / c;
    }
    double last = -1e9;
    for (int k = 0; k < n; ++k)
    {
        if (smoothed[(size_t) k] < 0.0) continue;
        const double sSec = k / 10.0 + 0.05, aSec = smoothed[(size_t) k] / 10.0 + 0.05;
        if (aSec <= last) continue;
        map.push_back ({ sSec, aSec });
        last = aSec;
    }
    if (map.size() < 2)
    {
        error = juce::String::fromUTF8 ("No se pudo seguir la grabación con la partitura.");
        return false;
    }
    return true;
}
} // namespace ss::soundrec
