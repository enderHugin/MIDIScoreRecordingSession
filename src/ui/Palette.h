// Palette.h
#pragma once
#include "../model/Project.h"
#include "MusicFont.h"
#include <functional>

namespace ss
{
/** Paleta de Midisoft: columna de herramientas (flecha, nota, goma, tijeras, pegamento) y
    columna de figuras (redonda ... semifusa), alteraciones, puntillo y tresillo. */
class Palette : public juce::Component
{
public:
    Palette (Project& project, const MusicFont& font);
    ~Palette() override;

    void refresh();
    void resized() override;
    void paint (juce::Graphics&) override;

    std::function<void()> onAction; // para devolver el foco a la partitura

    static constexpr int buttonSize = 38;
    static constexpr int rows = 12;
    static constexpr int columns = 3;
    static constexpr int preferredWidth = buttonSize * columns + 8;
    /** Tercera columna (marcas): abre su submenú junto al botón. 0 clave, 1 dinámica, 2 regulador, 3 pedal, 4 barra. */
    enum MarkButton { ClefMenu = 0, DynamicMenu, HairpinMenu, PedalMenu, BarlineMenu, ProgramMenu, MeterMenu };
    std::function<void (int which, juce::Component* button)> onMarksButton;
    static constexpr int preferredHeight = rows * buttonSize + 8;

private:
    class PaletteButton;

    void add (int column, int row, std::function<void (juce::Graphics&, juce::Rectangle<float>)> drawer,
              const juce::String& tooltip, std::function<void()> action, std::function<bool()> isOn);

    Project& project;
    const MusicFont& music;
    juce::OwnedArray<PaletteButton> buttons;
    juce::Array<juce::Point<int>> cells;
};

/** Ventana flotante pequeña (paleta, parámetros de entrada, lista MIDI): siempre encima de la
    ventana principal y sin botón en la barra de tareas. */
class ToolWindow : public juce::DocumentWindow
{
public:
    ToolWindow (const juce::String& title, juce::Component& content, bool resizable = false)
        : juce::DocumentWindow (title, juce::Colour (0xffd4d0c8), juce::DocumentWindow::closeButton, false)
    {
        setUsingNativeTitleBar (false);
        setTitleBarHeight (18);
        setTitleBarTextCentred (true);
        setResizable (resizable, false);
        setWantsKeyboardFocus (false);
        setContentNonOwned (&content, true);
        setAlwaysOnTop (true);
        addToDesktop (getDesktopWindowStyleFlags());
    }

    ~ToolWindow() override { clearContentComponent(); }

    int getDesktopWindowStyleFlags() const override
    {
        return juce::DocumentWindow::getDesktopWindowStyleFlags() & ~juce::ComponentPeer::windowAppearsOnTaskbar;
    }

    std::function<void()> onClose;
    void closeButtonPressed() override { if (onClose) onClose(); }

    /** Al aparecer se pone delante, pero sin quitarle el foco a la ventana principal
        (JUCE, por defecto, activa toda ventana que se muestra). */
    void visibilityChanged() override
    {
        if (isShowing())
            toFront (false);
    }

    /** Las teclas pulsadas con la ventana activa se reenvían a la partitura. */
    std::function<bool (const juce::KeyPress&)> onKey;
    bool keyPressed (const juce::KeyPress& key) override { return onKey != nullptr && onKey (key); }
};

/** Ventana "Parámetros de entrada por pasos" (Step Entry Parameters de Midisoft). */
class StepEntryPanel : public juce::Component
{
public:
    explicit StepEntryPanel (Project& project);
    void refresh();
    void resized() override;
    void paint (juce::Graphics&) override;
    std::function<void()> onAction;

    static constexpr int preferredWidth = 400;
    static constexpr int preferredHeight = 196;

private:
    void setFill (int percent);

    Project& project;
    juce::ToggleButton tie;
    juce::Slider fill;
    juce::Label fillValue;
    juce::ToggleButton staccato, normal, legato;
    juce::ToggleButton fromMidi, overrideValue;
    juce::Label onLabel, offLabel, beatLabel, tickLabel;
    juce::Slider velocityOn, velocityOff;
    juce::Label beatValue, tickValue;
    juce::Rectangle<int> fillBox, velocityBox, durationBox;
};
} // namespace ss
