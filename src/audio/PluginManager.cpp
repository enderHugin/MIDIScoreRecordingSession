// PluginManager.cpp
#include "PluginManager.h"

namespace ss
{
namespace
{
juce::String T (const char* utf8) { return juce::String::fromUTF8 (utf8); }

/** Analiza cada plugin en un proceso aparte (el propio programa con --escanear-plugin).
    Si un plugin se cuelga o hace que se cierre, el programa sigue: se reintenta una vez y,
    si vuelve a fallar, queda desactivado (en rojo en la lista) y anotado en el registro. */
class OutOfProcessScanner : public juce::KnownPluginList::CustomScanner
{
public:
    OutOfProcessScanner (const PluginManager& m, std::shared_ptr<juce::StringArray> failedList, juce::CriticalSection& lock)
        : manager (m), failed (std::move (failedList)), failedLock (lock) {}

    bool findPluginTypesFor (juce::AudioPluginFormat& format, juce::OwnedArray<juce::PluginDescription>& result,
                             const juce::String& fileOrIdentifier) override
    {
        const auto name = juce::File::createFileWithoutCheckingPath (fileOrIdentifier).getFileName();
        for (int attempt = 1; attempt <= 2; ++attempt)
        {
            if (attempt > 1 && onRetry) onRetry();
            manager.log (T ("probando ") + name + (attempt > 1 ? T (" (2.º intento)") : juce::String()) + "  <" + fileOrIdentifier + ">");
            const auto outcome = runOnce (format, result, fileOrIdentifier);
            if (outcome.isEmpty())
            {
                manager.log ("  bien: " + juce::String (result.size()) + T (" tipo(s)"));
                return true;
            }
            if (gone()) // cancelada: ni bien ni mal (se probará la próxima vez)
            {
                manager.log (T ("  búsqueda cancelada"));
                return true;
            }
            manager.log ("  FALLO: " + outcome);
        }
        const juce::ScopedLock sl (failedLock);
        failed->addIfNotAlreadyThere (fileOrIdentifier);
        return false; // JUCE lo desactiva (lista negra) y sigue con el siguiente
    }

    void scanFinished() override { manager.log (T ("búsqueda terminada")); }

private:
    bool gone() const { return shouldExit() || juce::Thread::currentThreadShouldExit(); }

    /** Devuelve "" si fue bien, o el motivo del fallo. */
    juce::String runOnce (juce::AudioPluginFormat& format, juce::OwnedArray<juce::PluginDescription>& result,
                          const juce::String& fileOrIdentifier)
    {
        auto out = juce::File::createTempFile (".xml");
        juce::ChildProcess child;
        const juce::StringArray args { juce::File::getSpecialLocation (juce::File::currentExecutableFile).getFullPathName(),
                                       PluginManager::helperFlag, format.getName(), fileOrIdentifier, out.getFullPathName() };
        if (! child.start (args, 0))
            return T ("no se pudo lanzar el proceso de análisis");

        const auto started = juce::Time::getMillisecondCounter();
        while (child.isRunning())
        {
            if (gone())
            {
                child.kill();
                out.deleteFile();
                return T ("búsqueda cancelada");
            }
            if (juce::Time::getMillisecondCounter() - started > (juce::uint32) PluginManager::longestTest * 1000)
            {
                child.kill();
                out.deleteFile();
                return T ("se quedó colgado más de 2 minutos");
            }
            child.waitForProcessToFinish (100);
        }
        const auto code = child.getExitCode();
        const auto xml = juce::parseXML (out);
        out.deleteFile();
        if (code != 0 || xml == nullptr)
            return T ("el plugin hizo que se cerrara") + (code != 0 ? T (" (código ") + juce::String::toHexString ((int) code) + ")" : juce::String());
        for (auto* e : xml->getChildIterator())
        {
            auto desc = std::make_unique<juce::PluginDescription>();
            if (desc->loadFromXml (*e))
                result.add (desc.release());
        }
        return {};
    }

