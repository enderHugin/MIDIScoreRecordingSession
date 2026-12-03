// Song.cpp
#include "Song.h"
#include <algorithm>
#include <set>

namespace ss
{
void Track::sortNotes()
{
    std::stable_sort (notes.begin(), notes.end(), [] (const Note& a, const Note& b)
    {
        return a.start != b.start ? a.start < b.start : a.pitch < b.pitch;
    });
}

void Track::sortEvents()
{
    std::stable_sort (events.begin(), events.end(), [] (const MidiEvent& a, const MidiEvent& b) { return a.tick < b.tick; });
}

Note* Track::findNote (uint32_t noteId)
{
    for (auto& n : notes)
        if (n.id == noteId)
            return &n;
    return nullptr;
}

const Note* Track::findNote (uint32_t noteId) const
{
    return const_cast<Track*> (this)->findNote (noteId);
}

Clef Track::baseClef (int staff) const noexcept
{
    if (clef == Clef::Grand)
        return staff == 0 ? Clef::Treble : Clef::Bass;
    return clef;
}

Clef Track::clefFor (int staff, int measure) const noexcept
{
    Clef c = baseClef (staff);
    for (auto& ch : clefChanges)
    {
        if (ch.measure > measure)
            break;
        if (ch.staff == staff)
            c = ch.clef;
    }
    return c;
}

void Track::setClefChange (int staff, int measure, Clef c)
{
    clefChanges.erase (std::remove_if (clefChanges.begin(), clefChanges.end(),
                                       [&] (const ClefChange& x) { return x.staff == staff && x.measure == measure; }),
                       clefChanges.end());
    if (clefFor (staff, measure - 1) != c || measure == 0)
    {
        if (measure == 0 && baseClef (staff) == c)
            return;
        clefChanges.push_back ({ measure, staff, c });
    }
    std::stable_sort (clefChanges.begin(), clefChanges.end(), [] (const ClefChange& a, const ClefChange& b) { return a.measure < b.measure; });
}

void Track::sortMarks()
{
    std::stable_sort (marks.begin(), marks.end(), [] (const Mark& a, const Mark& b) { return a.tick < b.tick; });
}

int Track::playedVelocity (const Note& n) const noexcept
{
    // Última dinámica antes de la nota (si no hay ninguna, la velocidad escrita)
    int level = -1;
    const Mark* hairpin = nullptr;
    for (auto& m : marks)
    {
        if (m.tick > n.start)
            break;
        if (m.type == Mark::Type::Dynamic)
        {
            level = juce::jlimit (0, kNumDynamics - 1, m.value);
            hairpin = nullptr;
        }
        else if ((m.type == Mark::Type::Crescendo || m.type == Mark::Type::Decrescendo) && n.start < m.tick + m.value)
            hairpin = &m;
    }
    double factor = level >= 0 ? kDynamics[level].velocity / 64.0 : 1.0;

    if (hairpin != nullptr)
    {
        // Regulador: de la dinámica actual a la siguiente (o un escalón más/menos si no hay)
        const bool up = hairpin->type == Mark::Type::Crescendo;
        int target = juce::jlimit (0, kNumDynamics - 1, (level >= 0 ? level : 4) + (up ? 2 : -2));
        for (auto& m : marks)
            if (m.type == Mark::Type::Dynamic && m.tick >= hairpin->tick + hairpin->value - kPPQ / 4)
            {
                target = m.value;
                break;
            }
        const double from = level >= 0 ? kDynamics[level].velocity : kDynamics[4].velocity;
        const double to = kDynamics[target].velocity;
        const double t = juce::jlimit (0.0, 1.0, (double) (n.start - hairpin->tick) / juce::jmax (1, hairpin->value));
        factor = (from + (to - from) * t) / 64.0;
    }
    if (level < 0 && hairpin == nullptr)
        return n.velocity;
    return juce::jlimit (1, 127, (int) std::lround (n.velocity * factor));
}

bool Track::pedalDownAt (int tick) const noexcept
{
    bool down = false;
    for (auto& m : marks)
    {
        if (m.tick > tick)
            break;
        if (m.type == Mark::Type::PedalDown) down = true;
        else if (m.type == Mark::Type::PedalUp) down = false;
    }
    return down;
}

Barline Song::barlineAt (int measure) const noexcept
{
    auto it = barlines.find (measure);
    return it == barlines.end() ? Barline::Single : it->second;
}

std::vector<PlaySegment> Song::playOrder() const
{
    const int measures = numMeasures();
    std::vector<PlaySegment> out;
    std::set<int> usedEnds;
    int segStart = 0, lastStart = 0, perf = 0;
    int m = 0;
    while (m < measures)
    {
        const auto atStart = barlineAt (m);
        if (atStart == Barline::RepeatStart || atStart == Barline::RepeatBoth)
            lastStart = m;
        const auto after = barlineAt (m + 1);
        if ((after == Barline::RepeatEnd || after == Barline::RepeatBoth) && usedEnds.insert (m + 1).second)
        {
            const int end = measureStart (m + 1);
            out.push_back ({ measureStart (segStart), end, perf, true });
            perf += end - measureStart (segStart);
            segStart = lastStart;
            m = lastStart;
            continue;
        }
        ++m;
    }
    out.push_back ({ measureStart (segStart), juce::jmax (endTick(), measureStart (measures)), perf, false });
    return out;
}

const Lyric* Track::lyricAt (int tick) const noexcept
{
    for (auto& l : lyrics)
        if (l.tick == tick)
            return &l;
    return nullptr;
}

void Track::setLyric (int tick, const juce::String& text, uint32_t newId)
{
    lyrics.erase (std::remove_if (lyrics.begin(), lyrics.end(), [tick] (const Lyric& l) { return l.tick == tick; }), lyrics.end());
    if (text.trim().isNotEmpty())
    {
        lyrics.push_back ({ newId, tick, text.trim() });
        std::stable_sort (lyrics.begin(), lyrics.end(), [] (const Lyric& a, const Lyric& b) { return a.tick < b.tick; });
    }
}

int Song::endTick() const
{
    int end = 0;
    for (auto& t : tracks)
    {
        for (auto& n : t.notes)
            end = std::max (end, n.end());
        for (auto& e : t.events)
            end = std::max (end, e.tick);
        for (auto& l : t.lyrics)
            end = std::max (end, l.tick);
        for (auto& mk : t.marks)
            end = std::max (end, mk.tick + (mk.type == Mark::Type::Crescendo || mk.type == Mark::Type::Decrescendo ? mk.value : 0));
    }
    return end;
}

Track* Song::findTrack (uint32_t trackId)
{
    for (auto& t : tracks)
        if (t.id == trackId)
            return &t;
    return nullptr;
}

int Song::indexOfTrack (uint32_t trackId) const
{
    for (size_t i = 0; i < tracks.size(); ++i)
        if (tracks[i].id == trackId)
            return (int) i;
    return -1;
}

Track& Song::addTrack (const juce::String& name, Clef clef)
{
    Track t;
    t.id = newId();
    t.name = name;
    t.clef = clef;
    t.channel = juce::jlimit (1, 16, (int) tracks.size() + 1);
    if (t.channel == 10) t.channel = 11; // el canal 10 es de percusión en General MIDI
    tracks.push_back (std::move (t));
    return tracks.back();
}

juce::String Song::formatPosition (int tick) const
{
    const bool negative = tick < 0;
    const int t = std::abs (tick);
    const int m = measureAt (t);
    const int beat = timeSigAt (m).beat();
    const int inMeasure = t - measureStart (m);
    juce::String s;
    if (negative) s << "-";
    s << (m + 1) << ":" << (inMeasure / beat + 1) << ":" << (inMeasure % beat);
    return s;
}

TimeSig Song::timeSigAt (int measure) const noexcept
{
    TimeSig ts = baseTimeSig();
    for (auto& [m, change] : meterChanges)
    {
        if (m > measure) break;
        ts = change;
    }
    return ts;
}

int Song::measureStart (int measure) const noexcept
{
    int pos = 0, from = 0;
    TimeSig ts = baseTimeSig();
    for (auto& [m, change] : meterChanges)
    {
        if (m > measure) break;
        pos += (m - from) * ts.ticks();
        from = m;
        ts = change;
    }
    return pos + (measure - from) * ts.ticks();
}

int Song::measureAt (int tick) const noexcept
{
    if (tick < 0)
        return 0;
    int pos = 0, from = 0;
    TimeSig ts = baseTimeSig();
    for (auto& [m, change] : meterChanges)
    {
        const int changeTick = pos + (m - from) * ts.ticks();
        if (changeTick > tick) break;
        pos = changeTick;
        from = m;
        ts = change;
    }
    return from + (tick - pos) / juce::jmax (1, ts.ticks());
}

int Song::nearestBarline (int tick) const noexcept
{
    const int m = measureAt (tick);
    const int a = measureStart (m), b = measureStart (m + 1);
    return tick - a <= b - tick ? m : m + 1;
}
} // namespace ss
