// PianoRoll.cpp
#include "PianoRoll.h"
#include "../model/DynamicsFromPlaying.h"
#include <array>

namespace ss
{
namespace
{
constexpr int scrollBarWidth = 14;

bool isBlackKey (int pitch) noexcept
{
    const int pc = ((pitch % 12) + 12) % 12;
    return pc == 1 || pc == 3 || pc == 6 || pc == 8 || pc == 10;
}

/** Do4 = 60, como en el resto del programa. */
juce::String keyName (int pitch)
{
    static const char* names[] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    pitch = juce::jlimit (0, 127, pitch);
    return juce::String (names[pitch % 12]) + juce::String (pitch / 12 - 1);
}

/** El papel oscuro (un tema con la partitura oscura): lo que se marca, se marca aclarando. */
bool isDark (juce::Colour paper) noexcept { return paper.getPerceivedBrightness() < 0.5f; }

/** Cuánto se distinguen dos colores: el contraste de las pautas de accesibilidad (de 1, iguales, a 21). */
float contrast (juce::Colour a, juce::Colour b) noexcept
{
    auto lin = [] (float c) { return c <= 0.04045f ? c / 12.92f : std::pow ((c + 0.055f) / 1.055f, 2.4f); };
    auto lum = [&] (juce::Colour c) { return 0.2126f * lin (c.getFloatRed()) + 0.7152f * lin (c.getFloatGreen()) + 0.0722f * lin (c.getFloatBlue()); };
    const float la = lum (a), lb = lum (b);
    return (juce::jmax (la, lb) + 0.05f) / (juce::jmin (la, lb) + 0.05f);
}
}

PianoRoll::PianoRoll (Project& p, ScoreCanvas& c) : project (p), canvas (c)
{
    setWantsKeyboardFocus (true);
    setOpaque (true);
    vScroll.setAutoHide (false);
    vScroll.addListener (this);
    addAndMakeVisible (vScroll);
    project.addChangeListener (this);
}

PianoRoll::~PianoRoll()
{
    project.removeChangeListener (this);
    vScroll.removeListener (this);
}

//==============================================================================
float PianoRoll::rowHeight() const noexcept
{
    return juce::jmax (5.0f, 11.0f * (float) canvas.scoreZoom);
}

int PianoRoll::keysWidth() const noexcept
{
    return canvas.clefZoneWidth();
}

int PianoRoll::laneHeight() const noexcept
{
    return juce::jmin (getHeight() / 3, juce::roundToInt (76.0 * juce::jlimit (0.8, 1.6, canvas.scoreZoom)));
}

float PianoRoll::yForPitch (int pitch) const noexcept
{
    return (float) (127 - pitch) * rowHeight() - juce::jmax (0.0f, scrollY);
}

int PianoRoll::pitchAtY (float y) const noexcept
{
    return juce::jlimit (0, 127, 127 - (int) std::floor ((y + juce::jmax (0.0f, scrollY)) / rowHeight()));
}

juce::Rectangle<float> PianoRoll::noteBounds (const Note& n) const noexcept
{
    const float x0 = canvas.xForTick (n.start), x1 = canvas.xForTick (n.end());
    return { x0, yForPitch (n.pitch) + 0.5f, juce::jmax (3.0f, x1 - x0 - 1.0f), rowHeight() - 1.0f };
}

float PianoRoll::soundingRight (const Track& t, const Note& n) const noexcept
{
    return canvas.xForTick (n.start + juce::jmax (1, t.playedLength (n)));
}

const Track* PianoRoll::track() const noexcept
{
    return project.track();
}

float PianoRoll::maxScrollY() const noexcept
{
    return juce::jmax (0.0f, 128.0f * rowHeight() - (float) notesHeight());
}

void PianoRoll::updateVScroll()
{
    vScroll.setRangeLimits (0.0, 128.0 * rowHeight(), juce::dontSendNotification);
    vScroll.setCurrentRange (juce::jmax (0.0f, scrollY), juce::jmax (1, notesHeight()), juce::dontSendNotification);
}

void PianoRoll::setScrollY (float y)
{
    const float clamped = juce::jlimit (0.0f, maxScrollY(), y);
    if (std::abs (clamped - scrollY) > 0.01f)
    {
        scrollY = clamped;
        repaint();
    }
    // (lo pedido, no lo recortado: sin sitio todavía —la ventana sin colocar—, se recuerda dónde iba)
    centreRow = (juce::jmax (0.0f, y) + (float) notesHeight() * 0.5f) / rowHeight();
    updateVScroll();
}

void PianoRoll::showTrackNotes()
{
    const auto* t = track();
    float centre = 60.0f; // el Do central
    if (t != nullptr && ! t->notes.empty())
    {
        std::vector<int> pitches;
        pitches.reserve (t->notes.size());
        for (auto& n : t->notes)
            pitches.push_back (n.pitch);
        const auto mid = pitches.begin() + (std::ptrdiff_t) (pitches.size() / 2);
        std::nth_element (pitches.begin(), mid, pitches.end());
        const int median = *mid;
        const auto [lo, hi] = std::minmax_element (pitches.begin(), pitches.end());
        // Si no se va de dos octavas y media, todo centrado; si no, donde hay más notas
        centre = *hi - *lo <= 30 ? (float) (*lo + *hi) * 0.5f : (float) median;
    }
    else if (t != nullptr && (clefWithoutOctave (t->clef) == Clef::Bass))
        centre = 48.0f;
    shownTrackId = t != nullptr ? t->id : 0;
    shownSong = project.songSerial;
    scrollY = -1.0f; // (que setScrollY lo ponga aunque coincida)
    setScrollY ((127.5f - centre) * rowHeight() - (float) notesHeight() * 0.5f);
}

void PianoRoll::resized()
{
    vScroll.setBounds (getWidth() - scrollBarWidth, 0, scrollBarWidth, notesHeight());
    if (centreRow < 0.0f)
        showTrackNotes();
    else
    {
        // Lo que estaba en medio sigue en medio
        const float keep = centreRow;
        scrollY = -1.0f;
        setScrollY (keep * rowHeight() - (float) notesHeight() * 0.5f);
    }
}

void PianoRoll::visibilityChanged()
{
    // (isVisible y no isShowing: si la ventana aún no está en pantalla —al arrancar con el piano roll puesto—, cuando
    // lo esté nadie avisa; el reloj queda en marcha y es él quien mira si se ve)
    if (isVisible())
    {
        // A donde están las notas de la pista; si es la misma que la última vez, donde se dejó
        const auto* t = track();
        if (centreRow < 0.0f || t == nullptr || t->id != shownTrackId || project.songSerial != shownSong)
            showTrackNotes();
        else
            resized();
        seen = {};
        startTimerHz (30);
    }
    else
    {
        stopTimer();
        // Nada a medias en la partitura (la línea de dónde va a quedar, un arrastre)
        mouseInside = false;
        hoverNote = 0;
        hoverPitch = -1;
        canvas.mouseInside = false;
        canvas.hoverTrack = -1;
        if (drag != Drag::None)
            endDrag();
        else
            canvas.updateGuide();
    }
}

PianoRoll::Zone PianoRoll::zoneAt (juce::Point<float> p) const noexcept
{
    const bool left = p.x < (float) keysWidth();
    if (p.y >= (float) notesHeight())
        return left ? Zone::LaneHeader : Zone::Lane;
    return left ? Zone::Keys : Zone::Notes;
}

int PianoRoll::measureAtX (float x) const noexcept
{
    return project.song.measureAt (juce::jmax (0, (int) std::floor (canvas.tickForX (x))));
}

const Note* PianoRoll::noteAt (juce::Point<float> p) const
{
    const auto* t = track();
    if (t == nullptr || zoneAt (p) != Zone::Notes)
        return nullptr;
    // La que empezó más tarde, si se solapan (está pintada encima)
    for (auto it = t->notes.rbegin(); it != t->notes.rend(); ++it)
    {
        auto r = noteBounds (*it);
        if (r.withWidth (juce::jmax (5.0f, r.getWidth())).expanded (0.5f).contains (p))
            return &*it;
    }
    return nullptr;
}

bool PianoRoll::onRightEdge (const Note& n, juce::Point<float> p) const
{
    const auto r = noteBounds (n);
    const float edge = juce::jlimit (3.0f, 7.0f, r.getWidth() * 0.35f);
    return p.x >= r.getRight() - edge;
}

int PianoRoll::slotAt (double rawTick, int figure) const
{
    const int raw = juce::jmax (0, (int) std::floor (rawTick));
    const int m = project.song.measureAt (raw);
    const int start = project.song.measureStart (m);
    const auto slots = canvas.slotsFor (m, figure);
    int best = start + slots.front();
    for (const int s : slots)
        if (start + s <= raw && start + s > best)
            best = start + s;
    return best;
}

int PianoRoll::soundingVelocity (const Note& n) const
{
    return canvas.soundingVelocity (project.currentTrack, n);
}

juce::Colour PianoRoll::noteColour (const Note& n, double playhead, juce::Colour base) const
{
    // Como en la partitura: bajo el ratón, en rojo; elegida, del color de lo elegido del tema; sonando, del de la
    // nota que suena del tema
    if (n.id == hoverNote && drag == Drag::None)
        return canvas.colours.hover;
    if (project.selection.count (n.id) > 0)
        return canvas.colours.accent;
    if (playhead >= 0 && n.start <= playhead && playhead < n.start + n.soundingLength())
        return canvas.colours.sounding;
    // Las demás, del color de las barras de la pista, más vivo cuanto más fuerte suena
    return base.withMultipliedAlpha (0.30f + 0.70f * (float) soundingVelocity (n) / 127.0f);
}

juce::Colour PianoRoll::barColour (const Track& t) const
{
    if (! t.hasColour())
        return canvas.colours.ink; // la tinta de las notas del tema
    // El tono es el de la pista; la saturación y el brillo, los que el tema da a las pistas con color en la partitura
    auto c = canvas.trackScoreLook.adjust (juce::Colour (t.colour)).withAlpha (1.0f);
    // ...y que se distinga del papel: hacia el negro (hacia el blanco, en papel oscuro) lo justo para verse
    const auto paper = canvas.paperColour.withAlpha (1.0f);
    const auto towards = isDark (paper) ? juce::Colours::white : juce::Colours::black;
    for (int i = 0; i < 8 && contrast (c, paper) < 2.0f; ++i)
        c = c.interpolatedWith (towards, 0.12f);
    return c;
}

juce::Colour PianoRoll::keyLight() const
{
    const auto paper = canvas.paperColour.withAlpha (1.0f), ink = canvas.colours.ink.withAlpha (1.0f);
    return paper.getPerceivedBrightness() >= ink.getPerceivedBrightness() ? paper : ink;
}

juce::Colour PianoRoll::keyDark() const
{
    const auto paper = canvas.paperColour.withAlpha (1.0f), ink = canvas.colours.ink.withAlpha (1.0f);
    return paper.getPerceivedBrightness() >= ink.getPerceivedBrightness() ? ink : paper;
}

//==============================================================================
void PianoRoll::paint (juce::Graphics& g)
{
    canvas.playContexts.clear(); // (las dinámicas pueden haber cambiado)
    const auto& col = canvas.colours;
    const int keysW = keysWidth(), notesH = notesHeight();
    const auto clip = g.getClipBounds();
    {
        // El fondo es el que la partitura pinta para la pista en edición, con los datos del tema: el papel con su
        // imagen, el velo de la pista (el de lo elegido o, si la pista tiene color, el suyo) y la textura del papel.
        // La imagen ocupa el piano roll entero, como ocupa la partitura: al cambiar de pestaña no se mueve.
        const auto view = getLocalBounds();
        canvas.paintBackdrop (g, clip.getIntersection (view.withTrimmedLeft (keysW)), true, &view);
    }
    int firstTick = juce::jmax (0, (int) canvas.scrollTick - kPPQ);
    int lastTick = (int) canvas.tickForX ((float) getWidth()) + kPPQ;
    // Si solo se repinta una franja (la reproducción), solo lo que toca
    if (clip.getX() > keysW)
        firstTick = juce::jmax (firstTick, (int) canvas.tickForX ((float) clip.getX()) - kPPQ);
    if (clip.getRight() < getWidth())
        lastTick = juce::jmin (lastTick, (int) canvas.tickForX ((float) clip.getRight()) + kPPQ);
    const double playhead = canvas.getPlayhead ? canvas.getPlayhead() : -1.0;
    const auto* t = track();

    {
        juce::Graphics::ScopedSaveState state (g);
        g.reduceClipRegion (keysW, 0, juce::jmax (0, getWidth() - keysW), notesH);
        paintLanes (g, firstTick, lastTick);

        // Los compases elegidos (tijeras, Edición > Seleccionar compases) de esta pista
        if (t != nullptr && project.measures.active() && project.measures.includes (t->id))
        {
            const float x1 = canvas.xForTick ((double) project.song.measureStart (project.measures.from));
            const float x2 = canvas.xForTick ((double) project.song.measureStart (project.measures.to + 1));
            const juce::Rectangle<float> r (x1, 0.0f, x2 - x1, (float) notesH);
            g.setColour (col.cut);
            g.fillRect (r);
            g.setColour (col.accent.withAlpha (0.6f));
            g.drawRect (r, 1.0f);
        }

        if (t != nullptr)
            paintNotes (g, firstTick, lastTick, playhead);

        // La nota que se va a poner (con la herramienta de la nota)
        if (t != nullptr && project.tool == Tool::Note && drag == Drag::None && mouseInside && hoverNote == 0
            && zoneAt (hoverPos) == Zone::Notes && ! canvas.readOnly)
        {
            Note ghost;
            ghost.start = slotAt (canvas.tickForX (hoverPos.x), project.inputLength());
            ghost.length = project.inputLength();
            ghost.pitch = pitchAtY (hoverPos.y);
            g.setColour (col.accent.withAlpha (0.35f));
            g.fillRoundedRectangle (noteBounds (ghost), 2.0f);
        }

        // Cursor de escritura
        if (t != nullptr)
        {
            const float x = canvas.xForTick (project.cursorTick);
            g.setColour (col.accent.withAlpha (0.7f));
            g.fillRect (juce::Rectangle<float> (x - 1.0f, 0.0f, 2.0f, (float) notesH));
        }

        if (drag == Drag::Lasso)
        {
            g.setColour (col.accent.withAlpha (0.12f));
            g.fillRect (lasso);
            g.setColour (col.accent.withAlpha (0.7f));
            g.drawRect (lasso, 1.0f);
        }
    }

    paintVelocityLane (g, firstTick, lastTick, playhead);

    {
        // Lo que cruza las notas y la fuerza: por dónde va la reproducción y dónde va a quedar lo que se coloca
        juce::Graphics::ScopedSaveState state (g);
        g.reduceClipRegion (keysW, 0, juce::jmax (0, getWidth() - keysW), getHeight());
        if (playhead >= 0)
        {
            g.setColour (col.play.withAlpha (0.8f));
            g.fillRect (juce::Rectangle<float> (canvas.xForTick (playhead) - 1.0f, 0.0f, 2.0f, (float) getHeight()));
        }
        else
        {
            // Parado: línea discontinua donde empezará la reproducción
            const float x = canvas.xForTick (project.playTick);
            g.setColour (col.play.withAlpha (0.45f));
            for (float y = 0.0f; y < (float) getHeight(); y += 8.0f)
                g.fillRect (juce::Rectangle<float> (x - 0.5f, y, 1.0f, 4.0f));
        }
        if (const int guide = canvas.lastGuideTick; guide >= 0)
        {
            const float x = std::floor (canvas.xForTick (guide)) + 0.5f;
            const bool onBeat = canvas.isOnBeat (guide);
            g.setColour (onBeat ? col.accent.withAlpha (0.6f) : col.accent.withAlpha (0.25f));
            if (onBeat)
                g.drawLine (x, 0.0f, x, (float) getHeight(), 1.6f);
            else
            {
                const float dashes[] = { 3.0f, 3.0f };
                g.drawDashedLine (juce::Line<float> (x, 0.0f, x, (float) getHeight()), dashes, 2, 1.0f);
            }
        }
    }

    paintKeyboard (g, playhead);
    paintWheelHint (g);
}

void PianoRoll::paintLanes (juce::Graphics& g, int firstTick, int lastTick)
{
    const auto& col = canvas.colours;
    const auto& song = project.song;
    const float rowH = rowHeight();
    const int notesH = notesHeight(), keysW = keysWidth();
    const float left = (float) keysW, width = (float) (getWidth() - keysW);
    const bool dark = isDark (canvas.paperColour);
    // Cada fila tira hacia el color de su tecla: sobre papel claro se oscurecen las de las negras (con la tinta de
    // las notas); sobre papel oscuro se aclaran las de las blancas
    const auto rowTint = (dark ? keyLight() : keyDark()).withAlpha (dark ? 0.07f : 0.06f);

    // Las filas; una línea entre octavas (Si / Do) y otra, más suave, entre Mi y Fa
    const int top = pitchAtY (0.0f), bottom = pitchAtY ((float) notesH);
    for (int p = top; p >= bottom; --p)
    {
        const float y = yForPitch (p);
        if (isBlackKey (p) != dark)
        {
            g.setColour (rowTint);
            g.fillRect (juce::Rectangle<float> (left, y, width, rowH));
        }
        const int pc = p % 12;
        const float alpha = pc == 0 ? 0.30f : pc == 5 ? 0.14f : rowH >= 9.0f ? 0.05f : 0.0f;
        if (alpha > 0.0f)
        {
            g.setColour (col.line.withAlpha (alpha));
            g.fillRect (juce::Rectangle<float> (left, std::round (y + rowH) - 0.5f, width, 1.0f));
        }
    }

    // La rejilla del tiempo: compases, tiempos y las muescas de la figura (las mismas de la regla); todas igual
    // de finas, más o menos marcadas
    const float line = ScoreCanvas::crispWidth (g);
    const int figure = juce::jmax (1, canvas.rulerFigure());
    const bool showSlots = figure * canvas.pxPerTick >= 6.0;
    const int m0 = song.measureAt (juce::jmax (0, firstTick)), m1 = song.measureAt (juce::jmax (0, lastTick));
    for (int m = m0; m <= m1; ++m)
    {
        const int start = song.measureStart (m), length = song.measureLength (m);
        const int beat = juce::jmax (1, song.timeSigAt (m).beat());
        auto vertical = [&] (int tick, float alpha)
        {
            g.setColour (col.line.withAlpha (alpha));
            g.fillRect (juce::Rectangle<float> (ScoreCanvas::crispX (*this, g, canvas.xForTick (tick)), 0.0f, line, (float) notesH));
        };
        if (showSlots)
            for (const int s : canvas.slotsFor (m, figure))
                if (s % beat != 0)
                    vertical (start + s, 0.09f);
        if (beat * canvas.pxPerTick >= 5.0)
            for (int b = beat; b < length; b += beat)
                vertical (start + b, 0.22f);
        vertical (start, 0.55f);
    }
}

void PianoRoll::paintNotes (juce::Graphics& g, int firstTick, int lastTick, double playhead)
{
    const auto& t = *track();
    const float rowH = rowHeight();
    const int notesH = notesHeight();
    const bool names = rowH >= 10.0f;
    const juce::Font font (juce::FontOptions (juce::jmin (10.5f, rowH - 1.0f)));
    const auto base = barColour (t);
    const auto paper = canvas.paperColour.withAlpha (1.0f), ink = canvas.colours.ink.withAlpha (1.0f);

    for (auto& n : t.notes)
    {
        if (n.start > lastTick)
            break; // ordenadas por inicio
        if (n.end() + kPPQ * 8 < firstTick && ! n.gliss)
            continue; // (acabó hace mucho: ni su cola de ligadura llega)
        auto r = noteBounds (n);
        if ((r.getBottom() < 0.0f || r.getY() > (float) notesH) && ! n.gliss)
            continue; // (la de un glissando, aunque no se vea: su línea puede verse)
        // A lo alto, encajada en los puntos de la pantalla: el borde de arriba y el de abajo salen nítidos
        r = r.withTop (std::round (r.getY())).withBottom (std::round (r.getBottom()));
        const float sounding = soundingRight (t, n);
        if (juce::jmax (r.getRight(), sounding) < (float) keysWidth() && ! n.gliss)
            continue;

        const auto c = noteColour (n, playhead, base);
        // Lo que suena, lleno; si suena menos de lo escrito (staccato, «duración que suena»), el resto más claro;
        // si suena más (ligada a la siguiente), la cola
        if (sounding < r.getRight() - 1.0f)
        {
            g.setColour (c.withMultipliedAlpha (0.35f));
            g.fillRoundedRectangle (r, 2.0f);
            g.setColour (c);
            g.fillRoundedRectangle (r.withRight (juce::jmax (r.getX() + 2.0f, sounding)), 2.0f);
        }
        else
        {
            g.setColour (c);
            g.fillRoundedRectangle (r, 2.0f);
            if (sounding > r.getRight() + 1.5f)
            {
                g.setColour (c.withMultipliedAlpha (0.45f));
                g.fillRect (juce::Rectangle<float> (r.getRight(), r.getCentreY() - 1.5f, sounding - r.getRight(), 3.0f));
            }
        }
        // El borde, siempre nítido (también en las más suaves). En una pista con color propio, lo elegido lleva el
        // contorno de la tinta de las notas: se distingue aunque el color de la pista se parezca al de lo elegido
        const bool chosenOnColour = t.hasColour() && project.selection.count (n.id) > 0;
        g.setColour (chosenOnColour ? ink : c.withAlpha (juce::jmin (1.0f, c.getFloatAlpha() + 0.4f)));
        g.drawRoundedRectangle (r.reduced (0.5f), 2.0f, 1.0f);

        if (names && r.getWidth() >= 26.0f)
        {
            // El nombre, con el papel o con la tinta del tema: lo que mejor se lea sobre la barra tal como se ve
            const auto shown = paper.interpolatedWith (c.withAlpha (1.0f), c.getFloatAlpha());
            g.setFont (font);
            g.setColour ((contrast (paper, shown) >= contrast (ink, shown) ? paper : ink).withAlpha (0.92f));
            g.drawText (keyName (n.pitch), r.reduced (3.0f, 0.0f), juce::Justification::centredLeft, false);
        }
        // Glissando hasta la nota siguiente: la línea que las une
        if (n.gliss)
            if (const auto* to = t.glissTarget (n))
            {
                const auto r2 = noteBounds (*to);
                g.setColour (c.withAlpha (0.9f));
                g.drawLine (r.getRight(), r.getCentreY(), r2.getX(), r2.getCentreY(), 1.6f);
            }
    }

    // El glissando que se está arrastrando, como en la partitura: a trazos, del color de lo elegido si se puede
    // soltar ahí y rojo si no (con el porqué al lado)
    if (drag == Drag::Gliss)
        if (const auto* src = t.findNote (glissFromId))
        {
            const auto d = glissDropAt (lastPos);
            const auto r = noteBounds (*src);
            const auto colour = d.ok ? canvas.colours.accent : canvas.colours.warn;
            juce::Point<float> to = lastPos;
            if (d.ok)
            {
                to = { canvas.xForTick (d.tick), yForPitch (d.pitch) + rowH * 0.5f };
                if (d.targetId == 0)
                {
                    // La nota nueva que se pondría
                    Note ghost;
                    ghost.start = d.tick;
                    ghost.pitch = d.pitch;
                    ghost.length = project.inputLength();
                    g.setColour (colour.withAlpha (0.45f));
                    g.fillRoundedRectangle (noteBounds (ghost), 2.0f);
                }
            }
            g.setColour (colour);
            juce::Path line;
            line.startNewSubPath (r.getRight(), r.getCentreY());
            line.lineTo (to);
            juce::PathStrokeType (1.6f).createDashedStroke (line, line, std::array<float, 2> { 5.0f, 3.0f }.data(), 2);
            g.fillPath (line);
            if (! d.ok && d.why.isNotEmpty())
            {
                g.setFont (juce::FontOptions (12.0f));
                g.drawText (txt ("Glissando: ") + d.why, juce::Rectangle<float> (lastPos.x + 12.0f, lastPos.y + 8.0f, 360.0f, 16.0f),
                            juce::Justification::centredLeft, false);
            }
        }
}

void PianoRoll::paintVelocityLane (juce::Graphics& g, int firstTick, int lastTick, double playhead)
{
    const auto& col = canvas.colours;
    const int keysW = keysWidth(), notesH = notesHeight(), laneH = laneHeight();
    const juce::Rectangle<float> lane ((float) keysW, (float) notesH, (float) (getWidth() - keysW), (float) laneH);
    juce::Graphics::ScopedSaveState state (g);
    g.reduceClipRegion (lane.toNearestInt());
    // Apartado de las notas con un velo de lo que contrasta con el papel (la tinta del tema)
    g.setColour ((isDark (canvas.paperColour) ? keyLight() : keyDark()).withAlpha (0.045f));
    g.fillRect (lane);
    g.setColour (col.line.withAlpha (0.12f));
    g.fillRect (juce::Rectangle<float> (lane.getX(), lane.getCentreY(), lane.getWidth(), 1.0f));

    if (const auto* t = track())
    {
        const auto barBase = barColour (*t);
        const float usable = (float) laneH - 8.0f, base = lane.getBottom() - 2.0f;
        // Las elegidas, encima (en un acorde las barras coinciden)
        for (const bool selectedPass : { false, true })
            for (auto& n : t->notes)
            {
                if (n.start > lastTick)
                    break;
                if (n.start < firstTick - kPPQ || (project.selection.count (n.id) > 0) != selectedPass)
                    continue;
                const float x = canvas.xForTick (n.start);
                const float w = juce::jlimit (3.0f, 6.0f, noteBounds (n).getWidth() - 1.0f);
                const float h = juce::jmax (2.0f, usable * (float) soundingVelocity (n) / 127.0f);
                g.setColour (noteColour (n, playhead, barBase).withAlpha (1.0f));
                g.fillRect (juce::Rectangle<float> (x, base - h, w, h));
            }
    }
    g.setColour (col.line.withAlpha (0.6f));
    g.fillRect (juce::Rectangle<float> (lane.getX(), lane.getY(), lane.getWidth(), 1.0f));
}

void PianoRoll::paintKeyboard (juce::Graphics& g, double playhead)
{
    const auto& col = canvas.colours;
    const int keysW = keysWidth(), notesH = notesHeight();
    const float rowH = rowHeight(), w = (float) keysW;
    const float blackW = std::round (w * 0.62f);
    // Con el papel y la tinta del tema: las blancas, el más claro; las negras, el más oscuro. Las rayas entre
    // teclas, del color del pentagrama; los rótulos, del color del texto
    const auto light = keyLight(), darkKey = keyDark();
    const auto label = style::readable (col.text, light);
    {
        juce::Graphics::ScopedSaveState state (g);
        g.reduceClipRegion (0, 0, keysW, notesH);
        g.setColour (light);
        g.fillRect (0, 0, keysW, notesH);

        // Las teclas que suenan ahora mismo (de esta pista)
        std::set<int> soundingKeys;
        if (const auto* t = track(); t != nullptr && playhead >= 0)
            for (auto& n : t->notes)
            {
                if (n.start > playhead)
                    break;
                if (playhead < n.start + n.soundingLength())
                    soundingKeys.insert (n.pitch);
            }

        const int top = pitchAtY (0.0f), bottom = pitchAtY ((float) notesH);
        const juce::Font font (juce::FontOptions (juce::jmin (10.0f, rowH - 0.5f)));
        for (int p = top; p >= bottom; --p)
        {
            const float y = yForPitch (p);
            const bool black = isBlackKey (p);
            const int pc = p % 12;
            if (black)
            {
                g.setColour (darkKey);
                g.fillRect (juce::Rectangle<float> (0.0f, y, blackW, rowH));
                // Las dos blancas de los lados se juntan en medio de la negra
                g.setColour (col.line.withAlpha (0.45f));
                g.fillRect (juce::Rectangle<float> (blackW, std::round (y + rowH * 0.5f) - 0.5f, w - blackW, 1.0f));
            }
            else if (pc == 0 || pc == 5)
            {
                // Dos blancas seguidas (Si / Do y Mi / Fa): la raya entera
                g.setColour (col.line.withAlpha (0.6f));
                g.fillRect (juce::Rectangle<float> (0.0f, std::round (y + rowH) - 0.5f, w, 1.0f));
            }
            const bool pressed = p == keyDown, sounding = soundingKeys.count (p) > 0, hovered = p == hoverPitch && drag == Drag::None;
            if (pressed || sounding || hovered)
            {
                // La tecla que se pulsa suena: del color de lo que suena, como la que toca la reproducción; la que
                // está bajo el ratón (o la de la fila bajo el ratón), del de «bajo el ratón»
                g.setColour (pressed ? col.sounding.withAlpha (0.65f) : sounding ? col.sounding.withAlpha (0.6f) : col.hover.withAlpha (0.30f));
                g.fillRect (juce::Rectangle<float> (0.0f, y, black ? blackW : w, rowH));
            }
            if (pc == 0 && rowH >= 8.0f)
            {
                g.setFont (font);
                g.setColour (label.withMultipliedAlpha (0.8f));
                g.drawText (keyName (p), juce::Rectangle<float> (0.0f, y, w - 4.0f, rowH), juce::Justification::centredRight, false);
            }
        }
    }
    // Debajo del teclado, la cabecera del carril de la fuerza
    const juce::Rectangle<int> header (0, notesH, keysW, laneHeight());
    const auto headerBack = light.interpolatedWith (darkKey, 0.07f);
    g.setColour (headerBack);
    g.fillRect (header);
    g.setColour (style::readable (col.text, headerBack).withMultipliedAlpha (0.8f));
    g.setFont (juce::FontOptions (11.5f));
    g.drawText (txt ("Fuerza"), header, juce::Justification::centred, false);
    g.setColour (col.line.withAlpha (0.6f));
    g.fillRect (juce::Rectangle<float> (0.0f, (float) notesH, w, 1.0f));
    g.setColour (col.line);
    g.fillRect (juce::Rectangle<float> (w - 1.0f, 0.0f, 1.0f, (float) getHeight()));
}

void PianoRoll::paintWheelHint (juce::Graphics& g)
{
    // Como en la partitura: con Alt, Ctrl o Mayús pulsadas sobre una nota, se resalta y sale lo que hace la rueda
    if (! mouseInside || liveMods == 0 || drag != Drag::None || hoverNote == 0 || canvas.readOnly)
        return;
    const auto* t = track();
    const auto* n = t != nullptr ? t->findNote (hoverNote) : nullptr;
    if (n == nullptr)
        return;
    const auto& keys = canvas.keys();
    const auto action = keys.wheelFor (WheelTarget::Note, liveMods);
    if (! action)
        return;

    const auto colour = (liveMods & wheelmods::Ctrl) ? juce::Colour (0xffe8770b) : juce::Colour (0xff1a73e8);
    const auto r = noteBounds (*n).expanded (2.0f);
    g.setColour (colour.withAlpha (0.16f));
    g.fillRoundedRectangle (r, 3.0f);
    g.setColour (colour.withAlpha (0.9f));
    g.drawRoundedRectangle (r, 3.0f, 1.6f);

    const auto& defs = Shortcuts::wheelDefs();
    auto hintOf = [&] (WheelAction a)
    {
        // Aquí no hay alteraciones escritas: la nota sube o baja un semitono
        return a == WheelAction::NoteAlter ? txt ("un semitono arriba / abajo") : txt (defs[(size_t) a].hint);
    };
    juce::String main = Shortcuts::modsText (liveMods) + ": " + hintOf (*action);
    if (*action == WheelAction::NoteVelocity)
        main = Shortcuts::modsText (liveMods) + ": " + txt ("fuerza: suena") + " " + juce::String (soundingVelocity (*n)) + " / 127"
             + "   (" + txt ("rueda: +5 / -5") + ")";
    juce::StringArray others;
    for (auto a : keys.wheelActionsOn (WheelTarget::Note))
        if (a != *action)
            others.add (Shortcuts::modsText (keys.wheelMods (a)) + ": " + hintOf (a));

    const juce::Font f1 (juce::FontOptions (13.0f, juce::Font::bold)), f2 (juce::FontOptions (12.0f));
    float w = juce::GlyphArrangement::getStringWidth (f1, main);
    for (auto& o : others)
        w = juce::jmax (w, juce::GlyphArrangement::getStringWidth (f2, o));
    w += 16.0f;
    const float h = 20.0f + 16.0f * (float) others.size() + 4.0f;
    juce::Rectangle<float> box (hoverPos.x + 16.0f, hoverPos.y + 18.0f, w, h);
    if (box.getRight() > (float) getWidth() - 4.0f) box.setX (hoverPos.x - w - 10.0f);
    if (box.getBottom() > (float) getHeight() - 4.0f) box.setY (hoverPos.y - h - 10.0f);
    g.setColour (juce::Colour (0xfffffff4));
    g.fillRoundedRectangle (box, 4.0f);
    g.setColour (colour);
    g.drawRoundedRectangle (box, 4.0f, 1.4f);
    g.setFont (f1);
    g.drawText (main, box.withHeight (22.0f).reduced (8.0f, 0.0f), juce::Justification::centredLeft, false);
    g.setFont (f2);
    g.setColour (juce::Colour (0xff555555));
    for (int i = 0; i < others.size(); ++i)
        g.drawText (others[i], juce::Rectangle<float> (box.getX() + 8.0f, box.getY() + 20.0f + 16.0f * (float) i, w - 12.0f, 16.0f),
                    juce::Justification::centredLeft, false);
}

//==============================================================================
void PianoRoll::showMenu (const Note* hit, juce::Point<float> at, juce::Point<int> screen)
{
    // El mismo menú que en la partitura
    juce::PopupMenu menu;
    if (hit != nullptr)
    {
        if (project.selection.count (hit->id) == 0)
            project.selection = { hit->id };
        menu.addItem (1, "Borrar");
        menu.addItem (2, "Subir un semitono");
        menu.addItem (3, "Bajar un semitono");
        menu.addItem (4, txt ("Cambiar enarmonía (Do# / Reb)"));
        menu.addItem (5, "Aplicar la figura actual");
    }
    else
    {
        menu.addItem (10, txt ("Poner el cursor aquí"));
        menu.addItem (11, txt ("Pegar aquí"));
    }
    menu.addSeparator();
    menu.addItem (20, txt ("Ajustes de la pista..."));
    const int ti = project.currentTrack;
    if (canvas.addTrackMenuItems) canvas.addTrackMenuItems (menu, ti);
    const double raw = juce::jmax (0.0, canvas.tickForX (at.x));
    const int tick = canvas.magnet (raw, canvas.snapTick (raw));
    juce::Component::SafePointer<PianoRoll> safe (this);
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetScreenArea ({ screen.x, screen.y, 1, 1 }),
                        [safe, tick, ti] (int r)
                        {
                            if (safe == nullptr) return;
                            auto& song = safe->project;
                            auto& score = safe->canvas;
                            switch (r)
                            {
                                case 1: song.deleteSelection(); break;
                                case 2: song.transposeSelection (1); break;
                                case 3: song.transposeSelection (-1); break;
                                case 4: song.flipEnharmonicSelection(); break;
                                case 5: song.applyInputLengthToSelection(); break;
                                case 10: song.setCursor (tick); break;
                                case 11: song.setCursor (tick); if (score.onPaste) score.onPaste(); else song.paste(); break;
                                case 20: if (score.onTrackSettings) score.onTrackSettings (ti); break;
                                default: if (r >= 1000 && score.onTrackMenuItem) score.onTrackMenuItem (r, ti); break;
                            }
                            safe->repaint();
                        });
    repaint();
}

