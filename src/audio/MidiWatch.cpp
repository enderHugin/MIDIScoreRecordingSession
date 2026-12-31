// MidiWatch.cpp
#include "MidiWatch.h"
#include <cstring>

#if JUCE_WINDOWS
 #ifndef NOMINMAX
  #define NOMINMAX
 #endif
 #include <windows.h>
 #include <dbt.h>
 #include <devpropdef.h>
 #include <cfgmgr32.h>
 #if defined (_MSC_VER)
  #pragma comment (lib, "cfgmgr32.lib")
 #endif
#endif

namespace ss
{
#if JUCE_WINDOWS
namespace
{
/** El del aparato: a sus demás puertos JUCE les pone -2, -3... detrás. */
bool samePath (const juce::String& identifier, const juce::String& path)
{
    if (! identifier.startsWithIgnoreCase (path)) return false;
    const auto rest = identifier.substring (path.length());
    return rest.isEmpty() || (rest.startsWithChar ('-') && rest.length() > 1 && rest.substring (1).containsOnly ("0123456789"));
}

/** Lo que se enchufa y puede traer puertos MIDI: los aparatos de sonido (un teclado MIDI por USB lo es) y los MIDI
    del sistema. Un disco, un ratón o una pantalla que se enciende, no. */
bool mayBringMidi (const GUID& c, const juce::String& path)
{
    static const GUID classes[] = {
        { 0x6994ad04, 0x93ef, 0x11d0, { 0xa3, 0xcc, 0x00, 0xa0, 0xc9, 0x22, 0x31, 0x96 } },   // KSCATEGORY_AUDIO
        { 0x65e8773d, 0x8f56, 0x11d0, { 0xa3, 0xb9, 0x00, 0xa0, 0xc9, 0x22, 0x31, 0x96 } },   // KSCATEGORY_CAPTURE
        { 0x65e8773e, 0x8f56, 0x11d0, { 0xa3, 0xb9, 0x00, 0xa0, 0xc9, 0x22, 0x31, 0x96 } },   // KSCATEGORY_RENDER
        { 0x504be32c, 0xccf6, 0x4d2c, { 0xb7, 0x3f, 0x6f, 0x8b, 0x37, 0x47, 0xe2, 0x2b } },   // DEVINTERFACE_MIDI_INPUT
        { 0x6dc23320, 0xab33, 0x4ce4, { 0x80, 0xd4, 0xbb, 0xb3, 0xeb, 0xbf, 0x28, 0x14 } } }; // DEVINTERFACE_MIDI_OUTPUT
    for (auto& known : classes)
        if (std::memcmp (&c, &known, sizeof (GUID)) == 0) return true;
    return path.containsIgnoreCase ("midi");
}

bool pathEnabled (const juce::String& path, bool& known)
{
    // DEVPKEY_DeviceInterface_Enabled
    static const DEVPROPKEY enabled = { { 0x026e516e, 0xb814, 0x414b, { 0x83, 0xcd, 0x85, 0x6d, 0x6f, 0xef, 0x48, 0x22 } }, 3 };
    DEVPROPTYPE type = 0;
    BYTE value[8] = {};
    ULONG size = sizeof (value);
    const auto result = CM_Get_Device_Interface_PropertyW (path.toWideCharPointer(), &enabled, &type, value, &size, 0);
    known = result == CR_SUCCESS || result == CR_NO_SUCH_DEVICE_INTERFACE;
    return result == CR_SUCCESS && value[0] != 0;
}
} // namespace

struct MidiWatch::Pimpl : private juce::Timer
{
    explicit Pimpl (std::function<void()> f) : changed (std::move (f))
    {
        auto* module = (HINSTANCE) juce::Process::getCurrentModuleInstanceHandle();
        WNDCLASSEXW wc = {};
        wc.cbSize = sizeof (wc);
        wc.lpfnWndProc = proc;
        wc.hInstance = module;
        wc.lpszClassName = L"MSRS_MidiWatch";
        RegisterClassExW (&wc);
        window = CreateWindowExW (0, L"MSRS_MidiWatch", L"", 0, 0, 0, 0, 0, nullptr, nullptr, module, nullptr);
        SetWindowLongPtrW (window, GWLP_USERDATA, (LONG_PTR) this);
        DEV_BROADCAST_DEVICEINTERFACE_W filter = {};
        filter.dbcc_size = sizeof (filter);
        filter.dbcc_devicetype = DBT_DEVTYP_DEVICEINTERFACE;
        notification = RegisterDeviceNotificationW (window, &filter, DEVICE_NOTIFY_WINDOW_HANDLE | DEVICE_NOTIFY_ALL_INTERFACE_CLASSES);
    }

