// BasicSynth.cpp
#include "BasicSynth.h"
#include <cmath>

namespace ss
{
namespace
{
struct AnySound : public juce::SynthesiserSound
{
    bool appliesToNote (int) override { return true; }
    bool appliesToChannel (int) override { return true; }
};

struct PianoVoice : public juce::SynthesiserVoice
{
    bool canPlaySound (juce::SynthesiserSound*) override { return true; }

    void startNote (int note, float velocity, juce::SynthesiserSound*, int) override
    {
        const double sr = getSampleRate();
        const double freq = juce::MidiMessage::getMidiNoteInHertz (note);
        delta = juce::MathConstants<double>::twoPi * freq / sr;
        phase = 0.0;
        level = 0.18 * velocity;
        env = 1.0;
        // Las notas agudas se apagan antes, como en un piano.
        const double decaySeconds = juce::jlimit (0.6, 6.0, 900.0 / freq);
        decay = std::exp (std::log (0.001) / (decaySeconds * sr));
        release = 1.0;
        releasing = false;
    }

    void stopNote (float, bool allowTailOff) override
    {
        if (allowTailOff)
        {
            releasing = true;
            release = std::exp (std::log (0.001) / (0.25 * getSampleRate()));
        }
        else
        {
            clearCurrentNote();
            delta = 0.0;
        }
    }

    void pitchWheelMoved (int) override {}
    void controllerMoved (int, int) override {}

    void renderNextBlock (juce::AudioBuffer<float>& out, int start, int num) override
    {
        if (delta <= 0.0)
            return;

        for (int i = 0; i < num; ++i)
        {
            const double s = std::sin (phase) + 0.45 * std::sin (2.0 * phase)
                           + 0.2 * std::sin (3.0 * phase) + 0.08 * std::sin (5.0 * phase);
            const float sample = (float) (s * level * env);
            for (int ch = 0; ch < out.getNumChannels(); ++ch)
                out.addSample (ch, start + i, sample);

            phase += delta;
            env *= decay;
            if (releasing)
                env *= release;

            if (env < 0.0005)
            {
                clearCurrentNote();
                delta = 0.0;
                break;
            }
        }
    }

    double phase = 0, delta = 0, level = 0, env = 0, decay = 1, release = 1;
    bool releasing = false;
};
} // namespace

BasicSynth::BasicSynth()
    : AudioProcessor (BusesProperties().withOutput ("Salida", juce::AudioChannelSet::stereo(), true))
{
    for (int i = 0; i < 24; ++i)
        synth.addVoice (new PianoVoice());
    synth.addSound (new AnySound());
}

void BasicSynth::prepareToPlay (double sampleRate, int)
{
    synth.setCurrentPlaybackSampleRate (sampleRate);
}

void BasicSynth::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    buffer.clear();
    synth.renderNextBlock (buffer, midi, 0, buffer.getNumSamples());
}
} // namespace ss