void PianoRoll::startMove (const Note& grabbed, juce::Point<float> at)
{
    // Mover lleva las cuentas en la partitura (las mismas variables): así las muescas de la figura agarrada, lo
    // más fino con las teclas pulsadas después del clic, la copia con Alt y la línea de dónde va a quedar son las suyas
    auto& c = canvas;
    c.drag = ScoreCanvas::Drag::Move;
    c.dragCopyActive = false;
    c.dragCopyIds.clear();
    c.dragOriginals.clear();
    project.forEachSelected ([&] (Track&, Note& n) { c.dragOriginals.emplace_back (n.id, n); });
    c.dragOrigTrack.clear();
    for (int k = 0; k < (int) project.song.tracks.size(); ++k)
        for (auto& n : project.song.tracks[(size_t) k].notes)
            if (project.selection.count (n.id) > 0)
                c.dragOrigTrack[n.id] = k;
    c.collectSelectedMarks();
    c.dragDrumSteps.clear();
    c.dragStaffs.clear();
    c.dragDrums = false;
    c.dragAnchorNote = grabbed;
    c.dragAnchorTrack = project.currentTrack;
    c.dragAnchorOffset = 0;
    c.dragAnchorStart = grabbed.start;
    // Su figura (lo que no se distingue con este zoom no sirve de muesca)
    c.dragFigure = ScoreCanvas::figureOf (grabbed.length);
    if (c.dragFigure * c.pxPerTick < 4.0)
        c.dragFigure = juce::jmax (c.dragFigure, c.fineStep (grabbed.start));
    c.anchorTick = (int) c.tickForX (at.x);
    c.dragCheckpointed = false;
    c.lastDragTicks = c.lastDragSteps = c.lastDragShift = 0;
    anchorPitch = pitchAtY (at.y);
    lastSemis = 0;
    drag = Drag::Move;
    project.lastPitch = grabbed.pitch;
    if (c.onPreview) c.onPreview (grabbed.pitch);
}

