// SynthPatch.cpp
#include "SynthPatch.h"
#include <cmath>
#include <functional>

namespace ss
{
namespace
{
struct Field { const char* key; float SynthPatch::* member; float lo, hi; };
const Field fields[] = {
    { "brillo", &SynthPatch::brightness, 0.0f, 1.0f },     { "hueco", &SynthPatch::hollow, 0.0f, 1.0f },
    { "desafinacion", &SynthPatch::detune, 0.0f, 25.0f },  { "fmRelacion", &SynthPatch::fmRatio, 0.5f, 8.0f },
    { "fmProfundidad", &SynthPatch::fmDepth, 0.0f, 10.0f }, { "fmCaida", &SynthPatch::fmDecay, 0.0f, 5.0f },
    { "ataque", &SynthPatch::attack, 0.001f, 3.0f },       { "caida", &SynthPatch::decay, 0.02f, 8.0f },
    { "sostenido", &SynthPatch::sustain, 0.0f, 1.0f },     { "relajacion", &SynthPatch::release, 0.01f, 5.0f },
    { "segunAltura", &SynthPatch::keyTrack, 0.0f, 1.0f },  { "volumen", &SynthPatch::volume, 0.0f, 1.0f },
    { "velocidad", &SynthPatch::velocity, 0.0f, 1.0f },
};
} // namespace

juce::var SynthPatch::toVar() const
{
    auto* o = new juce::DynamicObject();
    o->setProperty ("tipo", "sonido-midi-score-recording-session");
    o->setProperty ("version", 1);
    o->setProperty ("nombre", name);
    if (generalMidi)
        o->setProperty ("generalMidi", true);
    for (auto& f : fields)
        o->setProperty (f.key, std::round (this->*f.member * 1000.0f) / 1000.0f);
    return juce::var (o);
}

SynthPatch SynthPatch::fromVar (const juce::var& v)
{
    SynthPatch p;
    if (! v.isObject())
        return p;
    p.name = v.getProperty ("nombre", {}).toString();
    p.generalMidi = (bool) v.getProperty ("generalMidi", false);
    for (auto& f : fields)
        if (v.hasProperty (f.key))
            p.*f.member = juce::jlimit (f.lo, f.hi, (float) (double) v.getProperty (f.key, 0.0));
    return p;
}

bool SynthPatch::saveTo (const juce::File& f) const
{
    return f.replaceWithText (toJson());
}

bool SynthPatch::loadFrom (const juce::File& f, SynthPatch& out)
{
    const auto v = juce::JSON::parse (f.loadFileAsString());
    if (! v.isObject() || ! v.hasProperty ("ataque"))
        return false;
    out = fromVar (v);
    if (out.name.isEmpty())
        out.name = f.getFileNameWithoutExtension();
    return true;
}

std::vector<float> SynthPatch::buildTable (int size) const
{
    // Onda aditiva: armónico n con amplitud brillo^(n-1)/n; "hueco" apaga los pares
    std::vector<float> table ((size_t) size, 0.0f);
    float peak = 0.0f;
    for (int i = 0; i < size; ++i)
    {
        const double ph = juce::MathConstants<double>::twoPi * i / size;
        double s = 0.0;
        for (int n = 1; n <= 10; ++n)
        {
            double a = std::pow ((double) brightness, n - 1) / n;
            if (n % 2 == 0) a *= 1.0 - hollow;
            s += a * std::sin (ph * n);
        }
        table[(size_t) i] = (float) s;
        peak = std::max (peak, std::abs ((float) s));
    }
    if (peak > 0.0f)
        for (auto& x : table)
            x /= peak;
    return table;
}

SynthPatch SynthPatch::generalMidiPatch()
{
    SynthPatch p = forGmProgram (0);
    p.name = juce::String::fromUTF8 ("General MIDI (seg\xc3\xban la pista)");
    p.generalMidi = true;
    return p;
}

SynthPatch SynthPatch::forGmProgram (int program)
{
    // Por familias de 8 (piano, percusión afinada, órgano, guitarra, bajo, cuerdas, conjunto, metales,
    // lengüeta, flautas, sintetizadores, étnicos, percusión, efectos), con algún retoque concreto
    SynthPatch p;
    const int prog = juce::jlimit (0, 127, program), family = prog / 8, i = prog % 8;
    auto plucked = [&p] (float bright, float decay) { p.brightness = bright; p.attack = 0.002f; p.decay = decay; p.sustain = 0.0f; p.release = 0.15f; p.keyTrack = 0.6f; };
    auto sustained = [&p] (float bright, float attack) { p.brightness = bright; p.attack = attack; p.decay = 0.6f; p.sustain = 0.85f; p.release = 0.2f; p.keyTrack = 0.0f; };
    auto bell = [&p] (float ratio, float depth, float decay) { p.brightness = 0.0f; p.fmRatio = ratio; p.fmDepth = depth; p.fmDecay = decay; p.attack = 0.001f; p.decay = decay * 1.5f; p.sustain = 0.0f; p.release = 0.4f; p.keyTrack = 0.4f; };
    switch (family)
    {
        case 0: // pianos
            plucked (0.45f, 1.8f);
            if (i == 1) p.brightness = 0.6f;
            if (i == 3) p.detune = 9.0f;
            if (i == 4 || i == 5) { p.brightness = 0.1f; p.fmRatio = 1.0f; p.fmDepth = i == 4 ? 2.0f : 3.0f; p.fmDecay = 0.9f; }
            if (i == 6) { p.brightness = 0.85f; p.hollow = 0.2f; p.decay = 1.2f; }
            if (i == 7) { p.brightness = 0.8f; p.hollow = 0.5f; p.decay = 0.6f; }
            break;
        case 1: // percusión afinada
        {
            const float ratios[] = { 4.0f, 3.5f, 5.0f, 4.0f, 4.0f, 3.0f, 3.5f, 2.0f };
            const float depths[] = { 1.5f, 2.5f, 3.0f, 1.2f, 1.5f, 2.0f, 4.0f, 2.0f };
            const float decays[] = { 0.6f, 0.5f, 0.7f, 1.2f, 0.25f, 0.15f, 2.0f, 0.6f };
            bell (ratios[i], depths[i], decays[i]);
            if (i == 3) { p.sustain = 0.0f; p.detune = 3.0f; }
            break;
        }
        case 2: // órganos, acordeón, armónica
            sustained (0.6f, 0.01f);
            p.hollow = i < 4 ? 0.3f : 0.6f;
            p.release = 0.08f;
            p.velocity = 0.2f;
            if (i == 3) { p.brightness = 0.75f; p.detune = 4.0f; p.release = 0.6f; }
            if (i >= 5) { p.detune = 7.0f; p.attack = 0.04f; }
            break;
        case 3: // guitarras
            plucked (0.55f, 1.6f);
            if (i == 0) p.brightness = 0.4f;
            if (i == 2 || i == 3) { p.brightness = 0.45f; p.decay = 2.2f; }
            if (i == 4) p.decay = 0.35f;
            if (i == 5 || i == 6) { p.brightness = 0.92f; p.sustain = 0.6f; p.decay = 0.8f; p.detune = 6.0f; }
            if (i == 7) bell (2.0f, 1.0f, 0.8f);
            break;
        case 4: // bajos
            plucked (0.3f, 1.5f);
            p.sustain = 0.3f;
            p.keyTrack = 0.2f;
            if (i == 3) { p.brightness = 0.2f; p.sustain = 0.6f; }
            if (i == 4 || i == 5) { p.brightness = 0.6f; p.fmRatio = 1.0f; p.fmDepth = 1.5f; p.fmDecay = 0.15f; }
            if (i >= 6) { p.fmRatio = 0.5f; p.fmDepth = 3.0f; p.fmDecay = 0.3f; p.sustain = 0.5f; }
            break;
        case 5: // cuerdas solistas, pizzicato, arpa, timbales
            sustained (0.65f, 0.08f);
            p.detune = 5.0f;
            if (i == 4) p.detune = 12.0f;
            if (i == 5) plucked (0.4f, 0.35f);
            if (i == 6) plucked (0.35f, 1.6f);
            if (i == 7) { bell (1.0f, 1.2f, 0.6f); p.brightness = 0.2f; p.decay = 1.2f; }
            break;
        case 6: // conjuntos de cuerda, coros, golpe de orquesta
            sustained (0.7f, 0.3f);
            p.detune = 14.0f;
            p.release = 0.8f;
            p.volume = 0.55f;
            if (i == 1) p.attack = 0.6f;
            if (i == 4 || i == 5 || i == 6) { p.brightness = 0.25f; p.hollow = 0.4f; p.attack = 0.25f; }
            if (i == 7) { plucked (0.9f, 0.5f); p.detune = 15.0f; }
            break;
        case 7: // metales
            sustained (0.8f, 0.05f);
            p.fmRatio = 1.0f; p.fmDepth = 1.4f; p.fmDecay = 0.25f;
            if (i == 2) p.brightness = 0.6f;
            if (i == 3) { p.brightness = 0.5f; p.hollow = 0.4f; }
            if (i == 4) { p.brightness = 0.55f; p.attack = 0.08f; p.fmDepth = 0.8f; }
            if (i == 5) p.detune = 10.0f;
            if (i >= 6) { p.brightness = 0.9f; p.detune = 8.0f; p.fmDepth = 0.6f; }
            break;
        case 8: // saxos y lengüetas
            sustained (0.7f, 0.04f);
            p.hollow = 0.3f;
            if (i == 4) { p.brightness = 0.75f; p.hollow = 0.15f; }
            if (i == 5) { p.brightness = 0.6f; p.hollow = 0.2f; }
            if (i == 6) { p.brightness = 0.5f; p.hollow = 0.35f; }
            if (i == 7) { p.brightness = 0.55f; p.hollow = 1.0f; }
            break;
        case 9: // flautas
            sustained (0.12f, 0.07f);
            p.detune = 4.0f;
            if (i == 0) p.brightness = 0.18f;
            if (i == 3 || i == 4 || i == 5) { p.brightness = 0.08f; p.detune = 8.0f; }
            if (i == 7) { p.brightness = 0.05f; p.detune = 0.0f; }
            break;
        case 10: // solistas de sintetizador
            sustained (0.95f, 0.01f);
            if (i == 0) p.hollow = 1.0f;
            if (i == 2) { p.brightness = 0.2f; p.detune = 6.0f; }
            if (i == 3) { p.fmDepth = 2.0f; p.fmRatio = 2.0f; p.fmDecay = 0.1f; }
            if (i >= 4) p.detune = 10.0f;
            break;
        case 11: // colchones (pads)
            sustained (0.6f, 0.6f);
            p.detune = 12.0f;
            p.release = 1.5f;
            p.volume = 0.5f;
            if (i == 1) p.brightness = 0.35f;
            if (i == 3) { p.hollow = 0.4f; p.brightness = 0.3f; }
            break;
        case 12: // efectos de sintetizador
            sustained (0.5f, 0.2f);
            p.fmRatio = 3.5f; p.fmDepth = 3.0f; p.fmDecay = 2.0f; p.detune = 9.0f; p.release = 1.2f;
            break;
        case 13: // étnicos
            plucked (0.7f, 1.4f);
            if (i == 4) bell (5.0f, 1.5f, 0.6f);
            if (i == 5 || i == 6 || i == 7) { sustained (0.75f, 0.05f); p.hollow = 0.3f; }
            break;
        case 14: // percusión
            bell (2.5f, 3.0f, 0.4f);
            if (i == 3) bell (1.4f, 2.0f, 0.08f);
            if (i == 4 || i == 5 || i == 6) { bell (1.0f, 1.5f, 0.25f); p.keyTrack = 0.1f; }
            if (i == 7) { sustained (0.9f, 1.0f); p.fmRatio = 7.0f; p.fmDepth = 6.0f; p.fmDecay = 0.0f; }
            break;
        default: // efectos de sonido
            sustained (0.9f, 0.05f);
            p.fmRatio = 7.5f; p.fmDepth = 8.0f; p.fmDecay = 1.0f; p.volume = 0.45f;
            break;
    }
    p.name = juce::String (prog);
    return p;
}

const std::vector<SynthPatch>& SynthPatch::builtIns()
{
    static const std::vector<SynthPatch> list = []
    {
        std::vector<SynthPatch> v;
        auto add = [&v] (const char* name, std::function<void (SynthPatch&)> set)
        {
            SynthPatch p;
            p.name = juce::String::fromUTF8 (name);
            set (p);
            v.push_back (p);
        };
        add ("Piano el\xc3\xa9" "ctrico", [] (SynthPatch&) {});
        add ("Piano FM (tipo DX)", [] (SynthPatch& p) { p.brightness = 0.1f; p.fmRatio = 1.0f; p.fmDepth = 2.6f; p.fmDecay = 0.9f;
                                                        p.decay = 2.0f; p.release = 0.35f; });
        add ("Campana FM", [] (SynthPatch& p) { p.brightness = 0.0f; p.fmRatio = 3.5f; p.fmDepth = 5.0f; p.fmDecay = 2.5f;
                                               p.decay = 4.0f; p.release = 1.5f; p.keyTrack = 0.4f; p.volume = 0.55f; });
        add ("\xc3\x93rgano", [] (SynthPatch& p) { p.brightness = 0.6f; p.hollow = 0.3f; p.attack = 0.01f; p.sustain = 1.0f;
                                                   p.release = 0.08f; p.keyTrack = 0.0f; p.velocity = 0.0f; p.volume = 0.5f; });
        add ("Clarinete", [] (SynthPatch& p) { p.brightness = 0.55f; p.hollow = 1.0f; p.attack = 0.05f; p.decay = 0.4f; p.sustain = 0.8f;
                                              p.release = 0.12f; p.keyTrack = 0.0f; });
        add ("Flauta", [] (SynthPatch& p) { p.brightness = 0.12f; p.detune = 4.0f; p.attack = 0.07f; p.decay = 0.3f; p.sustain = 0.85f;
                                           p.release = 0.15f; p.keyTrack = 0.0f; });
        add ("Cuerdas (pad)", [] (SynthPatch& p) { p.brightness = 0.7f; p.detune = 14.0f; p.attack = 0.45f; p.decay = 1.0f; p.sustain = 0.8f;
                                                  p.release = 1.2f; p.keyTrack = 0.0f; p.volume = 0.5f; });
        add ("Clavec\xc3\xadn", [] (SynthPatch& p) { p.brightness = 0.85f; p.hollow = 0.2f; p.attack = 0.001f; p.decay = 1.4f;
                                                    p.release = 0.12f; p.keyTrack = 0.8f; p.volume = 0.55f; });
        add ("Marimba", [] (SynthPatch& p) { p.brightness = 0.05f; p.fmRatio = 4.0f; p.fmDepth = 1.5f; p.fmDecay = 0.08f;
                                            p.decay = 0.6f; p.release = 0.2f; p.keyTrack = 0.9f; });
        add ("Bajo FM", [] (SynthPatch& p) { p.brightness = 0.3f; p.fmRatio = 0.5f; p.fmDepth = 3.0f; p.fmDecay = 0.3f;
                                            p.decay = 1.5f; p.sustain = 0.4f; p.release = 0.1f; p.keyTrack = 0.2f; });
        return v;
    }();
    return list;
}
} // namespace ss
