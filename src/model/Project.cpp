// Project.cpp
#include "Project.h"
#include "Notation.h"
#include <algorithm>
#include <cmath>
#include <climits>

namespace ss
{
using namespace notation;

Project::Project()
{
    newSong();
}

int Project::inputLength() const noexcept
{
    double len = durationTicks;
    if (dotted)  len *= 1.5;
    if (triplet) len *= 2.0 / 3.0;
    return juce::jmax (1, (int) std::lround (len));
}

int Project::gridTicks() const noexcept
{
    const int base = triplet ? durationTicks * 2 / 3 : durationTicks;
    return juce::jmin (base, kPPQ);
}

Track* Project::track() noexcept
{
    if (currentTrack >= 0 && currentTrack < (int) song.tracks.size())
        return &song.tracks[(size_t) currentTrack];
    return nullptr;
}

const Track* Project::track() const noexcept
{
    return const_cast<Project*> (this)->track();
}

void Project::newSong()
{
    song = Song();
    song.addTrack ("Piano", Clef::Grand);
    file = juce::File();
    selection.clear();
    undoStack.clear();
    redoStack.clear();
    currentTrack = 0;
    cursorTick = 0;
    lastChordTick = -1;
    dirty = false;
    structureChanged();
}

void Project::setSong (Song&& newSong, const juce::File& source)
{
    song = std::move (newSong);
    if (song.tracks.empty())
        song.addTrack ("Pista 1", Clef::Treble);
    file = source;
    selection.clear();
    undoStack.clear();
    redoStack.clear();
    currentTrack = 0;
    cursorTick = 0;
    lastChordTick = -1;
    dirty = false;
    structureChanged();
}

void Project::notifyChanged (bool modified)
{
    if (modified)
        dirty = true;
    sendChangeMessage();
}

void Project::structureChanged()
{
    ++structureVersion;
    sendChangeMessage();
}

//==============================================================================
Project::Snapshot Project::makeSnapshot() const
{
    Snapshot s { song.tempo, song.timeSigNum, song.timeSigDen, song.keyFifths, {} };
    for (auto& t : song.tracks)
        s.notes.emplace_back (t.id, t.notes);
    return s;
}

void Project::restore (const Snapshot& s)
{
    song.tempo = s.tempo;
    song.timeSigNum = s.num;
    song.timeSigDen = s.den;
    song.keyFifths = s.fifths;
    for (auto& [id, notes] : s.notes)
        if (auto* t = song.findTrack (id))
            t->notes = notes;
    selection.clear();
}

void Project::checkpoint()
{
    undoStack.push_back (makeSnapshot());
    if (undoStack.size() > 300)
        undoStack.erase (undoStack.begin());
    redoStack.clear();
}

bool Project::undo()
{
    if (undoStack.empty())
        return false;
    redoStack.push_back (makeSnapshot());
    restore (undoStack.back());
    undoStack.pop_back();
    notifyChanged();
    return true;
}

bool Project::redo()
{
    if (redoStack.empty())
        return false;
    undoStack.push_back (makeSnapshot());
    restore (redoStack.back());
    redoStack.pop_back();
    notifyChanged();
    return true;
}

//==============================================================================
void Project::clearRange (int trackIndex, int staff, int tick, int length)
{
    if (trackIndex < 0 || trackIndex >= (int) song.tracks.size())
        return;

    auto& t = song.tracks[(size_t) trackIndex];
    const int end = tick + length;

    for (auto it = t.notes.begin(); it != t.notes.end();)
    {
        if (staff >= 0 && t.staffForPitch (it->pitch) != staff) { ++it; continue; }

        if (it->start >= tick && it->start < end)
        {
            selection.erase (it->id);
            it = t.notes.erase (it);
            continue;
        }
        if (it->start < tick && it->end() > tick)
            it->length = tick - it->start;
        ++it;
    }
}

uint32_t Project::insertNote (int trackIndex, int tick, int pitch, int length, int spelling, bool overwrite)
{
    if (trackIndex < 0 || trackIndex >= (int) song.tracks.size())
        return 0;

    auto& t = song.tracks[(size_t) trackIndex];
    pitch = juce::jlimit (0, 127, pitch);

    if (overwrite)
        clearRange (trackIndex, t.staffForPitch (pitch), tick, length);

    // Evita duplicados exactos (misma altura en el mismo instante).
    for (auto& n : t.notes)
        if (n.start == tick && n.pitch == pitch)
        {
            n.length = length;
            n.spelling = spelling;
            return n.id;
        }

    Note n;
    n.id = song.newId();
    n.start = juce::jmax (0, tick);
    n.length = juce::jmax (1, length);
    n.pitch = pitch;
    n.spelling = spelling;
    t.notes.push_back (n);
    t.sortNotes();
    return n.id;
}

int Project::applyPendingAccidental (int midi)
{
    const int acc = pendingAccidental;
    pendingAccidental = 0;
    if (acc == 0)
        return midi;

    const auto s = spell (midi, song.keyFifths, 0);
    const int natural = midi - s.alter;
    if (acc == 2) return natural;
    return natural + acc;
}

int Project::enterLetter (int letter, bool addToChord)
{
    if (track() == nullptr)
        return -1;

    const int alter = keyAlter (song.keyFifths, letter);
    const int ref = lastPitch;
    int best = -1;
    int bestDistance = 1000;

    for (int octave = 0; octave <= 9; ++octave)
    {
        const int midi = midiFromStep (octave * 7 + letter, alter);
        if (midi < 0 || midi > 127)
            continue;

        int distance = std::abs (midi - ref);
        if (addToChord)
        {
            if (midi <= ref) continue;   // en acordes, la nota nueva va por encima
            distance = midi - ref;
        }
        if (distance < bestDistance)
        {
            bestDistance = distance;
            best = midi;
        }
    }

    if (best < 0)
        return -1;
    return enterPitch (best, addToChord);
}

int Project::enterPitch (int midi, bool addToChord)
{
    if (track() == nullptr)
        return -1;

    const int accidental = pendingAccidental;
    midi = juce::jlimit (0, 127, applyPendingAccidental (midi));
    const int spelling = accidental == 1 ? 1 : (accidental == -1 ? -1 : 0);

    checkpoint();

    if (addToChord && lastChordTick >= 0)
    {
        const auto id = insertNote (currentTrack, lastChordTick, midi, lastChordLength, spelling, false);
        selection.insert (id);
    }
    else
    {
        const int len = inputLength();
        const auto id = insertNote (currentTrack, cursorTick, midi, len, spelling, true);
        selection = { id };
        lastChordTick = cursorTick;
        lastChordLength = len;
        cursorTick += len;
    }

    lastPitch = midi;
    inputSelection = selection;
    notifyChanged();
    return midi;
}

void Project::enterRest()
{
    if (track() == nullptr)
        return;

    checkpoint();
    const int len = inputLength();
    clearRange (currentTrack, -1, cursorTick, len);
    cursorTick += len;
    selection.clear();
    lastChordTick = -1;
    notifyChanged();
}

void Project::backspace()
{
    if (! selection.empty())
    {
        deleteSelection();
        return;
    }

    if (auto* t = track())
    {
        // Retrocede hasta la nota anterior y la borra.
        int previous = -1;
        for (auto& n : t->notes)
            if (n.start < cursorTick)
                previous = std::max (previous, n.start);

        if (previous < 0)
        {
            cursorTick = 0;
            notifyChanged (false);
            return;
        }

        checkpoint();
        t->notes.erase (std::remove_if (t->notes.begin(), t->notes.end(),
                                        [&] (const Note& n) { return n.start == previous; }),
                        t->notes.end());
        cursorTick = previous;
        lastChordTick = -1;
        notifyChanged();
    }
}

//==============================================================================
void Project::setCursor (int tick)
{
    cursorTick = juce::jmax (0, tick);
    lastChordTick = -1;
    notifyChanged (false);
}

void Project::setCurrentTrack (int index)
{
    if (index < 0 || index >= (int) song.tracks.size())
        return;
    currentTrack = index;
    lastChordTick = -1;
    notifyChanged (false);
}

void Project::selectNotesAt (int trackIndex, int fromTick, int toTick)
{
    if (trackIndex < 0 || trackIndex >= (int) song.tracks.size())
        return;
    for (auto& n : song.tracks[(size_t) trackIndex].notes)
        if (n.start >= fromTick && n.start < toTick)
        {
            selection.insert (n.id);
            lastPitch = n.pitch;
        }
}

void Project::moveCursor (int direction, bool extendSelection)
{
    const int g = gridTicks();
    int newTick;
    if (direction > 0)
        newTick = (cursorTick / g + 1) * g;
    else
        newTick = cursorTick <= 0 ? 0 : ((cursorTick - 1) / g) * g;

    if (! extendSelection)
        selection.clear();

    if (extendSelection)
        selectNotesAt (currentTrack, std::min (cursorTick, newTick), std::max (cursorTick, newTick));
    else
        selectNotesAt (currentTrack, newTick, newTick + g);

    cursorTick = newTick;
    lastChordTick = -1;
    notifyChanged (false);
}

void Project::jumpToNote (int direction)
{
    auto* t = track();
    if (t == nullptr)
        return;

    int target = -1;
    for (auto& n : t->notes)
    {
        if (direction > 0 && n.start > cursorTick && (target < 0 || n.start < target)) target = n.start;
        if (direction < 0 && n.start < cursorTick && (target < 0 || n.start > target)) target = n.start;
    }
    if (target < 0)
        return;

    selection.clear();
    selectNotesAt (currentTrack, target, target + 1);
    cursorTick = target;
    lastChordTick = -1;
    notifyChanged (false);
}

//==============================================================================
void Project::deleteSelection()
{
    if (selection.empty())
        return;
    checkpoint();
    for (auto& t : song.tracks)
        t.notes.erase (std::remove_if (t.notes.begin(), t.notes.end(),
                                       [this] (const Note& n) { return selection.count (n.id) > 0; }),
                       t.notes.end());
    selection.clear();
    notifyChanged();
}

void Project::transposeSelection (int semitones)
{
    if (selection.empty())
        return;
    checkpoint();
    forEachSelected ([&] (Track&, Note& n)
    {
        n.pitch = juce::jlimit (0, 127, n.pitch + semitones);
        n.spelling = semitones > 0 ? 1 : -1;
        if (std::abs (semitones) == 12) n.spelling = 0;
        lastPitch = n.pitch;
    });
    for (auto& t : song.tracks) t.sortNotes();
    notifyChanged();
}

void Project::moveSelectionDiatonic (int steps)
{
    if (selection.empty())
        return;
    checkpoint();
    forEachSelected ([&] (Track&, Note& n)
    {
        const auto s = spell (n.pitch, song.keyFifths, n.spelling);
        const int step = s.step() + steps;
        n.pitch = juce::jlimit (0, 127, midiFromStep (step, keyAlter (song.keyFifths, letterOfStep (step))));
        n.spelling = 0;
        lastPitch = n.pitch;
    });
    for (auto& t : song.tracks) t.sortNotes();
    notifyChanged();
}

void Project::shiftSelection (int ticks)
{
    if (selection.empty())
        return;
    checkpoint();
    forEachSelected ([&] (Track&, Note& n) { n.start = juce::jmax (0, n.start + ticks); });
    for (auto& t : song.tracks) t.sortNotes();
    cursorTick = juce::jmax (0, cursorTick + ticks);
    notifyChanged();
}

void Project::applyInputLengthToSelection()
{
    if (selection.empty())
        return;
    checkpoint();
    const int len = inputLength();
    forEachSelected ([&] (Track&, Note& n) { n.length = len; });
    notifyChanged();
}

void Project::applyAccidentalToSelection (int accidental)
{
    if (selection.empty())
    {
        pendingAccidental = (pendingAccidental == accidental) ? 0 : accidental;
        notifyChanged (false);
        return;
    }

    checkpoint();
    forEachSelected ([&] (Track&, Note& n)
    {
        const auto s = spell (n.pitch, song.keyFifths, n.spelling);
        const int natural = n.pitch - s.alter;
        if (accidental == 2) { n.pitch = natural; n.spelling = 0; }
        else                 { n.pitch = juce::jlimit (0, 127, natural + accidental); n.spelling = accidental; }
        lastPitch = n.pitch;
    });
    for (auto& t : song.tracks) t.sortNotes();
    notifyChanged();
}

void Project::flipEnharmonicSelection()
{
    if (selection.empty())
        return;
    checkpoint();
    forEachSelected ([&] (Track&, Note& n)
    {
        const auto s = spell (n.pitch, song.keyFifths, n.spelling);
        n.spelling = s.alter > 0 ? -1 : (s.alter < 0 ? 1 : 0);
    });
    notifyChanged();
}

void Project::selectAllInTrack()
{
    selection.clear();
    if (auto* t = track())
        for (auto& n : t->notes)
            selection.insert (n.id);
    notifyChanged (false);
}

void Project::copySelection()
{
    clipboard.clear();
    int first = INT_MAX;
    forEachSelected ([&] (Track&, Note& n)
    {
        clipboard.push_back (n);
        first = std::min (first, n.start);
    });
    for (auto& n : clipboard)
        n.start -= first;
}

void Project::cutSelection()
{
    copySelection();
    deleteSelection();
}

void Project::paste()
{
    if (clipboard.empty() || track() == nullptr)
        return;

    checkpoint();
    selection.clear();
    int end = cursorTick;
    for (auto& c : clipboard)
    {
        const auto id = insertNote (currentTrack, cursorTick + c.start, c.pitch, c.length, c.spelling, false);
        if (auto* n = track()->findNote (id))
            n->velocity = c.velocity;
        selection.insert (id);
        end = std::max (end, cursorTick + c.start + c.length);
    }
    cursorTick = end;
    notifyChanged();
}

//==============================================================================
void Project::addTrack()
{
    song.addTrack ("Pista " + juce::String ((int) song.tracks.size() + 1), Clef::Treble);
    currentTrack = (int) song.tracks.size() - 1;
    dirty = true;
    structureChanged();
}

void Project::removeCurrentTrack()
{
    if (song.tracks.size() <= 1 || track() == nullptr)
        return;
    song.tracks.erase (song.tracks.begin() + currentTrack);
    currentTrack = juce::jlimit (0, (int) song.tracks.size() - 1, currentTrack);
    selection.clear();
    dirty = true;
    structureChanged();
}

void Project::setDuration (int ticks)
{
    durationTicks = ticks;
    tool = Tool::Note;
    if (! selection.empty() && ! selectionIsFromInput())
        applyInputLengthToSelection();
    else
        notifyChanged (false);
}

void Project::toggleDot()
{
    dotted = ! dotted;
    if (! selection.empty() && ! selectionIsFromInput())
        applyInputLengthToSelection();
    else
        notifyChanged (false);
}

void Project::toggleTriplet()
{
    triplet = ! triplet;
    if (! selection.empty() && ! selectionIsFromInput())
        applyInputLengthToSelection();
    else
        notifyChanged (false);
}
} // namespace ss
