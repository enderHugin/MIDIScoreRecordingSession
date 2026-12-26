// FactoryStart.cpp
#include "FactoryStart.h"
#include "FactoryFile.h"
#include "../audio/FactoryHooks.h"

namespace ss::factorystart
{
namespace
{
Content now;
FactoryFile& file()
{
    static FactoryFile f (fileName);
    return f;
}

juce::String write (const Content& c)
{
    auto* root = new juce::DynamicObject();
    root->setProperty ("tipo", "inicio-de-fabrica");
    root->setProperty ("version", 1);
    root->setProperty ("tema", c.theme);
    if (c.shortcuts.isObject())
        root->setProperty ("atajos", c.shortcuts);
    juce::Array<juce::var> examples;
    for (auto& e : c.examples)
    {
        auto* o = new juce::DynamicObject();
        o->setProperty ("de", e.owner);
        o->setProperty ("ruta", e.path);
        examples.add (juce::var (o));
    }
    root->setProperty ("ejemplos", examples);
    root->setProperty ("empezarConEjemplo", c.openFirstExample);
    if (c.soundFont.path.isNotEmpty())
    {
        auto* o = new juce::DynamicObject();
        o->setProperty ("nombre", c.soundFont.name);
        o->setProperty ("ruta", c.soundFont.path);
        o->setProperty ("sha", c.soundFont.sha);
        o->setProperty ("bytes", c.soundFont.size);
        root->setProperty ("sf2", juce::var (o));
    }
    return juce::JSON::toString (juce::var (root), true);
}

bool parse (const juce::String& text, Content& out)
{
    const auto v = juce::JSON::parse (text);
    if (v.getProperty ("tipo", {}).toString() != "inicio-de-fabrica")
        return false;
    out = {};
    out.theme = v.getProperty ("tema", {}).toString();
    out.shortcuts = v.getProperty ("atajos", {});
    if (const auto* list = v["ejemplos"].getArray())
        for (auto& e : *list)
        {
            library::Entry entry;
            entry.owner = e.getProperty ("de", {}).toString();
            entry.path = e.getProperty ("ruta", {}).toString();
            if (entry.owner.isNotEmpty() && entry.path.isNotEmpty())
                out.examples.push_back (entry);
        }
    out.openFirstExample = (bool) v.getProperty ("empezarConEjemplo", false);
    const auto sf = v["sf2"];
    out.soundFont.name = sf.getProperty ("nombre", {}).toString();
    out.soundFont.path = sf.getProperty ("ruta", {}).toString();
    out.soundFont.sha = sf.getProperty ("sha", {}).toString();
    out.soundFont.size = (juce::int64) sf.getProperty ("bytes", 0);
    return true;
}

bool use (const juce::String& text)
{
    Content c;
    if (! parse (text, c))
        return false;
    now = std::move (c);
    factory::changes().sendChangeMessage();
    return true;
}
} // namespace

library::Entry SoundFontFile::entry() const
{
    library::Entry e;
    e.owner = factorythemes::owner;
    e.path = path;
    e.sha = sha;
    e.size = size;
    return e;
}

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
        change (c);
        next = write (c);
        return {};
    }, use, message, std::move (done));
}
} // namespace ss::factorystart
