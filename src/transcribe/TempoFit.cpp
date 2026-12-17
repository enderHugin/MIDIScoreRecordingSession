// TempoFit.cpp
#include "TempoFit.h"
#include <algorithm>
#include <bitset>
#include <cmath>
#include <set>

namespace ss::tempofit
{
namespace
{
using Pitches = std::bitset<128>;
struct Event { double at; Pitches pitches; int count; };

double overlapCost (const Event& a, const Event& b)
{
    const int common = (int) (a.pitches & b.pitches).count();
    return 1.0 - (double) common / (double) std::max (1, std::max (a.count, b.count));
}

double median (std::vector<double> v)
{
    if (v.empty()) return 0.0;
    const auto mid = v.begin() + (std::ptrdiff_t) (v.size() / 2);
    std::nth_element (v.begin(), mid, v.end());
    return *mid;
}
} // namespace

bool fit (const Song& song, const std::vector<transkun::Note>& recording, Result& r, juce::String& error)
{
    r = {};
    // 1) La partitura, en el orden en que se toca (con las repeticiones desarrolladas): acordes por tick.
    //    Se guarda también el tick de la partitura (en una repetición, el mismo tick sale dos veces).
    std::map<int, Pitches> byScoreTick;
    for (auto& t : song.tracks)
    {
        if (t.channel == 10) continue; // la batería no dice nada de alturas
        for (auto& n : t.notes)
            if (n.pitch >= 0 && n.pitch < 128)
                byScoreTick[n.start].set ((size_t) n.pitch);
    }
    std::vector<Event> score;
    std::vector<int> scoreTick;
    for (auto& seg : song.playOrder())
        for (auto it = byScoreTick.lower_bound (seg.scoreStart); it != byScoreTick.end() && it->first < seg.scoreEnd; ++it)
        {
            score.push_back ({ (double) (seg.perfStart + it->first - seg.scoreStart), it->second, (int) it->second.count() });
            scoreTick.push_back (it->first);
        }
    // 2) La grabación: notas que empiezan casi a la vez (40 ms), un acorde; su momento, la mediana
    std::vector<transkun::Note> notes;
    for (auto& n : recording)
        if (n.pitch > 0 && n.pitch < 128) notes.push_back (n);
    std::sort (notes.begin(), notes.end(), [] (const auto& a, const auto& b) { return a.start < b.start; });
    std::vector<Event> rec;
    {
        std::vector<double> starts;
        Pitches p;
        double first = -1.0;
        auto flush = [&]
        {
            if (starts.empty()) return;
            rec.push_back ({ median (starts), p, (int) p.count() });
            starts.clear();
            p.reset();
        };
        for (auto& n : notes)
        {
            if (! starts.empty() && n.start - first >= 0.04)
                flush();
            if (starts.empty()) first = n.start;
            starts.push_back (n.start);
            p.set ((size_t) n.pitch);
        }
        flush();
    }
    r.scoreEvents = (int) score.size();
    r.recordingEvents = (int) rec.size();
    if (score.size() < 8 || rec.size() < 8)
    {
        error = juce::String::fromUTF8 ("Hay muy pocas notas para emparejar la grabación con la partitura.");
        return false;
    }

    // 3) Emparejar (DTW): seguir las dos a la vez; saltarse un acorde de una de las dos cuesta algo.
    //    En obras largas, solo una franja alrededor de la diagonal (si no, no cabe en memoria).
    const int n = (int) score.size(), m = (int) rec.size();
    constexpr float gap = 0.35f, inf = 1.0e30f;
    const bool banded = (juce::int64) n * m > 6'000'000;
    const int band = std::max (300, std::max (n, m) / 8);
    auto lo = [&] (int i) { return banded ? std::max (1, (int) ((juce::int64) i * m / n) - band) : 1; };
    auto hi = [&] (int i) { return banded ? std::min (m, (int) ((juce::int64) i * m / n) + band) : m; };
    // D, fila a fila; el camino, por la dirección de cada celda (0 diagonal, 1 arriba, 2 izquierda)
    std::vector<float> prev ((size_t) m + 1, inf), cur ((size_t) m + 1, inf);
    std::vector<std::vector<uint8_t>> dir ((size_t) n + 1);
    std::vector<int> dirFrom ((size_t) n + 1, 1);
    for (int j = 0; j <= m; ++j) prev[(size_t) j] = 0.0f; // la grabación puede empezar con lo que sea (aplausos, una nota suelta)
    for (int i = 1; i <= n; ++i)
    {
        const int a = lo (i), b = hi (i);
        std::fill (cur.begin(), cur.end(), inf);
        cur[0] = prev[0] + gap;
        dir[(size_t) i].assign ((size_t) (b - a + 1), 0);
        dirFrom[(size_t) i] = a;
        for (int j = a; j <= b; ++j)
        {
            const float c = (float) overlapCost (score[(size_t) i - 1], rec[(size_t) j - 1]);
            const float d = prev[(size_t) j - 1], u = prev[(size_t) j] + gap, l = cur[(size_t) j - 1] + gap;
            float best = d; uint8_t w = 0;
            if (u < best) { best = u; w = 1; }
            if (l < best) { best = l; w = 2; }
            cur[(size_t) j] = c + best;
            dir[(size_t) i][(size_t) (j - a)] = w;
        }
        std::swap (prev, cur);
    }
    // El final: donde mejor acaba la partitura (la grabación puede seguir: aplausos, silencio)
    int i = n, j = 1;
    for (int k = 1; k <= m; ++k)
        if (prev[(size_t) k] < prev[(size_t) j]) j = k;
    std::vector<std::pair<int, double>> pairs; // (índice en la partitura, segundos)
    while (i > 0 && j > 0)
    {
        const int a = dirFrom[(size_t) i];
        if (j < a || j - a >= (int) dir[(size_t) i].size()) break;
        const uint8_t w = dir[(size_t) i][(size_t) (j - a)];
        if (w == 0)
        {
            if (overlapCost (score[(size_t) i - 1], rec[(size_t) j - 1]) <= 0.34) // dos tercios de sus notas, al menos
                pairs.push_back ({ i - 1, rec[(size_t) j - 1].at });
            --i; --j;
        }
        else if (w == 1) --i;
        else --j;
    }
    std::reverse (pairs.begin(), pairs.end());

    // 4) Solo hacia delante (la subsecuencia creciente más larga) y sin tirones imposibles
    {
        std::vector<int> tails, prevIdx (pairs.size(), -1);
        for (int k = 0; k < (int) pairs.size(); ++k)
        {
            auto pos = std::lower_bound (tails.begin(), tails.end(), k, [&] (int x, int) { return pairs[(size_t) x].second < pairs[(size_t) k].second; });
            const auto p = (int) (pos - tails.begin());
            if (pos == tails.end()) tails.push_back (k); else *pos = k;
            prevIdx[(size_t) k] = p > 0 ? tails[(size_t) p - 1] : -1;
        }
        std::vector<std::pair<int, double>> kept;
        for (int k = tails.empty() ? -1 : tails.back(); k >= 0; k = prevIdx[(size_t) k])
            kept.push_back (pairs[(size_t) k]);
        std::reverse (kept.begin(), kept.end());
        pairs = std::move (kept);
    }
    // Ticks de la interpretación y segundos; una repetición: la primera vez (el mapa es de la partitura)
    std::vector<std::pair<double, double>> anchors; // (tick de la partitura, segundos)
    {
        std::set<int> seen;
        for (auto& [idx, sec] : pairs)
            if (seen.insert (scoreTick[(size_t) idx]).second)
                anchors.push_back ({ (double) scoreTick[(size_t) idx], sec });
        std::sort (anchors.begin(), anchors.end());
        // (tras quitar repeticiones, los segundos deben seguir creciendo)
        std::vector<std::pair<double, double>> mono;
        for (auto& a : anchors)
            if (mono.empty() || (a.second > mono.back().second && a.first > mono.back().first)) mono.push_back (a);
        anchors = std::move (mono);
    }
    for (int pass = 0; pass < 3 && anchors.size() > 4; ++pass)
    {
        std::vector<double> rate;
        for (size_t k = 0; k + 1 < anchors.size(); ++k)
            rate.push_back ((anchors[k + 1].first - anchors[k].first) / (anchors[k + 1].second - anchors[k].second));
        std::vector<bool> keep (anchors.size(), true);
        for (size_t k = 1; k + 1 < anchors.size(); ++k)
        {
            std::vector<double> w (rate.begin() + (std::ptrdiff_t) (k >= 6 ? k - 6 : 0), rate.begin() + (std::ptrdiff_t) std::min (rate.size(), k + 6));
            const double med = median (w), a = rate[k - 1], b = rate[k];
            // Una nota que se adelanta y la siguiente que se retrasa (o al revés): un emparejamiento malo
            if ((a > med * 1.8 && b < med / 1.8) || (a < med / 1.8 && b > med * 1.8)) keep[k] = false;
        }
        std::vector<std::pair<double, double>> kept;
        for (size_t k = 0; k < anchors.size(); ++k) if (keep[k]) kept.push_back (anchors[k]);
        anchors = std::move (kept);
    }
    r.anchors = (int) anchors.size();
    if (anchors.size() < 4 || anchors.size() * 4 < score.size())
    {
        error = juce::String::fromUTF8 ("La grabación y la partitura casi no coinciden (") + juce::String ((int) anchors.size())
              + juce::String::fromUTF8 (" de ") + juce::String ((int) score.size())
              + juce::String::fromUTF8 (" acordes): ¿es la misma obra, en la misma tonalidad?");
        return false;
    }

    // 5) El mapa: entre cada dos emparejados, el tempo que lleva de uno a otro a su hora
    auto bpmBetween = [] (const std::pair<double, double>& a, const std::pair<double, double>& b)
    {
        return juce::jlimit (10.0, 400.0, (b.first - a.first) / kPPQ * 60.0 / (b.second - a.second));
    };
    r.startBpm = bpmBetween (anchors[0], anchors[1]);
    for (size_t k = 1; k + 1 < anchors.size(); ++k)
        r.changes[(int) anchors[k].first] = bpmBetween (anchors[k], anchors[k + 1]);
    if (anchors[0].first > 0)
        r.changes[(int) anchors[0].first] = r.startBpm;
    r.seconds = anchors.back().second - anchors.front().second;
    r.firstTick = (int) anchors.front().first;
    r.firstSeconds = anchors.front().second;
    // Con un tempo fijo (el medio), cuánto se desviaría cada nota emparejada: lo que se gana
    {
        const double avg = (anchors.back().first - anchors.front().first) / kPPQ * 60.0 / juce::jmax (0.001, r.seconds);
        std::vector<double> err;
        for (auto& a : anchors)
            err.push_back (std::abs (anchors.front().second + (a.first - anchors.front().first) / kPPQ * 60.0 / avg - a.second));
        r.fixedError = median (err);
    }
    return true;
}

void apply (Song& song, const Result& r)
{
    song.tempo = r.startBpm;
    song.tempoChanges.clear();
    double last = song.tempo;
    for (auto& [tick, bpm] : r.changes)
    {
        if (tick <= 0) { song.tempo = bpm; last = bpm; continue; }
        if (std::abs (bpm - last) < 0.01) continue;
        song.tempoChanges[tick] = { bpm, false }; // de la interpretación: suena, no se escribe
        last = bpm;
    }
    song.playbackScale = 1.0; // como en la grabación
}
} // namespace ss::tempofit
