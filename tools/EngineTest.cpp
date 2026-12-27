// EngineTest.cpp
// Prueba del motor de audio sin aparato de sonido: una pista, una nota que llega «del teclado» (como de
// una entrada MIDI) y cuánto suena la salida. Con el sintetizador interno en FM y en General MIDI
// (SoundFont), y con el instrumento de muestras.
//   EngineTest ruta/al/GeneralUser-GS.sf2
#include <juce_audio_devices/juce_audio_devices.h>
#include <juce_audio_processors/juce_audio_processors.h>
#include "audio/AudioEngine.h"
#include "audio/BasicSynth.h"
#include "audio/GmMap.h"
#include "audio/PluginManager.h"
#include "audio/Sampler.h"
#include "audio/Dx7Synth.h"
#include "audio/SampleInstrument.h"
#include "audio/SynthPatch.h"
#include "ui/WebRequest.h"
#include <iostream>

using namespace ss;

namespace
{
/** Un efecto de mentira: multiplica por 0,5, con los canales que admita. */
struct FakeEffect : juce::AudioProcessor
{
    enum Can { Both, OnlyMono, MonoToStereo };
    FakeEffect (Can c, bool sidechain) : juce::AudioProcessor (buses (c, sidechain)), can (c) {}
    static BusesProperties buses (Can c, bool sidechain)
    {
        auto b = BusesProperties().withInput ("In", juce::AudioChannelSet::mono(), true) // (los que pueden los dos también se abren en mono)
                                  .withOutput ("Out", c == MonoToStereo ? juce::AudioChannelSet::stereo() : juce::AudioChannelSet::mono(), true);
        return sidechain ? b.withInput ("Side", juce::AudioChannelSet::mono(), true) : b;
    }
    bool isBusesLayoutSupported (const BusesLayout& l) const override
    {
        const int in = l.getMainInputChannels(), out = l.getMainOutputChannels();
        return can == Both ? in == out && (in == 1 || in == 2) : can == OnlyMono ? in == 1 && out == 1 : in == 1 && out == 2;
    }
    void processBlock (juce::AudioBuffer<float>& b, juce::MidiBuffer&) override
    {
        const int in = getMainBusNumInputChannels(), out = getMainBusNumOutputChannels();
        if (in == 1 && out == 2) b.copyFrom (1, 0, b, 0, 0, b.getNumSamples());
        for (int ch = 0; ch < out; ++ch) b.applyGain (ch, 0, b.getNumSamples(), 0.5f);
    }
    const juce::String getName() const override { return "falso"; }
    void prepareToPlay (double, int) override {}
    void releaseResources() override {}
    double getTailLengthSeconds() const override { return 0; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    juce::AudioProcessorEditor* createEditor() override { return nullptr; }
    bool hasEditor() const override { return false; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override {}
    void setStateInformation (const void*, int) override {}
    Can can;
};

/** Los canales de los efectos: izquierda 1,0 y derecha 0,2, y qué sale por cada lado. */
bool testInserts()
{
    bool all = true;
    auto check = [&all] (const char* what, FakeEffect::Can can, bool side, int channels, float l, float r)
    {
        FakeEffect fx (can, side);
        AudioEngine::askForStereo (fx);
        const bool monoIn = fx.getMainBusNumInputChannels() == 1, monoOut = fx.getMainBusNumOutputChannels() == 1;
        juce::AudioBuffer<float> b (8, 64);
        b.clear();
        for (int i = 0; i < 64; ++i) { b.setSample (0, i, 1.0f); if (channels > 1) b.setSample (1, i, 0.2f); }
        juce::MidiBuffer midi;
        int n = channels;
        AudioEngine::runInsert (fx, monoIn, monoOut, b, n, 64, midi);
        const bool good = n == 2 && std::abs (b.getSample (0, 10) - l) < 1e-4f && std::abs (b.getSample (1, 10) - r) < 1e-4f;
        std::cout << "efecto, " << what << ": entra " << (monoIn ? "mono" : "estereo") << ", sale " << (monoOut ? "mono" : "estereo") << ", " << b.getSample (0, 10) << " / "
                  << b.getSample (1, 10) << (good ? "  ok" : "  FALLO") << std::endl;
        all = all && good;
    };
    check ("puede estereo pero se abre en mono", FakeEffect::Both, false, 2, 0.5f, 0.1f);
    check ("igual, con sidechain", FakeEffect::Both, true, 2, 0.5f, 0.1f);
    check ("solo mono", FakeEffect::OnlyMono, false, 2, 0.3f, 0.3f);
    check ("mono a estereo", FakeEffect::MonoToStereo, false, 2, 0.3f, 0.3f);
    check ("instrumento mono", FakeEffect::Both, false, 1, 0.5f, 0.5f);
    return all;
}

/** Un aparato de sonido de mentira: solo dice su frecuencia y su tamaño de bloque. */
struct FakeDevice : juce::AudioIODevice
{
    FakeDevice() : juce::AudioIODevice ("falso", "falso") {}
    juce::StringArray getOutputChannelNames() override { return { "L", "R" }; }
    juce::StringArray getInputChannelNames() override { return {}; }
    juce::Array<double> getAvailableSampleRates() override { return { 48000.0 }; }
    juce::Array<int> getAvailableBufferSizes() override { return { 512 }; }
    int getDefaultBufferSize() override { return 512; }
    juce::String open (const juce::BigInteger&, const juce::BigInteger&, double, int) override { return {}; }
    void close() override {}
    bool isOpen() override { return true; }
    void start (juce::AudioIODeviceCallback*) override {}
    void stop() override {}
    bool isPlaying() override { return true; }
    juce::String getLastError() override { return {}; }
    int getCurrentBufferSizeSamples() override { return 512; }
    double getCurrentSampleRate() override { return 48000.0; }
    int getCurrentBitDepth() override { return 32; }
    juce::BigInteger getActiveOutputChannels() const override { return 3; }
    juce::BigInteger getActiveInputChannels() const override { return 0; }
    int getOutputLatencyInSamples() override { return 0; }
    int getInputLatencyInSamples() override { return 0; }
};

/** Toca una nota «del teclado» y devuelve lo más fuerte que suena en medio segundo. */
float playKey (AudioEngine& engine, int channelOfKeyboard, const std::vector<juce::MidiMessage>& before = {})
{
    auto& midiIn = static_cast<juce::MidiInputCallback&> (engine);
    auto& audio = static_cast<juce::AudioIODeviceCallback&> (engine);
    juce::AudioBuffer<float> out (2, 512);
    float* chans[2] = { out.getWritePointer (0), out.getWritePointer (1) };
    const juce::AudioIODeviceCallbackContext ctx;
    auto now = [] { return juce::Time::getMillisecondCounterHiRes() * 0.001; };
    for (auto m : before)
        midiIn.handleIncomingMidiMessage (nullptr, m.withTimeStamp (now()));
    audio.audioDeviceIOCallbackWithContext (nullptr, 0, chans, 2, 512, ctx);
    midiIn.handleIncomingMidiMessage (nullptr, juce::MidiMessage::noteOn (channelOfKeyboard, 60, (juce::uint8) 100).withTimeStamp (now()));
    float peak = 0.0f;
    for (int i = 0; i < 48; ++i) // medio segundo
    {
        juce::Thread::sleep (2);
        audio.audioDeviceIOCallbackWithContext (nullptr, 0, chans, 2, 512, ctx);
        peak = juce::jmax (peak, out.getMagnitude (0, 0, 512));
    }
    midiIn.handleIncomingMidiMessage (nullptr, juce::MidiMessage::noteOff (channelOfKeyboard, 60).withTimeStamp (now()));
    for (int i = 0; i < 200; ++i) // que se apague
        audio.audioDeviceIOCallbackWithContext (nullptr, 0, chans, 2, 512, ctx);
    return peak;
}
} // namespace

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI juce;
    bool ok = true;
    auto check = [&ok] (bool good, const juce::String& what) { std::cout << what << ": " << (good ? "ok" : "FALLO") << std::endl; ok = ok && good; };

