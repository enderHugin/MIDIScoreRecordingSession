// BasicSynth.cpp
#include "BasicSynth.h"
#include "../ui/SynthEditor.h"
#include <cmath>

namespace ss
{
namespace
{
constexpr int kTableSize = 2048;

struct AnySound : public juce::SynthesiserSound
{
    bool appliesToNote (int) override { return true; }
    bool appliesToChannel (int) override { return true; }
};

struct Voice : public juce::SynthesiserVoice
{
    explicit Voice (const BasicSynth& o) : owner (o) {}

    bool canPlaySound (juce::SynthesiserSound*) override { return true; }

    void startNote (int note, float vel, juce::SynthesiserSound*, int) override
    {
        state = owner.current();
        const auto& p = state->patch;
        const double sr = getSampleRate();
        const double freq = juce::MidiMessage::getMidiNoteInHertz (note);
        inc = freq / sr;                                   // ciclos por muestra
        inc2 = inc * std::pow (2.0, p.detune / 1200.0);   // segunda onda, desafinada
        modInc = inc * p.fmRatio;
        phase = phase2 = modPhase = 0.0;
        level = p.volume * 0.28f * (1.0f - p.velocity + p.velocity * vel);
        // Notas agudas: caída más corta (según "segunAltura")
        const double keyFactor = std::pow (2.0, -p.keyTrack * (note - 60) / 24.0);
        attackStep = 1.0 / std::max (1.0, p.attack * sr);
        decayMul = std::exp (std::log (0.001) / std::max (1.0, p.decay * keyFactor * sr));
        releaseMul = std::exp (std::log (0.001) / std::max (1.0, p.release * sr));
        fmMul = p.fmDecay > 0.0f ? std::exp (std::log (0.01) / std::max (1.0, p.fmDecay * keyFactor * sr)) : 1.0;
        fmEnv = 1.0;
        env = 0.0;
        stage = Stage::Attack;
    }

    void stopNote (float, bool allowTailOff) override
    {
        if (allowTailOff)
            stage = Stage::Release;
        else
            finish();
    }

    void pitchWheelMoved (int) override {}
    void controllerMoved (int, int) override {}

    float lookup (const std::vector<float>& t, double ph) const noexcept
    {
        ph -= std::floor (ph);
        const double pos = ph * kTableSize;
        const int i = (int) pos;
        const float frac = (float) (pos - i);
        const float a = t[(size_t) i], b = t[(size_t) ((i + 1) & (kTableSize - 1))];
        return a + (b - a) * frac;
    }

    void renderNextBlock (juce::AudioBuffer<float>& out, int start, int num) override
    {
        if (stage == Stage::Idle || state == nullptr)
            return;
        const auto& p = state->patch;
        const auto& table = state->table;
        const double sustain = p.sustain;
        const bool fm = p.fmDepth > 0.001f, two = p.detune > 0.01f;
        for (int i = 0; i < num; ++i)
        {
            switch (stage)
            {
                case Stage::Attack:
                    env += attackStep;
                    if (env >= 1.0) { env = 1.0; stage = Stage::Decay; }
                    break;
                case Stage::Decay:
                    env = sustain + (env - sustain) * decayMul;
                    if (sustain <= 0.0 && env < 0.0005) { finish(); return; }
                    break;
                case Stage::Release:
                    env *= releaseMul;
                    if (env < 0.0005) { finish(); return; }
                    break;
                case Stage::Idle:
                    return;
            }
            double offset = 0.0;
            if (fm)
            {
                offset = std::sin (juce::MathConstants<double>::twoPi * modPhase) * p.fmDepth * fmEnv / juce::MathConstants<double>::twoPi;
                modPhase += modInc;
                fmEnv *= fmMul;
            }
            float s = lookup (table, phase + offset);
            if (two)
            {
                s = 0.5f * (s + lookup (table, phase2 + offset));
                phase2 += inc2;
            }
            phase += inc;
            const float sample = s * level * (float) env;
            for (int ch = 0; ch < out.getNumChannels(); ++ch)
                out.addSample (ch, start + i, sample);
        }
        // Que las fases no crezcan sin fin
        phase -= std::floor (phase); phase2 -= std::floor (phase2); modPhase -= std::floor (modPhase);
    }

