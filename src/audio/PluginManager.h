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
    /** Vuelve a probar esos plugins (cada uno en un proceso aparte). Llama a done al terminar. */
    void retryFailed (const juce::StringArray& files, std::function<void()> done);

    /** Modo "ayudante" (proceso aparte): analiza un archivo de plugin y escribe sus descripciones.
        Si el plugin hace que se cierre, solo se cierra este proceso. Devuelve el código de salida. */
    static int runScanHelper (const juce::String& formatName, const juce::String& fileOrIdentifier, const juce::File& out);
    static constexpr const char* helperFlag = "--escanear-plugin";

private:
    void changeListenerCallback (juce::ChangeBroadcaster*) override;
    juce::PropertiesFile& settings;
    std::shared_ptr<juce::StringArray> failed = std::make_shared<juce::StringArray>();
    juce::CriticalSection failedLock;
};
} // namespace ss
