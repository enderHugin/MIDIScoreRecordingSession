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
            manager.log (T ("probando ") + name + (attempt > 1 ? T (" (2.º intento)") : juce::String()) + "  <" + fileOrIdentifier + ">");
            const auto outcome = runOnce (format, result, fileOrIdentifier);
            if (outcome.isEmpty())
            {
                manager.log ("  bien: " + juce::String (result.size()) + T (" tipo(s)"));
                return true;
            }
            manager.log ("  FALLO: " + outcome);
            if (shouldExit())
                break;
        }
        const juce::ScopedLock sl (failedLock);
        failed->addIfNotAlreadyThere (fileOrIdentifier);
        return false; // JUCE lo desactiva (lista negra) y sigue con el siguiente
    }

    void scanFinished() override { manager.log (T ("búsqueda terminada")); }

private:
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
            if (shouldExit())
            {
                child.kill();
                return T ("búsqueda cancelada");
            }
            if (juce::Time::getMillisecondCounter() - started > 120000)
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

PluginManager::PluginManager (juce::PropertiesFile& s) : settings (s)
{
    formats.addDefaultFormats();
    known.setCustomScanner (std::make_unique<OutOfProcessScanner> (*this, failed, failedLock));

    if (auto xml = settings.getXmlValue ("knownPlugins"))
        known.recreateFromXml (*xml);

    known.addChangeListener (this);
}

PluginManager::~PluginManager()
{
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

void PluginManager::retryFailed (const juce::StringArray& files, std::function<void()> done)
{
    struct Retry : public juce::ThreadWithProgressWindow
    {
        Retry (PluginManager& m, juce::StringArray f)
            : juce::ThreadWithProgressWindow (T ("Reintentando plugins..."), true, true), manager (m), files (std::move (f)) {}

        void run() override
        {
            for (int i = 0; i < files.size() && ! threadShouldExit(); ++i)
            {
                setProgress ((double) i / files.size());
                setStatusMessage (T ("Probando ") + juce::File::createFileWithoutCheckingPath (files[i]).getFileName());
                manager.known.removeFromBlacklist (files[i]);
                for (auto* format : manager.formats.getFormats())
                    if (format->fileMightContainThisPluginType (files[i]))
                    {
                        juce::OwnedArray<juce::PluginDescription> found;
                        manager.known.scanAndAddFile (files[i], false, found, *format);
                    }
            }
        }

        PluginManager& manager;
        juce::StringArray files;
    };

    {
        const juce::ScopedLock sl (failedLock);
        for (auto& f : files)
            failed->removeString (f);
    }
    log (T ("reintento de ") + juce::String (files.size()) + " plugin(s)");
    auto* retry = new Retry (*this, files);
    retry->launchThread();
    // Al terminar, el propio ThreadWithProgressWindow se cierra; esperamos y avisamos
    auto check = std::make_shared<std::function<void()>>();
    *check = [retry, done, check]
    {
        if (retry->isThreadRunning())
        {
            juce::Timer::callAfterDelay (200, *check);
            return;
        }
        delete retry;
        if (done) done();
    };
    juce::Timer::callAfterDelay (200, *check);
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

void PluginManager::showScanner()
{
    installSpanishPluginTexts();
    {
        const juce::ScopedLock sl (failedLock);
        failed->clear();
    }

    /** La lista de JUCE con una barra abajo: buscar, reintentar los que fallaron y ver el registro. */
    struct Panel : public juce::Component, private juce::ChangeListener, private juce::Timer
    {
        explicit Panel (PluginManager& m)
            : manager (m), list (m.formats, m.known, m.deadMansPedalFile(), &m.settings, true)
        {
            addAndMakeVisible (list);
            scanButton.setButtonText (T ("Buscar plugins nuevos"));
            retryButton.setButtonText (T ("Reintentar los que fallaron"));
            logButton.setButtonText (T ("Ver registro"));
            info.setText (T ("Cada plugin se prueba en un proceso aparte: si uno falla, el programa no se cierra y sigue con el siguiente."),
                          juce::dontSendNotification);
            info.setFont (juce::FontOptions (12.0f));
            info.setColour (juce::Label::textColourId, juce::Colours::white);
            for (auto* c : std::initializer_list<juce::Component*> { &scanButton, &retryButton, &logButton, &info })
                addAndMakeVisible (c);
            scanButton.onClick = [this]
            {
                for (auto* f : manager.formats.getFormats())
                    if (f->canScanForPlugins())
                    {
                        list.scanFor (*f);
                        break;
                    }
            };
            retryButton.onClick = [this] { retry(); };
            logButton.onClick = [this] { manager.logFile().startAsProcess(); };
            manager.known.addChangeListener (this);
            startTimer (500);
            refreshRetry();
            setSize (780, 560);
        }

        ~Panel() override { manager.known.removeChangeListener (this); }

        void resized() override
        {
            auto r = getLocalBounds();
            auto bar = r.removeFromBottom (64).reduced (8);
            info.setBounds (bar.removeFromBottom (20));
            bar.removeFromBottom (4);
            scanButton.setBounds (bar.removeFromLeft (180));
            bar.removeFromLeft (8);
            retryButton.setBounds (bar.removeFromLeft (260));
            logButton.setBounds (bar.removeFromRight (120));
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

        void refreshRetry()
        {
            const int n = toRetry().size();
            retryButton.setEnabled (n > 0);
            retryButton.setButtonText (T ("Reintentar los que fallaron") + (n > 0 ? " (" + juce::String (n) + ")" : juce::String()));
        }

        void retry()
        {
            const auto files = toRetry();
            if (files.isEmpty())
                return;
            juce::Component::SafePointer<Panel> self (this);
            manager.retryFailed (files, [self]
            {
                if (self == nullptr) return;
                self->refreshRetry();
                const auto still = self->toRetry();
                juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::InfoIcon, T ("Plugins"),
                    still.isEmpty() ? T ("Ahora se han cargado todos.")
                                    : T ("Siguen fallando:\n\n") + still.joinIntoString ("\n")
                                          + T ("\n\nEn «Ver registro» está el motivo de cada uno."));
            });
        }

        void changeListenerCallback (juce::ChangeBroadcaster*) override { refreshRetry(); }
        void timerCallback() override { refreshRetry(); }

        PluginManager& manager;
        juce::PluginListComponent list;
        juce::TextButton scanButton, retryButton, logButton;
        juce::Label info;
    };

    juce::DialogWindow::LaunchOptions options;
    options.content.setOwned (new Panel (*this));
    options.dialogTitle = T ("Plugins VST3");
    options.dialogBackgroundColour = juce::Colours::darkgrey;
    options.escapeKeyTriggersCloseButton = true;
    options.useNativeTitleBar = true;
    options.resizable = true;
    options.launchAsync();
}
} // namespace ss
