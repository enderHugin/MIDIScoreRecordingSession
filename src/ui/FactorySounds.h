// FactorySounds.h
#pragma once
#include "../audio/Dx7Synth.h"
#include "../audio/GmMap.h"
#include "Library.h"

namespace ss::factorysounds
{
/** Los sonidos de fábrica, como los temas (FactoryThemes): su dueño los guarda en un archivo de su espacio público y todos
    los programas lo miran al arrancar. Lo que no lleve el archivo, el de este programa. Escribirlo, solo puede quien tenga
    la cuenta: lo decide GitHub. */
constexpr const char* fileName = "sonidos-de-fabrica.json";

struct Content
{
    std::vector<SynthPatch> fm;                   // los sonidos FM (vacío: los del programa)
    std::map<int, SynthPatch> gm;                 // el mapa General MIDI del set OPL: solo los cambiados
    std::map<int, gmmap::DrumRecipe> drums;       // y los golpes de batería cambiados
    std::vector<dx7bank::Bank> fm6;               // los bancos de FM de seis operadores (vacío: el del programa)
};
const Content& current();

void loadCached (const juce::File& cache);
void refresh (library::Client&, const juce::File& cache, std::function<void (bool changed)> done);
void edit (library::Client&, const juce::File& cache, std::function<void (Content&)> change, const juce::String& message,
           std::function<void (bool ok, juce::String error)> done);
} // namespace ss::factorysounds
