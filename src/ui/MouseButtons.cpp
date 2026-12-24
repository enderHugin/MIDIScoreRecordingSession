// MouseButtons.cpp
// Los botones laterales del ratón (atrás y adelante): JUCE no los da. En Windows se recogen del sistema, solo
// mientras el ratón está sobre una ventana del programa.
#include "MainComponent.h"
#if JUCE_WINDOWS
 #ifndef NOMINMAX
  #define NOMINMAX
 #endif
 #include <windows.h>
#endif

namespace ss
{
#if JUCE_WINDOWS
namespace
{
HHOOK hook = nullptr;
LRESULT CALLBACK onMouse (int code, WPARAM message, LPARAM data)
{
    if (code == HC_ACTION && (message == WM_XBUTTONDOWN || message == WM_NCXBUTTONDOWN))
    {
        const auto* info = reinterpret_cast<const MOUSEHOOKSTRUCTEX*> (data);
        const int button = HIWORD (info->mouseData) == XBUTTON1 ? mousekeys::Back : mousekeys::Forward;
        juce::MessageManager::callAsync ([button] { if (extraMouseButton) extraMouseButton (button); });
    }
    return CallNextHookEx (hook, code, message, data);
}
} // namespace

struct MainComponent::ExtraButtons
{
    ExtraButtons() { if (hook == nullptr) hook = SetWindowsHookExW (WH_MOUSE, onMouse, nullptr, GetCurrentThreadId()); }
    ~ExtraButtons() { if (hook != nullptr) UnhookWindowsHookEx (hook); hook = nullptr; }
};
#else
struct MainComponent::ExtraButtons {};
#endif

void MainComponent::listenToExtraButtons (bool on)
{
    extraButtons = on ? std::make_shared<ExtraButtons>() : nullptr;
    if (on)
        extraMouseButton = [this] (int code)
        {
            if (juce::Component::getCurrentlyModalComponent() == nullptr)
                runMouseShortcut (code, juce::ModifierKeys::getCurrentModifiersRealtime());
        };
    else
        extraMouseButton = nullptr;
}
} // namespace ss
