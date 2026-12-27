// SynthPatch.cpp
#include "SynthPatch.h"
#include "GmMap.h"
#include <cmath>
#include <functional>
#include <map>
#include <mutex>
#include <tuple>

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
    { "vibrato", &SynthPatch::vibDepth, 0.0f, 60.0f },     { "vibratoVelocidad", &SynthPatch::vibRate, 2.0f, 9.0f },
    { "vibratoRetardo", &SynthPatch::vibDelay, 0.0f, 2.0f }, { "filtro", &SynthPatch::cutoff, 0.0f, 40.0f },
    { "filtroEnvolvente", &SynthPatch::filterEnv, 0.0f, 40.0f }, { "filtroCaida", &SynthPatch::filterDecay, 0.01f, 4.0f },
    { "filtroVelocidad", &SynthPatch::filterVel, 0.0f, 1.0f }, { "ruido", &SynthPatch::noise, 0.0f, 1.0f },
    { "ruidoCaida", &SynthPatch::noiseDecay, 0.0f, 2.0f }, { "golpe", &SynthPatch::punch, 0.0f, 1.0f },
    { "entrada", &SynthPatch::scoop, 0.0f, 100.0f },       { "estereo", &SynthPatch::stereo, 0.0f, 1.0f },
};
} // namespace

std::atomic<bool> SynthPatch::newTracksRecorded { false };
std::atomic<bool> SynthPatch::oldWorksRecorded { true };

juce::var SynthPatch::toVar() const
{
    auto* o = new juce::DynamicObject();
    o->setProperty ("tipo", "sonido-midi-score-recording-session");
    o->setProperty ("version", 1);
    o->setProperty ("nombre", name);
    if (generalMidi)
    {
        o->setProperty ("generalMidi", true);
        o->setProperty ("set", recorded ? "sf2" : "opl");
        if (soundFont.isNotEmpty())
        {
            o->setProperty ("sf2", soundFont);
            o->setProperty ("sf2Nombre", soundFontName);
            if (soundFontPart.isNotEmpty()) o->setProperty ("sf2Parte", soundFontPart);
        }
        if (own != nullptr && ! own->sounds.empty())
        {
            auto* sounds = new juce::DynamicObject();
            for (auto& [program, p] : own->sounds) sounds->setProperty (juce::String (program), p.toVar());
            o->setProperty ("sonidosOpl", juce::var (sounds));
        }
        if (own != nullptr && ! own->drums.empty())
        {
            auto* drums = new juce::DynamicObject();
            for (auto& [note, r] : own->drums) drums->setProperty (juce::String (note), gmmap::drumToVar (r));
            o->setProperty ("bateriaOpl", juce::var (drums));
        }
    }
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
    if (p.generalMidi)
    {
        p.recorded = v.hasProperty ("set") ? v.getProperty ("set", {}).toString() == "sf2" : oldWorksRecorded.load();
        p.soundFont = v.getProperty ("sf2", {}).toString();
        p.soundFontName = v.getProperty ("sf2Nombre", {}).toString();
        p.soundFontPart = v.getProperty ("sf2Parte", {}).toString();
        auto map = std::make_shared<gmmap::OwnMap>();
        if (auto* o = v.getProperty ("sonidosOpl", {}).getDynamicObject())
            for (auto& item : o->getProperties())
                if (const int program = item.name.toString().getIntValue(); program >= 0 && program < 128 && item.value.isObject())
                {
                    auto one = fromVar (item.value);
                    one.generalMidi = false;
                    map->sounds[program] = std::move (one);
                }
        if (auto* o = v.getProperty ("bateriaOpl", {}).getDynamicObject())
            for (auto& item : o->getProperties())
                if (const int note = item.name.toString().getIntValue(); note >= 0 && note < 128 && item.value.isObject())
                    map->drums[note] = gmmap::drumFromVar (item.value, note);
        if (! map->empty()) p.own = std::move (map);
    }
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
    // La misma onda, una sola vez: cada pista prepara los 128 instrumentos General MIDI, y calcularlos otra vez
    // por pista dejaba el programa parado al abrir una obra (sobre todo en un iPad)
    static std::mutex cacheLock;
    static std::map<std::tuple<float, float, int>, std::vector<float>> cache;
    const auto key = std::make_tuple (brightness, hollow, size);
    {
        const std::lock_guard<std::mutex> l (cacheLock);
        if (const auto it = cache.find (key); it != cache.end())
            return it->second;
    }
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
    const std::lock_guard<std::mutex> l (cacheLock);
    if (cache.size() > 400) // (editando un sonido salen muchas)
        cache.clear();
    cache[key] = table;
    return table;
}

