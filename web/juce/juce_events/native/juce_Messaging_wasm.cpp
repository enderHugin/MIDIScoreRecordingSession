// juce_Messaging_wasm.cpp
/*  Bucle de mensajes de JUCE en el navegador (Emscripten).

    El hilo de mensajes es el hilo principal del navegador. No se puede bloquear: en vez de un
    bucle infinito, los mensajes se despachan en tareas del navegador (setTimeout 0) cada vez que
    llega uno, y en cada fotograma (requestAnimationFrame).
*/

#include <emscripten.h>
#include <emscripten/threading.h>
#include <deque>
#include <mutex>

namespace juce
{

namespace wasm
{
    static std::vector<std::function<void()>>& frameCallbacks()
    {
        static std::vector<std::function<void()>> c;
        return c;
    }

    static std::mutex queueLock;
    static std::deque<MessageManager::MessageBase*> queue;
    static std::atomic<bool> dispatchScheduled { false };

    static void dispatchPending()
    {
        dispatchScheduled = false;
        // Por tandas: si hay mucho que hacer, entre una y otra el navegador atiende los toques y dibuja
        const double until = emscripten_get_now() + 12.0;
        for (int guard = 0; guard < 2000 && (guard == 0 || emscripten_get_now() < until); ++guard)
        {
            MessageManager::MessageBase* m = nullptr;
            {
                std::lock_guard<std::mutex> l (queueLock);
                if (queue.empty())
                    break;
                m = queue.front();
                queue.pop_front();
            }
            JUCE_TRY
            {
                m->messageCallback();
            }
            JUCE_CATCH_EXCEPTION
            m->decReferenceCount();
        }
        std::lock_guard<std::mutex> l (queueLock);
        if (! queue.empty() && ! dispatchScheduled.exchange (true))
            MAIN_THREAD_ASYNC_EM_ASM ({ setTimeout (function() { Module._juce_wasmDispatch(); }, 0); });
    }

    static void scheduleDispatch()
    {
        if (! dispatchScheduled.exchange (true))
            MAIN_THREAD_ASYNC_EM_ASM ({ setTimeout (function() { Module._juce_wasmDispatch(); }, 0); });
    }

    static void animationFrame()
    {
        dispatchPending();
        for (auto& f : frameCallbacks())
            f();
    }
}

extern "C" EMSCRIPTEN_KEEPALIVE void juce_wasmDispatch() { wasm::dispatchPending(); }

/** Para la capa de ventanas: algo que hacer en cada fotograma (repintar, etc.). */
void juce_wasmAddFrameCallback (std::function<void()> f)
{
    wasm::frameCallbacks().push_back (std::move (f));
}

void MessageManager::doPlatformSpecificInitialisation()
{
    for (auto type : { File::userHomeDirectory, File::userDocumentsDirectory, File::userApplicationDataDirectory,
                       File::tempDirectory, File::userMusicDirectory, File::userDesktopDirectory })
        File::getSpecialLocation (type).createDirectory();
}

void MessageManager::doPlatformSpecificShutdown() {}

bool MessageManager::postMessageToSystemQueue (MessageManager::MessageBase* const message)
{
    message->incReferenceCount();   // la cola lo mantiene vivo hasta despacharlo
    {
        std::lock_guard<std::mutex> l (wasm::queueLock);
        wasm::queue.push_back (message);
    }
    wasm::scheduleDispatch();
    return true;
}

void MessageManager::broadcastMessage (const String&) {}

class MessageManager::QuitMessage final : public MessageManager::MessageBase
{
public:
    QuitMessage() {}
    void messageCallback() override
    {
        if (auto* mm = MessageManager::instance)
            mm->quitMessageReceived = true;
    }
};

void MessageManager::runDispatchLoop()
{
    // El navegador lleva el bucle: esto vuelve enseguida, y main() deja la aplicación viva (patch_juce.py). La otra
    // manera (abandonar la pila con una excepción de JavaScript) destruiría la aplicación por el camino, con las
    // excepciones de WebAssembly
    emscripten_set_main_loop (wasm::animationFrame, 0, 0);
}

void MessageManager::stopDispatchLoop()
{
    (new QuitMessage())->post();
    quitMessagePosted = true;
}

namespace detail
{
bool dispatchNextMessageOnSystemQueue (bool)
{
    // Sin bucles modales en el navegador
    wasm::dispatchPending();
    return false;
}
} // namespace detail

} // namespace juce