void PianoRoll::pressAt (juce::Point<float> p, juce::ModifierKeys mods, bool touch, juce::Point<int> screen)
{
    downTouch = touch;
    const auto zone = zoneAt (p);
    if (canvas.readOnly)
    {
        // Escuchando la obra de otro: un clic lleva ahí la reproducción; nada se cambia
        if (canvas.listenOnly && mods.isLeftButtonDown() && canvas.onListenClick && (zone == Zone::Notes || zone == Zone::Lane))
            canvas.onListenClick ((int) std::lround (juce::jmax (0.0, canvas.tickForX (p.x))));
        return;
    }
    canvas.downMods = mods; // las teclas de antes del clic eligen qué hace el arrastre; las de después, su resolución
    grabKeyboardFocus();
    downPos = lastPos = p;
    lastMods = mods;
    drag = Drag::None;
    pendingDeselectId = 0;

    auto* t = project.track();
    if (t == nullptr)
        return;
    const int ti = project.currentTrack;

    if (zone == Zone::Keys)
    {
        // El teclado suena
        drag = Drag::Keys;
        keyDown = pitchAtY (p.y);
        if (canvas.onPreview) canvas.onPreview (keyDown);
        repaint();
        return;
    }
    if (zone == Zone::LaneHeader)
        return;
    if (zone == Zone::Lane)
    {
        if (mods.isPopupMenu())
            return;
        drag = Drag::Velocity;
        velocityCheckpointed = false;
        velocityTouched.clear();
        velocityTo (p, p);
        return;
    }

    if ((project.tool == Tool::Scissors || project.tool == Tool::Copy) && ! mods.isPopupMenu())
    {
        drag = Drag::Scissors;
        scissorsCopy = project.tool == Tool::Copy;
        anchorMeasure = measureAtX (p.x);
        project.selectMeasures (anchorMeasure, anchorMeasure, false, { t->id });
        repaint();
        return;
    }
    if (project.tool == Tool::Glue && ! mods.isPopupMenu())
    {
        project.pasteMeasuresAt (measureAtX (p.x), ti);
        repaint();
        return;
    }

    const Note* hit = noteAt (p);
    if (mods.isPopupMenu())
    {
        showMenu (hit, p, screen);
        return;
    }
    if (project.tool == Tool::Eraser)
    {
        if (hit != nullptr)
        {
            project.selection = { hit->id };
            project.deleteSelection();
            hoverNote = 0;
        }
        repaint();
        return;
    }

    if (hit != nullptr)
    {
        const uint32_t id = hit->id;
        // Con el lápiz y una alteración de la paleta activa, el clic altera la nota (como en la partitura)
        if (project.tool == Tool::Note && project.pendingAccidental != 0)
        {
            const int acc = project.pendingAccidental;
            project.selection = { id };
            project.applyAccidentalToSelection (acc);
            project.pendingAccidental = 0;
            int pitch = -1;
            project.forEachSelected ([&] (Track&, Note& n) { pitch = n.pitch; });
            if (pitch >= 0 && canvas.onPreview) canvas.onPreview (pitch);
            repaint();
            return;
        }

        if (mods.isAltDown() && ! mods.isShiftDown() && ! mods.isCommandDown())
        {
            // Alt+arrastrar: glissando desde esta nota hasta donde se suelte (como en la partitura)
            drag = Drag::Gliss;
            glissFromId = id;
            project.selection = { id };
            project.notifyChanged (false);
            repaint();
            return;
        }

        if (mods.isShiftDown() && ! mods.isCommandDown() && project.selection.count (id) > 0)
        {
            // Mayús+clic en una elegida: se quita de la selección al soltar, si no se arrastra
            pendingDeselectId = id;
        }
        else if (mods.isShiftDown() || mods.isCommandDown())
        {
            if (project.selection.count (id) > 0)
            {
                project.selection.erase (id);
                project.notifyChanged (false);
                repaint();
                return;
            }
            project.selection.insert (id);
        }
        else if (project.selection.count (id) == 0)
        {
            project.selection = { id };
            project.measures = {};
        }

        const auto* n = t->findNote (id);
        if (n == nullptr)
            return;
        if (onRightEdge (*n, p) && pendingDeselectId == 0)
        {
            // Del final de la barra: alargar o acortar (todas las elegidas a la vez)
            drag = Drag::Resize;
            resizeOriginals.clear();
            project.forEachSelected ([&] (Track&, Note& x) { resizeOriginals.emplace_back (x.id, x.length); });
            resizeEnd = n->end();
            resizeDownTick = (int) canvas.tickForX (p.x);
            resizeCheckpointed = false;
            project.lastPitch = n->pitch;
            if (canvas.onPreview) canvas.onPreview (n->pitch);
        }
        else
            startMove (*n, p);
        project.notifyChanged (false);
        repaint();
        return;
    }

    drag = Drag::Pending;
    if (! mods.isShiftDown())
        project.clearSelection();
    repaint();
}

