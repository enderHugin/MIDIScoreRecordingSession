// FactoryFile.h
#pragma once
#include "FactoryThemes.h"
#include "Library.h"

namespace ss
{
/** Un archivo de lo de fábrica, en el espacio público de su dueño: leerlo lo hacen todos; escribirlo, solo su cuenta. */
class FactoryFile
{
public:
    explicit FactoryFile (const char* fileName) : name (fileName) {}

    /** El de ahora, si es distinto del guardado en 'cache'. use: false si no se entiende (y no se guarda). done siempre. */
    void refresh (library::Client& client, const juce::File& cache, std::function<bool (const juce::String&)> use, std::function<void (bool changed)> done)
    {
        client.readText (factorythemes::owner, name, [cache, use, done] (bool found, juce::String text, juce::String)
        {
            const bool changed = found && text.isNotEmpty() && text != cache.loadFileAsString() && use (text);
            if (changed) cache.replaceWithText (text);
            if (done) done (changed);
        });
    }

    /** rewrite: del texto que hay ahora allí (vacío si no hay) al nuevo; devuelve un error, o nada. */
    using Rewrite = std::function<juce::String (const juce::String& now, juce::String& next)>;
    void edit (library::Client& client, const juce::File& cache, Rewrite rewrite, std::function<bool (const juce::String&)> use,
               const juce::String& message, std::function<void (bool ok, juce::String error)> done)
    {
        if (! client.me.equalsIgnoreCase (factorythemes::owner))
        {
            done (false, juce::String::fromUTF8 ("Solo lo puede cambiar la cuenta de ") + factorythemes::owner + ".");
            return;
        }
        auto save = [this, &client, cache, rewrite, use, message, done] (bool found, juce::String text, juce::String sha)
        {
            juce::String next;
            if (const auto error = rewrite (found ? text : juce::String(), next); error.isNotEmpty())
            {
                done (false, error);
                return;
            }
            client.upload (name, juce::MemoryBlock (next.toRawUTF8(), next.getNumBytesAsUTF8()), sha, message,
                           [this, cache, use, next, done] (bool ok, juce::String newSha, juce::String error)
            {
                if (ok)
                {
                    savedText = next;
                    savedSha = newSha;
                    savedAt = juce::Time::getMillisecondCounter();
                    use (next);
                    cache.replaceWithText (next);
                }
                done (ok, error);
            });
        };
        // GitHub tarda un poco en dar lo último que se guardó, y dos cambios seguidos se pisaban: se parte de lo de aquí
        if (savedSha.isNotEmpty() && juce::Time::getMillisecondCounter() - savedAt < 120000)
        {
            save (true, savedText, savedSha);
            return;
        }
        client.ensureRepo ([this, &client, save, done] (bool ok, juce::String error)
        {
            if (! ok) { done (false, error); return; }
            client.readText (client.me, name, save);
        });
    }

private:
    const char* name;
    juce::String savedText, savedSha;
    juce::uint32 savedAt = 0;
};
} // namespace ss
