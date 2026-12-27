// PluginKeys.h
#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include <functional>

namespace ss::pluginkeys
{
/** Las teclas en la ventana de un plugin. Mientras el teclado lo tiene lo de dentro (una ventana suya, que no pasa por
    JUCE), Espacio no llegaba aquí. Con esto, en Windows:
     - Espacio es del programa (reproducir / parar), salvo que se esté escribiendo en un campo del plugin;
     - Esc sale de ese campo y devuelve el teclado a la ventana (y a partir de ahí, otro Esc la cierra).
    «Escribiendo»: un campo de texto de Windows, uno con cursor, o cuando se acaba de teclear algo que no es Espacio
    (hasta Intro, Esc, Tab o un clic). En los demás sistemas no hace nada. */
void watch (juce::DocumentWindow& window, std::function<void()> onSpace);
void forget (juce::DocumentWindow& window);
} // namespace ss::pluginkeys
