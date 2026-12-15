// WindowOwner.cpp
#include "Style.h"
#if JUCE_WINDOWS
 #ifndef NOMINMAX
  #define NOMINMAX
 #endif
 #include <windows.h>
 #include <vector>
 #include <algorithm>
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

/** Las ventanas del programa que van por encima de la principal: las de escritorio que no son la
    principal, ni "siempre encima" (menús y avisos de JUCE), ni sombras u otras temporales. */
bool isAppWindow (juce::Component& c)
{
    if (&c == mainWindow.getComponent() || c.isAlwaysOnTop())
        return false;
    auto* peer = c.getPeer();
    return peer != nullptr
        && (peer->getStyleFlags() & (juce::ComponentPeer::windowIsTemporary | juce::ComponentPeer::windowIgnoresMouseClicks)) == 0;
}
std::vector<HWND> hiddenWithMain; // escondidas al minimizar la principal (vuelven al restaurarla)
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
    window.setAlwaysOnTop (false); // ni "siempre encima" (tapaba otras aplicaciones) ni "propiedad de" (JUCE la descolocaba): keepAbove
   #elif JUCE_WASM
    juce::ignoreUnused (window); // en la web, las ventanas ya van encima de la principal
   #else
    window.setAlwaysOnTop (true);
   #endif
}

void keepAboveMainWindow()
{
   #if JUCE_WINDOWS
    // Lo que haría Windows con ventanas "propiedad" de la principal, a mano (porque con propietario
    // JUCE calcula mal su posición: salían descentradas y con la sombra lejos):
    //  - cuando la principal está delante (activa), las del programa van encima de ella;
    //  - si se minimiza la principal, se esconden; al restaurarla, vuelven.
    if (mainWindow == nullptr) return;
    // Nunca con un botón del ratón pulsado (arrastrando una ventana, una nota...): mover ventanas
    // entonces puede hacer que se pierda el soltar, y la ventana se queda pegada al ratón
    if (juce::ModifierKeys::currentModifiers.isAnyMouseButtonDown()
        || (GetAsyncKeyState (VK_LBUTTON) & 0x8000) != 0 || (GetAsyncKeyState (VK_RBUTTON) & 0x8000) != 0)
        return;
    HWND main = handleOf (*mainWindow);
    if (main == nullptr) return;
    auto& desktop = juce::Desktop::getInstance();
    if (IsIconic (main))
    {
        for (int i = 0; i < desktop.getNumComponents(); ++i)
            if (auto* c = desktop.getComponent (i); c != nullptr && isAppWindow (*c))
                if (HWND w = handleOf (*c); w != nullptr && IsWindowVisible (w))
                {
                    ShowWindow (w, SW_HIDE);
                    hiddenWithMain.push_back (w);
                }
        return;
    }
    if (! hiddenWithMain.empty())
    {
        for (auto w : hiddenWithMain)
            if (IsWindow (w)) ShowWindow (w, SW_SHOWNA);
        hiddenWithMain.clear();
    }
    if (GetForegroundWindow() != main)
        return; // otra aplicación (o una ventana del programa) está delante: nada que hacer
    // ¿Alguna del programa ha quedado por debajo de la principal? Las de encima, de la principal hacia arriba
    std::vector<HWND> above;
    for (HWND w = GetWindow (main, GW_HWNDPREV); w != nullptr; w = GetWindow (w, GW_HWNDPREV))
        above.push_back (w);
    for (int i = 0; i < desktop.getNumComponents(); ++i) // de atrás adelante: el orden entre ellas se mantiene
        if (auto* c = desktop.getComponent (i); c != nullptr && isAppWindow (*c) && c->isVisible())
            if (HWND w = handleOf (*c); w != nullptr && std::find (above.begin(), above.end(), w) == above.end())
            {
                for (int j = i; j < desktop.getNumComponents(); ++j)
                    if (auto* d = desktop.getComponent (j); d != nullptr && isAppWindow (*d) && d->isVisible())
                        if (HWND h = handleOf (*d))
                            SetWindowPos (h, HWND_TOP, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE | SWP_NOOWNERZORDER);
                break;
            }
   #endif
}
} // namespace ss::style
