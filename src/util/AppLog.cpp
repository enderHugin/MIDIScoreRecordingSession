// AppLog.cpp
#include "AppLog.h"
#include <juce_events/juce_events.h>
#include <atomic>
#include <thread>

#if JUCE_WINDOWS
 #ifndef NOMINMAX
  #define NOMINMAX
 #endif
 #include <windows.h>
 #include <dbghelp.h>
 #pragma comment (lib, "dbghelp.lib")
#endif

namespace ss::applog
{
namespace
{
juce::CriticalSection lock;
juce::File logFile;
std::unique_ptr<juce::FileOutputStream> out;
juce::String doingNow;                          // bajo 'lock'
std::atomic<juce::int64> lastAlive { 0 };
std::atomic<bool> running { false };
std::thread watchdog;
#if JUCE_WINDOWS
HANDLE mainThread = nullptr;
#endif

juce::String stamp()
{
    const auto t = juce::Time::getCurrentTime();
    return t.formatted ("%Y-%m-%d %H:%M:%S.") + juce::String (t.getMilliseconds()).paddedLeft ('0', 3);
}

juce::String threadName()
{
    if (juce::MessageManager::getInstanceWithoutCreating() != nullptr
        && juce::MessageManager::getInstanceWithoutCreating()->isThisTheMessageThread())
        return "ventana";
    auto n = juce::Thread::getCurrentThread() != nullptr ? juce::Thread::getCurrentThread()->getThreadName() : juce::String();
    return n.isNotEmpty() ? n : juce::String::toHexString ((juce::pointer_sized_int) juce::Thread::getCurrentThreadId());
}

void raw (const juce::String& line)
{
    const juce::ScopedLock sl (lock);
    if (out == nullptr) return;
    out->writeText (line + "\n", false, false, nullptr);
    out->flush();
}

#if JUCE_WINDOWS
/** La pila de otro hilo (o de un contexto ya capturado): módulo!función+desplazamiento por línea. */
juce::String stackOf (HANDLE thread, CONTEXT* given)
{
    static bool symbolsReady = false;
    HANDLE process = GetCurrentProcess();
    if (! symbolsReady)
    {
        SymSetOptions (SYMOPT_UNDNAME | SYMOPT_DEFERRED_LOADS);
        SymInitialize (process, nullptr, TRUE);
        symbolsReady = true;
    }
    CONTEXT ctx {};
    bool suspended = false;
    if (given != nullptr) ctx = *given;
    else
    {
        if (SuspendThread (thread) == (DWORD) -1) return "(no se pudo leer la pila)";
        suspended = true;
        ctx.ContextFlags = CONTEXT_FULL;
        if (! GetThreadContext (thread, &ctx)) { ResumeThread (thread); return "(no se pudo leer la pila)"; }
    }
    STACKFRAME64 frame {};
   #if defined (_M_X64)
    const DWORD machine = IMAGE_FILE_MACHINE_AMD64;
    frame.AddrPC.Offset = ctx.Rip; frame.AddrFrame.Offset = ctx.Rbp; frame.AddrStack.Offset = ctx.Rsp;
   #elif defined (_M_ARM64)
    const DWORD machine = IMAGE_FILE_MACHINE_ARM64;
    frame.AddrPC.Offset = ctx.Pc; frame.AddrFrame.Offset = ctx.Fp; frame.AddrStack.Offset = ctx.Sp;
   #else
    const DWORD machine = IMAGE_FILE_MACHINE_I386;
    frame.AddrPC.Offset = ctx.Eip; frame.AddrFrame.Offset = ctx.Ebp; frame.AddrStack.Offset = ctx.Esp;
   #endif
    frame.AddrPC.Mode = frame.AddrFrame.Mode = frame.AddrStack.Mode = AddrModeFlat;
    std::vector<DWORD64> pcs;
    for (int i = 0; i < 40; ++i)
    {
        if (! StackWalk64 (machine, process, thread, &frame, &ctx, nullptr, SymFunctionTableAccess64, SymGetModuleBase64, nullptr)
            || frame.AddrPC.Offset == 0)
            break;
        pcs.push_back (frame.AddrPC.Offset);
    }
    if (suspended) ResumeThread (thread); // se lee lo apuntado ya con el hilo andando
    juce::String text;
    for (auto pc : pcs)
    {
        juce::String line;
        IMAGEHLP_MODULE64 mod {};
        mod.SizeOfStruct = sizeof (mod);
        const bool hasModule = SymGetModuleInfo64 (process, pc, &mod) != FALSE;
        const juce::String moduleName = hasModule ? juce::File (juce::String (mod.ImageName)).getFileName() : juce::String ("?");
        char buffer[sizeof (SYMBOL_INFO) + 256] {};
        auto* sym = (SYMBOL_INFO*) buffer;
        sym->SizeOfStruct = sizeof (SYMBOL_INFO);
        sym->MaxNameLen = 255;
        DWORD64 displacement = 0;
        if (SymFromAddr (process, pc, &displacement, sym))
            line << moduleName << "!" << sym->Name << "+0x" << juce::String::toHexString ((juce::int64) displacement);
        else
            line << moduleName << "+0x" << juce::String::toHexString ((juce::int64) (hasModule ? pc - mod.BaseOfImage : pc));
        text << "    " << line << "\n";
    }
    return text.isNotEmpty() ? text : juce::String ("(pila vacía)");
}
#endif

void watch()
{
    juce::Thread::setCurrentThreadName ("Registro: vigilante");
    bool reported = false;
    juce::int64 stuckSince = 0, shortSince = 0;
    juce::String shortWhat;
    const int shortStop = juce::SystemStats::getEnvironmentVariable ("MSRS_PARADAS", "1000").getIntValue(); // milisegundos
    while (running)
    {
        std::this_thread::sleep_for (std::chrono::milliseconds (100));
        const auto last = lastAlive.load();
        if (last == 0) continue;
        const auto now = juce::Time::currentTimeMillis();
        // Las paradas cortas (no llegan a «no responde», pero se notan): cuánto, y qué se hacía
        if (now - last > shortStop)
        {
            if (shortSince != last)
            {
                shortSince = last;
                const juce::ScopedLock sl (lock);
                shortWhat = doingNow;
            }
        }
        else if (shortSince != 0)
        {
            if (last - shortSince < 5000)
                raw (stamp() + " [vigilante] Parada de " + juce::String ((double) (last - shortSince) / 1000.0, 1) + " s"
                     + (shortWhat.isNotEmpty() ? ": " + shortWhat : juce::String()));
            shortSince = 0;
        }
        if (now - last > 5000)
        {
            if (! reported)
            {
                reported = true;
                stuckSince = last;
                juce::String what;
                { const juce::ScopedLock sl (lock); what = doingNow; }
                juce::String msg = "LA VENTANA NO RESPONDE desde hace " + juce::String ((now - last) / 1000) + " s"
                                 + (what.isNotEmpty() ? ". Lo último que hacía: " + what : juce::String());
               #if JUCE_WINDOWS
                if (mainThread != nullptr)
                    msg << "\n  Dónde está ahora:\n" << stackOf (mainThread, nullptr);
               #endif
                raw (stamp() + " [vigilante] " + msg);
            }
        }
        else if (reported)
        {
            reported = false;
            raw (stamp() + " [vigilante] La ventana vuelve a responder (estuvo parada unos "
                 + juce::String ((now - stuckSince) / 1000) + " s)");
        }
    }
}
} // namespace

void init (const juce::File& folder)
{
    const juce::ScopedLock sl (lock);
    if (out != nullptr) return;
    folder.createDirectory();
    logFile = folder.getChildFile ("registro.log");
    // Que no crezca sin fin: pasado 1 MB, el de antes se guarda como registro-anterior.log
    if (logFile.getSize() > 1024 * 1024)
    {
        const auto old = folder.getChildFile ("registro-anterior.log");
        old.deleteFile();
        logFile.moveFileTo (old);
    }
    out = std::make_unique<juce::FileOutputStream> (logFile);
    if (out->failedToOpen()) { out.reset(); return; }
    out->setPosition (out->getFile().getSize());
   #if JUCE_WINDOWS
    DuplicateHandle (GetCurrentProcess(), GetCurrentThread(), GetCurrentProcess(), &mainThread,
                     THREAD_SUSPEND_RESUME | THREAD_GET_CONTEXT | THREAD_QUERY_INFORMATION, FALSE, 0);
   #endif
    out->writeText ("\n" + stamp() + " ===== MIDI Score Recording Session " + juce::String (JUCE_APPLICATION_VERSION_STRING)
                    + " en " + juce::SystemStats::getOperatingSystemName()
                    + (juce::SystemStats::isOperatingSystem64Bit() ? " (64 bits)" : "")
                    + ", " + juce::String (juce::SystemStats::getNumCpus()) + " núcleos, "
                    + juce::String (juce::SystemStats::getMemorySizeInMegabytes()) + " MB =====\n", false, false, nullptr);
    out->flush();
    running = true;
    watchdog = std::thread (watch);
}

void write (const juce::String& text)
{
    raw (stamp() + " [" + threadName() + "] " + text);
}

void doing (const juce::String& what)
{
    {
        const juce::ScopedLock sl (lock);
        doingNow = what;
    }
    write (what);
}

juce::File file()
{
    const juce::ScopedLock sl (lock);
    return logFile;
}

void alive()
{
    lastAlive = juce::Time::currentTimeMillis();
}

void crashed()
{
    juce::String what;
    { const juce::ScopedLock sl (lock); what = doingNow; }
    raw (stamp() + " [" + threadName() + "] CIERRE INESPERADO" + (what.isNotEmpty() ? ". Lo último: " + what : juce::String())
         + "\n" + juce::SystemStats::getStackBacktrace());
}

void shutdown()
{
    running = false;
    if (watchdog.joinable()) watchdog.join();
    write ("Se cierra el programa");
    const juce::ScopedLock sl (lock);
    out.reset();
}
} // namespace ss::applog
