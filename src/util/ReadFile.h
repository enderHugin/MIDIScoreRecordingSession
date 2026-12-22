// ReadFile.h
#pragma once
#include <juce_core/juce_core.h>
#if JUCE_WASM
 #include <emscripten.h>
#endif

namespace ss
{
/** El archivo entero, de una vez. En el navegador, File::loadFileAsData va de poco en poco y, desde otro hilo, cada
    trocito se pide al hilo principal y espera su turno: una foto de 2 MB tardaba segundos. Así es una sola petición. */
inline bool readWholeFile (const juce::File& file, juce::MemoryBlock& data)
{
   #if JUCE_WASM
    const auto size = file.getSize();
    if (size <= 0 || size > 0x7fffffff)
        return file.loadFileAsData (data);
    data.setSize ((size_t) size, false);
    const int got = MAIN_THREAD_EM_ASM_INT ({
        try {
            const s = Module.FS.open (UTF8ToString ($0), 'r');
            const n = Module.FS.read (s, HEAPU8, $1, $2, 0);
            Module.FS.close (s);
            return n;
        } catch (e) { return -1; }
    }, file.getFullPathName().toRawUTF8(), data.getData(), (int) size);
    return got == (int) size;
   #else
    return file.loadFileAsData (data);
   #endif
}
} // namespace ss
