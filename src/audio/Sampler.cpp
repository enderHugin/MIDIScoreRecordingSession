// Sampler.cpp
#include "Sampler.h"
#include "../ui/SampleEditor.h"

namespace ss
{
Sampler::Sampler()
    : juce::AudioProcessor (BusesProperties().withOutput ("Out", juce::AudioChannelSet::stereo(), true))
{
    instrument = std::make_shared<SampleInstrument>();
}

Sampler::~Sampler() = default;

juce::PluginDescription Sampler::description()
{
    juce::PluginDescription d;
    d.name = "Muestras";
    d.descriptiveName = "Instrumento de muestras (sonidos grabados)";
    d.pluginFormatName = "Interno";
    d.fileOrIdentifier = "ss:muestras";
    d.manufacturerName = "MIDI Score Recording Session";
    d.category = "Instrument";
    d.isInstrument = true;
    d.numInputChannels = 0;
    d.numOutputChannels = 2;
    d.uniqueId = d.deprecatedUid = 0x4d534d50; // "MSMP"
    return d;
}

bool Sampler::isSamplerDescription (const juce::PluginDescription& d)
{
    return d.pluginFormatName == "Interno" && d.fileOrIdentifier == "ss:muestras";
}

std::function<void()>& Sampler::onAudioSettings()
{
    static std::function<void()> f;
    return f;
}

std::function<void (Sampler&)>& Sampler::onEdited()
{
    static std::function<void (Sampler&)> f;
    return f;
}

std::function<void (const juce::File&)>& Sampler::onFileOpened()
{
    static std::function<void (const juce::File&)> f;
    return f;
}

const juce::String Sampler::getName() const
{
    auto inst = getInstrument();
    return inst->name.isNotEmpty() ? inst->name : juce::String ("Muestras");
}

void Sampler::prepareToPlay (double sampleRate, int)
{
    rate = sampleRate > 0 ? sampleRate : 44100.0;
    for (auto& v : voices)
        v.active = false;
}

std::shared_ptr<const SampleInstrument> Sampler::getInstrument() const
{
    const juce::SpinLock::ScopedLockType sl (lock);
    return instrument;
}

void Sampler::setInstrument (SampleInstrument inst)
{
    auto p = std::make_shared<const SampleInstrument> (std::move (inst));
    const juce::SpinLock::ScopedLockType sl (lock);
    instrument = std::move (p);
}

void Sampler::shareInstrument (std::shared_ptr<const SampleInstrument> inst)
{
    if (inst == nullptr) return;
    const juce::SpinLock::ScopedLockType sl (lock);
    instrument = std::move (inst);
}

void Sampler::getStateInformation (juce::MemoryBlock& out)
{
    out = getInstrument()->toMemory();
}

void Sampler::setStateInformation (const void* data, int size)
{
    SampleInstrument inst;
    if (SampleInstrument::fromMemory (data, (size_t) juce::jmax (0, size), inst))
        setInstrument (std::move (inst));
}

void Sampler::auditionNote (int pitch, double seconds)
{
    const juce::SpinLock::ScopedLockType sl (auditionLock);
    audition.addEvent (juce::MidiMessage::noteOn (1, juce::jlimit (0, 127, pitch), (juce::uint8) 100), 0);
    if (seconds > 0)
        pendingOffs.push_back ({ pitch, (int) (seconds * rate) });
}

void Sampler::auditionSample (int sampleIndex, int pitch, double seconds)
{
    forcedSample = sampleIndex;
    auditionNote (pitch, seconds);
}

void Sampler::auditionOff (int pitch)
{
    const juce::SpinLock::ScopedLockType sl (auditionLock);
    audition.addEvent (juce::MidiMessage::noteOff (1, juce::jlimit (0, 127, pitch)), 0);
}

std::vector<std::pair<int, double>> Sampler::playingPositions() const
{
    const juce::SpinLock::ScopedLockType sl (positionsLock);
    return positions;
}

//==============================================================================
void Sampler::startNote (int note, float velocity)
{
    std::shared_ptr<const SampleInstrument> inst;
    {
        const juce::SpinLock::ScopedLockType sl (lock);
        inst = instrument;
    }
    const int key = juce::jlimit (0, 127, note);
    const int forced = forcedSample.exchange (-1);
    const int si = forced >= 0 ? forced : inst->keyMap[(size_t) key];
    if (si < 0 || si >= (int) inst->samples.size() || inst->samples[(size_t) si].length() < 2)
        return;
    // Una voz libre, o la más antigua
    Voice* v = nullptr;
    for (auto& candidate : voices)
        if (! candidate.active) { v = &candidate; break; }
    if (v == nullptr)
    {
        v = &voices[0];
        for (auto& candidate : voices)
            if (candidate.age < v->age) v = &candidate;
    }
    const auto& s = inst->samples[(size_t) si];
    *v = Voice();
    v->active = true;
    v->note = note;
    v->key = forced >= 0 ? key : inst->keyNote[(size_t) key];
    v->sampleIndex = si;
    v->inst = inst;
    v->velocity = velocity;
    v->age = ++ageCounter;
    v->pos = s.start;
    v->inSustainLoop = s.sustainLoop != SampleInstrument::Loop::Off;
    const float pan = juce::jlimit (-1.0f, 1.0f, s.pan);
    v->panL = std::sqrt (0.5f * (1.0f - pan)) * 1.41421356f;
    v->panR = std::sqrt (0.5f * (1.0f + pan)) * 1.41421356f;
}

void Sampler::stopNote (int note)
{
    for (auto& v : voices)
        if (v.active && v.held && v.note == note)
        {
            v.held = false;
            v.pedalHeld = pedal;
            if (! pedal)
                v.releaseFrom = v.adsr, v.stage = 3;
        }
}

float Sampler::envelopeAt (const SampleInstrument& inst, Voice& v, float dt)
{
    float level = 1.0f;
    const bool released = ! v.held && ! v.pedalHeld;
    if (inst.envelope.active())
    {
        const auto& pts = inst.envelope.points;
        const int n = (int) pts.size();
        auto valid = [n] (int i) { return i >= 0 && i < n; };
        float t = v.envTime + dt;
        if (! released && valid (inst.envelope.sustain) && t > pts[(size_t) inst.envelope.sustain].first)
            t = pts[(size_t) inst.envelope.sustain].first;
        else if (valid (inst.envelope.loopStart) && valid (inst.envelope.loopEnd) && inst.envelope.loopEnd > inst.envelope.loopStart
                 && t > pts[(size_t) inst.envelope.loopEnd].first)
            t = pts[(size_t) inst.envelope.loopStart].first;
        v.envTime = t;
        level = pts.back().second;
        for (int i = 0; i + 1 < n; ++i)
            if (t <= pts[(size_t) i + 1].first)
            {
                const float span = pts[(size_t) i + 1].first - pts[(size_t) i].first;
                const float k = span > 0.0f ? (t - pts[(size_t) i].first) / span : 1.0f;
                level = pts[(size_t) i].second + k * (pts[(size_t) i + 1].second - pts[(size_t) i].second);
                break;
            }
        if (released)
        {
            // Fundido al soltar (el de los trackers); sin él, la ADSR de soltar
            if (inst.fadeOut > 0.0f)
                v.fade = juce::jmax (0.0f, v.fade - inst.fadeOut * dt);
            else
                v.fade = juce::jmax (0.0f, v.fade - dt / juce::jmax (0.005f, inst.release));
            if (v.fade <= 0.0f)
                v.active = false;
        }
        return level * v.fade;
    }
    // ADSR
    switch (v.stage)
    {
        case 0:
            v.adsr += inst.attack > 0.0005f ? dt / inst.attack : 1.0f;
            if (v.adsr >= 1.0f) { v.adsr = 1.0f; v.stage = inst.decay > 0.0f ? 1 : 2; }
            break;
        case 1:
            v.adsr -= dt / inst.decay * (1.0f - inst.sustain);
            if (v.adsr <= inst.sustain) { v.adsr = inst.sustain; v.stage = 2; }
            break;
        case 2:
            if (inst.decay > 0.0f) v.adsr = inst.sustain;
            break;
        default:
            v.adsr -= dt / juce::jmax (0.005f, inst.release) * juce::jmax (0.001f, v.releaseFrom);
            if (v.adsr <= 0.0f) { v.adsr = 0.0f; v.active = false; }
            break;
    }
    if (released && v.stage != 3)
    {
        v.releaseFrom = v.adsr;
        v.stage = 3;
    }
    return v.adsr;
}

void Sampler::render (Voice& v, float* l, float* r, int n)
{
    const auto& inst = *v.inst;
    const auto& s = inst.samples[(size_t) v.sampleIndex];
    const int len = s.length();
    const int stop = s.playEnd();
    const float* c0 = s.data.getReadPointer (0);
    const float* c1 = s.data.getNumChannels() > 1 ? s.data.getReadPointer (1) : c0;
    const double semis = (v.key - s.rootNote) + s.tuneCents / 100.0 + bend;
    const double step = s.rate / rate * std::pow (2.0, semis / 12.0);
    // La fuerza, con la curva del estándar SoundFont (como los SF2): de ppp a fff, unos 30 dB
    const float gain = inst.gain * s.volume * v.velocity * v.velocity;
    // La envolvente cambia poco dentro de un bloque: se calcula en trozos de 32
    for (int done = 0; done < n && v.active; )
    {
        const int chunk = juce::jmin (32, n - done);
        const float env0 = envelopeAt (inst, v, (float) chunk / (float) rate) * gain;
        for (int i = 0; i < chunk; ++i)
        {
            // Qué bucle cuenta ahora: el de sostenido mientras se mantiene la tecla, si no el normal
            if (v.inSustainLoop && (! v.held && ! v.pedalHeld))
                v.inSustainLoop = false;
            // Un bucle cuenta hasta donde suena la muestra (Fin): si empieza después, no cuenta; y si
            // el de sostenido no vale, mientras se mantiene la tecla cuenta el normal
            auto usable = [stop] (SampleInstrument::Loop m, int a, int b) { return m != SampleInstrument::Loop::Off && juce::jmin (b, stop) - a >= 2; };
            const bool sus = v.inSustainLoop && usable (s.sustainLoop, s.sustainStart, s.sustainEnd);
            const auto mode = sus ? s.sustainLoop : s.loop;
            const int ls = sus ? s.sustainStart : s.loopStart;
            const int le = juce::jmin (sus ? s.sustainEnd : s.loopEnd, stop);
            if (mode != SampleInstrument::Loop::Off && le - ls >= 2)
            {
                const double span = le - ls;
                if (v.dir > 0 && v.pos >= le)
                {
                    if (mode == SampleInstrument::Loop::Forward)
                        v.pos = ls + std::fmod (v.pos - le, span);
                    else
                    {
                        // Ida y vuelta, o hacia atrás: al llegar al final del bucle se da la vuelta
                        v.pos = le - std::fmod (v.pos - le, span) - 1.0;
                        v.dir = -1;
                    }
                }
                else if (v.dir < 0 && v.pos < ls)
                {
                    if (mode == SampleInstrument::Loop::Backward) // otra vez desde el final del bucle
                        v.pos = le - 1.0 - std::fmod (ls - v.pos, span);
                    else // ida y vuelta (o un bucle normal al que se llega yendo hacia atrás)
                    {
                        v.pos = ls + std::fmod (ls - v.pos, span);
                        v.dir = 1;
                    }
                }
            }
            else if (v.dir < 0)
                v.dir = 1; // sin bucle (se ha soltado el de sostenido): sigue hacia delante
            if (v.pos >= stop || v.pos < 0.0)
            {
                v.active = false;
                break;
            }
            // Interpolación de Hermite (4 puntos)
            const int i1 = (int) v.pos;
            const float f = (float) (v.pos - i1);
            auto at = [len] (const float* d, int i) { return d[juce::jlimit (0, len - 1, i)]; };
            auto herm = [&] (const float* d)
            {
                const float xm = at (d, i1 - 1), x0 = at (d, i1), x1 = at (d, i1 + 1), x2 = at (d, i1 + 2);
                const float c = (x1 - xm) * 0.5f, vv = x0 - x1, w = c + vv, a = w + vv + (x2 - x0) * 0.5f, bn = w + a;
                return ((((a * f) - bn) * f + c) * f + x0);
            };
            l[done + i] += herm (c0) * env0 * v.panL;
            r[done + i] += herm (c1) * env0 * v.panR;
            v.pos += step * v.dir;
        }
        done += chunk;
    }
    if (! v.active)
        v.inst.reset();
}

void Sampler::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    buffer.clear();
    const int n = buffer.getNumSamples();
    {
        const juce::SpinLock::ScopedLockType sl (auditionLock);
        if (! audition.isEmpty())
        {
            midi.addEvents (audition, 0, -1, 0);
            audition.clear();
        }
        for (auto it = pendingOffs.begin(); it != pendingOffs.end();)
        {
            it->second -= n;
            if (it->second <= 0)
            {
                midi.addEvent (juce::MidiMessage::noteOff (1, it->first), 0);
                it = pendingOffs.erase (it);
            }
            else
                ++it;
        }
    }
    float* l = buffer.getWritePointer (0);
    float* r = buffer.getNumChannels() > 1 ? buffer.getWritePointer (1) : nullptr;
    std::vector<float> right;
    if (r == nullptr)
    {
        right.assign ((size_t) n, 0.0f);
        r = right.data();
    }
    int pos = 0;
    auto renderTo = [&] (int end)
    {
        if (end <= pos) return;
        for (auto& v : voices)
            if (v.active)
                render (v, l + pos, r + pos, end - pos);
        pos = end;
    };
    for (const auto meta : midi)
    {
        renderTo (juce::jlimit (0, n, meta.samplePosition));
        const auto m = meta.getMessage();
        if (m.isNoteOn())
            startNote (m.getNoteNumber(), m.getFloatVelocity());
        else if (m.isNoteOff())
            stopNote (m.getNoteNumber());
        else if (m.isPitchWheel())
            bend = (float) (m.getPitchWheelValue() - 8192) / 8192.0f * (float) bendRange;
        else if (m.isController())
        {
            const int cc = m.getControllerNumber(), val = m.getControllerValue();
            if (cc == 64)
            {
                pedal = val >= 64;
                if (! pedal)
                    for (auto& v : voices)
                        if (v.active && v.pedalHeld)
                        {
                            v.pedalHeld = false;
                            v.releaseFrom = v.adsr;
                            v.stage = 3;
                        }
            }
            else if (cc == 101) rpnMsb = val;
            else if (cc == 100) rpnLsb = val;
            else if (cc == 6 && rpnMsb == 0 && rpnLsb == 0) bendRange = juce::jlimit (0, 48, val);
            else if (cc == 120 || cc == 123)
                for (auto& v : voices)
                {
                    if (cc == 120) { v.active = false; v.inst.reset(); }
                    else if (v.active) { v.held = false; v.pedalHeld = false; v.releaseFrom = v.adsr; v.stage = 3; }
                }
        }
    }
    renderTo (n);
    // Para el editor: por dónde va cada voz
    if (positionsLock.tryEnter())
    {
        positions.clear();
        for (auto& v : voices)
            if (v.active)
                positions.push_back ({ v.sampleIndex, v.pos });
        positionsLock.exit();
    }
}

juce::AudioProcessorEditor* Sampler::createEditor()
{
    return new SampleEditor (*this);
}
} // namespace ss
