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
    bool isDynamicKind (const Mark& m)
    {
        return m.type == Mark::Type::Dynamic || m.type == Mark::Type::Crescendo || m.type == Mark::Type::Decrescendo;
    }

    /** Un ataque: las notas que empiezan a la vez (un acorde, o las dos manos, cuentan como uno). */
    struct Onset
    {
        int tick = 0;
        std::vector<std::pair<int, size_t>> notes; // (pista del grupo, índice en sus notas)
        int value = 0;                             // la más fuerte (lo que se oye)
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

    /** El nivel de alrededor de cada ataque: la mediana de una ventana antes y después (sin los acentuados). */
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

    /** El matiz guardado de una nota en una pista leída: 1024 = justo a su dinámica. Con tanta resolución,
        casi cualquier valor original sale exacto (con 64 no: cerca de fff los pasos son de más de una unidad). */
    constexpr int reference = 1024;
    constexpr int maxNuance = 60000; // (una nota a 127 en un pasaje ppp: unas 40 veces la neutra)

    /** La velocidad guardada que, con las marcas que mandan (las de 'dynamics', o las suyas), suena 'target'. */
    int solve (const Track& t, const Track* dynamics, Note n, int target, int typical, int nuance, int& error)
    {
        auto sounds = [&] (int v) { n.velocity = v; return juce::jlimit (1, 127, t.playedVelocity (n, 1.0, typical, nuance, dynamics)); };
        const double level = (dynamics != nullptr ? dynamics : &t)->dynamicLevelAt (n.start);
        const int top = level >= 0.0 ? maxNuance : 127;
        // Lo que suena crece con lo guardado: se busca por mitades el primero que llega, y se mira alrededor
        int lo = 1, hi = top;
        while (lo < hi)
        {
            const int mid = lo + (hi - lo) / 2;
            if (sounds (mid) >= target) hi = mid; else lo = mid + 1;
        }
        int best = lo, bestError = std::abs (sounds (lo) - target);
        for (int v : { lo - 1, lo + 1 })
            if (v >= 1 && v <= top)
                if (const int e = std::abs (sounds (v) - target); e < bestError) { best = v; bestError = e; }
        error = bestError;
        return best;
    }

    /** Las dinámicas y los reguladores que se leen con ese detalle (de 0, solo lo que se mantiene, a 1, todo
        lo que se nota). Los acentos (on[i].accent) ya están puestos. */
    std::vector<Mark> generate (const Song& song, const std::vector<Onset>& on, int endTick, double d)
    {
        std::vector<Mark> marks;
        const int measure = juce::jmax (kPPQ, song.measureStart (1) - song.measureStart (0));
        const double resist = 0.4 + 0.3 * d;                             // cuánto más cerca debe estar la nueva para cambiar
        const int minLength = d >= 0.5 ? (int) (kPPQ * 2.0 * (1.0 - d))  // lo que debe durar un tramo para tener su marca
                                       : kPPQ + (int) ((4 * measure - kPPQ) * (1.0 - 2.0 * d));
        const int window = d >= 0.5 ? kPPQ : kPPQ + (int) ((2 * measure - kPPQ) * (1.0 - 2.0 * d));
        const auto level = localLevels (on, window);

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
        // El cambio, donde empieza de verdad: la media de alrededor llega un poco tarde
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
        seg.back().end = endTick;
        auto joinEquals = [&]
        {
            for (size_t k = 1; k < seg.size();)
                if (seg[k].dynamic == seg[k - 1].dynamic) { seg[k - 1].end = seg[k].end; seg.erase (seg.begin() + (std::ptrdiff_t) k); }
                else ++k;
        };
        // Ir y volver no es un cambio de dinámica (el bajo y los acordes de un vals, un compás más flojo):
        // el tramo corto entre dos iguales se queda con ellos
        const int backAndForth = juce::jmax (2 * measure, minLength);
        for (bool again = true; again;)
        {
            again = false;
            for (size_t i = 1; i + 1 < seg.size(); ++i)
                if (seg[i - 1].dynamic == seg[i + 1].dynamic && seg[i].end - seg[i].start < backAndForth
                    && std::abs (seg[i].dynamic - seg[i - 1].dynamic) <= 1)
                {
                    seg[i].dynamic = seg[i - 1].dynamic;
                    joinEquals();
                    again = true;
                    break;
                }
        }
        // Los tramos demasiado cortos para el detalle pedido se quedan con el vecino más parecido
        while (seg.size() > 1)
        {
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
            joinEquals();
        }

        auto add = [&] (Mark::Type type, int tick, int value)
        {
            Mark m;
            m.type = type;
            m.tick = tick;
            m.value = value;
            marks.push_back (m);
        };
        // Subidas o bajadas seguidas (los tramos de en medio, cortos) → regulador, con la dinámica de salida
        // y la de llegada; lo demás, una dinámica en cada cambio
        int written = -1;
        for (size_t i = 0; i < seg.size();)
        {
            size_t j = i + 1;
            if (j < seg.size())
            {
                const int dir = seg[j].dynamic > seg[i].dynamic ? 1 : -1;
                while (j + 1 < seg.size() && (seg[j + 1].dynamic - seg[j].dynamic) * dir > 0
                       && seg[j].end - seg[j].start <= juce::jmax (measure, 2 * minLength))
                    ++j;
            }
            if (written != seg[i].dynamic)
            {
                add (Mark::Type::Dynamic, seg[i].start, seg[i].dynamic);
                written = seg[i].dynamic;
            }
            if (j < seg.size() && j >= i + 2)
            {
                const bool up = seg[j].dynamic > seg[i].dynamic;
                add (up ? Mark::Type::Crescendo : Mark::Type::Decrescendo, seg[i + 1].start, seg[j].start - seg[i + 1].start);
                add (Mark::Type::Dynamic, seg[j].start, seg[j].dynamic);
                written = seg[j].dynamic;
                i = j;
            }
            else
                ++i;
        }
        return marks;
    }

    /** Pedales: cuando el patrón ya se ha visto dos veces seguidas (la misma duración, cada tanto lo mismo),
        los siguientes son extra (una partitura pondría «simile»); en cuanto cambia, vuelven a ser normales. */
    void classifyPedals (Track& t)
    {
        std::vector<size_t> downs;
        for (size_t i = 0; i < t.marks.size(); ++i)
            if (t.marks[i].type == Mark::Type::PedalDown)
                downs.push_back (i);
        for (auto& m : t.marks)
            if (m.type == Mark::Type::PedalDown || m.type == Mark::Type::PedalUp)
                m.extra = false;
        auto upOf = [&] (size_t down) -> size_t
        {
            for (size_t i = down + 1; i < t.marks.size(); ++i)
            {
                if (t.marks[i].type == Mark::Type::PedalUp) return i;
                if (t.marks[i].type == Mark::Type::PedalDown) break;
            }
            return t.marks.size();
        };
        auto alike = [] (int a, int b) { return a > 0 && b > 0 && std::abs (a - b) <= 0.3 * juce::jmax (a, b); };
        int run = 0, lastLength = 0, lastPeriod = 0;
        for (size_t k = 0; k < downs.size(); ++k)
        {
            const size_t up = upOf (downs[k]);
            const int length = up < t.marks.size() ? t.marks[up].tick - t.marks[downs[k]].tick : 0;
            const int period = k > 0 ? t.marks[downs[k]].tick - t.marks[downs[k - 1]].tick : 0;
            const bool same = k > 0 && alike (length, lastLength) && (run == 0 || alike (period, lastPeriod));
            run = same ? run + 1 : 0;
            if (run >= 2)
            {
                t.marks[downs[k]].extra = true;
                if (up < t.marks.size()) t.marks[up].extra = true;
            }
            lastLength = length;
            lastPeriod = period;
        }
    }

    bool isPiano (const Track& t) { return t.program >= 0 && t.program <= 7; }

    void applyGroup (Song& song, std::vector<Track*> group, const PlayingRead& rd)
    {
        group.erase (std::remove_if (group.begin(), group.end(), [] (Track* t) { return t->notes.empty(); }), group.end());
        if (group.empty())
            return;
        Track& lead = *group[0]; // sus dinámicas mandan en todo el grupo
        if (lead.id == 0)
            lead.id = song.newId();

        // Lo que hay que conservar: el original, si lo hay (se puede volver a leer cuantas veces se quiera)
        std::vector<std::vector<int>> target (group.size());
        for (size_t g = 0; g < group.size(); ++g)
        {
            auto& t = *group[g];
            t.sortNotes();
            const auto now = sounding (song, t);
            target[g].resize (t.notes.size());
            for (size_t i = 0; i < t.notes.size(); ++i)
                target[g][i] = t.notes[i].played >= 0 ? juce::jlimit (1, 127, t.notes[i].played) : now[i];
        }
        // Fuera las dinámicas y los reguladores de antes (el pedal y las ligaduras se quedan) y los acentos
        int endTick = 0;
        for (size_t g = 0; g < group.size(); ++g)
        {
            auto& t = *group[g];
            t.marks.erase (std::remove_if (t.marks.begin(), t.marks.end(), isDynamicKind), t.marks.end());
            for (auto& n : t.notes)
                n.articulation &= ~(art::Accent | art::Marcato);
            t.dynamicsOf = g == 0 ? 0 : lead.id;
            t.referenceVelocity = reference;
            t.metricAccents = 0; // (lo tocado ya lleva sus acentos: los del compás lo cambiarían)
            endTick = juce::jmax (endTick, t.notes.back().start + t.notes.back().length);
        }

        // Los ataques, de todo el grupo
        std::vector<Onset> on;
        {
            std::vector<std::tuple<int, int, size_t>> all;
            for (size_t g = 0; g < group.size(); ++g)
                for (size_t i = 0; i < group[g]->notes.size(); ++i)
                    all.push_back ({ group[g]->notes[i].start, (int) g, i });
            std::sort (all.begin(), all.end());
            for (auto& [tick, g, i] : all)
            {
                if (on.empty() || on.back().tick != tick)
                    on.push_back ({ tick, {}, 0, false });
                on.back().notes.push_back ({ g, i });
                on.back().value = juce::jmax (on.back().value, target[(size_t) g][i]);
            }
        }

        // Acentos: claramente más fuertes que lo de alrededor (con el nivel 1 no: un acento siempre suena)
        constexpr double accentRatio = 1.3;
        auto level = localLevels (on, kPPQ);
        if (rd.level >= 2)
            for (size_t i = 0; i < on.size(); ++i)
                if (on[i].value >= level[i] * accentRatio && on[i].value - level[i] >= 10.0)
                    on[i].accent = true;
        level = localLevels (on, kPPQ);

        // Las normales (lo que se mantiene: como una partitura impresa) y las extra (todo lo que se nota)
        auto normal = generate (song, on, endTick, 0.12);
        auto extra = generate (song, on, endTick, 1.0);
        auto overlaps = [] (const Mark& a, const Mark& b)
        {
            return a.tick < b.tick + b.value && b.tick < a.tick + a.value;
        };
        std::vector<Mark> marks = normal;
        for (auto& e : extra)
        {
            bool clash = false;
            for (auto& n : normal)
                if (e.type == Mark::Type::Dynamic ? (n.type == Mark::Type::Dynamic && std::abs (n.tick - e.tick) < kPPQ)
                                                  : (n.type != Mark::Type::Dynamic && overlaps (e, n)))
                    clash = true;
            if (! clash)
            {
                e.extra = true;
                marks.push_back (e);
            }
        }
        std::stable_sort (marks.begin(), marks.end(), [] (const Mark& a, const Mark& b) { return a.tick < b.tick; });
        // Una extra que repite la que ya se ve no dice nada
        {
            int shown = -1;
            std::vector<Mark> kept;
            for (size_t i = 0; i < marks.size(); ++i)
            {
                auto& m = marks[i];
                if (m.type == Mark::Type::Dynamic)
                {
                    const bool afterHairpin = ! kept.empty() && kept.back().type != Mark::Type::Dynamic;
                    if (m.extra && m.value == shown && ! afterHairpin)
                        continue;
                    shown = m.value;
                }
                kept.push_back (m);
            }
            marks = std::move (kept);
        }
        for (auto& m : marks)
        {
            m.id = song.newId();
            m.showOnly = rd.level <= 1 || (rd.level == 2 && m.extra); // qué manda
            lead.marks.push_back (m);
        }
        lead.sortMarks();

        // Los acentos, en las notas que lo son (marcato si el golpe es mucho más fuerte)
        for (size_t i = 0; i < on.size(); ++i)
            if (on[i].accent)
                for (auto& [g, k] : on[i].notes)
                    if (target[(size_t) g][k] >= level[i] * accentRatio)
                        group[(size_t) g]->notes[k].articulation |= target[(size_t) g][k] >= level[i] * 1.7 ? art::Marcato : art::Accent;

        // Y la traducción: cada nota guarda su matiz (64 = justo a la marca que manda), para que suene igual.
        // Si con su acento no sale exacta, sin él.
        const int nuance = juce::jmax (1, song.dynamicsNuance);
        for (size_t g = 0; g < group.size(); ++g)
        {
            auto& t = *group[g];
            const Track* dynamics = g == 0 ? nullptr : &lead;
            for (size_t k = 0; k < t.notes.size(); ++k)
            {
                auto& n = t.notes[k];
                int error = 0;
                int v = solve (t, dynamics, n, target[g][k], reference, nuance, error);
                if (error > 0 && (n.articulation & (art::Accent | art::Marcato)) != 0)
                {
                    Note plain = n;
                    plain.articulation &= ~(art::Accent | art::Marcato);
                    int e2 = 0;
                    const int v2 = solve (t, dynamics, plain, target[g][k], reference, nuance, e2);
                    if (e2 < error) { n.articulation = plain.articulation; v = v2; }
                }
                n.velocity = v;
                // Cuánto del original conserva: con menos de 100, su matiz se acerca al neutro
                if (rd.keep < 100 && (dynamics != nullptr ? dynamics : &t)->dynamicLevelAt (n.start) >= 0.0)
                    n.velocity = juce::jlimit (1, maxNuance, (int) std::lround (reference * std::pow ((double) n.velocity / reference, rd.keep / 100.0)));
            }
            classifyPedals (t);
        }
    }
}

