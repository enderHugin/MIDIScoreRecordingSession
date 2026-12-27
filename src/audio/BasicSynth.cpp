// BasicSynth.cpp
#include "BasicSynth.h"
#include "../ui/SynthEditor.h"
#include "../model/GeneralMidi.h"
#include "GmMap.h"
#include "SoundFontStore.h"
#if defined (__GNUC__)
 #pragma GCC diagnostic push
 #pragma GCC diagnostic ignored "-Wall"
 #pragma GCC diagnostic ignored "-Wextra"
 #pragma GCC diagnostic ignored "-Wold-style-cast"
 #pragma GCC diagnostic ignored "-Wzero-as-null-pointer-constant"
#endif
#include "../../third_party/tsf/tsf.h"
#if defined (__GNUC__)
 #pragma GCC diagnostic pop
#endif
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

    void startNote (int note, float vel, juce::SynthesiserSound*, int wheel) override
    {
        pitchWheelMoved (wheel);
        drum = owner.isGeneralMidi() && isPlayingChannel (10);
        if (drum)
        {
            // Batería: un golpe que se apaga solo
            recipe = gmmap::drumRecipe (note, owner.getDrumKit(), owner.current()->patch.own.get());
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

        // Realismo
        noteFreq = freq;
        sr_ = sr;
        t = 0.0;
        vel_ = vel;
        vibPhase = 0.0;
        punchEnv = p.punch > 0.0f ? 1.0 : 0.0;
        punchMul = std::exp (std::log (0.001) / std::max (1.0, 0.12 * keyFactor * sr));
        noiseEnv = p.noise > 0.0f ? 1.0 : 0.0;
        noiseMul = p.noiseDecay > 0.0f ? std::exp (std::log (0.001) / std::max (1.0, p.noiseDecay * sr)) : 1.0;
        filterEnvLevel = 1.0;
        filterEnvMul = std::exp (std::log (0.01) / std::max (1.0, p.filterDecay * keyFactor * sr));
        lp1 = lp2 = bp1 = bp2 = 0.0f;
        nlp1 = nlp2 = 0.0f;
        noiseCoef = (float) (1.0 - std::exp (-juce::MathConstants<double>::twoPi * std::min (sr * 0.4, freq * 3.0 + 800.0) / sr));
        coefCountdown = 0;
        const float pan = juce::jlimit (-1.0f, 1.0f, (note - 64) / 36.0f * p.stereo);
        gainL = std::sqrt (0.5f * (1.0f - pan)) * 1.41421356f;
        gainR = std::sqrt (0.5f * (1.0f + pan)) * 1.41421356f;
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
        const bool vib = p.vibDepth > 0.01f, filt = p.cutoff > 0.01f, noisy = p.noise > 0.001f;
        const bool hasPunch = p.punch > 0.001f, scooping = p.scoop > 0.1f;
        const double invSr = 1.0 / sr_;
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
                    if (sustain <= 0.0 && env < 0.0005 && punchEnv < 0.0005) { finish(); return; }
                    break;
                case Stage::Release:
                    env *= releaseMul;
                    punchEnv *= releaseMul;
                    if (env < 0.0005 && punchEnv < 0.0005) { finish(); return; }
                    break;
                case Stage::Idle:
                    return;
            }

            // Afinación del momento: pitch bend, vibrato (entra poco a poco) y entrada desde abajo
            double pitch = bend;
            if (vib)
            {
                const double fadeIn = juce::jlimit (0.0, 1.0, (t - p.vibDelay) / 0.35);
                if (fadeIn > 0.0)
                    pitch *= std::pow (2.0, fadeIn * p.vibDepth / 1200.0 * std::sin (juce::MathConstants<double>::twoPi * vibPhase));
                vibPhase += p.vibRate * invSr;
            }
            if (scooping && t < 0.12)
                pitch *= std::pow (2.0, -p.scoop / 1200.0 * (1.0 - t / 0.12) * (1.0 - t / 0.12));

            double offset = 0.0;
            if (fm)
            {
                offset = std::sin (juce::MathConstants<double>::twoPi * modPhase) * p.fmDepth * fmEnv / juce::MathConstants<double>::twoPi;
                modPhase += modInc * pitch;
                fmEnv *= fmMul;
            }
            float s = lookup (table, phase + offset);
            float s2 = s;
            if (two)
            {
                s2 = lookup (table, phase2 + offset);
                phase2 += inc2 * pitch;
            }
            phase += inc * pitch;

            // Ruido (soplo, arco, púa, macillo), filtrado alrededor de la nota
            float n = 0.0f;
            if (noisy)
            {
                const float w = noiseSample();
                nlp1 += noiseCoef * (w - nlp1);
                nlp2 += noiseCoef * (nlp1 - nlp2);
                n = (nlp1 - nlp2) * 2.5f * p.noise * (float) noiseEnv;
                noiseEnv *= noiseMul;
            }

            float l = two ? 0.5f * (s + s2) : s;
            float r = l;
            if (two && p.stereo > 0.0f)
            {
                // La segunda onda, más hacia el otro lado: más ancho
                l = 0.5f * (s * (1.0f + 0.4f * p.stereo) + s2 * (1.0f - 0.4f * p.stereo));
                r = 0.5f * (s * (1.0f - 0.4f * p.stereo) + s2 * (1.0f + 0.4f * p.stereo));
            }
            l += n;
            r += n;

            // Filtro paso bajo que sigue a la nota: brillante al tocar fuerte o al empezar, más suave después
            if (filt)
            {
                if (--coefCountdown <= 0)
                {
                    coefCountdown = 16;
                    const double harmonics = p.cutoff * (1.0 + p.filterVel * (vel_ - 0.5) * 1.6)
                                           + p.filterEnv * filterEnvLevel;
                    const double fc = juce::jlimit (30.0, sr_ * 0.45, noteFreq * std::max (0.7, harmonics));
                    g = (float) std::tan (juce::MathConstants<double>::pi * fc * invSr);
                    k = 1.2f;  // algo de resonancia
                    a1 = 1.0f / (1.0f + g * (g + k));
                }
                l = svf (l, lp1, bp1);
                r = svf (r, lp2, bp2);
            }
            filterEnvLevel *= filterEnvMul;

            double e = env;
            if (hasPunch)
            {
                e += p.punch * punchEnv * (stage == Stage::Release ? 0.0 : 1.0);
                punchEnv *= punchMul;
            }
            const float amp = level * (float) e;
            if (out.getNumChannels() >= 2)
            {
                out.addSample (0, start + i, l * amp * gainL);
                out.addSample (1, start + i, r * amp * gainR);
            }
            else
            {
                out.addSample (0, start + i, 0.5f * (l + r) * amp);
            }
            t += invSr;
        }
        // Que las fases no crezcan sin fin
        phase -= std::floor (phase); phase2 -= std::floor (phase2); modPhase -= std::floor (modPhase);
        vibPhase -= std::floor (vibPhase);
    }

    /** Filtro de estado variable (TPT), paso bajo. */
    float svf (float x, float& ic1, float& ic2) noexcept
    {
        const float v3 = x - ic2;
        const float v1 = a1 * (ic1 + g * v3);
        const float v2 = ic2 + g * v1;
        ic1 = 2.0f * v1 - ic1;
        ic2 = 2.0f * v2 - ic2;
        return v2;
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
    // Realismo: vibrato, filtro, ruido, golpe, estéreo
    double noteFreq = 440, sr_ = 44100, t = 0, vibPhase = 0;
    double punchEnv = 0, punchMul = 1, noiseEnv = 0, noiseMul = 1, filterEnvLevel = 1, filterEnvMul = 1;
    float vel_ = 1.0f, gainL = 1.0f, gainR = 1.0f;
    float lp1 = 0, lp2 = 0, bp1 = 0, bp2 = 0, g = 0.5f, k = 1.2f, a1 = 0.5f;
    float nlp1 = 0, nlp2 = 0, noiseCoef = 0.5f;
    int coefCountdown = 0;
    // Batería
    bool drum = false;
    gmmap::DrumRecipe recipe;
    double drumTime = 0, dt = 0, metal[3] {};
    float hpState = 0, hpPrev = 0;
    juce::uint32 seed = 22222;
};
} // namespace

