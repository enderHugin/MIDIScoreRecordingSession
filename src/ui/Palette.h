// Palette.h
#pragma once
#include <utility>
#include "../model/Project.h"
#include "MusicFont.h"
#include "Style.h"
#include <functional>

namespace ss
{
/** Paleta de Midisoft: columna de herramientas (flecha, nota, goma, tijeras, pegamento) y
    columna de figuras (redonda ... semifusa), alteraciones, puntillo y tresillo. */
class Palette : public juce::Component, public juce::SettableTooltipClient
{
public:
    Palette (Project& project, const MusicFont& font);
    ~Palette() override;

    void refresh();
    void resized() override;
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;

    /** Acoplada a la izquierda de la partitura: con asa arriba (arrastrar o doble clic = soltarla)
        y, si no cabe de alto, con más columnas en vez de cortarse. */
    void setDocked (bool shouldBeDocked);
    bool isDocked() const noexcept { return docked; }
    /** En un móvil: botones del tamaño de un dedo, sin asa (no se suelta), en las columnas que hagan falta. */
    void setForFingers (bool on) { if (on != fingers) { fingers = on; resized(); repaint(); } }
    /** La figura o la herramienta elegida, dibujada aquí (el botón de la paleta, en el móvil). */
    void drawChosen (juce::Graphics&, juce::Rectangle<float>) const;
    /** Ancho que necesita acoplada con este alto. */
    int dockedWidthForHeight (int height) const;
    static constexpr int gripHeight = 16;
    /** Se pide soltarla (dejarla flotante) con la esquina de arriba en este punto de la pantalla. */
    std::function<void (juce::Point<int> screenTopLeft)> onUndock;

    std::function<void()> onAction; // para devolver el foco a la partitura


    /** Como en Recording Session 1.x y Studio 4: la columna de figuras (con alteraciones, puntillo y
        tresillo) solo sale con la herramienta de nota. figuresAlways: siempre a la vista. */
    void setFiguresAlways (bool on);
    bool figuresShown() const;
    /** Cambió el número de columnas (se eligió o se dejó la nota): quien la tiene debe recolocarla. */
    std::function<void()> onColumnsChanged;
    /** Columnas que tiene ahora (2 sin figuras, 3 con ellas) y el ancho flotante que pide. */
    int currentColumns() const { return figuresShown() ? columns : columns - 1; }
    int floatingWidth() const { return buttonSize * currentColumns() + 8; }

    static constexpr int buttonSize = 38;
    /** Escala de su «100 %»: en Windows y Linux, lo que antes era un paso menos de Ctrl+rueda (el 91 %),
        que va mejor en pantallas como 1366x768. En la web (tabletas y móviles, a dedo), como siempre. */
   #if JUCE_WASM
    static constexpr double baseScale = 1.0;
   #else
    static constexpr double baseScale = 1.0 / 1.1;
   #endif
    static constexpr int rows = 12;
    static constexpr int columns = 3;
    static constexpr int preferredWidth = buttonSize * columns + 8;
    /** Tercera columna (marcas): abre su submenú junto al botón. 0 clave, 1 dinámica, 2 regulador, 3 pedal, 4 barra. */
    enum MarkButton { ClefMenu = 0, DynamicMenu, HairpinMenu, PedalMenu, BarlineMenu, ProgramMenu, MeterMenu, ArticulationMenu };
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
    bool docked = false;
    bool draggingOut = false;
    bool figuresAlways = false;
    bool laidOutWithFigures = true;
    /** Dónde va cada botón con 'rowsFit' filas: si una columna no cabe, sigue en la de al lado. */
    juce::Array<juce::Point<int>> layoutFor (int rowsFit, int& displayColumns) const;
    /** Lado de los botones acoplada: se encogen un poco (hasta 30) antes de pasar a más columnas. */
    int dockedCell (int height) const;
    int grip() const { return fingers ? 0 : gripHeight; }
    bool fingers = false;
};

/** Ventana flotante pequeña (paleta, parámetros de entrada, lista MIDI): siempre encima de la
    ventana principal y sin botón en la barra de tareas. */
class ToolWindow : public style::RoundedWindow<juce::DocumentWindow>, private juce::Timer
{
public:
    ToolWindow (const juce::String& title, juce::Component& content, bool resizable = false)
        : RoundedWindow (title, style::windowBackground(), juce::DocumentWindow::closeButton, false)
    {
        setUsingNativeTitleBar (false);
        setTitleBarHeight (18);
        setTitleBarTextCentred (true);
        setResizable (resizable, false);
        setWantsKeyboardFocus (false);
        wanted = content.getLocalBounds();
        setContentNonOwned (&content, true);
        addToDesktop (getDesktopWindowStyleFlags());
        style::floatAbove (*this); // por encima del programa, no de otras aplicaciones
        refit();
    }