    juce::String error;
    if (argc > 1 && ! gmmap::loadSoundFont (juce::File (juce::String (argv[1])), error))
        std::cout << "sin SoundFont: " << error << std::endl;

    juce::PropertiesFile::Options po;
    po.applicationName = "EngineTest";
    po.filenameSuffix = ".settings";
    po.folderName = "EngineTest";
    juce::PropertiesFile props (po);
    PluginManager plugins (props);
    AudioEngine engine (plugins);

    Song song;
    Track t;
    t.id = 1;
    t.name = "Piano";
    t.channel = 1;
    song.tracks.push_back (t);
    engine.syncTracks (song);
    engine.updateSequence (song);
    engine.setLiveTrack (1, engine.channelFor (song.tracks[0]));
    FakeDevice device;
    static_cast<juce::AudioIODeviceCallback&> (engine).audioDeviceAboutToStart (&device);

    auto* synth = dynamic_cast<BasicSynth*> (engine.getProcessor (1));
    check (synth != nullptr, "la pista tiene el sintetizador interno");
    if (synth == nullptr)
        return 1;

    // General MIDI (con el SoundFont, si se ha dado)
    synth->setPatch (SynthPatch::generalMidiPatch (argc > 1));
    synth->setGmProgram (0);
    std::cout << "General MIDI con SoundFont: " << (synth->usesSoundFont() ? "sí" : "no") << std::endl;
    for (int ch : { 1, 2, 10 })
        std::cout << "  GM, teclado por el canal " << ch << ": " << playKey (engine, ch) << std::endl;
    check (playKey (engine, 1) > 0.01f, "General MIDI: suena lo que llega del teclado");
    // Lo que mandan algunos teclados al conectarse o al mover sus mandos
    check (playKey (engine, 1, { juce::MidiMessage::controllerEvent (1, 7, 0) }) > 0.01f,
           "General MIDI: el volumen del teclado (control 7 a 0) no la deja muda");
    std::cout << "  GM tras CC121 (reiniciar controles): "
              << playKey (engine, 1, { juce::MidiMessage::controllerEvent (1, 121, 0) }) << std::endl;

