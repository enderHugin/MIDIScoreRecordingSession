// PluginKeys.cpp
#include "PluginKeys.h"
#if JUCE_WINDOWS
 #ifndef NOMINMAX
  #define NOMINMAX
 #endif
 #include <windows.h>
#endif

namespace ss::pluginkeys
{
#if JUCE_WINDOWS
namespace
{
struct Watched
{
    juce::Component::SafePointer<juce::DocumentWindow> window;
    std::function<void()> onSpace;
    bool typing = false;     // se está escribiendo dentro del plugin
    bool spaceTaken = false; // Espacio ya se ha usado aquí: el soltarla tampoco es para el plugin
};
std::vector<std::shared_ptr<Watched>> all;
HHOOK hook = nullptr;

HWND frameOf (const Watched& w)
{
    auto* peer = w.window != nullptr ? w.window->getPeer() : nullptr;
    return peer != nullptr ? static_cast<HWND> (peer->getNativeHandle()) : nullptr;
}

/** ¿Hay un campo de texto con el teclado? (los de Windows, o cualquiera que enseñe su cursor) */
bool textFieldFocused()
{
    GUITHREADINFO info {};
    info.cbSize = sizeof (info);
    if (GetGUIThreadInfo (GetCurrentThreadId(), &info) && info.hwndCaret != nullptr)
        return true;
    wchar_t name[64] = {};
    if (auto focus = GetFocus(); focus != nullptr && GetClassNameW (focus, name, 63) > 0)
        return juce::String (name).startsWithIgnoreCase ("Edit") || juce::String (name).startsWithIgnoreCase ("RichEdit");
    return false;
}

void look (MSG& m)
{
    const bool key = m.message == WM_KEYDOWN || m.message == WM_KEYUP || m.message == WM_CHAR;
    const bool click = m.message == WM_LBUTTONDOWN || m.message == WM_RBUTTONDOWN;
    if ((! key && ! click) || m.hwnd == nullptr)
        return;
    const auto root = GetAncestor (m.hwnd, GA_ROOT);
    for (auto& w : all)
    {
        const auto frame = frameOf (*w);
        if (frame == nullptr || frame != root)
            continue;
        if (click) { w->typing = false; return; }
        if (m.hwnd == frame)
            return; // la ventana es de JUCE: esa tecla ya llega sola
        const bool withOthers = (GetKeyState (VK_CONTROL) & 0x8000) != 0 || (GetKeyState (VK_MENU) & 0x8000) != 0 || (GetKeyState (VK_SHIFT) & 0x8000) != 0;
        if (m.message == WM_CHAR)
        {
            if (m.wParam > 32 && m.wParam != 127) w->typing = true;
            return;
        }
        if (m.wParam == VK_SPACE && ! withOthers)
        {
            if (m.message == WM_KEYUP)
            {
                if (std::exchange (w->spaceTaken, false)) m.message = WM_NULL;
                return;
            }
            if (w->typing || textFieldFocused())
                return;
            const bool repeat = (m.lParam & (1 << 30)) != 0;
            w->spaceTaken = true;
            m.message = WM_NULL; // (para el plugin, no ha pasado nada)
            if (! repeat)
                juce::MessageManager::callAsync ([keep = w] { if (keep->window != nullptr && keep->onSpace) keep->onSpace(); });
            return;
        }
        if (m.message == WM_KEYDOWN && (m.wParam == VK_RETURN || m.wParam == VK_TAB))
            w->typing = false;
        if (m.message == WM_KEYDOWN && m.wParam == VK_ESCAPE)
        {
            // El plugin la recibe (y deja el campo como estaba); después, el teclado vuelve a la ventana
            w->typing = false;
            juce::MessageManager::callAsync ([keep = w] { if (const auto f = frameOf (*keep); f != nullptr) SetFocus (f); });
        }
        return;
    }
}

LRESULT CALLBACK onMessage (int code, WPARAM removed, LPARAM data)
{
    if (code == HC_ACTION && removed == PM_REMOVE && data != 0)
        look (*reinterpret_cast<MSG*> (data));
    return CallNextHookEx (hook, code, removed, data);
}
} // namespace

void watch (juce::DocumentWindow& window, std::function<void()> onSpace)
{
    forget (window);
    auto w = std::make_shared<Watched>();
    w->window = &window;
    w->onSpace = std::move (onSpace);
    all.push_back (std::move (w));
    if (hook == nullptr)
        hook = SetWindowsHookExW (WH_GETMESSAGE, onMessage, nullptr, GetCurrentThreadId());
}

void forget (juce::DocumentWindow& window)
{
    all.erase (std::remove_if (all.begin(), all.end(), [&window] (const auto& w) { return w->window == nullptr || w->window == &window; }), all.end());
    if (all.empty() && hook != nullptr)
    {
        UnhookWindowsHookEx (hook);
        hook = nullptr;
    }
}
#else
void watch (juce::DocumentWindow&, std::function<void()>) {}
void forget (juce::DocumentWindow&) {}
#endif
} // namespace ss::pluginkeys
