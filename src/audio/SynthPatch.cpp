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
