// AudioEngine.cpp
#include "AudioEngine.h"
#include "BasicSynth.h"
#include <algorithm>
#include <cmath>

namespace ss
{
AudioEngine::AudioEngine (PluginManager& p) : plugins (p)
{
    collector.reset (sampleRate);
}

AudioEngine::~AudioEngine()
{
    shutdown();
}

void AudioEngine::initialise (const juce::XmlElement* savedState)
{
    deviceManager.initialise (0, 2, savedState, true);

    // La primera vez, activa todos los teclados MIDI conectados.
    if (savedState == nullptr)
        for (auto& d : juce::MidiInput::getAvailableDevices())
            deviceManager.setMidiInputDeviceEnabled (d.identifier, true);

    deviceManager.addMidiInputDeviceCallback ({}, this);
    deviceManager.addAudioCallback (this);
}

void AudioEngine::shutdown()
{
    deviceManager.removeAudioCallback (this);
    deviceManager.removeMidiInputDeviceCallback ({}, this);
    deviceManager.closeAudioDevice();

    std::vector<std::unique_ptr<Slot>> old;
    {
        const juce::ScopedLock sl (lock);
        old.swap (slots);
    }
    old.clear();
}

//==============================================================================
void AudioEngine::prepare (juce::AudioProcessor& p)
{
    p.setRateAndBufferSizeDetails (sampleRate, blockSize);
    p.prepareToPlay (sampleRate, blockSize);
}

AudioEngine::Slot* AudioEngine::findSlot (uint32_t trackId) const
{
    for (auto& s : slots)
        if (s->trackId == trackId)
            return s.get();
    return nullptr;
}

void AudioEngine::syncTracks (const Song& song)
{
    // Crea los instrumentos que falten (fuera del bloqueo: puede tardar).
    std::vector<std::unique_ptr<Slot>> toAdd;
    for (auto& t : song.tracks)
    {
        bool exists;
        {
            const juce::ScopedLock sl (lock);
            exists = findSlot (t.id) != nullptr;
        }
        if (! exists)
        {
            auto slot = std::make_unique<Slot>();
            slot->trackId = t.id;
            slot->processor = std::make_unique<BasicSynth>();
            slot->name = slot->processor->getName();
            prepare (*slot->processor);
            toAdd.push_back (std::move (slot));
        }
    }

    std::vector<std::unique_ptr<Slot>> removed;
    {
        const juce::ScopedLock sl (lock);
        for (auto& s : toAdd)
            slots.push_back (std::move (s));

        for (auto it = slots.begin(); it != slots.end();)
        {
            const bool stillThere = std::any_of (song.tracks.begin(), song.tracks.end(),
                                                 [&] (const Track& t) { return t.id == (*it)->trackId; });
            if (stillThere) { ++it; continue; }
            removed.push_back (std::move (*it));
            it = slots.erase (it);
        }
    }
    removed.clear(); // se destruyen aquí, en el hilo de mensajes y sin el bloqueo
}

void AudioEngine::updateSequence (const Song& song)
{
    const bool anySolo = std::any_of (song.tracks.begin(), song.tracks.end(), [] (const Track& t) { return t.solo; });

    struct Prepared
    {
        uint32_t id;
        std::vector<Event> events;
        float volume, pan;
        bool audible;
    };
    std::vector<Prepared> prepared;

    for (auto& t : song.tracks)
    {
        Prepared p { t.id, {}, t.volume, t.pan, ! t.mute && (! anySolo || t.solo) };
        p.events.reserve (t.notes.size() * 2);
        for (auto& n : t.notes)
        {
            p.events.push_back ({ (double) n.start, juce::MidiMessage::noteOn (t.channel, n.pitch, (juce::uint8) n.velocity) });
            p.events.push_back ({ (double) n.end(), juce::MidiMessage::noteOff (t.channel, n.pitch) });
        }
        // A igual tiempo, primero los note-off para no cortar notas repetidas.
        std::stable_sort (p.events.begin(), p.events.end(), [] (const Event& a, const Event& b)
        {
            if (! juce::exactlyEqual (a.tick, b.tick)) return a.tick < b.tick;
            return a.message.isNoteOff() && ! b.message.isNoteOff();
        });
        prepared.push_back (std::move (p));
    }

    const juce::ScopedLock sl (lock);
    tempo = song.tempo;
    endTick = song.endTick();
    for (auto& p : prepared)
        if (auto* s = findSlot (p.id))
        {
            s->events.swap (p.events);
            s->volume = p.volume;
            s->pan = p.pan;
            s->audible = p.audible;
        }
}

void AudioEngine::replaceProcessor (uint32_t trackId, std::unique_ptr<juce::AudioProcessor> p,
                                    const juce::String& name, const juce::String& descXml)
{
    std::unique_ptr<juce::AudioProcessor> old;
    {
        const juce::ScopedLock sl (lock);
        if (auto* s = findSlot (trackId))
        {
            old = std::move (s->processor);
            s->processor = std::move (p);
            s->name = name;
            s->descriptionXml = descXml;
        }
    }
    if (old != nullptr)
        old->releaseResources();
}

void AudioEngine::useBasicSynth (uint32_t trackId)
{
    auto synth = std::make_unique<BasicSynth>();
    prepare (*synth);
    const auto name = synth->getName();
    replaceProcessor (trackId, std::move (synth), name, {});
}

void AudioEngine::loadPlugin (uint32_t trackId, const juce::PluginDescription& desc, const juce::MemoryBlock& state,
                              std::function<void (const juce::String&)> done)
{
    plugins.formats.createPluginInstanceAsync (desc, sampleRate, blockSize,
        [this, trackId, desc, state, done] (std::unique_ptr<juce::AudioPluginInstance> instance, const juce::String& error)
        {
            if (instance == nullptr)
            {
                if (done) done (error.isNotEmpty() ? error : "No se pudo cargar " + desc.name);
                return;
            }

            instance->enableAllBuses();
            if (state.getSize() > 0)
                instance->setStateInformation (state.getData(), (int) state.getSize());
            prepare (*instance);

            juce::String xml;
            if (auto x = desc.createXml())
                xml = x->toString();

            replaceProcessor (trackId, std::move (instance), desc.name, xml);
            if (done) done ({});
        });
}

juce::AudioProcessor* AudioEngine::getProcessor (uint32_t trackId)
{
    const juce::ScopedLock sl (lock);
    if (auto* s = findSlot (trackId))
        return s->processor.get();
    return nullptr;
}

juce::String AudioEngine::instrumentName (uint32_t trackId) const
{
    const juce::ScopedLock sl (lock);
    if (auto* s = findSlot (trackId))
        return s->name;
    return {};
}

float AudioEngine::trackLevel (uint32_t trackId) const
{
    const juce::ScopedLock sl (lock);
    if (auto* s = findSlot (trackId))
        return s->peak.load();
    return 0.0f;
}

void AudioEngine::storeInstrumentStates (Song& song)
{
    for (auto& t : song.tracks)
    {
        t.pluginXml.clear();
        t.pluginState.reset();

        const juce::ScopedLock sl (lock);
        if (auto* s = findSlot (t.id))
            if (s->descriptionXml.isNotEmpty() && s->processor != nullptr)
            {
                t.pluginXml = s->descriptionXml;
                s->processor->getStateInformation (t.pluginState);
            }
    }
}

//==============================================================================
void AudioEngine::play (int fromTick)
{
    const juce::ScopedLock sl (lock);
    playTick = fromTick;
    position.store (playTick);
    playing.store (true);
}

void AudioEngine::stop()
{
    const juce::ScopedLock sl (lock);
    playing.store (false);
    for (auto& s : slots)
        s->needsAllNotesOff = true;
}

void AudioEngine::setLiveTrack (uint32_t trackId, int channel)
{
    liveTrack.store (trackId);
    liveChannel.store (juce::jlimit (1, 16, channel));
}

void AudioEngine::previewNote (int pitch, int velocity)
{
    const int channel = liveChannel.load();
    const double now = juce::Time::getMillisecondCounterHiRes() * 0.001;
    collector.addMessageToQueue (juce::MidiMessage::noteOn (channel, pitch, (juce::uint8) velocity).withTimeStamp (now));

    juce::Timer::callAfterDelay (350, [this, channel, pitch]
    {
        collector.addMessageToQueue (juce::MidiMessage::noteOff (channel, pitch)
                                         .withTimeStamp (juce::Time::getMillisecondCounterHiRes() * 0.001));
    });
}

void AudioEngine::handleIncomingMidiMessage (juce::MidiInput*, const juce::MidiMessage& message)
{
    collector.addMessageToQueue (message);

    if (message.isNoteOn() && onMidiNoteOn)
    {
        const int pitch = message.getNoteNumber();
        const int velocity = message.getVelocity();
        juce::MessageManager::callAsync ([this, pitch, velocity]
        {
            if (onMidiNoteOn) onMidiNoteOn (pitch, velocity);
        });
    }
}

//==============================================================================
void AudioEngine::audioDeviceAboutToStart (juce::AudioIODevice* device)
{
    const juce::ScopedLock sl (lock);
    sampleRate = device->getCurrentSampleRate();
    blockSize = device->getCurrentBufferSizeSamples();
    collector.reset (sampleRate);
    liveMidi.ensureSize (2048);
    trackMidi.ensureSize (4096);
    scratch.setSize (32, juce::jmax (blockSize, 4096));

    for (auto& s : slots)
        if (s->processor != nullptr)
            prepare (*s->processor);
}

void AudioEngine::audioDeviceStopped()
{
    const juce::ScopedLock sl (lock);
    for (auto& s : slots)
        if (s->processor != nullptr)
            s->processor->releaseResources();
}

void AudioEngine::audioDeviceIOCallbackWithContext (const float* const*, int,
                                                    float* const* outputs, int numOutputs, int numSamples,
                                                    const juce::AudioIODeviceCallbackContext&)
{
    for (int ch = 0; ch < numOutputs; ++ch)
        if (outputs[ch] != nullptr)
            juce::FloatVectorOperations::clear (outputs[ch], numSamples);

    liveMidi.clear();
    collector.removeNextBlockOfMessages (liveMidi, numSamples);

    const juce::ScopedLock sl (lock);

    if (numSamples > scratch.getNumSamples())
        return; // bloque más grande de lo previsto: silencio antes que un fallo

    const bool isPlaying = playing.load();
    const double ticksPerSample = tempo * kPPQ / (60.0 * sampleRate);
    const double startTick = playTick;
    const double stopTick = startTick + numSamples * ticksPerSample;
    const uint32_t live = liveTrack.load();
    const int channel = liveChannel.load();
    float masterMax = 0.0f;

    for (auto& slotPtr : slots)
    {
        auto& slot = *slotPtr;
        if (slot.processor == nullptr)
            continue;

        trackMidi.clear();

        if (slot.needsAllNotesOff)
        {
            for (int c = 1; c <= 16; ++c)
            {
                trackMidi.addEvent (juce::MidiMessage::allNotesOff (c), 0);
                trackMidi.addEvent (juce::MidiMessage::allSoundOff (c), 0);
            }
            slot.needsAllNotesOff = false;
        }

        if (isPlaying && ! slot.events.empty())
        {
            auto it = std::lower_bound (slot.events.begin(), slot.events.end(), startTick,
                                        [] (const Event& e, double t) { return e.tick < t; });
            for (; it != slot.events.end() && it->tick < stopTick; ++it)
            {
                const int offset = juce::jlimit (0, numSamples - 1, (int) ((it->tick - startTick) / ticksPerSample));
                trackMidi.addEvent (it->message, offset);
            }
        }

        if (slot.trackId == live)
            for (const auto meta : liveMidi)
            {
                auto m = meta.getMessage();
                if (m.getChannel() > 0)
                    m.setChannel (channel);
                trackMidi.addEvent (m, meta.samplePosition);
            }

        auto& proc = *slot.processor;
        const int numChannels = juce::jlimit (1, scratch.getNumChannels(),
                                              juce::jmax (proc.getTotalNumInputChannels(), proc.getTotalNumOutputChannels()));
        juce::AudioBuffer<float> buffer (scratch.getArrayOfWritePointers(), numChannels, numSamples);
        buffer.clear();
        proc.processBlock (buffer, trackMidi);

        const float gain = slot.audible || slot.trackId == live ? slot.volume : 0.0f;
        const float angle = (slot.pan + 1.0f) * juce::MathConstants<float>::pi * 0.25f;
        const float gains[2] = { gain * std::cos (angle) * 1.41421356f, gain * std::sin (angle) * 1.41421356f };

        float peak = 0.0f;
        for (int ch = 0; ch < juce::jmin (2, numOutputs); ++ch)
        {
            if (outputs[ch] == nullptr) continue;
            const int src = juce::jmin (ch, numChannels - 1);
            juce::FloatVectorOperations::addWithMultiply (outputs[ch], buffer.getReadPointer (src), gains[ch], numSamples);
            peak = juce::jmax (peak, buffer.getMagnitude (src, 0, numSamples) * gains[ch]);
        }
        slot.peak.store (juce::jmax (peak, slot.peak.load() * 0.85f));
    }

    const float master = masterVolume.load();
    for (int ch = 0; ch < juce::jmin (2, numOutputs); ++ch)
        if (outputs[ch] != nullptr)
        {
            juce::FloatVectorOperations::multiply (outputs[ch], master, numSamples);
            masterMax = juce::jmax (masterMax, juce::FloatVectorOperations::findMaximum (outputs[ch], numSamples));
        }
    masterPeak.store (juce::jmax (masterMax, masterPeak.load() * 0.85f));

    if (isPlaying)
    {
        playTick = stopTick;
        position.store (playTick);
        if (playTick > endTick + kPPQ * 2)
        {
            playing.store (false);
            for (auto& s : slots)
                s->needsAllNotesOff = true;
        }
    }
}
} // namespace ss