std::vector<int> sounding (const Song& song, const Track& t)
{
    // (sin los acentos del compás: son aparte)
    const auto ctx = song.playContext (t);
    std::vector<int> v (t.notes.size());
    for (size_t i = 0; i < t.notes.size(); ++i)
        v[i] = juce::jlimit (1, 127, t.playedVelocity (t.notes[i], 1.0, ctx.typical, ctx.nuance, ctx.dynamics));
    return v;
}

void setSounding (const Song& song, const Track& t, Note& n, int target)
{
    const auto ctx = song.playContext (t);
    int error = 0;
    n.velocity = solve (t, ctx.dynamics, n, juce::jlimit (1, 127, target), ctx.typical, juce::jmax (1, ctx.nuance), error);
}

void keepSounding (const Song& song, Track& t, const std::vector<int>& target)
{
    const auto ctx = song.playContext (t);
    for (size_t i = 0; i < t.notes.size() && i < target.size(); ++i)
    {
        int error = 0;
        t.notes[i].velocity = solve (t, ctx.dynamics, t.notes[i], target[i], ctx.typical, juce::jmax (1, ctx.nuance), error);
    }
}

bool hasOriginal (const Track& t)
{
    return std::any_of (t.notes.begin(), t.notes.end(), [] (const Note& n) { return n.played >= 0; });
}