void PianoRoll::moveTo (juce::Point<float> p, juce::ModifierKeys mods)
{
    auto& c = canvas;
    if (c.dragOriginals.empty())
        return;
    // Por las muescas de la figura de la nota agarrada; con Mayús / Ctrl / Alt pulsadas después del clic, más fino
    // (o, Alt sola, una copia)
    c.updateDragGrid (mods);
    const auto delta = p - downPos;
    // Mayús arrastrando hacia arriba o abajo: solo cambia la altura, sin moverlas en el tiempo
    const bool pitchOnly = mods.isShiftDown() && ! mods.isCommandDown()
                           && std::abs (delta.y) > std::abs (delta.x) && std::abs (delta.y) > 4.0f;
    if (p.getDistanceFrom (downPos) > 3.0f)
        pendingDeselectId = 0;

    // Por teclas: tantas filas como se haya movido el ratón (sin que ninguna se salga del teclado)
    int semis = pitchAtY (p.y) - anchorPitch;
    {
        int lo = 127, hi = 0;
        for (auto& [id, original] : c.dragOriginals) { lo = std::min (lo, original.pitch); hi = std::max (hi, original.pitch); }
        semis = juce::jlimit (-lo, 127 - hi, semis);
    }
    const double rawStart = c.dragAnchorStart + c.tickForX (p.x) - c.anchorTick;
    const int dTicks = pitchOnly ? 0 : c.slotNear (rawStart, c.activeDragGrid, c.dragAnchorStart) - c.dragAnchorStart; // (donde estaba, siempre vale)

    {
        const auto info = pitchOnly ? txt ("Transponer: ") + (semis > 0 ? "+" : "") + juce::String (semis)
                                          + (std::abs (semis) == 1 ? txt (" semitono") : txt (" semitonos"))
                                    : juce::String();
        if (info != c.dragInfo)
        {
            c.dragInfo = info;
            if (c.onDragGridChanged) c.onDragGridChanged();
        }
    }

    if (dTicks == c.lastDragTicks && semis == lastSemis)
        return;
    if (! c.dragCheckpointed)
    {
        project.checkpoint();
        c.dragCheckpointed = true;
    }
    const bool pitchChanged = semis != lastSemis;
    c.lastDragTicks = dTicks;
    lastSemis = semis;

    for (auto& [id, original] : c.dragOriginals)
    {
        const auto copied = c.dragCopyIds.find (id);
        const uint32_t movingId = copied != c.dragCopyIds.end() ? copied->second : id;
        if (auto* n = c.findAnyNote (movingId))
        {
            n->start = juce::jmax (0, original.start + dTicks);
            n->pitch = juce::jlimit (0, 127, original.pitch + semis);
            // Las teclas negras: con # subiendo y con b bajando; donde estaba, como estaba escrita
            n->spelling = semis == 0 ? original.spelling : isBlackKey (n->pitch) ? (semis > 0 ? 1 : -1) : 0;
        }
    }
    // Las marcas elegidas (dinámicas, pedal...) se mueven en el tiempo con las notas
    c.shiftSelectedMarks (dTicks);
    for (auto& tr : project.song.tracks)
        tr.sortNotes();
    if (pitchChanged && c.onPreview)
        c.onPreview (juce::jlimit (0, 127, c.dragAnchorNote.pitch + semis));
    project.notifyChanged();
    c.updateGuide();
    repaint();
}

