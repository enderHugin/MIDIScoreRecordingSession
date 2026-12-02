// SongIO.cpp
#include "SongIO.h"
#include <juce_audio_basics/juce_audio_basics.h>
#include <map>

namespace ss::io
{
static const char* kRootTag = "MIDIScoreRecordingSession";

juce::MidiMessage toMidiMessage (const MidiEvent& e, int channel)
{
    switch (e.type)
    {
        case MidiEvent::Type::Controller:        return juce::MidiMessage::controllerEvent (channel, e.data1 & 127, e.data2 & 127);
        case MidiEvent::Type::ProgramChange:     return juce::MidiMessage::programChange (channel, e.data1 & 127);
        case MidiEvent::Type::ChannelAftertouch: return juce::MidiMessage::channelPressureChange (channel, e.data1 & 127);
        case MidiEvent::Type::KeyAftertouch:     return juce::MidiMessage::aftertouchChange (channel, e.data1 & 127, e.data2 & 127);
        case MidiEvent::Type::PitchBend:         return juce::MidiMessage::pitchWheel (channel, juce::jlimit (0, 16383, e.data1));
    }
    return juce::MidiMessage::controllerEvent (channel, 0, 0);
}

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
        xt->setAttribute ("reverb", t.reverb);
        xt->setAttribute ("chorus", t.chorus);
        xt->setAttribute ("program", t.program);
        xt->setAttribute ("bank", t.bank);
        xt->setAttribute ("gsBank", t.gsBankSelect);
        if (t.usesMidiOutput())
        {
            xt->setAttribute ("midiOutput", t.midiOutput);
            xt->setAttribute ("midiOutputName", t.midiOutputName);
        }

        if (t.pluginXml.isNotEmpty())
        {
            auto* inst = xt->createNewChildElement ("Instrument");
            if (auto desc = juce::parseXML (t.pluginXml))
                inst->addChildElement (desc.release());
            inst->createNewChildElement ("State")->addTextElement (t.pluginState.toBase64Encoding());
        }

        if (t.synthPatch.isNotEmpty() && t.pluginXml.isEmpty())
            xt->createNewChildElement ("Synth")->addTextElement (t.synthPatch);

        for (auto& fx : t.inserts)
        {
            auto* xi = xt->createNewChildElement ("Insert");
            xi->setAttribute ("slot", fx.slot);
            if (fx.bypass) xi->setAttribute ("bypass", true);
            if (auto desc = juce::parseXML (fx.pluginXml))
                xi->addChildElement (desc.release());
            xi->createNewChildElement ("State")->addTextElement (fx.state.toBase64Encoding());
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
            if (n.fill != 100)
                xn->setAttribute ("f", n.fill);
            if (n.velocityOff != 64)
                xn->setAttribute ("vo", n.velocityOff);
        }

        for (auto& e : t.events)
        {
            auto* xe = xt->createNewChildElement ("E");
            xe->setAttribute ("t", e.tick);
            xe->setAttribute ("type", (int) e.type);
            xe->setAttribute ("a", e.data1);
            xe->setAttribute ("b", e.data2);
        }

