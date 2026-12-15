// WindowOwner.cpp
#include "Style.h"
#if JUCE_WINDOWS
 #ifndef NOMINMAX
  #define NOMINMAX
 #endif
 #include <windows.h>
#endif

namespace ss::style
{
namespace
{
juce::Component::SafePointer<juce::Component> mainWindow;

#if JUCE_WINDOWS
HWND handleOf (juce::Component& c)
{
    auto* peer = c.getPeer();
    return peer != nullptr ? (HWND) peer->getNativeHandle() : nullptr;
}

/** En Windows, una ventana "propiedad" de otra va siempre por encima de ella (y se minimiza con ella),
    pero no por encima de las demás aplicaciones, que es lo que hacía "siempre encima". */
void own (juce::Component& c)
{
    if (mainWindow == nullptr || &c == mainWindow.getComponent())
        return;
    HWND owner = handleOf (*mainWindow), w = handleOf (c);
    if (owner == nullptr || w == nullptr || w == owner)
        return;
    if ((HWND) GetWindowLongPtr (w, GWLP_HWNDPARENT) != owner && (GetWindowLongPtr (w, GWL_STYLE) & WS_CHILD) == 0)
        SetWindowLongPtr (w, GWLP_HWNDPARENT, (LONG_PTR) owner);
}
#endif
} // namespace

void setMainWindow (juce::Component* window)
{
    mainWindow = window;
}

void floatAbove (juce::Component& window)
{
    // Delante de todo lo del programa, también de otra ventana que bloquee (la de temas, al abrir
    // desde ella la biblioteca). Se hace después: al crear la ventana, JUCE ya la puso delante y,
    // como aún no bloqueaba, devolvió delante a la que bloqueaba. Al llegar aquí ya bloquea ella.
    juce::MessageManager::callAsync ([safe = juce::Component::SafePointer<juce::Component> (&window)]
    {
        if (safe != nullptr && safe->isShowing())
            safe->toFront (true);
    });
   #if JUCE_WINDOWS
    window.setAlwaysOnTop (false);
    own (window);
   #elif JUCE_WASM
    juce::ignoreUnused (window); // en la web, las ventanas ya van encima de la principal
   #else
    window.setAlwaysOnTop (true);
   #endif
}

void ownAllWindows()
{
   #if JUCE_WINDOWS
    auto& desktop = juce::Desktop::getInstance();
    for (int i = desktop.getNumComponents(); --i >= 0;)
        if (auto* c = desktop.getComponent (i); c != nullptr && ! c->isAlwaysOnTop()) // menús y avisos de JUCE: como son
        {
            // Las sombras de las ventanas (y otras temporales de JUCE) se quedan como están: tienen
            // su propio sitio respecto a su ventana, y al hacerlas de la principal se descolocaban
            if (auto* peer = c->getPeer(); peer != nullptr
                && (peer->getStyleFlags() & (juce::ComponentPeer::windowIsTemporary | juce::ComponentPeer::windowIgnoresMouseClicks)) != 0)
                continue;
            own (*c);
        }
   #endif
}
} // namespace ss::style
