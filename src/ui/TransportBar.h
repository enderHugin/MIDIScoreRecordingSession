// TransportBar.h
#pragma once
#include "../model/Project.h"
#include <juce_gui_basics/juce_gui_basics.h>
#include <functional>

namespace ss
{
/** Barra superior: archivo, transporte, contador compás:tiempo:tick, tempo, compás, tonalidad y modo de teclado. */
class TransportBar : public juce::Component
{
public:
    explicit TransportBar (Project& project);
    ~TransportBar() override;

    std::function<void()> onNew, onOpen, onSave, onRewind, onStop, onPlay, onFocusScore;
    std::function<void (double factor)> onZoom;

    void refresh (bool playing);
    void setPosition (double ticks);
    void resized() override;
    void paint (juce::Graphics&) override;

private:
    class IconButton;
    class Counter;

    Project& project;
    juce::TextButton newButton { "Nuevo" }, openButton { "Abrir" }, saveButton { "Guardar" };
    std::unique_ptr<IconButton> rewindButton, stopButton, playButton;
    std::unique_ptr<Counter> counter;
    juce::Label tempoLabel, timeSigLabel, keyLabel;
    juce::Slider tempo;
    juce::ComboBox timeSig, key;
    juce::TextButton keyboardMode, zoomIn { "+" }, zoomOut { "-" };
    juce::Array<std::pair<int, int>> timeSigs;
};
} // namespace ss
