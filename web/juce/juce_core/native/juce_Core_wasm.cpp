// juce_Core_wasm.cpp
/*  Lo que le falta a juce_core en WebAssembly: Emscripten tiene sistema de archivos POSIX
    (en memoria, con una parte guardada en el navegador) e hilos POSIX, así que se usa casi
    todo lo de Linux. */

#include <emscripten.h>
#include <wchar.h>

#include <dirent.h>
#include <sys/stat.h>

namespace juce
{

//==============================================================================
bool Thread::createNativeThread (Priority)
{
    PosixThreadAttribute attr { threadStackSize };
    threadId = threadHandle = makeThreadHandle (attr, this, [] (void* userData) -> void*
    {
        juce_threadEntryPoint (static_cast<Thread*> (userData));
        return nullptr;
    });
    return threadId != nullptr;
}

void Thread::killThread()
{
    if (threadHandle != nullptr)
        pthread_cancel ((pthread_t) threadHandle.load());
}

//==============================================================================
bool File::copyInternal (const File& dest) const
{
    FileInputStream in (*this);
    if (dest.deleteFile())
    {
        {
            FileOutputStream out (dest);
            if (out.failedToOpen())
                return false;
            if (out.writeFromInputStream (in, -1) == getSize())
                return true;
        }
        dest.deleteFile();
    }
    return false;
}

void File::findFileSystemRoots (Array<File>& destArray)  { destArray.add (File ("/")); }
bool File::isSymbolicLink() const                         { return getNativeLinkedTarget().isNotEmpty(); }

String File::getNativeLinkedTarget() const
{
    char buffer[4096];
    auto n = (int) readlink (getFullPathName().toRawUTF8(), buffer, sizeof (buffer) - 1);
    return String::fromUTF8 (buffer, jmax (0, n));
}

class DirectoryIterator::NativeIterator::Pimpl
{
public:
    Pimpl (const File& directory, const String& wc)
        : parentDir (File::addTrailingSeparator (directory.getFullPathName())),
          wildCard (wc), dir (opendir (directory.getFullPathName().toUTF8())) {}

    ~Pimpl()
    {
        if (dir != nullptr)
            closedir (dir);
    }