    // Al elegir un instrumento: tres notas, una tras otra (cada subida brusca de volumen es una)
    {
        auto& audio = static_cast<juce::AudioIODeviceCallback&> (engine);
        juce::AudioBuffer<float> out (2, 512);
        float* chans[2] = { out.getWritePointer (0), out.getWritePointer (1) };
        for (bool drums : { false, true })
        {
            synth->auditionInstrument (drums);
            int starts = 0;
            float last = 0.0f;
            const auto t0 = juce::Time::getMillisecondCounterHiRes();
            double lastStart = -1000.0;
            for (int b = 0; b < 140; ++b) // segundo y medio, al ritmo de verdad
            {
                while (juce::Time::getMillisecondCounterHiRes() - t0 < b * 512.0 / 48.0)
                    juce::MessageManager::getInstance()->runDispatchLoopUntil (1);
                audio.audioDeviceIOCallbackWithContext (nullptr, 0, chans, 2, 512, {});
                const float now = out.getMagnitude (0, 0, 512);
                const double ms = b * 512.0 / 48.0;
                if (now > 0.01f && now > last * 1.3f && ms - lastStart > 150.0) { ++starts; lastStart = ms; }
                last = now;
            }
            // (la batería es ruido: su volumen da saltos dentro de cada golpe, así que solo se mira que suene)
            if (drums) check (starts >= 3, juce::String::fromUTF8 ("batería: al elegirla suenan sus golpes"));
            else       check (starts == 3, "piano: al elegirlo suenan 3 notas (" + juce::String (starts) + ")");
        }
    }

