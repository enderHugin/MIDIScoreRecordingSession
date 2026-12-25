// MidiTray.h
#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include "Style.h"

namespace ss
{
/** Un aparato MIDI, como sale en el menú de la barra de estado. */
struct MidiDeviceRow
{
    juce::String name, aside;   // aside: el nombre suyo si tiene otro puesto, «desconectado», «apagado»...
    bool input = true, connected = true;
    int count = 0;              // lo que ha llegado o salido hasta ahora (cambia: se enciende)
    bool held = false;          // con teclas apretadas
};

/** El icono de la barra de estado de los aparatos MIDI (un conector DIN) con su led, que se enciende cuando llega
    o sale algo. Un clic, o el botón derecho, abre el menú con cada aparato. */
class MidiBadge : public juce::Component, public juce::SettableTooltipClient, private juce::Timer
{
public:
    MidiBadge() { startTimerHz (20); }
    std::function<int()> activity;     // cuánto ha pasado en total (entradas y salidas)
    std::function<void()> onClick;
    void setAnyDevice (bool any) { if (any != anyDevice) { anyDevice = any; repaint(); } }

    void paint (juce::Graphics&) override;
    void mouseUp (const juce::MouseEvent& e) override
    {
        if (getLocalBounds().contains (e.getPosition()) && onClick) onClick();
    }

private:
    void timerCallback() override;
    bool anyDevice = false, lit = false;
    int last = -1;
    juce::uint32 litUntil = 0;
};

/** El menú: cada aparato con su led, al día mientras está abierto. */
class MidiDevicesPanel : public juce::Component, private juce::Timer
{
public:
    MidiDevicesPanel (std::function<std::vector<MidiDeviceRow>()> rows, const juce::String& emptyText, std::function<void()> openSettings);
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    std::function<std::vector<MidiDeviceRow>()> source;
    std::vector<MidiDeviceRow> rows;
    std::vector<juce::uint32> litUntil;
    juce::uint32 litNow = 0; // un bit por fila, lo pintado
    juce::String emptyText;
    juce::TextButton settings;
    void timerCallback() override;
    int contentHeight() const;
};

/** El aviso al conectarse o irse un aparato: un globo encima del icono, unos segundos. */
class MidiNotice : public juce::Component, private juce::Timer
{
public:
    std::function<void()> onClick;
    /** Dónde está el icono, en el componente que contiene al globo. */
    std::function<juce::Rectangle<int>()> anchor;
    void add (const juce::String& device, bool connected);
    void place();
    void paint (juce::Graphics&) override;
    void mouseUp (const juce::MouseEvent&) override { dismiss(); if (onClick) onClick(); }

private:
    struct Line { juce::String name; bool connected; };
    std::vector<Line> lines;
    void timerCallback() override { dismiss(); }
    void dismiss() { stopTimer(); lines.clear(); setVisible (false); }
};
} // namespace ss
