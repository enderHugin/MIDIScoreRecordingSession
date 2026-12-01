// Palette.h
#pragma once
#include "../model/Project.h"
#include "MusicFont.h"
#include <functional>

namespace ss
{
/** Paleta lateral al estilo de Midisoft: herramientas, figuras, alteraciones, puntillo y tresillo. */
class Palette : public juce::Component
{
public:
    Palette (Project& project, const MusicFont& font);
    ~Palette() override;

    void refresh();
    void resized() override;
    void paint (juce::Graphics&) override;

    std::function<void()> onAction; // para devolver el foco a la partitura

    static constexpr int buttonSize = 32;
    static constexpr int preferredWidth = buttonSize * 2 + 12;
    static constexpr int preferredHeight = 7 * buttonSize + 22;

private:
    class PaletteButton;

    void add (std::function<void (juce::Graphics&, juce::Rectangle<float>)> drawer, const juce::String& tooltip,
              std::function<void()> action, std::function<bool()> isOn);

    Project& project;
    const MusicFont& music;
    juce::OwnedArray<PaletteButton> buttons;
};
/** Ventana flotante para la paleta, como las de Midisoft: pequeña, siempre encima de la
    partitura y sin botón en la barra de tareas. Al cerrarla, la paleta vuelve a acoplarse. */
class PaletteWindow : public juce::DocumentWindow
{
public:
    explicit PaletteWindow (Palette& palette)
        : juce::DocumentWindow ("Paleta", juce::Colour (0xffd9d5cc), juce::DocumentWindow::closeButton, false)
    {
        setUsingNativeTitleBar (false);
        setTitleBarHeight (18);
        setTitleBarTextCentred (false);
        setResizable (false, false);
        setWantsKeyboardFocus (false);
        palette.setSize (Palette::preferredWidth, Palette::preferredHeight);
        setContentNonOwned (&palette, true);
        setAlwaysOnTop (true);
        addToDesktop (getDesktopWindowStyleFlags());
    }

    ~PaletteWindow() override { clearContentComponent(); }

    int getDesktopWindowStyleFlags() const override
    {
        return juce::DocumentWindow::getDesktopWindowStyleFlags() & ~juce::ComponentPeer::windowAppearsOnTaskbar;
    }

    std::function<void()> onClose;
    void closeButtonPressed() override { if (onClose) onClose(); }
};
} // namespace ss
