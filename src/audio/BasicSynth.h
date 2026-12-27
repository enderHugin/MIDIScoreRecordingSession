// BasicSynth.h
#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "../model/Song.h"
#include "SynthPatch.h"

struct tsf;

namespace ss
{
namespace gmmap { struct Font; }
/** Sintetizador interno: onda aditiva (armónicos) con FM de dos operadores y envolvente ADSR.
    Suena sin ningún plugin instalado; sus sonidos se guardan con la obra y como archivos. */
class BasicSynth : public juce::AudioProcessor
{
public:
    BasicSynth();
    ~BasicSynth() override;
    /** El mapa General MIDI o el SoundFont han cambiado: preparar de nuevo (hilo de mensajes). */
    void refreshGeneralMidi();
    /** El SoundFont ha cambiado (o ya está listo): solo lo notan las pistas con el set SF2. */
    void refreshSoundFont();
    /** General MIDI con el set SF2 (lo que tiene puesto la pista). */
    bool isRecorded() const;
    /** ...y que además suena ya con él (mientras el SF2 se prepara en segundo plano, suena con el OPL). */
    bool usesSoundFont() const;
    /** El SF2 propio de la pista está aquí, pero aún no se ha terminado de abrir (suena mientras con el de Configuración). */
    bool waitsForSoundFont() const;

    const juce::String getName() const override { return ss::txt ("Sintetizador interno"); }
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

    SynthPatch getPatch() const;
    void setPatch (const SynthPatch&);
    /** Toca una nota de prueba (botón "Probar" del editor). */
    void auditionNote (int pitch);
    /** Enseña el instrumento recién elegido: un Do en tres octavas (grave, central y agudo), uno tras otro; con
        drums (canal 10), bombo, caja y charles. Si se elige otro antes de acabar, lo que faltaba no suena. */
    void auditionInstrument (bool drums = false);

    /** Lo que compartes las voces: el sonido y la tabla de su onda. */
    struct Shared
    {
        SynthPatch patch;
        std::vector<float> table;
    };
    std::shared_ptr<const Shared> current() const;
    /** El sonido para una nota: en modo General MIDI, el del programa actual de la pista. */
    std::shared_ptr<const Shared> forNote() const;
    bool isGeneralMidi() const;
    /** Programa General MIDI (0-127) que suena en modo General MIDI. */
    /** Programa GM; en una pista del canal 10, el juego de batería (Standard, Room, Power, Electronic,
        TR-808, Jazz, Brush, Orchestra, SFX). */
    void setGmProgram (int program);
    int getDrumKit() const { return drumKit.load(); }
    int getGmProgram() const { return gmProgram.load(); }
    /** Margen del pitch bend en semitonos (RPN 0; 2 si nadie lo cambia). */
    int getBendRange() const { return bendRange.load(); }

    /** Carpeta de los sonidos guardados (la pone la ventana principal). */
    static juce::File& soundsFolder();
    /** "Otros instrumentos..." en el editor: abrir los ajustes de la pista con la lista completa. */
    static std::function<void (BasicSynth&)>& onChooseOtherInstrument();
    /** Se ha cambiado el sonido desde su ventana (la obra queda con cambios). */
    static std::function<void (BasicSynth&)>& onPatchEdited();
    /** Botón "Mapa GM" del editor: el menú del mapa General MIDI (con el sonido que se está viendo). */
    static std::function<void (BasicSynth&, juce::Component* button, const SynthPatch& shown)>& onGmMapMenu();

private:
    juce::Synthesiser synth;
    mutable juce::SpinLock patchLock;
    std::shared_ptr<const Shared> shared;
    std::vector<std::shared_ptr<const Shared>> gmSounds;   // los 128 (se preparan al activar el modo GM)
    std::atomic<int> gmProgram { 0 };
    std::atomic<int> drumKit { 0 };
    std::atomic<int> soundFontKit { 0 }; // la batería del SF2: la que diga la pista, aunque no sea de las del estándar
    std::atomic<int> bendRange { 2 };
    // SoundFont (TinySoundFont): una copia propia que comparte las muestras
    tsf* soundFont = nullptr;
    std::shared_ptr<const gmmap::Font> ownFont; // el de la pista, si no es el de Configuración (mientras lo use alguien, sigue abierto)
    juce::String ownFontKey;                    // cuál se ha pedido
    mutable juce::SpinLock soundFontLock;
    double currentRate = 44100.0;
    std::vector<float> interleaved;
    std::atomic<bool> programPending { true };
    void renderSoundFont (tsf* f, juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi);
    int rpnMsb = 127, rpnLsb = 127;
    juce::SpinLock auditionLock;
    juce::MidiBuffer audition;                         // notas de prueba pendientes
    int auditionRun = 0;                               // (hilo de la ventana) la última muestra pedida
    std::shared_ptr<bool> alive = std::make_shared<bool> (true);
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (BasicSynth)
};
} // namespace ss