    /** El contenido, siempre a su tamaño: si el borde cambia (con el redondeo del tema, las esquinas
        piden más borde), crece la ventana, no se recorta lo de dentro (los botones de la paleta). */
    void refit()
    {
        auto* c = getContentComponent();
        if (isResizable() || c == nullptr || wanted.isEmpty())
            return;
        // Solo si de verdad no cabe (un píxel de más o de menos, por la escala de la pantalla, no
        // cuenta: si no, la ventana cambiaba de ancho una y otra vez)
        if (std::abs (c->getWidth() - wanted.getWidth()) <= 1 && std::abs (c->getHeight() - wanted.getHeight()) <= 1)
            return;
        const juce::ScopedValueSetter<bool> svs (fitting, true);
        setContentComponentSize (wanted.getWidth(), wanted.getHeight());
    }
    void childBoundsChanged (juce::Component* c) override
    {
        if (c != nullptr && c == getContentComponent() && ! fitting)
            wanted = c->getLocalBounds(); // lo ha cambiado quien lo usa (zoom de la paleta...)
        RoundedWindow::childBoundsChanged (c);
    }
    void resized() override
    {
        {
            const juce::ScopedValueSetter<bool> svs (fitting, true);
            RoundedWindow::resized();
        }
        // Se vuelve a ajustar solo cuando cambia el borde (el redondeo del tema), una vez: nunca en
        // cadena (cada ajuste cambia el tamaño y llama aquí otra vez)
        const auto border = getBorderThickness().getTop() * 1000 + getBorderThickness().getLeft() + getTitleBarHeight() * 100000;
        if (border != lastBorder && ! isResizable())
        {
            lastBorder = border;
            juce::MessageManager::callAsync ([safe = juce::Component::SafePointer<ToolWindow> (this)] { if (safe != nullptr) safe->refit(); });
        }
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

    /** Mientras se arrastra (onMoving) y al soltarla (onMoveEnd): para acoplar la paleta. */
    std::function<void()> onMoveEnd, onMoving;
    /** Doble clic en la barra de título. */
    std::function<void()> onTitleDoubleClick;
    void moved() override
    {
        juce::DocumentWindow::moved();
        if (! dragging && (onMoveEnd || onMoving) && juce::ModifierKeys::getCurrentModifiersRealtime().isAnyMouseButtonDown())
        {
            if (onMoving) onMoving();
            startTimer (60);
        }
    }
    void timerCallback() override
    {
        if (juce::ModifierKeys::getCurrentModifiersRealtime().isAnyMouseButtonDown())
            return;
        stopTimer();
        if (onMoveEnd)
            onMoveEnd();
    }
    // Arrastrando por la barra de título: se avisa en cada paso y al soltar (sin depender de cómo
    // informe cada sistema del botón del ratón)
    void mouseDrag (const juce::MouseEvent& e) override
    {
        juce::DocumentWindow::mouseDrag (e);
        if (onMoving) onMoving();
        dragging = true;
    }
    juce::Rectangle<int> wanted;
    bool fitting = false;
    int lastBorder = -1;
    void mouseUp (const juce::MouseEvent& e) override
    {
        juce::DocumentWindow::mouseUp (e);
        if (std::exchange (dragging, false))
        {
            stopTimer();
            if (onMoveEnd) onMoveEnd();
        }
    }
    bool dragging = false;
    void mouseDoubleClick (const juce::MouseEvent& e) override
    {
        if (onTitleDoubleClick && e.y < getTitleBarHeight())
            onTitleDoubleClick();
        else
            juce::DocumentWindow::mouseDoubleClick (e);
    }

    /** Las teclas pulsadas con la ventana activa se reenvían a la partitura. */
    std::function<bool (const juce::KeyPress&)> onKey;
    bool keyPressed (const juce::KeyPress& key) override
    {
        if (key == juce::KeyPress::escapeKey) { closeButtonPressed(); return true; } // Esc cierra la ventana
        return onKey != nullptr && onKey (key);
    }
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
    /** «No volver a mostrar»: cerrar la ventana y no sacarla más (Opciones la vuelve a sacar). */
    std::function<void()> onDontShow;

    static constexpr int preferredWidth = 400;
    static constexpr int preferredHeight = 222;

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
    juce::ToggleButton dontShow;
    juce::Rectangle<int> fillBox, velocityBox, durationBox;
};
} // namespace ss
