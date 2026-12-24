// FactoryThemes.cpp
#include "FactoryThemes.h"

namespace ss::factorythemes
{
namespace
{
/** Del texto del archivo a la lista; vacía si no se entiende (entonces no se toca nada). */
std::vector<Theme> parse (const juce::String& text, const juce::File& images)
{
    std::vector<Theme> list;
    const auto v = juce::JSON::parse (text);
    if (v.getProperty ("tipo", {}).toString() != "temas-de-fabrica")
        return list;
    if (const auto* themes = v["temas"].getArray())
        for (auto& t : *themes)
            if (t.isObject() && t.getProperty ("nombre", {}).toString().trim().isNotEmpty())
                list.push_back (Theme::fromVar (t, images));
    return list;
}

juce::String write (const std::vector<Theme>& list, const juce::File& images)
{
    auto* root = new juce::DynamicObject();
    root->setProperty ("tipo", "temas-de-fabrica");
    root->setProperty ("version", 1);
    juce::Array<juce::var> themes;
    for (auto t : list)
    {
        t.originOwner = t.originPath = t.originSha = t.skippedSha = {}; // de fábrica: ya no son «de» nadie
        themes.add (t.toVar (true, images));
    }
    root->setProperty ("temas", themes);
    return juce::JSON::toString (juce::var (root), true);
}

bool use (const juce::String& text, const juce::File& images)
{
    auto list = parse (text, images);
    if (list.empty())
        return false;
    Theme::setBuiltIns (std::move (list));
    return true;
}
} // namespace

void loadCached (const juce::File& cache, const juce::File& images)
{
    if (cache.existsAsFile())
        use (cache.loadFileAsString(), images);
}

void refresh (library::Client& client, const juce::File& cache, const juce::File& images, std::function<void (bool)> done)
{
    client.readText (owner, fileName, [cache, images, done] (bool found, juce::String text, juce::String)
    {
        if (! found || text.isEmpty() || text == cache.loadFileAsString() || ! use (text, images))
        {
            if (done) done (false);
            return;
        }
        cache.replaceWithText (text);
        if (done) done (true);
    });
}

void edit (library::Client& client, const juce::File& cache, const juce::File& images, std::function<void (std::vector<Theme>&)> change,
           const juce::String& message, std::function<void (bool, juce::String)> done)
{
    client.ensureRepo ([&client, cache, images, change, message, done] (bool ok, juce::String error)
    {
        if (! ok) { done (false, error); return; }
        client.readText (client.me, fileName, [&client, cache, images, change, message, done] (bool found, juce::String text, juce::String sha)
        {
            auto list = found ? parse (text, images) : std::vector<Theme>();
            if (list.empty()) list = Theme::builtIns();
            change (list);
            if (list.empty()) { done (false, juce::String::fromUTF8 ("Tiene que quedar al menos uno.")); return; }
            const auto now = write (list, images);
            juce::MemoryBlock data (now.toRawUTF8(), now.getNumBytesAsUTF8());
            client.upload (fileName, data, sha, message, [cache, images, now, done] (bool ok2, juce::String, juce::String error2)
            {
                if (ok2)
                {
                    use (now, images);
                    cache.replaceWithText (now);
                }
                done (ok2, error2);
            });
        });
    });
}
} // namespace ss::factorythemes
