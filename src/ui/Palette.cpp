// Palette.cpp
#include "Palette.h"
#include "Style.h"

namespace ss
{
namespace
{
const juce::Colour buttonColour { 0xffd4d0c8 };
}

class Palette::PaletteButton : public juce::Button
{
public:
    PaletteButton (std::function<void (juce::Graphics&, juce::Rectangle<float>)> d, std::function<bool()> on)
        : juce::Button ({}), drawer (std::move (d)), isOn (std::move (on))
    {
        setWantsKeyboardFocus (false);
    }

    void refresh()
    {
        if ((isOn && isOn()) != shownOn)
            repaint();
    }
    bool shownOn = false;

    void paintButton (juce::Graphics& g, bool over, bool down) override
    {
        const style::TintScope scope (*this);
        auto r = getLocalBounds().toFloat();
        const bool on = isOn && isOn();
        shownOn = on;
        const bool pressed = on || down;
        // El botón activo (cian) se queda cian; sobre él, el símbolo siempre en negro
        const bool iconColour = style::paletteUsesIcons() && style::icons().set != style::Icons::Classic
                                && style::icons().set != style::Icons::Flat && style::icons().set != style::Icons::Pixel;
        const auto symbol = on ? juce::Colours::black : iconColour ? style::icons().colour : style::ink();

        if (style::relief())
        {
            if (on)
            {
                static const style::Tint neutral;
                const style::TintScope plain (neutral); // el cian no se tiñe
                style::toolButton (g, r, style::activeColour(), over, pressed, true);
            }
            else
                style::toolButton (g, r, buttonColour, over, pressed, true);
            g.setColour (symbol);
            drawer (g, style::toolIconArea (r, pressed));
            return;
        }
        // Plano: el color y su línea al estilo Windows clásico, con el «Redondeo» del tema
        if (on)
        {
            static const style::Tint neutral;
            const style::TintScope plain (neutral); // el cian no se tiñe
            style::toolButton (g, r, style::activeColour(), false, true, true);
        }
        else
            style::toolButton (g, r, buttonColour, over, pressed, true);

        g.setColour (symbol);
        drawer (g, r.translated (pressed ? 1.0f : 0.0f, pressed ? 1.0f : 0.0f));
    }

