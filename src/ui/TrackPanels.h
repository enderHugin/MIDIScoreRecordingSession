// TrackPanels.h
#pragma once
#include "../model/Project.h"
#include <juce_gui_basics/juce_gui_basics.h>
#include <functional>

namespace ss
{
/** Acciones de pista que la ventana principal resuelve (instrumentos, ventanas de plugin...). */
struct TrackActions
{
    std::function<void (int trackIndex)> select;
    std::function<void (int trackIndex, juce::Component& anchor)> chooseInstrument;
    std::function<void (int trackIndex)> openEditor;
    std::function<juce::String (int trackIndex)> instrumentName;
    std::function<float (int trackIndex)> level;
};

/** Cabecera a la izquierda de cada pentagrama: nombre y clave. */
class TrackHeader : public juce::Component
{
public:
    TrackHeader (Project& project, TrackActions& actions, int index);
    void refresh();
    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;

    static constexpr int width = 132;

private:
    Project& project;
    TrackActions& actions;
    const int index;
    juce::Label name;
    juce::ComboBox clef;
};

/** Tira del mezclador (parte inferior): instrumento, panorama, mute/solo, canal y volumen. */
class MixerStrip : public juce::Component
{
public:
    MixerStrip (Project& project, TrackActions& actions, int index);
    void refresh();
    void updateMeter();
    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;

    static constexpr int width = 104;

private:
    Project& project;
    TrackActions& actions;
    const int index;
    juce::Label name;
    juce::TextButton instrument, editor { "Ver instrumento" }, mute { "M" }, solo { "S" };
    juce::Slider pan, volume;
    juce::ComboBox channel;
    float meter = 0.0f;
};

/** Tira "Master" con volumen general y medidor. */
class MasterStrip : public juce::Component
{
public:
    MasterStrip();
    std::function<void (float)> onVolume;
    std::function<float()> level;
    void updateMeter();
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    juce::Slider volume;
    float meter = 0.0f;
};
} // namespace ss
