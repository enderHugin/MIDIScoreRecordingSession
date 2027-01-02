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
#include "audio/AdditiveSynth.h"
#include "audio/SampleInstrument.h"
#include "audio/SynthPatch.h"
#include "audio/SoundFontStore.h"
#include "model/SongIO.h"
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

/** Un SF2 por pista: importado, recortado a lo que se usa, dentro de una obra, y de vuelta en «otro equipo». */
bool testSoundFonts (const juce::File& sf2)
{
    bool all = true;
    auto check = [&all] (bool good, const juce::String& what) { std::cout << "SF2 de la pista: " << what << ": " << (good ? "ok" : "FALLO") << std::endl; all = all && good; };
    const auto temp = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("EngineTest-sf2");
    temp.deleteRecursively();
    auto wait = [] (const std::function<bool()>& ready) { for (int i = 0; i < 1500 && ! ready(); ++i) juce::MessageManager::getInstance()->runDispatchLoopUntil (10); return ready(); };
    auto play = [&wait] (const soundfonts::Ref& ref, int program, bool drums)
    {
        BasicSynth synth;
        synth.prepareToPlay (48000.0, 512);
        auto patch = SynthPatch::generalMidiPatch (true);
        soundfonts::putRef (patch, ref);
        gmmap::onSoundFontChanged() = [&synth] { synth.refreshSoundFont(); }; // (lo que hace la ventana principal)
        synth.setPatch (patch);
        wait ([&] { return ! synth.waitsForSoundFont(); });
        gmmap::onSoundFontChanged() = nullptr;
        synth.setGmProgram (program);
        std::vector<float> out;
        juce::AudioBuffer<float> b (2, 512);
        for (int i = 0; i < 120; ++i)
        {
            juce::MidiBuffer m;
            if (i == 1) for (int note : { 36, 42, 60, 67 }) m.addEvent (juce::MidiMessage::noteOn (drums ? 10 : 1, note, (juce::uint8) (40 + note)), 0);
            if (i == 80) for (int note : { 36, 42, 60, 67 }) m.addEvent (juce::MidiMessage::noteOff (drums ? 10 : 1, note), 0);
            b.clear();
            synth.processBlock (b, m);
            for (int ch = 0; ch < 2; ++ch) out.insert (out.end(), b.getReadPointer (ch), b.getReadPointer (ch) + 512);
        }
        return out;
    };
    auto differ = [] (const std::vector<float>& a, const std::vector<float>& b)
    {
        float most = 0.0f, peak = 0.0f;
        for (size_t i = 0; i < juce::jmin (a.size(), b.size()); ++i) { most = juce::jmax (most, std::abs (a[i] - b[i])); peak = juce::jmax (peak, std::abs (a[i])); }
        return peak > 0.01f ? most / peak : 1.0f;
    };

    soundfonts::setFolder (temp.getChildFile ("uno"));
    soundfonts::Ref ref;
    juce::String error;
    bool done = false;
    // (se queda abierto: lo guarda esta pista)
    BasicSynth holder;
    soundfonts::import (sf2, [&] (juce::String e, soundfonts::Ref r)
    {
        error = e; ref = r; done = true;
        auto patch = SynthPatch::generalMidiPatch (true);
        soundfonts::putRef (patch, r);
        holder.setPatch (patch);
    });
    wait ([&] { return done; });
    check (done && error.isEmpty() && ref.id.length() == 24 && soundfonts::isWhole (ref) && soundfonts::loaded (ref) != nullptr, "importado");
    check (soundfonts::list().size() == 1, "en la lista");

    juce::MemoryBlock whole, part;
    sf2.loadFileAsData (whole);
    const auto font = gmmap::readFont (whole.getData(), whole.getSize());
    const std::set<std::pair<int, int>> wanted { font->resolve (48, false), font->resolve (0, true) };
    const bool less = soundfonts::cut (whole, wanted, part);
    check (less && part.getSize() < whole.getSize() / 4, "recortado: de " + juce::String (whole.getSize() / 1024) + " a " + juce::String (part.getSize() / 1024) + " KB");
    const auto strings = play (ref, 48, false), drums = play (ref, 0, true);

    // Dentro de una obra, con su sonido grabado también, y de vuelta
    Song song;
    Track t;
    t.id = 1;
    song.tracks.push_back (t);
    song.carrySounds = 1;
    const CarriedSoundFont one { ref.id, ref.name, soundfonts::idOf (part), part };
    const std::vector<CarriedSoundFont> carried { one, { ref.id, "otro.sf2", {}, juce::MemoryBlock ("RIFF--no es ese--", 17) } };
    const auto file = temp.getChildFile ("obra.session");
    for (bool withAudio : { false, true })
    {
        if (withAudio)
        {
            auto r = std::make_shared<RenderedSound>();
            r->ticks = { 0.0, 1.0 };
            r->tracks = { 1 };
            for (int i = 0; i < 5000; ++i) { const char c = (char) (i * 7); r->mp3.append (&c, 1); }
            r->external = true;
            song.rendered = r;
            auto copy = std::make_shared<RenderedSound> (*r);
            copy->signature = soundSignature (song, r->tracks, true);
            song.rendered = copy;
        }
        Song back;
        const bool saved = io::saveProject (song, file, error, &carried), opened = saved && io::loadProject (file, back, error);
        check (opened && back.carrySounds == 1 && back.carried != nullptr && back.carried->size() == 2 && (*back.carried)[0].data == part && (*back.carried)[0].part == one.part
                   && (*back.carried)[1].data == carried[1].data && (! withAudio || (back.rendered != nullptr && back.rendered->mp3 == song.rendered->mp3)),
               withAudio ? "dentro de la obra, con su sonido grabado" : "dentro de la obra");
        if (withAudio || back.carried == nullptr) continue;
        soundfonts::setFolder (temp.getChildFile ("dos")); // otro equipo
        const soundfonts::Ref inWork { ref.id, ref.name, one.part };
        check (soundfonts::fileOf (inWork) == juce::File(), "en otro equipo no está");
        soundfonts::keepFrom (*back.carried);
        check (soundfonts::fileOf (inWork) != juce::File() && ! soundfonts::isWhole (inWork) && soundfonts::list().empty(), "lo trae la obra (y el que no es el que dice ser, no)");
        const float a = differ (strings, play (inWork, 48, false)), b = differ (drums, play (inWork, 0, true));
        check (a < 1.0e-5f && b < 1.0e-5f, "suena igual que con el entero (" + juce::String (a, 7) + ", " + juce::String (b, 7) + ")");
        soundfonts::keepFrom ({ { "../../fuera", "x", soundfonts::idOf (part), part } });
        check (! temp.getChildFile ("fuera").exists() && soundfonts::fileOf ({ "../uno", "x", "../obra" }) == juce::File(), "una huella que no es una huella no se usa");
    }
    soundfonts::setFolder ({});
    temp.deleteRecursively();

    // Los sonidos OPL que trae la obra: mandan sobre los de este equipo, y vuelven igual del archivo
    {
        auto patch = SynthPatch::generalMidiPatch (false);
        auto own = std::make_shared<gmmap::OwnMap>();
        own->sounds[5] = SynthPatch::forGmProgram (5);
        own->sounds[5].volume = 0.0f;
        own->sounds[5].name = "Mudo";
        own->drums[36].noise = 0.0f;
        own->drums[36].tone = 0.0f;
        patch.own = own;
        const auto back = SynthPatch::fromJson (patch.toJson());
        BasicSynth synth;
        synth.prepareToPlay (48000.0, 512);
        synth.setPatch (back);
        auto loud = [&synth] (int program, int channel, int note)
        {
            synth.setGmProgram (program);
            float peak = 0.0f;
            juce::AudioBuffer<float> b (2, 512);
            for (int i = 0; i < 60; ++i)
            {
                juce::MidiBuffer m;
                if (i == 0) m.addEvent (juce::MidiMessage::noteOn (channel, note, (juce::uint8) 100), 0);
                if (i == 20) m.addEvent (juce::MidiMessage::allSoundOff (channel), 0);
                b.clear();
                synth.processBlock (b, m);
                peak = juce::jmax (peak, b.getMagnitude (0, 0, 512));
            }
            return peak;
        };
        check (back.own != nullptr && back.own->sounds.at (5).name == "Mudo" && loud (5, 1, 60) < 0.001f && loud (6, 1, 60) > 0.01f, "OPL de la obra: su instrumento, y los demás como aquí");
        check (loud (0, 10, 36) < 0.001f && loud (0, 10, 38) > 0.01f, "OPL de la obra: su bombo, y lo demás como aquí");
        synth.setPatch (SynthPatch::generalMidiPatch (false));
        check (loud (5, 1, 60) > 0.01f, "OPL: sin lo de la obra, el de siempre");
    }
    return all;
}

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

    // Aditivo: suena, cada sonido de fábrica a la altura de los demás instrumentos, y el estado va y vuelve igual
    {
        engine.loadPlugin (1, AdditiveSynth::description(), {}, {});
        auto* additive = dynamic_cast<AdditiveSynth*> (engine.getProcessor (1));
        check (additive != nullptr, "la pista tiene el aditivo");
        if (additive != nullptr)
        {
            check (playKey (engine, 1) > 0.01f, "aditivo: suena lo que llega del teclado");
            for (auto& bank : additivebank::factoryBanks())
                for (auto& p : bank.patches)
                {
                    AdditiveSynth s;
                    s.setPatch (p, false);
                    s.setPlayConfigDetails (0, 2, 48000.0, 512);
                    s.prepareToPlay (48000.0, 512);
                    double sum = 0.0;
                    float peak = 0.0f;
                    std::vector<int> keys;
                    for (auto& z : p.zones)
                        if (keys.size() < 3) keys.push_back (p.percussion ? z.low : juce::roundToInt (z.root));
                    for (int b = 0; b < 94; ++b)
                    {
                        juce::AudioBuffer<float> out (2, 512);
                        juce::MidiBuffer m;
                        if (b == 0) for (int n : keys) m.addEvent (juce::MidiMessage::noteOn (1, n, (juce::uint8) 90), 0);
                        s.processBlock (out, m);
                        peak = juce::jmax (peak, out.getMagnitude (0, 512));
                        const float r = out.getRMSLevel (0, 0, 512);
                        sum += r * r;
                    }
                    std::cout << "  ADT " << p.name << ": " << juce::String (juce::Decibels::gainToDecibels (std::sqrt (sum / 94.0)), 1) << " dB, pico " << juce::String (peak, 2) << std::endl;
                    check (peak > 0.01f && peak < 1.0f, juce::String::fromUTF8 ("aditivo «") + p.name + juce::String::fromUTF8 ("»: suena, sin pasarse"));
                }
            auto p = additive->getPatch();
            p.vibratoCents = 33.0f;
            p.name = "Prueba";
            additive->setPatch (p, true);
            additive->volume = 0.6f;
            juce::MemoryBlock state;
            additive->getStateInformation (state);
            AdditiveSynth other;
            other.setStateInformation (state.getData(), (int) state.getSize());
            AdditivePatch expected;
            AdditivePatch::fromVar (additive->getPatch().toVar(), expected);
            check (other.getPatch() == expected && other.getName() == "Prueba" && std::abs (other.volume.load() - 0.6f) < 0.001f,
                   "aditivo: guardado y vuelto a abrir, igual");
            other.setStateInformation ("{}", 2); // (un estado roto no lo estropea)
            check (other.getPatch() == expected, "aditivo: un estado que no se entiende se deja como estaba");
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
    if (argc > 1) ok = testSoundFonts (juce::File (juce::String (argv[1]))) && ok;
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
    // Teclados MIDI: cada uno, una sola pista; y el que entra por dos puertos, uno solo
    {
        using M = juce::MidiMessage;
        auto& audio = static_cast<juce::AudioIODeviceCallback&> (engine);
        juce::AudioBuffer<float> out (2, 512);
        float* chans[2] = { out.getWritePointer (0), out.getWritePointer (1) };
        auto device = [] (const char* name, const char* id) { return juce::MidiDeviceInfo (name, id); };
        MidiKeyboards k;
        auto first = k.named ({ device ("SMK25", "usb-a"), device ("SMK25-2", "usb-b") });
        auto swapped = k.named ({ device ("SMK25", "usb-b"), device ("SMK25-2", "usb-a") });
        check (first[0].name == "SMK25" && first[1].name == "SMK25-2", "dos iguales: uno se numera");
        check (swapped[0].name == "SMK25-2" && swapped[1].name == "SMK25", "encontrados al revés: cada uno conserva su nombre");
        auto alone = k.named ({ device ("SMK25", "usb-b") });
        check (alone[0].name == "SMK25-2", "solo el segundo: sigue siendo el segundo");
        MidiKeyboards again;
        again.load (k.save());
        check (again.named ({ device ("SMK25", "usb-b"), device ("SMK25-2", "usb-a") })[0].name == "SMK25-2", "y al arrancar otro día, también");
        check (k.named ({ device ("SMK25", "usb-c"), device ("SMK25-2", "usb-b") })[0].name == "SMK25", "el primero, en otro USB: es el primero");
        check (k.named ({ device ("SMK25", "w1"), device ("SMK25", "w2") })[1].name != "SMK25", "sin numerar (la web): se numeran aquí");

        // En Windows: dos teclados iguales, de dos puertos cada uno. El sistema los numera según los encuentra
        {
            const juce::String a = "\\\\?\\usb#vid_1&pid_2#5&a#{6994ad04-93ef-11d0-a3cc-00a0c9223196}\\global", b = a.replace ("5&a", "7&b");
            auto dev = [] (const char* name, const juce::String& id) { return juce::MidiDeviceInfo (name, id); };
            const juce::Array<juce::MidiDeviceInfo> one { dev ("SMK25", b), dev ("SMK25-2", a), dev ("MIDIIN3 (SMK25)", a + "-2"), dev ("MIDIIN4 (SMK25)", b + "-2") },
                                                    two { dev ("SMK25", a), dev ("SMK25-2", b), dev ("MIDIIN3 (SMK25)", b + "-2"), dev ("MIDIIN4 (SMK25)", a + "-2") };
            auto names = [] (const juce::Array<juce::MidiDeviceInfo>& l) { std::map<juce::String, juce::String> m; for (auto& d : l) m[d.identifier] = d.name; return m; };
            MidiKeyboards w;
            w.load ("nombre\t" + b + "\tSMK25\nnombre\t" + a + "\tSMK25-2\nnombre\t" + a + "-2\tMIDIIN3 (SMK25)\nnombre\t" + b + "-2\tMIDIIN4 (SMK25)\nmismo\tMIDIIN3 (SMK25)\tSMK25-2");
            const auto n1 = names (w.named (one));
            MidiKeyboards next;
            next.load (w.save());
            const auto n2 = names (next.named (two));
            check (n1 == n2, "Windows: al reiniciar, en otro orden, cada puerto conserva su nombre");
            check (n2.at (a) == "SMK25-2" && n2.at (a + "-2") == "SMK25-2 (puerto 2)" && n2.at (b + "-2") == "SMK25 (puerto 2)", "Windows: los puertos, por su aparato");
            check (next.portsOf ("SMK25-2") == juce::StringArray ("SMK25-2", "SMK25-2 (puerto 2)") && next.portsOf ("SMK25").size() == 2, "Windows: los puertos de un aparato, un teclado");
            MidiKeyboards fresh;
            const auto n3 = names (fresh.named (two));
            check (n3.at (a) == "SMK25" && n3.at (a + "-2") == "SMK25 (puerto 2)" && n3.at (b + "-2") == "SMK25-2 (puerto 2)", "Windows: la primera vez, también");
            const auto n4 = names (fresh.named ({ dev ("SMK25", b), dev ("MIDIIN2 (SMK25)", b + "-2") }));
            check (n4.at (b) == "SMK25-2" && n4.at (b + "-2") == "SMK25-2 (puerto 2)", "Windows: uno solo enchufado, el suyo");
            Song song;
            song.tracks.resize (2);
            song.tracks[0].id = 1; song.tracks[1].id = 2;
            song.tracks[0].midiInputs = { "SMK25" };
            song.tracks[1].midiInputs = { "SMK25-2", "MIDIIN3 (SMK25)" }; // (guardada con la 0.99.9)
            std::map<juce::String, juce::uint32> who;
            for (auto& [device, id] : next.owners (song)) who[device] = id;
            check (who["SMK25"] == 1 && who["SMK25 (puerto 2)"] == 1 && who["SMK25-2"] == 2 && who["SMK25-2 (puerto 2)"] == 2, "Windows: cada teclado, entero, en su pista");
            // Guardar y volver a abrir: cada teclado, a su pista
            {
                const juce::String c = a.replace ("5&a", "9&c"), d = a.replace ("5&a", "9&d");
                auto reopen = [] (const Song& from)
                {
                    const auto f = juce::File::createTempFile (".session");
                    juce::String error;
                    Song back;
                    io::saveProject (from, f, error);
                    io::loadProject (f, back, error);
                    f.deleteFile();
                    return back;
                };
                auto ownersAre = [] (const MidiKeyboards& kb, const Song& of, const juce::String& id1, const juce::String& id2)
                {
                    std::map<juce::String, juce::uint32> o;
                    for (auto& [name, t] : kb.owners (of)) o[name] = t;
                    return o[kb.nameOf (id1, "?")] == 1 && o[kb.nameOf (id2, "?")] == 2;
                };
                MidiKeyboards pc;
                pc.named (two); // a: SMK25, b: SMK25-2
                Song work;
                work.tracks.resize (2);
                work.tracks[0].id = 1; work.tracks[1].id = 2;
                work.tracks[0].midiInputs = pc.portsOf ("SMK25");
                work.tracks[1].midiInputs = pc.portsOf ("SMK25-2");
                work.tracks[0].midiOutput = "sal-1"; work.tracks[0].midiOutputName = "SMK25";
                pc.settle (work, { dev ("SMK25", "sal-1") });
                work = reopen (work);
                check (work.tracks[0].midiIds.size() == 3, "la obra guarda qué aparato es cada uno");
                pc.named ({ dev ("SMK25", d), dev ("SMK25-2", c) }); // otro día, en otros USB
                pc.named (one);                                     // y otra vez donde estaban, en otro orden
                check (pc.nameOf (a, {}) == "SMK25" && pc.nameOf (b, {}) == "SMK25-2", "en otros USB y de vuelta: cada uno, su nombre");
                MidiKeyboards clean; // el programa, sin sus ajustes: los nombres salen al revés
                clean.named (one);
                check (clean.nameOf (a, {}) == "SMK25-2", "(sin ajustes, los nombres salen al revés)");
                auto there = work;
                clean.settle (there, {});
                check (ownersAre (clean, there, a, b), "y al abrir la obra, cada teclado en su pista");
                // Sin enchufar al abrirla; luego uno, luego el otro
                MidiKeyboards late;
                late.named ({});
                auto waiting = work;
                late.settle (waiting, {});
                check (waiting.tracks[1].midiInputs == work.tracks[1].midiInputs, "sin enchufar: se queda como estaba");
                late.named ({ dev ("SMK25", b) });
                late.settle (waiting, {});
                late.named ({ dev ("SMK25", b), dev ("SMK25-2", a) });
                late.settle (waiting, {});
                check (ownersAre (late, waiting, a, b), "enchufados después, el segundo primero: cada uno en su pista");
                // En otro equipo, con otros nombres y otros identificadores; y de vuelta
                MidiKeyboards web;
                web.named ({ dev ("SMK25 MIDI 1", "w1"), dev ("SMK25 MIDI 1", "w2"), dev ("Otro", "w3") });
                auto away = work;
                check (web.settle (away, { dev ("Otro", "x"), dev ("SMK25 MIDI 1", "y") }), "en otro equipo: cambian los aparatos");
                check (ownersAre (web, away, "w1", "w2"), "en otro equipo: los del mismo modelo, uno en cada pista");
                check (away.tracks[0].midiOutput == "y", "y la salida, la del mismo modelo");
                away = reopen (away);
                clean.settle (away, { dev ("Otro", "sal-0"), dev ("SMK25", "sal-1") });
                check (ownersAre (clean, away, a, b) && away.tracks[0].midiOutput == "sal-1", "y de vuelta en el primero: cada uno en la suya");
            }
            // Un aparato con dos entradas de verdad (un teclado en cada una): se separan al tocarlos
            double at = 0.0;
            for (int i = 0; i < 4; ++i, at += 200.0)
            {
                next.isCopy ("SMK25", M::noteOn (1, 50 + i, (juce::uint8) 80), at);
                next.isCopy ("SMK25 (puerto 2)", M::noteOn (1, 70 + i, (juce::uint8) 80), at + 90.0);
            }
            check (next.portsOf ("SMK25").size() == 1 && next.portsOf ("SMK25-2").size() == 2, "Windows: dos entradas con cosas distintas, dos teclados");
        }

        Song s;
        for (uint32_t id : { 1u, 2u, 3u })
        {
            Track tr;
            tr.id = id;
            tr.name = "Pista " + juce::String (id);
            tr.channel = (int) id;
            s.tracks.push_back (tr);
        }
        engine.keyboards.named ({ device ("SMK25", "usb-a"), device ("SMK25-2", "usb-b"), device ("MIDIIN3 (SMK25)", "usb-b-3"), device ("MIDIIN4 (SMK25)", "usb-a-4") });
        engine.syncTracks (s);
        engine.updateSequence (s);
        double now = 1000.0;
        // Toca y suelta una nota en unos puertos (lo mismo, a la vez); devuelve qué pistas han sonado
        auto play = [&] (juce::StringArray ports, int note)
        {
            for (int i = 0; i < 300; ++i) audio.audioDeviceIOCallbackWithContext (nullptr, 0, chans, 2, 512, {});
            juce::String heard;
            for (auto& p : ports) engine.midiArrived (p, M::noteOn (1, note, (juce::uint8) (60 + note % 40)).withTimeStamp (juce::Time::getMillisecondCounterHiRes() * 0.001), now += 0.4);
            std::array<float, 4> peak {};
            for (int i = 0; i < 20; ++i)
            {
                audio.audioDeviceIOCallbackWithContext (nullptr, 0, chans, 2, 512, {});
                for (uint32_t id : { 1u, 2u, 3u }) peak[id] = juce::jmax (peak[id], engine.trackLevel (id));
            }
            for (auto& p : ports) engine.midiArrived (p, M::noteOff (1, note).withTimeStamp (juce::Time::getMillisecondCounterHiRes() * 0.001), now + 120.4 + 0.4 * ports.indexOf (p));
            now += 400.0;
            for (uint32_t id : { 1u, 2u, 3u }) if (peak[id] > 0.02f) heard << (int) id;
            return heard;
        };
        const juce::StringArray one { "SMK25-2", "MIDIIN3 (SMK25)" }, other { "SMK25" };
        engine.setLiveTrack (1, 1);
        check (play (other, 60) == "1", "sin asignar: suena la elegida");
        {
            // Transposición de lo que se toca: la del teclado más la de la pista; lo que se sale, callado; percusión, no
            engine.setInputShifts ({ { "SMK25", -12 } });
            s.tracks[0].inputOctaves = 2; s.tracks[0].inputSemitones = -1;
            s.tracks[1].percussion = 5;
            engine.updateSequence (s);
            check (engine.inputShift ("SMK25", 1) == 11 && engine.inputShift ("SMK25-2", 1) == 23, "transpuesto: teclado y pista se suman");
            check (engine.inputShift ("SMK25", 2) == 0 && engine.inputShift ("SMK25", 3) == -12, "transpuesto: percusion no; otra pista, solo el teclado");
            check (play (other, 60) == "1", "transpuesto: suena");
            check (play (other, 120) == "", "transpuesto: la nota que se sale del MIDI no suena");
            // Cambiar la transposición con la tecla apretada: al soltar, calla la que sonaba
            auto level = [&] (int blocks)
            {
                float last = 0.0f;
                for (int i = 0; i < blocks; ++i) { audio.audioDeviceIOCallbackWithContext (nullptr, 0, chans, 2, 512, {}); last = engine.trackLevel (1); }
                return last;
            };
            level (300);
            engine.midiArrived ("SMK25", M::noteOn (1, 60, (juce::uint8) 100).withTimeStamp (juce::Time::getMillisecondCounterHiRes() * 0.001), now += 400.0);
            level (20);
            engine.setInputShifts ({ { "SMK25", 5 } });
            engine.midiArrived ("SMK25", M::noteOff (1, 60).withTimeStamp (juce::Time::getMillisecondCounterHiRes() * 0.001), now += 400.0);
            check (level (600) < 0.01f, "transpuesto: cambiar con la tecla apretada no deja la nota colgada");
            engine.setInputShifts ({});
            Song back;
            juce::String why;
            const juce::TemporaryFile saved (".session");
            check (io::saveProject (s, saved.getFile(), why) && io::loadProject (saved.getFile(), back, why) && back.tracks[0].inputOctaves == 2 && back.tracks[0].inputSemitones == -1
                   && back.tracks[2].inputOctaves == 0, "transpuesto: se guarda con la obra");
            s.tracks[0].inputOctaves = s.tracks[0].inputSemitones = 0;
            s.tracks[1].percussion = 0;
            engine.updateSequence (s);
        }
        s.tracks[1].midiInputs = { "SMK25-2" };
        engine.updateSequence (s);
        engine.setLiveTrack (3, 3);
        play (one, 62); play (one, 64); // (al principio no se sabe que los dos puertos son el mismo)
        check (engine.keyboards.portsOf ("SMK25-2").size() == 2, "dos puertos que mandan lo mismo a la vez: un teclado");
        engine.updateSequence (s); // (en el programa, al saberse)
        check (play (one, 65) == "2", "el de la 2, con la 3 elegida: solo la 2 (" + play (one, 65) + ")");
        s.tracks[2].midiInputs = { "SMK25" };
        engine.updateSequence (s);
        check (play (one, 67) == "2" && play (other, 67) == "3", "otro a la 3: cada uno, la suya");
        engine.setLiveTrack (2, 2);
        check (play (one, 69) == "2" && play (other, 69) == "3", "y con la 2 elegida, igual");
        check (play ({ "MIDIIN4 (SMK25)" }, 70).isEmpty(), "uno sin asignar, con una elegida que tiene el suyo: no la toca");
        engine.setLiveTrack (1, 1);
        check (play ({ "MIDIIN4 (SMK25)" }, 71) == "1", "y con una elegida sin teclado propio, sí");
        s.tracks[2].midiInputs = { "SMK25", "SMK25-2" }; // la captura: el mismo, en dos
        engine.updateSequence (s);
        check (play (one, 72) == "2" && play (other, 72) == "3", "el mismo en dos pistas: solo la primera");
        s.tracks[2].claimsInputs = true;
        engine.updateSequence (s);
        check (play (one, 74) == "3", "asignándolo ahora a la 3: la 3");
        s.tracks[2].claimsInputs = false;
        s.tracks[2].midiInputs = { "SMK25" };
        engine.updateSequence (s);
        s.tracks[1].midiInputs = { "Uno que no está" };
        engine.updateSequence (s);
        engine.setLiveTrack (2, 2);
        check (play ({ "MIDIIN4 (SMK25)" }, 76) == "2", "elegida, con su teclado sin conectar: la toca el que haya");

        // Dos teclados de verdad, tocando a la vez (no en el mismo instante, ni con la misma fuerza siempre)
        MidiKeyboards two2;
        double t = 0.0;
        juce::Random r (7);
        bool dropped = false;
        for (int i = 0; i < 400; ++i, t += 200.0)
        {
            const int n = 48 + r.nextInt (24);
            const double late = r.nextDouble() * 30.0;
            dropped = two2.isCopy ("SMK25", M::noteOn (1, n, (juce::uint8) (50 + r.nextInt (60))), t) || dropped;
            dropped = two2.isCopy ("SMK25-2", M::noteOn (1, n, (juce::uint8) (50 + r.nextInt (60))), t + late) || dropped;
            dropped = two2.isCopy ("SMK25", M::noteOff (1, n), t + 100.0) || dropped;
            dropped = two2.isCopy ("SMK25-2", M::noteOff (1, n), t + 100.0 + r.nextDouble() * 30.0) || dropped;
        }
        check (! dropped && two2.portsOf ("SMK25").size() == 1, "dos teclados al unísono: siguen siendo dos");
        // Y si por casualidad se hubieran tomado por uno, se deshace al tocar cada uno por su cuenta
        two2.load ("igual\tSMK25\tSMK25-2");
        for (int i = 0; i < 4; ++i, t += 200.0)
        {
            two2.isCopy ("SMK25", M::noteOn (1, 50 + i, (juce::uint8) 80), t);
            two2.isCopy ("SMK25-2", M::noteOn (1, 70 + i, (juce::uint8) 80), t + 90.0);
        }
        check (two2.portsOf ("SMK25").size() == 1, "tomados por uno sin serlo: se deshace");
    }
    std::cout << (ok ? "TODO BIEN" : "HAY FALLOS") << std::endl;
    return ok ? 0 : 1;
}