    ~Pimpl() override
    {
        stopTimer();
        SetWindowLongPtrW (window, GWLP_USERDATA, 0);
        if (notification != nullptr) UnregisterDeviceNotification (notification);
        if (window != nullptr) DestroyWindow (window);
    }

    static LRESULT CALLBACK proc (HWND h, UINT message, WPARAM w, LPARAM l)
    {
        if (message == WM_DEVICECHANGE)
            if (auto* self = (Pimpl*) GetWindowLongPtrW (h, GWLP_USERDATA))
                self->deviceChange (w, l);
        return DefWindowProcW (h, message, w, l);
    }

    void deviceChange (WPARAM what, LPARAM l)
    {
        if (what != DBT_DEVICEARRIVAL && what != DBT_DEVICEREMOVECOMPLETE && what != DBT_DEVNODES_CHANGED)
            return;
        if (what == DBT_DEVICEREMOVECOMPLETE && l != 0)
            if (const auto* header = (const DEV_BROADCAST_HDR*) l; header->dbch_devicetype == DBT_DEVTYP_DEVICEINTERFACE)
                gone.addIfNotAlreadyThere (juce::String (((const DEV_BROADCAST_DEVICEINTERFACE_W*) l)->dbcc_name), true);
        if (what == DBT_DEVICEARRIVAL && l != 0)
            if (const auto* header = (const DEV_BROADCAST_HDR*) l; header->dbch_devicetype == DBT_DEVTYP_DEVICEINTERFACE)
            {
                const auto* device = (const DEV_BROADCAST_DEVICEINTERFACE_W*) l;
                if (mayBringMidi (device->dbcc_classguid, juce::String (device->dbcc_name)))
                {
                    arrival = juce::jmax ((juce::uint32) 1, juce::Time::getMillisecondCounter());
                    restarted = false;
                }
            }
        // (fuera de este mensaje: aquí no se puede cerrar nada). Enseguida, y unas cuantas veces más
        next = 0;
        startTimer (30);
    }

    void timerCallback() override
    {
        static constexpr int waits[] = { 300, 600, 1200, 2500, 5000, 8000 };
        if (next < juce::numElementsInArray (waits)) startTimer (waits[next++]);
        else                                         stopTimer();
        changed();
    }

    std::function<void()> changed;
    juce::StringArray gone;
    juce::uint32 arrival = 0;
    bool restarted = false;
    HWND window = nullptr;
    HDEVNOTIFY notification = nullptr;
    int next = 0;
};

MidiWatch::MidiWatch (std::function<void()> f) : pimpl (std::make_unique<Pimpl> (std::move (f))) {}

bool MidiWatch::isPresent (const juce::String& identifier)
{
    if (! identifier.startsWith ("\\\\?\\")) return true;
    bool known = false;
    if (pathEnabled (identifier, known) || ! known) return true;
    const auto number = identifier.fromLastOccurrenceOf ("-", false, false);
    if (number.isNotEmpty() && number.length() < 4 && number.containsOnly ("0123456789"))
        return pathEnabled (identifier.upToLastOccurrenceOf ("-", false, false), known) || ! known;
    return false;
}

bool MidiWatch::hasGone (const juce::String& identifier) const
{
    return std::any_of (pimpl->gone.begin(), pimpl->gone.end(), [&] (const auto& path) { return samePath (identifier, path); });
}

void MidiWatch::forgetGone() { pimpl->gone.clear(); }

bool MidiWatch::arrivalUnanswered (bool listChanged)
{
    if (listChanged || pimpl->arrival == 0)
    {
        pimpl->arrival = 0;
        return false;
    }
    if (pimpl->restarted || juce::Time::getMillisecondCounter() - pimpl->arrival < 1100)
        return false;
    pimpl->restarted = true;
    return true;
}
#else
struct MidiWatch::Pimpl {};
MidiWatch::MidiWatch (std::function<void()>) {}
bool MidiWatch::isPresent (const juce::String&) { return true; }
bool MidiWatch::hasGone (const juce::String&) const { return false; }
void MidiWatch::forgetGone() {}
bool MidiWatch::arrivalUnanswered (bool) { return false; }
#endif
MidiWatch::~MidiWatch() = default;
} // namespace ss
