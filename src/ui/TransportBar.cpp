// TransportBar.cpp
#include "TransportBar.h"
#include "Style.h"

namespace ss
{
namespace
{
enum Icon { iconNew, iconOpen, iconSave, iconPrint, iconStop, iconPause, iconRewind, iconPlay, iconForward, iconRecord, iconStep,
            iconFullScreen, iconShrink, iconExpand, iconLoop };

/** Bucle: una flecha que da la vuelta (en sentido de las agujas del reloj). */
juce::Path loopIconPath (juce::Point<float> c)
{
    juce::Path p;
    const float r = 6.5f;
    p.addCentredArc (c.x, c.y, r, r, 0.0f, 0.45f, juce::MathConstants<float>::twoPi - 0.35f, true);
    // punta de flecha al final del arco
    const float a = juce::MathConstants<float>::twoPi - 0.35f;
    const juce::Point<float> tip (c.x + r * std::sin (a), c.y - r * std::cos (a));
    p.startNewSubPath (tip.x - 4.0f, tip.y - 2.5f);
    p.lineTo (tip.x + 0.5f, tip.y);
    p.lineTo (tip.x - 2.0f, tip.y + 4.0f);
    return p;
}

/** Pantalla completa (cuatro esquinas) y encoger / desplegar la barra (flecha arriba / abajo). */
juce::Path windowIconPath (int icon, juce::Point<float> c)
{
    juce::Path p;
    if (icon == iconFullScreen)
    {
        const float a = 7.0f, b = 3.0f;
        for (int sx : { -1, 1 })
            for (int sy : { -1, 1 })
            {
                p.startNewSubPath (c.x + sx * a, c.y + sy * (a - b));
                p.lineTo (c.x + sx * a, c.y + sy * a);
                p.lineTo (c.x + sx * (a - b), c.y + sy * a);
            }
    }
    else
    {
        const float d = icon == iconShrink ? -1.0f : 1.0f;
        for (float off : { -3.5f, 2.5f })
        {
            p.startNewSubPath (c.x - 6, c.y + off - d * 2.5f);
            p.lineTo (c.x, c.y + off + d * 2.5f);
            p.lineTo (c.x + 6, c.y + off - d * 2.5f);
        }
    }
    return p;
}


void drawClassicIcon (juce::Graphics& g, int icon, juce::Rectangle<float> r)
{
    const auto c = r.getCentre();
    juce::Path p;
    switch (icon)
    {
        case iconNew:
        case iconOpen:
        case iconSave:
        case iconPrint:
        {
            // Hoja de papel (con carpeta, disquete o impresora)
            g.setColour (juce::Colour (0xffffffcc));
            g.fillRect (c.x - 6, c.y - 8, 12.0f, 15.0f);
            g.setColour (juce::Colours::black);
            g.drawRect (c.x - 6, c.y - 8, 12.0f, 15.0f, 1.0f);
            if (icon == iconOpen)
            {
                g.setColour (juce::Colour (0xffe8c050));
                g.fillRect (c.x - 9, c.y - 1, 12.0f, 9.0f);
                g.setColour (juce::Colours::black);
                g.drawRect (c.x - 9, c.y - 1, 12.0f, 9.0f, 1.0f);
            }
            if (icon == iconSave)
            {
                g.setColour (juce::Colour (0xff3050a0));
                g.fillRect (c.x - 1, c.y, 10.0f, 9.0f);
                g.setColour (juce::Colours::white);
                g.fillRect (c.x + 1, c.y + 1, 6.0f, 3.0f);
            }
            if (icon == iconPrint)
            {
                g.setColour (juce::Colour (0xff909090));
                g.fillRect (c.x - 9, c.y + 1, 18.0f, 7.0f);
                g.setColour (juce::Colours::black);
                g.drawRect (c.x - 9, c.y + 1, 18.0f, 7.0f, 1.0f);
            }
            return;
        }
        case iconStop:    p.addRectangle (c.x - 5, c.y - 5, 10, 10); g.setColour (juce::Colours::black); break;
        case iconPause:   p.addRectangle (c.x - 5, c.y - 6, 3, 12); p.addRectangle (c.x + 2, c.y - 6, 3, 12); g.setColour (juce::Colours::black); break;
        case iconRewind:  p.addTriangle (c.x, c.y - 6, c.x, c.y + 6, c.x - 7, c.y); p.addTriangle (c.x + 7, c.y - 6, c.x + 7, c.y + 6, c.x, c.y); g.setColour (juce::Colour (0xff2040c0)); break;
        case iconPlay:    p.addTriangle (c.x - 5, c.y - 7, c.x - 5, c.y + 7, c.x + 7, c.y); g.setColour (juce::Colour (0xff109020)); break;
        case iconForward: p.addTriangle (c.x - 7, c.y - 6, c.x - 7, c.y + 6, c.x, c.y); p.addTriangle (c.x, c.y - 6, c.x, c.y + 6, c.x + 7, c.y); g.setColour (juce::Colour (0xff2040c0)); break;
        case iconRecord:  p.addEllipse (c.x - 5, c.y - 5, 10, 10); g.setColour (juce::Colour (0xffd01010)); break;
        case iconStep:
            p.addRectangle (c.x - 7, c.y + 2, 5, 5); p.addRectangle (c.x - 2, c.y - 2, 5, 9); p.addRectangle (c.x + 3, c.y - 6, 5, 13);
            g.setColour (juce::Colour (0xffd01010));
            break;
        case iconLoop:
            g.setColour (juce::Colour (0xff109020));
            g.strokePath (loopIconPath (c), juce::PathStrokeType (2.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            {
                juce::Path t; // el triángulo de reproducir, pequeño, dentro
                t.addTriangle (c.x - 2, c.y - 3, c.x - 2, c.y + 3, c.x + 3, c.y);
                g.fillPath (t);
            }
            return;
        case iconFullScreen:
        case iconShrink:
        case iconExpand:
            g.setColour (juce::Colours::black);
            g.strokePath (windowIconPath (icon, c), juce::PathStrokeType (1.8f, juce::PathStrokeType::mitered, juce::PathStrokeType::square));
            return;
        default: break;
    }
    g.fillPath (p);
}

/** Iconos de línea: trazos finos de un solo color (el del tema); grabar sigue en rojo. */
void drawLineIcon (juce::Graphics& g, int icon, juce::Rectangle<float> r, juce::Colour colour, float stroke)
{
    const auto c = r.getCentre();
    juce::Path p;
    switch (icon)
    {
        case iconNew:
            p.startNewSubPath (c.x - 6, c.y - 8); p.lineTo (c.x + 2, c.y - 8); p.lineTo (c.x + 6, c.y - 4);
            p.lineTo (c.x + 6, c.y + 8); p.lineTo (c.x - 6, c.y + 8); p.closeSubPath();
            p.startNewSubPath (c.x + 2, c.y - 8); p.lineTo (c.x + 2, c.y - 4); p.lineTo (c.x + 6, c.y - 4);
            break;
        case iconOpen:
            p.startNewSubPath (c.x - 8, c.y + 7); p.lineTo (c.x - 8, c.y - 6); p.lineTo (c.x - 3, c.y - 6); p.lineTo (c.x - 1, c.y - 4);
            p.lineTo (c.x + 7, c.y - 4); p.lineTo (c.x + 7, c.y - 1);
            p.startNewSubPath (c.x - 8, c.y + 7); p.lineTo (c.x - 5, c.y - 1); p.lineTo (c.x + 9, c.y - 1); p.lineTo (c.x + 6, c.y + 7); p.closeSubPath();
            break;
        case iconSave:
            p.addRoundedRectangle (c.x - 7, c.y - 7, 14, 14, 2);
            p.addRectangle (c.x - 4, c.y - 7, 8, 5);
            p.addRectangle (c.x - 4, c.y + 2, 8, 5);
            break;
        case iconPrint:
            p.addRectangle (c.x - 5, c.y - 8, 10, 6);
            p.addRoundedRectangle (c.x - 8, c.y - 2, 16, 8, 2);
            p.addRectangle (c.x - 5, c.y + 3, 10, 6);
            break;
        case iconStop:    p.addRoundedRectangle (c.x - 6, c.y - 6, 12, 12, 2); break;
        case iconPause:   p.addRoundedRectangle (c.x - 6, c.y - 7, 4, 14, 1.5f); p.addRoundedRectangle (c.x + 2, c.y - 7, 4, 14, 1.5f); break;
        case iconRewind:  p.startNewSubPath (c.x, c.y - 6); p.lineTo (c.x - 6, c.y); p.lineTo (c.x, c.y + 6);
                          p.startNewSubPath (c.x + 7, c.y - 6); p.lineTo (c.x + 1, c.y); p.lineTo (c.x + 7, c.y + 6); break;
        case iconForward: p.startNewSubPath (c.x, c.y - 6); p.lineTo (c.x + 6, c.y); p.lineTo (c.x, c.y + 6);
                          p.startNewSubPath (c.x - 7, c.y - 6); p.lineTo (c.x - 1, c.y); p.lineTo (c.x - 7, c.y + 6); break;
        case iconPlay:    p.addTriangle (c.x - 5, c.y - 7, c.x - 5, c.y + 7, c.x + 7, c.y); break;
        case iconRecord:
            g.setColour (juce::Colour (0xffd01010));
            g.drawEllipse (c.x - 7, c.y - 7, 14, 14, stroke);
            g.fillEllipse (c.x - 3.5f, c.y - 3.5f, 7, 7);
            return;
        case iconStep:
            p.startNewSubPath (c.x - 8, c.y + 7); p.lineTo (c.x - 8, c.y + 2); p.lineTo (c.x - 3, c.y + 2); p.lineTo (c.x - 3, c.y - 2);
            p.lineTo (c.x + 2, c.y - 2); p.lineTo (c.x + 2, c.y - 6); p.lineTo (c.x + 8, c.y - 6); p.lineTo (c.x + 8, c.y + 7); p.closeSubPath();
            break;
        case iconFullScreen:
        case iconShrink:
        case iconExpand:
            p = windowIconPath (icon, c);
            break;
        case iconLoop:
            p = loopIconPath (c);
            p.addTriangle (c.x - 2, c.y - 3, c.x - 2, c.y + 3, c.x + 3, c.y);
            break;
        default: break;
    }
    g.setColour (colour);
    g.strokePath (p, juce::PathStrokeType (stroke, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
}

/** Botones redondos: un disco de color con el icono en blanco. */
void drawRoundIcon (juce::Graphics& g, int icon, juce::Rectangle<float> r, juce::Colour colour)
{
    const float d = juce::jmin (r.getWidth(), r.getHeight()) - 2.0f;
    const auto disc = juce::Rectangle<float> (d, d).withCentre (r.getCentre());
    const auto fill = icon == iconRecord ? juce::Colour (0xffd01010)
                    : icon == iconPlay || icon == iconLoop ? juce::Colour (0xff1b8a3a) : colour;
    juce::Path circle;
    circle.addEllipse (disc);
    juce::DropShadow (juce::Colours::black.withAlpha (0.3f), 3, { 0, 1 }).drawForPath (g, circle);
    g.setGradientFill (juce::ColourGradient (fill.brighter (0.25f), disc.getCentreX(), disc.getY(), fill.darker (0.2f), disc.getCentreX(), disc.getBottom(), false));
    g.fillPath (circle);
    // El icono, en blanco y algo más pequeño
    juce::Graphics::ScopedSaveState save (g);
    const auto inner = disc.reduced (d * 0.12f);
    g.addTransform (juce::AffineTransform::scale (0.78f, 0.78f, inner.getCentreX(), inner.getCentreY()));
    if (icon == iconRecord)
    {
        g.setColour (juce::Colours::white);
        g.fillEllipse (juce::Rectangle<float> (8, 8).withCentre (inner.getCentre()));
        return;
    }
    drawLineIcon (g, icon, inner, juce::Colours::white, 2.0f);
    if (icon == iconPlay || icon == iconStop || icon == iconPause)
    {
        // Los de transporte, rellenos
        g.setColour (juce::Colours::white);
        const auto c = inner.getCentre();
        juce::Path p;
        if (icon == iconPlay) p.addTriangle (c.x - 5, c.y - 7, c.x - 5, c.y + 7, c.x + 7, c.y);
        if (icon == iconStop) p.addRoundedRectangle (c.x - 6, c.y - 6, 12, 12, 2);
        if (icon == iconPause) { p.addRoundedRectangle (c.x - 6, c.y - 7, 4, 14, 1.5f); p.addRoundedRectangle (c.x + 2, c.y - 7, 4, 14, 1.5f); }
        g.fillPath (p);
    }
}

void drawIcon (juce::Graphics& g, int icon, juce::Rectangle<float> r)
{
    const auto& set = style::icons();
    if (set.set == style::Icons::Lines)      drawLineIcon (g, icon, r, set.colour, 1.6f);
    else if (set.set == style::Icons::Round) drawRoundIcon (g, icon, r, set.colour);
    else                                     drawClassicIcon (g, icon, r);
}
} // namespace

class TransportBar::ToolButton : public juce::Button
{
public:
    ToolButton (int i, const juce::String& caption) : juce::Button (caption), icon (i)
    {
        setWantsKeyboardFocus (false);
    }

    bool latched = false;
    bool rightClick = false; // el último clic fue con el botón derecho

    void clicked (const juce::ModifierKeys& mods) override
    {
        rightClick = mods.isPopupMenu();
        juce::Button::clicked (mods);
    }

    void paintButton (juce::Graphics& g, bool over, bool down) override
    {
        const style::TintScope scope (*this);
        auto r = getLocalBounds().toFloat();
        const bool pressed = down || latched;
        // Como los botones de la paleta: con relieve, siempre con su forma (salvo con iconos de
        // botones redondos, que ya lo son)
        const bool framed = style::relief() && style::icons().set != style::Icons::Round;
        if (style::relief() && ! framed && ! (over || pressed))
            ; // el fondo degradado de la barra se ve a través
        else
        {
            if (framed)
                style::joinedButton (g, r, latched ? juce::Colour (0xffe8e4dc) : style::face, over, pressed);
            else
                style::toolButton (g, r, latched ? juce::Colour (0xffe8e4dc) : style::face, over, pressed, false);
        }
        const float shift = pressed ? 1.0f : 0.0f;
        auto* bar = findParentComponentOfClass<TransportBar>();
        const bool labels = style::icons().labels && (bar == nullptr || ! bar->isCompact());
        auto iconArea = (labels ? r.removeFromTop (r.getHeight() - 13) : r).translated (style::relief() ? 0.0f : shift, shift);
        drawIcon (g, icon, iconArea);
        if (! labels)
            return;
        g.setColour (style::ink());
        g.setFont (juce::FontOptions (11.0f));
        g.drawText (getName(), r, juce::Justification::centred);
    }

    void setIcon (int i)  { icon = i; repaint(); }

private:
    int icon;
};

/** Contador estilo pantalla LCD: Compás : Tiempo : Tick. */
class TransportBar::Counter : public juce::Component
{
public:
    juce::String text { "1:1:0" };
    bool compact = false;

    /** Cada campo con un número fijo de dígitos (los que sobran, apagados), como un display real:
        los dígitos no cambian de sitio al pasar de 9 a 10 o de 0 a 120. */
    juce::String fixedWidth() const
    {
        static const int widths[] = { 3, 2, 3 };
        auto parts = juce::StringArray::fromTokens (text, ":", {});
        juce::String out;
        for (int i = 0; i < parts.size(); ++i)
        {
            auto field = parts[i].trim();
            const int w = i < 3 ? widths[i] : 1;
            while (field.length() < w)
                field = " " + field;
            out << (i > 0 ? ":" : "") << field;
        }
        return out;
    }

    void paint (juce::Graphics& g) override
    {
        auto r = getLocalBounds().toFloat();
        style::lcd (g, r);
        const auto shown = fixedWidth();
        // Números de display de LEDs (segmentos); con relieve, además, con resplandor
        if (compact)
        {
            style::sevenSegment (g, shown, r.reduced (6.0f, 4.0f), juce::Colour (0xff3dff6a));
            return;
        }
        style::sevenSegment (g, shown, r.withTrimmedBottom (14).reduced (8.0f, 5.0f), juce::Colour (0xff3dff6a));
        g.setFont (juce::FontOptions (10.0f));
        g.setColour (juce::Colour (0xffc0c0c0));
        // Las etiquetas, bajo cada grupo de dígitos (3 : 2 : 3)
        auto labels = r.removeFromBottom (13).reduced (8.0f, 0.0f);
        const float w = labels.getWidth();
        g.drawText (txt ("Compás"), labels.removeFromLeft (w * 0.40f), juce::Justification::centred);
        g.drawText ("Tiempo", labels.removeFromLeft (w * 0.27f), juce::Justification::centred);
        g.drawText ("Tick", labels, juce::Justification::centred);
    }
};

TransportBar::TransportBar (Project& p) : project (p)
{
    add (iconNew, "Nuevo", "Nuevo (Ctrl+N)", [this] { if (onNew) onNew(); });
    add (iconOpen, "Abrir", "Abrir (Ctrl+O)", [this] { if (onOpen) onOpen(); });
    add (iconSave, "Guardar", "Guardar (Ctrl+S)", [this] { if (onSave) onSave(); });
    add (iconPrint, "Imprimir", txt ("Imprimir la partitura"), [this] { if (onPrint) onPrint(); });
    separators.push_back (buttons.size());
    stopButton = add (iconStop, "Parar", "Parar (Espacio)", [this] { if (onStop) onStop(); });
    pauseButton = add (iconPause, "Pausa", "Pausa", [this] { if (onPause) onPause(); });
    auto* rewind = add (iconRewind, "Rebob.", txt ("Rebobinar un compás (clic derecho o Inicio = al principio)"), {});
    rewind->onClick = [this, rewind]
    {
        if (rewind->rightClick) { if (onRewindToStart) onRewindToStart(); }
        else if (onRewind) onRewind();
    };
    playButton = add (iconPlay, "Reproducir", "Reproducir desde el triángulo rojo de la regla (Espacio, F5)", [this] { if (onPlay) onPlay(); });
    loopButton = add (iconLoop, "Bucle", txt ("Reproducir en bucle: del principio al final del bucle una y otra vez (otra vez = parar). "
                                               "El bucle se marca en la regla: Ctrl+clic = principio, Alt+clic = final "
                                               "(o Ctrl+arrastrar; Ctrl+doble clic lo quita)"),
                      [this] { if (onLoop) onLoop(); });
    add (iconForward, "Avanzar", txt ("Avanzar un compás"), [this] { if (onForward) onForward(); });
    recordButton = add (iconRecord, "Grabar", txt ("Grabar en tiempo real desde el teclado MIDI, en las pistas con Rec activado"),
                        [this] { if (onRecord) onRecord(); });
    stepButton = add (iconStep, "Paso", txt ("Entrada paso a paso: cada nota del teclado MIDI se escribe en el cursor"),
                      [this] { if (onStep) onStep(); });
    separators.push_back (buttons.size());

    counter = std::make_unique<Counter>();
    addAndMakeVisible (*counter);

    tempoScale.setSliderStyle (juce::Slider::LinearHorizontal);
    tempoScale.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    tempoScale.setRange (25.0, 200.0, 1.0);
    tempoScale.setValue (100.0, juce::dontSendNotification);
    tempoScale.setDoubleClickReturnValue (true, 100.0);
    tempoScale.setWantsKeyboardFocus (false);
    tempoScale.setTooltip (txt ("Velocidad de reproducción (doble clic = 100%); se guarda con la obra. El tempo escrito de la canción se cambia en Música > Tempo."));
    tempoScale.onValueChange = [this]
    {
        if (onTempoScale) onTempoScale (tempoScale.getValue() / 100.0);
        setTempoScale (tempoScale.getValue() / 100.0);
    };
    addAndMakeVisible (tempoScale);
    for (auto* l : { &tempoPercent, &tempoValue })
    {
        l->setJustificationType (juce::Justification::centred);
        l->setFont (juce::FontOptions (11.0f));
        addAndMakeVisible (l);
    }
    setTempoScale (1.0);

    // A la derecha: pantalla completa y encoger la barra (para pantallas pequeñas)
    fullScreenButton = add (iconFullScreen, "Pantalla", txt ("Pantalla completa (F11)"), [this] { if (onFullScreen) onFullScreen(); });
    compactButton = add (iconShrink, "Encoger", txt ("Encoger la barra: solo los iconos"), [this] { if (onToggleCompact) onToggleCompact(); });
}

TransportBar::~TransportBar() = default;

void TransportBar::setCompact (bool c)
{
    compact = c;
    counter->compact = c;
    compactButton->setIcon (c ? iconExpand : iconShrink);
    compactButton->setTooltip (c ? txt ("Desplegar la barra: iconos con su nombre") : txt ("Encoger la barra: solo los iconos"));
    tempoPercent.setVisible (! c);
    tempoValue.setVisible (! c);
    resized();
    repaint();
}

TransportBar::ToolButton* TransportBar::add (int icon, const juce::String& caption, const juce::String& tip, std::function<void()> action)
{
    auto* b = buttons.add (new ToolButton (icon, caption));
    b->setTooltip (tip);
    b->onClick = std::move (action);
    addAndMakeVisible (b);
    return b;
}

void TransportBar::refresh (const State& s)
{
    playButton->latched = s.playing && ! s.recording && ! s.looping;
    loopButton->latched = s.playing && s.looping;
    pauseButton->latched = s.paused;
    recordButton->latched = s.recording;
    stepButton->latched = s.stepping;
    stopButton->latched = false;
    for (auto* b : buttons) b->repaint();
    setTempoScale (tempoScale.getValue() / 100.0);
}

void TransportBar::setTempoScale (double scale)
{
    tempoScale.setValue (scale * 100.0, juce::dontSendNotification);
    tempoPercent.setText (juce::String (juce::roundToInt (scale * 100.0)) + "%", juce::dontSendNotification);
    tempoValue.setText ("Tempo " + juce::String (juce::roundToInt (project.song.tempo * scale)), juce::dontSendNotification);
}

void TransportBar::setPosition (double ticks)
{
    const auto text = project.song.formatPosition ((int) std::floor (ticks));
    if (text != counter->text)
    {
        counter->text = text;
        counter->repaint();
    }
}

void TransportBar::paint (juce::Graphics& g)
{
    const style::TintScope scope (*this);
    style::panel (g, getLocalBounds().toFloat(), style::face);
    g.setColour (style::bg (juce::Colour (0xff808080)));
    g.drawHorizontalLine (getHeight() - 2, 0.0f, (float) getWidth());
    g.setColour (style::bg (juce::Colours::white));
    g.drawHorizontalLine (getHeight() - 1, 0.0f, (float) getWidth());

    for (int index : separators)
        if (index > 0 && index <= buttons.size())
        {
            const int x = buttons[index - 1]->getRight() + 4;
            g.setColour (style::bg (juce::Colour (0xff808080)));
            g.drawVerticalLine (x, 4.0f, (float) getHeight() - 6);
            g.setColour (style::bg (juce::Colours::white));
            g.drawVerticalLine (x + 1, 4.0f, (float) getHeight() - 6);
        }
}

void TransportBar::resized()
{
    // Los dos de la derecha, pegados al borde
    const int side = compact ? 30 : 44;
    int right = getWidth() - 4;
    for (auto* b : { compactButton, fullScreenButton })
    {
        right -= side;
        b->setBounds (right, 3, side, getHeight() - 7); // pegados: entre uno y otro, solo su borde
    }

    int x = 4;
    for (int i = 0; i < buttons.size(); ++i)
    {
        if (buttons[i] == fullScreenButton || buttons[i] == compactButton)
            continue;
        if (std::find (separators.begin(), separators.end(), i) != separators.end())
            x += compact ? 6 : 10;
        const int w = compact ? (buttons[i]->getName() == "Reproducir" ? 36 : 30)
                              : (buttons[i]->getName() == "Reproducir" ? 62 : 48);
        buttons[i]->setBounds (x, 3, w, getHeight() - 7);
        x += w; // pegados: entre uno y otro, solo su borde
    }
    x += compact ? 6 : 12;
    counter->setBounds (x, compact ? 3 : 4, compact ? 112 : 172, getHeight() - (compact ? 7 : 9));
    x += compact ? 118 : 184;
    const int tw = juce::jlimit (60, 140, right - x - 4);
    if (compact)
    {
        tempoScale.setBounds (x, 3, tw, getHeight() - 7);
    }
    else
    {
        tempoPercent.setBounds (x, 2, tw, 14);
        tempoScale.setBounds (x, 15, tw, 20);
        tempoValue.setBounds (x, 33, tw, 14);
    }
    tempoScale.setVisible (right - x > 50);
}
} // namespace ss
