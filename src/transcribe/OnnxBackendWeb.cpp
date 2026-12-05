// OnnxBackendWeb.cpp
#include "OnnxBackend.h"

#if JUCE_WASM
#include <emscripten.h>
#include <atomic>

/* En el navegador los modelos los ejecuta onnxruntime-web (su propio WebAssembly, con sus hilos),
   en el hilo principal de la página. La transcripción va en un hilo aparte: pide cada paso al hilo
   principal y espera la respuesta en `Call` (memoria compartida). */
namespace ss::transkun
{
namespace
{
struct Call
{
    std::atomic<int> done { 0 };  // 1 = terminado
    int ok = 0;
    float* out[2] = { nullptr, nullptr };
    int outLen[2] = { 0, 0 };
};
static_assert (sizeof (std::atomic<int>) == 4, "");

bool waitFor (Call& c, juce::String& error)
{
    while (c.done.load() == 0)
    {
        if (juce::Thread::currentThreadShouldExit())
        {
            error = "Cancelado";
            return false; // la respuesta llegará igual (ver abandon)
        }
        juce::Thread::sleep (3);
    }
    return c.ok != 0;
}

class WebBackend : public Backend
{
public:
    bool open (const juce::File& folder, const juce::String& baseUrl, juce::String& error)
    {
        auto& c = *call;
        c.done = 0;
        const auto dir = folder.getFullPathName();
        const auto base = baseUrl;
        // El código de JavaScript está en web/shell/juce-web.js (Module.transkunOpen)
        MAIN_THREAD_ASYNC_EM_ASM ({ Module.transkunOpen ($0, UTF8ToString ($1), UTF8ToString ($2)); }, (int) (intptr_t) &c, dir.toRawUTF8(), base.toRawUTF8());
        // (el hilo principal lee 'dir' y 'base' cuando le llega el turno: siguen vivos mientras se espera)
        const bool ok = waitFor (c, error);
        if (c.done.load() == 0)
            abandon();
        else if (! ok && error.isEmpty())
            error = lastError();
        return ok;
    }

    bool run (int model, const float* input, const std::vector<int64_t>& shape,
              std::vector<std::vector<float>>& outs, juce::String& error) override
    {
        auto& c = *call;
        c.done = 0;
        c.out[0] = c.out[1] = nullptr;
        c.outLen[0] = c.outLen[1] = 0;
        size_t count = 1;
        for (auto d : shape) count *= (size_t) d;
        const int d0 = (int) shape[0], d1 = shape.size() > 1 ? (int) shape[1] : 0,
                  d2 = shape.size() > 2 ? (int) shape[2] : 0, d3 = shape.size() > 3 ? (int) shape[3] : 0;
        MAIN_THREAD_ASYNC_EM_ASM ({ Module.transkunRun ($0, $1, $2, $3, [$5, $6, $7, $8].slice (0, $4)); }, (int) (intptr_t) &c, model, (int) (intptr_t) input, (int) count, (int) shape.size(), d0, d1, d2, d3);
        const bool ok = waitFor (c, error);
        outs.clear();
        if (c.done.load() == 0)
        {
            abandon();
            return false;
        }
        for (int i = 0; i < 2; ++i)
            if (c.out[i] != nullptr)
            {
                if (ok) outs.emplace_back (c.out[i], c.out[i] + c.outLen[i]);
                free (c.out[i]);
            }
        if (! ok && error.isEmpty())
            error = lastError();
        return ok;
    }

    ~WebBackend() override
    {
        MAIN_THREAD_ASYNC_EM_ASM ({ Module.transkunClose(); });
    }

private:
    // En el montón (no en la pila) y sin moverse: el hilo principal escribe en él
    std::unique_ptr<Call> call = std::make_unique<Call>();

    /** Cancelado a medias: la respuesta llegará más tarde a este Call, así que se deja vivo (se pierden
        unos bytes) y se usa otro. */
    void abandon()
    {
        (void) call.release();
        call = std::make_unique<Call>();
    }

    static juce::String lastError()
    {
        auto* p = (char*) MAIN_THREAD_EM_ASM_INT ({ return stringToNewUTF8 (String (Module.transkunError)); });
        auto text = juce::String::fromUTF8 (p != nullptr ? p : "");
        free (p);
        return text.isEmpty() || text == "undefined" ? juce::String ("error en onnxruntime-web") : text;
    }
};
} // namespace

std::unique_ptr<Backend> openBackend (const juce::File& modelFolder, const juce::File&, const juce::String& baseUrl,
                                      juce::String& error)
{
    auto b = std::make_unique<WebBackend>();
    if (! b->open (modelFolder, baseUrl, error))
        return nullptr;
    return b;
}
} // namespace ss::transkun
#endif
