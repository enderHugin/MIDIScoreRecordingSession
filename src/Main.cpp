// Main.cpp
#include "util/AppLog.h"
#include <iostream>
#include "transcribe/Transkun.h"
#include "transcribe/OnnxBackend.h"
#include "transcribe/PianoArrange.h"
#include "ui/MainComponent.h"
#include "ui/Style.h"
#include "audio/PluginManager.h"
#include "audio/GmMap.h"
#include "ui/PianoTranscriber.h"
#include "ui/FileAssociations.h"
#include "update/Updater.h"
#include "util/Store.h"

namespace ss
{
/** Diagnóstico (--medir-pintado): cuánto tarda en dibujarse cada parte de la ventana. */
bool measurePainting = false;

void printPaintTimes (juce::Component& window)
{
    struct Row { juce::String name; double ms; };
    std::vector<Row> rows;
    auto measure = [] (juce::Component& c)
    {
        juce::Image img (juce::Image::ARGB, juce::jmax (1, c.getWidth()), juce::jmax (1, c.getHeight()), true);
        const int n = 20;
        const auto t0 = juce::Time::getMillisecondCounterHiRes();
        for (int i = 0; i < n; ++i)
        {
            juce::Graphics g (img);
            c.paintEntireComponent (g, true);
        }
        return (juce::Time::getMillisecondCounterHiRes() - t0) / n;
    };
    std::function<void (juce::Component&, int, const juce::String&)> walk = [&] (juce::Component& c, int depth, const juce::String& path)
    {
        if (! c.isVisible() || c.getWidth() <= 0 || c.getHeight() <= 0)
            return;
        auto name = c.getName().isNotEmpty() ? c.getName() : juce::String (typeid (c).name());
        const auto full = path.isEmpty() ? name : path + " / " + name;
        rows.push_back ({ full + " (" + juce::String (c.getWidth()) + "x" + juce::String (c.getHeight()) + ")", measure (c) });
        if (depth < 3)
            for (auto* child : c.getChildren())
                walk (*child, depth + 1, full);
    };
    walk (window, 0, {});
    std::sort (rows.begin(), rows.end(), [] (const Row& a, const Row& b) { return a.ms > b.ms; });
    for (size_t i = 0; i < juce::jmin<size_t> (40, rows.size()); ++i)
        std::cout << juce::String (rows[i].ms, 2) << " ms  " << rows[i].name << std::endl;
}

class MainWindow : public juce::DocumentWindow
{
public:
   #if JUCE_LINUX
    /** JUCE 8.0.4, en Linux, no marca como redimensionable una ventana con la barra de título del sistema:
        el gestor de ventanas la dejaba de un tamaño fijo (no se podía agrandar, achicar ni maximizar; en una
        pantalla pequeña, más grande que ella). Las versiones nuevas de JUCE ya lo hacen así. */
    int getDesktopWindowStyleFlags() const override
    {
        auto flags = juce::DocumentWindow::getDesktopWindowStyleFlags();
        if (isResizable())
            flags |= juce::ComponentPeer::windowIsResizable;
        return flags;
    }
   #endif

   #if JUCE_LINUX
    /** En Linux, JUCE enseña la ventana en cuanto existe (al ponerle la barra de título la trae al frente, y eso
        la hace visible): se veía una ventanita vacía arriba a la izquierda mientras se cargaba el programa.
        Así que no se crea hasta que está todo dentro y con su tamaño. */
    static constexpr bool createAtOnce = false;
   #else
    static constexpr bool createAtOnce = true;
   #endif