void PianoRoll::resizeTo (juce::Point<float> p, juce::ModifierKeys mods)
{
    if (resizeOriginals.empty())
        return;
    auto& c = canvas;
    // Por las muescas de la figura de la paleta (las que enseña la regla); con las teclas pulsadas después del
    // clic, más fino: Mayús, la mitad; Ctrl+Mayús, la cuarta parte; Mayús+Alt, de tresillo
    int grid = juce::jmax (1, project.inputLength());
    {
        const bool shift = mods.isShiftDown() && ! c.downMods.isShiftDown();
        const bool ctrl = mods.isCommandDown() && ! c.downMods.isCommandDown();
        const bool alt = mods.isAltDown() && ! c.downMods.isAltDown();
        if (shift && alt)  grid = grid * 2 / 3 / (ctrl ? 2 : 1);
        else if (shift)    grid /= ctrl ? 4 : 2;
        grid = juce::jmax (1, grid);
    }
    const double rawEnd = resizeEnd + c.tickForX (p.x) - resizeDownTick;
    const int newEnd = c.magnet (rawEnd, c.snapToGrid ((int) std::lround (rawEnd), grid));
    const int delta = newEnd - resizeEnd;

    bool changed = false;
    for (auto& [id, length] : resizeOriginals)
        if (auto* n = c.findAnyNote (id))
        {
            // Ninguna más corta que una muesca (salvo que ya lo fuera)
            const int wanted = juce::jmax (juce::jmin (length, grid), length + delta);
            if (wanted != n->length)
            {
                if (! resizeCheckpointed)
                {
                    project.checkpoint();
                    resizeCheckpointed = true;
                    n = c.findAnyNote (id);
                    if (n == nullptr) continue;
                }
                n->length = wanted;
                n->unsure = false;
                changed = true;
            }
        }
    // Dónde queda el final: la línea fina, aquí y en la regla
    const int guide = juce::jmax (0, resizeEnd + delta);
    if (guide != c.lastGuideTick)
    {
        c.lastGuideTick = guide;
        if (c.onDragGridChanged) c.onDragGridChanged();
    }
    if (changed)
        project.notifyChanged();
    repaint();
}

