// WebRequest.cpp
#include "WebRequest.h"
#include "../util/ReadFile.h"
#include "../util/AppLog.h"
#include <juce_events/juce_events.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include <map>
#if JUCE_WASM
 #include <emscripten.h>
#endif

namespace ss::web
{
bool httpsAvailable()
{
   #if JUCE_LINUX
    // Las mismas que busca JUCE (juce_Network_curl.cpp)
    static const bool found = []
    {
        for (auto* name : { "libcurl.so", "libcurl.so.4", "libcurl.so.3", "libcurl-gnutls.so.4", "libcurl-gnutls.so.3" })
        {
            juce::DynamicLibrary lib;
            if (lib.open (name))
                return true;
        }
        return false;
    }();
    return found;
   #else
    return true;
   #endif
}

#if JUCE_WASM
namespace
{
std::map<int, std::function<void (Response)>>& waiting()
{
    static std::map<int, std::function<void (Response)>> w;
    return w;
}
std::map<int, Progress>& progressWaiting()
{
    static std::map<int, Progress> p;
    return p;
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
    progressWaiting().erase (id);
    Response r;
    r.status = status;
    const auto file = exchangeDir().getChildFile (juce::String (id) + ".resp");
    if (file.existsAsFile())
        readWholeFile (file, r.data);
    file.deleteFile();
    exchangeDir().getChildFile (juce::String (id) + ".body").deleteFile();
    if (done)
        done (std::move (r));
}

extern "C" EMSCRIPTEN_KEEPALIVE void scoresession_httpProgress (int id, double sent, double total)
{
    auto it = progressWaiting().find (id);
    if (it != progressWaiting().end() && it->second)
        it->second ((juce::int64) sent, (juce::int64) total);
}

void request (const juce::String& method, const juce::String& url, const juce::StringPairArray& headers,
              const juce::MemoryBlock& body, std::function<void (Response)> done, Progress progress)
{
    // El cuerpo y la respuesta pasan por archivos en memoria (más sencillo que copiar a mano entre C++ y JS)
    exchangeDir().createDirectory();
    const int id = nextRequest++;
    waiting()[id] = std::move (done);
    const bool withProgress = progress != nullptr && body.getSize() > 0;
    if (withProgress)
        progressWaiting()[id] = std::move (progress);
    const auto bodyFile = exchangeDir().getChildFile (juce::String (id) + ".body");
    if (body.getSize() > 0)
        bodyFile.replaceWithData (body.getData(), body.getSize());
    auto* h = new juce::DynamicObject();
    for (auto& k : headers.getAllKeys())
        h->setProperty (k, headers[k]);
    const auto headersJson = juce::JSON::toString (juce::var (h), true);
    // Con barra de progreso, por XMLHttpRequest (fetch no dice cuánto se ha subido)
    EM_ASM ({ (($7 && Module.juceHttpUp) ? Module.juceHttpUp : Module.juceHttp) ($0, UTF8ToString ($1), UTF8ToString ($2), UTF8ToString ($3), $4 ? UTF8ToString ($5) : '',
                               UTF8ToString ($6)); },
            id, method.toRawUTF8(), url.toRawUTF8(), headersJson.toRawUTF8(), body.getSize() > 0 ? 1 : 0,
            bodyFile.getFullPathName().toRawUTF8(),
            exchangeDir().getChildFile (juce::String (id) + ".resp").getFullPathName().toRawUTF8(), withProgress ? 1 : 0);
}
struct DownloadAccess
{
    static int& id (Download& d) { return d.id; }
};

namespace
{
struct Streaming
{
    std::weak_ptr<Download> owner;
    juce::File file;
    juce::int64 readSoFar = 0;
};
std::map<int, Streaming>& streams()
{
    static std::map<int, Streaming> s;
    return s;
}
} // namespace

extern "C" EMSCRIPTEN_KEEPALIVE void scoresession_streamData (int id, double got, double total)
{
    auto it = streams().find (id);
    if (it == streams().end())
        return;
    auto d = it->second.owner.lock();
    if (d == nullptr || d->cancelled())
        return;
    const auto upTo = (juce::int64) got;
    if (upTo <= it->second.readSoFar)
        return;
    juce::FileInputStream in (it->second.file);
    if (! in.openedOk() || ! in.setPosition (it->second.readSoFar))
        return;
    juce::MemoryBlock chunk ((size_t) (upTo - it->second.readSoFar));
    const int n = in.read (chunk.getData(), (int) chunk.getSize());
    if (n <= 0)
        return;
    it->second.readSoFar += n;
    if (d->onData)
        d->onData (static_cast<const char*> (chunk.getData()), (size_t) n, (juce::int64) total);
}

extern "C" EMSCRIPTEN_KEEPALIVE void scoresession_streamEnd (int id, int status)
{
    auto it = streams().find (id);
    if (it == streams().end())
        return;
    auto d = it->second.owner.lock();
    it->second.file.deleteFile();
    streams().erase (it);
    if (d != nullptr && ! d->cancelled() && d->onEnd)
        d->onEnd (status);
}

void Download::cancel()
{
    if (stopped.exchange (true))
        return;
    EM_ASM ({ if (Module.juceHttpStreamCancel) Module.juceHttpStreamCancel ($0); }, id);
}

Download::~Download() { cancel(); }

std::shared_ptr<Download> download (const juce::String& url, const juce::StringPairArray& headers)
{
    exchangeDir().createDirectory();
    auto d = std::make_shared<Download>();
    const int id = nextRequest++;
    DownloadAccess::id (*d) = id;
    const auto file = exchangeDir().getChildFile (juce::String (id) + ".stream");
    streams()[id] = { d, file, 0 };
    auto* h = new juce::DynamicObject();
    for (auto& k : headers.getAllKeys())
        h->setProperty (k, headers[k]);
    const auto headersJson = juce::JSON::toString (juce::var (h), true);
    // Empieza en el siguiente ciclo: así da tiempo a poner onData y onEnd
    juce::MessageManager::callAsync ([id, u = url, headersJson, path = file.getFullPathName()]
    {
        if (streams().count (id) == 0) return;
        EM_ASM ({ Module.juceHttpStream ($0, UTF8ToString ($1), UTF8ToString ($2), UTF8ToString ($3)); },
                id, u.toRawUTF8(), headersJson.toRawUTF8(), path.toRawUTF8());
    });
    return d;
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
    RequestThread (juce::String m, juce::String u, juce::StringPairArray h, juce::MemoryBlock b, std::function<void (Response)> d,
                   Progress p)
        : juce::Thread ("peticion"), method (std::move (m)), url (std::move (u)), headers (std::move (h)),
          body (std::move (b)), done (std::move (d)), progress (std::make_shared<Progress> (std::move (p))) {}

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
        // Cuánto se ha subido (cada poco, al hilo de mensajes): para la barra
        std::function<bool (int, int)> onSent;
        if (*progress && body.getSize() > 0)
            onSent = [this] (int sent, int total)
            {
                const auto now = juce::Time::getMillisecondCounter();
                if (sent >= total || now - lastProgress > 100)
                {
                    lastProgress = now;
                    juce::MessageManager::callAsync ([p = progress, sent, total] { if (*p) (*p) (sent, total); });
                }
                return true;
            };
        const auto options = juce::URL::InputStreamOptions (juce::URL::ParameterHandling::inAddress)
                                 .withConnectionTimeoutMs (20000)
                                 .withNumRedirectsToFollow (5)
                                 .withExtraHeaders (extra)
                                 .withStatusCode (&status)
                                 .withHttpRequestCmd (method)
                                 .withProgressCallback (onSent);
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
    std::shared_ptr<Progress> progress;
    juce::uint32 lastProgress = 0;
};
} // namespace

void request (const juce::String& method, const juce::String& url, const juce::StringPairArray& headers,
              const juce::MemoryBlock& body, std::function<void (Response)> done, Progress progress)
{
    (new RequestThread (method, url, headers, body, std::move (done), std::move (progress)))->startThread();
}

namespace
{
/** Baja a trozos en su hilo; cada trozo (o cada poco) pasa al hilo de mensajes. */
class DownloadThread final : public juce::Thread
{
public:
    DownloadThread (std::weak_ptr<Download> d, juce::String u, juce::StringPairArray h)
        : juce::Thread ("descarga"), owner (std::move (d)), url (std::move (u)), headers (std::move (h)) {}

