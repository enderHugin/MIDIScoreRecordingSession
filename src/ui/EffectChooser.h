// EffectChooser.h
#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <functional>
#include <set>

namespace ss
{
/** La ventana para elegir un efecto: los instalados, en grupos que se pliegan (por tipo, por marca, o por las dos
    cosas), y un buscador. Lo elegido para agrupar y los grupos abiertos se recuerdan. */
class EffectChooser : public juce::Component, private juce::ListBoxModel
{
public:
    enum Grouping { ByKind = 0, ByMaker, ByKindAndMaker, ByMakerAndKind, Ungrouped };
    struct Source
    {
        juce::Array<juce::PluginDescription> effects;
        juce::String current;                                         // el que hay (al cambiar uno por otro)
        std::function<void()> none;                                   // «Ninguno», lo primero de la lista: quitar el que hay
        std::function<void (const juce::PluginDescription&)> choose;  // y se cierra
        std::function<void()> scan;                                   // «Buscar plugins VST3...»
    };
    EffectChooser (Source, juce::PropertiesFile& settings);
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    struct Item { int level = 0; juce::String key, label; int count = 0; int effect = -1; }; // effect < 0: un grupo; kNone: «Ninguno»
    static constexpr int kNone = -2;
    struct Effect { juce::PluginDescription description; juce::String kind, maker, search; int kindOrder = 0; };

    void rebuild();
    void toggle (int row);
    void setAllOpen (bool);
    void pick (int row);
    void save();
    void updateButton();

    int getNumRows() override { return (int) items.size(); }
    void paintListBoxItem (int row, juce::Graphics&, int width, int height, bool selected) override;
    void listBoxItemClicked (int row, const juce::MouseEvent&) override;
    void listBoxItemDoubleClicked (int row, const juce::MouseEvent&) override;
    void returnKeyPressed (int row) override;
    void selectedRowsChanged (int) override { updateButton(); }

    Source source;
    juce::PropertiesFile& props;
    std::vector<Effect> effects;
    std::vector<Item> items;
    std::set<juce::String> open;       // los grupos abiertos (por su clave)
    juce::Label groupLabel, emptyNote;
    juce::ComboBox grouping;
    juce::TextEditor search;
    juce::ListBox list;
    juce::TextButton openAll, closeAll, scanButton, addButton;
};
} // namespace ss
