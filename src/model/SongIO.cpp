// SongIO.cpp
#include "SongIO.h"
#include <juce_audio_basics/juce_audio_basics.h>
#include <map>

namespace ss::io
{
static const char* kRootTag = "ScoreSession";

bool saveProject (const Song& song, const juce::File& file, juce::String& error)
{
    juce::XmlElement root (kRootTag);
    root.setAttribute ("version", 1);
    root.setAttribute ("tempo", song.tempo);
    root.setAttribute ("timeSigNum", song.timeSigNum);
    root.setAttribute ("timeSigDen", song.timeSigDen);
    root.setAttribute ("keyFifths", song.keyFifths);
    root.setAttribute ("ppq", kPPQ);

    for (auto& t : song.tracks)
    {
        auto* xt = root.createNewChildElement ("Track");
        xt->setAttribute ("id", (int) t.id);
        xt->setAttribute ("name", t.name);
        xt->setAttribute ("clef", (int) t.clef);
        xt->setAttribute ("channel", t.channel);
        xt->setAttribute ("volume", t.volume);
        xt->setAttribute ("pan", t.pan);
        xt->setAttribute ("mute", t.mute);
        xt->setAttribute ("solo", t.solo);

        if (t.pluginXml.isNotEmpty())
        {
            auto* inst = xt->createNewChildElement ("Instrument");
            if (auto desc = juce::parseXML (t.pluginXml))
                inst->addChildElement (desc.release());
            inst->createNewChildElement ("State")->addTextElement (t.pluginState.toBase64Encoding());
        }

        for (auto& n : t.notes)
        {
            auto* xn = xt->createNewChildElement ("N");
            xn->setAttribute ("s", n.start);
            xn->setAttribute ("l", n.length);
            xn->setAttribute ("p", n.pitch);
            xn->setAttribute ("v", n.velocity);
            if (n.spelling != 0)
                xn->setAttribute ("sp", n.spelling);
        }
    }

    if (! root.writeTo (file))
    {
        error = "No se pudo escribir " + file.getFullPathName();
        return false;
    }
    return true;
}

bool loadProject (const juce::File& file, Song& song, juce::String& error)
{
    auto root = juce::parseXML (file);
    if (root == nullptr || ! root->hasTagName (kRootTag))
    {
        error = txt ("El archivo no es un proyecto válido.");
        return false;
    }

    Song s;
    s.tempo = root->getDoubleAttribute ("tempo", 100.0);
    s.timeSigNum = root->getIntAttribute ("timeSigNum", 4);
    s.timeSigDen = root->getIntAttribute ("timeSigDen", 4);
    s.keyFifths = root->getIntAttribute ("keyFifths", 0);
    const double scale = (double) kPPQ / root->getIntAttribute ("ppq", kPPQ);

    uint32_t maxId = 0;
    for (auto* xt : root->getChildWithTagNameIterator ("Track"))
        maxId = std::max (maxId, (uint32_t) xt->getIntAttribute ("id"));
    s.nextId = maxId + 1;

    for (auto* xt : root->getChildWithTagNameIterator ("Track"))
    {
        Track t;
        t.id = (uint32_t) xt->getIntAttribute ("id");
        if (t.id == 0) t.id = s.newId();
        t.name = xt->getStringAttribute ("name", "Pista");
        t.clef = (Clef) juce::jlimit (0, 2, xt->getIntAttribute ("clef", 0));
        t.channel = juce::jlimit (1, 16, xt->getIntAttribute ("channel", 1));
        t.volume = (float) xt->getDoubleAttribute ("volume", 0.8);
        t.pan = (float) xt->getDoubleAttribute ("pan", 0.0);
        t.mute = xt->getBoolAttribute ("mute");
        t.solo = xt->getBoolAttribute ("solo");

        if (auto* inst = xt->getChildByName ("Instrument"))
        {
            if (auto* desc = inst->getChildByName ("PLUGIN"))
                t.pluginXml = desc->toString();
            if (auto* st = inst->getChildByName ("State"))
                t.pluginState.fromBase64Encoding (st->getAllSubText().trim());
        }

        for (auto* xn : xt->getChildWithTagNameIterator ("N"))
        {
            Note n;
            n.id = s.newId();
            n.start = juce::roundToInt (xn->getIntAttribute ("s") * scale);
            n.length = juce::jmax (1, juce::roundToInt (xn->getIntAttribute ("l", kPPQ) * scale));
            n.pitch = juce::jlimit (0, 127, xn->getIntAttribute ("p", 60));
            n.velocity = juce::jlimit (1, 127, xn->getIntAttribute ("v", 90));
            n.spelling = xn->getIntAttribute ("sp", 0);
            t.notes.push_back (n);
        }
        t.sortNotes();
        s.tracks.push_back (std::move (t));
    }

    song = std::move (s);
    return true;
}

//==============================================================================
bool exportMidi (const Song& song, const juce::File& file, juce::String& error)
{
    juce::MidiFile midi;
    midi.setTicksPerQuarterNote (kPPQ);

    juce::MidiMessageSequence conductor;
    conductor.addEvent (juce::MidiMessage::tempoMetaEvent (juce::roundToInt (60000000.0 / song.tempo)), 0);
    conductor.addEvent (juce::MidiMessage::timeSignatureMetaEvent (song.timeSigNum, song.timeSigDen), 0);
    conductor.addEvent (juce::MidiMessage::keySignatureMetaEvent (song.keyFifths, false), 0);
    midi.addTrack (conductor);

    for (auto& t : song.tracks)
    {
        juce::MidiMessageSequence seq;
        seq.addEvent (juce::MidiMessage::textMetaEvent (3, t.name), 0);
        for (auto& n : t.notes)
        {
            seq.addEvent (juce::MidiMessage::noteOn (t.channel, n.pitch, (juce::uint8) n.velocity), n.start);
            seq.addEvent (juce::MidiMessage::noteOff (t.channel, n.pitch), n.end());
        }
        seq.updateMatchedPairs();
        midi.addTrack (seq);
    }

    file.deleteFile();
    juce::FileOutputStream out (file);
    if (! out.openedOk() || ! midi.writeTo (out, 1))
    {
        error = "No se pudo escribir " + file.getFullPathName();
        return false;
    }
    return true;
}

Clef guessClef (const std::vector<Note>& notes)
{
    if (notes.empty())
        return Clef::Treble;

    int lo = 127, hi = 0;
    long sum = 0;
    for (auto& n : notes)
    {
        lo = std::min (lo, n.pitch);
        hi = std::max (hi, n.pitch);
        sum += n.pitch;
    }
    if (lo < 55 && hi > 67)
        return Clef::Grand;
    return (sum / (long) notes.size()) < 60 ? Clef::Bass : Clef::Treble;
}

bool importMidi (const juce::File& file, Song& song, juce::String& error)
{
    juce::FileInputStream in (file);
    juce::MidiFile midi;
    if (! in.openedOk() || ! midi.readFrom (in))
    {
        error = "No se pudo leer el archivo MIDI.";
        return false;
    }

    const short format = midi.getTimeFormat();
    if (format <= 0)
    {
        error = txt ("Este archivo MIDI usa tiempo SMPTE, que todavía no está soportado.");
        return false;
    }
    const double scale = (double) kPPQ / format;

    Song s;
    bool haveTempo = false, haveTimeSig = false, haveKey = false;

    for (int i = 0; i < midi.getNumTracks(); ++i)
    {
        juce::MidiMessageSequence seq (*midi.getTrack (i));
        seq.updateMatchedPairs();

        juce::String name;
        std::map<int, std::vector<Note>> byChannel;

        for (int e = 0; e < seq.getNumEvents(); ++e)
        {
            const auto& m = seq.getEventPointer (e)->message;
            const double time = m.getTimeStamp();

            if (m.isTempoMetaEvent() && ! haveTempo)
            {
                s.tempo = 60.0 / m.getTempoSecondsPerQuarterNote();
                haveTempo = true;
            }
            else if (m.isTimeSignatureMetaEvent() && ! haveTimeSig)
            {
                m.getTimeSignatureInfo (s.timeSigNum, s.timeSigDen);
                haveTimeSig = true;
            }
            else if (m.isKeySignatureMetaEvent() && ! haveKey)
            {
                s.keyFifths = juce::jlimit (-7, 7, m.getKeySignatureNumberOfSharpsOrFlats());
                haveKey = true;
            }
            else if (m.isTrackNameEvent() && name.isEmpty())
            {
                name = m.getTextFromTextMetaEvent();
            }
            else if (m.isNoteOn())
            {
                const double off = seq.getTimeOfMatchingKeyUp (e);
                Note n;
                n.id = 0;
                n.start = juce::roundToInt (time * scale);
                n.length = juce::jmax (1, juce::roundToInt ((off > time ? off - time : format / 4.0) * scale));
                n.pitch = m.getNoteNumber();
                n.velocity = m.getVelocity();
                byChannel[m.getChannel()].push_back (n);
            }
        }

        for (auto& [channel, notes] : byChannel)
        {
            juce::String trackName = name.isNotEmpty() ? name : "Pista " + juce::String ((int) s.tracks.size() + 1);
            if (byChannel.size() > 1)
                trackName << " (canal " << channel << ")";

            auto& t = s.addTrack (trackName, guessClef (notes));
            t.channel = channel;
            for (auto& n : notes)
            {
                n.id = s.newId();
                t.notes.push_back (n);
            }
            t.sortNotes();
        }
    }

    if (s.tracks.empty())
        s.addTrack ("Pista 1", Clef::Treble);

    song = std::move (s);
    return true;
}
} // namespace ss::io