    // FM
    synth->setPatch (SynthPatch::builtIns()[0]);
    check (playKey (engine, 1) > 0.01f, "FM: suena lo que llega del teclado");

    // Muestras: un seno de un segundo en todas las teclas
    {
        juce::PluginDescription d = Sampler::description();
        engine.loadPlugin (1, d, {}, {});
        auto* sampler = dynamic_cast<Sampler*> (engine.getProcessor (1));
        check (sampler != nullptr, "la pista tiene el instrumento de muestras");
        if (sampler != nullptr)
        {
            SampleInstrument inst;
            SampleInstrument::Sample smp;
            smp.name = "seno";
            smp.data.setSize (1, 48000);
            for (int i = 0; i < 48000; ++i)
                smp.data.setSample (0, i, 0.5f * std::sin (juce::MathConstants<float>::twoPi * 440.0f * (float) i / 48000.0f));
            smp.rate = 48000.0;
            smp.rootNote = 69;
            inst.samples.push_back (smp);
            inst.setKeys (0, 0, 127);
            sampler->setInstrument (inst);
            sampler->auditionNote (60, 0.2);
            std::cout << "  muestras, teclado por el canal 1: " << playKey (engine, 1) << std::endl;
            check (playKey (engine, 1) > 0.01f, "muestras: suena lo que llega del teclado");
        }
    }

    // FM de seis operadores: suena, el timbre se abre con la fuerza, y el estado va y vuelve igual
    {
        engine.loadPlugin (1, Dx7Synth::description(), {}, {});
        auto* fm6 = dynamic_cast<Dx7Synth*> (engine.getProcessor (1));
        check (fm6 != nullptr, "la pista tiene el FM de seis operadores");
        if (fm6 != nullptr)
        {
            check (playKey (engine, 1) > 0.01f, "FM6: suena lo que llega del teclado");
            // Volumen de cada sonido (tres notas a la vez, a fuerza 90), junto al de otros instrumentos
            auto loud = [] (juce::AudioProcessor& p)
            {
                p.setPlayConfigDetails (0, 2, 48000.0, 512);
                p.prepareToPlay (48000.0, 512);
                double sum = 0.0;
                float peak = 0.0f;
                for (int b = 0; b < 94; ++b)
                {
                    juce::AudioBuffer<float> out (2, 512);
                    juce::MidiBuffer m;
                    if (b == 0) for (int n : { 48, 60, 64 }) m.addEvent (juce::MidiMessage::noteOn (1, n, (juce::uint8) 90), 0);
                    p.processBlock (out, m);
                    peak = juce::jmax (peak, out.getMagnitude (0, 512));
                    const float r = out.getRMSLevel (0, 0, 512);
                    sum += r * r;
                }
                return juce::String (juce::Decibels::gainToDecibels (std::sqrt (sum / 94.0)), 1) + " dB, pico " + juce::String (peak, 2);
            };
            for (int prog : { 0, 4, 11, 19, 33, 48, 61, 73 })
            {
                BasicSynth gm;
                gm.setPatch (SynthPatch::generalMidiPatch());
                gm.setGmProgram (prog);
                std::cout << "  GM " << prog + 1 << ": " << loud (gm) << std::endl;
            }
            for (size_t i = 0; i < SynthPatch::builtIns().size() && i < 6; ++i)
            {
                BasicSynth s;
                s.setPatch (SynthPatch::builtIns()[i]);
                std::cout << "  FM " << s.getPatch().name << ": " << loud (s) << std::endl;
            }
            for (auto& v : Dx7Voice::builtIns())
            {
                Dx7Synth s;
                s.setVoice (v, false);
                std::cout << "  FM6 " << v.name() << ": " << loud (s) << std::endl;
            }
            auto v = Dx7Voice::builtIns()[3];
            v.data[(size_t) Dx7Voice::at (2, Dx7Voice::Level)] = 41;
            fm6->setVoice (v, true);
            fm6->volume = 0.6f;
            juce::MemoryBlock state;
            fm6->getStateInformation (state);
            Dx7Synth other;
            other.setStateInformation (state.getData(), (int) state.getSize());
            check (other.getVoice().sameSound (v) && other.getName() == fm6->getName() && std::abs (other.volume.load() - 0.6f) < 0.001f,
                   "FM6: guardado y vuelto a abrir, igual");
            other.setStateInformation ("{}", 2); // (un estado roto no lo estropea)
            check (other.getVoice().sameSound (v), "FM6: un estado que no se entiende se deja como estaba");
        }
    }

