// BasicSynth.cpp
#include "BasicSynth.h"
#include "../ui/SynthEditor.h"
#include "../model/GeneralMidi.h"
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

/** Un golpe de batería General MIDI hecho con un tono que baja (bombo, timbales) y ruido filtrado
    (caja, platos). Las notas 35-81 del canal 10. */
struct DrumRecipe
{
    float f0 = 0, f1 = 0, sweep = 0.05f, toneDecay = 0.2f, tone = 0;   // tono: de f0 a f1 Hz
    float noiseDecay = 0.1f, noise = 0, highpass = 0.5f;                  // ruido
    bool metallic = false;                                                // platos, cencerro, triángulo
};

DrumRecipe drumRecipeStandard (int note)
{
    DrumRecipe r;
    auto tom = [&r] (float f) { r.f0 = f * 1.6f; r.f1 = f; r.sweep = 0.05f; r.toneDecay = 0.35f; r.tone = 0.9f; r.noise = 0.12f; r.noiseDecay = 0.05f; };
    switch (note)
    {
        case 35: case 36: r = { 150, 45, 0.06f, 0.38f, 1.0f, 0.01f, 0.2f, 0.2f, false }; break;     // bombo
        case 37: r = { 900, 700, 0.01f, 0.03f, 0.4f, 0.02f, 0.5f, 0.7f, false }; break;               // golpe en el aro
        case 38: case 40: r = { 230, 180, 0.02f, 0.10f, 0.45f, 0.18f, 0.85f, 0.55f, false }; break;  // caja
        case 39: r = { 0, 0, 0, 0, 0, 0.13f, 1.0f, 0.65f, false }; break;                             // palmada
        case 41: tom (75); break;  case 43: tom (95); break;  case 45: tom (115); break;
        case 47: tom (135); break; case 48: tom (160); break; case 50: tom (190); break;
        case 42: r = { 0, 0, 0, 0, 0, 0.045f, 0.55f, 0.93f, true }; break;                            // charles cerrado
        case 44: r = { 0, 0, 0, 0, 0, 0.08f, 0.45f, 0.93f, true }; break;                             // charles con el pie
        case 46: r = { 0, 0, 0, 0, 0, 0.45f, 0.5f, 0.92f, true }; break;                              // charles abierto
        case 49: case 57: r = { 0, 0, 0, 0, 0, 1.5f, 0.55f, 0.85f, true }; break;                     // platos
        case 51: case 59: r = { 3200, 3200, 0, 0.6f, 0.08f, 0.9f, 0.35f, 0.9f, true }; break;        // ride
        case 52: r = { 0, 0, 0, 0, 0, 1.1f, 0.6f, 0.8f, true }; break;                                // china
        case 53: r = { 950, 950, 0, 0.8f, 0.3f, 0.5f, 0.2f, 0.9f, true }; break;                      // campana del ride
        case 54: r = { 0, 0, 0, 0, 0, 0.25f, 0.5f, 0.95f, true }; break;                              // pandereta
        case 55: r = { 0, 0, 0, 0, 0, 0.6f, 0.5f, 0.88f, true }; break;                               // splash
        case 56: r = { 560, 560, 0, 0.25f, 0.6f, 0.02f, 0.1f, 0.8f, true }; break;                    // cencerro
        case 60: case 61: case 62: case 63: case 64:                                                 // bongós y congas
            r = { 420.0f - (note - 60) * 45.0f, 380.0f - (note - 60) * 45.0f, 0.02f, 0.18f, 0.8f, 0.02f, 0.15f, 0.5f, false }; break;
        case 65: case 66: tom (note == 65 ? 210.0f : 170.0f); break;                                 // timbales latinos
        case 69: case 70: r = { 0, 0, 0, 0, 0, 0.07f, 0.4f, 0.95f, false }; break;                    // cabasa, maracas
        case 75: r = { 2500, 2500, 0, 0.05f, 0.7f, 0, 0, 0.5f, false }; break;                         // claves
        case 76: case 77: r = { note == 76 ? 1100.0f : 850.0f, note == 76 ? 1000.0f : 780.0f, 0.01f, 0.07f, 0.7f, 0.01f, 0.1f, 0.6f, false }; break; // caja china
        case 80: case 81: r = { 4200, 4200, 0, note == 80 ? 0.15f : 1.1f, 0.35f, 0, 0, 0.5f, true }; break; // triángulo
        default: r = { 300, 250, 0.02f, 0.12f, 0.4f, 0.08f, 0.4f, 0.7f, false }; break;
    }
    return r;
}

