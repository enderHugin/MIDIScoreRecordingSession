// DynamicsFromPlaying.cpp
#include "DynamicsFromPlaying.h"
#include <algorithm>
#include <cmath>

namespace ss
{
namespace dynamicsFromPlaying
{
namespace
{
    /** Un ataque: las notas que empiezan a la vez (un acorde cuenta como uno). */
    struct Onset
    {
        int tick = 0;
        std::vector<size_t> notes; // índices en track.notes
        int value = 0;             // la más fuerte del acorde (lo que se oye)
        bool accent = false;
    };

    /** Distancia entre dos fuerzas como se oye (en proporción, no en resta). */
    double ear (double a, double b) { return std::abs (std::log (juce::jmax (1.0, a) / juce::jmax (1.0, b))); }

    int nearestDynamic (double level)
    {
        int best = 0;
        for (int i = 1; i < kNumDynamics; ++i)
            if (ear (level, kDynamics[i].velocity) < ear (level, kDynamics[best].velocity))
                best = i;
        return best;
    }

    double median (std::vector<int> v)
    {
        if (v.empty())
            return 64.0;
        auto mid = v.begin() + (std::ptrdiff_t) (v.size() / 2);
        std::nth_element (v.begin(), mid, v.end());
        return *mid;
    }

    /** El nivel de alrededor de cada ataque: la mediana de un pulso antes y uno después (sin los acentuados). */
    std::vector<double> localLevels (const std::vector<Onset>& on, int window)
    {
        std::vector<double> level (on.size(), 64.0);
        size_t lo = 0, hi = 0;
        for (size_t i = 0; i < on.size(); ++i)
        {
            while (on[lo].tick < on[i].tick - window) ++lo;
            while (hi < on.size() && on[hi].tick <= on[i].tick + window) ++hi;
            std::vector<int> v;
            for (size_t k = lo; k < hi; ++k)
                if (! on[k].accent)
                    v.push_back (on[k].value);
            level[i] = v.empty() ? on[i].value : median (std::move (v));
        }
        return level;
    }

    /** Hasta dónde llega el matiz guardado de una nota: más de 127 si suena muy por encima de su dinámica
        (una nota fuerte en un pasaje pp). */
    constexpr int maxNuance = 999;