    // Lo que se escribe en la cuenta (PUT, PATCH, POST, DELETE con cuerpo) llega entero y con su longitud justa.
    // El servidor de prueba lee lo que dice la cabecera: con un solo byte de más se quedaría esperando
    {
        juce::StreamingSocket listener;
        const bool listening = listener.createListener (0, "127.0.0.1");
        check (listening, "peticiones: servidor de prueba");
        const auto url = "http://127.0.0.1:" + juce::String (listener.getBoundPort()) + "/api";
        for (const juce::String method : { "GET", "PUT", "PATCH", "POST", "DELETE" })
        {
            juce::MemoryBlock body;
            if (method != "GET")
                for (int i = 0; i < 300000; ++i) { const char c = (char) (97 + i % 26); body.append (&c, 1); };
            struct Got { juce::String method, head; juce::MemoryBlock body; juce::int64 length = -1; };
            auto got = std::make_shared<Got>();
            std::unique_ptr<juce::StreamingSocket> client;
            std::atomic<bool> served { false };
            juce::Thread::launch ([&listener, &client, &served, got]
            {
                client.reset (listener.waitForNextConnection());
                juce::String head;
                char c = 0;
                while (client != nullptr && ! head.endsWith ("\r\n\r\n") && client->waitUntilReady (true, 5000) == 1 && client->read (&c, 1, true) == 1)
                    head << juce::String::charToString ((juce::juce_wchar) (juce::uint8) c);
                got->head = head;
                got->method = head.upToFirstOccurrenceOf (" ", false, false);
                for (auto& line : juce::StringArray::fromLines (head))
                    if (line.startsWithIgnoreCase ("Content-Length:")) got->length = line.fromFirstOccurrenceOf (":", false, false).trim().getLargeIntValue();
                if (client != nullptr && head.containsIgnoreCase ("100-continue")) client->write ("HTTP/1.1 100 Continue\r\n\r\n", 25);
                std::vector<char> buf (65536);
                while (client != nullptr && (juce::int64) got->body.getSize() < got->length && client->waitUntilReady (true, 3000) == 1)
                {
                    const int n = client->read (buf.data(), (int) juce::jmin ((juce::int64) buf.size(), got->length - (juce::int64) got->body.getSize()), false);
                    if (n <= 0) break;
                    got->body.append (buf.data(), (size_t) n);
                }
                if (client != nullptr && (got->length < 0 || (juce::int64) got->body.getSize() == got->length))
                    client->write ("HTTP/1.1 200 OK\r\nContent-Length: 2\r\nConnection: close\r\n\r\n{}", 59);
                if (client != nullptr) client->close();
                served = true;
            });
            juce::StringPairArray h;
            h.set ("Authorization", "Bearer prueba");
            int status = -1;
            web::request (method, url, h, body, [&status] (web::Response r) { status = r.status; });
            const auto t0 = juce::Time::getMillisecondCounter();
            while ((status < 0 || ! served) && juce::Time::getMillisecondCounter() - t0 < 30000)
                juce::MessageManager::getInstance()->runDispatchLoopUntil (10);
            // Una sola longitud (con dos distintas, GitHub corta y parece que no hay conexión)
            int lengths = 0;
            for (auto& line : juce::StringArray::fromLines (got->head)) lengths += line.startsWithIgnoreCase ("Content-Length:") ? 1 : 0;
            check (lengths == (method == "GET" ? 0 : 1), "peticiones: " + method + ", la longitud una sola vez");
            check (status == 200 && got->method == method && got->body == body, "peticiones: " + method + " (" + juce::String (status) + ", " + juce::String ((int) got->body.getSize()) + " bytes)");
        }
        // Con argumento «github»: lo mismo contra GitHub, sin cuenta (debe contestar 401, no quedarse sin conexión)
        if (argc > 2 && juce::String (argv[2]) == "github")
        {
            int status = -1;
            juce::StringPairArray h;
            h.set ("Authorization", "Bearer no-es-un-token");
            h.set ("User-Agent", "MIDIScoreRecordingSession");
            h.set ("Content-Type", "application/json");
            web::request ("PUT", "https://api.github.com/repos/enderHugin/MIDIScoreRecordingSession/contents/no-existe.txt", h,
                          juce::MemoryBlock ("{\"message\":\"prueba\"}", 20), [&status] (web::Response r) { status = r.status; });
            while (status < 0) juce::MessageManager::getInstance()->runDispatchLoopUntil (10);
            std::cout << "  GitHub contesta: " << status << std::endl;
        }
    }