    MainWindow() : juce::DocumentWindow ("MIDI Score Recording Session", juce::Colour (0xffd9d5cc),
                                         juce::DocumentWindow::allButtons, createAtOnce)
    {
        setUsingNativeTitleBar (true);
        content = new MainComponent();
        content->onTitleChanged = [this] (const juce::String& title) { setName (title); };
        setContentOwned (content, true);
        setMenuBar (content);
       #if JUCE_WASM
        // En el navegador la ventana es la página entera
        setUsingNativeTitleBar (false);
        setTitleBarHeight (0);
        setResizable (false, false);
        setResizeLimits (320, 240, 100000, 100000);
        setFullScreen (true);
        setVisible (true);
       #else
        setResizable (true, false);
        setResizeLimits (900, 600, 10000, 10000);
        centreWithSize (1320, 860);
        if (! createAtOnce)
            addToDesktop();
        setVisible (true);
        // En una pantalla pequeña (un portátil de 1366x768...) esa ventana no cabe (con su barra de título y
        // la del escritorio): se abre maximizada, del tamaño de la pantalla. Una vez visible, para que el
        // gestor de ventanas lo atienda
        if (const auto* display = juce::Desktop::getInstance().getDisplays().getDisplayForRect (getScreenBounds()))
            if (const auto area = display->userArea; area.getWidth() < 1320 + 40 || area.getHeight() < 860 + 60)
            {
                // (y, por si el gestor de ventanas no maximiza, ya de un tamaño que cabe)
                centreWithSize (juce::jmin (1320, area.getWidth() - 40), juce::jmin (860, area.getHeight() - 60));
                juce::MessageManager::callAsync ([safe = juce::Component::SafePointer<MainWindow> (this)]
                {
                    if (safe != nullptr)
                        safe->setFullScreen (true);
                });
            }
       #endif
        juce::MessageManager::callAsync ([safe = juce::Component::SafePointer<MainWindow> (this)]
        {
            if (safe != nullptr && safe->content != nullptr)
            {
                ss::style::setMainWindow (safe.getComponent()); // las demás ventanas, por encima de esta (antes de abrir la paleta)
                safe->content->restoreFloatingWindows();
                safe->content->restoreIcons();
                safe->content->focusScore();
            }
        });
        if (measurePainting)
            juce::Timer::callAfterDelay (3000, [safe = juce::Component::SafePointer<MainWindow> (this)]
            {
                if (safe != nullptr)
                    printPaintTimes (*safe);
                juce::JUCEApplication::getInstance()->systemRequestedQuit();
            });
    }

    /** Teclas que ningún componente ha atendido (por ejemplo, si nada tiene el foco). */
    bool keyPressed (const juce::KeyPress& key) override
    {
        return content != nullptr && content->keyPressed (key);
    }

    ~MainWindow() override
    {
        setMenuBar (nullptr);
        clearContentComponent();
    }

    void closeButtonPressed() override
    {
        juce::JUCEApplication::getInstance()->systemRequestedQuit();
    }

