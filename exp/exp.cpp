// exp.cpp
// ¿Se entera un programa en marcha de que aparece un aparato MIDI? WinMM y WinRT, con y sin entradas abiertas
#include <winrt/Windows.Foundation.h>
#include <winrt/Windows.Foundation.Collections.h>
#include <winrt/Windows.Devices.Enumeration.h>
#include <winrt/Windows.Devices.Midi.h>
#include <windows.h>
#include <mmsystem.h>
#include <mmddk.h>
#include <cstdio>
#include <string>
#include <vector>
#include <map>
using namespace winrt;
static ULONGLONG t0;
static double now() { return (GetTickCount64() - t0) / 1000.0; }
#define LOG(...) do { printf ("%7.2f  ", now()); printf (__VA_ARGS__); printf ("\n"); fflush (stdout); } while (0)

static int port (const wchar_t* name, int secs, bool notes)
{
    auto dll = LoadLibraryW (L"teVirtualMIDI64.dll");
    if (! dll) dll = LoadLibraryW (L"teVirtualMIDI.dll");
    if (! dll) { printf ("sin teVirtualMIDI: %lu\n", GetLastError()); return 1; }
    auto create = (void* (CALLBACK*) (LPCWSTR, void*, DWORD_PTR, DWORD, DWORD)) GetProcAddress (dll, "virtualMIDICreatePortEx2");
    auto send   = (BOOL (CALLBACK*) (void*, LPBYTE, DWORD)) GetProcAddress (dll, "virtualMIDISendData");
    void* p = create (name, nullptr, 0, 65535, 1 | 2 | 4 | 8);
    if (! p) { printf ("puerto no creado: %lu\n", GetLastError()); return 1; }
    for (int i = 0; i < secs * 4; ++i)
    {
        Sleep (250);
        if (notes) { BYTE m[3] = { (BYTE) (i % 2 ? 0x80 : 0x90), (BYTE) (60 + wcslen (name) % 12), 90 }; send (p, m, 3); }
    }
    return 0;
}
static HANDLE startPort (const wchar_t* name)
{
    wchar_t exe[MAX_PATH]; GetModuleFileNameW (nullptr, exe, MAX_PATH);
    std::wstring cmd = L"\"" + std::wstring (exe) + L"\" port \"" + name + L"\" 300 notes";
    STARTUPINFOW si { sizeof (si) }; PROCESS_INFORMATION pi {};
    CreateProcessW (nullptr, cmd.data(), nullptr, nullptr, TRUE, 0, nullptr, nullptr, &si, &pi);
    CloseHandle (pi.hThread);
    return pi.hProcess;
}
static LRESULT CALLBACK proc (HWND h, UINT m, WPARAM w, LPARAM l)
{
    if (m == WM_DEVICECHANGE) LOG ("   WM_DEVICECHANGE %04x", (unsigned) w);
    return DefWindowProcW (h, m, w, l);
}
static void pump() { MSG m; while (PeekMessageW (&m, nullptr, 0, 0, PM_REMOVE)) { TranslateMessage (&m); DispatchMessageW (&m); } }

