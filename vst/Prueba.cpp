// Prueba.cpp
#include <juce_audio_processors/juce_audio_processors.h>
#ifndef SOLO_MONO
 #define SOLO_MONO 0
#endif
struct P;
struct Ed : juce::AudioProcessorEditor
{
    juce::TextEditor t; juce::Slider s;
    explicit Ed (juce::AudioProcessor& p) : juce::AudioProcessorEditor (p) { addAndMakeVisible (t); addAndMakeVisible (s); setSize (360, 160); }
    void paint (juce::Graphics& g) override { g.fillAll (juce::Colours::darkslategrey); g.setColour (juce::Colours::white); g.drawText (getAudioProcessor()->getName(), 10, 110, 300, 30, juce::Justification::left); }
    void resized() override { t.setBounds (10, 10, 200, 28); s.setBounds (10, 60, 300, 30); }
};
struct P : juce::AudioProcessor
{
    static BusesProperties b() { auto s = juce::AudioChannelSet::mono(); return BusesProperties().withInput ("In", s, true).withOutput ("Out", s, true); }
    P() : juce::AudioProcessor (b()) {}
    bool isBusesLayoutSupported (const BusesLayout& l) const override
    { const int i = l.getMainInputChannels(), o = l.getMainOutputChannels(); return i == o && (i == 1 || (! SOLO_MONO && i == 2)); }
    void processBlock (juce::AudioBuffer<float>& x, juce::MidiBuffer&) override { x.applyGain (0.9f); }
    const juce::String getName() const override { return JucePlugin_Name; }
    void prepareToPlay (double, int) override {}
    void releaseResources() override {}
    double getTailLengthSeconds() const override { return 0; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    juce::AudioProcessorEditor* createEditor() override { return new Ed (*this); }
    bool hasEditor() const override { return true; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override {}
    void setStateInformation (const void*, int) override {}
};
#ifndef TARDA
 #define TARDA 0
#endif
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    if (TARDA < 0) std::abort();
    if (TARDA > 0) juce::Thread::sleep (TARDA * 1000);
    return new P();
}