    const PluginManager& manager;
    std::shared_ptr<juce::StringArray> failed;
    juce::CriticalSection& failedLock;

public:
    std::function<void()> onRetry;
};

/** La ventana de plugins de JUCE, en castellano. */
void installSpanishPluginTexts()
{
    static bool done = false;
    if (done) return;
    done = true;
    juce::String map = "language: Spanish\n";
    const char* pairs[][2] = {
        { "Options", "Opciones" },
        { "Options...", "Opciones..." },
        { "change...", "cambiar..." },
        { "Clear list", "Vaciar la lista" },
        { "Remove selected plug-in from list", "Quitar de la lista el plugin elegido" },
        { "Remove any plug-ins whose files no longer exist", "Quitar los plugins cuyos archivos ya no existen" },
        { "Show folder containing selected plug-in", "Abrir la carpeta del plugin elegido" },
        { "Remove plug-in from list", "Quitar de la lista" },
        { "Show folder containing plug-in", "Abrir la carpeta del plugin" },
        { "Sort alphabetically", "Ordenar alfabéticamente" },
        { "Sort by format", "Ordenar por formato" },
        { "Sort by category", "Ordenar por categoría" },
        { "Sort by manufacturer", "Ordenar por fabricante" },
        { "Scan complete", "Búsqueda terminada" },
        { "Scanning for plug-ins...", "Buscando plugins..." },
        { "Searching for all possible plug-in files...", "Buscando archivos de plugins..." },
        { "Testing", "Probando" },
        { "Name", "Nombre" },
        { "Format", "Formato" },
        { "Category", "Categoría" },
        { "Manufacturer", "Fabricante" },
        { "Description", "Descripción" },
        { "Cancel", "Cancelar" },
        { "Scan", "Buscar" },
        { "Select folders to scan...", "Elegir las carpetas donde buscar..." },
        { "Select a folder to search", "Elige una carpeta donde buscar" },
        { "Deactivated after failing to initialise correctly", "Desactivado: se cerró o no se pudo cargar al probarlo" },
        { "Scan for new or updated VST3 plug-ins", "Buscar plugins VST3 nuevos o actualizados" },
        { "The following files encountered fatal errors during validation",
          "Estos plugins hicieron que se cerrara el análisis (el programa siguió; quedan desactivados, en rojo)" },
        { "The following files appeared to be plugin files, but failed to load correctly",
          "Estos archivos parecen plugins, pero no se pudieron cargar" },
    };
    for (auto& p : pairs)
        map << "\"" << p[0] << "\" = \"" << T (p[1]) << "\"\n";
    juce::LocalisedStrings::setCurrentMappings (new juce::LocalisedStrings (map, false));
}
} // namespace

//============================================================================== la búsqueda, en su hilo
class PluginManager::ScanThread : public juce::Thread
{
public:
    ScanThread (PluginManager& m, juce::FileSearchPath f, juce::StringArray given, bool again)
        : juce::Thread (T ("Búsqueda de plugins")), manager (m), folders (std::move (f)), files (std::move (given)), retry (again) {}
    ~ScanThread() override { stopThread (10000); }