/** Los juegos de batería GM: el mismo mapa de notas con otro carácter. */
DrumRecipe drumRecipe (int note, int kit)
{
    auto r = drumRecipeStandard (note);
    const bool kick = note == 35 || note == 36, snare = note == 38 || note == 40 || note == 37 || note == 39;
    const bool tom = note == 41 || note == 43 || note == 45 || note == 47 || note == 48 || note == 50;
    const bool hat = note == 42 || note == 44 || note == 46;
    switch (kit)
    {
        case 8: // Room: más sala, cola más larga
            r.toneDecay *= 1.35f; r.noiseDecay *= 1.5f;
            break;
        case 16: // Power: más pegada y cuerpo
            if (kick) { r.f0 = 180; r.f1 = 50; r.toneDecay = 0.45f; r.noise = 0.35f; }
            if (snare) { r.tone = 0.7f; r.noise = 1.0f; r.noiseDecay = 0.24f; }
            if (tom) { r.toneDecay *= 1.4f; r.tone = 1.0f; }
            break;
        case 24: // Electronic: sintética, barridos largos
            if (kick) { r.f0 = 220; r.f1 = 50; r.sweep = 0.12f; r.toneDecay = 0.5f; r.noise = 0.0f; }
            if (snare) { r.f0 = 300; r.f1 = 160; r.sweep = 0.05f; r.tone = 0.8f; r.noise = 0.7f; r.highpass = 0.75f; }
            if (tom) { r.sweep = 0.25f; r.f0 *= 1.8f; r.noise = 0.0f; r.toneDecay *= 1.3f; }
            break;
        case 25: // TR-808: bombo largo y grave, caja con tono, charles finos
            if (kick) { r.f0 = 95; r.f1 = 42; r.sweep = 0.03f; r.toneDecay = 1.1f; r.noise = 0.0f; }
            if (snare && note != 39) { r.f0 = 240; r.f1 = 220; r.tone = 0.75f; r.toneDecay = 0.08f; r.noise = 0.6f; r.noiseDecay = 0.14f; r.highpass = 0.8f; }
            if (note == 39) { r.noiseDecay = 0.2f; r.highpass = 0.8f; }
            if (hat) { r.noiseDecay *= 0.6f; r.highpass = 0.97f; }
            if (tom) { r.sweep = 0.01f; r.noise = 0.0f; r.toneDecay *= 1.8f; }
            if (note == 56) { r.f0 = r.f1 = 800; r.toneDecay = 0.35f; } // cencerro del 808
            break;
        case 32: // Jazz: más suave y abierta
            if (kick) { r.f0 = 120; r.f1 = 60; r.toneDecay = 0.25f; r.noise = 0.05f; }
            if (snare) { r.tone = 0.3f; r.noiseDecay = 0.25f; r.highpass = 0.65f; }
            if (tom) { r.f0 *= 1.15f; r.f1 *= 1.15f; r.toneDecay *= 0.9f; }
            break;
        case 40: // Brush: escobillas en la caja (barrido de ruido, sin golpe de tono)
            if (snare) { r.tone = 0.08f; r.noise = 0.7f; r.noiseDecay = 0.35f; r.highpass = 0.7f; }
            if (kick) { r.toneDecay = 0.22f; r.noise = 0.0f; }
            if (hat) r.noise *= 0.8f;
            break;
        case 48: // Orchestra: bombo de concierto y timbales (tom = timbal afinado, largo)
            if (kick) { r.f0 = 70; r.f1 = 40; r.sweep = 0.1f; r.toneDecay = 1.4f; r.noise = 0.25f; r.noiseDecay = 0.4f; }
            if (tom) { r.sweep = 0.02f; r.f0 = r.f1 * 1.05f; r.toneDecay = 1.2f; r.noise = 0.05f; }
            if (snare) { r.noiseDecay = 0.3f; r.tone = 0.25f; }
            if (note == 49 || note == 57) r.noiseDecay = 2.5f; // platos de choque
            break;
        default: // 0 Standard; 56 SFX: el estándar
            break;
    }
    return r;
}

struct Voice : public juce::SynthesiserVoice
{
    explicit Voice (const BasicSynth& o) : owner (o) {}

    bool canPlaySound (juce::SynthesiserSound*) override { return true; }

    void startNote (int note, float vel, juce::SynthesiserSound*, int wheel) override
    {
        pitchWheelMoved (wheel);
        drum = owner.isGeneralMidi() && isPlayingChannel (10);
        if (drum)
        {
            // Batería: un golpe que se apaga solo
            recipe = drumRecipe (note, owner.getDrumKit());
            const double sr = getSampleRate();
            level = 0.55f * (0.25f + 0.75f * vel);
            drumTime = 0.0;
            dt = 1.0 / sr;
            phase = 0.0;
            hpState = hpPrev = 0.0f;
            metal[0] = metal[1] = metal[2] = 0.0;
            stage = Stage::Decay;
            state = owner.forNote();
            return;
        }
        state = owner.forNote();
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
        if (drum && allowTailOff)
            return; // los golpes de batería no se cortan al soltar
        if (allowTailOff)
            stage = Stage::Release;
        else
            finish();
    }

    void pitchWheelMoved (int value) override
    {
        // Pitch bend (glissandos): todas las ondas suben o bajan a la vez
        bend = std::pow (2.0, (value - 8192) / 8192.0 * owner.getBendRange() / 12.0);
    }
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

    float noiseSample() noexcept
    {
        seed = seed * 1664525u + 1013904223u;
        return (float) ((int) (seed >> 8) - (1 << 23)) / (float) (1 << 23);
    }

