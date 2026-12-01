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
        for (auto& n : t.notes)
            end = std::max (end, n.end());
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
    tracks.push_back (std::move (t));
    return tracks.back();
}
} // namespace ss
