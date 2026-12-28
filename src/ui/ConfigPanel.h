// ConfigPanel.h
#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include <functional>
#include "Style.h"

namespace ss
{
/** Una sección hecha de casillas, elecciones y botones. Cada una se aplica al momento; lo que enseñan se vuelve a
    leer mientras se ve (se puede cambiar también con un atajo). */
class SettingsPage : public juce::Component, private juce::Timer
{
public:
    SettingsPage();
    ~SettingsPage() override;
    void heading (const juce::String& text);
    void note (const juce::String& text, std::function<juce::String()> live = nullptr);
    /** get: cómo está; set: cambiarlo. describe: en pequeño, debajo (según esté puesta o no). */
    void toggle (const juce::String& text, std::function<bool()> get, std::function<void()> flip,
                 std::function<juce::String (bool)> describe = nullptr);
    /** Una entre varias, todas a la vista. */
    void choice (const juce::String& title, const juce::StringArray& options, std::function<int()> get, std::function<void (int)> set);
    /** Una entre muchas, en una lista desplegable (fill la llena; los números, desde 1). */
    void list (const juce::String& title, std::function<void (juce::ComboBox&)> fill, std::function<int()> get, std::function<void (int)> set);
    void button (const juce::String& text, std::function<void()> action, const juce::String& what = {});
    /** Un panel ya hecho, dentro de la página. */
    void panel (std::unique_ptr<juce::Component>, int height);

    int heightFor (int width) const;
    void resized() override;

private:
    struct Item
    {
        std::unique_ptr<juce::Component> main;
        std::unique_ptr<juce::Label> side;    // el título a su izquierda, o la explicación
        enum Kind { Block, Text, Toggle, Radio, Combo, Button } kind = Block;
        int height = 0, gap = 0;
        std::function<void()> refresh;
    };
    int place (int width, bool move) const;
    void timerCallback() override;
    void visibilityChanged() override;
    Item& add (std::unique_ptr<juce::Component>, Item::Kind, int height, int gap);
    std::vector<Item> items;
    int nextGroup = 1;
};

/** El panel de Configuración: las secciones a la izquierda (en una pantalla estrecha, en un desplegable arriba) y la
    elegida a la derecha. Cada sección se hace la primera vez que se mira. */
class ConfigPanel : public juce::Component, public style::DialogContent
{
public:
    struct Section
    {
        juce::String id, title;
        std::function<std::unique_ptr<juce::Component>()> create;
        int minWidth = 420, minHeight = 0;    // (0: lo que pida la página, o lo que haya)
        bool keepsEscape = false;             // Esc es suyo: no cierra la ventana
        juce::String wait;                    // la que tarda en hacerse: lo que se lee mientras
    };
    ConfigPanel (std::vector<Section>, const juce::String& first);
    ~ConfigPanel() override;
    void show (const juce::String& id);
    void paint (juce::Graphics&) override;
    void resized() override;
    bool escapeCloses() override { return current < 0 || ! sections[(size_t) current].keepsEscape; }

private:
    class NavButton;
    void placePage();
    std::vector<Section> sections;
    std::vector<std::unique_ptr<juce::Component>> pages;
    juce::OwnedArray<NavButton> nav;
    juce::ComboBox narrowNav;
    juce::Viewport viewport;
    juce::Rectangle<int> navArea;
    int current = -1;
    bool waited = false; // la página que tardaba ya se ha anunciado
};
} // namespace ss