        for (auto& c : t.clefChanges)
        {
            auto* xc = xt->createNewChildElement ("ClefChange");
            xc->setAttribute ("measure", c.measure);
            xc->setAttribute ("staff", c.staff);
            xc->setAttribute ("clef", (int) c.clef);
        }
        for (auto& mk : t.marks)
        {
            auto* xm = xt->createNewChildElement ("Mark");
            xm->setAttribute ("t", mk.tick);
            xm->setAttribute ("type", (int) mk.type);
            xm->setAttribute ("v", mk.value);
        }
    }

    for (auto& [measure, ts] : song.meterChanges)
    {
        auto* xm = root.createNewChildElement ("TimeSig");
        xm->setAttribute ("measure", measure);
        xm->setAttribute ("num", ts.num);
        xm->setAttribute ("den", ts.den);
    }
    for (auto& [measure, bar] : song.barlines)
    {
        auto* xb = root.createNewChildElement ("Barline");
        xb->setAttribute ("measure", measure);
        xb->setAttribute ("type", (int) bar);
    }

    if (song.themeJson.isNotEmpty())
        root.createNewChildElement ("Theme")->addTextElement (song.themeJson);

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
    // Nombres anteriores del programa (ScoreSession, ScoreRecordingSession): sus proyectos se siguen abriendo.
    if (root == nullptr || ! (root->hasTagName (kRootTag) || root->hasTagName ("ScoreSession")
                              || root->hasTagName ("ScoreRecordingSession")))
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
        t.clef = (Clef) juce::jlimit (0, kNumClefs - 1, xt->getIntAttribute ("clef", 0));
        t.channel = juce::jlimit (1, 16, xt->getIntAttribute ("channel", 1));
        t.volume = (float) xt->getDoubleAttribute ("volume", 0.8);
        t.pan = (float) xt->getDoubleAttribute ("pan", 0.0);
        t.mute = xt->getBoolAttribute ("mute");
        t.solo = xt->getBoolAttribute ("solo");
        t.reverb = xt->getIntAttribute ("reverb", 40);
        t.chorus = xt->getIntAttribute ("chorus", 0);
        t.program = xt->getIntAttribute ("program", 0);
        t.bank = xt->getIntAttribute ("bank", 0);
        t.gsBankSelect = xt->getBoolAttribute ("gsBank", true);
        t.midiOutput = xt->getStringAttribute ("midiOutput");
        t.midiOutputName = xt->getStringAttribute ("midiOutputName");

        if (auto* inst = xt->getChildByName ("Instrument"))
        {
            if (auto* desc = inst->getChildByName ("PLUGIN"))
                t.pluginXml = desc->toString();
            if (auto* st = inst->getChildByName ("State"))
                t.pluginState.fromBase64Encoding (st->getAllSubText().trim());
        }

        if (auto* xs = xt->getChildByName ("Synth"))
            t.synthPatch = xs->getAllSubText().trim();

        for (auto* xi : xt->getChildWithTagNameIterator ("Insert"))
        {
            Track::InsertEffect fx;
            fx.slot = juce::jlimit (0, Track::numInserts - 1, xi->getIntAttribute ("slot"));
            fx.bypass = xi->getBoolAttribute ("bypass");
            if (auto* desc = xi->getChildByName ("PLUGIN"))
                fx.pluginXml = desc->toString();
            if (auto* st = xi->getChildByName ("State"))
                fx.state.fromBase64Encoding (st->getAllSubText().trim());
            if (fx.pluginXml.isNotEmpty())
                t.inserts.push_back (std::move (fx));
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
            n.fill = juce::jlimit (5, 100, xn->getIntAttribute ("f", 100));
            n.velocityOff = xn->getIntAttribute ("vo", 64);
            t.notes.push_back (n);
        }
        t.sortNotes();

        for (auto* xe : xt->getChildWithTagNameIterator ("E"))
        {
            MidiEvent e;
            e.id = s.newId();
            e.tick = juce::roundToInt (xe->getIntAttribute ("t") * scale);
            e.type = (MidiEvent::Type) juce::jlimit (0, 4, xe->getIntAttribute ("type"));
            e.data1 = xe->getIntAttribute ("a");
            e.data2 = xe->getIntAttribute ("b");
            t.events.push_back (e);
        }
        t.sortEvents();

        for (auto* xc : xt->getChildWithTagNameIterator ("ClefChange"))
        {
            const auto c = (Clef) juce::jlimit (0, kNumClefs - 1, xc->getIntAttribute ("clef"));
            if (c != Clef::Grand)
                t.clefChanges.push_back ({ juce::jmax (0, xc->getIntAttribute ("measure")),
                                           juce::jlimit (0, 1, xc->getIntAttribute ("staff")), c });
        }
        for (auto* xm : xt->getChildWithTagNameIterator ("Mark"))
        {
            Mark mk;
            mk.id = s.newId();
            mk.tick = juce::roundToInt (xm->getIntAttribute ("t") * scale);
            mk.type = (Mark::Type) juce::jlimit (0, 4, xm->getIntAttribute ("type"));
            mk.value = xm->getIntAttribute ("v");
            if (mk.type == Mark::Type::Crescendo || mk.type == Mark::Type::Decrescendo)
                mk.value = juce::roundToInt (mk.value * scale);
            t.marks.push_back (mk);
        }
        t.sortMarks();
        s.tracks.push_back (std::move (t));
    }

    for (auto* xm : root->getChildWithTagNameIterator ("TimeSig"))
    {
        const TimeSig ts { juce::jlimit (1, 32, xm->getIntAttribute ("num", 4)), juce::jlimit (1, 32, xm->getIntAttribute ("den", 4)) };
        if (xm->getIntAttribute ("measure") > 0)
            s.meterChanges[xm->getIntAttribute ("measure")] = ts;
    }
    for (auto* xb : root->getChildWithTagNameIterator ("Barline"))
        s.barlines[juce::jmax (0, xb->getIntAttribute ("measure"))] = (Barline) juce::jlimit (0, 6, xb->getIntAttribute ("type"));

    if (auto* xtheme = root->getChildByName ("Theme"))
        s.themeJson = xtheme->getAllSubText().trim();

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
    for (auto& [measure, ts] : song.meterChanges)
        conductor.addEvent (juce::MidiMessage::timeSignatureMetaEvent (ts.num, ts.den), song.measureStart (measure));
    conductor.addEvent (juce::MidiMessage::keySignatureMetaEvent (song.keyFifths, false), 0);
    midi.addTrack (conductor);

    for (auto& t : song.tracks)
    {
        juce::MidiMessageSequence seq;
        seq.addEvent (juce::MidiMessage::textMetaEvent (3, t.name), 0);
        if (t.program >= 0)
            seq.addEvent (juce::MidiMessage::programChange (t.channel, t.program), 0);
        seq.addEvent (juce::MidiMessage::controllerEvent (t.channel, 7, juce::jlimit (0, 127, (int) (t.volume * 127.0f / 1.2f))), 0);
        seq.addEvent (juce::MidiMessage::controllerEvent (t.channel, 10, juce::jlimit (0, 127, (int) ((t.pan + 1.0f) * 63.5f))), 0);
        seq.addEvent (juce::MidiMessage::controllerEvent (t.channel, 91, t.reverb), 0);
        seq.addEvent (juce::MidiMessage::controllerEvent (t.channel, 93, t.chorus), 0);
        for (auto& e : t.events)
            seq.addEvent (toMidiMessage (e, t.channel), e.tick);
        // Pedal (Ped. / *) como controlador 64; las dinámicas ya van en la velocidad de cada nota
        for (auto& mk : t.marks)
            if (mk.type == Mark::Type::PedalDown || mk.type == Mark::Type::PedalUp)
                seq.addEvent (juce::MidiMessage::controllerEvent (t.channel, 64, mk.type == Mark::Type::PedalDown ? 127 : 0), mk.tick);
        for (auto& n : t.notes)
        {
            seq.addEvent (juce::MidiMessage::noteOn (t.channel, n.pitch, (juce::uint8) t.playedVelocity (n)), n.start);
            seq.addEvent (juce::MidiMessage::noteOff (t.channel, n.pitch, (juce::uint8) n.velocityOff), n.start + n.soundingLength());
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
        std::map<int, std::vector<MidiEvent>> eventsByChannel;

        for (int e = 0; e < seq.getNumEvents(); ++e)
        {
            const auto& m = seq.getEventPointer (e)->message;
            const double time = m.getTimeStamp();

            if (m.isTempoMetaEvent() && ! haveTempo)
            {
                s.tempo = 60.0 / m.getTempoSecondsPerQuarterNote();
                haveTempo = true;
            }
            else if (m.isTimeSignatureMetaEvent() && (! haveTimeSig || time * scale < 1.0))
            {
                m.getTimeSignatureInfo (s.timeSigNum, s.timeSigDen);
                haveTimeSig = true;
            }
            else if (m.isTimeSignatureMetaEvent())
            {
                // Cambio de compás a mitad (se coloca en el compás que empieza ahí)
                TimeSig ts;
                m.getTimeSignatureInfo (ts.num, ts.den);
                const int measure = s.nearestBarline (juce::roundToInt (time * scale));
                if (ts.num > 0 && ts.den > 0 && measure > 0 && s.timeSigAt (measure) != ts)
                    s.meterChanges[measure] = ts;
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
            else if (m.isProgramChange() || m.isController() || m.isPitchWheel()
                     || m.isChannelPressure() || m.isAftertouch())
            {
                MidiEvent ev;
                ev.tick = juce::roundToInt (time * scale);
                if (m.isProgramChange())      { ev.type = MidiEvent::Type::ProgramChange; ev.data1 = m.getProgramChangeNumber(); }
                else if (m.isController())    { ev.type = MidiEvent::Type::Controller; ev.data1 = m.getControllerNumber(); ev.data2 = m.getControllerValue(); }
                else if (m.isPitchWheel())    { ev.type = MidiEvent::Type::PitchBend; ev.data1 = m.getPitchWheelValue(); }
                else if (m.isChannelPressure()) { ev.type = MidiEvent::Type::ChannelAftertouch; ev.data1 = m.getChannelPressureValue(); }
                else                          { ev.type = MidiEvent::Type::KeyAftertouch; ev.data1 = m.getNoteNumber(); ev.data2 = m.getAfterTouchValue(); }
                eventsByChannel[m.getChannel()].push_back (ev);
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

            // El primer cambio de programa y los controladores de volumen/pan/efectos al inicio
            // pasan a los ajustes de la pista; el resto se conserva como eventos.
            for (auto ev : eventsByChannel[channel])
            {
                if (ev.tick == 0 && ev.type == MidiEvent::Type::ProgramChange) { t.program = ev.data1; continue; }
                if (ev.tick == 0 && ev.type == MidiEvent::Type::Controller)
                {
                    if (ev.data1 == 7)  { t.volume = ev.data2 / 127.0f * 1.2f * 0.8f; continue; }
                    if (ev.data1 == 10) { t.pan = (ev.data2 - 64) / 64.0f; continue; }
                    if (ev.data1 == 91) { t.reverb = ev.data2; continue; }
                    if (ev.data1 == 93) { t.chorus = ev.data2; continue; }
                }
                if (ev.type == MidiEvent::Type::Controller && ev.data1 == 64)
                {
                    // Pedal de resonancia: pasa a marcas Ped. / * en la partitura
                    const bool down = ev.data2 >= 64;
                    if (down != t.pedalDownAt (ev.tick) || t.marks.empty())
                    {
                        Mark mk;
                        mk.id = s.newId();
                        mk.tick = ev.tick;
                        mk.type = down ? Mark::Type::PedalDown : Mark::Type::PedalUp;
                        t.marks.push_back (mk);
                        t.sortMarks();
                    }
                    continue;
                }
                ev.id = s.newId();
                t.events.push_back (ev);
            }
            t.sortEvents();
        }
    }

    if (s.tracks.empty())
        s.addTrack ("Pista 1", Clef::Treble);

    song = std::move (s);
    return true;
}
} // namespace ss::io
