// AudioEngine.cpp
#include "AudioEngine.h"
#include <limits>
#include "StreamAudio.h"
#include "../net/CastServer.h"
#include "../util/AppLog.h"
#include "AudioInput.h"
#if JUCE_WASM
 #include <emscripten.h>
 #include <emscripten/threading.h>
#endif
#include "../model/GeneralMidi.h"
#include "../model/SongIO.h"
#include "BasicSynth.h"
#include "Sampler.h"
#include "Dx7Synth.h"
#include "AdditiveSynth.h"
#include <algorithm>
#include <cmath>

namespace ss
{
AudioEngine::AudioEngine (PluginManager& p) : plugins (p)
{
    masterSlot = std::make_unique<Slot>();
    masterSlot->trackId = masterId;
    collector.reset (sampleRate);
    for (auto& lane : inputLanes)
        lane.collector.reset (sampleRate);
    juce::Reverb::Parameters params;
    params.roomSize = 0.7f;
    params.damping = 0.4f;
    params.wetLevel = 1.0f;
    params.dryLevel = 0.0f;
    params.width = 1.0f;
    reverb.setParameters (params);
    chorus.setRate (0.8f);
    chorus.setDepth (0.35f);
    chorus.setCentreDelay (9.0f);
    chorus.setFeedback (0.0f);
    chorus.setMix (1.0f);
}

AudioEngine::~AudioEngine()
{
    disableAudioInput();
    shutdown();
}

juce::String AudioEngine::enableAudioInput (double& sampleRate)
{
   #if JUCE_WASM
    // En el navegador: el micrófono (o la entrada que elija el navegador) con getUserMedia. El permiso
    // se pide ahora y llega después; si se niega, lastError lo dice
    audioinput::lastError() = {};
    static float micBuffer[2 * 8192];
    sampleRate = MAIN_THREAD_EM_ASM_DOUBLE ({ return Module.juceMicStart ? Module.juceMicStart ($0, 8192, wasmMemory) : 0; }, micBuffer);
    if (sampleRate <= 0)
        return txt ("Este navegador no deja grabar audio.");
    return {};
   #else
    // La entrada se abre aparte, en su propio aparato y a su propia frecuencia: la salida no se toca y
    // no hay que igualar frecuencias (en Windows, el micrófono suele ir a 48000 y la salida a 44100, y
    // juntos daban el error de que no comparten frecuencia). La muestra se guarda con la frecuencia
    // del micrófono y se toca a la de la salida. Con ASIO (un solo aparato a la vez), sus entradas.
    if (recordDevice != nullptr)
    {
        sampleRate = recordDevice->getCurrentSampleRate();
        return {};
    }
    auto* type = deviceManager.getCurrentDeviceTypeObject();
    if (type == nullptr)
        return txt ("No hay aparato de audio.");
    if (type->getTypeName() == "ASIO")
    {
        auto setup = deviceManager.getAudioDeviceSetup();
        auto* device = deviceManager.getCurrentAudioDevice();
        if (device == nullptr || device->getActiveInputChannels().countNumberOfSetBits() == 0)
        {
            setup.useDefaultInputChannels = false;
            setup.inputChannels.clear();
            setup.inputChannels.setRange (0, 2, true);
            const auto error = deviceManager.setAudioDeviceSetup (setup, true);
            device = deviceManager.getCurrentAudioDevice();
            if (device == nullptr || device->getActiveInputChannels().countNumberOfSetBits() == 0)
                return error.isNotEmpty() ? error : juce::String (txt ("Este aparato ASIO no tiene entradas."));
        }
        sampleRate = device->getCurrentSampleRate();
        return {};
    }
    type->scanForDevices();
    const auto names = type->getDeviceNames (true);
    if (names.isEmpty())
        return txt ("No hay ninguna entrada de audio (micrófono, línea...).");
    auto name = recordInputName;
    if (! names.contains (name))
        name = names[juce::jlimit (0, names.size() - 1, type->getDefaultDeviceIndex (true))];
    recordDevice.reset (type->createDevice ({}, name));
    if (recordDevice == nullptr)
        return txt ("No se pudo abrir la entrada «") + name + "».";
    juce::BigInteger chans;
    chans.setRange (0, juce::jlimit (1, 2, recordDevice->getInputChannelNames().size()), true);
    const auto error = recordDevice->open (chans, {}, 0.0, 0); // a su frecuencia de siempre
    if (error.isNotEmpty())
    {
        recordDevice.reset();
        return txt ("No se pudo abrir la entrada «") + name + "»: " + error;
    }
    recordDevice->start (&recordCallback);
    sampleRate = recordDevice->getCurrentSampleRate();
    return {};
   #endif
}

void AudioEngine::disableAudioInput()
{
   #if JUCE_WASM
    MAIN_THREAD_EM_ASM ({ if (Module.juceMicStop) Module.juceMicStop(); });
   #else
    if (recordDevice != nullptr)
    {
        recordDevice->stop();
        recordDevice->close(); // se suelta el micrófono
        recordDevice.reset();
    }
   #endif
}

void AudioEngine::initialise (const juce::XmlElement* savedState, const juce::StringArray& midiOff)
{
    for (auto& o : midiOff)
        midiInputsOff[o.upToFirstOccurrenceOf ("\t", false, false)] = o.fromFirstOccurrenceOf ("\t", false, false);
    deviceManager.initialise (0, 2, savedState, true);
   #if ! JUCE_WASM
    // La 0.53 abría la entrada junto con la salida (y en Windows, con frecuencias distintas, salía un
    // error al arrancar). La entrada ya va aparte: la salida, sola (salvo con ASIO, que es uno solo)
    if (auto* type = deviceManager.getCurrentDeviceTypeObject(); type != nullptr && type->getTypeName() != "ASIO")
    {
        auto setup = deviceManager.getAudioDeviceSetup();
        if (setup.inputDeviceName.isNotEmpty() || ! setup.inputChannels.isZero())
        {
            setup.inputDeviceName = {};
            setup.inputChannels.clear();
            setup.useDefaultInputChannels = false;
            deviceManager.setAudioDeviceSetup (setup, true);
        }
    }
   #endif

    // Todos los teclados que haya, menos los apagados a propósito. Antes, solo los que estaban abiertos la última vez:
    // uno que una vez no se dejó abrir (en Windows, lo tenía otro programa) se quedaba apagado para siempre, y ni
    // desenchufarlo lo recuperaba
    for (auto& d : midiInputDevices())
        connectedMidiInputs.insert (d.identifier);
    openMidiInputs();
    for (auto& d : juce::MidiOutput::getAvailableDevices())
        connectedMidiOutputs.insert (d.identifier);
    deviceManager.addChangeListener (this);
    // Los que se conectan después se abren al aparecer
    midiListConnection = juce::MidiDeviceListConnection::make ([this] { midiDevicesChanged(); });
    midiWatch = std::make_unique<MidiWatch> ([this] { midiDevicesChanged(); });

    deviceManager.addMidiInputDeviceCallback ({}, this);
    deviceManager.addAudioCallback (this);
}

bool AudioEngine::ensureOutputDevice (juce::String& chosen)
{
    chosen = {};
    if (deviceManager.getCurrentAudioDevice() != nullptr)
        return true;
   #if JUCE_WASM
    return false;
   #else
    // Por latencia: lo primero, lo que menos tarda en sonar (y sin quitarle el sonido a otros programas)
    const juce::StringArray order { "ASIO", "Windows Audio (Low Latency Mode)", "Windows Audio", "DirectSound",
                                    "Windows Audio (Exclusive Mode)", "CoreAudio", "JACK", "ALSA" };
    std::vector<juce::AudioIODeviceType*> types;
    for (auto* t : deviceManager.getAvailableDeviceTypes())
        types.push_back (t);
    auto rank = [&order] (juce::AudioIODeviceType* t) { const int i = order.indexOf (t->getTypeName()); return i < 0 ? 100 : i; };
    std::stable_sort (types.begin(), types.end(), [&rank] (auto* a, auto* b) { return rank (a) < rank (b); });
    for (auto* type : types)
    {
        type->scanForDevices();
        const auto names = type->getDeviceNames (false);
        if (names.isEmpty())
            continue;
        const int first = juce::jmax (0, type->getDefaultDeviceIndex (false));
        for (int k = 0; k < names.size(); ++k)
        {
            const auto name = names[(first + k) % names.size()];
            deviceManager.setCurrentAudioDeviceType (type->getTypeName(), true);
            auto setup = deviceManager.getAudioDeviceSetup();
            setup.outputDeviceName = name;
            setup.useDefaultOutputChannels = true;
            if (type->getTypeName() != "ASIO")
            {
                setup.inputDeviceName = {};
                setup.inputChannels.clear();
                setup.useDefaultInputChannels = false;
            }
            const auto error = deviceManager.setAudioDeviceSetup (setup, true);
            if (error.isEmpty() && deviceManager.getCurrentAudioDevice() != nullptr)
            {
                chosen = type->getTypeName() + ": " + name;
                return true;
            }
        }
    }
    return false;
   #endif
}

/** Cierra lo que se ha desenchufado: en Windows, mientras siga abierto, sigue en la lista, y al volver no se nota. */
void AudioEngine::dropUnpluggedMidi()
{
    if (midiWatch == nullptr) return;
    auto dead = [this] (const juce::String& id) { return midiWatch->hasGone (id) || ! MidiWatch::isPresent (id); };
    auto ids = connectedMidiInputs;
    ids.insert (midiInputsOpen.begin(), midiInputsOpen.end());
    for (auto& id : ids)
        if (dead (id))
        {
            midiInputsOpen.erase (id); // (no es apagarlo a propósito)
            if (deviceManager.isMidiInputDeviceEnabled (id)) deviceManager.setMidiInputDeviceEnabled (id, false);
            connectedMidiInputs.erase (id);
        }
    for (auto it = connectedMidiOutputs.begin(); it != connectedMidiOutputs.end();)
        it = dead (*it) ? connectedMidiOutputs.erase (it) : std::next (it); // (las abiertas de aparatos que no estaban se cierran abajo)
    std::vector<std::unique_ptr<juce::MidiOutput>> closing;
    for (auto it = openOutputs.begin(); it != openOutputs.end();)
    {
        if (! dead (it->first)) { ++it; continue; }
        if (it->second != nullptr)
        {
            const juce::ScopedLock sl (lock);
            for (auto& s : slots)
                if (s->output == it->second.get())
                    s->output = nullptr;
        }
        closing.push_back (std::move (it->second));
        it = openOutputs.erase (it);
    }
    closing.clear();
    midiWatch->forgetGone();
}

/** Cierra todos los puertos MIDI, de entrada y de salida, y poco después los vuelve a abrir con la lista renovada: lo que
    hace reiniciar el programa, sin reiniciarlo. Windows puede no enterarse de un aparato recién enchufado mientras el
    programa tenga algún puerto abierto. */
void AudioEngine::restartMidi()
{
    midiInputsOpen.clear(); // (cerrarlas ahora no es apagarlas a propósito)
    for (auto& d : juce::MidiInput::getAvailableDevices())
        if (deviceManager.isMidiInputDeviceEnabled (d.identifier))
            deviceManager.setMidiInputDeviceEnabled (d.identifier, false);
    std::vector<std::unique_ptr<juce::MidiOutput>> closing;
    {
        const juce::ScopedLock sl (lock);
        for (auto& s : slots)
            s->output = nullptr;
    }
    for (auto& [id, out] : openOutputs)
        if (out != nullptr)
        {
            for (int c = 1; c <= 16; ++c)
                out->sendMessageNow (juce::MidiMessage::allNotesOff (c));
            closing.push_back (std::move (out));
        }
    openOutputs.clear();
    closing.clear();
    connectedMidiInputs.clear();
    connectedMidiOutputs.clear();
    juce::Timer::callAfterDelay (350, [this, alive = std::weak_ptr<int> (midiRestart)]
    {
        if (alive.expired()) return;
        midiDevicesChanged(); // (abre las entradas, y avisa: las salidas de las pistas se abren al saberlo)
    });
}

void AudioEngine::midiDevicesChanged()
{
    const auto inputsBefore = connectedMidiInputs, outputsBefore = connectedMidiOutputs;
    dropUnpluggedMidi();
    std::set<juce::String> inputs, outputs;
    for (auto& d : midiInputDevices())  inputs.insert (d.identifier);
    for (auto& d : juce::MidiOutput::getAvailableDevices())
        if (MidiWatch::isPresent (d.identifier)) outputs.insert (d.identifier);
    // (lo que se ha ido y ha vuelto, también cuenta: hay que abrirlo de nuevo)
    const bool changed = inputs != inputsBefore || outputs != outputsBefore
                         || inputs != connectedMidiInputs || outputs != connectedMidiOutputs;
    if (midiWatch != nullptr && midiWatch->arrivalUnanswered (changed))
    {
        restartMidi(); // (se ha enchufado algo y la lista sigue igual: como al reiniciar el programa)
        return;
    }

    // Un teclado que vuelve: el de antes seguía contando como abierto, con la conexión ya muerta. Se abre de nuevo
    for (auto& id : inputs)
        if (connectedMidiInputs.count (id) == 0 && deviceManager.isMidiInputDeviceEnabled (id))
        {
            deviceManager.setMidiInputDeviceEnabled (id, false);
            deviceManager.setMidiInputDeviceEnabled (id, true);
        }
    openMidiInputs();
    {
        // De los que se han ido, ninguna tecla apretada (el piloto se quedaba encendido)
        const juce::SpinLock::ScopedLockType sl (midiActivity.nameLock);
        const auto names = midiInputDevices();
        for (auto& [name, d] : midiActivity.devices)
            if (std::none_of (names.begin(), names.end(), [&n = name] (const auto& x) { return x.name == n; }))
                d.held.reset();
    }

    // Las salidas: fuera las de lo que se ha ido, y las que se quedaron muertas o no se pudieron abrir y ahora están
    // (se vuelven a abrir al preparar las pistas)
    std::vector<std::unique_ptr<juce::MidiOutput>> gone;
    for (auto it = openOutputs.begin(); it != openOutputs.end();)
    {
        const bool here = outputs.count (it->first) > 0, before = connectedMidiOutputs.count (it->first) > 0;
        if (here && before && it->second != nullptr) { ++it; continue; }
        if (it->second != nullptr)
        {
            const juce::ScopedLock sl (lock);
            for (auto& s : slots)
                if (s->output == it->second.get())
                    s->output = nullptr;
        }
        gone.push_back (std::move (it->second));
        it = openOutputs.erase (it);
    }
    gone.clear(); // fuera del cerrojo del sonido
    connectedMidiInputs = std::move (inputs);
    connectedMidiOutputs = std::move (outputs);
    if (changed && onMidiDevicesChanged)
        onMidiDevicesChanged();
}

/** Abierta y sirviendo. En la web, abrirla se pide y la respuesta llega después: lo sabe la página. */
bool AudioEngine::midiInputWorks (const juce::String& identifier) const
{
    if (! deviceManager.isMidiInputDeviceEnabled (identifier)) return false;
   #if JUCE_WASM
    return MAIN_THREAD_EM_ASM_INT ({ return Module.juceMidiIsRefused && Module.juceMidiIsRefused (UTF8ToString ($0)) ? 1 : 0; }, identifier.toRawUTF8()) == 0;
   #else
    return true;
   #endif
}

bool AudioEngine::anyMidiRefused() const
{
   #if JUCE_WASM
    return MAIN_THREAD_EM_ASM_INT ({ return Module.juceMidiAnyRefused && Module.juceMidiAnyRefused() ? 1 : 0; }) != 0;
   #else
    return midiRefused;
   #endif
}

bool AudioEngine::openMidiInputs()
{
   #if JUCE_WASM
    MAIN_THREAD_EM_ASM ({ if (Module.juceMidiRetry) Module.juceMidiRetry(); });
   #endif
    bool any = false;
    std::set<juce::String> open;
    midiRefused = false;
    for (auto& d : midiInputDevices())
    {
        const bool was = midiInputWorks (d.identifier);
        const bool off = midiInputIsOff (d.identifier, d.name);
        if (! was && ! off)
            deviceManager.setMidiInputDeviceEnabled (d.identifier, true);
        if (deviceManager.isMidiInputDeviceEnabled (d.identifier)) open.insert (d.identifier);
        if (midiInputWorks (d.identifier))
            any = any || ! was;
        else if (! off)
            midiRefused = true;
    }
    midiInputsOpen = std::move (open); // (ya: el aviso del cambio llega después, y lo hecho aquí no cuenta como «a propósito»)
    return any;
}

void AudioEngine::reopenMidiInputs (bool alsoOff)
{
    const auto devices = midiInputDevices();
    midiInputsOpen.clear(); // (cerrarlas ahora no es apagarlas a propósito)
    for (auto& d : devices)
        if (deviceManager.isMidiInputDeviceEnabled (d.identifier))
            deviceManager.setMidiInputDeviceEnabled (d.identifier, false);
    if (alsoOff)
        for (auto& d : devices)
            if (midiInputsOff.erase (d.identifier) > 0 && onMidiInputsOff) tellMidiInputsOff();
    openMidiInputs();
}

void AudioEngine::tellMidiInputsOff()
{
    juce::StringArray off;
    for (auto& [id, name] : midiInputsOff) off.add (id + "\t" + name);
    if (onMidiInputsOff) onMidiInputsOff (off);
}

juce::StringArray AudioEngine::refusedMidiInputs() const
{
    juce::StringArray names;
    for (auto& d : midiInputDevices())
        if (! midiInputWorks (d.identifier) && ! midiInputIsOff (d.identifier, d.name))
            names.addIfNotAlreadyThere (d.name);
    return names;
}

void AudioEngine::changeListenerCallback (juce::ChangeBroadcaster*)
{
    // Uno que estaba abierto, sigue enchufado y ya no lo está: lo ha apagado quien usa el programa. Y al revés
    bool changed = false;
    for (auto& d : midiInputDevices())
    {
        if (deviceManager.isMidiInputDeviceEnabled (d.identifier))
        {
            midiInputsOpen.insert (d.identifier);
            changed = midiInputsOff.erase (d.identifier) > 0 || changed;
        }
        else if (midiInputsOpen.erase (d.identifier) > 0)
            changed = midiInputsOff.insert ({ d.identifier, d.name }).second || changed;
    }
    if (changed) tellMidiInputsOff();
}

void AudioEngine::shutdown()
{
    onPluginProgress = nullptr;
    forgetPendingPlugins();
    midiListConnection = {};
    deviceManager.removeChangeListener (this);
    deviceManager.removeAudioCallback (this);
    deviceManager.removeMidiInputDeviceCallback ({}, this);
    deviceManager.closeAudioDevice();

    std::vector<std::unique_ptr<Slot>> old;
    {
        const juce::ScopedLock sl (lock);
        old.swap (slots);
        old.push_back (std::move (masterSlot));
        masterSlot = std::make_unique<Slot>();
        masterSlot->trackId = masterId;
    }
    old.clear();
    attic.clear();

    for (auto& [id, out] : openOutputs)
        if (out != nullptr)
        {
            for (int c = 1; c <= 16; ++c)
                out->sendMessageNow (juce::MidiMessage::allNotesOff (c));
            out->stopBackgroundThread();
        }
    openOutputs.clear();
}

//==============================================================================
void AudioEngine::prepare (juce::AudioProcessor& p)
{
    p.setRateAndBufferSizeDetails (sampleRate, blockSize);
    p.prepareToPlay (sampleRate, blockSize);
}

void AudioEngine::prepareEffects()
{
    reverb.setSampleRate (sampleRate);
    reverb.reset();
    chorus.prepare ({ sampleRate, (juce::uint32) juce::jmax (blockSize, 4096), 2 });
    chorus.reset();
}

AudioEngine::Slot* AudioEngine::findSlot (uint32_t trackId) const
{
    if (trackId == masterId)
        return masterSlot.get();
    for (auto& s : slots)
        if (s->trackId == trackId)
            return s.get();
    return nullptr;
}

juce::MidiOutput* AudioEngine::openOutput (const juce::String& identifier)
{
    if (identifier.isEmpty())
        return nullptr;

    auto it = openOutputs.find (identifier);
    if (it != openOutputs.end())
        return it->second.get();

    auto out = juce::MidiOutput::openDevice (identifier);
    if (out != nullptr)
        out->startBackgroundThread();
    auto* raw = out.get();
    openOutputs[identifier] = std::move (out); // se guarda también si falla, para no reintentarlo sin parar
    return raw;
}

void AudioEngine::syncTracks (const Song& song, bool keepRemoved)
{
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
            if (auto it = attic.find (t.id); it != attic.end()) // vuelve (se ha deshecho lo que la quitó): con lo suyo
            {
                auto back = std::move (it->second);
                attic.erase (it);
                if (back->processor != nullptr) prepare (*back->processor);
                for (auto& fx : back->inserts) if (fx.processor != nullptr) prepare (*fx.processor);
                back->needsAllNotesOff = true;
                toAdd.push_back (std::move (back));
                continue;
            }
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
    if (keepRemoved)
        for (auto& s : removed) if (s != nullptr) attic[s->trackId] = std::move (s);
    removed.clear();
}

void AudioEngine::updateSequence (const Song& song)
{
    const bool anySolo = std::any_of (song.tracks.begin(), song.tracks.end(), [] (const Track& t) { return t.solo; });

    struct Prepared
    {
        uint32_t id;
        std::vector<Event> events;
        std::vector<juce::MidiMessage> setup;
        juce::MidiOutput* output;
        std::atomic<int>* outputCount = nullptr;
        int channel;
        float volume, pan, reverbSend, chorusSend;
        bool audible;
        juce::uint32 inputLanes = 0;
    };
    std::vector<Prepared> prepared;
    const auto segments = song.playOrder();
    // Los teclados propios de las pistas: cada uno, de una sola; un carril por pista
    std::vector<InputRoute> routes;
    std::vector<juce::uint32> lanes, onlyOwn;
    const auto owned = keyboards.owners (song);
    for (auto& t : song.tracks)
    {
        if (std::none_of (owned.begin(), owned.end(), [&t] (const auto& o) { return o.second == t.id; }) || lanes.size() >= (size_t) maxInputLanes)
            continue;
        for (auto& [device, id] : owned)
            if (id == t.id)
                routes.push_back ({ device, id, (int) lanes.size() });
        lanes.push_back (t.id);
        // Suena solo con los suyos. (Si no hay ninguno conectado, elegida la toca el que haya: que no se quede muda)
        if (std::any_of (routes.begin(), routes.end(), [this, &t] (const InputRoute& r) { return r.track == t.id && keyboards.isConnected (r.device); }))
            onlyOwn.push_back (t.id);
    }
    auto lanesOf = [&lanes] (const Track& t)
    {
        const auto it = std::find (lanes.begin(), lanes.end(), t.id);
        return it != lanes.end() ? 1u << (int) (it - lanes.begin()) : 0u;
    };

    for (auto& t : song.tracks)
    {
        const int ch = channelFor (t);
        auto& sent = outputCounts[t.midiOutput];
        if (sent == nullptr) sent = std::make_unique<std::atomic<int>> (0);
        Prepared p { t.id, {}, {}, openOutput (t.midiOutput), sent.get(), ch, t.volume, t.pan,
                     t.reverb / 127.0f, t.chorus / 127.0f, ! t.mute && (! anySolo || t.solo),
                     lanesOf (t) };

        // La partitura se toca tramo a tramo (las repeticiones repiten tramos);
        // las dinámicas y reguladores cambian la velocidad, y las marcas de pedal envían el controlador 64.
        p.events.reserve ((t.notes.size() * 2 + t.events.size()) * segments.size());
        const auto playCtx = song.playContext (t); // (la fuerza típica de la pista y los acentos del compás)
        const bool hasPedal = std::any_of (t.marks.begin(), t.marks.end(), [] (const Mark& m)
                                           { return m.type == Mark::Type::PedalDown || m.type == Mark::Type::PedalUp; });
        for (auto& seg : segments)
        {
            auto map = [&seg] (int scoreTick) { return (double) (seg.perfStart + scoreTick - seg.scoreStart); };
            auto inSeg = [&seg] (int tick) { return tick >= seg.scoreStart && tick < seg.scoreEnd; };
            if (hasPedal)
                p.events.push_back ({ map (seg.scoreStart), juce::MidiMessage::controllerEvent (ch, 64, t.pedalDownAt (seg.scoreStart) ? 127 : 0) });
            for (auto& e : t.events)
                if (inSeg (e.tick))
                    p.events.push_back ({ map (e.tick), io::toMidiMessage (e, ch) });
            for (auto& mk : t.marks)
                if (inSeg (mk.tick) && (mk.type == Mark::Type::PedalDown || mk.type == Mark::Type::PedalUp))
                    p.events.push_back ({ map (mk.tick), juce::MidiMessage::controllerEvent (ch, 64, mk.type == Mark::Type::PedalDown ? 127 : 0) });
            for (auto& n : t.notes)
            {
                if (! inSeg (n.start))
                    continue;
                double off = map (n.start) + t.playedLength (n);
                if (seg.jumpsAfter)
                    off = juce::jmin (off, map (seg.scoreEnd) - 1.0); // antes del salto de la repetición
                p.events.push_back ({ map (n.start), juce::MidiMessage::noteOn (ch, n.pitch, (juce::uint8) juce::jlimit (1, 127, song.playedVelocity (t, n, playCtx))) });
                p.events.push_back ({ off, juce::MidiMessage::noteOff (ch, n.pitch, (juce::uint8) juce::jlimit (0, 127, n.velocityOff)) });
                if (n.gliss)
                    io::glissEvents (t, n, ch, [&] (double tick, const juce::MidiMessage& m)
                    {
                        if (! seg.jumpsAfter || tick < seg.scoreEnd)
                            p.events.push_back ({ (double) seg.perfStart + tick - seg.scoreStart, m });
                    });
            }
        }
        std::stable_sort (p.events.begin(), p.events.end(), [] (const Event& a, const Event& b)
        {
            if (! juce::exactlyEqual (a.tick, b.tick)) return a.tick < b.tick;
            return a.message.isNoteOff() && ! b.message.isNoteOff();
        });

        // Glissandos: margen del pitch bend (también para el sintetizador interno y los plugins)
        if (io::hasGliss (t))
            for (auto& m : io::glissSetup (ch))
                p.setup.push_back (m);
        // Mensajes de configuración (como al empezar a reproducir en Midisoft)
        if (p.output != nullptr)
        {
            if (t.program >= 0)
            {
                if (t.gsBankSelect)
                {
                    p.setup.push_back (juce::MidiMessage::controllerEvent (ch, 0, t.bank & 127));
                    p.setup.push_back (juce::MidiMessage::controllerEvent (ch, 32, 0));
                }
                // Canal 10: solo juegos de batería válidos (si no, el GS de Windows se queda callado)
                p.setup.push_back (juce::MidiMessage::programChange (ch, ch == 10 ? validDrumKit (t.program & 127) : (t.program & 127)));
            }
            p.setup.push_back (juce::MidiMessage::controllerEvent (ch, 7, juce::jlimit (0, 127, (int) (t.volume / 1.2f * 127.0f))));
            p.setup.push_back (juce::MidiMessage::controllerEvent (ch, 10, juce::jlimit (0, 127, (int) ((t.pan + 1.0f) * 63.5f))));
            p.setup.push_back (juce::MidiMessage::controllerEvent (ch, 91, t.reverb & 127));
            p.setup.push_back (juce::MidiMessage::controllerEvent (ch, 93, t.chorus & 127));
        }
        prepared.push_back (std::move (p));
    }

    // El mapa de tempo, en ticks de la interpretación: el tempo al empezar cada trozo y sus cambios dentro
    std::vector<std::pair<double, double>> newTempo;
    if (segments.empty())
    {
        newTempo.push_back ({ 0.0, song.tempo });
        for (auto& [t, c] : song.tempoChanges)
            newTempo.push_back ({ (double) t, c.bpm });
    }
    for (auto& seg : segments)
    {
        newTempo.push_back ({ (double) seg.perfStart, song.tempoAt (seg.scoreStart) });
        for (auto it = song.tempoChanges.upper_bound (seg.scoreStart); it != song.tempoChanges.end() && it->first < seg.scoreEnd; ++it)
            newTempo.push_back ({ (double) (seg.perfStart + it->first - seg.scoreStart), it->second.bpm });
    }
    std::stable_sort (newTempo.begin(), newTempo.end(), [] (const auto& a, const auto& b) { return a.first < b.first; });

    const juce::ScopedLock sl (lock);
    tempo = song.tempo;
    perfTempo = std::move (newTempo);
    {
        const juce::SpinLock::ScopedLockType sl2 (segmentLock);
        playSegments = segments;
    }
    endTick = segments.empty() ? song.endTick()
                               : segments.back().perfStart + (segments.back().scoreEnd - segments.back().scoreStart);
    updateLoopPerf();
    ticksPerBeat = song.ticksPerBeat();
    ticksPerMeasure = song.ticksPerMeasure();

    // Clics del metrónomo, compás a compás (los compases pueden cambiar; las repeticiones repiten)
    std::vector<std::pair<double, bool>> newClicks;
    double perfEnd = 0.0;
    for (auto& seg : segments)
    {
        for (int m = song.measureAt (seg.scoreStart); song.measureStart (m) < seg.scoreEnd; ++m)
        {
            const int start = song.measureStart (m), beat = song.timeSigAt (m).beat(), end = song.measureStart (m + 1);
            for (int t = start; t < end && t < seg.scoreEnd; t += beat)
                newClicks.push_back ({ (double) (seg.perfStart + t - seg.scoreStart), t == start });
        }
        perfEnd = seg.perfStart + (seg.scoreEnd - seg.scoreStart);
    }
    {
        // Después del final (grabando se sigue), con el último compás
        const auto last = song.timeSigAt (song.numMeasures());
        for (int k = 0; k < 400 * last.num; ++k)
            newClicks.push_back ({ perfEnd + (double) k * last.beat(), k % last.num == 0 });
    }
    {
        const juce::ScopedLock sl (lock);
        clicks = std::move (newClicks);
    }
    // Un teclado que cambia de pista con una tecla apretada: el final de esa nota ya no le llega a la de antes
    std::vector<juce::uint32> loseKeyboard;
    {
        const juce::SpinLock::ScopedLockType sl (laneLock);
        for (auto& r : inputRoutes)
            if (std::find (routes.begin(), routes.end(), r) == routes.end())
                loseKeyboard.push_back (r.track);
        if (routes != inputRoutes || onlyOwn != ownInputTracks)
            loseKeyboard.push_back (liveTrack.load());
        inputRoutes = std::move (routes);
        ownInputTracks = std::move (onlyOwn);
        trackShifts.clear();
        for (auto& t : song.tracks)
            if (t.transposesInput())
                trackShifts[t.id] = t.inputOctaves * 12 + t.inputSemitones;
    }
    for (const auto id : loseKeyboard)
        if (auto* s = findSlot (id))
            s->needsAllNotesOff = true;
    for (auto& p : prepared)
        if (auto* s = findSlot (p.id))
        {
            if (s->output != p.output && s->output != nullptr)
                s->needsAllNotesOff = true;
            const bool setupChanged = s->setup.size() != p.setup.size()
                                   || ! std::equal (s->setup.begin(), s->setup.end(), p.setup.begin(),
                                                    [] (const juce::MidiMessage& a, const juce::MidiMessage& b)
                                                    { return a.getRawDataSize() == b.getRawDataSize()
                                                          && std::memcmp (a.getRawData(), b.getRawData(), (size_t) a.getRawDataSize()) == 0; });
            s->events.swap (p.events);
            s->setup.swap (p.setup);
            s->setupPending = s->setupPending || setupChanged || s->output != p.output;
            s->output = p.output;
            s->outputCount = p.outputCount;
            s->channel = p.channel;
            s->volume = p.volume;
            s->pan = p.pan;
            s->reverbSend = p.reverbSend;
            s->chorusSend = p.chorusSend;
            s->audible = p.audible;
            s->inputLanes = p.inputLanes;
            const bool covered = renderPlay != nullptr
                && std::find (renderPlay->source->tracks.begin(), renderPlay->source->tracks.end(), s->trackId) != renderPlay->source->tracks.end();
            if (covered && ! s->covered) s->needsAllNotesOff = true;
            s->covered = covered;
        }
    // Las pistas del motor que no son de esta obra, calladas: al escuchar la de otro (Social, en
    // directo) mis pistas siguen en el motor, pero no deben sonar a la vez
    for (auto& s : slots)
        if (std::none_of (prepared.begin(), prepared.end(), [&] (const Prepared& p) { return p.id == s->trackId; })
            && ! s->events.empty())
        {
            std::vector<Event> none;
            s->events.swap (none);
            s->needsAllNotesOff = true;
            s->inputLanes = 0;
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

void AudioEngine::createPlugin (const juce::PluginDescription& desc, PluginReady ready)
{
    pluginQueue.push_back ({ desc, std::move (ready) });
    ++pluginsTotal;
    if (! creatingPlugin) nextPlugin();
}

void AudioEngine::nextPlugin()
{
    if (pluginQueue.empty())
    {
        const int all = pluginsTotal;
        creatingPlugin = false;
        pluginsDone = pluginsTotal = 0;
        if (all > 0 && onPluginProgress) onPluginProgress ({}, all, all);
        return;
    }
    creatingPlugin = true;
    if (onPluginProgress) onPluginProgress (pluginQueue.front().desc.name, pluginsDone, pluginsTotal);
    // El respiro: que se dibuje el aviso (y se atienda al ratón) antes de ponerse con él
    juce::Timer::callAfterDelay (30, [this, alive = std::weak_ptr<int> (pluginBatch)]
    {
        if (alive.expired() || pluginQueue.empty()) return;
        auto job = std::move (pluginQueue.front());
        pluginQueue.pop_front();
        const auto name = job.desc.name;
        if (onPluginLoad) onPluginLoad (name, true); // marca: si el programa se cierra ahora, se sabrá cuál fue
        plugins.formats.createPluginInstanceAsync (job.desc, sampleRate, blockSize,
            [this, alive, name, ready = std::move (job.ready)] (std::unique_ptr<juce::AudioPluginInstance> instance, const juce::String& error)
            {
                if (alive.expired()) return; // (era de la obra anterior, o el motor ya no está)
                ready (std::move (instance), error);
                if (onPluginLoad) onPluginLoad (name, false);
                if (alive.expired()) return;
                ++pluginsDone;
                nextPlugin();
            });
    });
}

bool AudioEngine::hasPlugins (uint32_t trackId) const
{
    const juce::ScopedLock sl (lock);
    for (auto& s : slots)
        if (s->trackId == trackId)
            return dynamic_cast<juce::AudioPluginInstance*> (s->processor.get()) != nullptr
                || std::any_of (s->inserts.begin(), s->inserts.end(), [] (const auto& fx) { return fx.processor != nullptr; });
    return false;
}

void AudioEngine::forgetPendingPlugins()
{
    pluginBatch = std::make_shared<int> (0);
    pluginQueue.clear();
    const bool busy = creatingPlugin;
    creatingPlugin = false;
    pluginsDone = pluginsTotal = 0;
    if (busy && onPluginProgress) onPluginProgress ({}, 0, 0);
}

void AudioEngine::loadPlugin (uint32_t trackId, const juce::PluginDescription& desc, const juce::MemoryBlock& state,
                              std::function<void (const juce::String&)> done)
{
    if (Sampler::isSamplerDescription (desc))
    {
        // El instrumento de muestras es del programa: se crea aquí mismo
        auto sampler = std::make_unique<Sampler>();
        if (state.getSize() > 0)
            sampler->setStateInformation (state.getData(), (int) state.getSize());
        prepare (*sampler);
        juce::String xml;
        if (auto x = Sampler::description().createXml())
            xml = x->toString();
        replaceProcessor (trackId, std::move (sampler), desc.name, xml);
        if (done) done ({});
        return;
    }
    if (Dx7Synth::isDx7Description (desc))
    {
        auto synth = std::make_unique<Dx7Synth>(); // (también del programa)
        if (state.getSize() > 0)
            synth->setStateInformation (state.getData(), (int) state.getSize());
        prepare (*synth);
        juce::String xml;
        if (auto x = Dx7Synth::description().createXml())
            xml = x->toString();
        replaceProcessor (trackId, std::move (synth), desc.name, xml);
        if (done) done ({});
        return;
    }
    if (AdditiveSynth::isAdditiveDescription (desc))
    {
        auto synth = std::make_unique<AdditiveSynth>(); // (también del programa)
        if (state.getSize() > 0)
            synth->setStateInformation (state.getData(), (int) state.getSize());
        prepare (*synth);
        juce::String xml;
        if (auto x = AdditiveSynth::description().createXml())
            xml = x->toString();
        replaceProcessor (trackId, std::move (synth), desc.name, xml);
        if (done) done ({});
        return;
    }
    createPlugin (desc,
        [this, trackId, desc, state, done] (std::unique_ptr<juce::AudioPluginInstance> instance, const juce::String& error)
        {
            if (instance == nullptr)
            {
                if (done) done (error.isNotEmpty() ? error : "No se pudo cargar " + desc.name);
                return;
            }

            askForStereo (*instance);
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

void AudioEngine::loadInsert (uint32_t trackId, int slotIndex, const juce::PluginDescription& desc, const juce::MemoryBlock& state,
                              bool bypass, std::function<void (const juce::String&)> done)
{
    if (slotIndex < 0 || slotIndex >= Track::numInserts)
        return;
    createPlugin (desc,
        [this, trackId, slotIndex, desc, state, bypass, done] (std::unique_ptr<juce::AudioPluginInstance> instance, const juce::String& error)
        {
            if (instance == nullptr)
            {
                if (done) done (error.isNotEmpty() ? error : "No se pudo cargar " + desc.name);
                return;
            }
            askForStereo (*instance);
            if (state.getSize() > 0)
                instance->setStateInformation (state.getData(), (int) state.getSize());
            prepare (*instance);

            juce::String xml;
            if (auto x = desc.createXml())
                xml = x->toString();

            std::unique_ptr<juce::AudioProcessor> old;
            {
                const juce::ScopedLock sl (lock);
                if (auto* s = findSlot (trackId))
                {
                    auto& fx = s->inserts[(size_t) slotIndex];
                    old = std::move (fx.processor);
                    fx.processor = std::move (instance);
                    fx.name = desc.name;
                    fx.descriptionXml = xml;
                    fx.bypass = bypass;
                    fx.monoIn = fx.processor->getBusCount (true) > 0 && fx.processor->getMainBusNumInputChannels() == 1;
                    fx.monoOut = fx.processor->getMainBusNumOutputChannels() == 1;
                }
                else
                    old = std::move (instance); // la pista ya no existe
            }
            if (old != nullptr)
                old->releaseResources();
            if (done) done ({});
        });
}

void AudioEngine::clearMasterInserts()
{
    std::vector<std::unique_ptr<juce::AudioProcessor>> old;
    {
        const juce::ScopedLock sl (lock);
        for (auto& fx : masterSlot->inserts)
        {
            if (fx.processor != nullptr) old.push_back (std::move (fx.processor));
            fx = {};
        }
    }
    for (auto& p : old)
        p->releaseResources();
}

void AudioEngine::askForStereo (juce::AudioProcessor& p)
{
    p.enableAllBuses();
    if (p.getBusCount (false) == 0)
        return;
    const auto stereo = juce::AudioChannelSet::stereo();
    const auto now = p.getBusesLayout();
    const bool hasInput = p.getBusCount (true) > 0;
    if ((! hasInput || now.getMainInputChannelSet() == stereo) && now.getMainOutputChannelSet() == stereo)
        return;
    // Entrada y salida en estéreo; si no, también sin las demás entradas (la de «sidechain»); y si no, al menos la salida
    auto both = now;
    if (hasInput) both.inputBuses.getReference (0) = stereo;
    both.outputBuses.getReference (0) = stereo;
    auto alone = both;
    for (int i = 1; i < alone.inputBuses.size(); ++i)  alone.inputBuses.getReference (i) = juce::AudioChannelSet::disabled();
    for (int i = 1; i < alone.outputBuses.size(); ++i) alone.outputBuses.getReference (i) = juce::AudioChannelSet::disabled();
    auto outOnly = now;
    outOnly.outputBuses.getReference (0) = stereo;
    if (! p.setBusesLayout (both) && ! p.setBusesLayout (alone) && ! p.setBusesLayout (outOnly))
        p.setBusesLayout (now);
}

void AudioEngine::runInsert (juce::AudioProcessor& p, bool monoIn, bool monoOut, juce::AudioBuffer<float>& scratch, int& channels, int numSamples, juce::MidiBuffer& midi)
{
    const int fxChannels = juce::jlimit (1, scratch.getNumChannels(), juce::jmax (2, p.getTotalNumInputChannels(), p.getTotalNumOutputChannels()));
    if (monoIn && channels > 1)
    {
        scratch.addFrom (0, 0, scratch, 1, 0, numSamples);
        scratch.applyGain (0, 0, numSamples, 0.5f);
        channels = 1;
    }
    // Un sonido mono alimenta los dos canales del efecto
    for (int ch = channels; ch < fxChannels; ++ch)
        scratch.copyFrom (ch, 0, scratch, channels == 1 ? 0 : ch % channels, 0, numSamples);
    juce::AudioBuffer<float> buffer (scratch.getArrayOfWritePointers(), fxChannels, numSamples);
    midi.clear();
    p.processBlock (buffer, midi);
    if (monoOut && fxChannels > 1)
        scratch.copyFrom (1, 0, scratch, 0, 0, numSamples);
    channels = juce::jmax (2, channels, juce::jmin (fxChannels, p.getTotalNumOutputChannels()));
}

std::pair<int, int> AudioEngine::insertChannels (uint32_t trackId, int slotIndex) const
{
    auto* p = const_cast<AudioEngine*> (this)->getInsert (trackId, slotIndex);
    if (p == nullptr) return { 0, 0 };
    return { p->getBusCount (true) > 0 ? p->getMainBusNumInputChannels() : 0, p->getMainBusNumOutputChannels() };
}

void AudioEngine::processMasterInserts (float* const* outputs, int numOutputs, int numSamples)
{
    bool any = false;
    for (auto& fx : masterSlot->inserts)
        any = any || (fx.processor != nullptr && ! fx.bypass);
    if (! any || numOutputs <= 0 || outputs[0] == nullptr || numSamples > scratch.getNumSamples())
        return;
    // La mezcla, en estéreo, a los canales de trabajo; los efectos, en orden; y de vuelta a la salida
    const float* right = numOutputs > 1 && outputs[1] != nullptr ? outputs[1] : outputs[0];
    scratch.copyFrom (0, 0, outputs[0], numSamples);
    scratch.copyFrom (1, 0, right, numSamples);
    for (auto& fx : masterSlot->inserts)
    {
        if (fx.processor == nullptr || fx.bypass)
            continue;
        int channels = 2;
        runInsert (*fx.processor, fx.monoIn, fx.monoOut, scratch, channels, numSamples, fxMidi);
    }
    juce::FloatVectorOperations::copy (outputs[0], scratch.getReadPointer (0), numSamples);
    if (numOutputs > 1 && outputs[1] != nullptr)
        juce::FloatVectorOperations::copy (outputs[1], scratch.getReadPointer (1), numSamples);
}

void AudioEngine::removeInsert (uint32_t trackId, int slotIndex)
{
    if (slotIndex < 0 || slotIndex >= Track::numInserts)
        return;
    std::unique_ptr<juce::AudioProcessor> old;
    {
        const juce::ScopedLock sl (lock);
        if (auto* s = findSlot (trackId))
        {
            auto& fx = s->inserts[(size_t) slotIndex];
            old = std::move (fx.processor);
            fx = {};
        }
    }
    if (old != nullptr)
        old->releaseResources();
}

void AudioEngine::setInsertBypass (uint32_t trackId, int slotIndex, bool bypass)
{
    const juce::ScopedLock sl (lock);
    if (auto* s = findSlot (trackId))
        if (slotIndex >= 0 && slotIndex < Track::numInserts)
            s->inserts[(size_t) slotIndex].bypass = bypass;
}

juce::AudioProcessor* AudioEngine::getInsert (uint32_t trackId, int slotIndex)
{
    const juce::ScopedLock sl (lock);
    if (auto* s = findSlot (trackId))
        if (slotIndex >= 0 && slotIndex < Track::numInserts)
            return s->inserts[(size_t) slotIndex].processor.get();
    return nullptr;
}

juce::String AudioEngine::insertName (uint32_t trackId, int slotIndex) const
{
    const juce::ScopedLock sl (lock);
    if (auto* s = findSlot (trackId))
        if (slotIndex >= 0 && slotIndex < Track::numInserts)
            return s->inserts[(size_t) slotIndex].name;
    return {};
}

bool AudioEngine::insertBypassed (uint32_t trackId, int slotIndex) const
{
    const juce::ScopedLock sl (lock);
    if (auto* s = findSlot (trackId))
        if (slotIndex >= 0 && slotIndex < Track::numInserts)
            return s->inserts[(size_t) slotIndex].bypass;
    return false;
}

int AudioEngine::numActiveInserts (uint32_t trackId) const
{
    const juce::ScopedLock sl (lock);
    int n = 0;
    if (auto* s = findSlot (trackId))
        for (auto& fx : s->inserts)
            if (fx.processor != nullptr && ! fx.bypass)
                ++n;
    return n;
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

bool AudioEngine::hasPlugin (uint32_t trackId) const
{
    const juce::ScopedLock sl (lock);
    if (auto* s = findSlot (trackId))
        return s->descriptionXml.isNotEmpty();
    return false;
}

float AudioEngine::trackLevel (uint32_t trackId) const
{
    const juce::ScopedLock sl (lock);
    if (auto* s = findSlot (trackId))
        return s->peak.load();
    return 0.0f;
}

void AudioEngine::storeInstrumentIdentities (Song& song) const
{
    const juce::ScopedLock sl (lock);
    for (auto& t : song.tracks)
    {
        t.pluginXml.clear();
        t.inserts.clear();
        for (auto& sp : slots)
        {
            if (sp->trackId != t.id) continue;
            if (sp->descriptionXml.isNotEmpty() && sp->processor != nullptr)
                t.pluginXml = sp->descriptionXml;
            for (int i = 0; i < Track::numInserts; ++i)
            {
                auto& fx = sp->inserts[(size_t) i];
                if (fx.processor == nullptr) continue;
                Track::InsertEffect saved;
                saved.slot = i;
                saved.pluginXml = fx.descriptionXml;
                saved.bypass = fx.bypass;
                t.inserts.push_back (std::move (saved));
            }
        }
    }
}

void AudioEngine::storeInstrumentStates (Song& song)
{
    song.masterInserts.clear();
    {
        const juce::ScopedLock sl (lock);
        for (int i = 0; i < Track::numInserts; ++i)
        {
            auto& fx = masterSlot->inserts[(size_t) i];
            if (fx.processor == nullptr)
                continue;
            Track::InsertEffect saved;
            saved.slot = i;
            saved.pluginXml = fx.descriptionXml;
            saved.bypass = fx.bypass;
            fx.processor->getStateInformation (saved.state);
            song.masterInserts.push_back (std::move (saved));
        }
    }
    for (auto& t : song.tracks)
    {
        t.pluginXml.clear();
        t.pluginState.reset();
        t.synthPatch.clear();
        t.inserts.clear();

        const juce::ScopedLock sl (lock);
        if (auto* s = findSlot (t.id))
        {
            if (s->descriptionXml.isNotEmpty() && s->processor != nullptr)
            {
                t.pluginXml = s->descriptionXml;
                s->processor->getStateInformation (t.pluginState);
            }
            else if (auto* synth = dynamic_cast<BasicSynth*> (s->processor.get()))
                t.synthPatch = synth->getPatch().toJson();
            for (int i = 0; i < Track::numInserts; ++i)
            {
                auto& fx = s->inserts[(size_t) i];
                if (fx.processor == nullptr)
                    continue;
                Track::InsertEffect saved;
                saved.slot = i;
                saved.pluginXml = fx.descriptionXml;
                saved.bypass = fx.bypass;
                fx.processor->getStateInformation (saved.state);
                t.inserts.push_back (std::move (saved));
            }
        }
    }
}

void AudioEngine::storeInternalSynthPatches (Song& song)
{
    for (auto& t : song.tracks)
    {
        const juce::ScopedLock sl (lock);
        if (auto* s = findSlot (t.id))
            if (s->descriptionXml.isEmpty())
                if (auto* synth = dynamic_cast<BasicSynth*> (s->processor.get()))
                {
                    t.pluginXml.clear();
                    t.pluginState.reset();
                    t.synthPatch = synth->getPatch().toJson();
                }
    }
}

//==============================================================================
double AudioEngine::scoreTickFor (double perf) const
{
    const juce::SpinLock::ScopedLockType sl (segmentLock);
    if (perf < 0.0 || playSegments.empty())
        return perf;
    for (auto& s : playSegments)
        if (perf < s.perfStart + (s.scoreEnd - s.scoreStart))
            return s.scoreStart + (perf - s.perfStart);
    const auto& last = playSegments.back();
    return last.scoreStart + (perf - last.perfStart);
}

double AudioEngine::perfTickFor (int scoreTick) const
{
    const juce::SpinLock::ScopedLockType sl (segmentLock);
    for (auto& s : playSegments)
        if (scoreTick >= s.scoreStart && scoreTick < s.scoreEnd)
            return s.perfStart + (scoreTick - s.scoreStart);
    return scoreTick;
}

void AudioEngine::play (int fromTick, int leadInTicks)
{
    const double from = perfTickFor (fromTick);
    const juce::ScopedLock sl (lock);
    playTick = from - leadInTicks;
    position.store (playTick);
    for (auto& s : slots)
        s->setupPending = true;
    playing.store (true);
}

void AudioEngine::playFromPerf (double perfTick)
{
    const juce::ScopedLock sl (lock);
    playTick = perfTick;
    position.store (playTick);
    for (auto& s : slots)
        s->setupPending = true;
    playing.store (true);
}

void AudioEngine::setLoop (int scoreStart, int scoreEnd)
{
    loopScoreStart = scoreStart;
    loopScoreEnd = scoreEnd;
    updateLoopPerf();
}

void AudioEngine::updateLoopPerf()
{
    if (loopScoreEnd <= loopScoreStart)
    {
        loopEndPerf.store (0.0);
        loopStartPerf.store (0.0);
        return;
    }
    // La primera vez que se tocan (si hay repeticiones dentro, se tocan como estén escritas)
    const double a = perfTickFor (loopScoreStart);
    const double b = perfTickFor (loopScoreEnd - 1) + 1.0;
    loopStartPerf.store (a);
    loopEndPerf.store (b > a ? b : 0.0);
}

void AudioEngine::midiReset()
{
    const juce::ScopedLock sl (lock);
    for (auto& s : slots)
    {
        s->needsAllNotesOff = true;
        s->setupPending = true;
    }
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

void AudioEngine::handleIncomingMidiMessage (juce::MidiInput* source, const juce::MidiMessage& message)
{
    midiArrived (source != nullptr ? keyboards.nameOf (source->getIdentifier(), source->getName()) : juce::String(),
                 message, juce::Time::getMillisecondCounterHiRes());
}

juce::Array<juce::MidiDeviceInfo> AudioEngine::midiInputDevices() const
{
    auto devices = juce::MidiInput::getAvailableDevices();
    devices.removeIf ([] (const juce::MidiDeviceInfo& d) { return ! MidiWatch::isPresent (d.identifier); });
    return keyboards.named (devices);
}

juce::uint32 AudioEngine::trackOfInput (const juce::String& device) const
{
    const juce::SpinLock::ScopedLockType sl (laneLock);
    for (auto& r : inputRoutes)
        if (r.device == device)
            return r.track;
    return 0;
}

bool AudioEngine::onlyOwnInputs (juce::uint32 trackId) const
{
    const juce::SpinLock::ScopedLockType sl (laneLock);
    return std::find (ownInputTracks.begin(), ownInputTracks.end(), trackId) != ownInputTracks.end();
}

void AudioEngine::setInputShifts (std::map<juce::String, int> semitones)
{
    const juce::SpinLock::ScopedLockType sl (laneLock);
    deviceShifts.swap (semitones);
}

int AudioEngine::inputShiftOf (const juce::String& device) const
{
    const juce::SpinLock::ScopedLockType sl (laneLock);
    const auto it = deviceShifts.find (device);
    return it != deviceShifts.end() ? it->second : 0;
}

int AudioEngine::inputShift (const juce::String& device, juce::uint32 trackId) const
{
    const juce::SpinLock::ScopedLockType sl (laneLock);
    return shiftFor (device, trackId);
}

int AudioEngine::shiftFor (const juce::String& device, juce::uint32 trackId) const
{
    const auto track = trackShifts.find (trackId);
    if (track == trackShifts.end())
        return 0; // (percusión, o no es de esta obra)
    const auto own = deviceShifts.find (device);
    return track->second + (own != deviceShifts.end() ? own->second : 0);
}

void AudioEngine::midiArrived (const juce::String& device, const juce::MidiMessage& message, double ms)
{
    // El monitor (pilotos y Dispositivos): qué llega y de dónde
    {
        const auto* raw = message.getRawData();
        const int size = message.getRawDataSize();
        if (size > 0 && (raw[0] == 0xFE || raw[0] == 0xF8))
            ++midiActivity.alive;
        else if (size > 0)
        {
            midiActivity.last = (juce::uint32) raw[0] | (size > 1 ? (juce::uint32) raw[1] << 8 : 0u) | (size > 2 ? (juce::uint32) raw[2] << 16 : 0u);
            ++midiActivity.in;
        }
        if (device.isNotEmpty())
        {
            const juce::SpinLock::ScopedLockType sl (midiActivity.nameLock);
            if (midiActivity.lastFrom != device)
                midiActivity.lastFrom = device;
            if (size > 0 && raw[0] != 0xFE && raw[0] != 0xF8) // (la señal de vida no es tocar)
            {
                auto& d = midiActivity.devices[device];
                ++d.count;
                if (message.isNoteOn())       d.held.set ((size_t) message.getNoteNumber());
                else if (message.isNoteOff()) d.held.reset ((size_t) message.getNoteNumber());
                else if (message.isAllNotesOff() || message.isAllSoundOff()) d.held.reset();
            }
        }
    }
    // Lo mismo, por otro puerto del mismo teclado: ya ha llegado (sonaba dos veces, o en otra pista)
    const bool copy = keyboards.isCopy (device, message, ms);
    if (keyboards.takeChanged())
        juce::MessageManager::callAsync ([this] { if (onKeyboardsChanged) onKeyboardsChanged(); });
    if (copy)
        return;

    // De un teclado que tiene su pista (Track::midiInputs): a ella; si no, a la pista elegida, menos si tiene los suyos
    int lane = -1;
    bool heard = true;
    auto sound = message; // (como suena: transpuesta)
    {
        const juce::SpinLock::ScopedLockType sl (laneLock);
        juce::uint32 track = liveTrack.load();
        if (device.isNotEmpty())
        {
            for (auto& r : inputRoutes)
                if (r.device == device) { lane = r.lane; track = r.track; break; }
            heard = lane >= 0 || std::find (ownInputTracks.begin(), ownInputTracks.end(), track) == ownInputTracks.end();
        }
        if (message.isNoteOnOrOff() || message.isAftertouch())
        {
            auto& held = soundingAs[device];
            const int key = message.getChannel() * 128 + message.getNoteNumber();
            int note = message.getNoteNumber() + shiftFor (device, track);
            if (note < 0 || note > 127) note = -1;
            if (message.isNoteOn())
                held[key] = note;
            else if (const auto it = held.find (key); it != held.end())
            {
                note = it->second;
                if (message.isNoteOff()) held.erase (it);
            }
            if (note >= 0) sound.setNoteNumber (note);
            else           heard = false;
        }
    }
    if (midiThru.load() && heard)
        (lane >= 0 ? inputLanes[(size_t) lane].collector : collector).addMessageToQueue (sound);

    if ((message.isNoteOnOrOff() || message.isController() || message.isPitchWheel()) && onMidiInput)
    {
        const double tick = scoreTickFor (position.load());
        juce::MessageManager::callAsync ([this, message, tick, device]
        {
            if (onMidiInput) onMidiInput (message, tick, device);
        });
    }
}

//==============================================================================
void AudioEngine::audioDeviceError (const juce::String& message)
{
    applog::write ("Error del aparato de audio: " + message);
}

void AudioEngine::audioDeviceAboutToStart (juce::AudioIODevice* device)
{
    applog::write ("Audio: " + device->getTypeName() + " / " + device->getName() + ", "
                   + juce::String (device->getCurrentSampleRate()) + " Hz, " + juce::String (device->getCurrentBufferSizeSamples()) + " muestras");
    const juce::ScopedLock sl (lock);
    sampleRate = device->getCurrentSampleRate();
    blockSize = device->getCurrentBufferSizeSamples();
    prepareAll();
}

void AudioEngine::prepareAll()
{
    collector.reset (sampleRate);
    for (auto& lane : inputLanes)
    {
        lane.collector.reset (sampleRate);
        lane.midi.ensureSize (1024);
    }
    liveMidi.ensureSize (2048);
    trackMidi.ensureSize (4096);
    const int maxBlock = juce::jmax (blockSize, 4096);
    scratch.setSize (32, maxBlock);
    reverbBus.setSize (2, maxBlock);
    chorusBus.setSize (2, maxBlock);
    prepareEffects();

    for (auto& s : slots)
    {
        if (s->processor != nullptr)
            prepare (*s->processor);
        for (auto& fx : s->inserts)
            if (fx.processor != nullptr)
                prepare (*fx.processor);
    }
    for (auto& fx : masterSlot->inserts)
        if (fx.processor != nullptr)
            prepare (*fx.processor);
    fxMidi.ensureSize (256);
}

void AudioEngine::audioDeviceStopped()
{
    const juce::ScopedLock sl (lock);
    for (auto& s : slots)
    {
        if (s->processor != nullptr)
            s->processor->releaseResources();
        for (auto& fx : s->inserts)
            if (fx.processor != nullptr)
                fx.processor->releaseResources();
    }
    for (auto& fx : masterSlot->inserts)
        if (fx.processor != nullptr)
            fx.processor->releaseResources();
}

double AudioEngine::bpmAtPerf (double p) const noexcept
{
    if (perfTempo.empty()) return tempo;
    auto it = std::upper_bound (perfTempo.begin(), perfTempo.end(), p, [] (double v, const auto& e) { return v < e.first; });
    return it == perfTempo.begin() ? perfTempo.front().second : std::prev (it)->second; // antes del principio (la cuenta), el primero
}

double AudioEngine::nextTempoChangeAfter (double p) const noexcept
{
    auto it = std::upper_bound (perfTempo.begin(), perfTempo.end(), p, [] (double v, const auto& e) { return v < e.first; });
    return it == perfTempo.end() ? std::numeric_limits<double>::max() : it->first;
}

double AudioEngine::ticksPerSampleAt (double p) const noexcept
{
    return juce::jmax (1.0, bpmAtPerf (p)) * tempoScale.load() * kPPQ / (60.0 * sampleRate);
}

double AudioEngine::advanceTicks (double p, double samples) const noexcept
{
    for (int guard = 0; samples > 0.0 && guard < 100000; ++guard)
    {
        const double tps = ticksPerSampleAt (p), next = nextTempoChangeAfter (p);
        const double need = (next - p) / tps;
        if (need >= samples)
            return p + samples * tps;
        p = next;
        samples -= need;
    }
    return p;
}

double AudioEngine::samplesBetween (double a, double b) const noexcept
{
    double samples = 0.0;
    for (int guard = 0; a < b && guard < 100000; ++guard)
    {
        const double next = juce::jmin (b, nextTempoChangeAfter (a));
        samples += (next - a) / ticksPerSampleAt (a);
        a = next;
    }
    return samples;
}

void AudioEngine::renderMetronome (float* const* outputs, int numOutputs, int numSamples, double startTick)
{
    // Muestra a muestra, con el tempo que toque (puede cambiar a mitad del bloque)
    double t1 = startTick, ticksPerSample = ticksPerSampleAt (startTick), nextChange = nextTempoChangeAfter (startTick);
    for (int i = 0; i < numSamples; ++i)
    {
        const double t0 = t1;
        t1 = t0 + ticksPerSample;
        if (t1 >= nextChange)
        {
            t1 = advanceTicks (t0, 1.0);
            ticksPerSample = ticksPerSampleAt (t1);
            nextChange = nextTempoChangeAfter (t1);
        }
        bool click = false, downbeat = false;
        if (t1 <= 0.0 || clicks.empty())
        {
            // Compás de entrada (antes del principio): con el compás del principio
            const double nextBeat = std::ceil (t0 / ticksPerBeat) * ticksPerBeat;
            if (nextBeat >= t0 && nextBeat < t1)
            {
                const long beatIndex = (long) std::llround (nextBeat / ticksPerBeat);
                const long beatsPerMeasure = juce::jmax (1, ticksPerMeasure / ticksPerBeat);
                click = true;
                downbeat = ((beatIndex % beatsPerMeasure) + beatsPerMeasure) % beatsPerMeasure == 0;
            }
        }
        else
        {
            auto it = std::lower_bound (clicks.begin(), clicks.end(), std::make_pair (t0, false));
            if (it != clicks.end() && it->first < t1)
            {
                click = true;
                downbeat = it->second;
            }
        }
        if (click)
        {
            // Clic (agudo, como siempre), madera (más agudo y seco) o suave (grave y redondo)
            const bool accent = downbeat && metronomeAccent.load();
            const float volume = metronomeVolume.load();
            switch (metronomeSound.load())
            {
                case 1:  clickFrequency = accent ? 2500.0 : 1800.0; clickEnvelope = accent ? 0.55 : 0.4; clickDecay = 0.9970; break;
                case 2:  clickFrequency = accent ? 1000.0 : 700.0;  clickEnvelope = accent ? 0.4 : 0.28; clickDecay = 0.9992; break;
                default: clickFrequency = accent ? 1600.0 : 1000.0; clickEnvelope = accent ? 0.5 : 0.35; clickDecay = 0.9985; break;
            }
            clickEnvelope *= volume;
            clickPhase = 0.0;
        }

        if (clickEnvelope > 0.0005)
        {
            const float s = (float) (std::sin (clickPhase) * clickEnvelope);
            clickPhase += juce::MathConstants<double>::twoPi * clickFrequency / sampleRate;
            clickEnvelope *= std::pow (clickDecay, 48000.0 / sampleRate);
            for (int ch = 0; ch < juce::jmin (2, numOutputs); ++ch)
                if (outputs[ch] != nullptr)
                    outputs[ch][i] += s;
        }
    }
}

void AudioEngine::audioDeviceIOCallbackWithContext (const float* const* inputs, int numInputs,
                                                    float* const* outputs, int numOutputs, int numSamples,
                                                    const juce::AudioIODeviceCallbackContext&)
{
    audioinput::feed (inputs, numInputs, numSamples); // para grabar (micrófono, línea...), si alguien graba
    for (int ch = 0; ch < numOutputs; ++ch)
        if (outputs[ch] != nullptr)
            juce::FloatVectorOperations::clear (outputs[ch], numSamples);

    liveMidi.clear();
    collector.removeNextBlockOfMessages (liveMidi, numSamples);
    for (auto& lane : inputLanes)
    {
        lane.midi.clear();
        lane.collector.removeNextBlockOfMessages (lane.midi, numSamples);
    }

    {
        const juce::ScopedLock sl (lock);
        if (offline)
            return;
        processBlock (outputs, numOutputs, numSamples);
    }
    // El directo: lo que suena aquí, para quien mira; y lo que llega de quien se mira, a los altavoces
    streamaudio::mixInto (outputs, numOutputs, numSamples, sampleRate);
    streamaudio::capture (outputs, numOutputs, numSamples, sampleRate);
    // A la tele (Chromecast, DLNA): se copia lo que sale; y si la tele escucha, el PC se calla
    cast::capture (outputs, numOutputs, numSamples, sampleRate);
    if (cast::silenceLocal())
        for (int ch = 0; ch < numOutputs; ++ch)
            if (outputs[ch] != nullptr)
                juce::FloatVectorOperations::clear (outputs[ch], numSamples);
    // Por dónde iba en cada momento (para el cursor retrasado: la tele suena más tarde)
    const auto frames = deviceFrames.load() + numSamples;
    auto& h = history[(size_t) (historyWrite.load() % (int) history.size())];
    h.frame.store (frames);
    h.perf.store (position.load());
    h.playing.store (playing.load());
    historyWrite.store (historyWrite.load() + 1);
    deviceFrames.store (frames);
}

double AudioEngine::delayedPosition (double seconds, bool& wasPlaying) const
{
    // Lo último que había hace «seconds» (lo que la tele está sonando ahora)
    const juce::int64 target = deviceFrames.load() - (juce::int64) (seconds * sampleRate);
    const int newest = historyWrite.load() - 1;
    const int size = (int) history.size();
    wasPlaying = false;
    for (int i = newest; i >= 0 && i > newest - size; --i)
    {
        const auto& h = history[(size_t) (i % size)];
        if (h.frame.load() <= target)
        {
            wasPlaying = h.playing.load();
            return scoreTickFor (h.perf.load());
        }
    }
    return positionTicks();
}

void AudioEngine::processBlock (float* const* outputs, int numOutputs, int numSamples)
{

    if (numSamples > scratch.getNumSamples())
        return;

    reverbBus.clear (0, numSamples);
    chorusBus.clear (0, numSamples);

    const bool isPlaying = playing.load();
    const double startTick = playTick;
    double stopTick = advanceTicks (startTick, numSamples); // con el mapa de tempo (puede cambiar a mitad)
    // Sonando lo grabado, manda la grabación: la partitura va a su paso (una grabación de fuera puede
    // irse un poco del mapa de tempo; así no se separan, ni hay saltos al volver a juntarlas)
    if (isPlaying && ! offline && renderPlay != nullptr)
    {
        const double expected = renderPlay->frameAt (startTick);
        if (std::abs (renderPos - expected) > sampleRate * 0.02)
            renderPos = expected; // se ha movido la posición (empezar, saltar, bucle)
        const double follow = renderPlay->tickAtFrame (renderPos + numSamples);
        if (follow > startTick && follow < startTick + 4.0 * (stopTick - startTick) + 1.0)
            stopTick = follow;
    }
    // Bucle: lo que caiga después del final no se toca; el siguiente bloque empieza en el principio
    const double loopA = loopStartPerf.load(), loopB = loopEndPerf.load();
    const bool loopWraps = isPlaying && ! offline && loopB > loopA && startTick < loopB && stopTick >= loopB;
    if (loopWraps)
        stopTick = loopB;
    const uint32_t live = offline ? 0u : liveTrack.load();
    const int channel = liveChannel.load();
    const double blockMs = 1000.0 * numSamples / sampleRate;
    float masterMax = 0.0f;

    for (auto& slotPtr : slots)
    {
        auto& slot = *slotPtr;
        trackMidi.clear();

        // Pista callada (mute, o solo en otra) que no se puede callar bajándole el volumen: la que se toca con un
        // teclado (la elegida, o la que tiene el suyo), que ha de oírse, y la que va a un puerto MIDI. En esas no se
        // mandan las notas escritas, y lo que estuviera sonando al callarla se apaga
        const bool played = ! offline && (slot.trackId == live || slot.inputLanes != 0); // se toca en directo
        const bool writtenSilent = ! slot.audible && (slot.output != nullptr || played);
        if (writtenSilent && ! std::exchange (slot.writtenSilent, writtenSilent))
            slot.needsAllNotesOff = true;
        slot.writtenSilent = writtenSilent;

        if (slot.needsAllNotesOff)
        {
            for (int c = 1; c <= 16; ++c)
            {
                trackMidi.addEvent (juce::MidiMessage::allNotesOff (c), 0);
                trackMidi.addEvent (juce::MidiMessage::allSoundOff (c), 0);
            }
            slot.needsAllNotesOff = false;
        }

        if (slot.setupPending)
        {
            for (auto& m : slot.setup)
                trackMidi.addEvent (m, 0);
            slot.setupPending = false;
        }

        if (isPlaying && ! slot.events.empty())
        {
            auto it = std::lower_bound (slot.events.begin(), slot.events.end(), startTick,
                                        [] (const Event& e, double t) { return e.tick < t; });
            for (; it != slot.events.end() && it->tick < stopTick && ! (slot.covered && ! offline); ++it)
            {
                // Pista silenciada: no se envían notas nuevas (sí los finales de nota)
                if (writtenSilent && it->message.isNoteOn())
                    continue;
                const int offset = juce::jlimit (0, numSamples - 1, (int) samplesBetween (startTick, it->tick));
                trackMidi.addEvent (it->message, offset);
            }
        }

        // Suena en lo grabado: su medidor se mueve igual, con sus notas (como si sonara aquí). También
        // si es la pista elegida (la que se toca con el teclado): antes esa se quedaba apagada.
        float coveredLevel = 0.0f;
        if (slot.covered && ! offline)
        {
            coveredLevel = slot.peak.load() * 0.85f;
            if (isPlaying && slot.audible && ! slot.events.empty())
            {
                auto it = std::lower_bound (slot.events.begin(), slot.events.end(), startTick,
                                            [] (const Event& e, double t) { return e.tick < t; });
                for (; it != slot.events.end() && it->tick < stopTick; ++it)
                    if (it->message.isNoteOn())
                        coveredLevel = juce::jmax (coveredLevel, it->message.getFloatVelocity() * slot.volume * 0.8f);
            }
        }
        // Aquí, nada (salvo apagar lo que sonara al empezar a cubrirla)
        if (slot.covered && ! offline && ! played && ! slot.needsAllNotesOff && trackMidi.isEmpty())
        {
            slot.peak.store (coveredLevel);
            continue;
        }

        // El volumen del teclado (control 7) no llega a los instrumentos de dentro del programa: su volumen
        // es el del mezclador. Con el SoundFont, un teclado con su mando de volumen abajo (o que lo manda al
        // conectarse) dejaba la pista muda hasta cerrar el programa. A un aparato MIDI de fuera, sí llega.
        const auto keyboardVolume = [&slot] (const juce::MidiMessage& m)
        {
            return slot.output == nullptr && m.isController() && m.getControllerNumber() == 7;
        };
        if (slot.trackId == live)
            for (const auto meta : liveMidi)
            {
                auto m = meta.getMessage();
                if (keyboardVolume (m))
                    continue;
                if (m.getChannel() > 0)
                    m.setChannel (channel);
                trackMidi.addEvent (m, meta.samplePosition);
            }
        if (slot.inputLanes != 0 && ! offline)
            for (int laneIndex = 0; laneIndex < maxInputLanes; ++laneIndex)
                if ((slot.inputLanes & (1u << laneIndex)) != 0)
                    for (const auto meta : inputLanes[(size_t) laneIndex].midi)
                    {
                        auto m = meta.getMessage();
                        if (keyboardVolume (m))
                            continue;
                        if (m.getChannel() > 0)
                            m.setChannel (slot.channel); // por el canal de la pista, sea cual sea el del teclado
                        trackMidi.addEvent (m, meta.samplePosition);
                    }

        // Pista que suena por un puerto MIDI (por ejemplo, el sintetizador GS de Windows)
        if (slot.output != nullptr)
        {
            if (! trackMidi.isEmpty() && ! offline)
            {
               #if JUCE_WASM
                // (en la web, el reloj fino cuenta desde 1970 y el que mira JUCE al enviar, desde que se abrió la página)
                const double now = (double) juce::Time::getMillisecondCounter();
               #else
                const double now = juce::Time::getMillisecondCounterHiRes();
               #endif
                slot.output->sendBlockOfMessages (trackMidi, now + blockMs, sampleRate);
                midiActivity.out += trackMidi.getNumEvents(); // el piloto «Out»
                if (slot.outputCount != nullptr)
                    *slot.outputCount += trackMidi.getNumEvents();
            }
            slot.peak.store (coveredLevel);
            continue;
        }

        if (slot.processor == nullptr)
        {
            if (slot.covered && ! offline)
                slot.peak.store (coveredLevel);
            continue;
        }

        auto& proc = *slot.processor;
        int numChannels = juce::jlimit (1, scratch.getNumChannels(),
                                        juce::jmax (proc.getTotalNumInputChannels(), proc.getTotalNumOutputChannels()));
        {
            juce::AudioBuffer<float> instrumentBuffer (scratch.getArrayOfWritePointers(), numChannels, numSamples);
            instrumentBuffer.clear();
            proc.processBlock (instrumentBuffer, trackMidi);
        }

        // Efectos de inserción, en orden
        for (auto& fx : slot.inserts)
        {
            if (fx.processor == nullptr || fx.bypass)
                continue;
            runInsert (*fx.processor, fx.monoIn, fx.monoOut, scratch, numChannels, numSamples, fxMidi);
        }
        juce::AudioBuffer<float> buffer (scratch.getArrayOfWritePointers(), numChannels, numSamples);

        const float gain = slot.audible || played ? slot.volume : 0.0f;
        const float angle = (slot.pan + 1.0f) * juce::MathConstants<float>::pi * 0.25f;
        const float gains[2] = { gain * std::cos (angle) * 1.41421356f, gain * std::sin (angle) * 1.41421356f };

        float peak = 0.0f;
        for (int ch = 0; ch < juce::jmin (2, numOutputs); ++ch)
        {
            if (outputs[ch] == nullptr) continue;
            const int src = juce::jmin (ch, numChannels - 1);
            const float* data = buffer.getReadPointer (src);
            juce::FloatVectorOperations::addWithMultiply (outputs[ch], data, gains[ch], numSamples);
            if (slot.reverbSend > 0.0f)
                juce::FloatVectorOperations::addWithMultiply (reverbBus.getWritePointer (ch), data, gains[ch] * slot.reverbSend, numSamples);
            if (slot.chorusSend > 0.0f)
                juce::FloatVectorOperations::addWithMultiply (chorusBus.getWritePointer (ch), data, gains[ch] * slot.chorusSend, numSamples);
            peak = juce::jmax (peak, buffer.getMagnitude (src, 0, numSamples) * gains[ch]);
        }
        slot.peak.store (juce::jmax (peak, coveredLevel, slot.peak.load() * 0.85f));
    }

    // Efectos generales (reverb y chorus, como los mandos "Reverb" y "Chorus" del mezclador)
    if (numOutputs >= 2 && outputs[0] != nullptr && outputs[1] != nullptr)
    {
        const float rv = masterReverb.load(), chv = masterChorus.load();
        if (rv > 0.0f)
        {
            reverb.processStereo (reverbBus.getWritePointer (0), reverbBus.getWritePointer (1), numSamples);
            juce::FloatVectorOperations::addWithMultiply (outputs[0], reverbBus.getReadPointer (0), rv * 0.6f, numSamples);
            juce::FloatVectorOperations::addWithMultiply (outputs[1], reverbBus.getReadPointer (1), rv * 0.6f, numSamples);
        }
        if (chv > 0.0f)
        {
            juce::AudioBuffer<float> view (chorusBus.getArrayOfWritePointers(), 2, numSamples);
            juce::dsp::AudioBlock<float> block (view);
            chorus.process (juce::dsp::ProcessContextReplacing<float> (block));
            juce::FloatVectorOperations::addWithMultiply (outputs[0], chorusBus.getReadPointer (0), chv * 0.7f, numSamples);
            juce::FloatVectorOperations::addWithMultiply (outputs[1], chorusBus.getReadPointer (1), chv * 0.7f, numSamples);
        }
    }

    // Efectos de inserción del master, sobre toda la mezcla (el metrónomo va después: no les pasa)
    processMasterInserts (outputs, numOutputs, numSamples);

    // Lo grabado (ya trae los efectos de quien lo grabó), de la mano de la posición
    if (isPlaying && ! offline && renderPlay != nullptr)
        mixRender (outputs, numOutputs, numSamples, startTick);

    if (isPlaying && metronome.load() && ! offline)
        renderMetronome (outputs, numOutputs, numSamples, startTick);

    const float master = masterVolume.load();
    for (int ch = 0; ch < juce::jmin (2, numOutputs); ++ch)
        if (outputs[ch] != nullptr)
        {
            juce::FloatVectorOperations::multiply (outputs[ch], master, numSamples);
            const auto range = juce::FloatVectorOperations::findMinAndMax (outputs[ch], numSamples);
            masterMax = juce::jmax (masterMax, std::abs (range.getStart()), std::abs (range.getEnd()));
        }
    masterPeak.store (juce::jmax (masterMax, masterPeak.load() * 0.85f));

    if (isPlaying)
    {
        playTick = stopTick;
        if (loopWraps)
        {
            playTick = loopA;
            for (auto& slotPtr : slots)
                slotPtr->needsAllNotesOff = true; // que no se queden notas colgadas del final
        }
        position.store (playTick);
    }
}

void AudioEngine::mixRender (float* const* outputs, int numOutputs, int numSamples, double startTick)
{
    const auto& r = *renderPlay;
    // Dónde debería ir (por la posición); si se ha ido más de 20 ms (saltos, bucles, cambios), allí
    // (normalmente ya va a la par: la posición la lleva la grabación)
    const double expected = r.frameAt (startTick);
    if (std::abs (renderPos - expected) > sampleRate * 0.02)
        renderPos = expected;
    const auto total = r.framesReady(); // lo que aún no ha llegado, calla
    const auto first = (juce::int64) std::llround (renderPos);
    const float k = r.level / 32768.0f;
    for (int ch = 0; ch < juce::jmin (2, numOutputs); ++ch)
    {
        float* out = outputs[ch];
        if (out == nullptr) continue;
        for (int i = 0; i < numSamples; ++i)
        {
            const auto f = first + i;
            if (f >= 0 && f < total)
                out[i] += (float) r.frames[(size_t) (f * 2 + ch)] * k;
        }
    }
    renderPos += numSamples;
}

void AudioEngine::setRenderPlayback (std::shared_ptr<const RenderPlayback> r)
{
    std::shared_ptr<const RenderPlayback> old;
    {
        const juce::ScopedLock sl (lock);
        old = std::move (renderPlay);
        renderPlay = std::move (r);
        renderPos = -1.0e18;
        for (auto& s : slots)
        {
            const bool covered = renderPlay != nullptr
                && std::find (renderPlay->source->tracks.begin(), renderPlay->source->tracks.end(), s->trackId) != renderPlay->source->tracks.end();
            if (covered != s->covered)
                s->needsAllNotesOff = true;
            s->covered = covered;
        }
        renderInUse.store (renderPlay != nullptr);
    }
    // old se suelta aquí, fuera del hilo de audio
}

//==============================================================================
int AudioEngine::tracksOnMidiPorts() const
{
    const juce::ScopedLock sl (lock);
    int n = 0;
    for (auto& s : slots)
        if (s->output != nullptr && s->audible && ! s->events.empty())
            ++n;
    return n;
}

void AudioEngine::beginOfflineRender (double rate, int block)
{
    stop();
    deviceManager.removeAudioCallback (this); // suelta los instrumentos de la tarjeta
    const juce::ScopedLock sl (lock);
    offlineSavedRate = sampleRate;
    offlineSavedBlock = blockSize;
    offline = true;
    sampleRate = rate;
    blockSize = block;
    for (auto& s : slots)
    {
        if (s->processor != nullptr) s->processor->setNonRealtime (true);
        for (auto& fx : s->inserts)
            if (fx.processor != nullptr) fx.processor->setNonRealtime (true);
    }
    for (auto& fx : masterSlot->inserts)
        if (fx.processor != nullptr) fx.processor->setNonRealtime (true);
    prepareAll();
    liveMidi.clear();
    playTick = perfTickFor (0);
    position.store (playTick);
    offlineEnd = endTick;
    offlineSilentSamples = 0;
    offlineTailSamples = 0;
    for (auto& s : slots)
    {
        s->needsAllNotesOff = true;
        s->setupPending = true;
    }
    playing.store (true);
}

int AudioEngine::renderOfflineBlock (float* left, float* right)
{
    const juce::ScopedLock sl (lock);
    if (! offline)
        return 0;

    const bool inTail = playTick >= offlineEnd;
    if (inTail)
    {
        // Tras la última nota: se deja sonar (relajación, reverb) hasta medio segundo de silencio, 10 s como mucho
        if (offlineSilentSamples >= (int) (sampleRate * 0.5) || offlineTailSamples >= (juce::int64) (sampleRate * 10.0))
            return 0;
        playing.store (false);
    }

    juce::FloatVectorOperations::clear (left, blockSize);
    juce::FloatVectorOperations::clear (right, blockSize);
    float* outs[2] = { left, right };
    processBlock (outs, 2, blockSize);
    if (inTail)
    {
        offlineTailSamples += blockSize;
        const auto l = juce::FloatVectorOperations::findMinAndMax (left, blockSize);
        const auto r = juce::FloatVectorOperations::findMinAndMax (right, blockSize);
        const float peak = juce::jmax (std::abs (l.getStart()), std::abs (l.getEnd()), std::abs (r.getStart()), std::abs (r.getEnd()));
        offlineSilentSamples = peak < 0.0005f ? offlineSilentSamples + blockSize : 0;
    }
    return blockSize;
}

double AudioEngine::offlineProgress() const
{
    const juce::ScopedLock sl (lock);
    if (offlineEnd <= 0.0)
        return 1.0;
    return juce::jlimit (0.0, 1.0, playTick / offlineEnd);
}

void AudioEngine::endOfflineRender()
{
    {
        const juce::ScopedLock sl (lock);
        playing.store (false);
        offline = false;
        for (auto& s : slots)
        {
            s->needsAllNotesOff = true;
            if (s->processor != nullptr) s->processor->setNonRealtime (false);
            for (auto& fx : s->inserts)
                if (fx.processor != nullptr) fx.processor->setNonRealtime (false);
        }
        for (auto& fx : masterSlot->inserts)
            if (fx.processor != nullptr) fx.processor->setNonRealtime (false);
        sampleRate = offlineSavedRate;
        blockSize = offlineSavedBlock;
        prepareAll();
    }
    position.store (perfTickFor (0));
    deviceManager.addAudioCallback (this); // vuelve a preparar todo a la frecuencia de la tarjeta
}
} // namespace ss

#if JUCE_WASM
// Lo que llega del micrófono (desde juce-web.js): frames por canal, uno tras otro en el búfer de enableAudioInput
extern "C" EMSCRIPTEN_KEEPALIVE void juce_wasmAudioIn (float* data, int frames, int channels)
{
    const float* chans[2] = { data, data + frames };
    ss::audioinput::feed (chans, juce::jlimit (1, 2, channels), frames);
}
extern "C" EMSCRIPTEN_KEEPALIVE void juce_wasmAudioInError (const char* utf8)
{
    ss::audioinput::lastError() = juce::String::fromUTF8 (utf8);
}
#endif
