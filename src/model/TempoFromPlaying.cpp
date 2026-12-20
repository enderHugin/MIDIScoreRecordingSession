// TempoFromPlaying.cpp
#include "TempoFromPlaying.h"
#include <algorithm>
#include <cmath>

namespace ss
{
namespace tempoFromPlaying
{
namespace
{
    using Kind = agogics::Mark::Kind;

    double originalAt (const Song& song, int tick)
    {
        auto it = song.playedTempo.upper_bound (tick);
        return it == song.playedTempo.begin() ? song.playedTempoBase : std::prev (it)->second.bpm;
    }

    double secondsOf (const std::map<int, Song::TempoChange>& map, double base, int end)
    {
        double seconds = 0.0, bpm = base;
        int from = 0;
        for (auto& [t, c] : map)
        {
            if (t >= end) break;
            seconds += (t - from) * 60.0 / (bpm * kPPQ);
            from = t;
            bpm = c.bpm;
        }
        return seconds + (end - from) * 60.0 / (bpm * kPPQ);
    }
}

double symbolTempo (const Song& song, int tick)
{
    // El de su sección: el último ♩= que manda (si no hay ninguno, el del principio de la obra tocada)
    double bpm = song.playedTempoBase > 0.0 ? song.playedTempoBase : song.tempo;
    for (auto& m : song.tempoMarks)
        if (m.kind == Kind::Tempo && ! m.showOnly && m.tick <= tick && m.bpm > 0.0)
            bpm = m.bpm;
    // Y un rit. o un accel. que manda: de ese tempo al que llega, poco a poco; al acabar, a tempo
    for (auto& m : song.tempoMarks)
        if ((m.kind == Kind::Rit || m.kind == Kind::Accel) && ! m.showOnly && m.length > 0
            && tick >= m.tick && tick < m.tick + m.length)
            bpm *= 1.0 + (m.amount - 1.0) * (double) (tick - m.tick) / (double) m.length;
    return juce::jlimit (5.0, 600.0, bpm);
}

void rebuild (Song& song)
{
    if (song.rubato.empty())
        return;
    const double keep = juce::jlimit (0, 100, song.reading.keep) / 100.0;
    song.tempoChanges.clear();
    for (auto& [t, r] : song.rubato)
    {
        const double bpm = juce::jlimit (5.0, 600.0, symbolTempo (song, t) * std::pow (r, keep));
        if (t <= 0) song.tempo = bpm;
        else        song.tempoChanges[t] = { bpm, false };
    }
}

void setEffect (Song& song, uint32_t markId, bool effect)
{
    for (auto& m : song.tempoMarks)
        if (m.id == markId && m.showOnly == effect)
        {
            // Lo que suena ahora en cada pulso, y que siga sonando igual con el símbolo cambiado
            std::map<int, double> now;
            for (auto& [t, r] : song.rubato)
                now[t] = t <= 0 ? song.tempo : song.tempoAt (t);
            m.showOnly = ! effect;
            m.extra = m.extra && ! effect; // (el que se hace mandar ya es de la partitura)
            const double keep = juce::jmax (0.01, juce::jlimit (0, 100, song.reading.keep) / 100.0);
            for (auto& [t, r] : song.rubato)
                r = std::pow (now[t] / symbolTempo (song, t), 1.0 / keep);
            rebuild (song);
            return;
        }
}

void apply (Song& song, const PlayingRead& rd)
{
    if (song.playedTempo.empty() && song.playedTempoBase <= 0.0)
    {
        // El original, la primera vez: solo si es un tempo tocado (cambios ocultos, uno por pulso)
        bool hidden = false;
        for (auto& [t, c] : song.tempoChanges)
            hidden = hidden || ! c.written;
        if (! hidden)
            return;
        song.playedTempo = song.tempoChanges;
        song.playedTempoBase = song.tempo;
    }
    // Siempre se parte del original
    song.tempoChanges = song.playedTempo;
    song.tempo = song.playedTempoBase;
    song.tempoMarks.clear();
    song.rubato.clear();
    if (rd.level <= 0)
        return;

    // Lo que se lee en el tempo tocado (como si no hubiera nada escrito: también el ♩= del principio)
    for (auto& [t, c] : song.tempoChanges)
        c.written = false;
    const auto read = agogics::fromTempoMap (song);
    const int end = song.endTick();
    double section = song.playedTempoBase;
    bool lastExtra = false;
    for (size_t i = 0; i < read.size(); ++i)
    {
        const auto& r = read[i];
        Song::TempoMark m;
        m.id = song.newId();
        m.tick = r.tick;
        m.kind = (int) r.kind;
        m.bpm = r.bpm;
        m.text = r.text;
        if (r.kind == Kind::Tempo)
            section = r.bpm;
        else if (r.kind == Kind::Rit || r.kind == Kind::Accel)
        {
            // Hasta el «a tempo» (o el tempo nuevo) que lo cierra; a dónde llega: el tempo del último pulso
            int stop = end;
            for (size_t k = i + 1; k < read.size(); ++k)
                if (read[k].kind == Kind::ATempo || read[k].kind == Kind::Tempo) { stop = read[k].tick; break; }
            const int span = juce::jmax (kPPQ, stop - r.tick);
            // A dónde llega: lo más lento (o lo más rápido) de ese tramo, respecto al tempo de su sección; y
            // dura hasta ahí (lo que quede hasta el «a tempo» lo lleva el rubato)
            const bool slow = r.kind == Kind::Rit;
            double extreme = 1.0;
            int extremeTick = r.tick;
            for (int t = r.tick; t < r.tick + span; t += kPPQ)
            {
                const double ratio = originalAt (song, t) / juce::jmax (5.0, section);
                if (slow ? ratio < extreme : ratio > extreme) { extreme = ratio; extremeTick = t; }
            }
            m.length = juce::jmax (kPPQ, extremeTick - r.tick + kPPQ);
            m.amount = juce::jlimit (0.2, 3.0, extreme);
            // Normal si abarca dos compases o más (lo que escribiría una partitura); si no, extra
            const int measure = song.measureLength (song.measureAt (r.tick));
            m.extra = span < 2 * measure;
            lastExtra = m.extra;
        }
        else if (r.kind == Kind::ATempo)
            m.extra = lastExtra;
        // Qué manda (los calderones y los «a tempo» no dan tempo por sí mismos: lo lleva el rubato)
        m.showOnly = rd.level <= 1 || (rd.level == 2 && m.extra) || r.kind == Kind::Fermata;
        song.tempoMarks.push_back (m);
    }

    // El rubato de cada pulso: cuánto se aparta el original de lo que dicen los símbolos que mandan
    song.rubato[0] = song.playedTempoBase / symbolTempo (song, 0);
    for (auto& [t, c] : song.playedTempo)
        if (t > 0)
            song.rubato[t] = c.bpm / symbolTempo (song, t);
    rebuild (song);
}

std::vector<agogics::Mark> shown (const Song& song)
{
    std::vector<agogics::Mark> out;
    for (auto& m : song.tempoMarks)
    {
        if (m.extra && song.reading.show == 0)
            continue;
        agogics::Mark a;
        a.tick = m.tick;
        a.kind = (Kind) m.kind;
        a.bpm = m.bpm;
        a.text = m.text;
        a.id = m.id;
        a.extra = m.extra;
        a.showOnly = m.showOnly;
        out.push_back (a);
    }
    return out;
}

Loss loss (const Song& song)
{
    Loss l;
    if (song.playedTempo.empty() && song.playedTempoBase <= 0.0)
        return l;
    l.has = true;
    const int end = song.endTick();
    l.secondsOriginal = secondsOf (song.playedTempo, song.playedTempoBase, end);
    l.secondsNow = secondsOf (song.tempoChanges, song.tempo, end);
    l.maxPercent = 100.0 * std::abs (song.tempo - song.playedTempoBase) / juce::jmax (1.0, song.playedTempoBase);
    for (auto& [t, c] : song.playedTempo)
        l.maxPercent = juce::jmax (l.maxPercent, 100.0 * std::abs (song.tempoAt (t) - c.bpm) / juce::jmax (1.0, c.bpm));
    for (auto& m : song.tempoMarks)
    {
        ++l.marks;
        if (m.extra) ++l.extras;
    }
    return l;
}
} // namespace tempoFromPlaying
} // namespace ss
