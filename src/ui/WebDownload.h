// WebDownload.h
#pragma once
#include <juce_core/juce_core.h>
#include <functional>

namespace ss::web
{
/** Descarga un archivo de la página publicada del programa (p. ej. "dl/sonidos/x.sf2"; o una dirección entera) y lo deja
    en 'dest'. En la web, de la misma página; en el escritorio, de la dirección con la que se
    instaló (install_info.json) o la de siempre. progress (0-1) y done(ok) llegan en el hilo de
    mensajes. */
bool download (const juce::String& sitePath, const juce::File& dest,
               std::function<void (double)> progress, std::function<void (bool)> done);
#if JUCE_WASM
/** Un archivo grande de la página, a memoria (de malloc: es de quien lo recibe), guardado en la caché del navegador:
    la siguiente vez no se baja. No pasa por el disco de la aplicación, que se lee entero al arrancar; si estaba ahí de
    versiones anteriores ('oldPath'), se lleva a la caché. progress (0-1) solo si hay que bajarlo. */
void fetchCached (const juce::String& sitePath, const juce::String& oldPath, std::function<void (double)> progress,
                  std::function<void (void* data, int size)> done); // data: nullptr si no se pudo
#endif
} // namespace ss::web