    void finish()
    {
        stage = Stage::Idle;
        clearCurrentNote();
    }

    enum class Stage { Idle, Attack, Decay, Release };
    const BasicSynth& owner;
    std::shared_ptr<const BasicSynth::Shared> state;
    Stage stage = Stage::Idle;
    double phase = 0, phase2 = 0, modPhase = 0, inc = 0, inc2 = 0, modInc = 0;
    double env = 0, attackStep = 0, decayMul = 1, releaseMul = 1, fmEnv = 1, fmMul = 1;
    float level = 0;
};
} // namespace

BasicSynth::BasicSynth()
    : AudioProcessor (BusesProperties().withOutput ("Salida", juce::AudioChannelSet::stereo(), true))
{
    setPatch (SynthPatch::builtIns().front());
    for (int i = 0; i < 24; ++i)
        synth.addVoice (new Voice (*this));
    synth.addSound (new AnySound());
}

juce::File& BasicSynth::soundsFolder()
{
    static juce::File f;
    return f;
}

std::function<void (BasicSynth&)>& BasicSynth::onChooseOtherInstrument()
{
    static std::function<void (BasicSynth&)> f;
    return f;
}

std::function<void (BasicSynth&)>& BasicSynth::onPatchEdited()
{
    static std::function<void (BasicSynth&)> f;
    return f;
}

std::shared_ptr<const BasicSynth::Shared> BasicSynth::current() const
{
    const juce::SpinLock::ScopedLockType sl (patchLock);
    return shared;
}

SynthPatch BasicSynth::getPatch() const
{
    return current()->patch;
}

void BasicSynth::setPatch (const SynthPatch& p)
{
    auto s = std::make_shared<Shared>();
    s->patch = p;
    s->table = p.buildTable (kTableSize);
    const juce::SpinLock::ScopedLockType sl (patchLock);
    shared = std::move (s);
}

void BasicSynth::auditionNote (int pitch)
{
    {
        const juce::SpinLock::ScopedLockType sl (auditionLock);
        audition.addEvent (juce::MidiMessage::noteOn (1, pitch, (juce::uint8) 100), 0);
    }
    std::weak_ptr<bool> weak = alive;
    juce::Timer::callAfterDelay (600, [this, weak, pitch]
    {
        if (weak.expired())
            return;
        const juce::SpinLock::ScopedLockType sl (auditionLock);
        audition.addEvent (juce::MidiMessage::noteOff (1, pitch), 0);
    });
}

void BasicSynth::prepareToPlay (double sampleRate, int)
{
    synth.setCurrentPlaybackSampleRate (sampleRate);
}

void BasicSynth::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    buffer.clear();
    {
        const juce::SpinLock::ScopedLockType sl (auditionLock);
        if (! audition.isEmpty())
        {
            midi.addEvents (audition, 0, -1, 0);
            audition.clear();
        }
    }
    synth.renderNextBlock (buffer, midi, 0, buffer.getNumSamples());
}

void BasicSynth::getStateInformation (juce::MemoryBlock& data)
{
    const auto json = getPatch().toJson();
    data.replaceAll (json.toRawUTF8(), json.getNumBytesAsUTF8());
}

void BasicSynth::setStateInformation (const void* data, int size)
{
    const auto json = juce::String::fromUTF8 (static_cast<const char*> (data), size);
    const auto v = juce::JSON::parse (json);
    if (v.isObject())
        setPatch (SynthPatch::fromVar (v));
}

juce::AudioProcessorEditor* BasicSynth::createEditor()
{
    return new SynthEditor (*this);
}
} // namespace ss
