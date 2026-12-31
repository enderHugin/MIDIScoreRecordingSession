// Project.cpp
#include "Project.h"
#include <set>
#include "DynamicsFromPlaying.h"
#include "TempoFromPlaying.h"
#include "SongIO.h"
#include <limits>
#include "Notation.h"
#include "Percussion.h"
#include "GeneralMidi.h"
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
    playTick = 0;
    lastChordTick = -1;
    dirty = false;
    ++songSerial;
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
    playTick = 0;
    lastChordTick = -1;
    dirty = false;
    ++songSerial;
    structureChanged();
}

void Project::notifyChanged (bool modified)
{
    if (modified)
        dirty = true;
    fullChange = true;
    sendChangeMessage();
}

void Project::notifyLevels()
{
    dirty = true;
    sendChangeMessage();
}

void Project::structureChanged()
{
    fullChange = true;
    ++structureVersion;
    sendChangeMessage();
}

//==============================================================================
Project::Snapshot Project::makeSnapshot() const
{
    Song copy = song;
    for (auto& t : copy.tracks)
    {
        t.pluginState.reset(); // el estado de los plugins no forma parte del historial
        t.inserts.clear();
    }
    return copy;
}

void Project::restore (const Snapshot& s)
{
    std::vector<std::pair<uint32_t, int>> before, after;
    for (auto& t : song.tracks) before.emplace_back (t.id, (int) t.shownClef());
    for (auto& t : s.tracks) after.emplace_back (t.id, (int) t.shownClef());

    const auto nextId = song.nextId;
    song = s;
    song.nextId = juce::jmax (song.nextId, nextId); // (un número ya usado no se repite: al rehacer, cada pista vuelve con su instrumento)
    selection.clear();
    measures = {};
    currentTrack = juce::jlimit (0, juce::jmax (0, (int) song.tracks.size() - 1), currentTrack);

    if (before != after)
        ++structureVersion;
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

bool Project::cancelEdit()
{
    if (undoStack.empty())
        return false;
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

int Project::enterPitch (int midi, bool addToChord, int velocity)
{
    auto* t = track();
    if (t == nullptr)
        return -1;

    const int accidental = pendingAccidental;
    midi = juce::jlimit (0, 127, applyPendingAccidental (midi));
    const int spelling = accidental == 1 ? 1 : (accidental == -1 ? -1 : 0);
    const int vel = (velocity > 0 && stepEntry.velocityFromMidi) ? velocity : stepEntry.velocityOn;

    checkpoint();
    measures = {};

    auto applyStepParameters = [&] (uint32_t id)
    {
        if (auto* n = track()->findNote (id))
        {
            n->velocity = juce::jlimit (1, 127, vel);
            n->velocityOff = stepEntry.velocityOff;
            n->fill = juce::jlimit (5, 100, stepEntry.fill);
        }
    };

    // "Ligar a la nota anterior": alarga la nota de la misma altura que termina en el cursor.
    Note* tiedTo = nullptr;
    if (stepEntry.tieToLast && ! addToChord)
        for (auto& n : t->notes)
            if (n.pitch == midi && n.end() == cursorTick)
                tiedTo = &n;

    if (tiedTo != nullptr)
    {
        const int len = inputLength();
        tiedTo->length += len;
        selection = { tiedTo->id };
        lastChordTick = tiedTo->start;
        lastChordLength = tiedTo->length;
        cursorTick += len;
    }
    else if (addToChord && lastChordTick >= 0)
    {
        const auto id = insertNote (currentTrack, lastChordTick, midi, lastChordLength, spelling, false);
        applyStepParameters (id);
        selection.insert (id);
    }
    else
    {
        const int len = inputLength();
        const auto id = insertNote (currentTrack, cursorTick, midi, len, spelling, true);
        applyStepParameters (id);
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
    for (auto& t : song.tracks)
        t.marks.erase (std::remove_if (t.marks.begin(), t.marks.end(),
                                       [this] (const Mark& m) { return selection.count (m.id) > 0; }),
                       t.marks.end());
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
    std::map<uint32_t, percussion::Staff> drums;
    for (auto& t : song.tracks)
        if (t.percussion != 0) drums.emplace (t.id, percussion::Staff (t));
    forEachSelected ([&] (Track& t, Note& n)
    {
        if (auto d = drums.find (t.id); d != drums.end())
        {
            // En la percusión, el sonido del sitio siguiente que tenga alguno
            const auto& staff = d->second;
            const int now = staff.steps[(size_t) n.pitch];
            for (int away = steps; std::abs (away) < 24; away += steps > 0 ? 1 : -1)
                if (const int p = staff.pitchAt (now + away, n.pitch); (staff.steps[(size_t) p] - now) * steps > 0)
                {
                    n.pitch = p;
                    break;
                }
            n.spelling = 0;
            lastPitch = n.pitch;
            return;
        }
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
    forEachSelected ([&] (Track&, Note& n) { n.length = len; n.unsure = false; });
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
    forEachSelected ([&] (Track& t, Note& n)
    {
        if (t.percussion != 0) return; // un golpe no lleva alteraciones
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

void Project::selectAllInTrack (bool add)
{
    if (! add)
        selection.clear();
    // Varias pistas elegidas en el mezclador (y la actual entre ellas): las de todas
    auto addTrack = [this] (const Track& t)
    {
        for (auto& n : t.notes)
            selection.insert (n.id);
        for (auto& m : t.marks)
            selection.insert (m.id); // todos sus eventos: también las marcas (matices, pedal...)
    };
    auto* current = track();
    if (current != nullptr && selectedTracks.size() > 1 && selectedTracks.count (current->id) > 0)
    {
        for (auto& t : song.tracks)
            if (selectedTracks.count (t.id) > 0) addTrack (t);
    }
    else if (current != nullptr)
        addTrack (*current);
    notifyChanged (false);
}

void Project::copySelection()
{
    if (measures.active())
    {
        copyMeasures();
        clipboard.clear();
        return;
    }
    measureClip = {};
    clipboard.clear();
    clipboardMarks.clear();
    clipboardNoteTrack.clear();
    clipboardMarkTrack.clear();
    clipboardTracks.clear();
    int first = INT_MAX;
    std::vector<int> noteTrack, markTrack;
    forEachSelected ([&] (Track& t, Note& n)
    {
        clipboard.push_back (n);
        noteTrack.push_back ((int) (&t - song.tracks.data()));
        first = std::min (first, n.start);
    });
    forEachSelectedMark ([&] (int ti, Mark& m)
    {
        clipboardMarks.push_back (m);
        markTrack.push_back (ti);
        first = std::min (first, m.tick);
    });
    for (auto& n : clipboard)
        n.start -= first;
    for (auto& m : clipboardMarks)
        m.tick -= first;

    // Pistas, de la primera a la última de las copiadas (con las de en medio, aunque no se copiara
    // nada de ellas: al pegar se respeta la distancia entre pistas)
    int lo = INT_MAX, hi = -1;
    for (int ti : noteTrack) { lo = std::min (lo, ti); hi = std::max (hi, ti); }
    for (int ti : markTrack) { lo = std::min (lo, ti); hi = std::max (hi, ti); }
    if (hi < 0)
        return;
    for (int ti : noteTrack) clipboardNoteTrack.push_back (ti - lo);
    for (int ti : markTrack) clipboardMarkTrack.push_back (ti - lo);
    for (int ti = lo; ti <= hi; ++ti)
    {
        Track settings = song.tracks[(size_t) ti];
        settings.notes.clear();
        settings.events.clear();
        settings.marks.clear();
        clipboardTracks.push_back (std::move (settings));
    }
}

void Project::cutSelection()
{
    if (measures.active())
    {
        cutMeasures();
        clipboard.clear();
        return;
    }
    copySelection();
    deleteSelection();
}

namespace
{
bool sameInstrument (const Track& a, const Track& b)
{
    return a.program == b.program && a.bank == b.bank && (a.channel == 10) == (b.channel == 10)
        && a.midiOutput == b.midiOutput;
}
} // namespace

Project::PasteCheck Project::checkPaste() const
{
    PasteCheck c;
    c.tracks = (int) clipboardTracks.size();
    if (measureClip.measures > 0 || clipboardTracks.empty())
        return c;
    for (int k = 0; k < (int) clipboardTracks.size(); ++k)
    {
        const int ti = currentTrack + k;
        if (ti >= (int) song.tracks.size())
            break; // se creará: nada que pisar
        const auto& dst = song.tracks[(size_t) ti];
        int from = INT_MAX, to = INT_MIN;
        for (size_t i = 0; i < clipboard.size(); ++i)
            if (clipboardNoteTrack[i] == k)
            {
                from = std::min (from, cursorTick + clipboard[i].start);
                to = std::max (to, cursorTick + clipboard[i].start + clipboard[i].length);
            }
        if (from == INT_MAX)
            continue; // de esta pista solo marcas, o nada
        if (! sameInstrument (dst, clipboardTracks[(size_t) k]))
            c.otherInstrument = true;
        for (auto& n : dst.notes)
            if (n.start < to && n.start + n.length > from)
            {
                c.overlap = true;
                break;
            }
    }
    return c;
}

void Project::paste (PasteMode mode)
{
    if (measureClip.measures > 0)
    {
        pasteMeasuresAt (song.measureAt (cursorTick), currentTrack);
        return;
    }
    if ((clipboard.empty() && clipboardMarks.empty()) || track() == nullptr)
        return;

    checkpoint();
    selection.clear();

    // Pista de destino de cada pista copiada: la del cursor y las siguientes (creando las que
    // falten), o todas nuevas tras la del cursor
    const int count = std::max (1, (int) clipboardTracks.size());
    std::vector<int> target ((size_t) count);
    bool created = false;
    for (int k = 0; k < count; ++k)
    {
        const bool makeNew = mode == PasteMode::NewTracks || currentTrack + k >= (int) song.tracks.size();
        if (makeNew && k < (int) clipboardTracks.size())
        {
            Track t = clipboardTracks[(size_t) k];
            t.id = song.newId();
            t.pluginXml.clear();
            t.pluginState.reset();
            t.inserts.clear();
            const int at = mode == PasteMode::NewTracks ? currentTrack + 1 + k : (int) song.tracks.size();
            song.tracks.insert (song.tracks.begin() + at, std::move (t));
            target[(size_t) k] = at;
            created = true;
        }
        else
            target[(size_t) k] = currentTrack + k;
    }

    const int base = cursorTick;
    int end = base;
    for (size_t i = 0; i < clipboard.size(); ++i)
    {
        const auto& c = clipboard[i];
        const int k = i < clipboardNoteTrack.size() ? clipboardNoteTrack[i] : 0;
        const int ti = target[(size_t) juce::jlimit (0, count - 1, k)];
        const auto id = insertNote (ti, base + c.start, c.pitch, c.length, c.spelling, false);
        auto& t = song.tracks[(size_t) ti];
        if (auto* n = t.findNote (id))
        {
            // La nota entera (fuerza, articulación, relleno...), con su id y su sitio nuevos
            Note copy = c;
            copy.id = n->id;
            copy.start = n->start;
            *n = copy;
        }
        selection.insert (id);
        end = std::max (end, base + c.start + c.length);
    }
    for (size_t i = 0; i < clipboardMarks.size(); ++i)
    {
        auto c = clipboardMarks[i];
        const int k = i < clipboardMarkTrack.size() ? clipboardMarkTrack[i] : 0;
        auto& t = song.tracks[(size_t) target[(size_t) juce::jlimit (0, count - 1, k)]];
        c.id = song.newId();
        c.tick += base;
        t.marks.push_back (c);
        selection.insert (c.id);
        end = std::max (end, c.tick + (c.spans() ? c.value : 0));
    }
    for (int ti : target)
        song.tracks[(size_t) ti].sortMarks();
    if (mode == PasteMode::NewTracks)
        currentTrack = target.front();
    cursorTick = end;
    if (created)
    {
        dirty = true;
        structureChanged();
    }
    notifyChanged();
}

//==============================================================================
void Project::clearSelection()
{
    selection.clear();
    measures = {};
}

void Project::selectMeasures (int from, int to, bool addToSelection, const std::set<uint32_t>& trackIds)
{
    if (! addToSelection)
        clearSelection();

    if (measures.active() && addToSelection)
    {
        measures.from = std::min (measures.from, from);
        measures.to = std::max (measures.to, to);
        for (auto id : trackIds) measures.trackIds.insert (id);
        if (trackIds.empty()) measures.trackIds.clear();
    }
    else
    {
        measures.from = std::max (0, from);
        measures.to = std::max (measures.from, to);
        measures.trackIds = trackIds;
    }

    const int a = song.measureStart (measures.from), b = song.measureStart (measures.to + 1);
    for (auto& t : song.tracks)
        if (measures.includes (t.id))
            for (auto& n : t.notes)
                if (n.start >= a && n.start < b)
                    selection.insert (n.id);
    notifyChanged (false);
}

void Project::selectTracks (const std::set<int>& trackIndices)
{
    clearSelection();
    std::set<uint32_t> ids;
    for (int i : trackIndices)
        if (i >= 0 && i < (int) song.tracks.size())
            ids.insert (song.tracks[(size_t) i].id);
    if (ids.empty())
        return;
    selectMeasures (0, song.numMeasures() - 1, false, ids);
}

void Project::copyMeasures()
{
    if (! measures.active())
        return;

    const int a = song.measureStart (measures.from), b = song.measureStart (measures.to + 1);
    measureClip = {};
    measureClip.measures = measures.to - measures.from + 1;
    measureClip.length = b - a;

    for (auto& t : song.tracks)
    {
        if (! measures.includes (t.id))
            continue;
        std::vector<Note> notes;
        for (auto n : t.notes)
            if (n.start >= a && n.start < b)
            {
                n.start -= a;
                notes.push_back (n);
            }
        measureClip.tracks.push_back (std::move (notes));
    }
}

void Project::cutMeasures()
{
    if (! measures.active())
        return;

    copyMeasures();
    checkpoint();
    const int a = song.measureStart (measures.from), b = song.measureStart (measures.to + 1);
    for (auto& t : song.tracks)
        if (measures.includes (t.id))
            t.notes.erase (std::remove_if (t.notes.begin(), t.notes.end(),
                                           [&] (const Note& n) { return n.start >= a && n.start < b; }),
                           t.notes.end());
    selection.clear();
    notifyChanged();
}

void Project::pasteMeasuresAt (int measure, int trackIndex)
{
    if (measureClip.measures <= 0 || trackIndex < 0)
        return;

    checkpoint();
    const int a = song.measureStart (measure), b = a + measureClip.length;
    selection.clear();

    for (size_t k = 0; k < measureClip.tracks.size(); ++k)
    {
        const int ti = trackIndex + (int) k;
        if (ti >= (int) song.tracks.size())
            break;
        auto& t = song.tracks[(size_t) ti];
        t.notes.erase (std::remove_if (t.notes.begin(), t.notes.end(),
                                       [&] (const Note& n) { return n.start >= a && n.start < b; }),
                       t.notes.end());
        for (auto n : measureClip.tracks[k])
        {
            n.id = song.newId();
            n.start += a;
            t.notes.push_back (n);
            selection.insert (n.id);
        }
        t.sortNotes();
    }
    measures = {};
    cursorTick = b;
    notifyChanged();
}

//==============================================================================
void Project::insertMeasures (int atMeasure, int count)
{
    if (count <= 0)
        return;
    checkpoint();
    atMeasure = juce::jmax (0, atMeasure);
    const int at = song.measureStart (atMeasure);
    const int added = count * song.timeSigAt (atMeasure).ticks(); // los nuevos llevan el compás de ese punto
    for (auto& t : song.tracks)
    {
        for (auto& n : t.notes)
            if (n.start >= at) n.start += added;
        for (auto& e : t.events)
            if (e.tick >= at) e.tick += added;
        for (auto& mk : t.marks)
            if (mk.tick >= at) mk.tick += added;
        for (auto& l : t.lyrics)
            if (l.tick >= at) l.tick += added;
        for (auto& c : t.clefChanges)
            if (c.measure >= atMeasure && c.measure > 0) c.measure += count;
    }
    // Las barras especiales se mueven con su compás
    std::map<int, Barline> moved;
    for (auto& [m, b] : song.barlines)
        moved[m > atMeasure ? m + count : m] = b;
    song.barlines = moved;
    std::map<int, TimeSig> meters;
    for (auto& [m, ts] : song.meterChanges)
        meters[m > atMeasure || (m == atMeasure && m > 0) ? m + count : m] = ts;
    song.meterChanges = meters;
    notifyChanged();
}

void Project::deleteMeasures (int from, int to)
{
    if (to < from || from < 0)
        return;
    checkpoint();
    const int a = song.measureStart (from), b = song.measureStart (to + 1);
    const TimeSig afterMeter = song.timeSigAt (to + 1); // lo que venga detrás conserva su compás
    for (auto& t : song.tracks)
    {
        t.notes.erase (std::remove_if (t.notes.begin(), t.notes.end(),
                                       [&] (const Note& n) { return n.start >= a && n.start < b; }),
                       t.notes.end());
        for (auto& n : t.notes)
            if (n.start >= b) n.start -= (b - a);
        t.events.erase (std::remove_if (t.events.begin(), t.events.end(),
                                        [&] (const MidiEvent& e) { return e.tick >= a && e.tick < b; }),
                        t.events.end());
        for (auto& e : t.events)
            if (e.tick >= b) e.tick -= (b - a);
        t.marks.erase (std::remove_if (t.marks.begin(), t.marks.end(),
                                       [&] (const Mark& mk) { return mk.tick >= a && mk.tick < b; }),
                       t.marks.end());
        for (auto& mk : t.marks)
            if (mk.tick >= b) mk.tick -= (b - a);
        t.lyrics.erase (std::remove_if (t.lyrics.begin(), t.lyrics.end(),
                                        [&] (const Lyric& l) { return l.tick >= a && l.tick < b; }),
                        t.lyrics.end());
        for (auto& l : t.lyrics)
            if (l.tick >= b) l.tick -= (b - a);
        t.clefChanges.erase (std::remove_if (t.clefChanges.begin(), t.clefChanges.end(),
                                             [&] (const ClefChange& c) { return c.measure >= from && c.measure <= to; }),
                             t.clefChanges.end());
        for (auto& c : t.clefChanges)
            if (c.measure > to) c.measure -= (to - from + 1);
    }
    std::map<int, Barline> kept;
    for (auto& [m, bl] : song.barlines)
    {
        if (m > from && m <= to) continue;          // barras dentro de lo borrado
        kept[m > to ? m - (to - from + 1) : m] = bl;
    }
    song.barlines = kept;
    std::map<int, TimeSig> meters;
    for (auto& [m, ts] : song.meterChanges)
    {
        if (m >= from && m <= to) continue;
        meters[m > to ? m - (to - from + 1) : m] = ts;
    }
    song.meterChanges = meters;
    if (from > 0 && song.timeSigAt (from) != afterMeter)
        song.meterChanges[from] = afterMeter;
    else if (from == 0 && afterMeter != song.baseTimeSig())
    {
        song.timeSigNum = afterMeter.num;
        song.timeSigDen = afterMeter.den;
    }
    clearSelection();
    notifyChanged();
}

void Project::setClef (int trackIndex, Clef clef)
{
    if (trackIndex < 0 || trackIndex >= (int) song.tracks.size())
        return;
    checkpoint();
    auto& t = song.tracks[(size_t) trackIndex];
    t.setShownClef (clef);
    if (t.percussion != 0)
        percussion::markHits (t);
    dirty = true;
    structureChanged();
}

void Project::setClefChange (int trackIndex, int staff, int measure, Clef clef)
{
    if (trackIndex < 0 || trackIndex >= (int) song.tracks.size() || clef == Clef::Grand)
        return;
    checkpoint();
    song.tracks[(size_t) trackIndex].setClefChange (staff, juce::jmax (0, measure), clef);
    dirty = true;
    structureChanged();
}

void Project::autoOctaveClefs()
{
    checkpoint();
    for (auto& t : song.tracks)
        io::chooseOctaveClefs (song, t);
    dirty = true;
    structureChanged();
}

void Project::removeClefChange (int trackIndex, int staff, int measure)
{
    if (trackIndex < 0 || trackIndex >= (int) song.tracks.size())
        return;
    checkpoint();
    auto& v = song.tracks[(size_t) trackIndex].clefChanges;
    v.erase (std::remove_if (v.begin(), v.end(), [&] (const ClefChange& c) { return c.staff == staff && c.measure == measure; }), v.end());
    dirty = true;
    structureChanged();
}

bool Project::toggleArticulation (int flag)
{
    if (selection.empty())
        return false;
    bool all = flag != 0;
    forEachSelected ([&] (Track&, Note& n) { all = all && (n.articulation & flag) == flag; });
    checkpoint();
    forEachSelected ([&] (Track&, Note& n)
    {
        if (flag == 0) { n.articulation = 0; return; }
        if (all) { n.articulation &= ~flag; return; }
        if ((flag & (art::Staccato | art::Staccatissimo)) != 0) n.articulation &= ~(art::Staccato | art::Staccatissimo);
        if ((flag & (art::Accent | art::Marcato)) != 0)         n.articulation &= ~(art::Accent | art::Marcato);
        n.articulation |= flag;
    });
    notifyChanged();
    return true;
}

bool Project::toggleGliss()
{
    if (selection.empty())
        return false;
    bool all = true;
    forEachSelected ([&] (Track&, Note& n) { all = all && n.gliss; });
    checkpoint();
    forEachSelected ([&] (Track&, Note& n) { n.gliss = ! all; });
    notifyChanged();
    return true;
}

bool Project::addSlurOverSelection()
{
    bool any = false;
    for (int ti = 0; ti < (int) song.tracks.size(); ++ti)
    {
        int from = std::numeric_limits<int>::max(), to = -1;
        for (auto& n : song.tracks[(size_t) ti].notes)
            if (selection.count (n.id) > 0)
            {
                from = juce::jmin (from, n.start);
                to = juce::jmax (to, n.start);
            }
        if (to > from)
        {
            if (! any) checkpoint();
            any = true;
            Mark m;
            m.id = song.newId();
            m.tick = from;
            m.type = Mark::Type::Slur;
            m.value = to - from;
            song.tracks[(size_t) ti].marks.push_back (m);
            song.tracks[(size_t) ti].sortMarks();
        }
    }
    if (any)
        notifyChanged();
    return any;
}

uint32_t Project::addMark (int trackIndex, Mark::Type type, int tick, int value)
{
    if (trackIndex < 0 || trackIndex >= (int) song.tracks.size())
        return 0;
    checkpoint();
    auto& t = song.tracks[(size_t) trackIndex];
    // Una dinámica (o un Ped./*) por sitio: la nueva sustituye a la que hubiera en ese mismo tick
    t.marks.erase (std::remove_if (t.marks.begin(), t.marks.end(), [&] (const Mark& m)
    {
        const bool samePedalKind = (m.type == Mark::Type::PedalDown || m.type == Mark::Type::PedalUp)
                                && (type == Mark::Type::PedalDown || type == Mark::Type::PedalUp);
        return m.tick == tick && (m.type == type || samePedalKind);
    }), t.marks.end());
    Mark m;
    m.id = song.newId();
    m.tick = juce::jmax (0, tick);
    m.type = type;
    m.value = value;
    t.marks.push_back (m);
    t.sortMarks();
    notifyChanged();
    return m.id;
}

Mark* Project::findMark (int trackIndex, uint32_t markId)
{
    if (trackIndex < 0 || trackIndex >= (int) song.tracks.size())
        return nullptr;
    for (auto& m : song.tracks[(size_t) trackIndex].marks)
        if (m.id == markId)
            return &m;
    return nullptr;
}

void Project::removeMark (int trackIndex, uint32_t markId)
{
    if (findMark (trackIndex, markId) == nullptr)
        return;
    checkpoint();
    auto& v = song.tracks[(size_t) trackIndex].marks;
    v.erase (std::remove_if (v.begin(), v.end(), [&] (const Mark& m) { return m.id == markId; }), v.end());
    notifyChanged();
}

namespace
{
/** Que el símbolo mande o solo represente, sin que nada suene distinto: las notas de su pista (y las de las
    pistas que siguen sus dinámicas: la otra mano del piano) guardan el matiz que haga falta. */
void setEffectKeepingSound (Song& song, int trackIndex, Mark& m, bool effect)
{
    const uint32_t lead = song.tracks[(size_t) trackIndex].id;
    std::vector<std::pair<Track*, std::vector<int>>> before;
    for (size_t i = 0; i < song.tracks.size(); ++i)
        if ((int) i == trackIndex || (lead != 0 && song.tracks[i].dynamicsOf == lead))
            before.push_back ({ &song.tracks[i], dynamicsFromPlaying::sounding (song, song.tracks[i]) });
    m.showOnly = ! effect;
    for (auto& [t, v] : before)
        dynamicsFromPlaying::keepSounding (song, *t, v);
}
}

void Project::changeMark (int trackIndex, uint32_t markId, Mark::Type type, int value)
{
    auto* m = findMark (trackIndex, markId);
    if (m == nullptr || (m->type == type && m->value == value))
        return;
    checkpoint();
    m = findMark (trackIndex, markId); // checkpoint copia la canción: volver a buscar
    if (m->showOnly)
        setEffectKeepingSound (song, trackIndex, *m, true); // solo representaba: al cambiarlo pasa a mandar (el cambio se oye)
    m->extra = false; // (tocada a mano: ya es de la partitura)
    m->type = type;
    m->value = value;
    notifyChanged();
}

void Project::setMarkEffect (int trackIndex, uint32_t markId, bool effect)
{
    auto* m = findMark (trackIndex, markId);
    if (m == nullptr || m->showOnly == ! effect || m->type == Mark::Type::Slur
        || m->type == Mark::Type::PedalDown || m->type == Mark::Type::PedalUp)
        return;
    checkpoint();
    m = findMark (trackIndex, markId);
    setEffectKeepingSound (song, trackIndex, *m, effect);
    notifyChanged();
}

void Project::setTempoMarkEffect (uint32_t markId, bool effect)
{
    for (auto& m : song.tempoMarks)
        if (m.id == markId && m.showOnly == effect && m.kind != (int) agogics::Mark::Fermata && m.kind != (int) agogics::Mark::ATempo)
        {
            checkpoint();
            tempoFromPlaying::setEffect (song, markId, effect);
            notifyChanged();
            return;
        }
}

void Project::changeTempoMark (uint32_t markId, int dir)
{
    for (size_t i = 0; i < song.tempoMarks.size(); ++i)
    {
        if (song.tempoMarks[i].id != markId)
            continue;
        const int kind = song.tempoMarks[i].kind;
        if (kind != (int) agogics::Mark::Tempo && kind != (int) agogics::Mark::Rit && kind != (int) agogics::Mark::Accel)
            return;
        checkpoint();
        // Cambiarlo es hacer que mande (sin que nada suene distinto por eso); luego, el cambio
        if (song.tempoMarks[i].showOnly)
            tempoFromPlaying::setEffect (song, markId, true);
        auto& m = song.tempoMarks[i];
        if (kind == (int) agogics::Mark::Tempo)
            m.bpm = juce::jlimit (10.0, 400.0, (double) juce::roundToInt (m.bpm) + dir);
        else
            m.amount = juce::jlimit (0.2, 3.0, m.amount + 0.02 * dir);
        tempoFromPlaying::rebuild (song);
        notifyChanged();
        return;
    }
}

uint32_t Project::setProgramAt (int trackIndex, int tick, int program)
{
    if (trackIndex < 0 || trackIndex >= (int) song.tracks.size())
        return 0;
    checkpoint();
    auto& t = song.tracks[(size_t) trackIndex];
    t.events.erase (std::remove_if (t.events.begin(), t.events.end(), [&] (const MidiEvent& e)
                                    { return e.tick == tick && e.type == MidiEvent::Type::ProgramChange; }), t.events.end());
    MidiEvent e;
    e.id = song.newId();
    e.tick = juce::jmax (0, tick);
    e.type = MidiEvent::Type::ProgramChange;
    e.data1 = juce::jlimit (0, 127, program);
    t.events.push_back (e);
    t.sortEvents();
    notifyChanged();
    return e.id;
}

void Project::removeEvent (int trackIndex, uint32_t eventId)
{
    if (trackIndex < 0 || trackIndex >= (int) song.tracks.size())
        return;
    checkpoint();
    auto& v = song.tracks[(size_t) trackIndex].events;
    v.erase (std::remove_if (v.begin(), v.end(), [&] (const MidiEvent& e) { return e.id == eventId; }), v.end());
    notifyChanged();
}

int Project::programAt (int trackIndex, int tick) const
{
    if (trackIndex < 0 || trackIndex >= (int) song.tracks.size())
        return 0;
    const auto& t = song.tracks[(size_t) trackIndex];
    int p = juce::jmax (0, t.program);
    for (auto& e : t.events)
    {
        if (e.tick > tick) break;
        if (e.type == MidiEvent::Type::ProgramChange) p = e.data1;
    }
    return p;
}

void Project::setBarline (int measure, Barline type)
{
    checkpoint();
    if (type == Barline::Single) song.barlines.erase (measure);
    else                          song.barlines[juce::jmax (0, measure)] = type;
    notifyChanged();
}

void Project::setTimeSignature (int num, int den)
{
    checkpoint();
    song.timeSigNum = juce::jlimit (1, 32, num);
    song.timeSigDen = den;
    notifyChanged();
}

void Project::setMeterAt (int measure, TimeSig ts)
{
    ts.num = juce::jlimit (1, 32, ts.num);
    ts.den = juce::jlimit (1, 32, ts.den);
    if (measure <= 0)
    {
        setTimeSignature (ts.num, ts.den);
        return;
    }
    checkpoint();
    song.meterChanges.erase (measure);
    if (song.timeSigAt (measure) != ts)
        song.meterChanges[measure] = ts;
    // Un cambio igual al compás anterior sobra
    if (auto next = song.meterChanges.upper_bound (measure); next != song.meterChanges.end() && song.timeSigAt (next->first - 1) == next->second)
        song.meterChanges.erase (next);
    notifyChanged();
}

void Project::removeMeterChange (int measure)
{
    if (song.meterChanges.count (measure) == 0)
        return;
    checkpoint();
    song.meterChanges.erase (measure);
    notifyChanged();
}

int Project::meterSegmentStart (int measure) const
{
    int start = 0;
    for (auto& [m, ts] : song.meterChanges)
        if (m <= measure) start = m;
    return start;
}

int Project::clefSegmentStart (int trackIndex, int staff, int measure) const
{
    if (trackIndex < 0 || trackIndex >= (int) song.tracks.size())
        return -1;
    int start = -1;
    for (auto& c : song.tracks[(size_t) trackIndex].clefChanges)
        if (c.staff == staff && c.measure <= measure) start = c.measure;
    return start;
}

void Project::setKeySignature (int fifths)
{
    checkpoint();
    song.keyFifths = juce::jlimit (-7, 7, fifths);
    notifyChanged();
}

void Project::setTempo (double bpm)
{
    checkpoint();
    song.tempo = juce::jlimit (10.0, 400.0, bpm);
    notifyChanged();
}

void Project::setTempoAt (int tick, double bpm)
{
    bpm = juce::jlimit (10.0, 400.0, bpm);
    checkpoint();
    if (tick <= 0)
        song.tempo = bpm;
    else
    {
        song.tempoChanges.erase (tick);
        if (std::abs (song.tempoAt (tick) - bpm) > 0.01)
            song.tempoChanges[tick] = { bpm, true };
    }
    // Un cambio que ya no cambia nada (igual que el de antes), fuera
    double before = song.tempo;
    for (auto it = song.tempoChanges.begin(); it != song.tempoChanges.end();)
    {
        if (std::abs (it->second.bpm - before) < 0.01) it = song.tempoChanges.erase (it);
        else { before = it->second.bpm; ++it; }
    }
    notifyChanged();
}

void Project::removeTempoChange (int tick)
{
    if (song.tempoChanges.count (tick) == 0) return;
    checkpoint();
    song.tempoChanges.erase (tick);
    notifyChanged();
}

std::vector<Note*> Project::notesInScope (Scope scope)
{
    std::vector<Note*> result;
    for (int i = 0; i < (int) song.tracks.size(); ++i)
    {
        auto& t = song.tracks[(size_t) i];
        if (scope == Scope::CurrentTrack && i != currentTrack)
            continue;
        for (auto& n : t.notes)
            if (scope != Scope::Selection || selection.count (n.id) > 0)
                result.push_back (&n);
    }
    return result;
}

void Project::scaleVelocity (Scope scope, int percent, int add)
{
    checkpoint();
    for (auto* n : notesInScope (scope))
        n->velocity = juce::jlimit (1, 127, n->velocity * percent / 100 + add);
    notifyChanged();
}

void Project::transpose (Scope scope, int semitones)
{
    checkpoint();
    for (auto* n : notesInScope (scope))
    {
        n->pitch = juce::jlimit (0, 127, n->pitch + semitones);
        n->spelling = 0;
    }
    for (auto& t : song.tracks) t.sortNotes();
    notifyChanged();
}

void Project::quantize (Scope scope, int grid, bool starts, bool durations)
{
    if (grid <= 0)
        return;
    checkpoint();
    for (auto* n : notesInScope (scope))
    {
        if (starts)
            n->start = (int) std::lround ((double) n->start / grid) * grid;
        if (durations)
            n->length = juce::jmax (grid, (int) std::lround ((double) n->length / grid) * grid);
    }
    for (auto& t : song.tracks) t.sortNotes();
    notifyChanged();
}

//==============================================================================
void Project::addTrack()
{
    insertTrack ("Pista " + juce::String ((int) song.tracks.size() + 1), Clef::Treble, (int) song.tracks.size());
}

void Project::insertTrack (const juce::String& name, Clef clef, int position)
{
    checkpoint();
    auto& added = song.addTrack (name, clef);
    Track t = added;
    song.tracks.pop_back();
    position = juce::jlimit (0, (int) song.tracks.size(), position);
    song.tracks.insert (song.tracks.begin() + position, std::move (t));
    currentTrack = position;
    dirty = true;
    structureChanged();
}

void Project::moveSelectionToNewTracks()
{
    // Una pista nueva por cada pista de la que vienen notas seleccionadas, al final y en el mismo
    // orden, con la configuración de su pista de origen (clave, instrumento, canal, volumen, efectos...)
    const int count = (int) song.tracks.size();
    int firstNew = -1;
    for (int src = 0; src < count; ++src)
    {
        auto& from = song.tracks[(size_t) src];
        std::vector<Note> moved;
        for (auto it = from.notes.begin(); it != from.notes.end();)
            if (selection.count (it->id) > 0) { moved.push_back (*it); it = from.notes.erase (it); }
            else ++it;
        std::vector<Mark> movedMarks;
        for (auto it = from.marks.begin(); it != from.marks.end();)
            if (selection.count (it->id) > 0) { movedMarks.push_back (*it); it = from.marks.erase (it); }
            else ++it;
        if (moved.empty() && movedMarks.empty())
            continue;
        Track nt = from;
        nt.id = song.newId();
        nt.notes = std::move (moved);
        nt.events.clear();
        nt.marks = std::move (movedMarks);
        nt.lyrics.clear();
        song.tracks.push_back (std::move (nt));
        if (firstNew < 0) firstNew = (int) song.tracks.size() - 1;
    }
    if (firstNew >= 0)
        currentTrack = firstNew;
    dirty = true;
    structureChanged();
}

void Project::duplicateTrack (int index, int position)
{
    if (index < 0 || index >= (int) song.tracks.size())
        return;
    checkpoint();
    Track t = song.tracks[(size_t) index];
    t.id = song.newId();
    t.midiInputs.clear(); // (su teclado sigue siendo de la primera)
    for (auto& n : t.notes) n.id = song.newId();
    for (auto& m : t.marks) m.id = song.newId();
    if (! t.name.endsWith (" (2)"))
        t.name << " (2)";
    position = juce::jlimit (0, (int) song.tracks.size(), position);
    song.tracks.insert (song.tracks.begin() + position, std::move (t));
    currentTrack = position;
    clearSelection();
    dirty = true;
    structureChanged();
}

void Project::removeCurrentTrack()
{
    deleteTrack (currentTrack);
}

void Project::deleteTrack (int index)
{
    if (song.tracks.size() <= 1 || index < 0 || index >= (int) song.tracks.size())
        return;
    checkpoint();
    song.tracks.erase (song.tracks.begin() + index);
    currentTrack = juce::jlimit (0, (int) song.tracks.size() - 1, currentTrack);
    clearSelection();
    dirty = true;
    structureChanged();
}

void Project::moveTrack (int from, int to)
{
    const int n = (int) song.tracks.size();
    if (from < 0 || from >= n || to < 0 || to >= n || from == to)
        return;
    checkpoint();
    auto t = std::move (song.tracks[(size_t) from]);
    song.tracks.erase (song.tracks.begin() + from);
    song.tracks.insert (song.tracks.begin() + to, std::move (t));
    currentTrack = to;
    dirty = true;
    structureChanged();
}

void Project::copyTrack (int index)
{
    if (index < 0 || index >= (int) song.tracks.size())
        return;
    checkpoint();
    Track copy = song.tracks[(size_t) index];
    copy.id = song.newId();
    copy.name << txt (" (copia)");
    copy.pluginXml.clear();
    copy.pluginState.reset();
    copy.inserts.clear();
    for (auto& n : copy.notes) n.id = song.newId();
    for (auto& e : copy.events) e.id = song.newId();
    song.tracks.insert (song.tracks.begin() + index + 1, std::move (copy));
    currentTrack = index + 1;
    dirty = true;
    structureChanged();
}

void Project::combineTracks (int source, int destination) { joinTracks ({ source }, destination); }

void Project::joinTracks (std::vector<int> sources, int destination)
{
    const int n = (int) song.tracks.size();
    sources.erase (std::remove_if (sources.begin(), sources.end(), [&] (int s) { return s < 0 || s >= n || s == destination; }), sources.end());
    if (sources.empty() || destination < 0 || destination >= n)
        return;
    checkpoint();
    auto dst = song.tracks[(size_t) destination];
    std::set<uint32_t> gone;
    std::vector<const Track*> others;
    for (int s : sources)
    {
        others.push_back (&song.tracks[(size_t) s]);
        gone.insert (others.back()->id);
    }
    const auto alone = dst.percussion != 0 ? percussion::piecesIn (dst) : std::vector<int>();
    percussion::join (song, dst, others, [this] { return song.newId(); });
    if (alone.size() == 1 && dst.name == percussion::pieceName (alone[0], validDrumKit (dst.program)) && percussion::piecesIn (dst).size() > 1)
        dst.name = txt ("Percusión"); // (se llamaba como su único instrumento, y ya no lo es)
    if (dst.clef != Clef::Grand && dst.percussion == 0)
    {
        int lo = 127, hi = 0;
        for (auto& note : dst.notes) { lo = std::min (lo, note.pitch); hi = std::max (hi, note.pitch); }
        if (lo < 55 && hi > 67) dst.clef = Clef::Grand;
    }
    const auto id = dst.id;
    song.tracks[(size_t) destination] = std::move (dst);
    song.tracks.erase (std::remove_if (song.tracks.begin(), song.tracks.end(), [&gone] (const Track& t) { return gone.count (t.id) > 0; }), song.tracks.end());
    for (auto& t : song.tracks)
        if (gone.count (t.dynamicsOf) > 0) t.dynamicsOf = t.id == id ? 0 : id;
    currentTrack = song.indexOfTrack (id);
    clearSelection();
    dirty = true;
    structureChanged();
}

std::vector<uint32_t> Project::splitPercussion (int index)
{
    if (index < 0 || index >= (int) song.tracks.size() || song.tracks[(size_t) index].percussion == 0
        || percussion::piecesIn (song.tracks[(size_t) index]).size() < 2)
        return {};
    checkpoint();
    auto parts = percussion::split (song, song.tracks[(size_t) index], [this] { return song.newId(); });
    std::vector<uint32_t> ids;
    for (auto& p : parts) ids.push_back (p.id);
    song.tracks.erase (song.tracks.begin() + index);
    song.tracks.insert (song.tracks.begin() + index, std::make_move_iterator (parts.begin()), std::make_move_iterator (parts.end()));
    currentTrack = index;
    clearSelection();
    dirty = true;
    structureChanged();
    return ids;
}

void Project::setTrackChannel (Track& t, int channel)
{
    const bool was = t.channel == 10, now = channel == 10;
    t.channel = channel;
    if (now && ! was && t.percussion == 0) percussion::adopt (t);
    else if (was && ! now)                 t.percussion = 0; // vuelve a la clave que tenía
}

void Project::rechannelTrack (int index, int channel)
{
    if (index < 0 || index >= (int) song.tracks.size())
        return;
    checkpoint();
    setTrackChannel (song.tracks[(size_t) index], juce::jlimit (1, 16, channel));
    dirty = true;
    structureChanged(); // (al entrar o salir del 10 cambia su pentagrama)
}

void Project::splitByPitch (int index, int splitPitch)
{
    if (index < 0 || index >= (int) song.tracks.size())
        return;
    checkpoint();
    Track low = song.tracks[(size_t) index];
    low.id = song.newId();
    low.name << txt (" (graves)");
    low.clef = Clef::Bass;
    low.pluginXml.clear();
    low.pluginState.reset();
    low.inserts.clear();
    low.events.clear();
    low.notes.clear();

    auto& high = song.tracks[(size_t) index];
    for (auto it = high.notes.begin(); it != high.notes.end();)
    {
        if (it->pitch < splitPitch) { low.notes.push_back (*it); it = high.notes.erase (it); }
        else ++it;
    }
    if (high.clef == Clef::Grand)
        high.clef = Clef::Treble;
    song.tracks.insert (song.tracks.begin() + index + 1, std::move (low));
    clearSelection();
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
