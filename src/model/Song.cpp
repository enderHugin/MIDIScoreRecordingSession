// Song.cpp
#include "Song.h"
#include <algorithm>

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

int Song::endTick() const
{
    int end = 0;
    for (auto& t : tracks)
    {
        for (auto& n : t.notes)
            end = std::max (end, n.end());
        for (auto& e : t.events)
            end = std::max (end, e.tick);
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
    const int tpm = ticksPerMeasure();
    const int beat = ticksPerBeat();
    const bool negative = tick < 0;
    const int t = std::abs (tick);
    juce::String s;
    if (negative) s << "-";
    s << (t / tpm + 1) << ":" << ((t % tpm) / beat + 1) << ":" << (t % beat);
    return s;
}
} // namespace ss
