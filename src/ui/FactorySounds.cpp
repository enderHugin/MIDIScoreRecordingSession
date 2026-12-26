// FactorySounds.cpp
#include "FactorySounds.h"
#include "FactoryFile.h"
#include "../audio/FactoryHooks.h"

namespace ss::factorysounds
{
namespace
{
Content now;
FactoryFile& file()
{
    static FactoryFile f (fileName);
    return f;
}

juce::var write (const Content& c)
{
    auto* root = new juce::DynamicObject();
    root->setProperty ("tipo", "sonidos-de-fabrica");
    root->setProperty ("version", 1);
    juce::Array<juce::var> fm;
    for (auto& p : c.fm) fm.add (p.toVar());
    root->setProperty ("fm", fm);
    juce::Array<juce::var> gm;
    for (auto& [program, patch] : c.gm)
    {
        auto v = patch.toVar();
        v.getDynamicObject()->setProperty ("programa", program + 1);
        gm.add (v);
    }
    auto* drums = new juce::DynamicObject();
    for (auto& [note, recipe] : c.drums) drums->setProperty (juce::String (note), gmmap::drumToVar (recipe));
    auto* map = new juce::DynamicObject();
    map->setProperty ("instrumentos", gm);
    map->setProperty ("bateria", juce::var (drums));
    root->setProperty ("mapa", juce::var (map));
    juce::Array<juce::var> banks;
    for (auto& b : c.fm6)
    {
        auto* o = new juce::DynamicObject();
        o->setProperty ("nombre", b.name);
        juce::Array<juce::var> voices;
        for (auto& v : b.voices) voices.add (juce::Base64::toBase64 (v.data.data(), v.data.size()));
        o->setProperty ("sonidos", voices);
        banks.add (juce::var (o));
    }
    root->setProperty ("fm6", banks);
    return juce::var (root);
}

bool parse (const juce::String& text, Content& out)
{
    const auto v = juce::JSON::parse (text);
    if (v.getProperty ("tipo", {}).toString() != "sonidos-de-fabrica")
        return false;
    out = {};
    if (const auto* list = v["fm"].getArray())
        for (auto& p : *list)
            if (p.getProperty ("nombre", {}).toString().trim().isNotEmpty())
                out.fm.push_back (SynthPatch::fromVar (p));
    const auto map = v["mapa"];
    if (const auto* list = map["instrumentos"].getArray())
        for (auto& p : *list)
            if (const int program = (int) p.getProperty ("programa", 0) - 1; program >= 0 && program < 128)
                out.gm[program] = SynthPatch::fromVar (p);
    if (const auto* o = map["bateria"].getDynamicObject())
        for (auto& [name, value] : o->getProperties())
            if (const int note = name.toString().getIntValue(); note >= 35 && note <= 81)
                out.drums[note] = gmmap::drumFromVar (value, note);
    if (const auto* list = v["fm6"].getArray())
        for (auto& b : *list)
        {
            dx7bank::Bank bank;
            bank.name = b.getProperty ("nombre", {}).toString();
            bank.factory = true;
            if (const auto* voices = b["sonidos"].getArray())
                for (auto& s : *voices)
                {
                    juce::MemoryOutputStream bytes;
                    Dx7Voice voice;
                    if (! juce::Base64::convertFromBase64 (bytes, s.toString()) || bytes.getDataSize() != voice.data.size())
                        continue;
                    std::copy_n (static_cast<const std::uint8_t*> (bytes.getData()), voice.data.size(), voice.data.begin());
                    voice.clamp();
                    bank.voices.push_back (voice);
                }
            if (! bank.voices.empty() && bank.name.isNotEmpty())
                out.fm6.push_back (std::move (bank));
        }
    return true;
}

bool use (const juce::String& text)
{
    Content c;
    if (! parse (text, c))
        return false;
    now = std::move (c);
    SynthPatch::setBuiltIns (now.fm);
    gmmap::setFactory (now.gm, now.drums);
    dx7bank::setFactory (now.fm6);
    factory::changes().sendChangeMessage();
    return true;
}
} // namespace

const Content& current() { return now; }

void loadCached (const juce::File& cache)
{
    if (cache.existsAsFile())
        use (cache.loadFileAsString());
}

void refresh (library::Client& client, const juce::File& cache, std::function<void (bool)> done)
{
    file().refresh (client, cache, use, std::move (done));
}

void edit (library::Client& client, const juce::File& cache, std::function<void (Content&)> change, const juce::String& message,
           std::function<void (bool, juce::String)> done)
{
    file().edit (client, cache, [change] (const juce::String& text, juce::String& next) -> juce::String
    {
        Content c;
        if (text.isNotEmpty() && ! parse (text, c))
            return juce::String::fromUTF8 ("El archivo que hay en tu espacio no se entiende: no se toca.");
        if (c.fm.empty())  c.fm = SynthPatch::builtIns();
        if (c.fm6.empty()) c.fm6 = dx7bank::factoryBanks();
        change (c);
        if (c.fm.empty() || c.fm6.empty())
            return juce::String::fromUTF8 ("Tiene que quedar al menos uno.");
        next = juce::JSON::toString (write (c), true);
        return {};
    }, use, message, std::move (done));
}
} // namespace ss::factorysounds
