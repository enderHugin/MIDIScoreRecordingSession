// WebRequest.cpp
#include "WebRequest.h"
#include <juce_events/juce_events.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include <map>
#if JUCE_WASM
 #include <emscripten.h>
#endif

namespace ss::web
{
#if JUCE_WASM
namespace
{
std::map<int, std::function<void (Response)>>& waiting()
{
    static std::map<int, std::function<void (Response)>> w;
    return w;
}
int nextRequest = 1;
juce::File exchangeDir() { return juce::File ("/tmp/peticiones"); }
} // namespace

extern "C" EMSCRIPTEN_KEEPALIVE void scoresession_httpDone (int id, int status)
{
    auto it = waiting().find (id);
    if (it == waiting().end())
        return;
    auto done = std::move (it->second);
    waiting().erase (it);
    Response r;
    r.status = status;
    const auto file = exchangeDir().getChildFile (juce::String (id) + ".resp");
    file.loadFileAsData (r.data);
    file.deleteFile();
    exchangeDir().getChildFile (juce::String (id) + ".body").deleteFile();
    if (done)
        done (std::move (r));
}

void request (const juce::String& method, const juce::String& url, const juce::StringPairArray& headers,
              const juce::MemoryBlock& body, std::function<void (Response)> done)
{
    // El cuerpo y la respuesta pasan por archivos en memoria (más sencillo que copiar a mano entre C++ y JS)
    exchangeDir().createDirectory();
    const int id = nextRequest++;
    waiting()[id] = std::move (done);
    const auto bodyFile = exchangeDir().getChildFile (juce::String (id) + ".body");
    if (body.getSize() > 0)
        bodyFile.replaceWithData (body.getData(), body.getSize());
    auto* h = new juce::DynamicObject();
    for (auto& k : headers.getAllKeys())
        h->setProperty (k, headers[k]);
    const auto headersJson = juce::JSON::toString (juce::var (h), true);
    EM_ASM ({ Module.juceHttp ($0, UTF8ToString ($1), UTF8ToString ($2), UTF8ToString ($3), $4 ? UTF8ToString ($5) : '',
                               UTF8ToString ($6)); },
            id, method.toRawUTF8(), url.toRawUTF8(), headersJson.toRawUTF8(), body.getSize() > 0 ? 1 : 0,
            bodyFile.getFullPathName().toRawUTF8(),
            exchangeDir().getChildFile (juce::String (id) + ".resp").getFullPathName().toRawUTF8());
}
namespace
{
std::function<void (juce::String)>& clipboardWaiting()
{
    static std::function<void (juce::String)> w;
    return w;
}
} // namespace

extern "C" EMSCRIPTEN_KEEPALIVE void scoresession_clipboardText (const char* text)
{
    auto done = std::move (clipboardWaiting());
    clipboardWaiting() = nullptr;
    if (done)
        done (juce::String::fromUTF8 (text));
}

void readClipboard (std::function<void (juce::String)> done)
{
    clipboardWaiting() = std::move (done);
    EM_ASM ({
        const back = (t) => Module.ccall ('scoresession_clipboardText', null, ['string'], [t || '']);
        try {
            if (navigator.clipboard && navigator.clipboard.readText) navigator.clipboard.readText().then (back, () => back (''));
            else back ('');
        } catch (e) { back (''); }
    });
}
#else
void readClipboard (std::function<void (juce::String)> done)
{
    if (done)
        done (juce::SystemClipboard::getTextFromClipboard());
}

namespace
{
class RequestThread final : public juce::Thread
{
public:
    RequestThread (juce::String m, juce::String u, juce::StringPairArray h, juce::MemoryBlock b, std::function<void (Response)> d)
        : juce::Thread ("peticion"), method (std::move (m)), url (std::move (u)), headers (std::move (h)),
          body (std::move (b)), done (std::move (d)) {}

    void run() override
    {
        Response r;
        // Una cabecera por línea, sin salto al final (JUCE añade el suyo: dos seguidos cortarían las cabeceras)
        juce::StringArray lines;
        for (auto& k : headers.getAllKeys())
            lines.add (k + ": " + headers[k]);
       #if JUCE_LINUX
        // JUCE en Linux (sin curl) deja una línea en blanco de más antes del cuerpo: el cuerpo llega con
        // «\r\n» delante. Para JSON es solo espacio, pero hay que contarlo en la longitud.
        if (body.getSize() > 0)
            lines.add ("Content-Length: " + juce::String ((juce::int64) body.getSize() + 2));
       #endif
        const auto extra = lines.joinIntoString ("\r\n");
        auto u = juce::URL (url);
        if (body.getSize() > 0)
            u = u.withPOSTData (body);
        int status = 0;
        auto options = juce::URL::InputStreamOptions (juce::URL::ParameterHandling::inAddress)
                           .withConnectionTimeoutMs (20000)
                           .withNumRedirectsToFollow (5)
                           .withExtraHeaders (extra)
                           .withStatusCode (&status)
                           .withHttpRequestCmd (method);
        if (auto in = u.createInputStream (options))
        {
            juce::MemoryOutputStream out (r.data, false);
            out.writeFromInputStream (*in, -1);
        }
        r.status = status;
        juce::MessageManager::callAsync ([d = std::move (done), r = std::move (r), self = this]() mutable
        {
            if (d) d (std::move (r));
            delete self;
        });
    }

private:
    juce::String method, url;
    juce::StringPairArray headers;
    juce::MemoryBlock body;
    std::function<void (Response)> done;
};
} // namespace

void request (const juce::String& method, const juce::String& url, const juce::StringPairArray& headers,
              const juce::MemoryBlock& body, std::function<void (Response)> done)
{
    (new RequestThread (method, url, headers, body, std::move (done)))->startThread();
}
#endif
} // namespace ss::web