BasicSynth::BasicSynth()
    : AudioProcessor (BusesProperties().withOutput ("Salida", juce::AudioChannelSet::stereo(), true))
{
    // Por defecto, General MIDI: el instrumento del programa de la pista, con el set de serie (OPL)
    setPatch (SynthPatch::newTrackPatch());
    for (int i = 0; i < 24; ++i)
        synth.addVoice (new Voice (*this));
    synth.addSound (new AnySound());
}

BasicSynth::~BasicSynth()
{
    const juce::SpinLock::ScopedLockType sl (soundFontLock);
    gmmap::closeSoundFontInstance (soundFont);
    soundFont = nullptr;
}

bool BasicSynth::usesSoundFont() const
{
    const juce::SpinLock::ScopedLockType sl (soundFontLock);
    return soundFont != nullptr;
}

bool BasicSynth::waitsForSoundFont() const
{
    const auto patch = getPatch();
    return patch.generalMidi && patch.recorded && soundfonts::loading (soundfonts::refOf (patch));
}

bool BasicSynth::isRecorded() const
{
    const auto now = current();
    return now->patch.generalMidi && now->patch.recorded;
}

void BasicSynth::refreshGeneralMidi()
{
    // Los 128 sonidos del mapa, otra vez (si está en modo GM)
    if (! isGeneralMidi())
        return;
    {
        std::vector<std::shared_ptr<const Shared>> old;
        const juce::SpinLock::ScopedLockType sl (patchLock);
        gmSounds.swap (old);
    }
    setPatch (getPatch());
}

