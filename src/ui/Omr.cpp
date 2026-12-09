// Omr.cpp
#include "Omr.h"
#include <juce_events/juce_events.h>

namespace ss::omr
{
juce::File findAudiveris (const juce::String& chosenPath)
{
    if (chosenPath.isNotEmpty() && juce::File (chosenPath).existsAsFile())
        return juce::File (chosenPath);
    juce::StringArray candidates;
   #if JUCE_WINDOWS
    for (auto base : { juce::File::getSpecialLocation (juce::File::globalApplicationsDirectory),
                       juce::File::getSpecialLocation (juce::File::globalApplicationsDirectoryX86),
                       juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory).getSiblingFile ("Local").getChildFile ("Programs") })
    {
        candidates.add (base.getChildFile ("Audiveris/Audiveris.exe").getFullPathName());
        candidates.add (base.getChildFile ("Audiveris/bin/Audiveris.bat").getFullPathName());
    }
   #elif JUCE_MAC
    candidates.add ("/Applications/Audiveris.app/Contents/MacOS/Audiveris");
    candidates.add (juce::File::getSpecialLocation (juce::File::userHomeDirectory)
                        .getChildFile ("Applications/Audiveris.app/Contents/MacOS/Audiveris").getFullPathName());
   #else
    candidates.addArray ({ "/opt/audiveris/bin/Audiveris", "/opt/Audiveris/bin/Audiveris", "/usr/bin/audiveris",
                           "/usr/local/bin/audiveris", "/usr/bin/Audiveris" });
   #endif
    for (auto& c : candidates)
        if (juce::File (c).existsAsFile())
            return juce::File (c);
    // En el PATH
    const auto path = juce::SystemStats::getEnvironmentVariable ("PATH", {});
    juce::StringArray dirs;
    dirs.addTokens (path, juce::File::getSeparatorChar() == '\\' ? ";" : ":", {});
    for (auto& d : dirs)
        for (auto name : { "Audiveris", "audiveris", "Audiveris.exe", "Audiveris.bat" })
            if (auto f = juce::File (d).getChildFile (name); f.existsAsFile())
                return f;
    return {};
}

namespace
{
class Job final : public juce::Thread
{
public:
    Job (juce::File a, juce::File i, std::function<void (juce::File, juce::String)> d)
        : juce::Thread ("audiveris"), audiveris (std::move (a)), input (std::move (i)), done (std::move (d)) {}

    void run() override
    {
        const auto out = juce::File::getSpecialLocation (juce::File::tempDirectory)
                             .getChildFile ("msrs-omr").getChildFile (juce::String (juce::Time::currentTimeMillis()));
        out.createDirectory();
        juce::StringArray args;
       #if JUCE_WINDOWS
        if (audiveris.hasFileExtension ("bat;cmd"))
            args.addArray ({ "cmd.exe", "/c" });
       #endif
        args.addArray ({ audiveris.getFullPathName(), "-batch", "-export", "-output", out.getFullPathName(), "--", input.getFullPathName() });
        juce::ChildProcess cp;
        juce::String log, error;
        if (! cp.start (args, juce::ChildProcess::wantStdOut | juce::ChildProcess::wantStdErr))
            error = juce::String::fromUTF8 ("No se pudo arrancar Audiveris.");
        else
        {
            char buf[4096];
            while (cp.isRunning() && ! threadShouldExit())
            {
                const int n = cp.readProcessOutput (buf, sizeof (buf));
                if (n > 0) log += juce::String::fromUTF8 (buf, n);
                else wait (100);
            }
            if (threadShouldExit())
            {
                cp.kill();
                error = "cancelado";
            }
            else
            {
                log += cp.readAllProcessOutput();
                if (cp.getExitCode() != 0)
                    error = juce::String::fromUTF8 ("Audiveris terminó con error ") + juce::String ((int) cp.getExitCode()) + ".";
            }
        }
        // El .mxl más reciente que haya dejado (un PDF con varias obras deja uno por movimiento: el primero)
        juce::File mxl;
        if (error.isEmpty())
        {
            auto found = out.findChildFiles (juce::File::findFiles, true, "*.mxl;*.musicxml;*.xml");
            std::sort (found.begin(), found.end(), [] (const juce::File& a, const juce::File& b) { return a.getFileName() < b.getFileName(); });
            if (! found.isEmpty()) mxl = found.getFirst();
            else error = juce::String::fromUTF8 ("Audiveris no ha reconocido ninguna partitura en el archivo.");
        }
        if (error.isNotEmpty() && error != "cancelado")
            error << "\n\n" << log.getLastCharacters (1500).trim();
        auto d = done;
        juce::MessageManager::callAsync ([d, mxl, error] { if (d) d (mxl, error); });
    }

private:
    juce::File audiveris, input;
    std::function<void (juce::File, juce::String)> done;
};
} // namespace

std::function<void()> recognise (const juce::File& audiveris, const juce::File& input,
                                 std::function<void (juce::File, juce::String)> done)
{
    auto job = std::make_shared<std::unique_ptr<Job>>();
    // Al terminar, el hilo se libera desde el hilo de mensajes (ya ha acabado)
    job->reset (new Job (audiveris, input, [job, done] (juce::File mxl, juce::String error)
    {
        if (done) done (mxl, error);
        juce::MessageManager::callAsync ([job] { job->reset(); });
    }));
    auto* raw = job->get();
    raw->startThread();
    return [job] { if (*job != nullptr) (*job)->signalThreadShouldExit(); };
}
} // namespace ss::omr