void PianoRoll::velocityTo (juce::Point<float> from, juce::Point<float> to)
{
    auto* t = project.track();
    if (t == nullptr)
        return;
    const float laneTop = (float) notesHeight() + 4.0f, usable = (float) laneHeight() - 8.0f;
    auto valueAt = [&] (float y) { return juce::jlimit (1, 127, juce::roundToInt (127.0f * (1.0f - (y - laneTop) / juce::jmax (1.0f, usable)))); };
    // (cada barra va de su principio a unos puntos más allá: vale pulsar en cualquier parte de ella)
    const float x0 = juce::jmin (from.x, to.x) - 7.0f, x1 = juce::jmax (from.x, to.x) + 2.0f;
    // Con notas elegidas, solo ellas; sin ninguna, todas las que el ratón va pisando
    bool anySelected = false;
    for (auto& n : t->notes)
        if (project.selection.count (n.id) > 0) { anySelected = true; break; }

    canvas.playContexts.clear();
    const Note* heard = nullptr;
    bool changed = false;
    for (auto& n : t->notes)
    {
        const float x = canvas.xForTick (n.start);
        if (x < x0 || x > x1 || (anySelected && project.selection.count (n.id) == 0))
            continue;
        // Entre un punto y otro del arrastre, la fuerza va en línea recta (dibujar una rampa)
        const float f = std::abs (to.x - from.x) < 0.5f ? 1.0f : juce::jlimit (0.0f, 1.0f, (x - from.x) / (to.x - from.x));
        const int value = valueAt (from.y + (to.y - from.y) * f);
        if (soundingVelocity (n) == value)
            continue;
        if (! velocityCheckpointed)
        {
            project.checkpoint();
            velocityCheckpointed = true;
            t = project.track();
            if (t == nullptr) return;
        }
        if (auto* m = t->findNote (n.id))
        {
            // La fuerza que suena (bajo una dinámica, la nota guarda el matiz que haga falta): como con la rueda
            dynamicsFromPlaying::setSounding (project.song, *t, *m, value);
            changed = true;
            if (velocityTouched.insert (m->id).second && heard == nullptr)
                heard = m;
        }
    }
    if (changed)
    {
        canvas.playContexts.clear();
        if (heard != nullptr && canvas.onPreviewVelocity)
            canvas.onPreviewVelocity (heard->pitch, soundingVelocity (*heard)); // se oye cómo queda
        if (canvas.onNotice)
            canvas.onNotice (txt ("Fuerza (velocidad): suena ") + juce::String (valueAt (to.y)));
        project.notifyChanged();
    }
    repaint();
}

void PianoRoll::dragTo (juce::Point<float> p, juce::ModifierKeys mods)
{
    lastPos = p;
    lastMods = mods;
    switch (drag)
    {
        case Drag::Keys:
        {
            const int pitch = pitchAtY (juce::jlimit (0.0f, (float) notesHeight() - 1.0f, p.y));
            if (pitch != keyDown)
            {
                keyDown = pitch;
                if (canvas.onPreview) canvas.onPreview (pitch);
                repaint();
            }
            return;
        }
        case Drag::Velocity:
            velocityTo (downPos, p);
            downPos = p; // el tramo siguiente empieza aquí
            return;
        case Drag::Scissors:
            if (const auto* t = track())
            {
                const int m = measureAtX (p.x);
                project.selectMeasures (std::min (anchorMeasure, m), std::max (anchorMeasure, m), false, { t->id });
                repaint();
            }
            return;
        case Drag::Pending:
        case Drag::Lasso:
            if (drag == Drag::Pending)
            {
                if (p.getDistanceFrom (downPos) <= 5.0f)
                    return;
                // Con el dedo, arrastrar en un hueco desplaza (con Mayús de la barra: el recuadro, como con el
                // ratón). Un toque sin arrastrar sigue siendo un clic: pone la nota o lleva el cursor.
                if (downTouch && ! mods.isShiftDown())
                {
                    drag = Drag::Pan;
                    dragTo (p, mods);
                    return;
                }
                drag = Drag::Lasso;
                lassoTick = canvas.tickForX (juce::jmax (downPos.x, (float) keysWidth()));
                lassoY = downPos.y + juce::jmax (0.0f, scrollY);
            }
            lasso = juce::Rectangle<float> ({ canvas.xForTick (lassoTick), lassoY - juce::jmax (0.0f, scrollY) }, p);
            repaint();
            return;
        case Drag::Pan:
        {
            const auto delta = p - downPos;
            downPos = p;
            if (! juce::exactlyEqual (delta.x, 0.0f))
            {
                canvas.scrollTick = juce::jmax (0.0, canvas.scrollTick - delta.x / canvas.pxPerTick);
                if (canvas.onViewChanged) canvas.onViewChanged();
            }
            setScrollY (scrollY - delta.y);
            repaint();
            return;
        }
        case Drag::Gliss:
        {
            // Dónde llegaría: la línea fina, aquí y en la regla
            const auto d = glissDropAt (p);
            const int guide = d.ok ? d.tick : -1;
            if (guide != canvas.lastGuideTick)
            {
                canvas.lastGuideTick = guide;
                if (canvas.onDragGridChanged) canvas.onDragGridChanged();
            }
            repaint();
            return;
        }
        case Drag::Move:   moveTo (p, mods); return;
        case Drag::Resize: resizeTo (p, mods); return;
        case Drag::None:   return;
    }
}

PianoRoll::GlissDrop PianoRoll::glissDropAt (juce::Point<float> p) const
{
    GlissDrop d;
    const auto* t = track();
    const auto* src = t != nullptr ? t->findNote (glissFromId) : nullptr;
    if (src == nullptr)
        return d;
    int nextOnset = -1;
    for (auto& o : t->notes)
        if (o.start > src->start && (nextOnset < 0 || o.start < nextOnset))
            nextOnset = o.start;
    if (const auto* hit = noteAt (p); hit != nullptr && hit->id != glissFromId)
    {
        d.tick = hit->start;
        d.pitch = hit->pitch;
        d.targetId = hit->id;
    }
    else
    {
        const double raw = juce::jmax (0.0, canvas.tickForX (p.x));
        d.tick = canvas.magnet (raw, canvas.snapTick (raw));
        d.pitch = pitchAtY (p.y);
    }
    if (d.tick <= src->start)
        d.why = txt ("hacia una nota posterior");
    else if (nextOnset >= 0 && d.tick > nextOnset)
        d.why = txt ("solo hasta la nota siguiente (hay notas en medio)");
    else if (d.pitch == src->pitch)
        d.why = txt ("a otra altura");
    else
        d.ok = true;
    return d;
}

void PianoRoll::endDrag()
{
    auto& c = canvas;
    c.dragCopyActive = false;
    c.dragCopyIds.clear();
    if (c.activeDragGrid != 0 || c.activeDragCopy || c.dragInfo.isNotEmpty())
    {
        c.dragInfo = {};
        c.activeDragGrid = 0;
        c.activeDragCopy = false;
        if (c.onDragGridChanged) c.onDragGridChanged();
    }
    c.drag = ScoreCanvas::Drag::None;
    c.dragOriginals.clear();
    c.dragMarkOrigs.clear();
    drag = Drag::None;
    keyDown = -1;
    glissFromId = 0;
    resizeOriginals.clear();
    velocityTouched.clear();
    c.updateGuide();
    setMouseCursor (getMouseCursor());
    repaint();
}

