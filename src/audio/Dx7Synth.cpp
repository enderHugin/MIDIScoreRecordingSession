// Dx7Synth.cpp
#include "Dx7Synth.h"
#include "BasicSynth.h"
#include "../model/Song.h"
#include "../ui/Dx7Editor.h"

namespace ss
{
Dx7Synth::Dx7Synth()
    : juce::AudioProcessor (BusesProperties().withOutput ("Out", juce::AudioChannelSet::stereo(), true)),
      voice (Dx7Voice::builtIns().front())
{
    pending = 1;
}

Dx7Synth::~Dx7Synth() = default;

juce::PluginDescription Dx7Synth::description()
{
    juce::PluginDescription d;
    d.name = "FM de 6 operadores";
    d.descriptiveName = "FM de 6 operadores (compatible con DX7)";
    d.pluginFormatName = "Interno";
    d.fileOrIdentifier = "ss:dx7";
    d.manufacturerName = "MIDI Score Recording Session";
    d.category = "Instrument";
    d.isInstrument = true;
    d.numInputChannels = 0;
    d.numOutputChannels = 2;
    d.uniqueId = d.deprecatedUid = 0x4d464d36; // "MFM6"
    return d;
}

bool Dx7Synth::isDx7Description (const juce::PluginDescription& d)
{
    return d.pluginFormatName == "Interno" && d.fileOrIdentifier == "ss:dx7";
}

std::function<void (Dx7Synth&)>& Dx7Synth::onEdited()
{
    static std::function<void (Dx7Synth&)> f;
    return f;
}

std::function<void (Dx7Synth&)>& Dx7Synth::onChooseOtherInstrument()
{
    static std::function<void (Dx7Synth&)> f;
    return f;
}

const juce::String Dx7Synth::getName() const
{
    const juce::String n (getVoice().name());
    return n.isNotEmpty() ? n : juce::String ("FM de 6 operadores");
}

void Dx7Synth::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    rate = sampleRate > 0 ? sampleRate : 44100.0;
    mono.assign ((size_t) juce::jmax (samplesPerBlock, 4096), 0.0f);
   #if JUCE_WASM
    engine.prepare (rate, 16); // como el DX7
   #else
    engine.prepare (rate, 32);
   #endif
    engine.setBend (bend, bendRange);
    engine.setVoice (getVoice(), false);
}

Dx7Voice Dx7Synth::getVoice() const
{
    const juce::SpinLock::ScopedLockType sl (lock);
    return voice;
}

void Dx7Synth::setVoice (const Dx7Voice& v, bool retouched)
{
    const juce::SpinLock::ScopedLockType sl (lock);
    voice = v;
    voice.clamp();
    pending = retouched && pending != 1 ? 2 : 1;
}

void Dx7Synth::getStateInformation (juce::MemoryBlock& out)
{
    const auto v = getVoice();
    auto* o = new juce::DynamicObject();
    o->setProperty ("tipo", "fm6");
    o->setProperty ("nombre", juce::String (v.name()));
    o->setProperty ("voz", juce::Base64::toBase64 (v.data.data(), v.data.size()));
    o->setProperty ("volumen", volume.load());
    const auto json = juce::JSON::toString (juce::var (o), true);
    out.replaceAll (json.toRawUTF8(), json.getNumBytesAsUTF8());
}

void Dx7Synth::setStateInformation (const void* data, int size)
{
    const auto v = juce::JSON::parse (juce::String::fromUTF8 (static_cast<const char*> (data), juce::jmax (0, size)));
    juce::MemoryOutputStream raw;
    if (! v.isObject() || ! juce::Base64::convertFromBase64 (raw, v["voz"].toString()) || raw.getDataSize() != Dx7Voice::size)
        return;
    Dx7Voice voz;
    std::memcpy (voz.data.data(), raw.getData(), Dx7Voice::size);
    volume = juce::jlimit (0.0f, 1.0f, (float) v.getProperty ("volumen", 0.8));
    setVoice (voz, false);
}

void Dx7Synth::auditionNote (int pitch, double seconds, int velocity)
{
    const juce::SpinLock::ScopedLockType sl (auditionLock);
    cues.push_back ({ 0, pitch, velocity });
    cues.push_back ({ (int) (seconds * rate), pitch, 0 });
}

void Dx7Synth::auditionInstrument()
{
    const juce::SpinLock::ScopedLockType sl (auditionLock);
    cues.clear();
    const int notes[] = { 48, 60, 72 };
    for (int i = 0; i < 3; ++i)
    {
        cues.push_back ({ (int) (i * 0.28 * rate), notes[i], 96 });
        cues.push_back ({ (int) ((i * 0.28 + (i == 2 ? 0.9 : 0.26)) * rate), notes[i], 0 });
    }
}

