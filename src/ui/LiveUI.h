// LiveUI.h
#pragma once
#include "../net/Live.h"
#include "../model/Project.h"
#include "ScoreCanvas.h"
#include <juce_gui_basics/juce_gui_basics.h>

namespace ss
{
/** Ventana «Usuarios en directo»: tu nombre, compartir o no, avisos, y la lista de quién comparte. */
class LiveDialog : public juce::Component, private juce::ListBoxModel, private juce::Timer
{
public:
    struct Host
    {
        std::function<juce::String()> name;
        std::function<void (const juce::String&)> setName;
        std::function<bool()> notify;
        std::function<void (bool)> setNotify;
        std::function<void (bool)> setSharing;
        std::function<void (const juce::String& id)> watch;
    };
    LiveDialog (net::Live&, Host);
    ~LiveDialog() override;
    void peopleChanged();
    void resized() override;
    void paint (juce::Graphics&) override;

private:
    net::Live& live;
    Host host;
    std::vector<net::Live::Person> rows;
    juce::Label nameLabel, status, note, listHead;
    juce::TextEditor name;
    juce::ToggleButton share, notify;
    juce::ListBox list;
    juce::TextButton watchButton;

    int getNumRows() override { return (int) rows.size(); }
    void paintListBoxItem (int row, juce::Graphics&, int w, int h, bool selected) override;
    void listBoxItemDoubleClicked (int row, const juce::MouseEvent&) override;
    void selectedRowsChanged (int) override;
    void timerCallback() override;
    void watchSelected();
};

/** Mirar la partitura de otro usuario mientras compone: de solo lectura, se actualiza sola. */
class WatchView : public juce::Component, private juce::ScrollBar::Listener
{
public:
    WatchView (const MusicFont&, const juce::String& who);
    ~WatchView() override;
    /** La obra comprimida que llega; vacía = ha dejado de compartir. */
    void scoreArrived (const juce::MemoryBlock& gz);
    void setWho (const juce::String& who, const juce::String& title);
    std::function<void (const Song&)> onOpenCopy;
    void resized() override;
    void paint (juce::Graphics&) override;

private:
    Project project;
    ScoreCanvas canvas;
    juce::Viewport viewport;
    juce::Component holder;
    juce::ScrollBar hScroll { false };
    juce::Label info;
    juce::TextButton openCopy;
    juce::String who;
    bool any = false;
    void scrollBarMoved (juce::ScrollBar*, double start) override;
    void layoutCanvas();
};

/** Aviso que aparece un momento arriba a la derecha («Ana ha empezado a compartir»), con un botón. */
class Toast : public juce::Component, private juce::Timer
{
public:
    Toast();
    void show (const juce::String& text, const juce::String& buttonText, std::function<void()> action);
    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseUp (const juce::MouseEvent&) override;

private:
    juce::String text;
    juce::TextButton button;
    std::function<void()> action;
    void timerCallback() override;
};
} // namespace ss
