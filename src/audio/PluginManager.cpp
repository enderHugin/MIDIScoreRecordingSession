// PluginManager.cpp
#include "PluginManager.h"

namespace ss
{
PluginManager::PluginManager (juce::PropertiesFile& s) : settings (s)
{
    formats.addDefaultFormats();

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

void PluginManager::showScanner()
{
    auto* list = new juce::PluginListComponent (formats, known, deadMansPedalFile(), &settings, true);
    list->setSize (760, 520);

    juce::DialogWindow::LaunchOptions options;
    options.content.setOwned (list);
    options.dialogTitle = "Plugins - pulsa \"Options\" > \"Scan for new or updated VST3 plug-ins\"";
    options.dialogBackgroundColour = juce::Colours::darkgrey;
    options.escapeKeyTriggersCloseButton = true;
    options.useNativeTitleBar = true;
    options.resizable = true;
    options.launchAsync();
}
} // namespace ss