    MainComponent* content = nullptr;
};

#if ! JUCE_WASM
static int runTranscriptionTest (const juce::String& modelDir, const juce::String& lib, const juce::String& audioPath,
                                 const juce::String& outBase, const juce::String& key, const juce::String& timeSig)
{
    juce::String error;
    ss::transkun::Info info;
    juce::MemoryBlock frontend;
    const juce::File dir (modelDir);
    dir.getChildFile ("transkun-frontend.bin").loadFileAsData (frontend);
    juce::AudioBuffer<float> audio;
    std::vector<ss::transkun::Note> notes;
    ss::arrange::Result res;
    const auto t0 = juce::Time::getMillisecondCounterHiRes();
    bool ok = info.load (dir.getChildFile ("transkun.json").loadFileAsString(), frontend, error)
           && ss::transkun::loadAudio (juce::File (audioPath), audio, error);
    if (ok)
    {
        auto backend = ss::transkun::openBackend (dir, juce::File (lib), {}, error);
        ok = backend != nullptr;
        if (ok)
        {
            ss::transkun::Engine engine (info, *backend);
            ok = engine.transcribe (audio, notes, error);
        }
    }
    if (ok)
    {
        ss::arrange::Options o;
        o.key = key;
        o.timeSig = timeSig;
        o.title = juce::File (outBase).getFileName();
        ok = ss::arrange::arrange (notes, o, res, error);
    }
    if (ok)
        for (auto [mf, suf] : { std::pair<juce::MidiFile*, const char*> { &res.variable, ".mid" },
                                { &res.fixed, "_partitura.mid" }, { &res.raw, "_crudo.mid" } })
        {
            juce::File f (outBase + suf);
            f.deleteFile();
            juce::FileOutputStream os (f);
            ok = ok && os.openedOk() && mf->writeTo (os);
        }
    std::cout << (ok ? "transcripcion: ok, " : "transcripcion: FALLO, ") << res.notes << " notas, " << res.measures
              << " compases, " << ss::arrange::keyName (res.key) << ", "
              << juce::roundToInt ((juce::Time::getMillisecondCounterHiRes() - t0) / 1000.0) << " s "
              << error << std::endl;
    return ok ? 0 : 1;
}
#else
static int runTranscriptionTest (const juce::String&, const juce::String&, const juce::String&, const juce::String&,
                                 const juce::String&, const juce::String&) { return 1; }
#endif

/** Autoprueba de la versión de la tienda, sin ventanas (--probar-tienda <archivo>): ¿cumple el programa, tal como
    está instalado, lo que pide la tienda? Escribe una línea por comprobación («ok» o «FALLO») y devuelve 0 si
    todo va bien. La usa la integración continua, con el paquete instalado en un Windows de verdad.
    (Las líneas van sin acentos: las lee un script de Windows PowerShell.) */
static int runStoreSelfTest (const juce::File& report)
{
    juce::StringArray lines;
    int failures = 0;
    auto check = [&] (bool good, const juce::String& what)
    {
        lines.add ((good ? "ok    " : "FALLO ") + what);
        if (! good) ++failures;
    };
    const auto exeDir = juce::File::getSpecialLocation (juce::File::currentExecutableFile).getParentDirectory();
    const auto dataDir = juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory).getChildFile ("MIDIScoreRecordingSession");
    lines.add ("version " JUCE_APPLICATION_VERSION_STRING);
    lines.add ("paquete " + ss::store::packageName());
    lines.add ("programa " + exeDir.getFullPathName());
    lines.add ("datos " + dataDir.getFullPathName());

    check (ss::store::packaged(), "el programa sabe que viene de la tienda");
    check (exeDir.getChildFile ("store.txt").existsAsFile(), "lleva la marca store.txt junto al programa");
    ss::Updater updater;
    check (updater.inStore() && ! updater.enabled(), "no se actualiza solo: " + updater.whyDisabled());
    const auto looked = updater.check();
    check (! looked.ok && looked.state.isEmpty(), "pedirle que busque una version nueva no hace nada");
    check (! updater.logFile().isAChildOf (exeDir) && updater.logFile().getParentDirectory() != exeDir,
           "lo que apunta el actualizador no va a la carpeta del programa");
    check (! ss::assoc::supported() && ss::assoc::declaredByPackage(), "los tipos de archivo no se apuntan en el registro de Windows");

    // Los datos, en la carpeta del usuario (y se puede escribir ahí)
    const auto probe = dataDir.getChildFile ("prueba-tienda.tmp");
    const bool wrote = dataDir.createDirectory() && probe.replaceWithText ("tienda") && probe.loadFileAsString() == "tienda";
    probe.deleteFile();
    check (wrote && ! dataDir.isAChildOf (exeDir), "los datos se guardan en la carpeta del usuario");

    // Lo que fuera de la tienda se descarga, aquí va dentro del paquete
    const auto sounds = ss::gmmap::bundledSoundFontFile();
    check (sounds.existsAsFile() && sounds.isAChildOf (exeDir), "los sonidos realistas van dentro: " + sounds.getFileName());
    const auto missing = ss::transcribe::missingBundledFile();
    check (missing.isEmpty(), missing.isEmpty() ? juce::String ("la transcripcion de piano va dentro, completa")
                                                : "a la transcripcion de piano le falta " + missing);
    check (! exeDir.getChildFile ("install_info.json").existsAsFile(), "no lleva los datos del instalador de fuera de la tienda");

    lines.add ("fallos " + juce::String (failures));
    const auto text = lines.joinIntoString ("\n") + "\n";
    if (report != juce::File())
        report.replaceWithText (text);
    std::cout << text << std::flush;
    return failures == 0 ? 0 : 1;
}