    gmmap::clearSoundFont();
    ok = testInserts() && ok;
    // Solo y mute, también en la pista elegida (la que se toca con el teclado): callada, suena lo que se toca y no lo escrito
    {
        auto& audio = static_cast<juce::AudioIODeviceCallback&> (engine);
        juce::AudioBuffer<float> out (2, 512);
        float* chans[2] = { out.getWritePointer (0), out.getWritePointer (1) };
        Song two;
        for (uint32_t id : { 1u, 2u })
        {
            Track tr;
            tr.id = id;
            tr.name = "Pista " + juce::String (id);
            tr.channel = (int) id;
            two.tracks.push_back (tr);
        }
        for (int i = 0; i < 4; ++i) // la 1 tiene redondas; la 2, nada
        {
            Note n;
            n.start = i * 4 * kPPQ;
            n.length = 4 * kPPQ;
            n.pitch = 60;
            two.tracks[0].notes.push_back (n);
        }
        engine.syncTracks (two);
        const auto loudness = [&] (int blocks)
        {
            float peak = 0.0f;
            for (int i = 0; i < blocks; ++i)
            {
                audio.audioDeviceIOCallbackWithContext (nullptr, 0, chans, 2, 512, {});
                peak = juce::jmax (peak, out.getMagnitude (0, 0, 512));
            }
            return peak;
        };
        const auto rest = [&] { for (int i = 0; i < 400; ++i) audio.audioDeviceIOCallbackWithContext (nullptr, 0, chans, 2, 512, {}); };
        for (uint32_t selected : { 1u, 2u })
        {
            two.tracks[0].mute = two.tracks[1].solo = false;
            engine.updateSequence (two);
            engine.setLiveTrack (selected, engine.channelFor (two.tracks[selected - 1]));
            engine.play (0);
            const juce::String which = selected == 1 ? "elegida" : "sin elegir";
            check (loudness (40) > 0.01f, "pista " + which + ": suena");
            two.tracks[1].solo = true;
            engine.updateSequence (two);
            loudness (200); // (la cola de la reverberación)
            const float left = loudness (250);
            check (left < 0.002f, "pista " + which + ": con otra en solo, callada (" + juce::String (left, 4) + ")");
            if (selected == 1) check (playKey (engine, 1) > 0.01f, "pista elegida, callada: suena lo que se toca");
            engine.stop();
            rest();
            two.tracks[1].solo = false;
            two.tracks[0].mute = true;
            engine.updateSequence (two);
            engine.play (0);
            check (loudness (100) < 0.002f, "pista " + which + ": con mute, callada");
            two.tracks[0].mute = false;
            engine.updateSequence (two);
            check (loudness (250) > 0.01f, "pista " + which + ": al quitar el mute, vuelve");
            engine.stop();
            rest();
        }
    }
    std::cout << (ok ? "TODO BIEN" : "HAY FALLOS") << std::endl;
    return ok ? 0 : 1;
}
