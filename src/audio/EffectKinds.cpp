// EffectKinds.cpp
#include "EffectKinds.h"
#include <vector>

namespace ss::effects
{
const char* kindName (Kind k)
{
    switch (k)
    {
        case Kind::Reverb:      return "Reverb";
        case Kind::Delay:       return "Delay y eco";
        case Kind::Modulation:  return "Chorus, flanger y modulación";
        case Kind::Dynamics:    return "Compresor, limitador y dinámica";
        case Kind::Equaliser:   return "Ecualizador";
        case Kind::Filter:      return "Filtro";
        case Kind::Distortion:  return "Distorsión, saturación y amplis";
        case Kind::Pitch:       return "Afinación y voz";
        case Kind::Stereo:      return "Estéreo y espacio";
        case Kind::Restoration: return "Limpieza de ruido";
        case Kind::Meter:       return "Visores y medidores";
        case Kind::Strip:       return "Canal completo y mastering";
        case Kind::Tools:       return "Herramientas";
        case Kind::Other:       return "Otros";
        case Kind::count:       break;
    }
    return "";
}

namespace
{
/** Palabras del nombre, de lo más seguro a lo más general. «=x»: la palabra entera (o suelta), no un trozo de otra;
    «^x»: el nombre empieza así. */
struct Rule { Kind kind; std::vector<const char*> words; };

const std::vector<Rule>& nameRules()
{
    static const std::vector<Rule> rules {
        // Nombres propios que engañan (llevan dentro la palabra de otro tipo) o que no dicen lo que son
        { Kind::Stereo, { "s1 imager", "s1 shuffler", "s1 ms", "imager", "^center", "=nx", "microshift", "panman", "brauer motion", "spatializer", "ambisonic", "b360" } },
        { Kind::Modulation, { "vocal doubler", "^doubler", "reel adt", "phasemistress", "tremolator", "mondomod", "metaflanger", "enigma", "ubermod", "spacemodulator",
                              "uhbik", "phasis", "=flair", "=choral" } },
        { Kind::Delay, { "echoboy", "primaltap", "h-delay", "supertap", "ultratap", "timeless", "replika", "ddly", "colour copy", "freqecho", "crystallizer", "h3000" } },
        { Kind::Reverb, { "supermassive", "valhalladsp shimmer", "shimmer", "blackhole", "trueverb", "h-reverb", "ir-1", "ir1", "ir-l", "ir-live", "neoverb", "raum",
                          "little plate", "altiverb", "cinematic rooms", "sp2016", "valhallaroom", "vintageverb", "^pro-r", "convolution", "seventh heaven" } },
        { Kind::Restoration, { "^rx ", "=rx", "x-noise", "z-noise", "=ns1", "=wns", "x-hum", "x-click", "x-crackle", "clarity v", "denoise", "de-noise", "noise reduc", "dereverb",
                               "de-reverb", "declick", "de-click", "declip", "de-clip", "decrackle", "de-crackle", "dehum", "de-hum", "derustle", "deplosive", "de-plosive",
                               "breath control", "debreath", "restoration", "acon digital" } },
        { Kind::Pitch, { "waves tune", "=tune", "autotune", "auto-tune", "melodyne", "ultrapitch", "soundshifter", "alterboy", "vocalsynth", "nectar", "ovox", "morphoder", "vocoder",
                         "micropitch", "harmoniz", "harmonis", "pitch", "formant", "vocal bender", "vocal rider", "throat" } },
        { Kind::Meter, { "insight", "=paz", "=wlm", "dorrough", "=span", "youlean", "vumeter", "vu meter", "=vu", "analyzer", "analyser", "analisador", "spectrum", "oscilloscope", "scope",
                         "loudness meter", "levels", "meter", "goniometer", "correlometer", "tonal balance", "visualizer", "tuner" } },
        { Kind::Dynamics, { "=l1", "=l2", "=l3", "=l3-16", "=l316", "=c1", "=c4", "=c6", "=f6", "cla-2a", "cla-3a", "cla-76", "=rvox", "=rcomp", "=raxx", "puigchild", "=mv2", "=mvx", "v-comp",
                            "h-comp", "ssl comp", "sslcomp", "sslgcomp", "ssl g-master", "api-2500", "api 2500", "dbx-160", "dbx 160", "kotelnikov", "mjuc", "presswerk", "supercharger",
                            "smack attack", "trans-x", "transx", "^pro-c", "^pro-l", "^pro-mb", "^pro-ds", "^pro-g", "=la-2a", "=1176", "fairchild", "devil-loc", "radiator" } },
        { Kind::Equaliser, { "=q10", "=q1", "=q2", "=q3", "=q4", "=q6", "=q8", "^linear phase", "lineq", "=req", "=req2", "=req4", "=req6", "puigtec", "scheps 73", "h-eq", "v-eq", "vitamin",
                             "api-550", "api-560", "api 550", "api 560", "sslg", "=rs56", "pultec", "maxxbass", "=rbass", "renaissance bass", "loair", "lo-air", "subship", "submarine",
                             "^pro-q", "tdr nova" } },
        { Kind::Filter, { "filterfreak", "volcano", "simplon", "mobius" } },
        { Kind::Distortion, { "decapitator", "saturn", "trash", "=j37", "kramer tape", "gtr", "=prs", "guitar rig", "amplitube", "berzerk", "magma", "satin", "driver", "=dirt", "=bite", "=freak",
                              "vinyl", "bias amp", "th-u", "archetype", "aphex vintage", "nls", "=rc-20", "crush" } },
        { Kind::Strip, { "ozone", "neutron", "abbey road tg", "ssl channel", "sslchannel", "sslev2", "ssl ev2", "scheps omni", "onekn", "oneknob", "cla ", "jjp", "eddie kramer", "maserati",
                         "greg wells", "butch vig", "gw ", "audiotrack", "elysia" } },
        // Y las palabras corrientes
        { Kind::Restoration, { "noise", "clean" } },
        { Kind::Dynamics, { "de-ess", "deess", "desser", "compress", "limiter", "=limit", "maximiz", "maximis", "expander", "gate", "transient", "dynamic", "leveler", "leveller", "leveling", "=comp",
                            "=bus comp", "multiband" } },
        { Kind::Reverb, { "reverb", "verb", "room", "hall", "plate", "chamber", "=spring", "ambience", "=rev" } },
        { Kind::Delay, { "delay", "echo", "=tap", "dly" } },
        { Kind::Modulation, { "chorus", "flang", "phaser", "phasing", "tremolo", "vibrato", "ensemble", "rotary", "leslie", "ring mod", "ringmod", "modulat", "autopan", "auto-pan", "auto pan" } },
        { Kind::Equaliser, { "equal", "=eq", "eq ", "-eq", " eq", "=geq", "=peq" } },
        { Kind::Filter, { "filter", "wah" } },
        { Kind::Distortion, { "distort", "overdrive", "=drive", "fuzz", "satur", "exciter", "tape", "tube", "=amp", "=amps", "=cab", "cabinet", "bitcrush", "lofi", "lo-fi", "clipper", "preamp", "=pre" } },
        { Kind::Stereo, { "stereo", "width", "widen", "panner", "=pan", "mid-side", "surround", "binaural", "spatial" } },
        { Kind::Strip, { "channel", "strip", "master" } },
        { Kind::Tools, { "=gain", "utility", "trim", "=test", "generator", "midi", "relay", "studiorack", "studioverse", "phase align", "inphase", "sidechain" } },
    };
    return rules;
}

bool wordChar (juce::juce_wchar c) { return juce::CharacterFunctions::isLetterOrDigit (c); }

bool matches (const juce::String& name, const char* rule)
{
    const auto w = juce::String::fromUTF8 (rule);
    if (w.startsWithChar ('^'))
        return name.startsWith (w.substring (1));
    if (! w.startsWithChar ('='))
        return name.contains (w);
    const auto word = w.substring (1);
    for (int at = name.indexOf (word); at >= 0; at = name.indexOf (at + 1, word))
        if ((at == 0 || ! wordChar (name[at - 1])) && ! wordChar (name[at + word.length()]))
            return true;
    return false;
}

Kind fromCategory (const juce::String& category)
{
    auto parts = juce::StringArray::fromTokens (category.toLowerCase(), "|", {});
    auto has = [&parts] (std::initializer_list<const char*> words)
    {
        for (auto* w : words)
            for (auto& p : parts)
                if (p.trim() == w) return true;
        return false;
    };
    if (has ({ "reverb" }))                  return Kind::Reverb;
    if (has ({ "delay" }))                   return Kind::Delay;
    if (has ({ "modulation" }))              return Kind::Modulation;
    if (has ({ "restoration" }))             return Kind::Restoration;
    if (has ({ "analyzer" }))                return Kind::Meter;
    if (has ({ "pitch shift", "vocals" }))   return Kind::Pitch;
    if (has ({ "eq" }))                      return Kind::Equaliser;
    if (has ({ "dynamics" }))                return Kind::Dynamics;
    if (has ({ "distortion", "guitar" }))    return Kind::Distortion;
    if (has ({ "filter" }))                  return Kind::Filter;
    if (has ({ "spatial", "surround", "ambisonics" })) return Kind::Stereo;
    if (has ({ "channel strip", "mastering" })) return Kind::Strip;
    if (has ({ "tools", "generator", "network", "up-downmix" })) return Kind::Tools;
    return Kind::Other;
}
} // namespace

Kind kindOf (const juce::String& rawName, const juce::String& maker, const juce::String& category)
{
    // Sin la marca delante («Waves Tune» la lleva a propósito: por eso se mira también entero)
    auto name = rawName.toLowerCase().trim();
    // Los canales del final («C1 comp Stereo», «H-Delay Mono/Stereo») no dicen lo que hace
    for (auto* channels : { " mono/stereo", " mono->stereo", " stereo", " mono" })
        if (name.endsWith (channels))
        {
            name = name.dropLastCharacters (juce::String (channels).length()).trimEnd();
            break;
        }
    juce::ignoreUnused (maker);
    int generic = -1;
    const auto& rules = nameRules();
    // Las primeras reglas (nombres propios) mandan sobre la categoría; las palabras corrientes, si ella no dice nada claro
    constexpr int properNames = 12;
    for (int i = 0; i < (int) rules.size(); ++i)
        for (auto* w : rules[(size_t) i].words)
            if (matches (name, w))
            {
                if (i < properNames) return rules[(size_t) i].kind;
                if (generic < 0) generic = i;
            }
    // Una palabra clara en el nombre («Reverb») gana a la categoría, que a menudo es vaga («Fx|Dynamics|EQ|Reverb»)
    if (generic >= 0)
        return rules[(size_t) generic].kind;
    return fromCategory (category);
}

juce::String makerOf (const juce::String& manufacturer)
{
    auto s = manufacturer.trim();
    if (s.isEmpty())
        return {};
    for (bool again = true; again;)
    {
        again = false;
        for (auto* end : { ", inc.", ", inc", " inc.", " inc", " gmbh & co. kg", " gmbh", ", llc", " llc", " ltd.", " ltd", " s.a.s.", " s.r.l.", " srl", " s.l.", " s.a.", " ag", " ab", " oy",
                           " b.v.", " bv", " corp.", " corp", " co.", ".com", "," })
            if (s.length() > (int) std::strlen (end) && s.endsWithIgnoreCase (end))
            {
                s = s.dropLastCharacters ((int) std::strlen (end)).trim();
                again = true;
            }
    }
    struct Same { const char* from; const char* to; };
    for (auto& same : { Same { "waves audio", "Waves" }, { "waves", "Waves" }, { "izotope", "iZotope" }, { "steinberg media technologies", "Steinberg" }, { "native instruments", "Native Instruments" },
                        { "fabfilter", "FabFilter" }, { "valhalla dsp", "Valhalla DSP" }, { "valhalladsp", "Valhalla DSP" }, { "universal audio (uadx)", "Universal Audio" }, { "voxengo", "Voxengo" } })
        if (s.equalsIgnoreCase (same.from))
            return same.to;
    return s;
}
} // namespace ss::effects
