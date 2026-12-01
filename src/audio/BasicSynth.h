// BasicSynth.h
#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "../model/Song.h"

namespace ss
{
/** Instrumento interno sencillo (tipo piano eléctrico) para que el programa suene
    sin ningún plugin instalado. */
class BasicSynth : public juce::AudioProcessor
{
public:
    BasicSynth();

    const juce::String getName() const override { return ss::txt ("Sintetizador básico"); }
    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    double getTailLengthSeconds() const override { return 1.0; }
    bool acceptsMidi() const override { return true; }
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

private:
    juce::Synthesiser synth;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (BasicSynth)
};
} // namespace ss