void undo (Track& t)
{
    t.marks.erase (std::remove_if (t.marks.begin(), t.marks.end(), isDynamicKind), t.marks.end());
    for (auto& m : t.marks)
        m.extra = false;
    for (auto& n : t.notes)
        if (n.played >= 0)
        {
            n.velocity = n.played;
            n.articulation &= ~(art::Accent | art::Marcato);
        }
    t.referenceVelocity = -1;
    t.metricAccents = -1;
    t.dynamicsOf = 0;
}

void apply (Song& song, Track& t, const PlayingRead& rd)
{
    if (rd.level <= 0) undo (t);
    else               applyGroup (song, { &t }, rd);
}

void applyAll (Song& song, const PlayingRead& rd)
{
    for (size_t i = 0; i < song.tracks.size(); ++i)
    {
        auto& t = song.tracks[i];
        if (! hasOriginal (t))
            continue;
        if (rd.level <= 0)
        {
            undo (t);
            continue;
        }
        // Las dos manos de un piano (dos pistas de piano seguidas): una sola lectura, escrita en la de arriba
        if (i + 1 < song.tracks.size() && isPiano (t) && isPiano (song.tracks[i + 1]) && hasOriginal (song.tracks[i + 1])
            && song.tracks[i + 1].program == t.program)
        {
            applyGroup (song, { &t, &song.tracks[i + 1] }, rd);
            ++i;
        }
        else
            applyGroup (song, { &t }, rd);
    }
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
            if (isDynamicKind (m) && m.extra) ++l.extras;
            if (m.type == Mark::Type::PedalDown) { ++l.pedals; if (m.extra) ++l.extraPedals; }
        }
    }
    l.meanPercent = l.notes > 0 ? sum / l.notes : 0.0;
    return l;
}
} // namespace dynamicsFromPlaying
} // namespace ss