    bool next (String& filenameFound, bool* isDir, bool* isHidden, int64* fileSize,
               Time* modTime, Time* creationTime, bool* isReadOnly)
    {
        if (dir == nullptr)
            return false;
        while (auto* de = readdir (dir))
        {
            const auto name = String::fromUTF8 (de->d_name);
            if (! name.matchesWildcard (wildCard, true))
                continue;
            filenameFound = name;
            struct stat info;
            const bool ok = stat ((parentDir + name).toRawUTF8(), &info) == 0;
            if (isDir != nullptr)         *isDir = ok && S_ISDIR (info.st_mode);
            if (fileSize != nullptr)      *fileSize = ok ? (int64) info.st_size : 0;
            if (modTime != nullptr)       *modTime = Time (ok ? (int64) info.st_mtime * 1000 : 0);
            if (creationTime != nullptr)  *creationTime = Time (ok ? (int64) info.st_ctime * 1000 : 0);
            if (isReadOnly != nullptr)    *isReadOnly = false;
            if (isHidden != nullptr)      *isHidden = name.startsWithChar ('.');
            return true;
        }
        return false;
    }

private:
    String parentDir, wildCard;
    DIR* dir;
};

DirectoryIterator::NativeIterator::NativeIterator (const File& directory, const String& wildCardStr)
    : pimpl (new DirectoryIterator::NativeIterator::Pimpl (directory, wildCardStr)) {}

DirectoryIterator::NativeIterator::~NativeIterator() {}

bool DirectoryIterator::NativeIterator::next (String& filenameFound, bool* isDir, bool* isHidden, int64* fileSize,
                                              Time* modTime, Time* creationTime, bool* isReadOnly)
{
    return pimpl->next (filenameFound, isDir, isHidden, fileSize, modTime, creationTime, isReadOnly);
}

//==============================================================================
const char* const* juce_argv = nullptr;
int juce_argc = 0;

File File::getSpecialLocation (const SpecialLocationType type)
{
    const File home ("/home/web_user");
    switch (type)
    {
        case userHomeDirectory:               return home;
        case userDocumentsDirectory:          return home.getChildFile ("Documentos");
        case userMusicDirectory:              return home.getChildFile ("Documentos");
        case userMoviesDirectory:             return home.getChildFile ("Documentos");
        case userPicturesDirectory:           return home.getChildFile ("Documentos");
        case userDesktopDirectory:            return home.getChildFile ("Documentos");
        case userApplicationDataDirectory:    return home.getChildFile (".config");
        case commonDocumentsDirectory:
        case commonApplicationDataDirectory:  return File ("/opt");
        case globalApplicationsDirectory:     return File ("/usr");
        case tempDirectory:                   return File ("/tmp");
        case invokedExecutableFile:
        case currentExecutableFile:
        case currentApplicationFile:
        case hostApplicationPath:             return File ("/app/MIDIScoreRecordingSession");
        default: break;
    }
    return {};
}

bool File::isOnCDRomDrive() const      { return false; }
bool File::isOnHardDisk() const        { return true; }
bool File::isOnRemovableDrive() const  { return false; }
String File::getVersion() const        { return {}; }
bool File::moveToTrash() const         { return deleteRecursively(); }

void File::revealToUser() const
{
    // En el navegador: descargarlo
    MAIN_THREAD_EM_ASM ({ if (Module.juceDownload) Module.juceDownload (UTF8ToString ($0)); }, getFullPathName().toRawUTF8());
}

bool Process::openDocument (const String& fileName, const String&)
{
    if (fileName.startsWithIgnoreCase ("http:") || fileName.startsWithIgnoreCase ("https:") || fileName.startsWithIgnoreCase ("mailto:"))
    {
        MAIN_THREAD_EM_ASM ({ if (Module.juceOpenLink) Module.juceOpenLink (UTF8ToString ($0)); else window.open (UTF8ToString ($0), '_blank', 'noopener'); }, fileName.toRawUTF8());
        return true;
    }
    // Un archivo: el PDF se abre en otra pestaña (para verlo o imprimirlo); lo demás se descarga
    MAIN_THREAD_EM_ASM ({ if (Module.juceOpenFile) Module.juceOpenFile (UTF8ToString ($0)); }, fileName.toRawUTF8());
    return true;
}

void MemoryMappedFile::openInternal (const File&, AccessMode, bool) {}
MemoryMappedFile::~MemoryMappedFile() {}

void SystemStats::setApplicationCrashHandler (CrashHandlerFunction) {}

// Sin procesos hijos en el navegador
class ChildProcess::ActiveProcess
{
public:
    ActiveProcess (const StringArray&, int) {}
    bool isRunning() const noexcept             { return false; }
    int read (void*, int) noexcept              { return 0; }
    bool killProcess() const noexcept           { return true; }
    uint32 getExitCode() const noexcept         { return 1; }
    int childPID = 0;
};

bool ChildProcess::start (const String& command, int streamFlags)
{
    return start (StringArray::fromTokens (command, true), streamFlags);
}

bool ChildProcess::start (const StringArray&, int)  { return false; }

// Sin conexiones directas (la versión web no busca actualizaciones: siempre es la última)
class WebInputStream::Pimpl
{
public:
    Pimpl (WebInputStream&, const URL&, bool) {}
    void withExtraHeaders (const String&) {}
    void withCustomRequestCommand (const String&) {}
    void withConnectionTimeout (int) {}
    void withNumRedirectsToFollow (int) {}
    StringPairArray getRequestHeaders() const   { return {}; }
    StringPairArray getResponseHeaders() const  { return {}; }
    bool isError() const                        { return true; }
    void cancel() {}
    bool isExhausted()                          { return true; }
    int64 getPosition()                         { return 0; }
    int64 getTotalLength()                      { return -1; }
    int read (void*, int)                       { return 0; }
    bool setPosition (int64)                    { return false; }
    int getStatusCode()                         { return 0; }
    bool connect (WebInputStream::Listener*)    { return false; }
};

std::unique_ptr<URL::DownloadTask> URL::downloadToFile (const File&, const DownloadTaskOptions&)
{
    return {};
}

} // namespace juce

// La libc de Emscripten no trae wcsftime: se hace con strftime (los formatos de fecha son ASCII)
extern "C" size_t wcsftime (wchar_t* out, size_t max, const wchar_t* format, const struct tm* t)
{
    char fmt[256];
    size_t n = 0;
    for (; format[n] != 0 && n < sizeof (fmt) - 1; ++n)
        fmt[n] = (char) format[n];
    fmt[n] = 0;
    char buf[512];
    const size_t len = strftime (buf, sizeof (buf), fmt, t);
    if (len == 0 || len >= max)
        return 0;
    for (size_t i = 0; i < len; ++i)
        out[i] = (wchar_t) (unsigned char) buf[i];
    out[len] = 0;
    return len;
}

// Sin afinidad de procesador en el navegador
extern "C" int pthread_setaffinity_np (pthread_t, size_t, const struct cpu_set_t*) { return 0; }
