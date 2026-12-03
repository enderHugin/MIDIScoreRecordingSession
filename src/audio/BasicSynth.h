// BasicSynth.h
#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "../model/Song.h"
#include "SynthPatch.h"

namespace ss
{
/** Sintetizador interno: onda aditiva (armónicos) con FM de dos operadores y envolvente ADSR.
    Suena sin ningún plugin instalado; sus sonidos se guardan con la obra y como archivos. */
class BasicSynth : public juce::AudioProcessor
{
public:
    BasicSynth();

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

private:
    juce::Synthesiser synth;
    mutable juce::SpinLock patchLock;
    std::shared_ptr<const Shared> shared;
    std::vector<std::shared_ptr<const Shared>> gmSounds;   // los 128 (se preparan al activar el modo GM)
    std::atomic<int> gmProgram { 0 };
    std::atomic<int> drumKit { 0 };
    std::atomic<int> bendRange { 2 };
    int rpnMsb = 127, rpnLsb = 127;
    juce::SpinLock auditionLock;
    juce::MidiBuffer audition;                         // notas de prueba pendientes
    std::shared_ptr<bool> alive = std::make_shared<bool> (true);
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (BasicSynth)
};
} // namespace ss
