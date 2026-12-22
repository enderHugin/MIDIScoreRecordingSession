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
#include "audio/SampleInstrument.h"
#include "audio/SynthPatch.h"
#include <iostream>

using namespace ss;

namespace
{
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
    synth->setPatch (SynthPatch::generalMidiPatch());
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

    gmmap::clearSoundFont();
    std::cout << (ok ? "TODO BIEN" : "HAY FALLOS") << std::endl;
    return ok ? 0 : 1;
}
