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
    void showScanner();
    juce::File deadMansPedalFile() const;

private:
    void changeListenerCallback (juce::ChangeBroadcaster*) override;
    juce::PropertiesFile& settings;
};
} // namespace ss
