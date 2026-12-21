// WindowOwner.cpp
#include "Style.h"
#if JUCE_WINDOWS
 #ifndef NOMINMAX
  #define NOMINMAX
 #endif
 #include <windows.h>
 #include <vector>
 #include <algorithm>
#elif JUCE_LINUX
 #include <dlfcn.h>
 #include <map>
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
#elif JUCE_LINUX
/** En Linux (X11), lo que hace Windows con las ventanas «propiedad» de otra: WM_TRANSIENT_FOR. El gestor de
    ventanas deja cada ventana del programa encima de la principal (no de otras aplicaciones) y la minimiza
    y la restaura con ella. JUCE no lo pone: se pone aquí, con una conexión propia a X (libX11, la misma que
    usa JUCE, cargada al vuelo como hace él). */
struct X11
{
    void* display = nullptr;
    int (*setTransientForHint) (void*, unsigned long, unsigned long) = nullptr;
    int (*flush) (void*) = nullptr;
    X11()
    {
        if (auto* lib = dlopen ("libX11.so.6", RTLD_LAZY | RTLD_LOCAL))
        {
            auto openDisplay = (void* (*) (const char*)) dlsym (lib, "XOpenDisplay");
            setTransientForHint = (int (*) (void*, unsigned long, unsigned long)) dlsym (lib, "XSetTransientForHint");
            flush = (int (*) (void*)) dlsym (lib, "XFlush");
            if (openDisplay != nullptr && setTransientForHint != nullptr && flush != nullptr)
                display = openDisplay (nullptr);
        }
    }
};
X11& x11()
{
    static X11 x;
    return x;
}
unsigned long windowId (juce::Component& c)
{
    auto* peer = c.getPeer();
    return peer != nullptr ? (unsigned long) (juce::pointer_sized_uint) peer->getNativeHandle() : 0;
}
std::map<unsigned long, unsigned long> transientOf; // ventana → principal de la que ya cuelga

/** Que cuelgue de la principal. false si no se puede (sin X, o aún sin ventana principal). */
bool makeTransient (juce::Component& window)
{
    if (mainWindow == nullptr || &window == mainWindow.getComponent())
        return false;
    auto& x = x11();
    const auto child = windowId (window), parent = windowId (*mainWindow);
    if (x.display == nullptr || child == 0 || parent == 0)
        return false;
    if (auto it = transientOf.find (child); it == transientOf.end() || it->second != parent)
    {
        x.setTransientForHint (x.display, child, parent);
        x.flush (x.display);
        transientOf[child] = parent;
    }
    return true;
}
#endif
} // namespace

void setMainWindow (juce::Component* window)
{
    mainWindow = window;
}

void keepOnScreen (juce::Component& window)
{
    const auto* display = juce::Desktop::getInstance().getDisplays().getDisplayForRect (window.getScreenBounds());
    if (display == nullptr)
        return;
    const auto area = display->userArea;
    auto b = window.getBounds();
    b.setSize (juce::jmin (b.getWidth(), area.getWidth()), juce::jmin (b.getHeight(), area.getHeight()));
    b.setPosition (juce::jlimit (area.getX(), area.getRight() - b.getWidth(), b.getX()),
                   juce::jlimit (area.getY(), area.getBottom() - b.getHeight(), b.getY()));
    if (b != window.getBounds())
        window.setBounds (b);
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
   #elif JUCE_LINUX
    // Colgada de la principal (encima de ella, no de otras aplicaciones; se minimiza con ella). Si aún no
    // se puede (sin ventana principal todavía), «siempre encima» hasta que keepAboveMainWindow la cuelgue
    window.setAlwaysOnTop (! makeTransient (window));
   #else
    window.setAlwaysOnTop (true);
   #endif
}

void keepAboveMainWindow()
{
   #if JUCE_LINUX
    // Todas las ventanas del programa (paleta, diálogos, avisos...), colgadas de la principal; también las
    // que JUCE vuelve a crear (al cambiar el tema) o que nacieron «siempre encima»
    if (mainWindow == nullptr || juce::ModifierKeys::currentModifiers.isAnyMouseButtonDown())
        return;
    auto& desktop = juce::Desktop::getInstance();
    for (int i = 0; i < desktop.getNumComponents(); ++i)
        if (auto* c = desktop.getComponent (i); c != nullptr && c != mainWindow.getComponent() && c->isVisible())
            if (auto* peer = c->getPeer(); peer != nullptr
                && (peer->getStyleFlags() & (juce::ComponentPeer::windowIsTemporary | juce::ComponentPeer::windowIgnoresMouseClicks)) == 0)
                if (makeTransient (*c) && c->isAlwaysOnTop())
                    c->setAlwaysOnTop (false);
   #endif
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