    /** La velocidad guardada que, con las marcas de la pista, suena exactamente 'target'. */
    int solve (const Track& t, Note n, int target, int reference, int nuance, int& error)
    {
        auto sounds = [&] (int v) { n.velocity = v; return t.playedVelocity (n, 1.0, reference, nuance); };
        // Primero donde dice la cuenta; si no cuadra, alrededor; y si no, todas
        const double level = t.dynamicLevelAt (n.start);
        double factor = 1.0;
        if ((n.articulation & art::Marcato) != 0) factor = 1.35;
        else if ((n.articulation & art::Accent) != 0) factor = 1.25;
        int guess = 64;
        if (level > 0.0 && nuance > 0)
            guess = juce::jlimit (1, maxNuance, (int) std::lround (reference * std::pow (target / (level * factor), 100.0 / nuance)));
        int best = guess, bestError = std::abs (sounds (guess) - target);
        for (int d = 1; d <= 4 && bestError > 0; ++d)
            for (int v : { guess - d, guess + d })
                if (v >= 1 && v <= maxNuance)
                    if (const int e = std::abs (sounds (v) - target); e < bestError) { best = v; bestError = e; }
        for (int v = 1; v <= maxNuance && bestError > 0; ++v)
            if (const int e = std::abs (sounds (v) - target); e < bestError) { best = v; bestError = e; }
        error = bestError;
        return best;
    }
}

std::vector<int> sounding (const Song& song, const Track& t)
{
    // (sin los acentos del compás: son aparte)
    const auto ctx = song.playContext (t);
    std::vector<int> v (t.notes.size());
    for (size_t i = 0; i < t.notes.size(); ++i)
        v[i] = juce::jlimit (1, 127, t.playedVelocity (t.notes[i], 1.0, ctx.typical, ctx.nuance));
    return v;
}

void keepSounding (const Song& song, Track& t, const std::vector<int>& target)
{
    const auto ctx = song.playContext (t);
    for (size_t i = 0; i < t.notes.size() && i < target.size(); ++i)
    {
        int error = 0;
        t.notes[i].velocity = solve (t, t.notes[i], target[i], ctx.typical, juce::jmax (1, ctx.nuance), error);
    }
}

bool hasOriginal (const Track& t)
{
    return std::any_of (t.notes.begin(), t.notes.end(), [] (const Note& n) { return n.played >= 0; });
}

void undo (Track& t)
{
    t.marks.erase (std::remove_if (t.marks.begin(), t.marks.end(), [] (const Mark& m)
                   { return m.type == Mark::Type::Dynamic || m.type == Mark::Type::Crescendo || m.type == Mark::Type::Decrescendo; }),
                   t.marks.end());
    for (auto& n : t.notes)
        if (n.played >= 0)
        {
            n.velocity = n.played;
            n.articulation &= ~(art::Accent | art::Marcato);
        }
    t.referenceVelocity = -1;
    t.metricAccents = -1;
}

Loss loss (const Song& song)
{
    Loss l;
    double sum = 0.0;
    for (auto& t : song.tracks)
    {
        if (! hasOriginal (t))
            continue;
        const auto now = sounding (song, t);
        for (size_t i = 0; i < t.notes.size(); ++i)
            if (t.notes[i].played >= 0)
            {
                const double pct = 100.0 * std::abs (now[i] - t.notes[i].played) / juce::jmax (1, t.notes[i].played);
                sum += pct;
                l.maxPercent = juce::jmax (l.maxPercent, pct);
                ++l.notes;
                if (now[i] != t.notes[i].played) ++l.changed;
            }
        for (auto& m : t.marks)
        {
            if (m.type == Mark::Type::Dynamic) ++l.dynamics;
            if (m.type == Mark::Type::Crescendo || m.type == Mark::Type::Decrescendo) ++l.hairpins;
        }
    }
    l.meanPercent = l.notes > 0 ? sum / l.notes : 0.0;
    return l;
}

Result apply (Song& song, Track& t, const PlayingRead& rd)
{
    Result r;
    if (t.notes.empty())
        return r;
    t.sortNotes();

    // El detalle: de pocas marcas (0) a todo lo que se note (100)
    const double d = juce::jlimit (0, 100, rd.detail) / 100.0;
    const int measure = juce::jmax (kPPQ, song.measureStart (1) - song.measureStart (0));
    const double resist = 0.4 + 0.3 * d;                               // cuánto más cerca debe estar la nueva para cambiar
    const int minLength = d >= 0.5 ? (int) (kPPQ * 2.0 * (1.0 - d))    // lo que debe durar un tramo para tener su marca
                                   : kPPQ + (int) ((2 * measure - kPPQ) * (1.0 - 2.0 * d));
    const int window = d >= 0.5 ? kPPQ : kPPQ + (int) ((measure - kPPQ) * (1.0 - 2.0 * d));
    const double accentRatio = 1.6 - 0.4 * d;
    const bool wantAccents = rd.detail >= 15 && ! rd.showOnly; // (un acento siempre suena: no puede «solo representar»)
    // Con todo el detalle y exacto: lo que no quepa en su marca se arregla con más marcas
    const bool exactFix = rd.detail >= 75 && rd.keep >= 100 && ! rd.showOnly;

    // Lo que suena ahora (lo que hay que conservar), antes de tocar nada
    std::vector<int> target (t.notes.size());
    {
        // El original, si lo hay (se puede volver a leer cuantas veces se quiera); si no, lo que suena
        const auto now = sounding (song, t);
        for (size_t i = 0; i < t.notes.size(); ++i)
            target[i] = t.notes[i].played >= 0 ? juce::jlimit (1, 127, t.notes[i].played) : now[i];
    }

    // Fuera las dinámicas y los reguladores de antes (el pedal y las ligaduras se quedan) y los acentos
    t.marks.erase (std::remove_if (t.marks.begin(), t.marks.end(), [] (const Mark& m)
                   { return m.type == Mark::Type::Dynamic || m.type == Mark::Type::Crescendo || m.type == Mark::Type::Decrescendo; }),
                   t.marks.end());
    for (auto& n : t.notes)
    {
        n.articulation &= ~(art::Accent | art::Marcato);
    }

    // Los ataques
    std::vector<Onset> on;
    for (size_t i = 0; i < t.notes.size(); ++i)
    {
        if (on.empty() || on.back().tick != t.notes[i].start)
            on.push_back ({ t.notes[i].start, {}, 0, false });
        on.back().notes.push_back (i);
        on.back().value = juce::jmax (on.back().value, target[i]);
    }

    // Acentos: claramente más fuertes que lo de alrededor (y el nivel, sin ellos)
    auto level = localLevels (on, window);
    for (size_t i = 0; i < on.size(); ++i)
        if (wantAccents && on[i].value >= level[i] * accentRatio && on[i].value - level[i] >= 10.0)
            on[i].accent = true;
    level = localLevels (on, window);

    // A dinámicas: la más cercana, con algo de resistencia a cambiar (que no baile entre dos) y un cambio
    // solo si dura al menos dos ataques
    std::vector<int> q (on.size());
    int current = nearestDynamic (level[0]);
    for (size_t i = 0; i < on.size(); ++i)
    {
        const int nearest = nearestDynamic (level[i]);
        if (nearest != current && ear (level[i], kDynamics[nearest].velocity) <= resist * ear (level[i], kDynamics[current].velocity))
        {
            const bool lasts = i + 1 < on.size() && nearestDynamic (level[i + 1]) == nearest;
            if (lasts || i + 1 == on.size())
                current = nearest;
        }
        q[i] = current;
    }

    // El cambio, donde empieza de verdad: la media de alrededor llega un poco tarde, así que si los ataques
    // de justo antes ya suenan más a la dinámica nueva que a la de antes, el cambio empieza en ellos
    for (size_t i = 1; i < on.size(); ++i)
        if (q[i] != q[i - 1])
            for (size_t k = i - 1, steps = 0; k > 0 && steps < 2 && q[k] == q[i - 1] && q[k - 1] == q[k]; --k, ++steps)
            {
                if (on[k].accent || ear (on[k].value, kDynamics[q[i]].velocity) >= ear (on[k].value, kDynamics[q[k]].velocity))
                    break;
                q[k] = q[i];
            }

    // Tramos de una misma dinámica
    struct Segment { int dynamic, start, end; };
    std::vector<Segment> seg;
    for (size_t i = 0; i < on.size(); ++i)
        if (seg.empty() || seg.back().dynamic != q[i])
        {
            if (! seg.empty()) seg.back().end = on[i].tick;
            seg.push_back ({ q[i], on[i].tick, on[i].tick });
        }
    seg.back().end = t.notes.back().start + t.notes.back().length;

    // Los tramos demasiado cortos para el detalle pedido se quedan con el vecino más parecido
    for (bool merged = true; merged && seg.size() > 1;)
    {
        merged = false;
        size_t shortest = seg.size();
        for (size_t i = 0; i < seg.size(); ++i)
            if (seg[i].end - seg[i].start < minLength
                && (shortest == seg.size() || seg[i].end - seg[i].start < seg[shortest].end - seg[shortest].start))
                shortest = i;
        if (shortest == seg.size())
            break;
        const size_t i = shortest;
        const bool toPrevious = i > 0 && (i + 1 == seg.size()
                                          || std::abs (seg[i - 1].dynamic - seg[i].dynamic) <= std::abs (seg[i + 1].dynamic - seg[i].dynamic));
        if (toPrevious) seg[i - 1].end = seg[i].end;
        else            seg[i + 1].start = seg[i].start;
        seg.erase (seg.begin() + (std::ptrdiff_t) i);
        for (size_t k = 1; k < seg.size();)
            if (seg[k].dynamic == seg[k - 1].dynamic) { seg[k - 1].end = seg[k].end; seg.erase (seg.begin() + (std::ptrdiff_t) k); }
            else ++k;
        merged = true;
    }

    auto addMark = [&] (Mark::Type type, int tick, int value)
    {
        Mark m;
        m.id = song.newId();
        m.type = type;
        m.tick = tick;
        m.value = value;
        t.marks.push_back (m);
    };
    auto measureLength = [&] (int tick)
    {
        const int m = song.measureAt (tick);
        return juce::jmax (kPPQ, song.measureStart (m + 1) - song.measureStart (m));
    };

    // Subidas o bajadas seguidas (los tramos de en medio, cortos: un compás como mucho) → regulador, con
    // la dinámica de salida y la de llegada; lo demás, una dinámica en cada cambio
    int written = -1;
    for (size_t i = 0; i < seg.size();)
    {
        size_t j = i + 1;
        if (j < seg.size())
        {
            const int dir = seg[j].dynamic > seg[i].dynamic ? 1 : -1;
            while (j + 1 < seg.size() && (seg[j + 1].dynamic - seg[j].dynamic) * dir > 0
                   && seg[j].end - seg[j].start <= juce::jmax (measureLength (seg[j].start), 2 * minLength))
                ++j;
        }
        if (written != seg[i].dynamic)
        {
            addMark (Mark::Type::Dynamic, seg[i].start, seg[i].dynamic);
            written = seg[i].dynamic;
            ++r.dynamics;
        }
        if (j < seg.size() && j >= i + 2)
        {
            const bool up = seg[j].dynamic > seg[i].dynamic;
            addMark (up ? Mark::Type::Crescendo : Mark::Type::Decrescendo, seg[i + 1].start, seg[j].start - seg[i + 1].start);
            addMark (Mark::Type::Dynamic, seg[j].start, seg[j].dynamic);
            written = seg[j].dynamic;
            ++r.hairpins;
            ++r.dynamics;
            i = j;
        }
        else
            ++i;
    }

    // Los acentos, en las notas que lo son (marcato si el golpe es mucho más fuerte)
    for (size_t i = 0; i < on.size(); ++i)
        if (on[i].accent)
            for (auto k : on[i].notes)
                if (target[k] >= level[i] * accentRatio)
                {
                    t.notes[k].articulation |= target[k] >= level[i] * 1.7 ? art::Marcato : art::Accent;
                    ++r.accents;
                }
    t.sortMarks();

    // Y la traducción: cada nota guarda su matiz (64 = justo a la marca), para que suene exactamente igual.
    // Si alguna no cabe (muy lejos de su marca), con acento o marcato (lo es: suena mucho más que su marca);
    // y si ni así, su ataque lleva su propia dinámica (la que deje exactas todas sus notas) y el siguiente,
    // la de antes.
    constexpr int reference = 64;
    t.referenceVelocity = reference;
    t.metricAccents = 0; // (lo tocado ya lleva sus acentos: los del compás lo cambiarían)
    const int nuance = juce::jmax (1, song.dynamicsNuance);
    auto solveOnset = [&] (size_t i)
    {
        int left = 0;
        for (auto k : on[i].notes)
        {
            const int had = t.notes[k].articulation;
            const int base = had & ~(art::Accent | art::Marcato);
            int bestVelocity = t.notes[k].velocity, bestArticulation = had, bestError = 1000;
            for (int extra : { had & (art::Accent | art::Marcato), 0, (int) art::Accent, (int) art::Marcato })
            {
                if (! exactFix && extra != 0 && extra != (had & (art::Accent | art::Marcato)))
                    continue; // (sin arreglos: con lo que ya tiene, o sin acento)
                Note n = t.notes[k];
                n.articulation = base | extra;
                int error = 0;
                const int v = solve (t, n, target[k], reference, nuance, error);
                if (error < bestError)
                {
                    bestError = error;
                    bestVelocity = v;
                    bestArticulation = n.articulation;
                }
                if (error == 0)
                    break;
            }
            if ((bestArticulation & (art::Accent | art::Marcato)) != 0 && (had & (art::Accent | art::Marcato)) == 0)
                ++r.accents;
            t.notes[k].velocity = bestVelocity;
            t.notes[k].articulation = bestArticulation;
            if (bestError > 0)
                ++left;
        }
        return left;
    };
    auto dynamicAt = [&] (int tick) -> Mark*
    {
        for (auto& m : t.marks)
            if (m.type == Mark::Type::Dynamic && m.tick == tick)
                return &m;
        return nullptr;
    };
    if (rd.showOnly)
        for (auto& m : t.marks)
            if (m.type == Mark::Type::Dynamic || m.type == Mark::Type::Crescendo || m.type == Mark::Type::Decrescendo)
                m.showOnly = true; // solo representan: suena el original, tal cual
    const int lastPass = exactFix ? 3 : 0;
    for (int pass = 0; pass <= lastPass; ++pass)
    {
        std::vector<size_t> misses;
        r.inexact = 0;
        for (size_t i = 0; i < on.size(); ++i)
            if (const int left = solveOnset (i); left > 0)
            {
                misses.push_back (i);
                r.inexact += left;
            }
        if (misses.empty() || pass == lastPass)
            break;
        for (auto i : misses)
        {
            const int before = nearestDynamic (t.dynamicLevelAt (on[i].tick));
            if (i + 1 < on.size() && dynamicAt (on[i + 1].tick) == nullptr)
            {
                addMark (Mark::Type::Dynamic, on[i + 1].tick, before);
                ++r.dynamics;
            }
            const uint32_t id = [&]
            {
                if (auto* m = dynamicAt (on[i].tick))
                    return m->id;
                addMark (Mark::Type::Dynamic, on[i].tick, before);
                ++r.dynamics;
                return t.marks.back().id;
            }();
            t.sortMarks();
            // La dinámica que deja exactas todas las notas del ataque, empezando por la más cercana
            const int own = nearestDynamic (on[i].value);
            std::vector<int> order;
            for (int d = 0; d < kNumDynamics; ++d)
                order.push_back (d);
            std::stable_sort (order.begin(), order.end(), [own] (int a, int b) { return std::abs (a - own) < std::abs (b - own); });
            int best = own, bestLeft = 1000;
            for (int d : order)
            {
                for (auto& m : t.marks) if (m.id == id) m.value = d;
                const int left = solveOnset (i);
                if (left < bestLeft) { bestLeft = left; best = d; }
                if (left == 0) break;
            }
            for (auto& m : t.marks) if (m.id == id) m.value = best;
        }
        t.sortMarks();
    }
    // Cuánto del original conserva cada nota: con menos de 100, su matiz se acerca al neutro (suena más
    // a lo que dicen los símbolos)
    if (rd.keep < 100 && ! rd.showOnly)
        for (auto& n : t.notes)
            if (t.dynamicLevelAt (n.start) >= 0.0)
                n.velocity = juce::jlimit (1, maxNuance, (int) std::lround (reference * std::pow ((double) n.velocity / reference, rd.keep / 100.0)));
    return r;
}
} // namespace dynamicsFromPlaying
} // namespace ss