static std::vector<std::pair<std::wstring, std::wstring>> mm()
{
    std::vector<std::pair<std::wstring, std::wstring>> r;
    for (UINT i = 0; i < midiInGetNumDevs(); ++i)
    {
        MIDIINCAPSW c {}; midiInGetDevCapsW (i, &c, sizeof (c));
        ULONG size = 0; wchar_t id[512] {};
        const auto a = midiInMessage ((HMIDIIN) (UINT_PTR) i, DRV_QUERYDEVICEINTERFACESIZE, (DWORD_PTR) &size, 0);
        const auto b = midiInMessage ((HMIDIIN) (UINT_PTR) i, DRV_QUERYDEVICEINTERFACE, (DWORD_PTR) id, sizeof (id));
        r.push_back ({ c.szPname, a || b ? L"(sin id " + std::to_wstring (a) + L"," + std::to_wstring (b) + L")" : id });
    }
    return r;
}
static std::vector<std::pair<std::wstring, std::wstring>> rt()
{
    std::vector<std::pair<std::wstring, std::wstring>> r;
    auto sel = Windows::Devices::Midi::MidiInPort::GetDeviceSelector();
    for (auto d : Windows::Devices::Enumeration::DeviceInformation::FindAllAsync (sel).get())
        r.push_back ({ d.Name().c_str(), d.Id().c_str() });
    return r;
}
static void show (const char* what)
{
    for (auto& d : mm()) LOG ("  %s  mm: %ls  %ls", what, d.first.c_str(), d.second.c_str());
    std::thread ([&] { for (auto& d : rt()) LOG ("  %s  rt: %ls  %ls", what, d.first.c_str(), d.second.c_str()); }).join();
}
// Espera a que WinMM y WinRT digan ese número de entradas
static void waitFor (const char* what, size_t n, double secs)
{
    const double from = now(); double seenMm = -1, seenRt = -1;
    int k = 0;
    while (now() - from < secs && (seenMm < 0 || seenRt < 0))
    {
        pump();
        if (seenMm < 0 && midiInGetNumDevs() == n) seenMm = now() - from;
        if (seenRt < 0 && k++ % 5 == 0) { size_t c = 0; std::thread ([&] { c = rt().size(); }).join(); if (c == n) seenRt = now() - from; }
        Sleep (40);
    }
    LOG ("%s: WinMM %.2f s, WinRT %.2f s (-1: no se entera en %.0f s; WinMM dice %u)", what, seenMm, seenRt, secs, midiInGetNumDevs());
}
static int got = 0;
static void CALLBACK in (HMIDIIN, UINT m, DWORD_PTR, DWORD_PTR, DWORD_PTR) { if (m == MIM_DATA) ++got; }
static HMIDIIN open (const wchar_t* name)
{
    auto l = mm();
    for (UINT i = 0; i < l.size(); ++i)
        if (l[i].first == name)
        {
            HMIDIIN h {}; const auto e = midiInOpen (&h, i, (DWORD_PTR) in, 0, CALLBACK_FUNCTION);
            LOG ("  abrir %ls por WinMM: %u", name, e);
            if (e) return nullptr;
            midiInStart (h); return h;
        }
    LOG ("  abrir %ls: no está", name);
    return nullptr;
}
static void hears (const char* what) { got = 0; for (int i = 0; i < 30; ++i) { pump(); Sleep (50); } LOG ("  %s: llegan %d mensajes en 1,5 s", what, got); }
static void rtOpen (const wchar_t* name)
{
    std::thread ([&]
    {
        for (auto& d : rt())
            if (d.first.find (name) != std::wstring::npos)
            {
                try
                {
                    auto p = Windows::Devices::Midi::MidiInPort::FromIdAsync (d.second).get();
                    int n = 0; if (p) p.MessageReceived ([&n] (auto&&, auto&&) { ++n; });
                    Sleep (1500);
                    LOG ("  abrir %ls por WinRT: %s, %d mensajes", name, p ? "sí" : "no", n);
                    if (p) p.Close();
                }
                catch (hresult_error const& e) { LOG ("  WinRT: %ls", e.message().c_str()); }
            }
    }).join();
}
static void stop (HANDLE& p) { TerminateProcess (p, 0); WaitForSingleObject (p, 5000); CloseHandle (p); p = nullptr; }

int wmain (int argc, wchar_t** argv)
{
    t0 = GetTickCount64();
    CO_MTA_USAGE_COOKIE cookie {}; CoIncrementMTAUsage (&cookie);
    if (argc > 3 && std::wstring (argv[1]) == L"port") return port (argv[2], _wtoi (argv[3]), argc > 4);
    WNDCLASSW wc {}; wc.lpfnWndProc = proc; wc.lpszClassName = L"exp"; wc.hInstance = GetModuleHandle (nullptr); RegisterClassW (&wc);
    CreateWindowW (L"exp", L"exp", 0, 0, 0, 0, 0, nullptr, nullptr, wc.hInstance, nullptr);
    const auto base = midiInGetNumDevs();
    LOG ("al empezar: %u entradas", base); show ("inicio");
    auto a = startPort (L"SMK25"); waitFor ("aparece A, sin nada abierto", base + 1, 15); show ("con A");
    auto h = open (L"SMK25"); hears ("A abierto");
    rtOpen (L"SMK25"); // ¿los dos a la vez?
    auto b = startPort (L"SMK25 B"); waitFor ("aparece B, con A abierto", base + 2, 15); show ("con A y B");
    auto h2 = open (L"SMK25 B"); hears ("A y B abiertos");
    stop (b); waitFor ("se va B, abierto", base + 1, 15);
    b = startPort (L"SMK25 B"); waitFor ("vuelve B, sin cerrar el de antes", base + 2, 15);
    if (h2) { LOG ("  cerrar B: %u", midiInReset (h2)); LOG ("  cerrar B: %u", midiInClose (h2)); }
    h2 = open (L"SMK25 B"); hears ("A y B, B vuelto a abrir");
    stop (a); waitFor ("se va A, abierto", base + 1, 15);
    a = startPort (L"SMK25"); waitFor ("vuelve A, sin cerrar el de antes", base + 2, 15); show ("fin");
    if (h) { midiInReset (h); LOG ("  cerrar A: %u", midiInClose (h)); }
    h = open (L"SMK25"); hears ("A vuelto a abrir");
    stop (a); stop (b);
    return 0;
}