class Application : public juce::JUCEApplication
{
public:
    const juce::String getApplicationName() override { return JUCE_APPLICATION_NAME_STRING; }
    const juce::String getApplicationVersion() override { return JUCE_APPLICATION_VERSION_STRING; }
    bool moreThanOneInstanceAllowed() override { return true; }

    void initialise (const juce::String& commandLine) override
    {
        juce::StringArray args;
        args.addTokens (commandLine, true);
        for (auto& a : args)
            a = a.unquoted(); // los vacíos se conservan: "--original" "" es un valor

        measurePainting = args.contains ("--medir-pintado");

        // Proceso ayudante para analizar un plugin (si el plugin hace que se cierre, solo se cierra este)
        if (const int i = args.indexOf (PluginManager::helperFlag); i >= 0 && i + 3 < args.size())
        {
            setApplicationReturnValue (PluginManager::runScanHelper (args[i + 1], args[i + 2], juce::File (args[i + 3])));
            quit();
            return;
        }

        // Diagnóstico: --probar-busqueda <carpeta> busca plugins ahí (cada uno en un proceso aparte) y lo cuenta
        if (const int i = args.indexOf ("--probar-busqueda"); i >= 0 && i + 1 < args.size())
        {
            juce::PropertiesFile::Options o;
            o.applicationName = "prueba-busqueda";
            o.filenameSuffix = ".settings";
            o.folderName = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("prueba-busqueda").getFullPathName();
            juce::PropertiesFile props (juce::File (o.folderName).getChildFile ("p.settings"), o);
            PluginManager pm (props);
            int failures = 0;
            for (auto* format : pm.formats.getFormats())
            {
                if (! format->canScanForPlugins())
                    continue;
                juce::PluginDirectoryScanner scanner (pm.known, *format, juce::FileSearchPath (args[i + 1]), true,
                                                      pm.deadMansPedalFile(), false);
                juce::String name;
                while (scanner.scanNextFile (true, name)) {}
                failures += scanner.getFailedFiles().size();
            }
            for (auto& d : pm.known.getTypes())
                std::cout << "encontrado: " << d.name << std::endl;
            for (auto& f : pm.known.getBlacklistedFiles())
                std::cout << "desactivado (fallo): " << f << std::endl;
            std::cout << "registro: " << pm.logFile().getFullPathName() << std::endl;
            setApplicationReturnValue (0);
            quit();
            return;
        }

        // Prueba de la transcripción de piano, sin ventanas (la usa la integración continua en Windows):
        // --probar-transcripcion <carpeta del modelo> <onnxruntime> <audio> <salida sin .mid> <tonalidad> <compás>
        if (const int i = args.indexOf ("--probar-transcripcion"); i >= 0 && i + 6 < args.size())
        {
            setApplicationReturnValue (runTranscriptionTest (args[i + 1], args[i + 2], args[i + 3], args[i + 4], args[i + 5], args[i + 6]));
            quit();
            return;
        }

        // Autoprueba de la versión de la tienda, sin ventanas: --probar-tienda <archivo donde dejar el resultado>
        if (const int i = args.indexOf ("--probar-tienda"); i >= 0)
        {
            const auto path = i + 1 < args.size() ? args[i + 1] : juce::String();
            setApplicationReturnValue (runStoreSelfTest (juce::File::isAbsolutePath (path) ? juce::File (path) : juce::File()));
            quit();
            return;
        }

        // Sin ventanas, para las pruebas del instalador: --actualizar-ahora / --volver-atras
        if (args.contains ("--actualizar-ahora") || args.contains ("--volver-atras"))
        {
            setApplicationReturnValue (runUpdaterCommand (args.contains ("--volver-atras")));
            quit();
            return;
        }

        // Tras una actualización o un cierre: el programa anterior está terminando de cerrarse
        if (args.contains ("--tras-actualizar") || args.contains ("--tras-cierre"))
            juce::Thread::sleep (1500);

        window = std::make_unique<MainWindow>();

        // Si el programa se cierra de golpe (p. ej. por un plugin): guardar lo que se pueda y volver a abrirse solo
        juce::SystemStats::setApplicationCrashHandler (crashHandler);

        auto valueOf = [&args] (const char* flag)
        {
            const int i = args.indexOf (flag);
            return i >= 0 && i + 1 < args.size() ? args[i + 1] : juce::String();
        };
        const juce::File recovered (juce::File::isAbsolutePath (valueOf ("--recuperar")) ? valueOf ("--recuperar") : juce::String());
        if (! recovered.existsAsFile())
        {
            const bool afterCrash = args.contains ("--tras-cierre");
            juce::Component::SafePointer<MainComponent> content (window->content);
            juce::MessageManager::callAsync ([content, afterCrash]
            {
                if (content != nullptr)
                    content->checkRecoveryAtStartup (afterCrash);
            });
        }
        if (recovered.existsAsFile())
        {
            const auto original = valueOf ("--original");
            window->content->openRecovered (recovered,
                                            juce::File::isAbsolutePath (original) ? juce::File (original) : juce::File(),
                                            valueOf ("--sucio") == "1");
            return;
        }

        // Permite abrir un archivo arrastrándolo sobre el .exe o con "Abrir con..."
        juce::File file;
        const auto whole = commandLine.unquoted().trim();
        if (juce::File::isAbsolutePath (whole) && juce::File (whole).existsAsFile())
            file = juce::File (whole);
        else
            for (auto& a : args)
                if (! a.startsWith ("--") && juce::File::isAbsolutePath (a) && juce::File (a).existsAsFile())
                {
                    file = juce::File (a);
                    break;
                }
        if (file != juce::File())
            window->content->openFile (file);
        else if (! window->content->openLastAtStartup()) // (si está elegido: la última obra de este equipo)
            window->content->applyDefaultTheme(); // sin obra: con el tema por defecto (si hay uno elegido)
    }