    void run() override
    {
        struct Job { juce::AudioPluginFormat* format; juce::String file; };
        std::vector<Job> jobs;
        int already = 0;
        const bool search = files.isEmpty();
        for (auto* format : manager.formats.getFormats())
        {
            if (threadShouldExit()) break;
            if (search && ! format->canScanForPlugins()) continue;
            const auto all = search ? format->searchPathsForPlugins (folders, true, true) : files;
            const auto blocked = manager.known.getBlacklistedFiles();
            for (auto& f : all)
            {
                if (! search) { if (format->fileMightContainThisPluginType (f)) jobs.push_back ({ format, f }); }
                else if (blocked.contains (f) || manager.known.isListingUpToDate (f, *format)) ++already;
                else jobs.push_back ({ format, f });
            }
        }
        manager.change ([&] (Scan& s) { s.listing = false; s.total = (int) jobs.size(); s.already = already; });
        for (auto& job : jobs)
        {
            if (threadShouldExit()) break;
            manager.change ([&] (Scan& s)
            {
                s.current = juce::File::createFileWithoutCheckingPath (job.file).getFileNameWithoutExtension();
                s.currentSince = juce::Time::getMillisecondCounter();
                s.attempt = 1;
            });
            manager.known.removeFromBlacklist (job.file);
            juce::OwnedArray<juce::PluginDescription> found;
            manager.known.scanAndAddFile (job.file, false, found, *job.format);
            if (threadShouldExit()) break;
            const bool bad = manager.known.getBlacklistedFiles().contains (job.file);
            manager.change ([&] (Scan& s) { ++s.done; s.found += found.size(); s.failed += bad ? 1 : 0; });
        }
        manager.log (threadShouldExit() ? T ("búsqueda cancelada") : T ("búsqueda terminada"));
        manager.change ([&] (Scan& s) { s.running = s.listing = false; s.current.clear(); s.cancelled = threadShouldExit(); });
        juce::MessageManager::callAsync ([m = juce::WeakReference<PluginManager> (&manager)]
        {
            if (m != nullptr && m->onScanFinished) m->onScanFinished (m->scan());
        });
    }

private:
    PluginManager& manager;
    juce::FileSearchPath folders;
    juce::StringArray files;
    const bool retry;
};

void PluginManager::change (const std::function<void (Scan&)>& what)
{
    const juce::ScopedLock sl (stateLock);
    what (state);
}

PluginManager::Scan PluginManager::scan() const
{
    const juce::ScopedLock sl (stateLock);
    return state;
}

void PluginManager::launch (std::unique_ptr<ScanThread> t)
{
    scanner = std::move (t);
    scanner->startThread();
}

void PluginManager::startScan (const juce::FileSearchPath& folders)
{
    if (scan().running) return;
    change ([] (Scan& s) { s = {}; s.running = s.listing = true; });
    { const juce::ScopedLock sl (failedLock); failed->clear(); }
    log (T ("búsqueda en ") + folders.toString());
    launch (std::make_unique<ScanThread> (*this, folders, juce::StringArray(), false));
}

void PluginManager::startScan (const juce::StringArray& files, bool retry)
{
    if (scan().running || files.isEmpty()) return;
    change ([retry] (Scan& s) { s = {}; s.running = s.listing = true; s.retry = retry; });
    {
        const juce::ScopedLock sl (failedLock);
        for (auto& f : files) failed->removeString (f);
    }
    log ((retry ? T ("reintento de ") : T ("se prueban ")) + juce::String (files.size()) + T (" plugin(s)"));
    launch (std::make_unique<ScanThread> (*this, juce::FileSearchPath(), files, retry));
}

void PluginManager::cancelScan()
{
    if (scanner != nullptr) scanner->signalThreadShouldExit(); // (el proceso que prueba el plugin se cierra al momento)
}

juce::String PluginManager::describe (const Scan& s)
{
    const auto count = [] (int n, const char* one, const char* many) { return juce::String (n) + " " + T (n == 1 ? one : many); };
    if (s.running && s.listing) return T ("Mirando qué plugins hay en las carpetas...");
    if (s.running)
        return T ("Probando ") + s.current + (s.attempt > 1 ? T (" (2.º intento)") : juce::String());
    if (s.cancelled) return T ("Búsqueda cancelada. ") + (s.found > 0 ? count (s.found, "plugin encontrado", "plugins encontrados") + T (" hasta ahí.") : juce::String());
    if (s.total == 0)
        return s.already > 0 ? T ("Nada nuevo: ") + count (s.already, "archivo ya estaba mirado.", "archivos ya estaban mirados.") : T ("No hay plugins en esas carpetas.");
    if (s.retry && s.failed == 0) return T ("Ahora se han cargado todos.");
    auto text = s.found == 0 ? T ("Ningún plugin nuevo") : count (s.found, "plugin nuevo", "plugins nuevos");
    if (s.failed > 0) text << T (". ") << count (s.failed, "archivo falla", "archivos fallan") << T (" (en rojo en la lista; el motivo, en «Ver registro»)");
    return text + ".";
}

PluginManager::PluginManager (juce::PropertiesFile& s) : settings (s)
{
    formats.addDefaultFormats();
    auto separate = std::make_unique<OutOfProcessScanner> (*this, failed, failedLock);
    separate->onRetry = [this] { change ([] (Scan& st) { st.attempt = 2; st.currentSince = juce::Time::getMillisecondCounter(); }); };
    known.setCustomScanner (std::move (separate));

    if (auto xml = settings.getXmlValue ("knownPlugins"))
        known.recreateFromXml (*xml);

    known.addChangeListener (this);
}

PluginManager::~PluginManager()
{
    onScanFinished = nullptr;
    scanner.reset();
    known.removeChangeListener (this);
}

juce::File PluginManager::deadMansPedalFile() const
{
    return settings.getFile().getSiblingFile ("plugins-bloqueados.txt");
}

juce::Array<juce::PluginDescription> PluginManager::instruments() const
{
    juce::Array<juce::PluginDescription> result;
    for (auto& d : known.getTypes())
        if (d.isInstrument)
            result.add (d);
    return result;
}

juce::Array<juce::PluginDescription> PluginManager::effects() const
{
    juce::Array<juce::PluginDescription> result;
    for (auto& d : known.getTypes())
        if (! d.isInstrument)
            result.add (d);
    std::sort (result.begin(), result.end(), [] (const auto& a, const auto& b)
    {
        return a.manufacturerName + a.name < b.manufacturerName + b.name;
    });
    return result;
}

void PluginManager::changeListenerCallback (juce::ChangeBroadcaster*)
{
    if (auto xml = known.createXml())
    {
        settings.setValue ("knownPlugins", xml.get());
        settings.saveIfNeeded();
    }
}

juce::File PluginManager::logFile() const
{
    return settings.getFile().getSiblingFile ("plugins-registro.txt");
}

void PluginManager::log (const juce::String& message) const
{
    static juce::CriticalSection logLock;
    const juce::ScopedLock sl (logLock);
    auto f = logFile();
    f.getParentDirectory().createDirectory();
    if (f.getSize() > 512 * 1024) // que no crezca sin fin
        f.replaceWithText ({});
    f.appendText (juce::Time::getCurrentTime().formatted ("%Y-%m-%d %H:%M:%S  ") + message + "\n", false, false, "\n");
}

juce::StringArray PluginManager::failedInLastScan() const
{
    const juce::ScopedLock sl (failedLock);
    return *failed;
}

#if JUCE_WINDOWS
extern "C" __declspec (dllimport) unsigned int __stdcall SetErrorMode (unsigned int);
#endif

int PluginManager::runScanHelper (const juce::String& formatName, const juce::String& fileOrIdentifier, const juce::File& out)
{
   #if JUCE_WINDOWS
    // Si el plugin hace que se cierre, que Windows no saque su ventana de error (dejaría esperando la búsqueda)
    SetErrorMode (0x0001 /* SEM_FAILCRITICALERRORS */ | 0x0002 /* SEM_NOGPFAULTERRORBOX */);
   #endif
    juce::AudioPluginFormatManager fm;
    fm.addDefaultFormats();
    for (auto* format : fm.getFormats())
    {
        if (format->getName() != formatName)
            continue;
        juce::OwnedArray<juce::PluginDescription> found;
        format->findAllTypesForFile (found, fileOrIdentifier);
        juce::XmlElement root ("PLUGINS");
        for (auto* d : found)
            root.addChildElement (d->createXml().release());
        return root.writeTo (out) ? 0 : 3;
    }
    return 2;
}

namespace
{
/** La lista de JUCE, sin su búsqueda: aquella se hacía en el hilo de la ventana, que se quedaba parada. */
struct PluginTable : public juce::PluginListComponent
{
    explicit PluginTable (PluginManager& m, juce::PropertiesFile& props)
        : juce::PluginListComponent (m.formats, m.known, m.deadMansPedalFile(), &props, true), manager (m)
    {
        setOptionsButtonText (T ("Opciones..."));
        getOptionsButton().onClick = [this]
        {
            // Su menú, menos «Scan for...» (buscar está en su botón, abajo)
            auto all = createOptionsMenu();
            juce::PopupMenu menu;
            bool any = false, line = false;
            for (juce::PopupMenu::MenuItemIterator it (all); it.next();)
            {
                auto item = it.getItem();
                if (item.isSeparator) { line = any; continue; }
                if (item.text.startsWith ("Scan for")) continue;
                if (item.text.startsWith ("Remove all ")) item.text = T ("Quitar todos los ") + item.text.fromFirstOccurrenceOf ("Remove all ", false, false).upToFirstOccurrenceOf (" plug-ins", false, false);
                if (line) menu.addSeparator();
                menu.addItem (std::move (item));
                any = true; line = false;
            }
            menu.showMenuAsync (juce::PopupMenu::Options().withDeletionCheck (*this).withTargetComponent (getOptionsButton()));
        };
    }
    // Un plugin soltado encima: se prueba igual, en su hilo
    bool isInterestedInFileDrag (const juce::StringArray& files) override { return ! manager.scan().running && ! files.isEmpty(); }
    void filesDropped (const juce::StringArray& files, int, int) override { manager.startScan (files, false); }
    PluginManager& manager;
};

/** Cómo va la búsqueda: la barra, lo que se está probando y cuánto lleva. */
struct ScanProgress : public juce::Component, private juce::Timer
{
    explicit ScanProgress (PluginManager& m) : manager (m)
    {
        bar.setPercentageDisplay (false);
        addAndMakeVisible (bar);
        for (auto* l : { &text, &detail }) { l->setMinimumHorizontalScale (1.0f); l->setBorderSize ({}); addAndMakeVisible (*l); }
        text.setFont (juce::FontOptions (14.0f, juce::Font::bold));
        detail.setFont (juce::FontOptions (12.5f));
        update();
        startTimerHz (8);
    }
    void resized() override
    {
        auto r = getLocalBounds();
        text.setBounds (r.removeFromTop (20));
        bar.setBounds (r.removeFromTop (16).reduced (0, 1));
        r.removeFromTop (2);
        detail.setBounds (r.removeFromTop (18));
    }
    void update()
    {
        const auto s = manager.scan();
        bar.setVisible (s.running);
        value = s.listing || s.total == 0 ? -1.0 : (double) s.done / s.total;
        auto line = PluginManager::describe (s);
        juce::String more;
        if (s.running && ! s.listing)
        {
            line << T (" · ") << (s.done + 1) << T (" de ") << s.total;
            const int seconds = (int) ((juce::Time::getMillisecondCounter() - s.currentSince) / 1000);
            more << T ("Encontrados: ") << s.found << (s.failed > 0 ? T (" · Fallan: ") + juce::String (s.failed) : juce::String())
                 << (s.already > 0 ? T (" · Ya estaban: ") + juce::String (s.already) : juce::String());
            if (seconds >= 3) more << T (" · Este lleva ") << seconds << T (" s") << (seconds >= 10 ? T (" (a los ") + juce::String (PluginManager::longestTest / 60) + T (" minutos se salta)") : juce::String());
        }
        else if (! s.running)
            more = T ("Cada plugin se prueba aparte: si uno falla, el programa sigue con el siguiente. Mientras busca, puedes cerrar esta ventana y seguir con lo tuyo.");
        if (! s.running && s.total == 0 && s.already == 0 && ! s.cancelled && ! searched) line.clear();
        searched = searched || s.running;
        text.setText (line, juce::dontSendNotification);
        detail.setText (more, juce::dontSendNotification);
    }
    void timerCallback() override { update(); }

