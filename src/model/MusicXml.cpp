// MusicXml.cpp
#include "MusicXml.h"
#include "SongIO.h"
#include "../audio/SynthPatch.h"
#include <map>

namespace ss::io
{
namespace
{
std::unique_ptr<juce::XmlElement> readScore (const juce::File& file, juce::String& error)
{
    juce::String text;
    if (file.hasFileExtension ("mxl"))
    {
        // Comprimido: el archivo principal lo dice META-INF/container.xml
        juce::ZipFile zip (file);
        juce::String main;
        if (auto* c = zip.getEntry ("META-INF/container.xml"))
            if (std::unique_ptr<juce::InputStream> in (zip.createStreamForEntry (*c)); in != nullptr)
                if (auto x = juce::XmlDocument::parse (in->readEntireStreamAsString()))
                    if (auto* rf = x->getChildByName ("rootfiles"))
                        if (auto* r = rf->getChildByName ("rootfile"))
                            main = r->getStringAttribute ("full-path");
        for (int i = 0; main.isEmpty() && i < zip.getNumEntries(); ++i)
        {
            const auto n = zip.getEntry (i)->filename;
            if (! n.startsWith ("META-INF") && (n.endsWithIgnoreCase (".xml") || n.endsWithIgnoreCase (".musicxml")))
                main = n;
        }
        if (auto* e = zip.getEntry (main))
            if (std::unique_ptr<juce::InputStream> in (zip.createStreamForEntry (*e)); in != nullptr)
                text = in->readEntireStreamAsString();
        if (text.isEmpty())
        {
            error = txt ("El archivo .mxl no contiene una partitura MusicXML.");
            return {};
        }
    }
    else
        text = file.loadFileAsString();
    auto doc = juce::XmlDocument::parse (text);
    if (doc == nullptr)
    {
        error = txt ("No es un archivo MusicXML válido.");
        return {};
    }
    if (doc->hasTagName ("score-timewise"))
    {
        error = txt ("Este MusicXML está «por tiempos» (score-timewise), un formato muy poco usado que todavía no se puede abrir. "
                     "Ábrelo en MuseScore y expórtalo de nuevo como MusicXML.");
        return {};
    }
    if (! doc->hasTagName ("score-partwise"))
    {
        error = txt ("No es una partitura MusicXML.");
        return {};
    }
    return doc;
}

int stepSemitone (const juce::String& step)
{
    switch (step.toUpperCase()[0])
    {
        case 'C': return 0; case 'D': return 2; case 'E': return 4; case 'F': return 5;
        case 'G': return 7; case 'A': return 9; case 'B': return 11; default: return 0;
    }
}

Clef clefFrom (const juce::XmlElement& c)
{
    const auto sign = c.getChildElementAllSubText ("sign", "G");
    const int line = c.getChildElementAllSubText ("line", "0").getIntValue();
    const int oct = c.getChildElementAllSubText ("clef-octave-change", "0").getIntValue();
    if (sign == "F") return oct > 0 ? Clef::Bass8va : oct < 0 ? Clef::Bass8vb : Clef::Bass;
    if (sign == "C") return line == 4 ? Clef::Tenor : Clef::Alto;
    return oct > 0 ? Clef::Treble8va : oct < 0 ? Clef::Treble8vb : Clef::Treble;
}

int dynamicIndex (const juce::String& tag)
{
    for (int i = 0; i < kNumDynamics; ++i)
        if (tag == kDynamics[i].name) return i;
    if (tag == "sf" || tag == "sfz" || tag == "fz" || tag == "sffz") return 5;
    if (tag == "fp") return 5;
    return -1;
}
} // namespace

bool isMusicXmlFile (const juce::File& file)
{
    if (file.hasFileExtension ("musicxml;mxl")) return true;
    if (! file.hasFileExtension ("xml")) return false;
    const auto head = file.loadFileAsString().substring (0, 2000);
    return head.contains ("score-partwise") || head.contains ("score-timewise");
}

bool importMusicXml (const juce::File& file, Song& s, juce::String& error)
{
    auto doc = readScore (file, error);
    if (doc == nullptr) return false;

    s = Song();
    // Nombres de las partes y su instrumento MIDI
    struct PartInfo { juce::String name; int program = -1, channel = 0; };
    std::map<juce::String, PartInfo> info;
    if (auto* pl = doc->getChildByName ("part-list"))
        for (auto* sp : pl->getChildWithTagNameIterator ("score-part"))
        {
            auto& pi = info[sp->getStringAttribute ("id")];
            pi.name = sp->getChildElementAllSubText ("part-name", {}).trim();
            if (auto* mi = sp->getChildByName ("midi-instrument"))
            {
                pi.program = mi->getChildElementAllSubText ("midi-program", "0").getIntValue() - 1;
                pi.channel = mi->getChildElementAllSubText ("midi-channel", "0").getIntValue();
            }
        }

    std::vector<juce::XmlElement*> parts;
    for (auto* p : doc->getChildWithTagNameIterator ("part"))
        parts.push_back (p);
    if (parts.empty())
    {
        error = txt ("La partitura no tiene partes.");
        return false;
    }

    // 1) Compases, armadura y tempo, de la primera parte. Un primer compás incompleto (anacrusa)
    //    se coloca al final de su compás.
    int pickupShift = 0;
    {
        int divisions = 1, m = 0;
        bool keySet = false, tempoSet = false;
        struct TempoAt { int measure; double frac; double bpm; }; // frac: negras desde el principio del compás
        std::vector<TempoAt> tempos;
        for (auto* meas : parts[0]->getChildWithTagNameIterator ("measure"))
        {
            int pos = 0, maxPos = 0;
            for (auto* e : meas->getChildIterator())
            {
                if (e->hasTagName ("attributes"))
                {
                    divisions = juce::jmax (1, e->getChildElementAllSubText ("divisions", juce::String (divisions)).getIntValue());
                    if (auto* t = e->getChildByName ("time"))
                    {
                        TimeSig ts { juce::jlimit (1, 32, t->getChildElementAllSubText ("beats", "4").getIntValue()),
                                     juce::jlimit (1, 32, t->getChildElementAllSubText ("beat-type", "4").getIntValue()) };
                        if (m == 0) { s.timeSigNum = ts.num; s.timeSigDen = ts.den; }
                        else if (ts != s.timeSigAt (m)) s.meterChanges[m] = ts;
                    }
                    if (auto* k = e->getChildByName ("key"); k != nullptr && ! keySet)
                    {
                        s.keyFifths = juce::jlimit (-7, 7, k->getChildElementAllSubText ("fifths", "0").getIntValue());
                        keySet = true;
                    }
                }
                else if (e->hasTagName ("note"))
                {
                    if (e->getChildByName ("chord") == nullptr && e->getChildByName ("grace") == nullptr)
                        pos += e->getChildElementAllSubText ("duration", "0").getIntValue();
                }
                else if (e->hasTagName ("backup")) pos -= e->getChildElementAllSubText ("duration", "0").getIntValue();
                else if (e->hasTagName ("forward")) pos += e->getChildElementAllSubText ("duration", "0").getIntValue();
                else if (e->hasTagName ("direction") || e->hasTagName ("sound"))
                {
                    auto* snd = e->hasTagName ("sound") ? e : e->getChildByName ("sound");
                    if (snd != nullptr && snd->hasAttribute ("tempo"))
                    {
                        const double bpm = juce::jlimit (20.0, 400.0, snd->getDoubleAttribute ("tempo"));
                        if (! tempoSet && m == 0 && pos == 0)
                            s.tempo = bpm;
                        else
                            tempos.push_back ({ m, (double) pos / juce::jmax (1, divisions), bpm }); // cambio de tempo a mitad
                        tempoSet = true;
                    }
                }
                maxPos = juce::jmax (maxPos, pos);
            }
            if (m == 0 && meas->getStringAttribute ("implicit") == "yes")
            {
                const int len = maxPos * kPPQ / divisions;
                pickupShift = juce::jmax (0, s.measureLength (0) - len);
            }
            ++m;
        }
        // Los cambios de tempo, ya con los compases puestos (la anacrusa va al final de su compás)
        for (auto& t : tempos)
        {
            const int tick = s.measureStart (t.measure) + juce::roundToInt (t.frac * kPPQ) + (t.measure == 0 ? pickupShift : 0);
            if (tick > 0 && std::abs (s.tempoAt (tick) - t.bpm) > 0.01)
                s.tempoChanges[tick] = { t.bpm, true };
        }
    }

    // 2) Cada parte, una pista
    for (auto* part : parts)
    {
        const auto& pi = info[part->getStringAttribute ("id")];
        int staves = 1;
        Clef firstClef = Clef::Treble;
        bool clefSeen = false;
        for (auto* meas : part->getChildWithTagNameIterator ("measure"))
            for (auto* at : meas->getChildWithTagNameIterator ("attributes"))
            {
                staves = juce::jmax (staves, at->getChildElementAllSubText ("staves", "1").getIntValue());
                if (auto* c = at->getChildByName ("clef"); c != nullptr && ! clefSeen)
                {
                    firstClef = clefFrom (*c);
                    clefSeen = true;
                }
            }
        auto& t = s.addTrack (pi.name.isNotEmpty() ? pi.name : "Pista " + juce::String ((int) s.tracks.size() + 1),
                              staves >= 2 ? Clef::Grand : firstClef);
        if (pi.program >= 0) t.program = juce::jlimit (0, 127, pi.program);
        if (pi.channel >= 1 && pi.channel <= 16) t.channel = pi.channel;
        t.synthPatch = SynthPatch::generalMidiPatch().toJson();

        int divisions = 1, m = 0, lastStart = 0;
        std::map<int, size_t> tieOpen;           // altura -> nota que sigue (ligadura de unión)
        std::map<int, int> wedgeStart;           // número de regulador -> tick donde empieza
        std::map<int, Mark::Type> wedgeType;
        for (auto* meas : part->getChildWithTagNameIterator ("measure"))
        {
            const int base = s.measureStart (m) + (m == 0 ? pickupShift : 0);
            int pos = 0;
            auto tickAt = [&] (int p) { return base + (int) ((juce::int64) p * kPPQ / divisions); };
            for (auto* e : meas->getChildIterator())
            {
                if (e->hasTagName ("attributes"))
                    divisions = juce::jmax (1, e->getChildElementAllSubText ("divisions", juce::String (divisions)).getIntValue());
                else if (e->hasTagName ("backup")) pos = juce::jmax (0, pos - e->getChildElementAllSubText ("duration", "0").getIntValue());
                else if (e->hasTagName ("forward")) pos += e->getChildElementAllSubText ("duration", "0").getIntValue();
                else if (e->hasTagName ("barline"))
                {
                    const bool right = e->getStringAttribute ("location", "right") == "right";
                    const int at = right ? m + 1 : m;
                    if (auto* r = e->getChildByName ("repeat"))
                    {
                        const bool fwd = r->getStringAttribute ("direction") == "forward";
                        auto& b = s.barlines[fwd ? m : m + 1];
                        b = (fwd && b == Barline::RepeatEnd) || (! fwd && b == Barline::RepeatStart) ? Barline::RepeatBoth
                                                                                                     : fwd ? Barline::RepeatStart : Barline::RepeatEnd;
                    }
                    else if (auto* st = e->getChildByName ("bar-style"))
                    {
                        const auto style = st->getAllSubText();
                        if (style == "light-heavy") s.barlines[at] = Barline::Final;
                        else if (style == "light-light") s.barlines[at] = Barline::Double;
                        else if (style == "dashed") s.barlines[at] = Barline::Dashed;
                    }
                }
                else if (e->hasTagName ("direction"))
                {
                    const int tick = tickAt (pos + e->getChildElementAllSubText ("offset", "0").getIntValue());
                    for (auto* dt : e->getChildWithTagNameIterator ("direction-type"))
                    {
                        if (auto* d = dt->getChildByName ("dynamics"))
                            if (auto* first = d->getFirstChildElement())
                                if (const int idx = dynamicIndex (first->getTagName()); idx >= 0)
                                {
                                    Mark mk;
                                    mk.id = s.newId();
                                    mk.tick = tick;
                                    mk.type = Mark::Type::Dynamic;
                                    mk.value = idx;
                                    t.marks.push_back (mk);
                                }
                        if (auto* w = dt->getChildByName ("wedge"))
                        {
                            const auto type = w->getStringAttribute ("type");
                            const int num = w->getIntAttribute ("number", 1);
                            if (type == "crescendo" || type == "diminuendo")
                            {
                                wedgeStart[num] = tick;
                                wedgeType[num] = type == "crescendo" ? Mark::Type::Crescendo : Mark::Type::Decrescendo;
                            }
                            else if (type == "stop" && wedgeStart.count (num) > 0)
                            {
                                Mark mk;
                                mk.id = s.newId();
                                mk.tick = wedgeStart[num];
                                mk.type = wedgeType[num];
                                mk.value = juce::jmax (kPPQ / 4, tick - mk.tick);
                                t.marks.push_back (mk);
                                wedgeStart.erase (num);
                            }
                        }
                        if (auto* p = dt->getChildByName ("pedal"))
                        {
                            const auto type = p->getStringAttribute ("type");
                            if (type == "start" || type == "stop" || type == "change")
                            {
                                if (type != "start")
                                {
                                    Mark up;
                                    up.id = s.newId();
                                    up.tick = tick;
                                    up.type = Mark::Type::PedalUp;
                                    t.marks.push_back (up);
                                }
                                if (type != "stop")
                                {
                                    Mark down;
                                    down.id = s.newId();
                                    down.tick = tick + (type == "change" ? 1 : 0);
                                    down.type = Mark::Type::PedalDown;
                                    t.marks.push_back (down);
                                }
                            }
                        }
                    }
                }
                else if (e->hasTagName ("note"))
                {
                    if (e->getChildByName ("grace") != nullptr) continue;   // las notas de adorno no se importan
                    const bool chord = e->getChildByName ("chord") != nullptr;
                    const int dur = e->getChildElementAllSubText ("duration", "0").getIntValue();
                    const int start = chord ? lastStart : pos;
                    if (! chord) { lastStart = pos; pos += dur; }
                    auto* pitchEl = e->getChildByName ("pitch");
                    if (e->getChildByName ("rest") != nullptr || pitchEl == nullptr || dur <= 0)
                        continue;
                    const int alter = juce::roundToInt (pitchEl->getChildElementAllSubText ("alter", "0").getDoubleValue());
                    const int octave = pitchEl->getChildElementAllSubText ("octave", "4").getIntValue();
                    const int pitch = juce::jlimit (0, 127, (octave + 1) * 12 + stepSemitone (pitchEl->getChildElementAllSubText ("step", "C")) + alter);
                    const int tickStart = tickAt (start), tickLen = juce::jmax (1, tickAt (start + dur) - tickStart);

                    bool tieStart = false, tieStop = false;
                    for (auto* tie : e->getChildWithTagNameIterator ("tie"))
                    {
                        if (tie->getStringAttribute ("type") == "start") tieStart = true;
                        if (tie->getStringAttribute ("type") == "stop") tieStop = true;
                    }
                    // Continuación de una ligadura de unión: alarga la nota anterior
                    if (tieStop)
                        if (auto it = tieOpen.find (pitch); it != tieOpen.end() && it->second < t.notes.size())
                        {
                            auto& prev = t.notes[it->second];
                            if (prev.end() <= tickStart + 1)
                            {
                                prev.length = tickStart + tickLen - prev.start;
                                if (! tieStart) tieOpen.erase (it);
                                continue;
                            }
                        }
                    Note n;
                    n.id = s.newId();
                    n.start = tickStart;
                    n.length = tickLen;
                    n.pitch = pitch;
                    n.velocity = 90;
                    n.spelling = alter > 0 ? 1 : alter < 0 ? -1 : 0;
                    if (auto* nt = e->getChildByName ("notations"))
                        if (auto* a = nt->getChildByName ("articulations"))
                        {
                            if (a->getChildByName ("staccato")) n.articulation |= art::Staccato;
                            if (a->getChildByName ("tenuto")) n.articulation |= art::Tenuto;
                            if (a->getChildByName ("accent")) n.articulation |= art::Accent;
                            if (a->getChildByName ("strong-accent")) n.articulation |= art::Marcato;
                            if (a->getChildByName ("staccatissimo")) n.articulation |= art::Staccatissimo;
                        }
                    t.notes.push_back (n);
                    if (tieStart) tieOpen[pitch] = t.notes.size() - 1;

                    // Letra (la primera estrofa)
                    if (auto* ly = e->getChildByName ("lyric"))
                    {
                        auto text = ly->getChildElementAllSubText ("text", {}).trim();
                        const auto syl = ly->getChildElementAllSubText ("syllabic", "single");
                        if (text.isNotEmpty())
                        {
                            if (syl == "begin" || syl == "middle") text << "-";
                            t.setLyric (tickStart, text, s.newId());
                        }
                    }
                }
            }
            ++m;
        }
        t.sortNotes();
        t.sortMarks();
        chooseOctaveClefs (s, t);
    }
    return true;
}
} // namespace ss::io