    void run() override
    {
        int status = 0, finalStatus = 0;
        juce::int64 total = -1, received = 0;
        // Si se corta a medias (una conexión que se queda parada), se sigue desde donde iba (unas veces)
        for (int attempt = 0; attempt < 6 && ! gone() && ! threadShouldExit(); ++attempt)
        {
            juce::StringArray lines;
            for (auto& k : headers.getAllKeys())
                lines.add (k + ": " + headers[k]);
            if (received > 0)
                lines.add ("Range: bytes=" + juce::String (received) + "-");
            status = 0;
            auto options = juce::URL::InputStreamOptions (juce::URL::ParameterHandling::inAddress)
                               .withConnectionTimeoutMs (20000)
                               .withNumRedirectsToFollow (5)
                               .withExtraHeaders (lines.joinIntoString ("\r\n"))
                               .withStatusCode (&status)
                               .withProgressCallback ([this] (int, int) { return ! gone(); });
            auto in = juce::URL (url).createInputStream (options);
            if (in == nullptr)
            {
                if (received == 0) break;
                juce::Thread::sleep (1000);
                continue;
            }
            if (received > 0 && status != 206)
            {
                finalStatus = 0; // no sabe seguir desde ahí: cortada
                break;
            }
            if (received == 0)
            {
                finalStatus = status;
                total = in->getTotalLength();
                if (finalStatus == 0 && juce::URL (url).isLocalFile())
                    finalStatus = 200; // un archivo de este equipo (una obra ya bajada): está, sin más
            }
            juce::MemoryBlock pending;
            auto lastSent = juce::Time::getMillisecondCounter();
            std::vector<char> buf (32768);
            while (! gone() && ! threadShouldExit())
            {
                const int n = in->read (buf.data(), (int) buf.size());
                if (n > 0)
                {
                    pending.append (buf.data(), (size_t) n);
                    received += n;
                }
                const bool end = n <= 0 || in->isExhausted();
                const auto now = juce::Time::getMillisecondCounter();
                if (pending.getSize() > 0 && (end || pending.getSize() >= 128 * 1024 || now - lastSent > 60))
                {
                    send (std::move (pending), total);
                    pending = {};
                    lastSent = now;
                }
                if (end)
                    break;
            }
            if (total < 0 || received >= total || finalStatus < 200 || finalStatus >= 300)
                break; // entera (o no se sabe cuánto era, o era un error)
            applog::write ("Descarga cortada a medias: se sigue desde " + juce::String (received) + " de " + juce::String (total));
        }
        if (total > 0 && received < total)
            finalStatus = 0; // a medias: no vale
        status = finalStatus;
        juce::MessageManager::callAsync ([w = owner, status, self = this]
        {
            if (auto d = w.lock(); d != nullptr && ! d->cancelled() && d->onEnd)
                d->onEnd (status);
            delete self;
        });
    }

private:
    std::weak_ptr<Download> owner;
    juce::String url;
    juce::StringPairArray headers;
    bool gone() const
    {
        auto d = owner.lock();
        return d == nullptr || d->cancelled();
    }
    void send (juce::MemoryBlock data, juce::int64 total)
    {
        juce::MessageManager::callAsync ([w = owner, data = std::move (data), total]
        {
            if (auto d = w.lock(); d != nullptr && ! d->cancelled() && d->onData)
                d->onData (static_cast<const char*> (data.getData()), data.getSize(), total);
        });
    }
};
} // namespace

void Download::cancel() { stopped = true; }
Download::~Download() { stopped = true; }

std::shared_ptr<Download> download (const juce::String& url, const juce::StringPairArray& headers)
{
    auto d = std::make_shared<Download>();
    // Empieza en el siguiente ciclo: así da tiempo a poner onData y onEnd
    juce::MessageManager::callAsync ([w = std::weak_ptr<Download> (d), url, headers]
    {
        if (auto dd = w.lock(); dd != nullptr && ! dd->cancelled())
            (new DownloadThread (w, url, headers))->startThread();
    });
    return d;
}
#endif
} // namespace ss::web