    PluginManager& manager;
    double value = 0.0;
    bool searched = false;
    juce::ProgressBar bar { value };
    juce::Label text, detail;
};
} // namespace

std::unique_ptr<juce::Component> PluginManager::createPanel()
{
    installSpanishPluginTexts();

    /** La lista, y debajo: buscar, cómo va, reintentar los que fallaron y ver el registro. */
    struct Panel : public juce::Component, private juce::Timer
    {
        Panel (PluginManager& m, juce::PropertiesFile& props) : manager (m), settings (props), list (m, props), progress (m)
        {
            addAndMakeVisible (list);
            logButton.setButtonText (T ("Ver registro"));
            for (auto* c : std::initializer_list<juce::Component*> { &scanButton, &retryButton, &logButton, &progress })
                addAndMakeVisible (c);
            scanButton.onClick = [this]
            {
                if (manager.scan().running) manager.cancelScan();
                else                        askFolders();
            };
            retryButton.onClick = [this] { manager.startScan (toRetry(), true); refresh(); };
            logButton.onClick = [this] { manager.logFile().startAsProcess(); };
            startTimer (250);
            refresh();
            setSize (780, 560);
        }

        void resized() override
        {
            auto r = getLocalBounds();
            auto bottom = r.removeFromBottom (106).reduced (8);
            auto bar = bottom.removeFromBottom (30);
            progress.setBounds (bottom.withTrimmedBottom (4));
            scanButton.setBounds (bar.removeFromLeft (180));
            bar.removeFromLeft (8);
            logButton.setBounds (bar.removeFromRight (juce::jmin (120, bar.getWidth() / 3)));
            bar.removeFromRight (8);
            retryButton.setBounds (bar.removeFromLeft (juce::jmin (260, bar.getWidth())));
            list.setBounds (r);
        }

        juce::StringArray toRetry() const
        {
            // Los que fallaron ahora y los que ya estaban desactivados de antes
            auto files = manager.failedInLastScan();
            for (auto& f : manager.known.getBlacklistedFiles())
                files.addIfNotAlreadyThere (f);
            return files;
        }

        void refresh()
        {
            const bool running = manager.scan().running;
            const int n = toRetry().size();
            scanButton.setButtonText (running ? T ("Cancelar la búsqueda") : T ("Buscar plugins nuevos"));
            retryButton.setEnabled (n > 0 && ! running);
            retryButton.setButtonText (T ("Reintentar los que fallaron") + (n > 0 ? " (" + juce::String (n) + ")" : juce::String()));
            list.getOptionsButton().setEnabled (! running);
        }

        /** En qué carpetas (se recuerdan). */
        void askFolders()
        {
            juce::AudioPluginFormat* format = nullptr;
            for (auto* f : manager.formats.getFormats())
                if (f->canScanForPlugins()) { format = f; break; }
            if (format == nullptr) return;
            folders = std::make_unique<juce::FileSearchPathListComponent>();
            folders->setSize (500, 260);
            folders->setPath (juce::PluginListComponent::getLastSearchPath (settings, *format));
            window = std::make_unique<juce::AlertWindow> (T ("Elegir las carpetas donde buscar..."), juce::String(), juce::MessageBoxIconType::NoIcon, this);
            window->addCustomComponent (folders.get());
            window->addButton (T ("Buscar"), 1, juce::KeyPress (juce::KeyPress::returnKey));
            window->addButton (T ("Cancelar"), 0, juce::KeyPress (juce::KeyPress::escapeKey));
            window->enterModalState (true, juce::ModalCallbackFunction::create ([self = juce::Component::SafePointer<Panel> (this), format] (int result)
            {
                if (self == nullptr) return;
                const auto path = self->folders->getPath();
                self->window->setVisible (false);
                if (result == 0) return;
                juce::PluginListComponent::setLastSearchPath (self->settings, *format, path);
                self->settings.saveIfNeeded();
                self->manager.startScan (path);
                self->refresh();
            }), false);
        }

        void timerCallback() override { refresh(); }

        PluginManager& manager;
        juce::PropertiesFile& settings;
        PluginTable list;
        ScanProgress progress;
        juce::TextButton scanButton, retryButton, logButton;
        std::unique_ptr<juce::FileSearchPathListComponent> folders;
        std::unique_ptr<juce::AlertWindow> window;
    };

    return std::make_unique<Panel> (*this, settings);
}
} // namespace ss
