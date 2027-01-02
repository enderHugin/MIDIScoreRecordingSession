// TransportBar.h
#pragma once
#include "../model/Project.h"
#include <juce_gui_basics/juce_gui_basics.h>
#include <functional>

namespace ss
{
/** Barra de herramientas al estilo de Midisoft Studio 4:
    Nuevo, Abrir, Guardar, Imprimir | Parar, Pausa, Rebobinar, Reproducir, Avanzar, Grabar, Paso |
    contador Compás:Tiempo:Tick | tempo con porcentaje. */
class TransportBar : public juce::Component
{
public:
    explicit TransportBar (Project& project);
    ~TransportBar() override;

    std::function<void()> onNew, onOpen, onSave, onPrint;
    std::function<void()> onStop, onPause, onRewind, onRewindToStart, onPlay, onLoop, onForward, onRecord, onStep;
    std::function<void (double scale)> onTempoScale;
    std::function<void()> onFullScreen, onToggleCompact;
    /** Pilotos «In» y «Out» (como en Midisoft Studio 4): cuántos mensajes MIDI han llegado / salido, y
        cuántas «señales de vida» (active sensing) han llegado. Clic: abre Dispositivos. */
    struct MidiCounts { int in = 0, out = 0, alive = 0; };
    std::function<MidiCounts()> getMidiCounts;
    std::function<void()> onMidiLeds;

    /** Encogida: solo los iconos, más baja (para pantallas pequeñas). */
    void setCompact (bool);
    bool isCompact() const          { return compact; }
    int currentHeight() const       { return compact ? compactHeight : preferredHeight; }
    static constexpr int compactHeight = 32;

    /** Un icono de la barra, para otros botones (con el juego de iconos del tema). */
    enum class ToolIcon { Play, Stop, Open };
    static void drawToolIcon (juce::Graphics&, ToolIcon, juce::Rectangle<float>);

    struct State
    {
        bool playing = false, paused = false, recording = false, stepping = false, looping = false;
    };
    void refresh (const State& state);
    void setPosition (double ticks);
    int shownTick = 0; // dónde va (para «Tempo ...» con un mapa de tempo)
    void setTempoScale (double scale);
    void resized() override;
    /** La obra abierta está en tu nube: «Guardar» lo indica (y lo dice su ayuda). */
    void setCloudWork (bool inCloud);
    void paint (juce::Graphics&) override;

    static constexpr int preferredHeight = 50;

    /** Tinte del tema. El contador queda fuera del efecto: cambia 30 veces por segundo al reproducir,
        y con el efecto en toda la barra se volvería a teñir entera cada vez (va lento en portátiles). */

private:
    class ToolButton;
    class Counter;
    class MidiLeds;
    std::unique_ptr<MidiLeds> midiLeds;

    Project& project;
    // Sobre «Guardar», una nubecita cuando la obra está en tu nube (guardar la actualiza también allí)
    struct CloudBadge : public juce::Component
    {
        CloudBadge() { setInterceptsMouseClicks (false, false); }
        void paint (juce::Graphics&) override;
    };
    CloudBadge cloudBadge;
    ToolButton* saveButton = nullptr;
    juce::OwnedArray<ToolButton> buttons;
    ToolButton* stopButton = nullptr;
    ToolButton* pauseButton = nullptr;
    ToolButton* playButton = nullptr;
    ToolButton* loopButton = nullptr;
    ToolButton* recordButton = nullptr;
    ToolButton* stepButton = nullptr;
    ToolButton* fullScreenButton = nullptr;
    ToolButton* compactButton = nullptr;
    bool compact = false;
    std::unique_ptr<Counter> counter;
    juce::Slider tempoScale;
    juce::Label tempoPercent, tempoValue;
    std::vector<int> separators;

    ToolButton* add (int icon, const juce::String& caption, const juce::String& tip, std::function<void()> action);
};
} // namespace ss
