// WebDownload.h
#pragma once
#include <juce_core/juce_core.h>
#include <functional>

namespace ss::web
{
/** Descarga un archivo de la página publicada del programa (p. ej. "dl/sonidos/x.sf2") y lo deja
    en 'dest'. En la web, de la misma página; en el escritorio, de la dirección con la que se
    instaló (install_info.json) o la de siempre. progress (0-1) y done(ok) llegan en el hilo de
    mensajes. */
bool download (const juce::String& sitePath, const juce::File& dest,
               std::function<void (double)> progress, std::function<void (bool)> done);
} // namespace ss::web