namespace
{
/** El sonido de un canal del SF2 (el 10, su batería; si no trae esa, la primera). El que no viene en el SF2 suena con el
    primero que haya: antes se quedaba el que estuviera puesto, uno distinto cada vez. */
void choosePreset (tsf* f, int channel, int program)
{
    if (tsf_channel_set_presetnumber (f, channel, program, channel == 9 ? 1 : 0) == 0)
        tsf_channel_set_presetindex (f, channel, 0);
}
}

void BasicSynth::refreshSoundFont()
{
    // Una copia nueva del SoundFont, si la pista lo lleva y ya está listo: el suyo o, si no tiene (o aquí no está, o aún
    // se está abriendo), el de Configuración
    const auto patch = getPatch();
    const bool recorded = patch.generalMidi && patch.recorded;
    const auto ref = recorded ? soundfonts::refOf (patch) : soundfonts::Ref();
    ownFontKey = ref.key();
    ownFont = soundfonts::loaded (ref);
    if (ownFont == nullptr) soundfonts::need (ref);
    auto* fresh = ownFont != nullptr ? ownFont->newInstance() : recorded ? gmmap::newSoundFontInstance() : nullptr;
    if (fresh != nullptr)
    {
        tsf_set_output (fresh, TSF_STEREO_INTERLEAVED, (int) currentRate, -4.0f);
        // Los 16 canales ya preparados aquí (así el hilo de audio no tiene que reservar memoria)
        for (int ch = 0; ch < 16; ++ch)
            choosePreset (fresh, ch, ch == 9 ? soundFontKit.load() : gmProgram.load());
    }
    tsf* old = nullptr;
    {
        const juce::SpinLock::ScopedLockType sl (soundFontLock);
        old = soundFont;
        soundFont = fresh;
    }
    programPending = true;
    gmmap::closeSoundFontInstance (old);
}

juce::File& BasicSynth::soundsFolder()
{
    static juce::File f;
    return f;
}

