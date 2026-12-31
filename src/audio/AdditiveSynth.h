// AdditiveSynth.h
#pragma once
#include <atomic>
#include <juce_audio_processors/juce_audio_processors.h>
#include "AdditiveEngine.h"

namespace ss
{
/** El instrumento aditivo (parciales y ruido medidos, uno a uno). Como el de muestras y el FM de seis, para el
    resto del programa es un plugin más, con descripción propia. */
class AdditiveSynth : public juce::AudioProcessor
{
public:
    AdditiveSynth();
    ~AdditiveSynth() override;

    static juce::PluginDescription description();
    static bool isAdditiveDescription (const juce::PluginDescription&);

    const juce::String getName() const override;
    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    double getTailLengthSeconds() const override { return 4.0; }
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

    AdditivePatch getPatch() const;
    /** Otro sonido; retouched: el mismo, retocado (lo que suena sigue sonando, ya cambiado). */
    void setPatch (const AdditivePatch&, bool retouched);
    std::atomic<float> volume { 0.8f };
    void auditionNote (int pitch, double seconds = 1.2, int velocity = 100);
    /** Lo que se oye al elegirlo de una lista: tres notas de las que tiene medidas (o varios golpes, en una batería). */
    void auditionInstrument();

    /** Se ha cambiado algo desde su ventana (la obra queda con cambios). */
    static std::function<void (AdditiveSynth&)>& onEdited();
    static std::function<void (AdditiveSynth&)>& onChooseOtherInstrument();

private:
    mutable juce::SpinLock lock;
    std::shared_ptr<const AdditivePatch> patch;             // el de ahora (hilo de mensajes)
    std::vector<std::shared_ptr<const AdditivePatch>> kept; // los que el motor aún puede estar usando
    int pending = 0;                                        // 1 otro sonido, 2 retocado: lo recoge el hilo de audio
    AdditiveEngine engine;
    double rate = 44100.0;
    int bendRange = 2, bend = 0x2000, rpnMsb = 127, rpnLsb = 127;
    struct Cue { int samples, note, velocity; };            // velocity 0: soltarla
    juce::SpinLock auditionLock;
    std::vector<Cue> cues;
    std::vector<float> left, right;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AdditiveSynth)
};

/** Los bancos de sonidos aditivos: los de fábrica, los tuyos y los que se importan (archivos .aditivo). */
namespace additivebank
{
struct Bank
{
    juce::String name;
    juce::File file;                      // (ninguno: los de fábrica)
    std::vector<AdditivePatch> patches;
    bool factory = false;
    juce::String shownName() const;       // «De fábrica: Primera órbita»
};
juce::File folder();
juce::File mineFolder();
/** De fábrica, los tuyos y los importados. Se vuelve a leer solo si ha cambiado algo. */
const std::vector<Bank>& all();
void forget();
std::vector<Bank> factoryBanks();
bool readFile (const juce::File&, std::vector<AdditivePatch>&, juce::String& bankName, juce::String& error);
/** Copia un banco o un sonido a la carpeta. Devuelve cuántos sonidos trae (0: error dice por qué). */
int addFile (const juce::File&, juce::String& error);
/** Guarda un sonido suelto en «Los tuyos» (uno con el mismo nombre se cambia). */
bool saveMine (const AdditivePatch&);
} // namespace additivebank

/** Los sonidos de fábrica, dentro del programa (AdditiveFactoryData.cpp, que lo escribe tools/aditivo_fabrica.py). */
namespace additivefactory
{
const unsigned char* data();
int size();
} // namespace additivefactory
} // namespace ss
