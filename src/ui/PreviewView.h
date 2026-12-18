// PreviewView.h
#pragma once
#include "ScoreCanvas.h"
#include "../model/Project.h"

namespace ss
{
/** Mientras se escucha una obra desde Explorar sin abrirla: su partitura (solo para mirar), con su tema y
    el cursor siguiendo lo que suena, en el sitio de la tuya. Al parar se quita y vuelve la tuya. */
class PreviewView : public juce::Component, private juce::Timer
{
public:
    explicit PreviewView (const MusicFont&);
    ~PreviewView() override;

    void setSong (const Song&);
    /** Arriba: qué es y cómo va (bajando, sonando...). */
    void setCaption (const juce::String& title, const juce::String& state);
    ScoreCanvas& scoreCanvas() noexcept { return canvas; }
    /** Dónde va lo que suena (tick de la partitura, < 0 si no suena). */
    std::function<double()> playhead;
    /** Cada poco (30 veces por segundo): para llevar la prueba (empezar cuando se pueda, esperar...). */
    std::function<void()> onTick;

    void resized() override;
    void paint (juce::Graphics&) override;

private:
    Project project;
    ScoreCanvas canvas;
    juce::Viewport viewport;
    juce::Component holder;
    juce::String title, state;
    bool hasScore = false;
    void timerCallback() override;
    void layoutCanvas();
    void follow (double tick);
};
} // namespace ss