void Dx7Synth::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    buffer.clear();
    const int n = buffer.getNumSamples();
    {
        const juce::SpinLock::ScopedTryLockType sl (lock);
        if (sl.isLocked() && pending != 0)
        {
            engine.setVoice (voice, pending == 2);
            pending = 0;
        }
    }
    {
        const juce::SpinLock::ScopedTryLockType sl (auditionLock);
        if (sl.isLocked() && ! cues.empty())
        {
            for (auto it = cues.begin(); it != cues.end();)
            {
                if (it->samples < n)
                {
                    midi.addEvent (it->velocity > 0 ? juce::MidiMessage::noteOn (1, it->note, (juce::uint8) it->velocity)
                                                    : juce::MidiMessage::noteOff (1, it->note), juce::jmax (0, it->samples));
                    it = cues.erase (it);
                }
                else
                {
                    it->samples -= n;
                    ++it;
                }
            }
        }
    }
    if ((int) mono.size() < n)
        mono.resize ((size_t) n);
    std::fill (mono.begin(), mono.begin() + n, 0.0f);
    int pos = 0;
    bool any = false;
    auto renderTo = [&] (int end)
    {
        if (end > pos)
            any = engine.render (mono.data() + pos, end - pos) || any;
        pos = juce::jmax (pos, end);
    };
    for (const auto meta : midi)
    {
        renderTo (juce::jlimit (0, n, meta.samplePosition));
        const auto m = meta.getMessage();
        if (m.isNoteOn())            engine.noteOn (m.getNoteNumber(), m.getVelocity());
        else if (m.isNoteOff())      engine.noteOff (m.getNoteNumber());
        else if (m.isPitchWheel())   engine.setBend (bend = m.getPitchWheelValue(), bendRange);
        else if (m.isController())
        {
            const int cc = m.getControllerNumber(), val = m.getControllerValue();
            if (cc == 64)       engine.setPedal (val >= 64);
            else if (cc == 1)   engine.setModWheel (val);
            else if (cc == 101) rpnMsb = val;
            else if (cc == 100) rpnLsb = val;
            else if (cc == 6 && rpnMsb == 0 && rpnLsb == 0) engine.setBend (bend, bendRange = juce::jlimit (0, 48, val));
            else if (cc == 120) engine.silence();
            else if (cc == 123) engine.releaseAll();
        }
    }
    renderTo (n);
    if (any)
    {
        // A la altura de los demás instrumentos (medido con tres notas a la vez: unos -20 dB)
        const float gain = volume.load() * 1.1f;
        for (int ch = 0; ch < juce::jmin (2, buffer.getNumChannels()); ++ch)
            buffer.addFrom (ch, 0, mono.data(), n, gain);
    }
}

juce::AudioProcessorEditor* Dx7Synth::createEditor()
{
    return new Dx7Editor (*this);
}

