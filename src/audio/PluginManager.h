// PluginManager.h
#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_data_structures/juce_data_structures.h>

namespace ss
{
/** Lista de plugins conocidos (VST3) y su búsqueda. La lista se guarda entre sesiones. */
class PluginManager : private juce::ChangeListener
{
public:
    explicit PluginManager (juce::PropertiesFile& settings);
    ~PluginManager() override;

    juce::AudioPluginFormatManager formats;
    juce::KnownPluginList known;

    juce::Array<juce::PluginDescription> instruments() const;
    juce::Array<juce::PluginDescription> effects() const;
    /** Abre la ventana para buscar y gestionar plugins. */
    /** La lista de plugins y sus botones (Configuración > Plugins VST3). */
    std::unique_ptr<juce::Component> createPanel();
    juce::File deadMansPedalFile() const;

    /** Registro de la búsqueda de plugins (qué se probó, qué falló y por qué). */
    juce::File logFile() const;
    void log (const juce::String& message) const;

    /** Plugins que fallaron en la última búsqueda (se cerraron, se colgaron o no se cargaron). */
    juce::StringArray failedInLastScan() const;

    /** Cómo va la búsqueda. */
    struct Scan
    {
        bool running = false, listing = false, retry = false, cancelled = false;
        int total = 0, done = 0;       // los que hay que probar, y los que ya se han probado
        int already = 0;               // los que ya estaban en la lista, sin cambios
        int found = 0, failed = 0;     // plugins nuevos (un archivo puede llevar muchos) y archivos que fallan
        juce::String current;          // el que se está probando
        int attempt = 1;
        juce::uint32 currentSince = 0; // desde cuándo (milisegundos)
    };
    static constexpr int longestTest = 120; // segundos: pasados, se salta
    Scan scan() const;
    /** Busca en esas carpetas los nuevos y los que han cambiado, en su propio hilo (el programa sigue usándose). */
    void startScan (const juce::FileSearchPath& folders);
    /** Prueba estos archivos, estén o no en la lista o desactivados. */
    void startScan (const juce::StringArray& files, bool retry);
    void cancelScan();
    /** Al terminar (en el hilo de la ventana). */
    std::function<void (const Scan&)> onScanFinished;
    /** En una frase: cómo va, o cómo ha acabado. */
    static juce::String describe (const Scan&);

    /** Modo "ayudante" (proceso aparte): analiza un archivo de plugin y escribe sus descripciones.
        Si el plugin hace que se cierre, solo se cierra este proceso. Devuelve el código de salida. */
    static int runScanHelper (const juce::String& formatName, const juce::String& fileOrIdentifier, const juce::File& out);
    static constexpr const char* helperFlag = "--escanear-plugin";

private:
    void changeListenerCallback (juce::ChangeBroadcaster*) override;
    class ScanThread;
    std::unique_ptr<ScanThread> scanner;
    void launch (std::unique_ptr<ScanThread>);
    Scan state;
    juce::CriticalSection stateLock;
    void change (const std::function<void (Scan&)>&);
    juce::PropertiesFile& settings;
    std::shared_ptr<juce::StringArray> failed = std::make_shared<juce::StringArray>();
    juce::CriticalSection failedLock;
    JUCE_DECLARE_WEAK_REFERENCEABLE (PluginManager)
};
} // namespace ss
