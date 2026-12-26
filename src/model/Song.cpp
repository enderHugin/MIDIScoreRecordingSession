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
    if (percussion != 0)
        return shownClef();
    if (clef == Clef::Grand)
        return staff == 0 ? Clef::Treble : Clef::Bass;
    return clef;
}

Clef Track::clefFor (int staff, int measure) const noexcept
{
    Clef c = baseClef (staff);
    if (percussion != 0)
        return c; // (sus cambios de clave esperan a que deje de serlo)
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
    if (percussion != 0 || isPercussion (c))
        return;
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

double Track::dynamicLevelAt (int tick) const noexcept
{
    // La última dinámica y el último regulador que han empezado hasta aquí (en el mismo tick, da igual
    // en qué orden se pusieran: «pp<» es pp y desde ahí el regulador)
    const Mark* lastDynamic = nullptr;
    const Mark* hairpin = nullptr;
    for (auto& m : marks)
    {
        if (m.tick > tick) break;
        if (m.type == Mark::Type::Dynamic) { if (! m.showOnly) lastDynamic = &m; } // (la que solo representa no cuenta)
        else if ((m.type == Mark::Type::Crescendo || m.type == Mark::Type::Decrescendo) && ! m.showOnly) hairpin = &m; // (el que solo representa no cuenta)
    }
    auto levelOf = [] (const Mark& m) { return (double) kDynamics[juce::jlimit (0, kNumDynamics - 1, m.value)].velocity; };
    // Manda el regulador si empezó con la última dinámica o después (si después hay otra dinámica, ya
    // ha llegado: manda ella)
    if (hairpin != nullptr && (lastDynamic == nullptr || hairpin->tick >= lastDynamic->tick))
    {
        // Desde la dinámica que había al empezar (si no hay ninguna, mf)
        int fromIndex = -1;
        for (auto& m : marks)
        {
            if (m.tick > hairpin->tick) break;
            if (m.type == Mark::Type::Dynamic && ! m.showOnly) fromIndex = juce::jlimit (0, kNumDynamics - 1, m.value);
        }
        const double from = kDynamics[fromIndex >= 0 ? fromIndex : 4].velocity;
        // Hasta la siguiente dinámica escrita (antes de que empiece otro regulador), si va en su sentido
        const bool up = hairpin->type == Mark::Type::Crescendo;
        const Mark* arrival = nullptr;
        for (auto& m : marks)
        {
            if (m.tick <= hairpin->tick) continue;
            if (m.type == Mark::Type::Dynamic) { if (! m.showOnly) arrival = &m; break; }
            if ((m.type == Mark::Type::Crescendo || m.type == Mark::Type::Decrescendo) && ! m.showOnly) break;
        }
        int rampEnd = hairpin->tick + juce::jmax (1, hairpin->value);
        double to;
        if (arrival != nullptr && (up ? levelOf (*arrival) > from : levelOf (*arrival) < from))
        {
            to = levelOf (*arrival);
            rampEnd = juce::jmin (rampEnd, arrival->tick); // si está antes de que acabe, se llega en ella
        }
        else
        {
            // Sin llegada escrita (o en sentido contrario): dos escalones
            to = kDynamics[juce::jlimit (0, kNumDynamics - 1, (fromIndex >= 0 ? fromIndex : 4) + (up ? 2 : -2))].velocity;
        }
        const double t = juce::jlimit (0.0, 1.0, (double) (tick - hairpin->tick) / juce::jmax (1, rampEnd - hairpin->tick));
        return from + (to - from) * t; // y, acabado, se queda en lo alcanzado
    }
    // (sin ninguna dinámica que mande, cada nota suena con su fuerza tal cual)
    return lastDynamic != nullptr ? levelOf (*lastDynamic) : -1.0;
}

namespace metric
{
    Settings& settings() noexcept
    {
        static Settings s;
        return s;
    }
}

bool Track::handWritten() const noexcept
{
    for (auto& n : notes)
        if (n.velocity != notes.front().velocity)
            return false;
    return true;
}

int Track::typicalVelocity() const
{
    return referenceVelocity > 0 ? referenceVelocity : deducedVelocity (false); // (la de una pista leída es mucho mayor que 127: matiz fino)
}

int Track::deducedVelocity (bool mean) const
{
    if (notes.empty())
        return 64;
    if (mean)
    {
        double sum = 0.0;
        for (auto& n : notes)
            sum += n.velocity;
        return juce::jlimit (1, 127, (int) std::lround (sum / (double) notes.size()));
    }
    std::vector<int> v;
    v.reserve (notes.size());
    for (auto& n : notes)
        v.push_back (n.velocity);
    auto mid = v.begin() + (std::ptrdiff_t) (v.size() / 2);
    std::nth_element (v.begin(), mid, v.end());
    return juce::jlimit (1, 127, *mid);
}

int Track::playedVelocity (const Note& n, double extra, int typical, int nuance, const Track* dynamics) const noexcept
{
    // La dinámica (con los reguladores) da el nivel; la fuerza de la nota lo matiza respecto a la de
    // referencia de la pista (que suena justo a la dinámica), tanto como diga la sesión
    const double level = (dynamics != nullptr ? dynamics : this)->dynamicLevelAt (n.start);
    double v = n.velocity;
    if (level >= 0.0)
    {
        if (typical <= 0)
            typical = typicalVelocity();
        const double power = juce::jlimit (0, 100, nuance) / 100.0;
        v = level * std::pow ((double) juce::jmax (1, n.velocity) / (double) juce::jmax (1, typical), power);
    }
    double factor = extra;
    // Acento y marcato: más fuerte
    if ((n.articulation & art::Marcato) != 0) factor *= 1.35;
    else if ((n.articulation & art::Accent) != 0) factor *= 1.25;
    if (level < 0.0 && juce::exactlyEqual (factor, 1.0))
        return n.velocity;
    return juce::jlimit (1, 127, (int) std::lround (v * factor));
}

bool Track::underSlur (const Note& n) const noexcept
{
    for (auto& m : marks)
    {
        if (m.tick > n.start)
            break;
        // Las notas que empiezan dentro y antes de la última (la que empieza en el final de la ligadura)
        if (m.type == Mark::Type::Slur && n.start >= m.tick && n.start < m.tick + m.value)
        {
            for (auto& o : notes)
                if (o.start > n.start && o.start <= m.tick + m.value)
                    return true;
        }
    }
    return false;
}

const Note* Track::glissTarget (const Note& n) const noexcept
{
    int nextStart = -1;
    for (auto& o : notes)
        if (o.start > n.start && (nextStart < 0 || o.start < nextStart))
            nextStart = o.start;
    if (nextStart < 0)
        return nullptr;
    const Note* best = nullptr;
    for (auto& o : notes)
        if (o.start == nextStart && (best == nullptr || std::abs (o.pitch - n.pitch) < std::abs (best->pitch - n.pitch)))
            best = &o;
    return best;
}

int Track::playedLength (const Note& n) const noexcept
{
    int len = n.soundingLength();
    const int a = n.articulation;
    if ((a & art::Staccatissimo) != 0)                         len = juce::jmin (len, n.length / 4);
    else if ((a & art::Staccato) != 0 && (a & art::Tenuto) != 0) len = n.length * 3 / 4;   // portato
    else if ((a & art::Staccato) != 0)                         len = juce::jmin (len, n.length / 2);
    else if ((a & art::Marcato) != 0)                          len = juce::jmin (len, n.length * 3 / 4);
    else if ((a & art::Tenuto) != 0)                           len = n.length;
    if (n.gliss)
        len = n.length; // el deslizamiento llega hasta la nota siguiente
    else if (a == 0 && underSlur (n))
        len = n.length + juce::jmin (20, n.length / 8); // legato: se pisa un poco con la siguiente
    return juce::jmax (1, len);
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

std::vector<int> Track::onsetTicks() const
{
    std::vector<int> out;
    out.reserve (notes.size());
    for (auto& n : notes)
        out.push_back (n.start);
    std::sort (out.begin(), out.end());
    out.erase (std::unique (out.begin(), out.end()), out.end());
    return out;
}

int Track::lyricSlotOf (int tick, const std::vector<int>& onsets) noexcept
{
    if (onsets.empty())
        return juce::jmax (0, (tick + kPPQ / 2) / kPPQ);
    const auto last = onsets.back();
    if (tick > last)
        return (int) onsets.size() - 1 + juce::jmax (1, (tick - last + kPPQ / 2) / kPPQ);
    return (int) (std::lower_bound (onsets.begin(), onsets.end(), tick) - onsets.begin());
}

int Track::slotTick (int slot, const std::vector<int>& onsets) noexcept
{
    slot = juce::jmax (0, slot);
    if (onsets.empty())
        return slot * kPPQ;
    if (slot < (int) onsets.size())
        return onsets[(size_t) slot];
    return onsets.back() + (slot - (int) onsets.size() + 1) * kPPQ;
}

void Track::shiftLyrics (int fromTick, int steps, const std::function<uint32_t()>& newId)
{
    if (steps == 0)
        return;
    const auto onsets = onsetTicks();
    std::vector<Lyric> moving, staying;
    for (auto& l : lyrics)
        (l.tick >= fromTick ? moving : staying).push_back (l);
    lyrics = staying;
    for (auto& l : moving)
    {
        const int target = slotTick (lyricSlotOf (l.tick, onsets) + steps, onsets);
        if (auto* there = lyricAt (target))
        {
            auto joined = there->text;
            if (joined.endsWithChar ('-'))
                joined = joined.dropLastCharacters (1);
            setLyric (target, joined + juce::String::fromUTF8 ("\xe2\x80\xbf") + l.text, newId());
        }
        else
            setLyric (target, l.text, newId());
    }
}

void Track::deleteLyricRipple (int tick, const std::function<uint32_t()>& newId)
{
    const auto onsets = onsetTicks();
    const int slot = lyricSlotOf (tick, onsets);
    setLyric (tick, {}, 0);
    shiftLyrics (slotTick (slot + 1, onsets), -1, newId);
}

void Track::placeLyrics (int fromTick, const juce::StringArray& syllables, bool replace, const std::function<uint32_t()>& newId)
{
    const auto onsets = onsetTicks();
    const int first = lyricSlotOf (fromTick, onsets);
    const int start = slotTick (first, onsets);
    if (replace)
        lyrics.erase (std::remove_if (lyrics.begin(), lyrics.end(), [start] (const Lyric& l) { return l.tick >= start; }), lyrics.end());
    else
        shiftLyrics (start, syllables.size(), newId);
    for (int i = 0; i < syllables.size(); ++i)
        if (syllables[i].isNotEmpty())
            setLyric (slotTick (first + i, onsets), syllables[i], newId());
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
            end = std::max (end, mk.tick + (mk.spans() ? mk.value : 0));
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
double Song::secondsAt (int tick) const noexcept
{
    double seconds = 0.0, bpm = tempo;
    int from = 0;
    for (auto& [t, c] : tempoChanges)
    {
        if (t >= tick) break;
        seconds += (t - from) * 60.0 / (bpm * kPPQ);
        from = t;
        bpm = c.bpm;
    }
    return seconds + (tick - from) * 60.0 / (bpm * kPPQ);
}

double RenderedSound::sampleAt (double tick) const noexcept
{
    if (ticks.empty())
        return 0.0;
    auto it = std::upper_bound (ticks.begin(), ticks.end(), tick);
    if (it == ticks.begin())
    {
        // Antes de empezar (la cuenta previa): al ritmo del primer bloque
        const double step = ticks.size() > 1 ? ticks[1] - ticks[0] : 0.0;
        return step > 0 ? (tick - ticks[0]) / step * block : 0.0;
    }
    const auto i = (size_t) (it - ticks.begin()) - 1;
    const double a = ticks[i], b = i + 1 < ticks.size() ? ticks[i + 1] : a;
    const double frac = b > a ? (tick - a) / (b - a) : 0.0;
    return ((double) i + juce::jlimit (0.0, 1.0, frac)) * block;
}

namespace
{
/** FNV-1a de 64 bits: rápido y estable (igual en todos los equipos). */
struct Hasher
{
    juce::uint64 h = 1469598103934665603ull;
    void bytes (const void* p, size_t n) { auto* c = (const unsigned char*) p; for (size_t i = 0; i < n; ++i) { h ^= c[i]; h *= 1099511628211ull; } }
    void i (juce::int64 v) { bytes (&v, sizeof (v)); }
    void f (double v) { i (juce::roundToInt (v * 1000.0)); } // con decimales: lo que se guarda en el archivo
    void s (const juce::String& t) { bytes (t.toRawUTF8(), t.getNumBytesAsUTF8()); i (0x5a); }
};

/** El instrumento (o efecto) de un plugin, por su nombre: la descripción guardada cambia de forma al leerla. */
juce::String pluginIdentity (const juce::String& xml)
{
    if (xml.isEmpty()) return {};
    if (auto e = juce::parseXML (xml))
        return e->getStringAttribute ("name") + "|" + e->getStringAttribute ("manufacturer") + "|" + e->getStringAttribute ("uniqueId");
    return xml;
}
} // namespace

juce::String soundSignature (const Song& song, const std::vector<uint32_t>& tracks, bool external)
{
    Hasher x;
    if (external)
    {
        x.s ("de fuera");
        for (auto& [m, b] : song.barlines) { x.i (m); x.i ((int) b); }
        for (auto& [m, ts] : song.meterChanges) { x.i (m); x.i (ts.num); x.i (ts.den); }
        x.i (song.timeSigNum); x.i (song.timeSigDen);
        for (auto id : tracks) x.i (id);
        return juce::String::toHexString ((juce::int64) x.h);
    }
    x.f (song.tempo);
    for (auto& [t, c] : song.tempoChanges) { x.i (t); x.f (c.bpm); }
    x.f (song.playbackScale);
    for (auto& [m, b] : song.barlines) { x.i (m); x.i ((int) b); }
    for (auto& [m, ts] : song.meterChanges) { x.i (m); x.i (ts.num); x.i (ts.den); }
    x.i (song.timeSigNum); x.i (song.timeSigDen);
    // Un solo en cualquier pista calla las demás (añadir pistas sin solo no cambia nada)
    for (auto& t : song.tracks)
        if (t.solo) x.i ((juce::int64) t.id);
    for (auto id : tracks)
    {
        const auto* t = song.findTrack (id);
        x.i (id);
        if (t == nullptr) { x.i (-1); continue; }
        x.i ((int) t->clef); x.i (t->channel);
        x.f (t->volume); x.f (t->pan); x.i (t->reverb); x.i (t->chorus); x.i (t->mute);
        x.s (t->midiOutput); x.i (t->program); x.i (t->bank); x.i (t->gsBankSelect);
        x.s (pluginIdentity (t->pluginXml));
        // (el sonido del sintetizador interno no cuenta: abrir el instrumento de una pista grabada ya avisa)
        auto inserts = t->inserts;
        std::sort (inserts.begin(), inserts.end(), [] (const auto& a, const auto& b) { return a.slot < b.slot; });
        for (auto& fx : inserts) { x.i (fx.slot); x.i (fx.bypass); x.s (pluginIdentity (fx.pluginXml)); }
        x.i ((juce::int64) t->notes.size());
        for (auto& n : t->notes)
        {
            x.i (n.start); x.i (n.length); x.i (n.pitch); x.i (n.velocity); x.i (n.velocityOff);
            x.i (n.fill); x.i (n.articulation); x.i (n.gliss);
        }
        x.i ((juce::int64) t->events.size());
        for (auto& e : t->events) { x.i (e.tick); x.i ((int) e.type); x.i (e.data1); x.i (e.data2); }
        for (auto& c : t->clefChanges) { x.i (c.measure); x.i ((int) c.clef); }
        for (auto& mk : t->marks)
            if (mk.type != Mark::Type::Slur)
            { x.i (mk.tick); x.i ((int) mk.type); x.i (mk.value); }
    }
    return juce::String::toHexString ((juce::int64) x.h);
}

bool Song::renderedValid() const
{
    return rendered != nullptr && ! rendered->ticks.empty() && rendered->mp3.getSize() > 0
        && (rendered->external || renderedCoversAllTracks())
        && soundSignature (*this, rendered->tracks, rendered->external) == rendered->signature;
}

bool Song::renderedCoversAllTracks() const
{
    // Las pistas que se graban (las que no van a un puerto MIDI) son justo las de lo grabado: si se ha
    // añadido o quitado una, ya no es la obra que se grabó (el orden no cuenta)
    if (rendered == nullptr)
        return false;
    std::vector<uint32_t> now, then (rendered->tracks);
    for (auto& t : tracks)
        if (! t.usesMidiOutput())
            now.push_back (t.id);
    std::sort (now.begin(), now.end());
    std::sort (then.begin(), then.end());
    return now == then;
}
//==============================================================================
metric::Kind Song::metricKindAt (int tick) const noexcept
{
    const int m = measureAt (juce::jmax (0, tick));
    const auto ts = timeSigAt (m);
    const int off = tick - measureStart (m);
    // En 6/8, 9/8, 12/8 (y 6/4...) el pulso es el grupo de tres
    const bool compound = ts.num > 3 && ts.num % 3 == 0;
    const int pulse = juce::jmax (1, ts.beat() * (compound ? 3 : 1));
    const int pulses = compound ? ts.num / 3 : ts.num;
    if (off % pulse != 0)
        return metric::Offbeat;
    const int p = off / pulse;
    if (p == 0)
        return metric::Strong;
    // La mitad del compás (4 y 8 pulsos; 6 si no es compuesto) o donde empieza el segundo grupo (5 = 3+2, 7 = 4+3)
    if (((pulses == 4 || pulses == 6 || pulses == 8) && p == pulses / 2) || (pulses == 5 && p == 3) || (pulses == 7 && p == 4))
        return metric::Semi;
    return metric::Weak;
}

bool Song::metricAccentsOn (const Track& t) const noexcept
{
    if (t.metricAccents >= 0)
        return t.metricAccents == 1;
    const int mode = metric::settings().mode;
    return mode == 2 || (mode == 1 && t.handWritten());
}

Song::PlayContext Song::playContext (const Track& t) const
{
    const Track* dynamics = nullptr;
    if (t.dynamicsOf != 0)
        for (auto& o : tracks)
            if (o.id == t.dynamicsOf && &o != &t)
                dynamics = &o;
    return { t.typicalVelocity(), metricAccentsOn (t), dynamicsNuance, dynamics };
}

int Song::playedVelocity (const Track& t, const Note& n, const PlayContext& c) const noexcept
{
    if (! c.metric)
        return t.playedVelocity (n, 1.0, c.typical, c.nuance, c.dynamics);
    const int pct = metric::settings().percent[(size_t) metricKindAt (n.start)];
    return t.playedVelocity (n, 1.0 + pct / 100.0, c.typical, c.nuance, c.dynamics);
}

} // namespace ss