SynthPatch SynthPatch::generalMidiPatch (bool withRecorded)
{
    SynthPatch p = forGmProgram (0);
    p.name = juce::String::fromUTF8 ("General MIDI (seg\xc3\xban la pista)");
    p.generalMidi = true;
    p.recorded = withRecorded;
    return p;
}

SynthPatch SynthPatch::forGmProgram (int program)
{
    // Por familias de 8 (piano, percusión afinada, órgano, guitarra, bajo, cuerdas, conjunto, metales,
    // lengüeta, flautas, sintetizadores, étnicos, percusión, efectos), con retoques concretos.
    // Lo que hace que suenen a instrumento y no a "sintetizador": el filtro que se cierra tras el
    // ataque (cuerdas pulsadas, piano), tocar fuerte = más brillante, el ruido del ataque (macillo,
    // púa, arco, soplo), el vibrato que entra tarde (cuerdas, vientos, voz), la entrada desde abajo
    // de los metales y el estéreo.
    SynthPatch p;
    const int prog = juce::jlimit (0, 127, program), family = prog / 8, i = prog % 8;
    auto plucked = [&p] (float bright, float decay)
    {
        p.brightness = bright; p.attack = 0.002f; p.decay = decay; p.sustain = 0.0f; p.release = 0.15f; p.keyTrack = 0.6f;
        p.cutoff = 4.0f; p.filterEnv = 14.0f; p.filterDecay = 0.35f; p.filterVel = 0.7f;
        p.noise = 0.25f; p.noiseDecay = 0.02f; p.punch = 0.3f; p.stereo = 0.4f;
    };
    auto bowed = [&p] (float bright, float attack)
    {
        p.brightness = bright; p.attack = attack; p.decay = 0.8f; p.sustain = 0.85f; p.release = 0.25f; p.keyTrack = 0.0f;
        p.cutoff = 7.0f; p.filterEnv = 3.0f; p.filterDecay = 0.4f; p.filterVel = 0.6f;
        p.vibDepth = 14.0f; p.vibRate = 5.6f; p.vibDelay = 0.35f;
        p.noise = 0.12f; p.noiseDecay = 0.0f; p.stereo = 0.3f;
    };
    auto blown = [&p] (float bright, float attack)
    {
        p.brightness = bright; p.attack = attack; p.decay = 0.6f; p.sustain = 0.85f; p.release = 0.12f; p.keyTrack = 0.0f;
        p.cutoff = 6.0f; p.filterEnv = 4.0f; p.filterDecay = 0.15f; p.filterVel = 0.8f;
        p.vibDepth = 10.0f; p.vibRate = 5.2f; p.vibDelay = 0.4f;
        p.noise = 0.18f; p.noiseDecay = 0.08f; p.stereo = 0.2f;
    };
    auto bell = [&p] (float ratio, float depth, float decay)
    {
        p.brightness = 0.0f; p.fmRatio = ratio; p.fmDepth = depth; p.fmDecay = decay; p.attack = 0.001f;
        p.decay = decay * 1.5f; p.sustain = 0.0f; p.release = 0.4f; p.keyTrack = 0.4f;
        p.noise = 0.15f; p.noiseDecay = 0.01f; p.stereo = 0.5f; p.filterVel = 0.0f;
    };
    switch (family)
    {
        case 0: // pianos
            plucked (0.5f, 2.6f);
            p.keyTrack = 0.8f; p.detune = 2.5f; p.cutoff = 3.5f; p.filterEnv = 18.0f; p.filterDecay = 0.6f; p.filterVel = 1.0f;
            p.noise = 0.2f; p.noiseDecay = 0.015f; p.punch = 0.55f; p.stereo = 0.7f; p.release = 0.3f;
            if (i == 1) { p.brightness = 0.65f; p.cutoff = 6.0f; }
            if (i == 2) { p.brightness = 0.6f; p.cutoff = 5.0f; p.detune = 5.0f; }
            if (i == 3) { p.detune = 11.0f; p.brightness = 0.6f; p.cutoff = 6.0f; }
            if (i == 4 || i == 5)
            {
                // Pianos eléctricos (Rhodes y tipo DX): campana suave con FM y trémolo
                p.brightness = 0.1f; p.fmRatio = 1.0f; p.fmDepth = i == 4 ? 1.8f : 3.0f; p.fmDecay = 0.7f;
                p.cutoff = 0.0f; p.filterEnv = 0.0f; p.noise = 0.05f; p.punch = 0.2f; p.decay = 3.5f; p.sustain = 0.0f;
                p.vibDepth = 4.0f; p.vibRate = 4.5f; p.vibDelay = 0.0f; p.detune = 3.0f;
            }
            if (i == 6) { p.brightness = 0.9f; p.hollow = 0.2f; p.decay = 1.3f; p.cutoff = 12.0f; p.filterEnv = 10.0f; p.punch = 0.2f; p.noise = 0.35f; }
            if (i == 7) { p.brightness = 0.85f; p.hollow = 0.5f; p.decay = 0.7f; p.cutoff = 8.0f; p.punch = 0.4f; }
            break;
        case 1: // percusión afinada
        {
            const float ratios[] = { 4.0f, 3.5f, 5.0f, 4.0f, 4.0f, 3.0f, 3.5f, 2.0f };
            const float depths[] = { 1.5f, 2.5f, 3.0f, 1.2f, 1.5f, 2.0f, 4.0f, 2.0f };
            const float decays[] = { 0.6f, 0.5f, 0.7f, 1.2f, 0.25f, 0.15f, 2.0f, 0.6f };
            bell (ratios[i], depths[i], decays[i]);
            if (i == 3) { p.detune = 3.0f; p.vibDepth = 6.0f; p.vibRate = 6.0f; p.vibDelay = 0.0f; }   // vibráfono
            if (i == 4 || i == 5) { p.noise = 0.3f; p.noiseDecay = 0.008f; }                         // marimba, xilófono: golpe
            break;
        }
        case 2: // órganos, acordeón, armónica
            p.brightness = 0.6f; p.attack = 0.008f; p.decay = 0.6f; p.sustain = 1.0f; p.release = 0.08f; p.keyTrack = 0.0f;
            p.hollow = i < 4 ? 0.3f : 0.6f;
            p.velocity = 0.15f;
            p.noise = 0.12f; p.noiseDecay = 0.012f;     // el "clic" de la tecla
            p.detune = 1.5f; p.stereo = 0.4f;
            if (i == 0 || i == 1 || i == 2) { p.vibDepth = 6.0f; p.vibRate = 6.7f; p.vibDelay = 0.0f; }   // Leslie
            if (i == 3) { p.brightness = 0.75f; p.detune = 4.0f; p.release = 0.6f; p.noise = 0.05f; }
            if (i >= 5) { p.detune = 9.0f; p.attack = 0.04f; p.noise = 0.2f; p.noiseDecay = 0.0f; p.cutoff = 10.0f; }
            if (i == 6) { p.hollow = 0.8f; p.vibDepth = 12.0f; p.vibDelay = 0.3f; }                         // armónica
            break;
        case 3: // guitarras
            plucked (0.6f, 2.0f);
            p.detune = 2.0f;
            if (i == 0) { p.brightness = 0.45f; p.cutoff = 3.0f; p.filterEnv = 10.0f; p.noise = 0.35f; }    // nailon
            if (i == 1) { p.cutoff = 4.5f; p.filterEnv = 20.0f; p.noise = 0.3f; p.detune = 4.0f; }          // acero
            if (i == 2 || i == 3) { p.brightness = 0.5f; p.decay = 2.4f; p.cutoff = 5.0f; p.filterEnv = 8.0f; p.vibDepth = 5.0f; p.vibDelay = 0.4f; }
            if (i == 4) { p.decay = 0.35f; p.cutoff = 3.0f; p.filterEnv = 6.0f; p.filterDecay = 0.1f; }     // apagada
            if (i == 5 || i == 6)
            {
                // Saturada y distorsionada: muchos armónicos y sostenida
                p.brightness = 0.95f; p.sustain = 0.65f; p.decay = 0.9f; p.detune = 7.0f; p.cutoff = 14.0f; p.filterEnv = 10.0f;
                p.vibDepth = 8.0f; p.vibDelay = 0.5f; p.punch = 0.1f;
            }
            if (i == 7) { bell (2.0f, 1.0f, 0.8f); p.vibDepth = 0.0f; }
            break;
        case 4: // bajos
            plucked (0.35f, 1.8f);
            p.sustain = 0.35f; p.keyTrack = 0.2f; p.cutoff = 3.0f; p.filterEnv = 8.0f; p.filterDecay = 0.25f; p.stereo = 0.0f;
            if (i == 0) { p.brightness = 0.25f; p.cutoff = 2.5f; p.filterEnv = 4.0f; p.noise = 0.3f; p.decay = 1.2f; } // contrabajo pulsado
            if (i == 3) { p.brightness = 0.2f; p.sustain = 0.6f; p.cutoff = 2.0f; p.filterEnv = 2.0f; }        // sin trastes
            if (i == 4 || i == 5) { p.brightness = 0.6f; p.fmRatio = 1.0f; p.fmDepth = 1.5f; p.fmDecay = 0.15f; p.noise = 0.4f; p.noiseDecay = 0.01f; }
            if (i >= 6) { p.fmRatio = 0.5f; p.fmDepth = 3.0f; p.fmDecay = 0.3f; p.sustain = 0.5f; p.cutoff = 6.0f; p.filterEnv = 16.0f; p.noise = 0.0f; }
            break;
        case 5: // cuerdas solistas, pizzicato, arpa, timbales
            bowed (0.7f, 0.07f);
            p.detune = 3.0f;
            if (i == 0) { p.vibDepth = 18.0f; p.cutoff = 9.0f; }                 // violín
            if (i == 1) { p.vibDepth = 15.0f; p.cutoff = 7.0f; }                 // viola
            if (i == 2) { p.vibDepth = 12.0f; p.cutoff = 6.0f; p.vibRate = 5.0f; } // violonchelo
            if (i == 3) { p.vibDepth = 8.0f; p.cutoff = 5.0f; p.vibRate = 4.8f; }  // contrabajo
            if (i == 4) { p.detune = 12.0f; p.vibDepth = 6.0f; p.attack = 0.25f; p.release = 0.6f; }
            if (i == 5) { plucked (0.4f, 0.4f); p.cutoff = 3.5f; p.filterEnv = 8.0f; p.noise = 0.2f; }
            if (i == 6) { plucked (0.45f, 2.2f); p.cutoff = 4.0f; p.filterEnv = 10.0f; p.stereo = 0.8f; p.punch = 0.15f; p.noise = 0.15f; }
            if (i == 7) { bell (1.0f, 1.2f, 0.6f); p.brightness = 0.2f; p.decay = 1.4f; p.noise = 0.45f; p.noiseDecay = 0.05f; p.stereo = 0.0f; }
            break;
        case 6: // conjuntos de cuerda, coros, golpe de orquesta
            bowed (0.7f, 0.28f);
            p.detune = 14.0f; p.release = 0.8f; p.volume = 0.55f; p.vibDepth = 9.0f; p.vibDelay = 0.2f; p.stereo = 0.8f;
            p.noise = 0.08f;
            if (i == 1) p.attack = 0.6f;
            if (i == 2 || i == 3) { p.brightness = 0.75f; p.detune = 10.0f; p.vibDepth = 4.0f; p.noise = 0.0f; p.cutoff = 10.0f; }
            if (i == 4 || i == 5 || i == 6)
            {
                // Coros: "aah" / "ooh", con vibrato de voz y aire
                p.brightness = 0.3f; p.hollow = 0.4f; p.attack = 0.22f; p.cutoff = 4.0f; p.filterEnv = 0.0f;
                p.vibDepth = 16.0f; p.vibRate = 5.2f; p.vibDelay = 0.25f; p.noise = 0.1f; p.noiseDecay = 0.0f; p.scoop = 25.0f;
                if (i == 5) { p.brightness = 0.15f; p.cutoff = 2.5f; }
            }
            if (i == 7) { plucked (0.9f, 0.5f); p.detune = 15.0f; p.cutoff = 18.0f; p.punch = 0.7f; p.stereo = 0.9f; }
            break;
        case 7: // metales
            blown (0.8f, 0.04f);
            p.fmRatio = 1.0f; p.fmDepth = 1.2f; p.fmDecay = 0.25f;
            // El sonido de metal: el filtro se abre con fuerza al atacar y la nota entra desde abajo
            p.cutoff = 4.0f; p.filterEnv = 10.0f; p.filterDecay = 0.2f; p.filterVel = 1.0f; p.scoop = 30.0f;
            p.noise = 0.08f; p.noiseDecay = 0.04f; p.vibDepth = 7.0f; p.vibDelay = 0.5f;
            if (i == 0) { p.cutoff = 5.0f; }                                   // trompeta
            if (i == 1) { p.cutoff = 3.5f; p.brightness = 0.7f; }              // trombón
            if (i == 2) { p.brightness = 0.6f; p.cutoff = 3.0f; }              // tuba
            if (i == 3) { p.brightness = 0.5f; p.hollow = 0.4f; p.cutoff = 6.0f; p.noise = 0.25f; p.scoop = 10.0f; } // con sordina
            if (i == 4) { p.brightness = 0.55f; p.attack = 0.07f; p.fmDepth = 0.6f; p.cutoff = 2.5f; p.filterEnv = 5.0f; p.scoop = 15.0f; } // trompa
            if (i == 5) { p.detune = 10.0f; p.stereo = 0.7f; }                // sección
            if (i >= 6) { p.brightness = 0.9f; p.detune = 8.0f; p.fmDepth = 0.6f; p.scoop = 0.0f; p.vibDepth = 0.0f; p.noise = 0.0f; p.stereo = 0.6f; }
            break;
        case 8: // saxos y lengüetas
            blown (0.7f, 0.035f);
            p.hollow = 0.3f; p.cutoff = 6.0f; p.filterEnv = 6.0f; p.noise = 0.2f; p.noiseDecay = 0.0f; p.scoop = 15.0f;
            p.vibDepth = 12.0f; p.vibDelay = 0.45f;
            if (i == 4) { p.brightness = 0.75f; p.hollow = 0.15f; p.cutoff = 8.0f; p.noise = 0.12f; p.vibDepth = 8.0f; } // oboe
            if (i == 5) { p.brightness = 0.6f; p.hollow = 0.2f; p.cutoff = 5.0f; p.noise = 0.1f; }                       // corno inglés
            if (i == 6) { p.brightness = 0.5f; p.hollow = 0.35f; p.cutoff = 4.0f; p.noise = 0.1f; p.vibDepth = 4.0f; }   // fagot
            if (i == 7) { p.brightness = 0.55f; p.hollow = 1.0f; p.cutoff = 5.0f; p.noise = 0.1f; p.vibDepth = 0.0f; p.scoop = 0.0f; } // clarinete
            break;
        case 9: // flautas
            blown (0.15f, 0.06f);
            // La flauta es casi seno con mucho soplo; el vibrato, siempre
            p.detune = 3.0f; p.noise = 0.35f; p.noiseDecay = 0.0f; p.cutoff = 4.0f; p.filterEnv = 3.0f;
            p.vibDepth = 14.0f; p.vibRate = 5.0f; p.vibDelay = 0.25f;
            if (i == 0) { p.brightness = 0.2f; p.noise = 0.25f; }                                 // flautín
            if (i == 2) { p.brightness = 0.1f; p.vibDepth = 0.0f; p.noise = 0.25f; }              // flauta dulce
            if (i == 3 || i == 4 || i == 5) { p.brightness = 0.08f; p.detune = 8.0f; p.noise = 0.55f; p.vibDepth = 6.0f; }
            if (i == 6) { p.noise = 0.6f; p.vibDepth = 0.0f; }                                     // botella soplada
            if (i == 7) { p.brightness = 0.05f; p.detune = 0.0f; p.noise = 0.3f; }                 // ocarina
            break;
        case 10: // solistas de sintetizador
            p.brightness = 0.95f; p.attack = 0.01f; p.decay = 0.6f; p.sustain = 0.85f; p.release = 0.2f; p.keyTrack = 0.0f;
            p.cutoff = 10.0f; p.filterEnv = 12.0f; p.filterDecay = 0.3f; p.filterVel = 0.5f; p.vibDepth = 6.0f; p.vibDelay = 0.6f;
            if (i == 0) p.hollow = 1.0f;
            if (i == 2) { p.brightness = 0.2f; p.detune = 6.0f; p.noise = 0.3f; p.noiseDecay = 0.0f; }
            if (i == 3) { p.fmDepth = 2.0f; p.fmRatio = 2.0f; p.fmDecay = 0.1f; }
            if (i >= 4) { p.detune = 10.0f; p.stereo = 0.6f; }
            break;
        case 11: // colchones (pads)
            p.brightness = 0.6f; p.attack = 0.6f; p.decay = 1.0f; p.sustain = 0.85f; p.release = 1.5f; p.keyTrack = 0.0f;
            p.detune = 12.0f; p.volume = 0.5f; p.stereo = 0.9f; p.cutoff = 6.0f; p.filterEnv = 4.0f; p.filterDecay = 1.5f;
            p.vibDepth = 5.0f; p.vibRate = 4.0f; p.vibDelay = 0.5f;
            if (i == 1) p.brightness = 0.35f;
            if (i == 3) { p.hollow = 0.4f; p.brightness = 0.3f; p.noise = 0.1f; p.noiseDecay = 0.0f; }
            if (i == 4) { p.vibDepth = 14.0f; p.cutoff = 4.0f; }   // "voz"
            break;
        case 12: // efectos de sintetizador
            p.brightness = 0.5f; p.attack = 0.2f; p.decay = 0.6f; p.sustain = 0.85f; p.keyTrack = 0.0f;
            p.fmRatio = 3.5f; p.fmDepth = 3.0f; p.fmDecay = 2.0f; p.detune = 9.0f; p.release = 1.2f; p.stereo = 0.9f;
            p.vibDepth = 8.0f; p.vibRate = 3.0f; p.vibDelay = 0.3f;
            break;
        case 13: // étnicos
            plucked (0.7f, 1.6f);
            if (i == 0 || i == 1 || i == 2 || i == 3) { p.cutoff = 6.0f; p.filterEnv = 18.0f; p.detune = 6.0f; }   // sitar, banjo...
            if (i == 4) bell (5.0f, 1.5f, 0.6f);
            if (i == 5 || i == 6 || i == 7) { blown (0.75f, 0.05f); p.hollow = 0.3f; if (i == 6) { p.noise = 0.0f; p.detune = 6.0f; } }
            break;
        case 14: // percusión
            bell (2.5f, 3.0f, 0.4f);
            if (i == 3) bell (1.4f, 2.0f, 0.08f);
            if (i == 4 || i == 5 || i == 6) { bell (1.0f, 1.5f, 0.25f); p.keyTrack = 0.1f; p.noise = 0.4f; p.noiseDecay = 0.02f; }
            if (i == 7) { p.brightness = 0.9f; p.attack = 1.0f; p.sustain = 0.85f; p.fmRatio = 7.0f; p.fmDepth = 6.0f; p.fmDecay = 0.0f; p.keyTrack = 0.0f; }
            break;
        default: // efectos de sonido
            p.brightness = 0.9f; p.attack = 0.05f; p.decay = 0.6f; p.sustain = 0.85f; p.release = 0.2f; p.keyTrack = 0.0f;
            p.fmRatio = 7.5f; p.fmDepth = 8.0f; p.fmDecay = 1.0f; p.volume = 0.45f; p.noise = 0.5f; p.noiseDecay = 0.0f;
            break;
    }
    p.name = juce::String (prog);
    return p;
}

namespace
{
std::vector<SynthPatch>& factoryList()
{
    static std::vector<SynthPatch> list;
    return list;
}

const std::vector<SynthPatch>& programList()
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
} // namespace

const std::vector<SynthPatch>& SynthPatch::builtIns() { return factoryList().empty() ? programList() : factoryList(); }
void SynthPatch::setBuiltIns (std::vector<SynthPatch> list) { factoryList() = std::move (list); }
} // namespace ss
