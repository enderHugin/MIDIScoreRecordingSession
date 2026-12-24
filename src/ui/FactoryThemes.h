// FactoryThemes.h
#pragma once
#include "Library.h"
#include "Theme.h"

namespace ss::factorythemes
{
/** Los temas de fábrica se pueden cambiar sin sacar otra versión del programa: su dueño los guarda en un archivo de su
    espacio público (temas-de-fabrica.json, con las imágenes dentro) y todos los programas lo miran al arrancar. Sin él
    (o sin red), los que trae el programa. Escribirlo, solo puede quien tenga la cuenta: lo decide GitHub. */
constexpr const char* owner = "enderHugin";
constexpr const char* fileName = "temas-de-fabrica.json";

/** Los de la última vez que se miró (al arrancar, sin esperar a la red). */
void loadCached (const juce::File& cache, const juce::File& images);
/** Mirar si han cambiado. changed: si ahora son otros. */
void refresh (library::Client&, const juce::File& cache, const juce::File& images, std::function<void (bool changed)> done);
/** El dueño los cambia: sobre los que haya ahora en su espacio (por si los cambió desde otro aparato). */
void edit (library::Client&, const juce::File& cache, const juce::File& images, std::function<void (std::vector<Theme>&)> change,
           const juce::String& message, std::function<void (bool ok, juce::String error)> done);
} // namespace ss::factorythemes