    std::function<void (juce::Graphics&, juce::Rectangle<float>)> drawer;
    std::function<bool()> isOn;
};

Palette::Palette (Project& p, const MusicFont& f) : project (p), music (f)
{
    auto glyphDrawer = [this] (juce::juce_wchar symbol, float size)
    {
        // Escala con el botón y nunca se sale de él
        return [this, symbol, size] (juce::Graphics& g, juce::Rectangle<float> r)
        {
            music.drawFitted (g, symbol, r, size * r.getHeight() / 28.0f);
        };
    };
    auto done = [this] { refresh(); if (onAction) onAction(); };
    auto setTool = [this, done] (Tool t) { return [this, t, done] { project.tool = t; project.notifyChanged (false); done(); }; };
    auto toolIs = [this] (Tool t) { return [this, t] { return project.tool == t; }; };

    // --- Columna 1: herramientas ---
    add (0, 0, [] (juce::Graphics& g, juce::Rectangle<float> r)
         {
             juce::Path arrow;
             const auto c = r.getCentre();
             arrow.startNewSubPath (c.x - 4, c.y - 9);
             arrow.lineTo (c.x - 4, c.y + 6);
             arrow.lineTo (c.x, c.y + 2);
             arrow.lineTo (c.x + 3, c.y + 8);
             arrow.lineTo (c.x + 5, c.y + 7);
             arrow.lineTo (c.x + 2, c.y + 1);
             arrow.lineTo (c.x + 7, c.y + 1);
             arrow.closeSubPath();
             g.fillPath (arrow);
         },
         txt ("Flecha: seleccionar y mover notas (1 o V)"), setTool (Tool::Select), toolIs (Tool::Select));

    add (0, 1, glyphDrawer (glyph::noteQuarter, 5.5f),
         txt ("Nota: escribir notas con el ratón (2 o N)"), setTool (Tool::Note), toolIs (Tool::Note));

    add (0, 2, [this] (juce::Graphics& g, juce::Rectangle<float> r)
         {
             // Nota tachada dentro de un círculo, como la goma de Midisoft
             const auto c = r.getCentre();
             music.drawCentred (g, glyph::noteQuarter, r, 4.0f);
             g.drawEllipse (c.x - 10, c.y - 10, 20, 20, 1.5f);
             g.drawLine (c.x - 7, c.y + 7, c.x + 7, c.y - 7, 1.5f);
         },
         txt ("Goma: borrar notas con un clic (3 o X)"), setTool (Tool::Eraser), toolIs (Tool::Eraser));

    add (0, 3, [] (juce::Graphics& g, juce::Rectangle<float> r)
         {
             const auto c = r.getCentre();
             g.drawEllipse (c.x - 9, c.y - 7, 6, 6, 1.5f);
             g.drawEllipse (c.x - 9, c.y + 1, 6, 6, 1.5f);
             g.drawLine (c.x - 4, c.y - 3, c.x + 9, c.y + 5, 1.6f);
             g.drawLine (c.x - 4, c.y + 3, c.x + 9, c.y - 5, 1.6f);
         },
         txt ("Tijeras: arrastrar sobre compases para cortarlos (4 o K)"), setTool (Tool::Scissors), toolIs (Tool::Scissors));

    add (0, 4, [] (juce::Graphics& g, juce::Rectangle<float> r)
         {
             // Dos hojas, una encima de otra
             const auto c = r.getCentre();
             g.drawRect (juce::Rectangle<float> (c.x - 8, c.y - 8, 11, 13), 1.3f);
             g.fillRect (juce::Rectangle<float> (c.x - 3, c.y - 3, 11, 13));
         },
         txt ("Copiar: arrastrar sobre compases para copiarlos (sin quitarlos); se pegan con el pegamento"),
         setTool (Tool::Copy), toolIs (Tool::Copy));

    add (0, 5, [] (juce::Graphics& g, juce::Rectangle<float> r)
         {
             // Bote de pegamento
             const auto c = r.getCentre();
             juce::Path bottle;
             bottle.addRoundedRectangle (c.x - 6, c.y - 3, 12, 11, 2.0f);
             bottle.addTriangle (c.x - 3, c.y - 3, c.x + 3, c.y - 3, c.x, c.y - 10);
             g.strokePath (bottle, juce::PathStrokeType (1.3f));
             g.fillRect (c.x - 4, c.y + 1, 8.0f, 3.0f);
         },
         txt ("Pegamento: clic en un compás para pegar lo cortado o copiado (5 o P)"), setTool (Tool::Glue), toolIs (Tool::Glue));

    // Deshacer y rehacer: flecha curva hacia la izquierda o hacia la derecha
    auto curvedArrow = [] (bool back)
    {
        return [back] (juce::Graphics& g, juce::Rectangle<float> r)
        {
            const auto c = r.getCentre();
            const float s = back ? 1.0f : -1.0f;
            juce::Path arc;
            arc.startNewSubPath (c.x - 6 * s, c.y - 2);
            arc.cubicTo (c.x + 2 * s, c.y - 8, c.x + 10 * s, c.y - 2, c.x + 6 * s, c.y + 6);
            g.strokePath (arc, juce::PathStrokeType (1.6f));
            juce::Path head;
            head.addTriangle (c.x - 10 * s, c.y - 1, c.x - 4 * s, c.y - 7, c.x - 3 * s, c.y + 1);
            g.fillPath (head);
        };
    };
    add (0, 6, curvedArrow (true), txt ("Deshacer (Ctrl+Z)"),
         [this, done] { project.undo(); done(); }, [] { return false; });
    add (0, 7, curvedArrow (false), txt ("Rehacer (Ctrl+Y)"),
         [this, done] { project.redo(); done(); }, [] { return false; });

    // --- Columna 2: figuras ---
    struct Figure { juce::juce_wchar symbol; int ticks; const char* name; const char* key; };
    const Figure figures[] = {
        { glyph::noteWhole, kPPQ * 4, "Redonda", "1" },   { glyph::noteHalf, kPPQ * 2, "Blanca", "2" },
        { glyph::noteQuarter, kPPQ, "Negra", "4" },       { glyph::note8, kPPQ / 2, "Corchea", "8" },
        { glyph::note16, kPPQ / 4, "Semicorchea", "6" },  { glyph::note32, kPPQ / 8, "Fusa", "3" },
        { glyph::note64, kPPQ / 16, "Semifusa", "7" } };

    int row = 0;
    for (auto fig : figures)
    {
        const int ticks = fig.ticks;
        add (1, row++, glyphDrawer (fig.symbol, 5.5f), txt (fig.name) + " (" + fig.key + ")",
             [this, ticks, done] { project.setDuration (ticks); done(); },
             [this, ticks] { return project.durationTicks == ticks; });
    }

    add (1, row++, glyphDrawer (glyph::sharp, 7.0f), txt ("Sostenido: clic en una nota, o para la próxima (+)"),
         [this, done] { project.applyAccidentalToSelection (1); done(); }, [this] { return project.pendingAccidental == 1; });
    add (1, row++, glyphDrawer (glyph::flat, 7.0f), txt ("Bemol: clic en una nota, o para la próxima (-)"),
         [this, done] { project.applyAccidentalToSelection (-1); done(); }, [this] { return project.pendingAccidental == -1; });
    add (1, row++, glyphDrawer (glyph::natural, 7.0f), txt ("Becuadro: clic en una nota, o para la próxima (=)"),
         [this, done] { project.applyAccidentalToSelection (2); done(); }, [this] { return project.pendingAccidental == 2; });
    add (1, row++, glyphDrawer (glyph::dot, 9.0f), txt ("Puntillo (.)"),
         [this, done] { project.toggleDot(); done(); }, [this] { return project.dotted; });
    add (1, row++, glyphDrawer (glyph::tuplet3, 8.0f), txt ("Tresillo (T)"),
         [this, done] { project.toggleTriplet(); done(); }, [this] { return project.triplet; });

    // --- Columna 3: marcas (cada botón abre su submenú; se ponen donde está el cursor) ---
    auto menuButton = [this] (int which)
    {
        const int index = buttons.size(); // el botón que se va a crear
        return [this, which, index] { if (onMarksButton) onMarksButton (which, buttons[index]); };
    };
    add (2, 0, glyphDrawer (glyph::gClef, 4.6f), txt ("Clave: cambio de clave desde el compás del cursor ►"),
         menuButton (ClefMenu), [] { return false; });
    add (2, 1, glyphDrawer (glyph::dynamics[4], 7.0f), txt ("Dinámica: ppp ... fff en el cursor (suenan de verdad) ►"),
         menuButton (DynamicMenu), [] { return false; });
    add (2, 2, [] (juce::Graphics& g, juce::Rectangle<float> r)
         {
             // < y > pequeños
             const auto c = r.getCentre();
             g.drawLine (c.x - 9, c.y - 3, c.x - 1, c.y - 7, 1.4f); g.drawLine (c.x - 9, c.y - 3, c.x - 1, c.y + 1, 1.4f);
             g.drawLine (c.x + 9, c.y + 4, c.x + 1, c.y, 1.4f);     g.drawLine (c.x + 9, c.y + 4, c.x + 1, c.y + 8, 1.4f);
         },
         txt ("Reguladores (suenan de verdad): clic aquí y arrastra en la partitura de donde empieza a donde acaba. "
              "Hacia la derecha o hacia arriba, crescendo <; hacia la izquierda o hacia abajo, diminuendo > (Esc: nada)"),
         [this, done]
         {
             // Arma el arrastre (de un solo uso); pulsarlo otra vez lo deja
             if (project.tool == Tool::Hairpin)
                 project.tool = project.toolBeforeHairpin;
             else
             {
                 project.toolBeforeHairpin = project.tool;
                 project.tool = Tool::Hairpin;
             }
             project.notifyChanged (false);
             done();
         },
         toolIs (Tool::Hairpin));
    add (2, 3, glyphDrawer (glyph::pedalDown, 6.0f), txt ("Pedal: Ped. y * (pedal de resonancia de verdad) ►"),
         menuButton (PedalMenu), [] { return false; });
    add (2, 4, glyphDrawer (glyph::repeatRight, 4.6f), txt ("Barras: doble, final, discontinua y repeticiones (que se repiten de verdad) ►"),
         menuButton (BarlineMenu), [] { return false; });
    add (2, 5, [] (juce::Graphics& g, juce::Rectangle<float> r)
         {
             // Teclado pequeño con una flecha: insertar un cambio de instrumento
             const auto c = r.getCentre();
             const juce::Rectangle<float> kb (c.x - 10, c.y - 6, 20, 12);
             g.drawRect (kb, 1.2f);
             for (int k = 1; k < 5; ++k)
                 g.drawLine (kb.getX() + k * 4.0f, kb.getY(), kb.getX() + k * 4.0f, kb.getBottom(), 0.8f);
             for (float x : { 3.0f, 7.0f, 15.0f })
                 g.fillRect (kb.getX() + x, kb.getY(), 2.2f, 7.0f);
         },
         txt ("Instrumento: insertar un cambio de instrumento (programa) en el cursor, con su nombre ►"), menuButton (ProgramMenu), [] { return false; });
    add (2, 6, [this] (juce::Graphics& g, juce::Rectangle<float> r)
         {
             // Un 3/4 pequeño con las cifras de la fuente musical
             const float sp = 4.6f * r.getHeight() / 28.0f;
             auto top = r.withTrimmedBottom (r.getHeight() * 0.5f), bottom = r.withTrimmedTop (r.getHeight() * 0.5f);
             music.drawFitted (g, (juce::juce_wchar) (glyph::timeSig0 + 3), top.translated (0, top.getHeight() * 0.18f), sp, 0.9f);
             music.drawFitted (g, (juce::juce_wchar) (glyph::timeSig0 + 4), bottom.translated (0, -bottom.getHeight() * 0.18f), sp, 0.9f);
         },
         txt ("Compás: 3/4, 6/8... desde el compás del cursor (Alt + rueda sobre las cifras de la partitura) ►"), menuButton (MeterMenu), [] { return false; });
    add (2, 7, [this] (juce::Graphics& g, juce::Rectangle<float> r)
         {
             // Una negra con punto de staccato y acento
             const float sp = 4.6f * r.getHeight() / 28.0f;
             music.drawFitted (g, glyph::accentAbove, r.withTrimmedBottom (r.getHeight() * 0.55f), sp, 0.9f);
             music.drawFitted (g, glyph::staccatoAbove, r.withTrimmedTop (r.getHeight() * 0.35f).withTrimmedBottom (r.getHeight() * 0.3f), sp, 0.9f);
             music.drawFitted (g, glyph::headBlack, r.withTrimmedTop (r.getHeight() * 0.62f), sp, 0.9f);
         },
         txt ("Articulación de las notas elegidas: staccato, portato, tenuto, acento, marcato; legato y glissando ►"),
         menuButton (ArticulationMenu), [] { return false; });
}

Palette::~Palette() = default;

void Palette::add (int column, int row, std::function<void (juce::Graphics&, juce::Rectangle<float>)> drawer,
                   const juce::String& tooltip, std::function<void()> action, std::function<bool()> isOn)
{
    auto* b = buttons.add (new PaletteButton (std::move (drawer), std::move (isOn)));
    b->setTooltip (tooltip);
    b->onClick = std::move (action);
    cells.add ({ column, row });
    addAndMakeVisible (b);
}

void Palette::drawChosen (juce::Graphics& g, juce::Rectangle<float> r) const
{
    const int column = (project.tool == Tool::Hairpin ? project.toolBeforeHairpin : project.tool) == Tool::Note ? 1 : 0;
    for (int i = 0; i < buttons.size(); ++i)
        if (cells[i].x == column && buttons[i]->isOn && buttons[i]->isOn())
        {
            g.setColour (style::ink());
            buttons[i]->drawer (g, r);
            return;
        }
}

bool Palette::figuresShown() const
{
    // (con el regulador armado, como con la herramienta de antes: la paleta no se mueve)
    const Tool t = project.tool == Tool::Hairpin ? project.toolBeforeHairpin : project.tool;
    return figuresAlways || t == Tool::Note;
}

void Palette::setFiguresAlways (bool on)
{
    figuresAlways = on;
    refresh();
}

void Palette::refresh()
{
    // Se ha elegido o dejado la nota: sale o se va la columna de figuras
    if (figuresShown() != laidOutWithFigures)
    {
        laidOutWithFigures = figuresShown();
        resized();
        if (onColumnsChanged) onColumnsChanged();
    }
    // Solo los que cambian: con cada cambio de la obra se redibujaban los 40 (en un iPad antiguo se notaba)
    for (auto* b : buttons)
        static_cast<PaletteButton*> (b)->refresh();
}

void Palette::paint (juce::Graphics& g)
{
    const style::TintScope scope (*this);
    style::fillSurface (g, style::bg (buttonColour), getLocalBounds());
    if (! docked || fingers)
        return;
    // Asa: arrastrarla (o doble clic) suelta la paleta
    // Como la barra de título de la paleta suelta (inactiva), con el tema y el relieve
    auto grip = getLocalBounds().removeFromTop (gripHeight).toFloat();
    const auto bar = style::windowTitle (false);
    if (style::relief() || style::rounded (4.0f) >= 0.5f)
    {
        juce::Path p;
        p.addRoundedRectangle (grip.getX() + 1.0f, grip.getY() + 1.0f, grip.getWidth() - 2.0f, grip.getHeight() - 1.0f,
                               style::rounded (4.0f), style::rounded (4.0f), true, true, false, false);
        if (style::relief())
            g.setGradientFill (juce::ColourGradient (bar.brighter (0.35f), 0.0f, grip.getY(), bar.darker (0.25f), 0.0f, grip.getBottom(), false));
        else
            g.setColour (bar);
        g.fillPath (p);
    }
    else
    {
        g.setColour (bar);
        g.fillRect (grip);
    }
    g.setColour (juce::Colours::white);
    for (int i = 0; i < 3; ++i)
        for (int k = 0; k < 2; ++k)
            g.fillEllipse (6.0f + (float) i * 4.0f, 4.0f + (float) k * 5.0f, 2.0f, 2.0f);
    g.setFont (juce::FontOptions (11.0f));
    g.drawText ("Paleta", grip.withTrimmedLeft (20.0f), juce::Justification::centredLeft);
}

juce::Array<juce::Point<int>> Palette::layoutFor (int rowsFit, int& displayColumns) const
{
    juce::Array<juce::Point<int>> out;
    out.resize (cells.size());
    rowsFit = juce::jmax (1, rowsFit);
    int dc = 0;
    const bool figures = figuresShown();
    for (int c = 0; c < columns; ++c)
    {
        if (c == 1 && ! figures)
            continue; // (sus botones se esconden en resized)
        juce::Array<int> items; // índices de esta columna, por fila
        int maxRow = -1;
        for (int i = 0; i < cells.size(); ++i)
            if (cells[i].x == c)
            {
                items.add (i);
                maxRow = juce::jmax (maxRow, cells[i].y);
            }
        if (items.isEmpty())
            continue;
        std::sort (items.begin(), items.end(), [this] (int a, int b) { return cells[a].y < cells[b].y; });
        if (maxRow < rowsFit)
        {
            for (int i : items)
                out.set (i, { dc, cells[i].y });
            ++dc;
        }
        else
        {
            for (int k = 0; k < items.size(); ++k)
                out.set (items[k], { dc + k / rowsFit, k % rowsFit });
            dc += (items.size() + rowsFit - 1) / rowsFit;
        }
    }
    displayColumns = juce::jmax (1, dc);
    return out;
}

int Palette::dockedCell (int height) const
{
    // A dedo: que quepan las ocho herramientas en una columna
    if (fingers) return juce::jlimit (34, 42, (height - 8) / 8);
    return juce::jlimit (30, (int) buttonSize, (height - 8 - gripHeight) / rows);
}

int Palette::dockedWidthForHeight (int height) const
{
    const int cell = dockedCell (height);
    int displayColumns = columns;
    layoutFor ((height - 8 - grip()) / cell, displayColumns);
    return displayColumns * cell + 8;
}

void Palette::setDocked (bool shouldBeDocked)
{
    docked = shouldBeDocked;
    setTooltip (docked ? juce::String::fromUTF8 ("Arrastra el asa (o doble clic en ella) para que la paleta flote")
                       : juce::String::fromUTF8 ("Arrastra la ventana al borde izquierdo de la partitura para acoplarla"));
    setMouseCursor (juce::MouseCursor::NormalCursor);
    resized();
    repaint();
}

void Palette::resized()
{
    if (docked)
    {
        const int cell = dockedCell (getHeight());
        int displayColumns = columns;
        const auto pos = layoutFor ((getHeight() - 8 - grip()) / cell, displayColumns);
        for (int i = 0; i < buttons.size(); ++i)
        {
            buttons[i]->setVisible (cells[i].x != 1 || figuresShown());
            buttons[i]->setBounds (4 + pos[i].x * cell, grip() + 4 + pos[i].y * cell, cell, cell);
        }
        return;
    }
    const bool figures = figuresShown();
    const int shownColumns = currentColumns();
    for (int i = 0; i < buttons.size(); ++i)
    {
        // Las columnas ocupan todo el ancho de la ventana (Windows puede darle más ancho del pedido)
        const int cellW = juce::jmax (buttonSize, (getWidth() - 8) / shownColumns);
        const int cellH = juce::jmax (buttonSize, (getHeight() - 8) / rows);
        buttons[i]->setVisible (cells[i].x != 1 || figures);
        const int column = ! figures && cells[i].x == 2 ? 1 : cells[i].x; // sin figuras, las marcas pasan a la segunda
        buttons[i]->setBounds (4 + column * cellW, 4 + cells[i].y * cellH, cellW, cellH);
    }
}

void Palette::mouseDown (const juce::MouseEvent& e)
{
    draggingOut = false;
    if (docked && e.y < grip())
        setMouseCursor (juce::MouseCursor::DraggingHandCursor);
}

void Palette::mouseDrag (const juce::MouseEvent& e)
{
    if (docked && e.mouseDownPosition.y < grip() && e.getDistanceFromDragStart() > 6)
        draggingOut = true;
}

void Palette::mouseUp (const juce::MouseEvent& e)
{
    setMouseCursor (juce::MouseCursor::NormalCursor);
    if (draggingOut && onUndock)
    {
        // La ventana queda donde se soltó el asa
        const auto offset = e.mouseDownPosition.toInt();
        juce::MessageManager::callAsync ([cb = onUndock, p = e.getScreenPosition() - offset] { cb (p); });
    }
    draggingOut = false;
}

void Palette::mouseDoubleClick (const juce::MouseEvent& e)
{
    if (docked && e.y < grip() && onUndock)
        juce::MessageManager::callAsync ([cb = onUndock, p = getScreenPosition() + juce::Point<int> (getWidth() + 20, 0)] { cb (p); });
}

//==============================================================================
StepEntryPanel::StepEntryPanel (Project& p) : project (p)
{
    auto noFocus = [] (juce::Component& c) { c.setWantsKeyboardFocus (false); };
    auto done = [this] { refresh(); if (onAction) onAction(); };

    tie.setButtonText (txt ("Ligar a la nota anterior"));
    tie.onClick = [this, done] { project.stepEntry.tieToLast = tie.getToggleState(); done(); };
    addAndMakeVisible (tie);

    fill.setSliderStyle (juce::Slider::LinearVertical);
    fill.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    fill.setRange (5, 100, 1);
    fill.onValueChange = [this] { setFill ((int) fill.getValue()); };
    addAndMakeVisible (fill);
    fillValue.setJustificationType (juce::Justification::centred);
    addAndMakeVisible (fillValue);

    for (auto* b : { &staccato, &normal, &legato })
    {
        b->setRadioGroupId (1);
        addAndMakeVisible (b);
    }
    staccato.setButtonText ("Staccato");
    normal.setButtonText ("Normal");
    legato.setButtonText ("Legato");
    staccato.onClick = [this, done] { if (staccato.getToggleState()) { setFill (50); done(); } };
    normal.onClick = [this, done] { if (normal.getToggleState()) { setFill (90); done(); } };
    legato.onClick = [this, done] { if (legato.getToggleState()) { setFill (100); done(); } };

    for (auto* b : { &fromMidi, &overrideValue })
    {
        b->setRadioGroupId (2);
        addAndMakeVisible (b);
    }
    fromMidi.setButtonText ("Desde MIDI");
    overrideValue.setButtonText ("Valor fijo:");
    fromMidi.onClick = [this, done] { project.stepEntry.velocityFromMidi = fromMidi.getToggleState(); done(); };
    overrideValue.onClick = [this, done] { project.stepEntry.velocityFromMidi = ! overrideValue.getToggleState(); done(); };

    onLabel.setText ("On", juce::dontSendNotification);
    offLabel.setText ("Off", juce::dontSendNotification);
    beatLabel.setText ("Pulso", juce::dontSendNotification);
    tickLabel.setText ("Tick", juce::dontSendNotification);
    for (auto* l : { &onLabel, &offLabel, &beatLabel, &tickLabel })
    {
        l->setJustificationType (juce::Justification::centred);
        addAndMakeVisible (l);
    }

    for (auto* s : { &velocityOn, &velocityOff })
    {
        s->setSliderStyle (juce::Slider::IncDecButtons);
        s->setTextBoxStyle (juce::Slider::TextBoxLeft, false, 34, 20);
        s->setRange (1, 127, 1);
        addAndMakeVisible (s);
    }
    velocityOn.onValueChange = [this] { project.stepEntry.velocityOn = (int) velocityOn.getValue(); };
    velocityOff.onValueChange = [this] { project.stepEntry.velocityOff = (int) velocityOff.getValue(); };

    for (auto* l : { &beatValue, &tickValue })
    {
        l->setJustificationType (juce::Justification::centred);
        l->setColour (juce::Label::backgroundColourId, juce::Colours::white);
        l->setColour (juce::Label::textColourId, juce::Colours::black); // casilla blanca: texto negro con cualquier tema
        l->setColour (juce::Label::outlineColourId, juce::Colour (0xff808080));
        addAndMakeVisible (l);
    }

    dontShow.setButtonText (txt ("Dejar estos parámetros y no volver a mostrar"));
    dontShow.setTooltip (txt ("Se siguen usando estos valores. Para volver a ver la ventana: Ver › Parámetros de entrada por pasos."));
    dontShow.onClick = [this]
    {
        if (! dontShow.getToggleState())
            return;
        dontShow.setToggleState (false, juce::dontSendNotification);
        if (onDontShow)
            onDontShow();
    };
    addAndMakeVisible (dontShow);

    for (auto* c : std::initializer_list<juce::Component*> { &tie, &fill, &staccato, &normal, &legato, &fromMidi, &overrideValue, &dontShow })
        noFocus (*c);

    setSize (preferredWidth, preferredHeight);
    refresh();
}

void StepEntryPanel::setFill (int percent)
{
    project.stepEntry.fill = juce::jlimit (5, 100, percent);
    refresh();
}

void StepEntryPanel::refresh()
{
    const auto& se = project.stepEntry;
    tie.setToggleState (se.tieToLast, juce::dontSendNotification);
    fill.setValue (se.fill, juce::dontSendNotification);
    fillValue.setText (juce::String (se.fill) + "%", juce::dontSendNotification);
    staccato.setToggleState (se.fill == 50, juce::dontSendNotification);
    normal.setToggleState (se.fill == 90, juce::dontSendNotification);
    legato.setToggleState (se.fill == 100, juce::dontSendNotification);
    fromMidi.setToggleState (se.velocityFromMidi, juce::dontSendNotification);
    overrideValue.setToggleState (! se.velocityFromMidi, juce::dontSendNotification);
    velocityOn.setValue (se.velocityOn, juce::dontSendNotification);
    velocityOff.setValue (se.velocityOff, juce::dontSendNotification);

    const int len = project.inputLength();
    const int beat = project.song.ticksPerBeat();
    beatValue.setText (juce::String (len / beat), juce::dontSendNotification);
    tickValue.setText (juce::String (len % beat), juce::dontSendNotification);
}

void StepEntryPanel::paint (juce::Graphics& g)
{
    const style::TintScope scope (*this);
    style::fillSurface (g, style::bg (juce::Colour (0xffd4d0c8)), getLocalBounds());
    g.setColour (style::bg (juce::Colour (0xff808080)));
    g.setFont (juce::FontOptions (12.0f));
    auto group = [&] (juce::Rectangle<int> r, const juce::String& title)
    {
        g.setColour (style::bg (juce::Colour (0xff808080)));
        g.drawRect (r.withTrimmedTop (7), 1);
        g.setColour (style::bg (juce::Colour (0xffd4d0c8)));
        g.fillRect (r.getX() + 8, r.getY(), juce::GlyphArrangement::getStringWidthInt (g.getCurrentFont(), title) + 8, 14);
        g.setColour (style::ink());
        g.drawText (title, r.getX() + 12, r.getY(), 200, 14, juce::Justification::centredLeft);
    };
    group (fillBox, txt ("Duración que suena"));
    group (velocityBox, "Velocidad de la nota");
    group (durationBox, txt ("Duración de la figura"));
}

void StepEntryPanel::resized()
{
    tie.setBounds (8, 6, 180, 22);

    fillBox = { 8, 32, 176, 156 };
    fill.setBounds (fillBox.getX() + 8, fillBox.getY() + 20, 24, 126);
    fillValue.setBounds (fillBox.getX() + 40, fillBox.getY() + 20, 120, 20);
    staccato.setBounds (fillBox.getX() + 44, fillBox.getY() + 50, 120, 22);
    normal.setBounds (fillBox.getX() + 44, fillBox.getY() + 76, 120, 22);
    legato.setBounds (fillBox.getX() + 44, fillBox.getY() + 102, 120, 22);

    velocityBox = { 194, 6, 198, 98 };
    fromMidi.setBounds (velocityBox.getX() + 10, velocityBox.getY() + 18, 170, 20);
    overrideValue.setBounds (velocityBox.getX() + 10, velocityBox.getY() + 40, 170, 20);
    onLabel.setBounds (velocityBox.getX() + 4, velocityBox.getY() + 66, 26, 22);
    velocityOn.setBounds (velocityBox.getX() + 28, velocityBox.getY() + 66, 70, 22);
    offLabel.setBounds (velocityBox.getX() + 98, velocityBox.getY() + 66, 28, 22);
    velocityOff.setBounds (velocityBox.getX() + 124, velocityBox.getY() + 66, 70, 22);

    durationBox = { 194, 110, 198, 78 };
    beatLabel.setBounds (durationBox.getX() + 20, durationBox.getY() + 18, 70, 18);
    tickLabel.setBounds (durationBox.getX() + 108, durationBox.getY() + 18, 70, 18);
    beatValue.setBounds (durationBox.getX() + 20, durationBox.getY() + 40, 70, 24);
    tickValue.setBounds (durationBox.getX() + 108, durationBox.getY() + 40, 70, 24);

    dontShow.setBounds (8, 194, getWidth() - 16, 22);
}
} // namespace ss