    void renderDrum (juce::AudioBuffer<float>& out, int start, int num)
    {
        const auto& r = recipe;
        const double twoPi = juce::MathConstants<double>::twoPi;
        for (int i = 0; i < num; ++i)
        {
            const double t = drumTime;
            const float toneEnv = r.tone > 0 ? (float) std::exp (-t / std::max (0.005f, r.toneDecay)) : 0.0f;
            const float noiseEnv = r.noise > 0 ? (float) std::exp (-t / std::max (0.005f, r.noiseDecay)) : 0.0f;
            if (toneEnv < 0.0008f && noiseEnv < 0.0008f && t > 0.01)
            {
                finish();
                return;
            }
            float s = 0.0f;
            if (r.tone > 0)
            {
                const double f = r.f1 + (r.f0 - r.f1) * std::exp (-t / std::max (0.001f, r.sweep));
                phase += f * dt;
                s += (float) std::sin (twoPi * phase) * toneEnv * r.tone;
            }
            if (r.noise > 0)
            {
                float n = noiseSample();
                if (r.metallic)
                {
                    // Parciales inarmónicos (como un plato)
                    const double freqs[3] = { 587.0, 845.0, 1253.0 };
                    float m = 0.0f;
                    for (int k = 0; k < 3; ++k)
                    {
                        metal[k] += freqs[k] * 2.7 * dt;
                        m += metal[k] - std::floor (metal[k]) < 0.5 ? 0.33f : -0.33f;
                    }
                    n = 0.6f * n + 0.4f * m;
                }
                // Filtro paso alto de un polo: platos agudos, caja más grave
                hpState = r.highpass * (hpState + n - hpPrev);
                hpPrev = n;
                s += hpState * noiseEnv * r.noise;
            }
            const float sample = s * level;
            for (int ch = 0; ch < out.getNumChannels(); ++ch)
                out.addSample (ch, start + i, sample);
            drumTime += dt;
        }
    }

    void renderNextBlock (juce::AudioBuffer<float>& out, int start, int num) override
    {
        if (stage == Stage::Idle)
            return;
        if (drum)
        {
            renderDrum (out, start, num);
            return;
        }
        if (state == nullptr)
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
                modPhase += modInc * bend;
                fmEnv *= fmMul;
            }
            float s = lookup (table, phase + offset);
            if (two)
            {
                s = 0.5f * (s + lookup (table, phase2 + offset));
                phase2 += inc2 * bend;
            }
            phase += inc * bend;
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
    double phase = 0, phase2 = 0, modPhase = 0, inc = 0, inc2 = 0, modInc = 0, bend = 1.0;
    double env = 0, attackStep = 0, decayMul = 1, releaseMul = 1, fmEnv = 1, fmMul = 1;
    float level = 0;
    // Batería
    bool drum = false;
    DrumRecipe recipe;
    double drumTime = 0, dt = 0, metal[3] {};
    float hpState = 0, hpPrev = 0;
    juce::uint32 seed = 22222;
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

bool BasicSynth::isGeneralMidi() const
{
    return current()->patch.generalMidi;
}

std::shared_ptr<const BasicSynth::Shared> BasicSynth::forNote() const
{
    const juce::SpinLock::ScopedLockType sl (patchLock);
    if (shared != nullptr && shared->patch.generalMidi && gmSounds.size() == 128)
        return gmSounds[(size_t) gmProgram.load()];
    return shared;
}

void BasicSynth::setPatch (const SynthPatch& p)
{
    if (p.generalMidi && gmSounds.empty())
    {
        // Los 128 instrumentos, preparados una vez (fuera del hilo de audio)
        std::vector<std::shared_ptr<const Shared>> list;
        for (int prog = 0; prog < 128; ++prog)
        {
            auto gm = std::make_shared<Shared>();
            gm->patch = SynthPatch::forGmProgram (prog);
            gm->table = gm->patch.buildTable (kTableSize);
            list.push_back (std::move (gm));
        }
        const juce::SpinLock::ScopedLockType sl (patchLock);
        gmSounds = std::move (list);
    }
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
    // Cambios de programa: en modo General MIDI cambian el instrumento (el canal 10 es la batería)
    for (const auto meta : midi)
    {
        const auto m = meta.getMessage();
        if (m.isController())
        {
            // RPN 0 = margen del pitch bend
            const int cc = m.getControllerNumber(), v = m.getControllerValue();
            if (cc == 101) rpnMsb = v;
            else if (cc == 100) rpnLsb = v;
            else if (cc == 6 && rpnMsb == 0 && rpnLsb == 0) bendRange.store (juce::jlimit (0, 48, v));
        }
        if (m.isProgramChange() && m.getChannel() != 10)
            gmProgram.store (m.getProgramChangeNumber());
        else if (m.isProgramChange())
            drumKit.store (validDrumKit (m.getProgramChangeNumber()));
    }
    synth.renderNextBlock (buffer, midi, 0, buffer.getNumSamples());
}

void BasicSynth::setGmProgram (int program)
{
    gmProgram.store (juce::jlimit (0, 127, program));
    drumKit.store (validDrumKit (program));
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