    /** Cierre inesperado: guarda las notas y vuelve a abrir el programa (salvo si ya pasó hace muy poco). */
    static void crashHandler (void*)
    {
        ss::applog::crashed();
        MainComponent::emergencySave ([] { relaunchAfterCrash(); });
    }

    static void relaunchAfterCrash()
    {
        auto stamp = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("midiscore-reinicio-tras-cierre.txt");
        const auto now = juce::Time::currentTimeMillis();
        const auto last = stamp.loadFileAsString().getLargeIntValue();
        if (now - last > 3 * 60 * 1000) // evita un bucle si se cierra nada más abrir
        {
            stamp.replaceWithText (juce::String (now));
            juce::File::getSpecialLocation (juce::File::currentExecutableFile).startAsProcess ("--tras-cierre");
        }
    }

    /** 0 = actualizado (o vuelto atrás), 2 = no hay versión nueva, 1 = error. */
    static int runUpdaterCommand (bool rollback)
    {
        Updater updater;
        if (rollback)
        {
            const auto r = updater.rollback();
            std::cout << (r.ok ? "vuelto a la version anterior" : r.error.toStdString()) << std::endl;
            return r.ok ? 0 : 1;
        }
        const auto c = updater.check();
        if (! c.ok)
        {
            std::cout << "no se pudo comprobar: " << c.error << std::endl;
            return 1;
        }
        if (c.state != "newer")
        {
            std::cout << "sin version nueva (" << c.state << ")" << std::endl;
            return 2;
        }
        const auto r = updater.apply (c.info);
        std::cout << (r.ok ? "actualizado a " + Updater::label (c.info) : r.error) << std::endl;
        return r.ok ? 0 : 1;
    }

    void shutdown() override
    {
        window = nullptr;
        ss::applog::shutdown();
    }

    void systemRequestedQuit() override
    {
        if (window == nullptr || window->content == nullptr)
        {
            quit();
            return;
        }
        window->content->maybeSave ([this]
        {
            if (window != nullptr && window->content != nullptr)
                window->content->waitForPublish ([] { juce::JUCEApplication::quit(); });
            else
                juce::JUCEApplication::quit();
        });
    }

private:
    std::unique_ptr<MainWindow> window;
};
} // namespace ss

START_JUCE_APPLICATION (ss::Application)
