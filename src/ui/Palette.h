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

private:
    class PaletteButton;

    void add (std::function<void (juce::Graphics&, juce::Rectangle<float>)> drawer, const juce::String& tooltip,
              std::function<void()> action, std::function<bool()> isOn);

    Project& project;
    const MusicFont& music;
    juce::OwnedArray<PaletteButton> buttons;
};
} // namespace ss