//==============================================================================
namespace dx7bank
{
namespace { std::vector<Bank> banks, ownFactory; bool known = false; }

juce::String Bank::shownName() const
{
    const auto base = txt ("De fábrica");
    return factory && name != base ? base + ": " + name : name;
}

std::vector<Bank> factoryBanks()
{
    if (! ownFactory.empty())
        return ownFactory;
    return { { txt ("De fábrica"), {}, Dx7Voice::builtIns(), true } };
}

void setFactory (std::vector<Bank> list)
{
    ownFactory = std::move (list);
    forget();
}


juce::File folder()     { return BasicSynth::soundsFolder().getSiblingFile ("fm6"); }
juce::File mineFolder() { return folder().getChildFile ("mios"); }

namespace
{
/** Los que se han cambiado de sitio a mano: la huella del sonido (sin el nombre) y si es percusión. */
std::map<juce::String, bool>& percussionChoices()
{
    static std::map<juce::String, bool> choices;
    static bool read = false;
    if (! read)
    {
        read = true;
        if (auto* o = juce::JSON::parse (folder().getChildFile ("percusion.json")).getDynamicObject())
            for (auto& [key, value] : o->getProperties())
                choices[key.toString()] = (bool) value;
    }
    return choices;
}

juce::String soundKey (const Dx7Voice& v)
{
    juce::uint64 h = 1469598103934665603ull;
    for (int i = 0; i < Dx7Voice::Name; ++i) h = (h ^ v.data[(size_t) i]) * 1099511628211ull;
    return "s" + juce::String::toHexString ((juce::int64) h);
}
} // namespace

bool percussionByName (const juce::String& name)
{
    // Diez letras y muchas abreviaturas. «Contiene», o una palabra entera; y lo que lo parece y no lo es
    static const char* const inside[] = { "DRUM", "DRM", "SNAR", "KICK", "COWBEL", "COW BEL", "HIHAT", "HI HAT", "CYMB", "CLAVES", "CLAVE DR",
        "WOOD BL", "WOODBL", "TEMPLE BL", "BLOCKS", "CONGA", "BONGO", "TIMBAL", "TIMPAN", "TYMPAN", "TRIANG", "SHAKER", "MARACA", "TAMBOURIN",
        "TAMBORIN", "TAMBOR", "TABLA", "CASTAN", "AGOGO", "CABASA", "GUIRO", "TAIKO", "DJEMB", "CLAPS", "HANDCLAP", "HAND CLAP", "SLEIGH",
        "VIBRASLAP", "CRASH", "PERC", "GONG", "TAMTAM", "TAM TAM", "TOMTOM", "RIMSHOT", "SIDESTICK", "SURDO", "CAJON", "PANDER", "CUICA",
        "BASSDR", "BASS DR", "B DR", "BATER", "BOMBO", "TAMBUR", "PLATILLO" };
    static const char* const words[] = { "TOM", "TOMS", "HAT", "HATS", "RIDE", "RIM", "CLAP", "BD", "SD", "HH", "CLAVE", "BLOCK", "SPLASH",
        "DR", "DRS", "KIT", "808", "909" };
    static const char* const never[] = { "STEEL", "ORGAN", "PIANO", "PERC CLAV", "PERCUSSIV", "PERCESTRA", "PERC BASS", "PERC PAD", "PERC BR",
        "PERC STR", "PERC ORG", "MUSICBL", "MUSIC BL", "MARIMBA", "PLUCK", "TAMBURA" };
    juce::String plain;
    for (auto c : name.toUpperCase())
        plain << (juce::CharacterFunctions::isLetterOrDigit (c) ? juce::String::charToString (c) : juce::String (" "));
    const auto tokens = juce::StringArray::fromTokens (plain, " ", {});
    juce::StringArray clean;
    for (auto& t : tokens)
        if (t.isNotEmpty())
        {
            const auto letters = t.trimCharactersAtEnd ("0123456789"); // («TOM2» es «TOM»)
            clean.add (letters.isEmpty() ? t : letters);
        }
    plain = " " + juce::StringArray::fromTokens (plain, " ", {}).joinIntoString (" ").replace ("  ", " ").trim() + " ";
    while (plain.contains ("  ")) plain = plain.replace ("  ", " ");
    for (auto* n : never)
        if (plain.contains (n)) return false;
    for (auto* n : inside)
        if (plain.contains (n)) return true;
    for (auto* n : words)
        if (clean.contains (n)) return true;
    return false;
}

bool isPercussion (const Dx7Voice& v)
{
    if (auto& c = percussionChoices(); ! c.empty())
        if (auto it = c.find (soundKey (v)); it != c.end())
            return it->second;
    return percussionByName (juce::String (v.name()));
}

void setPercussion (const Dx7Voice& v, bool is)
{
    auto& c = percussionChoices();
    if (is == percussionByName (juce::String (v.name()))) c.erase (soundKey (v)); // como lo diría el nombre
    else                                                  c[soundKey (v)] = is;
    auto* o = new juce::DynamicObject();
    for (auto& [key, value] : c) o->setProperty (juce::Identifier (key), value);
    folder().createDirectory();
    folder().getChildFile ("percusion.json").replaceWithText (juce::JSON::toString (juce::var (o)));
}
void forget()           { known = false; }

bool readFile (const juce::File& f, std::vector<Dx7Voice>& out, juce::String& error)
{
    juce::MemoryBlock mb;
    if (f.getSize() > 16 * 1024 * 1024 || ! f.loadFileAsData (mb))
    {
        error = txt ("No se pudo leer el archivo.");
        return false;
    }
    std::string why;
    out = Dx7Voice::read (static_cast<const std::uint8_t*> (mb.getData()), mb.getSize(), why);
    error = juce::String::fromUTF8 (why.c_str());
    return ! out.empty();
}

const std::vector<Bank>& all()
{
    if (known)
        return banks;
    known = true;
    banks = factoryBanks();
    juce::String ignored;
    Bank mine { txt ("Los tuyos"), mineFolder(), {}, false };
    auto files = mineFolder().findChildFiles (juce::File::findFiles, false, "*.syx");
    files.sort();
    for (auto& f : files)
        if (std::vector<Dx7Voice> v; readFile (f, v, ignored))
            mine.voices.push_back (v.front());
    if (! mine.voices.empty())
        banks.push_back (std::move (mine));
    files = folder().findChildFiles (juce::File::findFiles, false, "*.syx");
    files.sort();
    for (auto& f : files)
        if (Bank b { f.getFileNameWithoutExtension(), f, {}, false }; readFile (f, b.voices, ignored))
            banks.push_back (std::move (b));
    return banks;
}

int addFile (const juce::File& f, juce::String& error)
{
    std::vector<Dx7Voice> v;
    if (! readFile (f, v, error))
        return 0;
    folder().createDirectory();
    auto dest = folder().getChildFile (juce::File::createLegalFileName (f.getFileNameWithoutExtension()) + ".syx");
    if (dest.existsAsFile() && ! dest.hasIdenticalContentTo (f))
        dest = dest.getNonexistentSibling (false);
    if (! dest.existsAsFile() && ! f.copyFileTo (dest))
    {
        error = txt ("No se pudo guardar en la carpeta de sonidos.");
        return 0;
    }
    forget();
    return (int) v.size();
}

bool saveMine (const Dx7Voice& v)
{
    mineFolder().createDirectory();
    auto name = juce::File::createLegalFileName (juce::String (v.name()));
    const auto bytes = v.toSysex();
    forget();
    return mineFolder().getChildFile ((name.isNotEmpty() ? name : juce::String ("sonido")) + ".syx").replaceWithData (bytes.data(), bytes.size());
}
} // namespace dx7bank
} // namespace ss
