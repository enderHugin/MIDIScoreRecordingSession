// LiveUI.h
#pragma once
#include "../net/Live.h"
#include "../model/Project.h"
#include "ScoreCanvas.h"
#include "Style.h"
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
        // Si alguien emite desde varios equipos: mirar el que esté usando (salta solo) o uno elegido
        std::function<bool()> autoPick;
        std::function<void (bool)> setAutoPick;
        // Social: tu cuenta, tus obras y tus ajustes (todo lo que es con los demás, en un sitio)
        std::function<juce::String()> account;          // la cuenta conectada (vacía: ninguna)
        std::function<void()> openAccount, openMusic, publishMusic, syncSettings;
    };
    LiveDialog (net::Live&, Host);
    ~LiveDialog() override;
    void peopleChanged();
    void resized() override;
    void paint (juce::Graphics&) override;

private:
    net::Live& live;
    Host host;
    /** Una fila: alguien que emite desde un sitio; o alguien que emite desde varios (y debajo, una
        fila por equipo). */
    struct Row
    {
        enum Kind { single, person, device } kind = single;
        net::Live::Person p;              // (person: el que ha hecho algo más recientemente)
        int count = 1;                    // (person: cuántos equipos)
    };
    std::vector<Row> rows;
    int peopleCount = 0;
    juce::Label nameLabel, status, note, listHead;
    juce::TextEditor name;
    juce::ToggleButton share, notify, autoPick;
    juce::ListBox list;
    juce::Label accountLabel, worksHead, liveHead;
    juce::TextButton accountButton, openMusicButton, publishButton, syncButton;
    style::SocialButton watchButton;   // con el signo de Nube / Social, como lo demás que es con los otros

    int getNumRows() override { return (int) rows.size(); }
    void paintListBoxItem (int row, juce::Graphics&, int w, int h, bool selected) override;
    void listBoxItemDoubleClicked (int row, const juce::MouseEvent&) override;
    void selectedRowsChanged (int) override;
    void timerCallback() override;
    void watchSelected();
};

/** Mirar la partitura de otro usuario mientras compone: de solo lectura, se actualiza sola. */
class WatchView : public juce::Component, private juce::ScrollBar::Listener, private juce::Timer
{
public:
    WatchView (const MusicFont&, const juce::String& who);
    ~WatchView() override;
    /** La obra comprimida que llega; vacía = ha dejado de compartir. */
    void scoreArrived (const juce::MemoryBlock& gz);
    void setWho (const juce::String& who, const juce::String& title);
    /** Si quien miras está conectado: si se va, la vista espera; cuando vuelve, sigue sola. */
    void setPresent (bool present);
    bool present = true;
    std::function<void (const Song&)> onOpenCopy;
    /** El puntero de quien compone (o vacío: no se ve). */
    void gestureArrived (const juce::var&);
    /** Si está sonando lo suyo y desde dónde: {"on":1,"k":tick,"tpm":ticks por ms}; vacío = parado. */
    void playbackArrived (const juce::var&);
    /** Para oírlo: tocar esta obra desde tick (devuelve false si ahora no se puede, p. ej. si suena
        lo tuyo), pararla, dónde va (< 0 si no está sonando por aquí) y la obra nueva si cambia sonando. */
    std::function<bool (const Song&, double tick)> onPlay;
    std::function<void()> onStop;
    std::function<void (int start, int end)> onLoop;   // la zona que repite quien compone (0, 0: ninguna)
    std::function<double()> soundPosition;
    std::function<void (const Song&)> onSongWhilePlaying;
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
    juce::ToggleButton hear;
    bool remotePlaying = false, sounding = false;
    double remoteTick = 0.0, ticksPerMs = 0.0;
    juce::uint32 remoteAt = 0;
    double playheadNow() const;
    void startSound();
    void stopSound();
    void follow (double tick);
    void timerCallback() override;
    void scrollBarMoved (juce::ScrollBar*, double start) override;
    void layoutCanvas();
};

/** En la barra de estado, mientras compartes: «● EN DIRECTO» y un ojo con cuántos te miran.
    Al pulsarlo, la lista de quién mira y dejar de compartir. */
class LiveBadge : public juce::Component, public juce::SettableTooltipClient, private juce::Timer
{
public:
    LiveBadge();
    void setWatchers (int count);
    /** Emitiendo: rojo, «EN DIRECTO» y cuántos miran. Sin emitir: solo un ojo gris (para volver a emitir). */
    void setLive (bool on);
    bool isLive() const noexcept { return live; }
    std::function<void()> onClick;
    void paint (juce::Graphics&) override;
    void mouseUp (const juce::MouseEvent&) override;
    static void drawEye (juce::Graphics&, juce::Rectangle<float>, juce::Colour);

private:
    int watchers = 0;
    bool blink = true, live = false;
    void timerCallback() override { blink = ! blink; repaint(); }
};

/** Aviso que aparece arriba a la derecha («Ana ha empezado a compartir»), con un botón. Un momento o, con stay, hasta
    que se pulsa o se quita (hide). Clic: cerrarlo. */
class Toast : public juce::Component, private juce::Timer
{
public:
    Toast();
    void show (const juce::String& text, const juce::String& buttonText, std::function<void()> action, bool stay = false);
    void hide() { stopTimer(); setVisible (false); }
    /** Una barra debajo del texto: de 0 a 1; negativo, ninguna. */
    void setProgress (double p) { if (std::abs (p - progress) > 0.001) { progress = p; repaint(); } }
    void change (const juce::String& t) { if (isVisible() && t != text) { text = t; repaint(); } } // (cómo va: si se ha cerrado, no vuelve)
    void hideIf (const juce::String& shown) { if (isVisible() && text == shown) hide(); } // (si sigue siendo ese aviso)
    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseUp (const juce::MouseEvent&) override;

private:
    int buttonWidth() const;
    juce::String text;
    double progress = -1.0;
    juce::TextButton button;
    std::function<void()> action;
    void timerCallback() override;
};
} // namespace ss
