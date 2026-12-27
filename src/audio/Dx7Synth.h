// Dx7Synth.h
#pragma once
#include <atomic>
#include <juce_audio_processors/juce_audio_processors.h>
#include "Dx7Engine.h"

namespace ss
{
/** Instrumento de FM de seis operadores, compatible con el DX7 (sus sonidos .syx). Como el de muestras, para el
    resto del programa es un plugin más, con descripción propia. */
class Dx7Synth : public juce::AudioProcessor
{
public:
    Dx7Synth();
    ~Dx7Synth() override;

    static juce::PluginDescription description();
    static bool isDx7Description (const juce::PluginDescription&);

    const juce::String getName() const override;
    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    double getTailLengthSeconds() const override { return 3.0; }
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

    Dx7Voice getVoice() const;
    /** Otro sonido; retouched: el mismo, retocado (lo que suena sigue sonando, ya cambiado). */
    void setVoice (const Dx7Voice&, bool retouched);
    std::atomic<float> volume { 0.8f };
    void auditionNote (int pitch, double seconds = 1.2, int velocity = 100);
    /** Lo que se oye al elegirlo de una lista: tres notas seguidas, en octavas distintas. */
    void auditionInstrument();

    /** Se ha cambiado algo desde su ventana (la obra queda con cambios). */
    static std::function<void (Dx7Synth&)>& onEdited();
    static std::function<void (Dx7Synth&)>& onChooseOtherInstrument();

private:
    mutable juce::SpinLock lock;
    Dx7Voice voice;                       // lo de la ventana (hilo de mensajes)
    int pending = 0;                      // 1 otro sonido, 2 retocado: lo recoge el hilo de audio
    Dx7Engine engine;
    double rate = 44100.0;
    int bendRange = 2, bend = 0x2000, rpnMsb = 127, rpnLsb = 127;
    struct Cue { int samples, note, velocity; }; // velocity 0: soltarla
    juce::SpinLock auditionLock;
    std::vector<Cue> cues;
    std::vector<float> mono;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Dx7Synth)
};

/** Los bancos .syx que se han importado, en la carpeta de sonidos del programa. */
namespace dx7bank
{
struct Bank
{
    juce::String name;
    juce::File file;                      // (ninguno: los de fábrica)
    std::vector<Dx7Voice> voices;
    bool factory = false;
    juce::String shownName() const;       // «De fábrica: Pianos»
};
juce::File folder();
/** De fábrica, los tuyos y los importados. Se vuelve a leer solo si ha cambiado la carpeta. */
const std::vector<Bank>& all();
void forget();                            // que se vuelva a leer
/** Los bancos de fábrica: los de su dueño (FactorySounds) o, sin ellos, el del programa. Salen los primeros en all(). */
std::vector<Bank> factoryBanks();
void setFactory (std::vector<Bank>);
/** Copia un .syx a la carpeta. Devuelve cuántos sonidos trae (0: error dice por qué). */
int addFile (const juce::File&, juce::String& error);
bool readFile (const juce::File&, std::vector<Dx7Voice>&, juce::String& error);
/** Guarda un sonido suelto en «Los tuyos» (uno con el mismo nombre se cambia). */
bool saveMine (const Dx7Voice&);
juce::File mineFolder();
/** Si es un sonido de percusión: lo que se haya dicho de él o, si no, por el nombre (el DX7 no lo apunta). */
bool isPercussion (const Dx7Voice&);
bool percussionByName (const juce::String& name);
/** Decirlo a mano: vale para ese sonido esté en el banco que esté (se guarda con los FM6 de este equipo). */
void setPercussion (const Dx7Voice&, bool);
} // namespace dx7bank
} // namespace ss
