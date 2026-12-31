// AdditiveSynth.cpp
#include "AdditiveSynth.h"
#include "BasicSynth.h"
#include "../model/Song.h"
#include "../ui/AdditiveEditor.h"

namespace ss
{
AdditiveSynth::AdditiveSynth()
    : juce::AudioProcessor (BusesProperties().withOutput ("Out", juce::AudioChannelSet::stereo(), true))
{
    const auto banks = additivebank::factoryBanks();
    auto first = banks.empty() || banks.front().patches.empty() ? AdditivePatch::starters().front() : banks.front().patches.front();
    patch = std::make_shared<const AdditivePatch> (std::move (first));
    kept.push_back (patch);
    pending = 1;
}

AdditiveSynth::~AdditiveSynth() = default;

juce::PluginDescription AdditiveSynth::description()
{
    juce::PluginDescription d;
    d.name = "Aditivo";
    d.descriptiveName = juce::String::fromUTF8 ("Aditivo (parciales y ruido, uno a uno)");
    d.pluginFormatName = "Interno";
    d.fileOrIdentifier = "ss:aditivo";
    d.manufacturerName = "MIDI Score Recording Session";
    d.category = "Instrument";
    d.isInstrument = true;
    d.numInputChannels = 0;
    d.numOutputChannels = 2;
    d.uniqueId = d.deprecatedUid = 0x4d414454; // "MADT"
    return d;
}

bool AdditiveSynth::isAdditiveDescription (const juce::PluginDescription& d)
{
    return d.pluginFormatName == "Interno" && d.fileOrIdentifier == "ss:aditivo";
}

std::function<void (AdditiveSynth&)>& AdditiveSynth::onEdited()
{
    static std::function<void (AdditiveSynth&)> f;
    return f;
}

std::function<void (AdditiveSynth&)>& AdditiveSynth::onChooseOtherInstrument()
{
    static std::function<void (AdditiveSynth&)> f;
    return f;
}

const juce::String AdditiveSynth::getName() const
{
    const auto n = getPatch().name;
    return n.isNotEmpty() ? n : juce::String ("Aditivo");
}

void AdditiveSynth::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    rate = sampleRate > 0 ? sampleRate : 44100.0;
    left.assign ((size_t) juce::jmax (samplesPerBlock, 4096), 0.0f);
    right.assign (left.size(), 0.0f);
   #if JUCE_WASM
    engine.prepare (rate, 12);
   #else
    engine.prepare (rate, 24);
   #endif
    engine.setBend (bend, bendRange);
    const juce::SpinLock::ScopedLockType sl (lock);
    engine.setPatch (patch, false);
    pending = 0;
}

AdditivePatch AdditiveSynth::getPatch() const
{
    const juce::SpinLock::ScopedLockType sl (lock);
    return *patch;
}

void AdditiveSynth::setPatch (const AdditivePatch& p, bool retouched)
{
    auto next = std::make_shared<AdditivePatch> (p);
    next->clamp();
    std::vector<std::shared_ptr<const AdditivePatch>> gone;
    {
        const juce::SpinLock::ScopedLockType sl (lock);
        patch = std::move (next);
        // Los de antes se sueltan aquí, cuando el motor ya no los usa (nunca en el hilo de audio)
        for (auto it = kept.begin(); it != kept.end();)
            if (it->use_count() == 1) { gone.push_back (std::move (*it)); it = kept.erase (it); }
            else ++it;
        kept.push_back (patch);
        pending = retouched && pending != 1 ? 2 : 1;
    }
}

void AdditiveSynth::getStateInformation (juce::MemoryBlock& out)
{
    auto* o = new juce::DynamicObject();
    o->setProperty ("tipo", "aditivo");
    o->setProperty ("sonido", getPatch().toVar());
    o->setProperty ("volumen", volume.load());
    const auto json = juce::JSON::toString (juce::var (o), true);
    out.replaceAll (json.toRawUTF8(), json.getNumBytesAsUTF8());
}

void AdditiveSynth::setStateInformation (const void* data, int size)
{
    const auto v = juce::JSON::parse (juce::String::fromUTF8 (static_cast<const char*> (data), juce::jmax (0, size)));
    AdditivePatch p;
    if (! v.isObject() || ! AdditivePatch::fromVar (v["sonido"], p))
        return;
    volume = juce::jlimit (0.0f, 1.0f, (float) v.getProperty ("volumen", 0.8));
    setPatch (p, false);
}

void AdditiveSynth::auditionNote (int pitch, double seconds, int velocity)
{
    const juce::SpinLock::ScopedLockType sl (auditionLock);
    cues.push_back ({ 0, pitch, velocity });
    cues.push_back ({ (int) (seconds * rate), pitch, 0 });
}

void AdditiveSynth::auditionInstrument()
{
    const auto p = getPatch();
    // Las notas que tiene medidas: la más grave, una del medio y la más aguda (en una batería, sus primeros golpes)
    std::vector<int> roots;
    for (auto& z : p.zones)
        roots.push_back (p.percussion ? z.low : juce::roundToInt (z.root));
    std::sort (roots.begin(), roots.end());
    roots.erase (std::unique (roots.begin(), roots.end()), roots.end());
    std::vector<int> notes;
    if (p.percussion)
        for (size_t i = 0; i < roots.size() && i < 4; ++i) notes.push_back (roots[i]);
    else if (roots.size() >= 3)
        notes = { roots.front(), roots[roots.size() / 2], roots.back() };
    else if (roots.size() == 2)
        notes = { roots[0], roots[1] };
    else
    {
        const int root = roots.empty() ? 60 : juce::jlimit (36, 84, roots.front());
        notes = { root - 12, root, root + 12 };
    }
    const juce::SpinLock::ScopedLockType sl (auditionLock);
    cues.clear();
    for (size_t i = 0; i < notes.size(); ++i)
    {
        const bool last = i + 1 == notes.size();
        cues.push_back ({ (int) ((double) i * 0.28 * rate), notes[i], 96 });
        cues.push_back ({ (int) (((double) i * 0.28 + (last ? 0.9 : 0.26)) * rate), notes[i], 0 });
    }
}

