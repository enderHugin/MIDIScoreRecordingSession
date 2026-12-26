// SynthEditor.h
#pragma once
#include "../audio/BasicSynth.h"

namespace ss
{
/** Ventana del sintetizador interno: sonidos (de fábrica y tuyos), timbre, FM y envolvente. */
class SynthEditor : public juce::AudioProcessorEditor, private juce::ChangeListener
{
public:
    explicit SynthEditor (BasicSynth&);
    ~SynthEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    struct Knob
    {
        juce::Slider slider;
        juce::Label label;
        float SynthPatch::* member = nullptr;
    };

    void fillSounds();
    void changeListenerCallback (juce::ChangeBroadcaster*) override { fillSounds(); refreshKnobs(); }
    void chooseSound (int index);
    void pushToSynth();
    void refreshKnobs();
    void saveAs();
    void deleteSound();
    void importSound();
    void exportSound();

    BasicSynth& synth;
    SynthPatch patch;
    juce::OwnedArray<Knob> knobs;
    juce::ComboBox sounds;
    juce::TextButton saveAsButton, remove, import, exportButton, test, other, gmMap;
    juce::Array<juce::File> saved;
    std::unique_ptr<juce::FileChooser> chooser;
    juce::Rectangle<int> waveArea, envArea;
    std::array<juce::Rectangle<int>, 7> groups;
    bool updating = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SynthEditor)
};
} // namespace ss
