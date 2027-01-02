// SongIO.cpp
#include "SongIO.h"
#include "Percussion.h"
#include "../util/ReadFile.h"
#include "../util/FastBase64.h"
#include "DynamicsFromPlaying.h"
#include "TempoFromPlaying.h"
#include <array>
#include <cstring>
#include <string_view>
#include <set>
#include "GeneralMidi.h"
#include "../audio/SynthPatch.h"
#include <deque>
#include <juce_audio_basics/juce_audio_basics.h>
#include <map>

namespace ss::io
{
static const char* kRootTag = "MIDIScoreRecordingSession";
static const char* kSoundFontHere = "@@msrs-sf2-"; // (dentro de cada <SoundFontData>, igual)
static const char* kAudioHere = "@@msrs-sonido-grabado@@"; // (dentro de <Audio>, mientras se escribe el archivo)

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

bool saveProject (const Song& song, const juce::File& file, juce::String& error, const std::vector<CarriedSoundFont>* carried)
{
    juce::XmlElement root (kRootTag);
    root.setAttribute ("version", 1);
    root.setAttribute ("tempo", song.tempo);
    // Su tema y cómo se ve, lo primero: quien la baja poco a poco (Escuchar en Explorar) la ve con su
    // tema desde el principio
    if (song.themeJson.isNotEmpty())
        root.createNewChildElement ("Theme")->addTextElement (song.themeJson);
    if (song.layoutJson.isNotEmpty())
        root.createNewChildElement ("Layout")->addTextElement (song.layoutJson);
    if (song.lyricFontName.isNotEmpty() || song.lyricFontSize != 100 || song.lyricBold || song.lyricItalic)
    {
        auto* xf = root.createNewChildElement ("LyricFont");
        xf->setAttribute ("name", song.lyricFontName);
        xf->setAttribute ("size", song.lyricFontSize);
        xf->setAttribute ("bold", song.lyricBold);
        xf->setAttribute ("italic", song.lyricItalic);
    }
    // La lectura del tempo: los símbolos, el original y el rubato de cada pulso
    for (auto& m : song.tempoMarks)
    {
        auto* xm = root.createNewChildElement ("TempoMark");
        xm->setAttribute ("id", (int) m.id);
        xm->setAttribute ("tick", m.tick);
        xm->setAttribute ("kind", m.kind);
        if (m.length != 0) xm->setAttribute ("len", m.length);
        if (m.bpm > 0.0) xm->setAttribute ("bpm", m.bpm);
        if (! juce::exactlyEqual (m.amount, 1.0)) xm->setAttribute ("amount", m.amount);
        if (m.text.isNotEmpty()) xm->setAttribute ("text", m.text);
        if (m.extra) xm->setAttribute ("ex", true);
        if (m.showOnly) xm->setAttribute ("so", true);
    }
    if (song.playedTempoBase > 0.0)
    {
        auto* xp = root.createNewChildElement ("PlayedTempo");
        xp->setAttribute ("base", song.playedTempoBase);
        juce::String original, rubato;
        for (auto& [t, c] : song.playedTempo)
            original << t << ":" << juce::String (c.bpm, 4) << (c.written ? "w" : "") << " ";
        for (auto& [t, r] : song.rubato)
            rubato << t << ":" << juce::String (r, 6) << " ";
        xp->setAttribute ("original", original.trim());
        xp->setAttribute ("rubato", rubato.trim());
    }
    for (auto& [t, c] : song.tempoChanges)
    {
        auto* xt = root.createNewChildElement ("TempoChange");
        xt->setAttribute ("tick", t);
        xt->setAttribute ("bpm", c.bpm);
        if (! c.written) xt->setAttribute ("written", false);
    }
    if (std::abs (song.playbackScale - 1.0) > 1e-9)
        root.setAttribute ("playbackScale", song.playbackScale);
    root.setAttribute ("timeSigNum", song.timeSigNum);
    root.setAttribute ("timeSigDen", song.timeSigDen);
    root.setAttribute ("keyFifths", song.keyFifths);
    if (song.hasLoop())
    {
        root.setAttribute ("loopStart", song.loopStart);
        root.setAttribute ("loopEnd", song.loopEnd);
    }
    root.setAttribute ("ppq", kPPQ);

    for (auto& t : song.tracks)
    {
        auto* xt = root.createNewChildElement ("Track");
        xt->setAttribute ("id", (int) t.id);
        xt->setAttribute ("name", t.name);
        xt->setAttribute ("clef", (int) t.clef);
        if (t.percussion != 0 || t.channel == 10) // (en el canal 10, también que no: si no se dice, se le pone)
            xt->setAttribute ("perc", t.percussion);
        for (auto& [pitch, look] : t.drumLooks)
        {
            auto* xd = xt->createNewChildElement ("Drum");
            xd->setAttribute ("p", pitch);
            xd->setAttribute ("step", look.step);
            xd->setAttribute ("head", look.head);
            if (look.feet) xd->setAttribute ("feet", 1);
        }
        xt->setAttribute ("channel", t.channel);
        xt->setAttribute ("volume", t.volume);
        xt->setAttribute ("pan", t.pan);
        xt->setAttribute ("mute", t.mute);
        xt->setAttribute ("solo", t.solo);
        xt->setAttribute ("reverb", t.reverb);
        xt->setAttribute ("chorus", t.chorus);
        if (t.hasColour())
        {
            xt->setAttribute ("colour", juce::String::toHexString ((juce::int64) t.colour).paddedLeft ('0', 8));
            xt->setAttribute ("colourBlend", t.colourBlend);
            xt->setAttribute ("colourAmount", t.colourAmount);
        }
        xt->setAttribute ("program", t.program);
        xt->setAttribute ("bank", t.bank);
        xt->setAttribute ("gsBank", t.gsBankSelect);
        if (t.metricAccents >= 0)
            xt->setAttribute ("metricAccents", t.metricAccents);
        if (t.referenceVelocity > 0)
            xt->setAttribute ("refVelocity", t.referenceVelocity);
        if (t.dynamicsOf != 0)
            xt->setAttribute ("dynamicsOf", (int) t.dynamicsOf);
        if (t.usesMidiOutput())
        {
            xt->setAttribute ("midiOutput", t.midiOutput);
            xt->setAttribute ("midiOutputName", t.midiOutputName);
            if (const auto it = t.midiIds.find (Track::midiOutputKey); it != t.midiIds.end())
                xt->setAttribute ("midiOutputIds", it->second.joinIntoString ("|"));
        }
        if (t.inputOctaves != 0)   xt->setAttribute ("inputOctaves", t.inputOctaves);
        if (t.inputSemitones != 0) xt->setAttribute ("inputSemitones", t.inputSemitones);
        for (auto& device : t.midiInputs)
        {
            auto* xi = xt->createNewChildElement ("MidiInput");
            xi->setAttribute ("name", device);
            if (const auto it = t.midiIds.find (device); it != t.midiIds.end() && ! it->second.isEmpty())
                xi->setAttribute ("ids", it->second.joinIntoString ("|"));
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
            if (n.unsure)
                xn->setAttribute ("unsure", 1);
            if (n.articulation != 0)
                xn->setAttribute ("art", n.articulation);
            if (n.gliss)
                xn->setAttribute ("gliss", 1);
            if (n.fill != 100)
                xn->setAttribute ("f", n.fill);
            if (n.velocityOff != 64)
                xn->setAttribute ("vo", n.velocityOff);
            if (n.played >= 0)
                xn->setAttribute ("pv", n.played);
            if (n.hit == n.length)
                xn->setAttribute ("hit", 1);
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
        for (auto& l : t.lyrics)
        {
            auto* xl = xt->createNewChildElement ("Lyric");
            xl->setAttribute ("t", l.tick);
            xl->setAttribute ("text", l.text);
        }
        for (auto& mk : t.marks)
        {
            auto* xm = xt->createNewChildElement ("Mark");
            xm->setAttribute ("t", mk.tick);
            xm->setAttribute ("type", (int) mk.type);
            xm->setAttribute ("v", mk.value);
            if (mk.showOnly)
                xm->setAttribute ("so", true);
            if (mk.extra)
                xm->setAttribute ("ex", true);
        }
    }

    if (! song.masterInserts.empty())
    {
        auto* xmaster = root.createNewChildElement ("Master");
        for (auto& fx : song.masterInserts)
        {
            auto* xi = xmaster->createNewChildElement ("Insert");
            xi->setAttribute ("slot", fx.slot);
            if (fx.bypass) xi->setAttribute ("bypass", true);
            if (auto desc = juce::parseXML (fx.pluginXml))
                xi->addChildElement (desc.release());
            xi->createNewChildElement ("State")->addTextElement (fx.state.toBase64Encoding());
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

    if (song.keepRendered)
        root.setAttribute ("keepRendered", true);
    if (song.carrySounds >= 0)
        root.setAttribute ("carrySounds", song.carrySounds);
    if (song.dynamicsNuance != 50)
        root.setAttribute ("dynamicsNuance", song.dynamicsNuance);
    root.setAttribute ("readLevel", song.reading.level);
    root.setAttribute ("readShow", song.reading.show);
    root.setAttribute ("readKeep", song.reading.keep);

    // Su sonido grabado, lo último: solo si sigue valiendo (si la obra cambió, ya no es su sonido). Al
    // final, para que quien la baja poco a poco (Escuchar en Explorar) tenga antes la partitura y el
    // tema, y la grabación pueda sonar mientras sigue llegando (las marcas de tiempo, antes que el sonido)
    const bool withSound = song.renderedValid();
    if (! withSound && song.soundRef.isNotEmpty())
        root.setAttribute ("soundRef", song.soundRef);
    if (withSound)
    {
        const auto& r = *song.rendered;
        auto* xr = root.createNewChildElement ("Render");
        xr->setAttribute ("rate", r.sampleRate);
        xr->setAttribute ("block", r.block);
        xr->setAttribute ("gain", (double) r.gain);
        xr->setAttribute ("delay", r.delay);
        if (r.external) xr->setAttribute ("external", true);
        xr->setAttribute ("signature", r.signature);
        juce::StringArray ids;
        for (auto id : r.tracks) ids.add (juce::String ((juce::int64) id));
        xr->setAttribute ("tracks", ids.joinIntoString (" "));
        juce::MemoryBlock ticks (r.ticks.data(), r.ticks.size() * sizeof (double));
        xr->createNewChildElement ("Ticks")->addTextElement (base64::encode (ticks));
        xr->createNewChildElement ("Audio")->addTextElement (kAudioHere); // (el sonido, al escribir el archivo: pasarlo por el XML es lentísimo)
    }

    // Los SF2 que lleva dentro, detrás de todo (lo grabado puede ir sonando sin esperarlos)
    std::vector<std::pair<juce::String, const juce::MemoryBlock*>> blocks; // lo que se pone al escribir: la marca y los datos
    if (withSound) blocks.push_back ({ kAudioHere, &song.rendered->mp3 });
    if (carried != nullptr)
        for (auto& c : *carried)
        {
            auto* xf = root.createNewChildElement ("SoundFont");
            xf->setAttribute ("id", c.id);
            xf->setAttribute ("name", c.name);
            if (c.part.isNotEmpty()) xf->setAttribute ("part", c.part);
            const auto mark = kSoundFontHere + juce::String (blocks.size()) + "@@";
            xf->createNewChildElement ("SoundFontData")->addTextElement (mark);
            blocks.push_back ({ mark, &c.data });
        }

    const auto write = [&]
    {
        if (blocks.empty())
            return root.writeTo (file);
        juce::MemoryOutputStream xml;
        root.writeTo (xml, {});
        const std::string_view all (static_cast<const char*> (xml.getData()), xml.getDataSize());
        juce::TemporaryFile temp (file);
        {
            juce::FileOutputStream out (temp.getFile());
            if (! out.openedOk())
                return false;
            // Las marcas están en el mismo orden que los datos, al final del archivo: se buscan desde atrás
            std::vector<size_t> places (blocks.size());
            auto before = std::string_view::npos;
            for (size_t i = blocks.size(); i-- > 0;)
            {
                places[i] = before = all.rfind (blocks[i].first.toStdString(), before);
                if (before == std::string_view::npos)
                    return false;
            }
            size_t at = 0;
            for (size_t i = 0; i < blocks.size(); ++i)
            {
                const auto text = base64::encode (*blocks[i].second);
                if (! out.write (all.data() + at, places[i] - at) || ! out.write (text.toRawUTF8(), text.getNumBytesAsUTF8()))
                    return false;
                at = places[i] + blocks[i].first.getNumBytesAsUTF8();
            }
            if (! out.write (all.data() + at, all.size() - at))
                return false;
            out.flush();
            if (out.getStatus().failed())
                return false;
        }
        return temp.overwriteTargetFileWithTemporary();
    };
    if (! write())
    {
        error = "No se pudo escribir " + file.getFullPathName();
        return false;
    }
    return true;
}

bool loadProject (const juce::File& file, Song& song, juce::String& error)
{
    // El sonido grabado y los SF2 (varios MB en base64) se apartan antes de leer el XML, que con ellos dentro tarda muchísimo más
    juce::MemoryBlock data;
    if (readWholeFile (file, data) && data.getSize() > 0)
    {
        const std::string_view all (static_cast<const char*> (data.getData()), data.getSize());
        struct Cut { size_t from, to; };
        std::vector<Cut> cuts;
        std::string_view audio;
        std::vector<std::string_view> fonts;
        bool plain = all.substr (0, 5) == "<?xml";
        const auto between = [&all, &plain] (size_t open, const char* start, const char* end) -> std::string_view
        {
            const auto from = open + std::strlen (start), close = all.find (end, from);
            if (close == std::string_view::npos) { plain = false; return {}; }
            const auto text = all.substr (from, close - from);
            if (text.find_first_of ("&<") != std::string_view::npos) plain = false;
            return text;
        };
        if (const auto open = all.rfind ("<Audio>"); open != std::string_view::npos)
            if (const auto text = between (open, "<Audio>", "</Audio>"); text.size() > 1000)
            {
                audio = text;
                cuts.push_back ({ (size_t) (text.data() - all.data()), (size_t) (text.data() - all.data()) + text.size() });
            }
        static constexpr const char* fontTag = "<SoundFontData>";
        for (auto open = all.find (fontTag); plain && open != std::string_view::npos; open = all.find (fontTag, open + 1))
        {
            const auto text = between (open, fontTag, "</SoundFontData>");
            if (! plain) break;
            fonts.push_back (text);
            cuts.push_back ({ (size_t) (text.data() - all.data()), (size_t) (text.data() - all.data()) + text.size() });
            open = cuts.back().to;
        }
        if (plain && ! cuts.empty())
        {
            std::sort (cuts.begin(), cuts.end(), [] (const Cut& a, const Cut& b) { return a.from < b.from; });
            std::string rest;
            size_t at = 0;
            for (auto& c : cuts)
            {
                rest.append (all.substr (at, c.from - at));
                at = c.to;
            }
            rest.append (all.substr (at));
            auto root = juce::parseXML (juce::String::fromUTF8 (rest.data(), (int) rest.size()));
            Song s;
            if (root != nullptr && loadProjectXml (root.get(), s, error, audio, &fonts))
            {
                song = std::move (s);
                return true;
            }
        }
    }
    auto root = juce::parseXML (file);
    return loadProjectXml (root.get(), song, error);
}

std::shared_ptr<RenderedSound> readRender (const juce::XmlElement& xr, bool withAudio)
{
    auto r = std::make_shared<RenderedSound>();
    r->sampleRate = xr.getDoubleAttribute ("rate", 48000.0);
    r->block = juce::jmax (1, xr.getIntAttribute ("block", 512));
    r->gain = (float) xr.getDoubleAttribute ("gain", 1.0);
    r->delay = xr.getIntAttribute ("delay", 0);
    r->external = xr.getBoolAttribute ("external", false);
    r->signature = xr.getStringAttribute ("signature");
    for (auto& id : juce::StringArray::fromTokens (xr.getStringAttribute ("tracks"), " ", {}))
        r->tracks.push_back ((uint32_t) id.getLargeIntValue());
    juce::MemoryBlock ticks;
    if (auto* xt = xr.getChildByName ("Ticks"))
        base64::decode (xt->getAllSubText().trim(), ticks);
    r->ticks.resize (ticks.getSize() / sizeof (double));
    if (! r->ticks.empty())
        memcpy (r->ticks.data(), ticks.getData(), r->ticks.size() * sizeof (double));
    if (withAudio)
        if (auto* xa = xr.getChildByName ("Audio"))
            base64::decode (xa->getAllSubText().trim(), r->mp3);
    return r;
}

bool loadProjectXml (const juce::XmlElement* root, Song& song, juce::String& error, std::string_view audio, const std::vector<std::string_view>* fonts)
{
    // Nombres anteriores del programa (ScoreSession, ScoreRecordingSession): sus proyectos se siguen abriendo.
    if (root == nullptr || ! (root->hasTagName (kRootTag) || root->hasTagName ("ScoreSession")
                              || root->hasTagName ("ScoreRecordingSession")))
    {
        error = txt ("El archivo no es un proyecto válido.");
        return false;
    }

    Song s;
    s.tempo = root->getDoubleAttribute ("tempo", 100.0);
    s.playbackScale = juce::jlimit (0.25, 4.0, root->getDoubleAttribute ("playbackScale", 1.0));
    s.soundRef = root->getStringAttribute ("soundRef");
    s.timeSigNum = root->getIntAttribute ("timeSigNum", 4);
    s.timeSigDen = root->getIntAttribute ("timeSigDen", 4);
    s.keyFifths = root->getIntAttribute ("keyFifths", 0);
    const double scale = (double) kPPQ / root->getIntAttribute ("ppq", kPPQ);
    for (auto* xt : root->getChildWithTagNameIterator ("TempoChange"))
    {
        Song::TempoChange c;
        c.bpm = juce::jlimit (5.0, 600.0, xt->getDoubleAttribute ("bpm", s.tempo));
        c.written = xt->getBoolAttribute ("written", true);
        const int tick = juce::roundToInt (xt->getIntAttribute ("tick") * scale);
        if (tick > 0) s.tempoChanges[tick] = c;
    }
    for (auto* xm : root->getChildWithTagNameIterator ("TempoMark"))
    {
        Song::TempoMark m;
        m.id = (uint32_t) xm->getIntAttribute ("id");
        m.tick = xm->getIntAttribute ("tick");
        m.kind = juce::jlimit (0, 4, xm->getIntAttribute ("kind"));
        m.length = xm->getIntAttribute ("len", 0);
        m.bpm = xm->getDoubleAttribute ("bpm", 0.0);
        m.amount = xm->getDoubleAttribute ("amount", 1.0);
        m.text = xm->getStringAttribute ("text");
        m.extra = xm->getBoolAttribute ("ex", false);
        m.showOnly = xm->getBoolAttribute ("so", false);
        s.tempoMarks.push_back (m);
    }
    if (auto* xp = root->getChildByName ("PlayedTempo"))
    {
        s.playedTempoBase = xp->getDoubleAttribute ("base", 0.0);
        for (auto& item : juce::StringArray::fromTokens (xp->getStringAttribute ("original"), " ", ""))
        {
            const int tick = item.upToFirstOccurrenceOf (":", false, false).getIntValue();
            const auto value = item.fromFirstOccurrenceOf (":", false, false);
            if (item.containsChar (':'))
                s.playedTempo[tick] = { juce::jlimit (5.0, 600.0, value.getDoubleValue()), value.endsWithChar ('w') };
        }
        for (auto& item : juce::StringArray::fromTokens (xp->getStringAttribute ("rubato"), " ", ""))
            if (item.containsChar (':'))
                s.rubato[item.upToFirstOccurrenceOf (":", false, false).getIntValue()] = item.fromFirstOccurrenceOf (":", false, false).getDoubleValue();
    }
    if (root->hasAttribute ("loopStart") && root->hasAttribute ("loopEnd"))
    {
        s.loopStart = juce::roundToInt (root->getIntAttribute ("loopStart") * scale);
        s.loopEnd = juce::roundToInt (root->getIntAttribute ("loopEnd") * scale);
        if (! s.hasLoop())
            s.loopStart = s.loopEnd = -1;
    }

    uint32_t maxId = 0;
    for (auto& m : s.tempoMarks)
        maxId = std::max (maxId, m.id);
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
        t.percussion = xt->getIntAttribute ("perc", 0);
        if (t.percussion != 0) t.percussion = t.percussion == 1 ? 1 : 5;
        for (auto* xd : xt->getChildWithTagNameIterator ("Drum"))
            t.drumLooks[juce::jlimit (0, 127, xd->getIntAttribute ("p"))]
                = { juce::jlimit (-6, 14, xd->getIntAttribute ("step", 5)),
                    juce::jlimit (0, (int) percussion::numHeads - 1, xd->getIntAttribute ("head")), xd->getBoolAttribute ("feet") };
        t.volume = (float) xt->getDoubleAttribute ("volume", 0.8);
        t.pan = (float) xt->getDoubleAttribute ("pan", 0.0);
        t.mute = xt->getBoolAttribute ("mute");
        t.solo = xt->getBoolAttribute ("solo");
        t.reverb = xt->getIntAttribute ("reverb", 40);
        t.chorus = xt->getIntAttribute ("chorus", 0);
        if (xt->hasAttribute ("colour"))
        {
            t.colour = (juce::uint32) xt->getStringAttribute ("colour").getHexValue64();
            t.colourBlend = juce::jmax (0, xt->getIntAttribute ("colourBlend", 0));
            t.colourAmount = juce::jlimit (0, 100, xt->getIntAttribute ("colourAmount", 60));
        }
        t.program = xt->getIntAttribute ("program", 0);
        t.bank = xt->getIntAttribute ("bank", 0);
        t.gsBankSelect = xt->getBoolAttribute ("gsBank", true);
        t.metricAccents = juce::jlimit (-1, 1, xt->getIntAttribute ("metricAccents", -1));
        t.referenceVelocity = juce::jlimit (-1, 99999, xt->getIntAttribute ("refVelocity", -1));
        if (t.referenceVelocity == 0) t.referenceVelocity = -1;
        t.dynamicsOf = (uint32_t) juce::jmax (0, xt->getIntAttribute ("dynamicsOf", 0));
        t.midiOutput = xt->getStringAttribute ("midiOutput");
        t.midiOutputName = xt->getStringAttribute ("midiOutputName");
        t.inputOctaves = juce::jlimit (-4, 4, xt->getIntAttribute ("inputOctaves", 0));
        t.inputSemitones = juce::jlimit (-11, 11, xt->getIntAttribute ("inputSemitones", 0));
        t.midiInputs.clear();
        t.midiIds.clear();
        auto readIds = [&t] (const juce::String& key, const juce::String& ids)
        {
            if (ids.isNotEmpty()) t.midiIds[key] = juce::StringArray::fromTokens (ids, "|", "");
        };
        readIds (Track::midiOutputKey, xt->getStringAttribute ("midiOutputIds"));
        for (auto* xi : xt->getChildWithTagNameIterator ("MidiInput"))
            if (const auto device = xi->getStringAttribute ("name"); device.isNotEmpty())
                // (un teclado, una pista: si lo tenían dos, se lo queda la primera)
                if (std::none_of (s.tracks.begin(), s.tracks.end(), [&] (const Track& o) { return o.midiInputs.contains (device); }))
                {
                    t.midiInputs.addIfNotAlreadyThere (device);
                    readIds (device, xi->getStringAttribute ("ids"));
                }

        if (auto* inst = xt->getChildByName ("Instrument"))
        {
            if (auto* desc = inst->getChildByName ("PLUGIN"))
                t.pluginXml = desc->toString();
            if (auto* st = inst->getChildByName ("State"))
                t.pluginState.fromBase64Encoding (st->getAllSubText().trim());
        }

        if (auto* xs = xt->getChildByName ("Synth"))
            t.synthPatch = xs->getAllSubText().trim();
        else if (t.pluginXml.isEmpty()) // (de las primeras versiones: General MIDI, con lo que sonaba entonces)
            t.synthPatch = SynthPatch::generalMidiPatch (SynthPatch::oldWorksRecorded.load()).toJson();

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
            n.velocity = juce::jlimit (1, 99999, xn->getIntAttribute ("v", 90)); // (en una pista leída es el matiz respecto a su dinámica, con mucha más resolución que 1..127)
            n.spelling = xn->getIntAttribute ("sp", 0);
            n.unsure = xn->getIntAttribute ("unsure", 0) != 0;
            n.articulation = xn->getIntAttribute ("art", 0) & 31;
            n.gliss = xn->getIntAttribute ("gliss", 0) != 0;
            n.fill = juce::jlimit (5, 100, xn->getIntAttribute ("f", 100));
            n.velocityOff = xn->getIntAttribute ("vo", 64);
            n.played = juce::jlimit (-1, 127, xn->getIntAttribute ("pv", -1));
            if (xn->getBoolAttribute ("hit")) n.hit = n.length;
            t.notes.push_back (n);
        }
        t.sortNotes();
        // Las obras de antes de que hubiera pentagrama de percusión: a las del canal 10 se les pone el suyo
        if (t.channel == 10 && ! xt->hasAttribute ("perc"))
            percussion::adopt (t);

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
            mk.type = (Mark::Type) juce::jlimit (0, 5, xm->getIntAttribute ("type"));
            mk.value = xm->getIntAttribute ("v");
            mk.showOnly = xm->getBoolAttribute ("so", false);
            mk.extra = xm->getBoolAttribute ("ex", false);
            if (mk.spans())
                mk.value = juce::roundToInt (mk.value * scale);
            t.marks.push_back (mk);
        }
        t.sortMarks();
        for (auto* xl : xt->getChildWithTagNameIterator ("Lyric"))
            t.setLyric (juce::roundToInt (xl->getIntAttribute ("t") * scale), xl->getStringAttribute ("text"), s.newId());
        s.tracks.push_back (std::move (t));
    }

    if (auto* xmaster = root->getChildByName ("Master"))
        for (auto* xi : xmaster->getChildWithTagNameIterator ("Insert"))
        {
            Track::InsertEffect fx;
            fx.slot = juce::jlimit (0, Track::numInserts - 1, xi->getIntAttribute ("slot"));
            fx.bypass = xi->getBoolAttribute ("bypass");
            if (auto* desc = xi->getChildByName ("PLUGIN"))
                fx.pluginXml = desc->toString();
            if (auto* st = xi->getChildByName ("State"))
                fx.state.fromBase64Encoding (st->getAllSubText().trim());
            if (fx.pluginXml.isNotEmpty())
                s.masterInserts.push_back (std::move (fx));
        }

    s.keepRendered = root->getBoolAttribute ("keepRendered", false);
    s.carrySounds = juce::jlimit (-1, 2, root->getIntAttribute ("carrySounds", -1));
    {
        std::vector<CarriedSoundFont> carried;
        size_t i = 0;
        for (auto* xf : root->getChildWithTagNameIterator ("SoundFont"))
        {
            CarriedSoundFont c { xf->getStringAttribute ("id"), xf->getStringAttribute ("name"), xf->getStringAttribute ("part"), {} };
            const auto* xd = xf->getChildByName ("SoundFontData");
            if (xd == nullptr) continue;
            const bool ok = fonts != nullptr && i < fonts->size() ? base64::decode ((*fonts)[i].data(), (*fonts)[i].size(), c.data)
                                                                  : base64::decode (xd->getAllSubText().trim(), c.data);
            ++i;
            if (ok && c.data.getSize() > 0) carried.push_back (std::move (c));
        }
        if (! carried.empty()) s.carried = std::make_shared<const std::vector<CarriedSoundFont>> (std::move (carried));
    }
    s.dynamicsNuance = juce::jlimit (0, 100, root->getIntAttribute ("dynamicsNuance", 50));
    // (0.79: activada o no, y «sonar literal»)
    const int oldLevel = ! root->getBoolAttribute ("readOn", true) ? 0 : root->getBoolAttribute ("readShowOnly", false) ? 1 : 3;
    s.reading.level = juce::jlimit (0, 3, root->getIntAttribute ("readLevel", oldLevel));
    s.reading.show = juce::jlimit (0, 1, root->getIntAttribute ("readShow", 1));
    s.reading.keep = juce::jlimit (0, 100, root->getIntAttribute ("readKeep", 100));
    if (auto* xr = root->getChildByName ("Render"))
    {
        auto r = readRender (*xr, audio.empty());
        if (! audio.empty())
            base64::decode (audio.data(), audio.size(), r->mp3);
        if (! r->ticks.empty() && r->mp3.getSize() > 0)
            s.rendered = std::move (r);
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
    if (auto* xl = root->getChildByName ("Layout"))
        s.layoutJson = xl->getAllSubText().trim();
    if (auto* xf = root->getChildByName ("LyricFont"))
    {
        s.lyricFontName = xf->getStringAttribute ("name");
        s.lyricFontSize = juce::jlimit (40, 300, xf->getIntAttribute ("size", 100));
        s.lyricBold = xf->getBoolAttribute ("bold");
        s.lyricItalic = xf->getBoolAttribute ("italic");
    }

    // Una grabación de fuera (MuseScore, un intérprete) vale mientras no cambie la estructura (compases,
    // repeticiones): su huella se rehace al abrir (las guardadas antes contaban también los instrumentos)
    if (s.rendered != nullptr && s.rendered->external)
    {
        auto fresh = std::make_shared<RenderedSound> (*s.rendered);
        fresh->signature = soundSignature (s, fresh->tracks, true);
        s.rendered = std::move (fresh);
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
    for (auto& [tick, c] : song.tempoChanges)
        conductor.addEvent (juce::MidiMessage::tempoMetaEvent (juce::roundToInt (60000000.0 / c.bpm)), tick);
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
        // Letra: eventos de letra (FF 05); "Hel-" sigue en la sílaba siguiente, el resto acaba palabra
        for (auto& l : t.lyrics)
        {
            const auto text = l.text.endsWithChar ('-') ? l.text : l.text + " ";
            seq.addEvent (juce::MidiMessage::textMetaEvent (5, text), l.tick);
        }
        if (hasGliss (t))
            for (auto& m : glissSetup (t.channel))
                seq.addEvent (m, 0);
        const auto playCtx = song.playContext (t);
        for (auto& n : t.notes)
        {
            seq.addEvent (juce::MidiMessage::noteOn (t.channel, n.pitch, (juce::uint8) juce::jlimit (1, 127, song.playedVelocity (t, n, playCtx))), n.start);
            seq.addEvent (juce::MidiMessage::noteOff (t.channel, n.pitch, (juce::uint8) n.velocityOff), n.start + t.playedLength (n));
            if (n.gliss)
                glissEvents (t, n, t.channel, [&seq] (double tick, const juce::MidiMessage& m) { seq.addEvent (m, tick); });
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

void chooseOctaveClefs (const Song& song, Track& t)
{
    if (t.percussion != 0)
        return;
    const int measures = song.numMeasures();
    for (int st = 0; st < t.numStaves(); ++st)
    {
        // La clave de cada compás sin octava (solo las de sol y de fa pueden llevar 8va / 8vb)
        std::vector<Clef> plain ((size_t) measures);
        for (int m = 0; m < measures; ++m)
            plain[(size_t) m] = clefWithoutOctave (t.clefFor (st, m));

        // Lo cómodo de leer: hasta unas 3 líneas adicionales por encima o por debajo del pentagrama
        auto comfortable = [] (Clef c) -> std::pair<int, int>
        {
            if (c == Clef::Treble) return { 57, 84 }; // La3 ... Do6
            if (c == Clef::Bass)   return { 36, 64 }; // Do2 ... Mi4
            return { 0, 127 };
        };
        // Coste de cada compás con cada octava: semitonos fuera de lo cómodo, y un poco por usar 8va / 8vb
        std::vector<std::array<double, 3>> cost ((size_t) measures, { 0.0, 0.0, 0.0 });
        std::vector<bool> hasNotes ((size_t) measures, false);
        for (auto& n : t.notes)
        {
            if (t.staffForPitch (n.pitch) != st) continue;
            const int m = juce::jlimit (0, measures - 1, song.measureAt (n.start));
            const auto [lo, hi] = comfortable (plain[(size_t) m]);
            hasNotes[(size_t) m] = true;
            for (int o = -1; o <= 1; ++o)
            {
                const int written = n.pitch - 12 * o;
                cost[(size_t) m][(size_t) (o + 1)] += written > hi ? written - hi : written < lo ? lo - written : 0;
            }
        }
        for (int m = 0; m < measures; ++m)
        {
            const bool octaveOk = plain[(size_t) m] == Clef::Treble || plain[(size_t) m] == Clef::Bass;
            for (int o : { -1, 1 })
                cost[(size_t) m][(size_t) (o + 1)] += octaveOk ? (hasNotes[(size_t) m] ? 7.0 : 0.0) : 1.0e9;
        }

        // Camino más barato (cada cambio de clave cuesta: no cambiar por una nota suelta)
        constexpr double change = 12.0;
        std::vector<std::array<double, 3>> best ((size_t) measures);
        std::vector<std::array<int, 3>> from ((size_t) measures);
        for (int o = 0; o < 3; ++o)
            best[0][(size_t) o] = cost[0][(size_t) o] + (o != 1 ? change * 0.5 : 0.0);
        for (int m = 1; m < measures; ++m)
            for (int o = 0; o < 3; ++o)
            {
                double b = 1.0e18; int f = 1;
                for (int p = 0; p < 3; ++p)
                {
                    const double c = best[(size_t) m - 1][(size_t) p] + (p != o ? change : 0.0);
                    if (c < b) { b = c; f = p; }
                }
                best[(size_t) m][(size_t) o] = b + cost[(size_t) m][(size_t) o];
                from[(size_t) m][(size_t) o] = f;
            }
        std::vector<int> octave ((size_t) measures, 0);
        int o = 1;
        for (int k = 0; k < 3; ++k)
            if (best[(size_t) measures - 1][(size_t) k] < best[(size_t) measures - 1][(size_t) o]) o = k;
        for (int m = measures - 1; m >= 0; --m)
        {
            octave[(size_t) m] = o - 1;
            if (m > 0) o = from[(size_t) m][(size_t) o];
        }

        // Se rehacen los cambios de clave de este pentagrama con la octava elegida
        std::vector<Clef> wanted ((size_t) measures);
        for (int m = 0; m < measures; ++m)
            wanted[(size_t) m] = clefWithOctave (plain[(size_t) m], octave[(size_t) m]);
        t.clefChanges.erase (std::remove_if (t.clefChanges.begin(), t.clefChanges.end(),
                                             [st] (const ClefChange& c) { return c.staff == st; }),
                             t.clefChanges.end());
        for (int m = 0; m < measures; ++m)
            if (m == 0 ? wanted[0] != t.baseClef (st) : wanted[(size_t) m] != wanted[(size_t) m - 1])
                t.setClefChange (st, m, wanted[(size_t) m]);
    }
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

namespace
{
/** Empareja cada nota con su final (duración, en ticks del archivo), por índice del evento note-on.

    Algunos archivos (exportados por ciertos programas) traen:
    - notas de duración cero escritas al revés en el mismo instante: primero el note-off y después
      el note-on. Leídas tal cual, la nota no termina hasta la siguiente vez que suena esa tecla
      (a veces decenas de compases después). Aquí se reconocen y se les da una duración razonable:
      la de las notas que empiezan con ella (el acorde), o una corchea, sin pisar la siguiente nota igual;
    - la misma tecla pulsada otra vez antes de soltarla: se empareja en orden (la primera con el primer
      final) y la anterior se corta donde empieza la siguiente, para no dibujar dos notas iguales encima. */
/** Duración de cada nota (índice del note-on -> ticks del archivo), leída como la lee un
    reproductor: cada final cierra la nota de esa tecla que lleva más tiempo sonando; un final
    sin nota abierta no hace nada. En 'unsure' quedan las notas cuyo final llegó antes que su
    principio (el archivo no dice cuánto duran: suenan hasta el siguiente final de esa tecla). */
struct Paired
{
    std::map<int, double> length;
    std::set<int> unsure;
};

Paired pairNotes (const juce::MidiMessageSequence& seq, int)
{
    struct Pending { int index; double start; bool unsure; };
    struct Found { int index, channel, pitch; double start, length; };
    std::map<std::pair<int, int>, std::deque<Pending>> open;
    std::vector<Found> notes;
    Paired out;

    const int count = seq.getNumEvents();
    const double endTime = count > 0 ? seq.getEndTime() : 0.0;
    for (int k = 0; k < count;)
    {
        // Todos los eventos del mismo instante juntos
        const double time = seq.getEventPointer (k)->message.getTimeStamp();
        int j = k;
        while (j < count && juce::exactlyEqual (seq.getEventPointer (j)->message.getTimeStamp(), time))
            ++j;
        std::map<std::pair<int, int>, std::vector<int>> onsHere;
        for (int e = k; e < j; ++e)
        {
            const auto& m = seq.getEventPointer (e)->message;
            if (m.isNoteOn())
                onsHere[{ m.getChannel(), m.getNoteNumber() }].push_back (e);
        }
        std::set<std::pair<int, int>> strayOff; // finales sin nota abierta en este instante
        for (int e = k; e < j; ++e)
        {
            const auto& m = seq.getEventPointer (e)->message;
            if (! m.isNoteOff())
                continue;
            const std::pair<int, int> key { m.getChannel(), m.getNoteNumber() };
            if (auto& q = open[key]; ! q.empty())
            {
                notes.push_back ({ q.front().index, key.first, key.second, q.front().start, time - q.front().start });
                if (q.front().unsure) out.unsure.insert (q.front().index);
                q.pop_front();
            }
            else
                strayOff.insert (key);
        }
        for (auto& [key, list] : onsHere)
            for (int e : list)
                open[key].push_back ({ e, time, strayOff.count (key) > 0 });
        k = j;
    }
    // Las que no terminan nunca: hasta el final de la pista (como en un reproductor)
    for (auto& [key, q] : open)
        for (auto& p : q)
        {
            notes.push_back ({ p.index, key.first, key.second, p.start, juce::jmax (1.0, endTime - p.start) });
            out.unsure.insert (p.index);
        }

    // Al volver a sonar la misma tecla, la nota anterior se corta (como hace el sintetizador)
    std::sort (notes.begin(), notes.end(), [] (const Found& a, const Found& b) { return a.start < b.start; });
    std::map<std::pair<int, int>, double> nextStart;
    for (auto it = notes.rbegin(); it != notes.rend(); ++it)
    {
        const std::pair<int, int> key { it->channel, it->pitch };
        if (auto f = nextStart.find (key); f != nextStart.end() && f->second > it->start)
            it->length = std::min (it->length, f->second - it->start);
        nextStart[key] = it->start;
    }

    for (auto& n : notes)
        out.length[n.index] = std::max (n.length, 1.0);
    return out;
}
} // namespace

/** Sílabas del archivo a la pista. En MIDI, una sílaba sin espacio detrás sigue en la siguiente
    (si la siguiente tampoco empieza con espacio ni con salto de línea): aquí lleva '-' al final. */
template <typename Raw>
static void addLyrics (Song& s, Track& t, const std::vector<Raw>& raw)
{
    bool anySpace = false;
    for (auto& r : raw)
        anySpace = anySpace || r.raw.containsAnyOf (" \t/\\") ;
    for (size_t i = 0; i < raw.size(); ++i)
    {
        auto text = raw[i].raw.removeCharacters ("/\\\r\n");
        const bool endsWord = text.endsWithChar (' ') || text.endsWithChar ('\t');
        text = text.trim();
        if (text.isEmpty())
            continue;
        if (anySpace && ! endsWord && ! text.endsWithChar ('-') && i + 1 < raw.size())
        {
            const auto next = raw[i + 1].raw;
            if (! (next.startsWithChar (' ') || next.startsWithChar ('/') || next.startsWithChar ('\\')))
                text << "-";
        }
        if (auto* existing = t.lyricAt (raw[i].tick))
            text = existing->text + " " + text; // dos sílabas en la misma nota
        t.setLyric (raw[i].tick, text, s.newId());
    }
}

bool hasGliss (const Track& t)
{
    return std::any_of (t.notes.begin(), t.notes.end(), [] (const Note& n) { return n.gliss; });
}

std::vector<juce::MidiMessage> glissSetup (int channel)
{
    // RPN 0 (margen del pitch bend) = kGlissBendRange semitonos; luego RPN nulo
    return { juce::MidiMessage::controllerEvent (channel, 101, 0), juce::MidiMessage::controllerEvent (channel, 100, 0),
             juce::MidiMessage::controllerEvent (channel, 6, kGlissBendRange), juce::MidiMessage::controllerEvent (channel, 38, 0),
             juce::MidiMessage::controllerEvent (channel, 101, 127), juce::MidiMessage::controllerEvent (channel, 100, 127) };
}

void glissEvents (const Track& t, const Note& n, int channel, const std::function<void (double, const juce::MidiMessage&)>& add)
{
    const auto* target = t.glissTarget (n);
    if (target == nullptr || target->pitch == n.pitch)
        return;
    const int semis = juce::jlimit (-kGlissBendRange, kGlissBendRange, target->pitch - n.pitch);
    const double from = n.start + n.length * 0.4, to = n.start + n.length;
    const int steps = juce::jlimit (8, 64, (int) ((to - from) / 10.0));
    for (int i = 1; i <= steps; ++i)
    {
        const double f = (double) i / steps;
        const int value = juce::jlimit (0, 16383, 8192 + (int) std::lround (semis * f / kGlissBendRange * 8191.0));
        add (from + (to - from) * f - (i == steps ? 1.0 : 0.0), juce::MidiMessage::pitchWheel (channel, value));
    }
    add (to, juce::MidiMessage::pitchWheel (channel, 8192)); // la nota siguiente, ya sin desviar
}

/** Los cambios de tempo de un MIDI, al mapa de tempo de la obra. Si son pocos (indicaciones de la
    partitura), se ven todos; si son muchos (una interpretación con rubato), suenan pero no se ven. */
void applyMidiTempos (Song& s, std::vector<std::pair<int, double>> tempos)
{
    s.tempoChanges.clear();
    if (tempos.empty())
        return; // el del MIDI sin tempo: 120 (lo que dice la norma), o lo que hubiera
    std::stable_sort (tempos.begin(), tempos.end(), [] (const auto& a, const auto& b) { return a.first < b.first; });
    // Si el primero no está al principio, antes va el de la norma (120)
    s.tempo = tempos.front().first <= 0 ? juce::jlimit (5.0, 600.0, tempos.front().second) : 120.0;
    double last = s.tempo;
    for (auto& [tick, bpm] : tempos)
    {
        if (tick <= 0) { s.tempo = juce::jlimit (5.0, 600.0, bpm); last = s.tempo; continue; }
        if (std::abs (bpm - last) < 0.01) continue;
        s.tempoChanges[tick] = { juce::jlimit (5.0, 600.0, bpm), true };
        last = bpm;
    }
    // Pocos: indicaciones de la partitura (se ven). Muchos (uno o más por compás): una interpretación,
    // con su rubato: suenan, pero no se escriben (llenarían la partitura de ♩ = ...)
    const bool sparse = (int) s.tempoChanges.size() <= juce::jmax (4, s.numMeasures() / 4);
    if (! sparse)
        for (auto& [tick, c] : s.tempoChanges)
            c.written = false;
}

PlayingRead& readingDefaults() noexcept
{
    static PlayingRead r;
    return r;
}

bool& drumsApart() noexcept
{
    static bool apart = true;
    return apart;
}

bool importMidi (const juce::File& file, Song& song, juce::String& error)
{
    juce::FileInputStream in (file);
    juce::MidiFile midi;
    if (! in.openedOk() || ! midi.readFrom (in, false) /* sin los note-off que JUCE inventa: el emparejado es de pairNotes */)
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
    bool haveTimeSig = false, haveKey = false;
    std::vector<std::pair<int, double>> tempos; // todos los cambios de tempo (tick, negras por minuto)

    // Letra: eventos de letra (FF 05); en los karaoke (.kar), los de texto (FF 01)
    bool karaoke = file.hasFileExtension ("kar");
    for (int i = 0; i < midi.getNumTracks() && ! karaoke; ++i)
        for (auto* ev : *midi.getTrack (i))
            if (ev->message.isTextMetaEvent() && ev->message.getMetaEventType() == 1
                && ev->message.getTextFromTextMetaEvent().startsWith ("@K"))
            {
                karaoke = true;
                break;
            }
    struct RawLyric { int tick; juce::String raw; };
    std::vector<std::vector<RawLyric>> orphanLyrics; // de pistas sin notas: se reparten al final

    for (int i = 0; i < midi.getNumTracks(); ++i)
    {
        juce::MidiMessageSequence seq (*midi.getTrack (i));
        const auto paired = pairNotes (seq, format);

        juce::String name;
        std::vector<RawLyric> rawLyrics;
        std::map<int, std::vector<Note>> byChannel;
        std::map<int, std::vector<MidiEvent>> eventsByChannel;

        for (int e = 0; e < seq.getNumEvents(); ++e)
        {
            const auto& m = seq.getEventPointer (e)->message;
            const double time = m.getTimeStamp();

            if (m.isTempoMetaEvent())
            {
                if (m.getTempoSecondsPerQuarterNote() > 0.0)
                    tempos.push_back ({ juce::roundToInt (time * scale), 60.0 / m.getTempoSecondsPerQuarterNote() });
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
            else if (m.isTextMetaEvent() && (m.getMetaEventType() == 5 || (karaoke && m.getMetaEventType() == 1)))
            {
                const auto text = m.getTextFromTextMetaEvent();
                if (! text.startsWith ("@") && text.trim().removeCharacters ("/\\").isNotEmpty())
                    rawLyrics.push_back ({ juce::roundToInt (time * scale), text });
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
                Note n;
                n.id = 0;
                n.start = juce::roundToInt (time * scale);
                const auto it = paired.length.find (e);
                n.length = juce::jmax (1, juce::roundToInt ((it != paired.length.end() ? it->second : format / 4.0) * scale));
                n.unsure = paired.unsure.count (e) > 0;
                n.pitch = m.getNoteNumber();
                n.velocity = m.getVelocity();
                byChannel[m.getChannel()].push_back (n);
            }
        }

        if (byChannel.empty() && ! rawLyrics.empty())
            orphanLyrics.push_back (rawLyrics);
        bool lyricsPlaced = false;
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
            bool haveProgram = false;
            for (auto ev : eventsByChannel[channel])
            {
                if (ev.tick == 0 && ev.type == MidiEvent::Type::ProgramChange) { t.program = ev.data1; haveProgram = true; continue; }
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
            if (! lyricsPlaced && ! rawLyrics.empty())
            {
                addLyrics (s, t, rawLyrics);
                lyricsPlaced = true;
            }

            // Instrumento: el del archivo; si no trae, el que dice el nombre de la pista ("Flute" -> 73)
            bool drums = false;
            const int guess = guessProgramFromName (t.name, drums);
            if (! haveProgram && guess >= 0 && t.channel != 10 && ! drums)
                t.program = guess;
            // Batería: canal 10 con un juego de batería válido (p. ej. "Electric Drum Kit" con el
            // programa 118 -> juego electrónico, 24)
            if (t.channel == 10)
            {
                t.program = gmDrumKitName (t.program) != nullptr ? t.program : (drums ? guess : 0);
                percussion::adopt (t, true);
            }
            // Todas las pistas, con el General MIDI del sintetizador interno: el mismo "aparato" para
            // todas (sin desfases de latencia entre dispositivos) y sin depender de ningún plugin
            t.synthPatch = SynthPatch::newTrackPatch().toJson();
        }
    }

    // Letra de pistas sin notas (muchos karaoke la llevan aparte): a la pista con más notas que
    // empiecen justo donde va cada sílaba
    for (auto& lyrics : orphanLyrics)
    {
        int best = -1, bestHits = 0;
        for (int ti = 0; ti < (int) s.tracks.size(); ++ti)
        {
            std::set<int> onsets;
            for (auto& n : s.tracks[(size_t) ti].notes)
                onsets.insert (n.start);
            int hits = 0;
            for (auto& l : lyrics)
                hits += onsets.count (l.tick) > 0 ? 1 : 0;
            if (hits > bestHits && s.tracks[(size_t) ti].lyrics.empty())
            {
                best = ti;
                bestHits = hits;
            }
        }
        if (best >= 0)
            addLyrics (s, s.tracks[(size_t) best], lyrics);
    }

    // La batería, una pista por instrumento, antes de leer las dinámicas: cada una lleva las suyas
    if (drumsApart())
        for (size_t i = 0; i < s.tracks.size(); ++i)
        {
            if (s.tracks[i].percussion == 0 || percussion::piecesIn (s.tracks[i]).size() < 2) continue;
            const auto whole = s.tracks[i].name;
            auto parts = percussion::split (s, s.tracks[i], [&s] { return s.newId(); });
            for (auto& p : parts)
                for (size_t k = 0; k < s.tracks.size(); ++k)
                    if (k != i && s.tracks[k].name == p.name) { p.name << " (" << whole << ")"; break; } // (dos baterías: de cuál es)
            const auto count = parts.size();
            s.tracks.erase (s.tracks.begin() + (int) i);
            s.tracks.insert (s.tracks.begin() + (int) i, std::make_move_iterator (parts.begin()), std::make_move_iterator (parts.end()));
            i += count - 1;
        }

    if (s.tracks.empty())
        s.addTrack ("Pista 1", Clef::Treble);
    // Pasajes muy agudos o muy graves: claves 8va / 8vb, para que no queden tantas notas fuera del pentagrama
    for (auto& t : s.tracks)
        chooseOctaveClefs (s, t);

    // Las dinámicas, leídas de cómo está tocada cada pista (dinámicas, reguladores y acentos), y la fuerza
    // de cada nota traducida a su matiz respecto a ellas: suena exactamente como el MIDI, y mandan los símbolos
    // (la fuerza original de cada nota se guarda siempre: de ella se puede volver a leer)
    s.reading = readingDefaults();
    for (auto& t : s.tracks)
        for (auto& n : t.notes)
            n.played = n.velocity;
    dynamicsFromPlaying::applyAll (s, s.reading);

    // El mapa de tempo: el primero (si es al principio) es el de la obra; los demás, cambios
    applyMidiTempos (s, tempos);
    // Y el tempo de lo tocado, leído con el mismo ajuste que las dinámicas (suena igual: cada pulso guarda su rubato)
    tempoFromPlaying::apply (s, s.reading);

    song = std::move (s);
    return true;
}
} // namespace ss::io