void AdditiveSynth::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    buffer.clear();
    const int n = buffer.getNumSamples();
    {
        const juce::SpinLock::ScopedTryLockType sl (lock);
        if (sl.isLocked() && pending != 0)
        {
            engine.setPatch (patch, pending == 2);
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
    if ((int) left.size() < n)
    {
        left.resize ((size_t) n);
        right.resize ((size_t) n);
    }
    std::fill (left.begin(), left.begin() + n, 0.0f);
    std::fill (right.begin(), right.begin() + n, 0.0f);
    int pos = 0;
    bool any = false;
    auto renderTo = [&] (int end)
    {
        if (end > pos)
            any = engine.render (left.data() + pos, right.data() + pos, end - pos) || any;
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
        const float gain = volume.load() * 1.25f;
        if (buffer.getNumChannels() > 0) buffer.addFrom (0, 0, left.data(), n, gain);
        if (buffer.getNumChannels() > 1) buffer.addFrom (1, 0, right.data(), n, gain);
    }
}

juce::AudioProcessorEditor* AdditiveSynth::createEditor()
{
    return new AdditiveEditor (*this);
}

//==============================================================================
namespace additivebank
{
namespace { std::vector<Bank> banks; bool known = false; }

juce::String Bank::shownName() const
{
    return factory ? txt ("De fábrica") + ": " + name : name;
}

std::vector<Bank> factoryBanks()
{
    static const std::vector<Bank> made = []
    {
        std::vector<Bank> list;
        if (additivefactory::size() > 0)
        {
            juce::MemoryInputStream packed (additivefactory::data(), (size_t) additivefactory::size(), false);
            juce::GZIPDecompressorInputStream unpacked (&packed, false, juce::GZIPDecompressorInputStream::gzipFormat);
            const auto v = juce::JSON::parse (unpacked.readEntireStreamAsString());
            if (auto* a = v["bancos"].getArray())
                for (auto& bv : *a)
                {
                    Bank b { bv["nombre"].toString(), {}, {}, true };
                    AdditivePatch p;
                    if (auto* sounds = bv["sonidos"].getArray())
                        for (auto& s : *sounds)
                            if (AdditivePatch::fromVar (s, p)) b.patches.push_back (p);
                    if (! b.patches.empty()) list.push_back (std::move (b));
                }
        }
        list.push_back ({ txt ("De partida"), {}, AdditivePatch::starters(), true });
        return list;
    }();
    return made;
}

juce::File folder()     { return BasicSynth::soundsFolder().getSiblingFile ("aditivo"); }
juce::File mineFolder() { return folder().getChildFile ("mios"); }
void forget()           { known = false; }

bool readFile (const juce::File& f, std::vector<AdditivePatch>& out, juce::String& bankName, juce::String& error)
{
    if (f.getSize() > 64 * 1024 * 1024 || ! f.existsAsFile())
    {
        error = txt ("No se pudo leer el archivo.");
        return false;
    }
    bankName = f.getFileNameWithoutExtension();
    juce::String named;
    if (AdditivePatch::readAll (f.loadFileAsString(), out, named) == 0)
    {
        error = txt ("No es un sonido ni un banco aditivo.");
        return false;
    }
    if (named.isNotEmpty()) bankName = named;
    return true;
}

const std::vector<Bank>& all()
{
    if (known)
        return banks;
    known = true;
    banks = factoryBanks();
    juce::String ignored, bankName;
    Bank mine { txt ("Los tuyos"), mineFolder(), {}, false };
    auto files = mineFolder().findChildFiles (juce::File::findFiles, false, "*.aditivo");
    files.sort();
    for (auto& f : files)
        readFile (f, mine.patches, bankName, ignored);
    if (! mine.patches.empty())
        banks.push_back (std::move (mine));
    files = folder().findChildFiles (juce::File::findFiles, false, "*.aditivo");
    files.sort();
    for (auto& f : files)
        if (Bank b { {}, f, {}, false }; readFile (f, b.patches, b.name, ignored))
            banks.push_back (std::move (b));
    return banks;
}

int addFile (const juce::File& f, juce::String& error)
{
    std::vector<AdditivePatch> list;
    juce::String bankName;
    if (! readFile (f, list, bankName, error))
        return 0;
    folder().createDirectory();
    auto dest = folder().getChildFile (juce::File::createLegalFileName (f.getFileNameWithoutExtension()) + ".aditivo");
    if (dest.existsAsFile() && ! dest.hasIdenticalContentTo (f))
        dest = dest.getNonexistentSibling (false);
    if (! dest.existsAsFile() && ! f.copyFileTo (dest))
    {
        error = txt ("No se pudo guardar en la carpeta de sonidos.");
        return 0;
    }
    forget();
    return (int) list.size();
}

bool saveMine (const AdditivePatch& p)
{
    mineFolder().createDirectory();
    const auto name = juce::File::createLegalFileName (p.name);
    forget();
    return mineFolder().getChildFile ((name.isNotEmpty() ? name : juce::String ("sonido")) + ".aditivo").replaceWithText (p.toJson());
}
} // namespace additivebank
} // namespace ss
