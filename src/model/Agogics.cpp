// Agogics.cpp
#include "Agogics.h"
#include <algorithm>
#include <cmath>

namespace ss::agogics
{
namespace
{
double median (std::vector<double> v)
{
    if (v.empty()) return 0.0;
    std::nth_element (v.begin(), v.begin() + (long) v.size() / 2, v.end());
    return v[v.size() / 2];
}

struct Beat
{
    int tick = 0, measure = 0;
    double quarters = 0.0, seconds = 0.0; // lo que dura: en negras y en segundos
    double bpm() const { return seconds > 0.0 ? quarters * 60.0 / seconds : 0.0; }
};

// Segundos en cada tick, de una pasada (el mapa de tempo puede tener cientos de cambios)
struct Clock
{
    const Song& song;
    std::map<int, Song::TempoChange>::const_iterator it;
    double seconds = 0.0, bpm;
    int from = 0;
    explicit Clock (const Song& s) : song (s), it (s.tempoChanges.begin()), bpm (s.tempo) {}
    double at (int tick) // ticks crecientes
    {
        for (; it != song.tempoChanges.end() && it->first < tick; ++it)
        {
            seconds += (it->first - from) * 60.0 / (bpm * kPPQ);
            from = it->first;
            bpm = it->second.bpm;
        }
        return seconds + (tick - from) * 60.0 / (bpm * kPPQ);
    }
};
} // namespace

juce::int64 signature (const Song& song)
{
    juce::int64 h = (juce::int64) std::llround (song.tempo * 1000.0) * 1000003 + (juce::int64) song.tempoChanges.size();
    for (auto& [t, c] : song.tempoChanges)
        h = h * 31 + t * 7 + (juce::int64) std::llround (c.bpm * 100.0) + (c.written ? 1 : 0);
    h = h * 31 + song.endTick();
    // (y los símbolos leídos y guardados, y si se ven los extra)
    h = h * 31 + song.reading.show;
    for (auto& m : song.tempoMarks)
        h = h * 31 + m.id * 5 + m.tick + m.kind * 3 + m.length + (juce::int64) std::llround (m.bpm * 100.0 + m.amount * 1000.0)
              + (m.extra ? 7 : 0) + (m.showOnly ? 11 : 0);
    for (auto& [m, s] : song.meterChanges)
        h = h * 31 + m * 13 + s.num * 3 + s.den;
    return h * 31 + song.timeSigNum * 7 + song.timeSigDen;
}

std::vector<Mark> fromTempoMap (const Song& song)
{
    std::vector<Mark> out;
    bool hidden = false, written = false;
    for (auto& [t, c] : song.tempoChanges)
    {
        hidden = hidden || ! c.written;
        written = written || c.written;
    }
    if (! hidden)
        return out;

    // Los pulsos (los del compás: negras en 3/4, negras con puntillo en 6/8), con lo que dura cada uno
    const int end = song.endTick();
    const int nm = song.numMeasures();
    std::vector<Beat> beats;
    std::vector<double> measureBpm ((size_t) nm, song.tempo);
    std::vector<int> beatsPerMeasure ((size_t) nm, 1);
    Clock clock (song);
    for (int m = 0; m < nm; ++m)
    {
        const int ms = song.measureStart (m), me = juce::jmin (end, ms + song.measureLength (m));
        const int step = juce::jmax (1, song.timeSigAt (m).beat());
        double q = 0.0, s = 0.0;
        int count = 0;
        for (int t = ms; t < me; t += step)
        {
            const int t1 = juce::jmin (t + step, me);
            Beat b;
            b.tick = t;
            b.measure = m;
            b.quarters = (double) (t1 - t) / kPPQ;
            b.seconds = clock.at (t1) - clock.at (t);
            if (b.seconds <= 0.0) continue;
            beats.push_back (b);
            q += b.quarters;
            s += b.seconds;
            ++count;
        }
        if (s > 0.0) measureBpm[(size_t) m] = q * 60.0 / s;
        beatsPerMeasure[(size_t) m] = juce::jmax (1, count);
    }
    if (beats.size() < 4)
        return out;

    // Secciones: el tempo de cada compás, suavizado (mediana de 13 compases); una sección nueva cuando
    // se aparta más de un 15 % durante 8 compases seguidos (el rubato de cada frase no cuenta)
    std::vector<double> smooth ((size_t) nm);
    for (int m = 0; m < nm; ++m)
    {
        std::vector<double> w;
        for (int k = juce::jmax (0, m - 6); k <= juce::jmin (nm - 1, m + 6); ++k)
            w.push_back (std::log (measureBpm[(size_t) k]));
        smooth[(size_t) m] = median (w);
    }
    struct Section { int measure; double level; };
    std::vector<Section> sections;
    {
        std::vector<double> w;
        for (int k = 0; k < juce::jmin (nm, 8); ++k) w.push_back (smooth[(size_t) k]);
        sections.push_back ({ 0, median (w) });
    }
    const double apart = std::log (1.15);
    int run = 0;
    for (int m = 1; m < nm; ++m)
    {
        if (std::abs (smooth[(size_t) m] - sections.back().level) > apart)
        {
            if (++run >= 8)
            {
                std::vector<double> w (smooth.begin() + (m - 7), smooth.begin() + m + 1);
                sections.push_back ({ m - 7, median (w) });
                run = 0;
            }
        }
        else
            run = 0;
    }
    std::vector<double> level ((size_t) nm);
    for (size_t k = 0; k < sections.size(); ++k)
        for (int m = sections[k].measure; m < (k + 1 < sections.size() ? sections[k + 1].measure : nm); ++m)
            level[(size_t) m] = std::exp (sections[k].level);
    for (size_t k = 0; k < sections.size(); ++k)
        if (k > 0 || ! written) // el del principio ya se ve si hay tempos escritos
        {
            Mark mk;
            mk.tick = song.measureStart (sections[k].measure);
            mk.kind = Mark::Tempo;
            mk.bpm = std::exp (sections[k].level);
            out.push_back (mk);
        }
    auto sectionStartsAt = [&] (int measure)
    {
        for (auto& s : sections) if (s.measure == measure) return true;
        return false;
    };

    // Cada pulso frente al tempo de su sección: en bruto (para los calderones) y con la media de un compás
    // alrededor (para rit. y accel.: así no cuentan los pulsos que se alargan dentro del compás)
    const int n = (int) beats.size();
    std::vector<double> raw ((size_t) n), wide ((size_t) n);
    for (int b = 0; b < n; ++b)
    {
        const double ref = level[(size_t) beats[(size_t) b].measure];
        raw[(size_t) b] = beats[(size_t) b].bpm() / ref;
        const int half = juce::jlimit (1, 2, beatsPerMeasure[(size_t) beats[(size_t) b].measure] / 2);
        double q = 0.0, s = 0.0;
        for (int k = juce::jmax (0, b - half); k <= juce::jmin (n - 1, b + half); ++k)
        {
            q += beats[(size_t) k].quarters;
            s += beats[(size_t) k].seconds;
        }
        wide[(size_t) b] = (s > 0.0 ? q * 60.0 / s : ref) / ref;
    }

    // rit. / accel.: el tempo de alrededor (un compás) se aparta más de un 22 % del de la sección; «a tempo»
    // cuando vuelve (a menos de un 10 %) y se queda un compás entero. Lo que dura menos de un compás no se
    // escribe (es el rubato de la frase, no un rit.).
    enum State { Normal, Slow, Fast } state = Normal;
    int regionStart = -1, returnStart = -1;
    double extreme = 1.0;
    std::vector<Mark> regions; // rit./accel. y su a tempo, antes de filtrar
    int lastFermata = -10;
    auto close = [&] (int endBeat)
    {
        // La región [regionStart, endBeat): si dura un compás o más, rit./accel. al empezar y a tempo al acabar
        if (regionStart < 0) return;
        const int len = endBeat - regionStart;
        const int perMeasure = beatsPerMeasure[(size_t) beats[(size_t) regionStart].measure];
        if (len >= perMeasure)
        {
            Mark mk;
            mk.tick = beats[(size_t) regionStart].tick;
            if (len > 4 * perMeasure && endBeat < n)
            {
                // Más de cuatro compases así: no es un rit., es otro tempo («♩ ≈ N»; y al volver, «a tempo»).
                // Si en conjunto va al tempo de la sección (un rubato que no se asienta), nada.
                std::vector<double> w;
                for (int k = regionStart; k < endBeat; ++k) w.push_back (beats[(size_t) k].bpm());
                mk.kind = Mark::Tempo;
                mk.bpm = median (w);
                const double ref = level[(size_t) beats[(size_t) regionStart].measure];
                if (std::abs (std::log (mk.bpm / ref)) < std::log (1.1))
                {
                    regionStart = -1;
                    return;
                }
            }
            else
            {
                mk.kind = state == Slow ? Mark::Rit : Mark::Accel;
                if (state == Slow)
                    mk.text = extreme >= 0.7 ? "poco rit." : (extreme < 0.5 ? "molto rit." : "rit.");
                else
                    mk.text = extreme <= 1.35 ? "poco accel." : "accel.";
            }
            regions.push_back (mk);
            if (endBeat < n)
            {
                Mark at;
                at.tick = beats[(size_t) endBeat].tick;
                at.kind = Mark::ATempo;
                at.text = "a tempo";
                regions.push_back (at);
            }
        }
        regionStart = -1;
    };
    for (int b = 0; b < n; ++b)
    {
        const auto& beat = beats[(size_t) b];
        const int perMeasure = beatsPerMeasure[(size_t) beat.measure];
        const bool newSection = b > 0 && beats[(size_t) b - 1].measure != beat.measure && sectionStartsAt (beat.measure);
        if (newSection && state != Normal)
        {
            // La sección nueva ya lleva su «♩≈»: lo de antes se cierra sin «a tempo»
            close (n);
            state = Normal;
            returnStart = -1;
        }
        // Calderón: un pulso que dura más del doble que los de alrededor (y no al principio)
        if (beat.measure > 0)
        {
            std::vector<double> around;
            for (int k = juce::jmax (0, b - 3); k <= juce::jmin (n - 1, b + 3); ++k)
                if (k != b) around.push_back (raw[(size_t) k]);
            if (raw[(size_t) b] < 0.45 && raw[(size_t) b] < 0.6 * median (around) && b - lastFermata > perMeasure)
            {
                Mark mk;
                mk.tick = beat.tick;
                mk.kind = Mark::Fermata;
                out.push_back (mk);
                lastFermata = b;
            }
        }
        const double r = wide[(size_t) b];
        if (beat.measure < 2)
            continue; // al empezar no se frena ni se aprieta: se empieza (y se asienta el tempo)
        switch (state)
        {
            case Normal:
                if (r < 0.78 || r > 1.28)
                {
                    state = r < 1.0 ? Slow : Fast;
                    // Desde donde empezó a cambiar (hasta un compás atrás)
                    int st = b;
                    while (st > 0 && b - st < perMeasure && beats[(size_t) st - 1].measure > 0
                           && (state == Slow ? wide[(size_t) st - 1] < 0.95 && wide[(size_t) st - 1] >= wide[(size_t) st]
                                             : wide[(size_t) st - 1] > 1.05 && wide[(size_t) st - 1] <= wide[(size_t) st]))
                        --st;
                    regionStart = st;
                    returnStart = -1;
                    extreme = r;
                }
                break;
            case Slow:
            case Fast:
                extreme = state == Slow ? juce::jmin (extreme, r) : juce::jmax (extreme, r);
                if (r > 0.9 && r < 1.1)
                {
                    if (returnStart < 0) returnStart = b;
                    if (b - returnStart + 1 >= perMeasure)
                    {
                        close (returnStart);
                        state = Normal;
                        returnStart = -1;
                    }
                }
                else
                    returnStart = -1;
                break;
        }
    }
    if (state != Normal)
        close (n); // hasta el final (un rit. final no lleva «a tempo»)
    // Sin amontonar: un «a tempo» y el rit./accel. siguiente a menos de dos compases se quitan los dos
    // (el tempo no llegó a asentarse: se lee como un solo rit. largo)
    for (size_t k = 0; k + 1 < regions.size(); ++k)
        if (regions[k].kind == Mark::ATempo && regions[k + 1].kind != Mark::ATempo
            && song.measureAt (regions[k + 1].tick) - song.measureAt (regions[k].tick) < 2 && k > 0
            && regions[k - 1].kind == regions[k + 1].kind)
        {
            regions.erase (regions.begin() + (long) k, regions.begin() + (long) k + 2);
            --k;
        }
    out.insert (out.end(), regions.begin(), regions.end());
    std::stable_sort (out.begin(), out.end(), [] (const Mark& a, const Mark& b) { return a.tick < b.tick; });
    return out;
}
} // namespace ss::agogics
