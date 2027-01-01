// Store.cpp
#include "Store.h"

#if JUCE_WINDOWS
 #ifndef NOMINMAX
  #define NOMINMAX
 #endif
 #include <windows.h>
#endif

namespace ss
{
namespace store
{
namespace
{
juce::String findPackage()
{
   #if JUCE_WINDOWS
    // GetCurrentPackageFullName (kernel32): sin paquete contesta APPMODEL_ERROR_NO_PACKAGE. Se busca por
    // nombre para no depender de la versión de las cabeceras de Windows con que se compile.
    using Fn = LONG (WINAPI*) (UINT32*, PWSTR);
    if (const auto kernel = GetModuleHandleW (L"kernel32.dll"))
        if (const auto fn = reinterpret_cast<Fn> (reinterpret_cast<void*> (GetProcAddress (kernel, "GetCurrentPackageFullName"))))
        {
            UINT32 length = 0;
            if (fn (&length, nullptr) == ERROR_INSUFFICIENT_BUFFER && length > 0)
            {
                juce::HeapBlock<wchar_t> name ((size_t) length + 1, true);
                if (fn (&length, name.get()) == ERROR_SUCCESS)
                    return juce::String (name.get());
            }
        }
   #endif
    return {};
}

const juce::String& found()
{
    static const juce::String name = findPackage();
    return name;
}
} // namespace

juce::String packageName() { return found(); }

bool packaged()
{
   #if JUCE_WASM
    return false;
   #else
    // Además de la identidad que da Windows, el paquete lleva un archivo «store.txt» junto al programa (la misma
    // marca que usan los demás programas de enderHugin): con cualquiera de las dos cosas, es la versión de la tienda.
    static const bool marked = juce::File::getSpecialLocation (juce::File::currentExecutableFile).getSiblingFile ("store.txt").existsAsFile();
    static const bool forced = juce::SystemStats::getEnvironmentVariable ("MSRS_TIENDA", {}) == "1";
    return forced || marked || found().isNotEmpty();
   #endif
}
} // namespace store
} // namespace ss
