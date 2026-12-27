// Sampler.h
#pragma once
#include <atomic>
#include <juce_audio_processors/juce_audio_processors.h>
#include "SampleInstrument.h"

namespace ss
{
/** Instrumento de muestras: toca sonidos grabados (con su bucle, su nota y su envolvente).
    Para el resto del programa es como un plugin más (con descripción propia, "Interno"), así se guarda,
    se carga y se comparte por el mismo camino. */
class Sampler : public juce::AudioProcessor
{
public:
    Sampler();
    ~Sampler() override;

    /** La "descripción de plugin" con que se guarda en la obra. */
    static juce::PluginDescription description();
    static bool isSamplerDescription (const juce::PluginDescription&);

    const juce::String getName() const override;
    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    double getTailLengthSeconds() const override { return 2.0; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    std::shared_ptr<const SampleInstrument> getInstrument() const;
    void setInstrument (SampleInstrument);
    /** El de otra pista, sin copiar sus muestras en memoria (quien lo edite se queda con el suyo). */
    void shareInstrument (std::shared_ptr<const SampleInstrument>);
    /** Nota de prueba (del editor). length en segundos; 0 = hasta stopAudition. */
    void auditionNote (int pitch, double seconds = 1.2);
    /** Probar una muestra concreta (aunque no tenga teclas, o las tenga otra): la nota pitch con ella. */
    void auditionSample (int sampleIndex, int pitch, double seconds = 1.5);
    void auditionOff (int pitch);
    std::atomic<int> forcedSample { -1 }; // la próxima nota que se pruebe, con esta muestra
    /** Dónde va cada voz que suena (muestra y posición), para dibujarlo en el editor. */
    std::vector<std::pair<int, double>> playingPositions() const;

    /** Se ha cambiado el instrumento desde su ventana (la obra queda con cambios). */
    static std::function<void (Sampler&)>& onEdited();
    /** Abrir los ajustes de audio (la entrada por la que se graba). */
    static std::function<void()>& onAudioSettings();
    /** Se ha abierto un archivo en su ventana (para la lista de recientes). */
    static std::function<void (const juce::File&)>& onFileOpened();

private:
    struct Voice
    {
        bool active = false;
        int note = 0, key = 0, sampleIndex = 0;
        std::shared_ptr<const SampleInstrument> inst;
        double pos = 0.0, step = 1.0;
        int dir = 1;
        bool held = true, pedalHeld = false, inSustainLoop = false;
        float velocity = 1.0f, envTime = 0.0f, adsr = 0.0f, fade = 1.0f, releaseFrom = 0.0f, panL = 1.0f, panR = 1.0f;
        int stage = 0; // ADSR: 0 ataque, 1 caída, 2 sostenido, 3 soltar
        juce::uint32 age = 0;
    };
    void startNote (int note, float velocity);
    void stopNote (int note);
    void render (Voice&, float* l, float* r, int n);
    float envelopeAt (const SampleInstrument&, Voice&, float dt);

    mutable juce::SpinLock lock;
    std::shared_ptr<const SampleInstrument> instrument;
    std::array<Voice, 48> voices;
    juce::uint32 ageCounter = 0;
    double rate = 44100.0;
    float bend = 0.0f; // semitonos
    int bendRange = 2, rpnMsb = 127, rpnLsb = 127;
    bool pedal = false;
    juce::SpinLock auditionLock;
    juce::MidiBuffer audition;
    std::vector<std::pair<int, int>> pendingOffs; // (nota, muestras que faltan)
    mutable juce::SpinLock positionsLock;
    std::vector<std::pair<int, double>> positions;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Sampler)
};
} // namespace ss