void PianoRoll::releaseAt (juce::Point<float> p, juce::ModifierKeys mods)
{
    if (canvas.readOnly)
        return;
    if (drag == Drag::Pan)
    {
        endDrag(); // (solo se ha desplazado la vista)
        return;
    }
    lastPos = p;
    if (pendingDeselectId != 0 && (drag == Drag::Move || drag == Drag::Resize))
    {
        // Mayús+clic sin arrastrar en una nota elegida: quitarla de la selección
        project.selection.erase (pendingDeselectId);
        pendingDeselectId = 0;
        project.notifyChanged (false);
        endDrag();
        return;
    }
    if (drag == Drag::Gliss)
    {
        const auto d = glissDropAt (p);
        if (auto* t = project.track(); t != nullptr && d.ok && p.getDistanceFrom (downPos) > 4.0f)
        {
            const int ti = project.currentTrack;
            project.checkpoint();
            uint32_t target = d.targetId;
            if (target == 0)
            {
                // Hasta una nota nueva, con la fuerza de la de salida
                int vel = 100, velOff = 64;
                if (const auto* src = t->findNote (glissFromId)) { vel = src->velocity; velOff = src->velocityOff; }
                target = project.insertNote (ti, d.tick, d.pitch, project.inputLength(), 0, false);
                if (auto* n = project.song.tracks[(size_t) ti].findNote (target))
                {
                    n->velocity = vel;
                    n->velocityOff = velOff;
                }
            }
            if (auto* src = project.song.tracks[(size_t) ti].findNote (glissFromId))
                src->gliss = true;
            project.selection = { glissFromId, target };
            project.notifyChanged();
            if (canvas.onPreview) canvas.onPreview (d.pitch);
        }
        glissFromId = 0;
        canvas.lastGuideTick = -1;
    }
    else if (drag == Drag::Scissors)
    {
        // Las tijeras cortan lo elegido al soltar (como en Midisoft); se pega con el pegamento.
        // La herramienta de copiar hace lo mismo pero sin quitar nada.
        if (scissorsCopy) project.copyMeasures();
        else              project.cutMeasures();
    }
    else if (drag == Drag::Pending)
    {
        if (auto* t = project.track(); t != nullptr && zoneAt (downPos) == Zone::Notes)
        {
            const int ti = project.currentTrack;
            const double raw = juce::jmax (0.0, canvas.tickForX (downPos.x));
            if (project.tool == Tool::Note)
            {
                // Nota nueva con la figura elegida, en la casilla donde se ha pulsado y en esa tecla
                const int tick = slotAt (raw, project.inputLength());
                const int pitch = pitchAtY (downPos.y);
                int spelling = 0;
                if (const int acc = t->percussion != 0 ? 0 : project.pendingAccidental; acc != 0)
                {
                    spelling = acc == 2 ? 0 : acc; // (aquí la tecla ya dice la altura: la alteración, cómo se escribe)
                    project.pendingAccidental = 0;
                }
                project.checkpoint();
                const int len = project.inputLength();
                const auto id = project.insertNote (ti, tick, pitch, len, spelling, false);
                if (auto* n = project.song.tracks[(size_t) ti].findNote (id))
                {
                    n->velocity = project.stepEntry.velocityOn;
                    n->velocityOff = project.stepEntry.velocityOff;
                    n->fill = project.stepEntry.fill;
                }
                project.selection = { id };
                project.inputSelection = project.selection;
                project.cursorTick = tick + len;
                project.lastChordTick = tick;
                project.lastChordLength = len;
                project.lastPitch = pitch;
                project.notifyChanged();
                if (canvas.onPreview) canvas.onPreview (pitch);
            }
            else
                project.setCursor (canvas.magnet (raw, canvas.snapTick (raw)));
        }
    }
    else if (drag == Drag::Lasso)
    {
        if (! mods.isShiftDown())
            project.clearSelection();
        if (const auto* t = track())
            for (auto& n : t->notes)
                if (lasso.intersects (noteBounds (n)))
                    project.selection.insert (n.id);
        project.notifyChanged (false);
    }
    endDrag();
}

void PianoRoll::hoverAt (juce::Point<float> p, juce::ModifierKeys mods)
{
    if (canvas.readOnly)
        return;
    hoverPos = p;
    mouseInside = true;
    const int newMods = Shortcuts::modsOf (mods);
    const auto zone = zoneAt (p);
    const auto* n = noteAt (p);
    const uint32_t id = n != nullptr ? n->id : 0;
    const int pitch = zone == Zone::Notes || zone == Zone::Keys ? pitchAtY (p.y) : -1;

    // La línea de dónde va a quedar la nota nueva (aquí y en la regla): lo lleva la partitura, como siempre
    auto& c = canvas;
    const bool placing = project.tool == Tool::Note && zone == Zone::Notes && project.track() != nullptr;
    c.mouseInside = placing;
    c.hoverTrack = placing ? project.currentTrack : -1;
    if (placing)
        c.hoverTick = slotAt (c.tickForX (p.x), project.inputLength());
    c.updateGuide();

    if (id != hoverNote || pitch != hoverPitch || newMods != liveMods || placing || liveMods != 0)
    {
        hoverNote = id;
        hoverPitch = pitch;
        liveMods = newMods;
        repaint();
    }
    setMouseCursor (getMouseCursor());
}

bool PianoRoll::wheelAt (juce::Point<float> p, juce::ModifierKeys modifiers, float deltaX, float deltaY, bool touch)
{
    if (canvas.readOnly && ! canvas.listenOnly)
        return false;
    const float d = ! juce::exactlyEqual (deltaY, 0.0f) ? deltaY : deltaX;
    const int mods = Shortcuts::modsOf (modifiers);
    const bool listening = canvas.readOnly;
    auto& c = canvas;
    const auto& keys = c.keys();

    if (! juce::exactlyEqual (d, 0.0f) && ! touch)
    {
        const int dir = d > 0 ? 1 : -1;
        // Sobre una nota, con su combinación: lo mismo que en la partitura (más larga o más corta, la fuerza, cuánto
        // suena, la articulación...). La de la alteración, aquí, la sube o la baja un semitono
        if (const auto* n = listening ? nullptr : noteAt (p))
            if (const auto a = keys.wheelFor (WheelTarget::Note, mods))
            {
                const bool several = project.selection.count (n->id) > 0 && project.selection.size() > 1;
                if (*a != WheelAction::NoteStretch || several)
                {
                    if (*a == WheelAction::NoteAlter)
                    {
                        const int pitch = n->pitch + dir;
                        if (pitch >= 0 && pitch <= 127)
                        {
                            const uint32_t id = n->id;
                            project.checkpoint();
                            if (auto* t = project.track())
                                if (auto* m = t->findNote (id))
                                {
                                    m->pitch = pitch;
                                    m->spelling = isBlackKey (pitch) ? dir : 0;
                                    t->sortNotes();
                                }
                            project.notifyChanged();
                            if (c.onPreview) c.onPreview (pitch);
                        }
                    }
                    else
                    {
                        ScoreCanvas::WheelHit hit;
                        hit.target = WheelTarget::Note;
                        hit.note = { project.currentTrack, n->id };
                        c.playContexts.clear();
                        c.doWheel (*a, hit, dir, p.x, d);
                    }
                    repaint();
                    return true;
                }
            }
        // En cualquier sitio (el tamaño, el zoom a lo ancho, moverse de lado), con su combinación
        if (mods != 0)
            if (const auto a = keys.wheelFor (WheelTarget::Anywhere, mods))
            {
                c.doWheel (*a, {}, dir, p.x, d);
                repaint();
                return true;
            }
        // Alt+rueda en un hueco: avanzar o retroceder
        if (mods == wheelmods::Alt)
        {
            c.wheelTime (d);
            return true;
        }
    }

    // Sin teclas: arriba y abajo por el teclado (aquí siempre hay más teclas de las que caben); la rueda de lado
    // (o los dedos), por el tiempo
    if (juce::exactlyEqual (deltaX, 0.0f) && (mods == 0 || touch))
    {
        setScrollY (scrollY - deltaY * rowHeight() * 12.0f);
        return true;
    }
    if (mods == 0 || touch || ! juce::exactlyEqual (deltaX, 0.0f))
    {
        const float delta = ! juce::exactlyEqual (deltaX, 0.0f) ? deltaX : deltaY;
        c.scrollTick = juce::jmax (0.0, c.scrollTick - delta * c.visibleTicks() * 0.3);
        if (c.onViewChanged) c.onViewChanged();
        repaint();
        return true;
    }
    return false;
}

//==============================================================================
void PianoRoll::mouseDown (const juce::MouseEvent& e)
{
    swallowClick = mouseShortcut && mouseShortcut (e, nullptr); // el atajo de algo: ya está hecho
    if (swallowClick)
        return;
    pressAt (e.position, e.mods, e.source.isTouch(), e.getScreenPosition());
}

void PianoRoll::mouseDrag (const juce::MouseEvent& e)
{
    if (swallowClick || canvas.readOnly)
        return;
    dragTo (e.position, e.mods);
}

void PianoRoll::mouseUp (const juce::MouseEvent& e)
{
    if (swallowClick) { swallowClick = false; return; }
    releaseAt (e.position, e.mods);
}

void PianoRoll::mouseMove (const juce::MouseEvent& e)
{
    hoverAt (e.position, e.mods);
}

void PianoRoll::mouseExit (const juce::MouseEvent&)
{
    mouseInside = false;
    hoverNote = 0;
    hoverPitch = -1;
    canvas.mouseInside = false;
    canvas.hoverTrack = -1;
    canvas.updateGuide();
    repaint();
}

void PianoRoll::mouseDoubleClick (const juce::MouseEvent& e)
{
    if (swallowClick || canvas.readOnly)
        return;
    // Doble clic en una nota: sus propiedades (como en la partitura)
    if (const auto* n = noteAt (e.position); n != nullptr && canvas.onNoteProperties)
        canvas.onNoteProperties (project.currentTrack, n->id);
}

