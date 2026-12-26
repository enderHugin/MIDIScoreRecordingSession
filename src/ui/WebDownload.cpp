// WebDownload.cpp
#include "WebDownload.h"
#include <juce_events/juce_events.h>
#include <cstdlib>
#include <map>
#if JUCE_WASM
 #include <emscripten.h>
#endif

namespace ss::web
{
#if JUCE_WASM
namespace
{
struct Pending
{
    std::function<void (double)> progress;
    std::function<void (bool)> done;
    std::function<void (void*, int)> data {};
};
std::map<int, Pending>& pending()
{
    static std::map<int, Pending> p;
    return p;
}
int nextId = 1;
} // namespace

extern "C" EMSCRIPTEN_KEEPALIVE void scoresession_fetchProgress (int id, double fraction)
{
    auto it = pending().find (id);
    if (it != pending().end() && it->second.progress)
        it->second.progress (fraction);
}

extern "C" EMSCRIPTEN_KEEPALIVE void scoresession_fetchDone (int id, int ok)
{
    auto it = pending().find (id);
    if (it == pending().end())
        return;
    auto done = std::move (it->second.done);
    pending().erase (it);
    if (done)
        done (ok != 0);
}

extern "C" EMSCRIPTEN_KEEPALIVE void scoresession_fetchData (int id, void* data, int size)
{
    auto it = pending().find (id);
    if (it == pending().end())
    {
        std::free (data);
        return;
    }
    auto done = std::move (it->second.data);
    pending().erase (it);
    done (data, size);
}

void fetchCached (const juce::String& sitePath, const juce::String& oldPath, std::function<void (double)> progress,
                  std::function<void (void*, int)> done)
{
    const int id = nextId++;
    pending()[id] = { std::move (progress), {}, std::move (done) };
    const auto url = sitePath.startsWith ("http") ? sitePath : "../" + sitePath;
    EM_ASM ({ Module.juceFetchCached (UTF8ToString ($0), UTF8ToString ($1), $2); }, url.toRawUTF8(), oldPath.toRawUTF8(), id);
}

bool download (const juce::String& sitePath, const juce::File& dest,
               std::function<void (double)> progress, std::function<void (bool)> done)
{
    dest.getParentDirectory().createDirectory();
    const int id = nextId++;
    pending()[id] = { std::move (progress), std::move (done) };
    // La aplicación web está en .../app/: el resto de la página, un nivel más arriba
    const auto url = "../" + sitePath;
    EM_ASM ({ Module.juceFetchToFile (UTF8ToString ($0), UTF8ToString ($1), $2); },
            url.toRawUTF8(), dest.getFullPathName().toRawUTF8(), id);
    return true;
}
#else
namespace
{
juce::String siteBase()
{
    const auto exeDir = juce::File::getSpecialLocation (juce::File::currentExecutableFile).getParentDirectory();
    const auto info = juce::JSON::parse (exeDir.getChildFile ("install_info.json").loadFileAsString());
    const auto base = info.getProperty ("base_url", {}).toString().trimCharactersAtEnd ("/");
    return base.startsWith ("https://") || base.startsWith ("http://127.0.0.1") ? base
                                                                                : juce::String ("https://enderhugin.github.io/MIDIScoreRecordingSession");
}

class DownloadThread final : public juce::Thread
{
public:
    DownloadThread (juce::URL u, juce::File d, std::function<void (double)> p, std::function<void (bool)> f)
        : juce::Thread ("descarga"), url (std::move (u)), dest (std::move (d)), progress (std::move (p)), done (std::move (f)) {}

    void run() override
    {
        bool ok = false;
        const auto temp = dest.getSiblingFile (dest.getFileName() + ".parcial");
        if (auto in = url.createInputStream (juce::URL::InputStreamOptions (juce::URL::ParameterHandling::inAddress)
                                                 .withConnectionTimeoutMs (15000).withNumRedirectsToFollow (5)))
        {
            const auto total = in->getTotalLength();
            temp.deleteFile();
            {
                juce::FileOutputStream out (temp);
                if (out.openedOk())
                {
                    juce::HeapBlock<char> buf (1 << 16);
                    juce::int64 got = 0;
                    auto lastReport = juce::Time::getMillisecondCounter();
                    while (! threadShouldExit() && ! in->isExhausted())
                    {
                        const int n = in->read (buf, 1 << 16);
                        if (n <= 0) break;
                        out.write (buf, (size_t) n);
                        got += n;
                        if (total > 0 && juce::Time::getMillisecondCounter() - lastReport > 150)
                        {
                            lastReport = juce::Time::getMillisecondCounter();
                            const double f = (double) got / (double) total;
                            juce::MessageManager::callAsync ([p = progress, f] { if (p) p (f); });
                        }
                    }
                    out.flush();
                    ok = ! threadShouldExit() && got > 0 && (total <= 0 || got == total);
                }
            }
            ok = ok && temp.moveFileTo (dest);
        }
        temp.deleteFile();
        juce::MessageManager::callAsync ([d = done, ok, self = this]
        {
            if (d) d (ok);
            delete self;  // el hilo ya terminó
        });
    }

private:
    juce::URL url;
    juce::File dest;
    std::function<void (double)> progress;
    std::function<void (bool)> done;
};
} // namespace

bool download (const juce::String& sitePath, const juce::File& dest,
               std::function<void (double)> progress, std::function<void (bool)> done)
{
    dest.getParentDirectory().createDirectory();
    auto* t = new DownloadThread (juce::URL (sitePath.startsWith ("http") ? sitePath : siteBase() + "/" + sitePath), dest, std::move (progress), std::move (done));
    t->startThread();
    return true;
}
#endif
} // namespace ss::web