std::function<void (BasicSynth&, juce::Component*, const SynthPatch&)>& BasicSynth::onGmMapMenu()
{
    static std::function<void (BasicSynth&, juce::Component*, const SynthPatch&)> f;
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
    const auto before = current();
    if (p.generalMidi && (gmSounds.empty() || (before != nullptr && before->patch.own != p.own)))
    {
        // Los 128 instrumentos, preparados una vez (fuera del hilo de audio)
        std::vector<std::shared_ptr<const Shared>> list;
        for (int prog = 0; prog < 128; ++prog)
        {
            auto gm = std::make_shared<Shared>();
            if (p.own != nullptr && p.own->sounds.count (prog) > 0) gm->patch = p.own->sounds.at (prog);
            else                                                    gm->patch = gmmap::patchFor (prog);
            gm->table = gm->patch.buildTable (kTableSize);
            list.push_back (std::move (gm));
        }
        const juce::SpinLock::ScopedLockType sl (patchLock);
        gmSounds = std::move (list);
    }
    auto s = std::make_shared<Shared>();
    s->patch = p;
    s->table = p.buildTable (kTableSize);
    {
        const juce::SpinLock::ScopedLockType sl (patchLock);
        shared = std::move (s);
    }
    // El SoundFont, solo mientras la pista lo lleva
    if ((p.generalMidi && p.recorded) != usesSoundFont() || (p.generalMidi && p.recorded ? soundfonts::refOf (p).key() : juce::String()) != ownFontKey)
        refreshSoundFont();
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

void BasicSynth::auditionInstrument (bool drums)
{
    const bool kit = drums && isGeneralMidi();
    const int channel = kit ? 10 : 1;
    const std::array<int, 3> notes = kit ? std::array<int, 3> { 36, 38, 42 } : std::array<int, 3> { 48, 60, 72 };
    constexpr int step = 300, length = 600; // ms
    const int run = ++auditionRun;
    std::weak_ptr<bool> weak = alive;
    auto send = [this] (const juce::MidiMessage& m)
    {
        const juce::SpinLock::ScopedLockType sl (auditionLock);
        audition.addEvent (m, 0);
    };
    for (int n : { 36, 38, 42 }) send (juce::MidiMessage::noteOff (10, n)); // lo que quedara de la anterior
    for (int n : { 48, 60, 72 }) send (juce::MidiMessage::noteOff (1, n));
    send (juce::MidiMessage::noteOn (channel, notes[0], (juce::uint8) 100));
    for (int i = 0; i < 3; ++i)
    {
        const int pitch = notes[(size_t) i];
        if (i > 0)
            juce::Timer::callAfterDelay (i * step, [this, weak, run, send, channel, pitch]
            {
                if (! weak.expired() && run == auditionRun)
                    send (juce::MidiMessage::noteOn (channel, pitch, (juce::uint8) 100));
            });
        juce::Timer::callAfterDelay (i * step + length, [this, weak, run, send, channel, pitch]
        {
            if (! weak.expired() && run == auditionRun)
                send (juce::MidiMessage::noteOff (channel, pitch));
        });
    }
}

void BasicSynth::prepareToPlay (double sampleRate, int samplesPerBlockHint)
{
    synth.setCurrentPlaybackSampleRate (sampleRate);
    currentRate = sampleRate;
    interleaved.resize ((size_t) juce::jmax (8192, samplesPerBlockHint * 2 + 64));
    const juce::SpinLock::ScopedLockType sl (soundFontLock);
    if (soundFont != nullptr)
        tsf_set_output (soundFont, TSF_STEREO_INTERLEAVED, (int) sampleRate, -4.0f);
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
        {
            drumKit.store (validDrumKit (m.getProgramChangeNumber()));
            soundFontKit.store (m.getProgramChangeNumber());
        }
    }
    if (isGeneralMidi())
    {
        const juce::SpinLock::ScopedLockType sl (soundFontLock);
        if (soundFont != nullptr)
        {
            renderSoundFont (soundFont, buffer, midi);
            return;
        }
    }
    synth.renderNextBlock (buffer, midi, 0, buffer.getNumSamples());
}

void BasicSynth::renderSoundFont (tsf* f, juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    if (programPending.exchange (false))
    {
        // El instrumento de la pista en todos los canales; en el 10, su juego de batería
        for (int ch = 0; ch < 16; ++ch)
            choosePreset (f, ch, ch == 9 ? soundFontKit.load() : gmProgram.load());
    }
    const int total = buffer.getNumSamples();
    auto renderUpTo = [&, done = 0] (int upTo) mutable
    {
        while (done < upTo)
        {
            const int n = juce::jmin (upTo - done, (int) interleaved.size() / 2);
            if (n <= 0) return;
            tsf_render_float (f, interleaved.data(), n, 0);
            for (int i = 0; i < n; ++i)
                for (int ch = 0; ch < juce::jmin (2, buffer.getNumChannels()); ++ch)
                    buffer.setSample (ch, done + i, interleaved[(size_t) (i * 2 + ch)]);
            if (buffer.getNumChannels() == 1)
                for (int i = 0; i < n; ++i)
                    buffer.setSample (0, done + i, 0.5f * (interleaved[(size_t) i * 2] + interleaved[(size_t) i * 2 + 1]));
            done += n;
        }
    };
    for (const auto meta : midi)
    {
        renderUpTo (juce::jlimit (0, total, meta.samplePosition));
        const auto m = meta.getMessage();
        const int ch = juce::jlimit (1, 16, m.getChannel()) - 1;
        if (m.isNoteOn())
            tsf_channel_note_on (f, ch, m.getNoteNumber(), m.getFloatVelocity());
        else if (m.isNoteOff())
            tsf_channel_note_off (f, ch, m.getNoteNumber());
        else if (m.isAllNotesOff() || m.isAllSoundOff())
            tsf_channel_sounds_off_all (f, ch);
        else if (m.isProgramChange())
            choosePreset (f, ch, m.getProgramChangeNumber());
        else if (m.isPitchWheel())
            tsf_channel_set_pitchwheel (f, ch, m.getPitchWheelValue());
        else if (m.isController())
            tsf_channel_midi_control (f, ch, m.getControllerNumber(), m.getControllerValue());
    }
    renderUpTo (total);
}

void BasicSynth::setGmProgram (int program)
{
    gmProgram.store (juce::jlimit (0, 127, program));
    drumKit.store (validDrumKit (program));
    soundFontKit.store (juce::jlimit (0, 127, program));
    programPending = true;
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
