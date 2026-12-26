// FactoryStart.h
#pragma once
#include "Library.h"

namespace ss::factorystart
{
/** Con qué empieza quien abre el programa por primera vez, qué SF2 es el de serie y las obras de ejemplo. Lo elige el
    dueño de lo de fábrica (FactoryFile), en un archivo de su espacio. */
constexpr const char* fileName = "inicio-de-fabrica.json";
constexpr const char* soundFontFolder = "de-fabrica"; // en su espacio

struct SoundFontFile
{
    juce::String name, path, sha;   // sin path: el que trae el programa (GeneralUser GS)
    juce::int64 size = 0;
    library::Entry entry() const;
};

struct Content
{
    juce::String theme;                     // uno de los de fábrica, por su nombre (vacío: el primero)
    juce::var shortcuts;                    // como atajos.json (nada: los del programa)
    std::vector<library::Entry> examples;   // dueño y ruta
    bool openFirstExample = false;          // quien empieza, con la primera a la vista
    SoundFontFile soundFont;
};
const Content& current();

void loadCached (const juce::File& cache);
void refresh (library::Client&, const juce::File& cache, std::function<void (bool changed)> done);
void edit (library::Client&, const juce::File& cache, std::function<void (Content&)> change, const juce::String& message,
           std::function<void (bool ok, juce::String error)> done);
} // namespace ss::factorystart