void PianoRoll::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel)
{
    if (mouseShortcut && mouseShortcut (e, &wheel))
        return;
    if (! wheelAt (e.position, e.mods, wheel.deltaX, wheel.deltaY, e.source.isTouch()))
        juce::Component::mouseWheelMove (e, wheel);
}

void PianoRoll::mouseMagnify (const juce::MouseEvent& e, float scaleFactor)
{
    if (scaleFactor > 0.0f && ! juce::exactlyEqual (scaleFactor, 1.0f))
        canvas.zoom (scaleFactor, e.position.x);
}

bool PianoRoll::keyPressed (const juce::KeyPress& k)
{
    // El teclado, el de la partitura (escribir notas, flechas, figuras, borrar...)
    if (k.getKeyCode() == juce::KeyPress::escapeKey && (drag == Drag::Move || drag == Drag::Resize))
    {
        // Esc a medio arrastrar: como estaba
        const bool changed = drag == Drag::Move ? canvas.dragCheckpointed : resizeCheckpointed;
        endDrag();
        if (changed)
            project.cancelEdit();
        return true;
    }
    if (k.getKeyCode() == juce::KeyPress::escapeKey && (drag == Drag::Gliss || drag == Drag::Lasso))
    {
        endDrag(); // (aún no se había cambiado nada)
        return true;
    }
    return canvas.keyPressed (k);
}

void PianoRoll::modifierKeysChanged (const juce::ModifierKeys& m)
{
    if (canvas.readOnly)
        return;
    if (drag == Drag::Move)
        moveTo (lastPos, m);       // (más fino, o una copia: se nota al momento, sin mover el ratón)
    else if (drag == Drag::Resize)
        resizeTo (lastPos, m);
    const int mods = Shortcuts::modsOf (m);
    if (mods != liveMods)
    {
        liveMods = mods;
        if (mouseInside)
            repaint();
    }
    setMouseCursor (getMouseCursor());
}

juce::MouseCursor PianoRoll::getMouseCursor()
{
    if (drag == Drag::Move && canvas.activeDragCopy)
        return juce::MouseCursor::CopyingCursor;
    if (drag == Drag::Resize)
        return juce::MouseCursor::LeftRightResizeCursor;
    switch (project.tool)
    {
        case Tool::Scissors:
        case Tool::Copy:     return juce::MouseCursor::IBeamCursor;
        case Tool::Glue:     return juce::MouseCursor::PointingHandCursor;
        case Tool::Eraser:   return juce::MouseCursor::CrosshairCursor;
        case Tool::Select:
        case Tool::Note:
        case Tool::Hairpin:
        default:             break;
    }
    // En el final de una barra: de ahí se tira
    if (drag == Drag::None && mouseInside && hoverNote != 0)
        if (const auto* t = track())
            if (const auto* n = t->findNote (hoverNote); n != nullptr && onRightEdge (*n, hoverPos))
                return juce::MouseCursor::LeftRightResizeCursor;
    return juce::MouseCursor::NormalCursor;
}

//==============================================================================
void PianoRoll::changeListenerCallback (juce::ChangeBroadcaster*)
{
    if (! isShowing())
        return;
    showSelectionIfMoved();
    repaint();
}

void PianoRoll::showSelectionIfMoved()
{
    // Solo cuando lo elegido cambia (qué notas o en qué teclas están), y no a medio arrastrar: lo escrito con el
    // teclado o subido con las flechas no se queda fuera de la vista; moverse con la rueda no la devuelve
    const auto* t = track();
    if (t == nullptr || project.selection.empty())
    {
        selectionSeen = 0;
        return;
    }
    juce::int64 signature = 0;
    int lo = 128, hi = -1;
    for (auto& n : t->notes)
        if (project.selection.count (n.id) > 0)
        {
            signature = signature * 31 + (juce::int64) n.id * 131 + n.pitch;
            lo = std::min (lo, n.pitch);
            hi = std::max (hi, n.pitch);
        }
    if (signature == selectionSeen || hi < 0)
    {
        selectionSeen = signature;
        return;
    }
    selectionSeen = signature;
    if (drag != Drag::None || scrollY < 0.0f)
        return;
    const float top = yForPitch (hi), bottom = yForPitch (lo) + rowHeight(), height = (float) notesHeight();
    if (top < 0.0f)
        setScrollY (scrollY + top - rowHeight() * 2.0f);
    else if (bottom > height)
        setScrollY (scrollY + (bottom - height) + rowHeight() * 2.0f);
}

void PianoRoll::scrollBarMoved (juce::ScrollBar*, double newRangeStart)
{
    setScrollY ((float) newRangeStart);
}

void PianoRoll::repaintPlayhead (double tick)
{
    // Desde el principio de la nota más antigua que suena (cambia de color) hasta el cursor, como en la partitura
    double from = tick;
    if (const auto* t = track())
        for (auto& n : t->notes)
        {
            if (n.start > tick)
                break;
            if (tick < n.start + n.soundingLength())
                from = std::min (from, (double) n.start);
        }
    double lo = from, hi = tick;
    if (lastPlayhead >= 0.0)
    {
        lo = std::min ({ lo, lastPlayhead, lastSoundingFrom });
        hi = std::max (hi, lastPlayhead);
    }
    lastPlayhead = tick;
    lastSoundingFrom = from;
    const float x0 = canvas.xForTick (lo) - 6.0f, x1 = canvas.xForTick (hi) + 6.0f;
    repaint (0, 0, keysWidth(), notesHeight()); // las teclas que suenan
    if (x1 < 0.0f || x0 > (float) getWidth())
        return;
    repaint (juce::Rectangle<float> (x0, 0.0f, x1 - x0, (float) getHeight()).getSmallestIntegerContainer().getIntersection (getLocalBounds()));
}

void PianoRoll::timerCallback()
{
    if (! isShowing())
        return;
    // Arrastrando cerca de un borde, la vista se desplaza sola (cuanto más cerca o más allá, más deprisa)
    if (drag == Drag::Move || drag == Drag::Resize || drag == Drag::Lasso || drag == Drag::Scissors)
    {
        const float band = 26.0f, left = (float) keysWidth(), right = (float) (getWidth() - scrollBarWidth);
        float dx = 0.0f, dy = 0.0f;
        if (lastPos.x > right - band)      dx = juce::jmin (40.0f, (lastPos.x - (right - band)) * 0.6f);
        else if (lastPos.x < left + band)  dx = -juce::jmin (40.0f, (left + band - lastPos.x) * 0.6f);
        if (drag == Drag::Move || drag == Drag::Lasso)
        {
            const float bottom = (float) notesHeight();
            if (lastPos.y > bottom - band * 0.6f)   dy = juce::jmin (30.0f, (lastPos.y - (bottom - band * 0.6f)) * 0.6f);
            else if (lastPos.y < band * 0.6f)       dy = -juce::jmin (30.0f, (band * 0.6f - lastPos.y) * 0.6f);
        }
        bool moved = false;
        if (! juce::exactlyEqual (dx, 0.0f))
        {
            const double before = canvas.scrollTick;
            canvas.scrollTick = juce::jmax (0.0, canvas.scrollTick + dx / canvas.pxPerTick);
            if (! juce::exactlyEqual (before, canvas.scrollTick))
            {
                moved = true;
                if (canvas.onViewChanged) canvas.onViewChanged();
            }
        }
        if (! juce::exactlyEqual (dy, 0.0f))
        {
            const float before = scrollY;
            setScrollY (scrollY + dy);
            moved = moved || ! juce::exactlyEqual (before, scrollY);
        }
        if (moved)
            dragTo (lastPos, lastMods);
    }

    // Lo que cambia sin avisar
    Seen now;
    now.scrollTick = canvas.scrollTick;
    now.pxPerTick = canvas.pxPerTick;
    now.zoom = canvas.scoreZoom;
    now.playhead = canvas.getPlayhead ? canvas.getPlayhead() : -1.0;
    now.track = project.currentTrack;
    now.cursor = project.cursorTick;
    now.playTick = project.playTick;
    now.tool = (int) project.tool;
    now.figure = canvas.rulerFigure();
    now.guide = canvas.lastGuideTick;
    now.structure = project.structureVersion;
    now.measures = project.measures.active();

    const auto* t = track();
    const uint32_t trackId = t != nullptr ? t->id : 0;
    if (trackId != shownTrackId || project.songSerial != shownSong)
        showTrackNotes(); // otra pista (u otra obra): a donde están sus notas

    const bool view = ! juce::exactlyEqual (now.scrollTick, seen.scrollTick) || ! juce::exactlyEqual (now.pxPerTick, seen.pxPerTick)
                      || ! juce::exactlyEqual (now.zoom, seen.zoom) || now.track != seen.track || now.cursor != seen.cursor
                      || now.playTick != seen.playTick || now.tool != seen.tool || now.figure != seen.figure || now.guide != seen.guide
                      || now.structure != seen.structure || now.measures != seen.measures
                      || (now.playhead < 0.0) != (seen.playhead < 0.0);
    if (! juce::exactlyEqual (now.zoom, seen.zoom) && seen.zoom > 0.0)
        resized(); // otro tamaño de las teclas: lo que estaba en medio sigue en medio
    if (view)
    {
        if (now.playhead < 0.0)
            lastPlayhead = lastSoundingFrom = -1.0;
        repaint();
    }
    else if (now.playhead >= 0.0 && ! juce::exactlyEqual (now.playhead, seen.playhead))
        repaintPlayhead (now.playhead);
    seen = now;
}
} // namespace ss
