// ScoreCanvas.cpp
#include "ScoreCanvas.h"
#include "../model/TempoFromPlaying.h"
#include "../model/DynamicsFromPlaying.h"
#include "Style.h"
#include <set>
#include <algorithm>
#include <cmath>
#include <map>

namespace ss
{
using namespace notation;


ScoreCanvas::ScoreCanvas (Project& p, const MusicFont& f) : project (p), music (f)
{
    setWantsKeyboardFocus (true);
    setMouseClickGrabsKeyboardFocus (true);
    agogicFade.owner = this;
}

void ScoreCanvas::configureForPrint (float spacing)
{
    printing = true;
    scoreZoom = spacing / 9.0f;
    sp = spacing;
    topMargin = juce::roundToInt (spacing * 3.6f); // en papel, las pistas de un sistema van más juntas
    grandGap = juce::roundToInt (spacing * 6.0f);
    paperColour = juce::Colours::white;
    backgroundImage = {};
    scaledBackground = {};
}

void ScoreCanvas::setScoreColours (juce::Colour staff, juce::Colour notes, juce::Colour text)
{
    colours.line = staff;
    colours.faint = staff.withAlpha (0.07f);
    colours.ink = notes;
    colours.rest = notes.interpolatedWith (juce::Colours::white, 0.06f);
    colours.text = text;
    repaint();
}

void ScoreCanvas::setStateColours (juce::Colour selected, juce::Colour hover, juce::Colour sounding)
{
    colours.accent = selected;
    colours.hover = hover;
    colours.sounding = sounding;
    repaint();
}

//==============================================================================
void ScoreCanvas::setScoreZoom (double z)
{
    scoreZoom = juce::jlimit (0.6, 2.5, z);
    sp = (float) (9.0 * scoreZoom);
    topMargin = juce::roundToInt (44 * scoreZoom);
    grandGap = juce::roundToInt (62 * scoreZoom);
    if (onScoreZoomChanged) onScoreZoomChanged (scoreZoom);
    repaint();
}

int ScoreCanvas::rowHeight (const Track& t) const noexcept
{
    // Debajo queda sitio para dinámicas, reguladores y pedal (y para la letra, si la hay)
    const int staffHeight = (int) (4 * sp);
    const int below = topMargin - 6 + (int) (2.5f * sp) + (int) lyricBand (t);
    return t.numStaves() == 2 ? topMargin + staffHeight + grandGap + staffHeight + below
                                 : topMargin + staffHeight + below;
}

int ScoreCanvas::rowTop (int trackIndex) const noexcept
{
    int y = 0;
    for (int i = 0; i < trackIndex && i < (int) project.song.tracks.size(); ++i)
        y += rowHeight (project.song.tracks[(size_t) i]);
    return y;
}

int ScoreCanvas::totalHeight() const noexcept
{
    return rowTop ((int) project.song.tracks.size());
}

int ScoreCanvas::trackAtY (int y) const noexcept
{
    int top = 0;
    for (int i = 0; i < (int) project.song.tracks.size(); ++i)
    {
        const int h = rowHeight (project.song.tracks[(size_t) i]);
        if (y >= top && y < top + h)
            return i;
        top += h;
    }
    return -1;
}

ScoreCanvas::StaffPos ScoreCanvas::staffPos (int trackIndex, int staff, int measure) const noexcept
{
    const auto& t = project.song.tracks[(size_t) trackIndex];
    float top = (float) (rowTop (trackIndex) + topMargin);
    if (staff == 1)
        top += 4 * sp + (float) grandGap;
    const Clef c = t.clefFor (staff, measure >= 0 ? measure : measureOf (scrollTick));
    return { top + 4 * sp, bottomLineStep (c, 0), sp, c, Track::displayOffsetFor (c) };
}

int ScoreCanvas::staffAtY (int trackIndex, float y) const noexcept
{
    const auto& t = project.song.tracks[(size_t) trackIndex];
    if (t.numStaves() != 2)
        return 0;
    const float split = staffPos (trackIndex, 0).bottomY + (float) grandGap * 0.5f;
    return y < split ? 0 : 1;
}

juce::Rectangle<float> ScoreCanvas::labelArea (int trackIndex) const
{
    const auto pos = staffPos (trackIndex, 0);
    return { 22.0f, pos.lineY (4) - 3.2f * sp - 14.0f, 260.0f, 16.0f };
}

juce::Rectangle<float> ScoreCanvas::labelHitArea (int trackIndex) const
{
    // Solo lo que ocupa el texto del nombre: el resto de la franja es papel (lazo, clics...)
    const auto& t = project.song.tracks[(size_t) trackIndex];
    juce::String label;
    label << (trackIndex + 1) << " - " << t.name;
    const juce::Font f (juce::FontOptions (14.0f, juce::Font::bold));
    const float w = juce::GlyphArrangement::getStringWidth (f, label) + 8.0f;
    return labelArea (trackIndex).withWidth (juce::jmin (260.0f, w));
}

/** Símbolo de cada clave y la línea (desde abajo, 0...4) sobre la que se apoya. */
static juce::juce_wchar clefGlyph (Clef c) noexcept
{
    switch (c)
    {
        case Clef::Bass:      return glyph::fClef;
        case Clef::Bass8va:   return glyph::fClef8va;
        case Clef::Treble8va: return glyph::gClef8va;
        case Clef::Bass8vb:   return glyph::fClef8vb;
        case Clef::Treble8vb: return glyph::gClef8vb;
        case Clef::Alto:
        case Clef::Tenor:     return glyph::cClef;
        case Clef::Percussion:
        case Clef::PercussionLine: return glyph::percussionClef;
        default:              return glyph::gClef;
    }
}

static int clefLine (Clef c) noexcept
{
    switch (c)
    {
        case Clef::Bass: case Clef::Bass8va: case Clef::Bass8vb: return 3;
        case Clef::Alto:                      return 2;
        case Clef::Percussion: case Clef::PercussionLine: return 2;
        case Clef::Tenor:                     return 3;
        default:                              return 1;
    }
}

ScoreCanvas::HeaderLayout ScoreCanvas::headerLayout() const noexcept
{
    const float z = (float) scoreZoom;
    HeaderLayout h;
    h.clefX = 10.0f * z;
    h.keyX = 36.0f * z;
    h.keyStep = 8.0f * z;
    h.timeX = h.keyX + (float) std::abs (project.song.keyFifths) * h.keyStep + 4.0f * z;
    return h;
}

int ScoreCanvas::clefZoneWidth() const noexcept
{
    // Clave, armadura y compás (con sitio para dos cifras, como 12/8)
    int digits = 1;
    auto widest = [&digits] (const TimeSig& ts) { digits = juce::jmax (digits, ts.num >= 10 ? 2 : 1, ts.den >= 10 ? 2 : 1); };
    widest (project.song.baseTimeSig());
    for (auto& [m, ts] : project.song.meterChanges) widest (ts);
    return juce::roundToInt ((34 + std::abs (project.song.keyFifths) * 8 + 26 + (digits - 1) * 9) * scoreZoom);
}

float ScoreCanvas::xForTick (double tick) const noexcept
{
    return (float) (clefZoneWidth() + leftPad() + (tick - scrollTick) * pxPerTick);
}

double ScoreCanvas::tickForX (float x) const noexcept
{
    return scrollTick + (x - (float) clefZoneWidth() - leftPad()) / pxPerTick;
}

double ScoreCanvas::visibleTicks() const noexcept
{
    return juce::jmax (1.0, (getWidth() - clefZoneWidth() - leftPad()) / pxPerTick);
}

void ScoreCanvas::ensureTickVisible (double tick)
{
    const double margin = visibleTicks() * 0.1;
    if (tick < scrollTick + margin * 0.3)
        scrollTick = juce::jmax (0.0, tick - margin);
    else if (tick > scrollTick + visibleTicks() - margin)
        scrollTick = tick - visibleTicks() + margin * 2;
    else
        return;

    if (onViewChanged) onViewChanged();
    repaint();
}

void ScoreCanvas::zoom (double factor, float anchorX)
{
    const double anchorTick = tickForX (anchorX);
    pxPerTick = juce::jlimit (0.03, 1.2, pxPerTick * factor);
    scrollTick = juce::jmax (0.0, anchorTick - (anchorX - clefZoneWidth() - leftPad()) / pxPerTick);
    if (onViewChanged) onViewChanged();
    repaint();
}

void ScoreCanvas::zoomTo (double pixelsPerTick, double anchorTick, float anchorX)
{
    pxPerTick = juce::jlimit (0.03, 1.2, pixelsPerTick);
    scrollTick = juce::jmax (0.0, anchorTick - (anchorX - clefZoneWidth() - leftPad()) / pxPerTick);
    if (onViewChanged) onViewChanged();
    repaint();
}

void ScoreCanvas::wheelTime (float delta)
{
    if (project.options.wheelUpForward)
        delta = -delta;
    scrollTick = juce::jmax (0.0, scrollTick - delta * visibleTicks() * 0.3);
    if (onViewChanged) onViewChanged();
    repaint();
}

float ScoreCanvas::crispX (juce::Graphics& g, double tick) const
{
    const float x = xForTick (tick);
    return printing ? x - 0.5f : crispX (*this, g, x);
}

float ScoreCanvas::crispX (const juce::Component& c, juce::Graphics& g, float x)
{
    // Contando desde la ventana, igual en la regla que en la partitura: con la pantalla al 150 %, cada una empieza en
    // medio punto distinto, y la raya del compás y su barra quedaban a un punto una de otra
    const float pixels = juce::jmax (1.0f, g.getInternalContext().getPhysicalPixelScaleFactor());
    const float origin = (float) c.getTopLevelComponent()->getLocalPoint (&c, juce::Point<int>()).x;
    return std::round ((origin + x) * pixels) / pixels - origin;
}

float ScoreCanvas::crispWidth (juce::Graphics& g)
{
    const float pixels = juce::jmax (1.0f, g.getInternalContext().getPhysicalPixelScaleFactor());
    return std::round (pixels) / pixels;
}

int ScoreCanvas::fineStep (int tick) const
{
    const int beat = juce::jmax (1, project.song.beatAt (juce::jmax (0, tick)));
    int step = beat / 2;   // lo de siempre: medio pulso
    // Con zoom, más fino (hasta fusas), si queda sitio
    while (step % 2 == 0 && step / 2 >= kPPQ / 8 && step / 2 * pxPerTick >= 9.0)
        step /= 2;
    if (step * pxPerTick < 4.0)
        step = beat;
    return juce::jmax (1, step);
}

int ScoreCanvas::dragGrid (const juce::ModifierKeys& now, int tick) const
{
    const bool shift = now.isShiftDown() && ! downMods.isShiftDown();
    const bool ctrl = now.isCommandDown() && ! downMods.isCommandDown();
    const bool alt = now.isAltDown() && ! downMods.isAltDown();
    int g = drag == Drag::Move ? dragFigure : fineStep (tick);
    if (shift && drag == Drag::Move) // (la mitad de una negra con puntillo, para esto, es la corchea)
        for (int f = kPPQ * 4; f >= 4; f /= 2)
            if (f * 3 / 2 == g) { g = f; break; }
    if (shift && alt)  g = g * 2 / 3 / (ctrl ? 2 : 1);   // tresillo; con Ctrl, tresillo / 2
    else if (shift)    g /= ctrl ? 4 : 2;                // mitad; con Ctrl, cuarto
    return juce::jmax (1, g);
}

bool ScoreCanvas::dragCopies (const juce::ModifierKeys& now) const
{
    // Alt pulsada después del clic (sin Mayús, que con Alt es tresillo): copiar lo seleccionado
    const bool shift = now.isShiftDown() && ! downMods.isShiftDown();
    const bool alt = now.isAltDown() && ! downMods.isAltDown();
    return alt && ! shift;
}

/** Al salir de cada gesto del ratón: poner al día la línea de dónde va a quedar lo que se coloca. */
struct ScoreCanvas::GuideRefresh
{
    ScoreCanvas& c;
    ~GuideRefresh() { c.updateGuide(); }
};

int ScoreCanvas::placementTick() const
{
    switch (drag)
    {
        case Drag::Move:
            return dragOriginals.empty() ? -1 : juce::jmax (0, dragAnchorStart + lastDragTicks);
        case Drag::Mark:
            if (const auto* m = const_cast<Project&> (project).findMark (dragMarkTrack, dragMarkId))
                return m->tick;
            return -1;
        case Drag::Gliss:
        {
            const auto d = glissDropAt (glissPos);
            return d.ok ? d.tick : -1;
        }
        case Drag::Hairpin:
            return hairpinEnd;
        case Drag::None:
            if (project.tool == Tool::Hairpin && mouseInside && hoverPos.x >= clefZoneWidth())
            {
                const double raw = juce::jmax (0.0, tickForX (hoverPos.x));
                return magnet (raw, snapTick (raw));
            }
            return project.tool == Tool::Note && hoverTrack >= 0 && mouseInside ? hoverTick : -1;
        case Drag::Pending:
        case Drag::Lasso:
        case Drag::Scissors:
        case Drag::Lyric:
        default:
            return -1;
    }
}

void ScoreCanvas::updateGuide()
{
    const int t = placementTick();
    if (t != lastGuideTick)
    {
        const int old = lastGuideTick;
        lastGuideTick = t;
        // Solo las dos franjas que cambian
        for (int k : { old, t })
            if (k >= 0)
                repaint (juce::Rectangle<int> ((int) xForTick (k) - 3, 0, 7, getHeight()));
        if (onDragGridChanged) onDragGridChanged();
    }
}

void ScoreCanvas::setDragCopy (bool on)
{
    // Al pulsar Alt (después del clic) lo que se movía vuelve a su sitio y lo que se arrastra pasa a
    // ser una copia; al soltar Alt, la copia desaparece y se vuelve a mover lo original.
    if (on == dragCopyActive)
        return;
    if (! dragCheckpointed)
    {
        project.checkpoint();
        dragCheckpointed = true;
    }
    dragCopyActive = on;
    if (drag == Drag::Mark)
    {
        auto& t = project.song.tracks[(size_t) dragMarkTrack];
        if (on)
        {
            auto* m = project.findMark (dragMarkTrack, dragMarkId);
            if (m == nullptr) return;
            Mark copy = *m;
            copy.id = project.song.newId();
            m->tick = dragMarkOrigTick;
            dragMarkOriginalId = dragMarkId;
            dragMarkId = copy.id;
            t.marks.push_back (copy);
        }
        else
        {
            const auto* c = project.findMark (dragMarkTrack, dragMarkId);
            const int tick = c != nullptr ? c->tick : dragMarkOrigTick;
            t.marks.erase (std::remove_if (t.marks.begin(), t.marks.end(), [this] (const Mark& m) { return m.id == dragMarkId; }), t.marks.end());
            dragMarkId = dragMarkOriginalId;
            if (auto* m = project.findMark (dragMarkTrack, dragMarkId))
                m->tick = tick;
        }
        t.sortMarks();
        project.notifyChanged();
        return;
    }
    std::set<uint32_t> nowDragged;
    for (auto& [id, original] : dragOriginals)
    {
        if (on)
        {
            int k = -1;
            if (auto* n = findAnyNote (id, &k))
            {
                // La copia se queda donde va el arrastre; el original vuelve a su sitio (y a su pista)
                Note copy = *n;
                copy.id = project.song.newId();
                *n = original;
                project.song.tracks[(size_t) k].notes.push_back (copy);
                if (const auto o = dragOrigTrack.find (id); o != dragOrigTrack.end())
                    moveNoteTo (id, o->second);
                dragCopyIds[id] = copy.id;
                nowDragged.insert (copy.id);
            }
        }
        else if (auto it = dragCopyIds.find (id); it != dragCopyIds.end())
        {
            int k = -1;
            if (const auto* c = findAnyNote (it->second, &k))
            {
                const Note moved = *c;
                auto& t = project.song.tracks[(size_t) k];
                t.notes.erase (std::remove_if (t.notes.begin(), t.notes.end(), [&] (const Note& x) { return x.id == moved.id; }), t.notes.end());
                if (auto* n = moveNoteTo (id, k))
                {
                    n->start = moved.start;
                    n->pitch = moved.pitch;
                    n->spelling = moved.spelling;
                }
                nowDragged.insert (id);
            }
        }
    }
    if (! on)
        dragCopyIds.clear();
    for (auto& t : project.song.tracks)
        t.sortNotes();
    project.selection = nowDragged;
    project.notifyChanged();
}

Note* ScoreCanvas::findAnyNote (uint32_t id, int* track)
{
    for (int k = 0; k < (int) project.song.tracks.size(); ++k)
        if (auto* n = project.song.tracks[(size_t) k].findNote (id))
        {
            if (track != nullptr) *track = k;
            return n;
        }
    return nullptr;
}

Note* ScoreCanvas::moveNoteTo (uint32_t id, int track)
{
    int k = -1;
    auto* n = findAnyNote (id, &k);
    if (n == nullptr || k == track || track < 0 || track >= (int) project.song.tracks.size())
        return n;
    const Note copy = *n;
    auto& from = project.song.tracks[(size_t) k].notes;
    from.erase (std::remove_if (from.begin(), from.end(), [id] (const Note& x) { return x.id == id; }), from.end());
    auto& to = project.song.tracks[(size_t) track].notes;
    to.push_back (copy);
    return &to.back();
}

int ScoreCanvas::snapToGrid (int tick, int grid) const
{
    // Desde el principio de su compás (los compases no tienen por qué medir un múltiplo de la rejilla)
    const int m = measureOf (juce::jmax (0, tick));
    const int start = project.song.measureStart (m);
    return juce::jmax (0, start + (int) std::lround ((double) (tick - start) / grid) * grid);
}

void ScoreCanvas::updateDragGrid (const juce::ModifierKeys& now)
{
    const int tick = drag == Drag::Mark ? dragMarkOrigTick : dragAnchorStart;
    const bool dragging = drag == Drag::Move || drag == Drag::Mark;
    const int g = dragging ? dragGrid (now, tick) : 0;
    const bool copy = dragging && dragCopies (now);
    if (dragging && copy != dragCopyActive)
        setDragCopy (copy);
    if (g != activeDragGrid || copy != activeDragCopy)
    {
        activeDragGrid = g;
        activeDragCopy = copy;
        setMouseCursor (copy ? juce::MouseCursor::CopyingCursor : juce::MouseCursor::NormalCursor);
        if (onDragGridChanged) onDragGridChanged();
    }
}

juce::String ScoreCanvas::gridName (int ticks)
{
    static const char* names[] = { "redonda", "blanca", "negra", "corchea", "semicorchea", "fusa", "semifusa", "garrapatea" };
    for (int k = 0; k < 8; ++k)
    {
        const int f = kPPQ * 4 >> k;
        if (ticks == f) return names[k];
        if (ticks * 3 == f * 2) return juce::String ("tresillo de ") + names[k];
        if (ticks * 2 == f * 3) return juce::String (names[k]) + txt (" con puntillo");
    }
    return juce::String (ticks) + " ticks";
}

int ScoreCanvas::magnet (double rawTick, int snapped) const
{
    // Imán: cerca de un tiempo (pulso) del compás, va al tiempo aunque la rejilla dé otro sitio
    const int m = measureOf (juce::jmax (0, (int) rawTick));
    const int start = project.song.measureStart (m);
    const int beat = juce::jmax (1, project.song.beatAt (start));
    const int b = start + (int) std::lround ((rawTick - start) / beat) * beat;
    return std::abs ((b - rawTick) * pxPerTick) <= 7.0 ? juce::jmax (0, b) : snapped;
}

bool ScoreCanvas::isOnBeat (int tick) const
{
    const int m = measureOf (juce::jmax (0, tick));
    const int start = project.song.measureStart (m);
    return (tick - start) % juce::jmax (1, project.song.beatAt (start)) == 0;
}

int ScoreCanvas::snapTick (double tick) const noexcept
{
    return snapToGrid ((int) std::lround (tick), project.gridTicks()); // (desde el principio de su compás)
}

int ScoreCanvas::figureOf (int ticks)
{
    // Con puntillo o de tresillo, solo si es esa (escrita así); lo tocado, a la sencilla más parecida
    for (int f = kPPQ * 4; f >= kPPQ / 8; f /= 2)
        for (const int c : { f, f * 3 / 2, f * 2 / 3 })
            if (std::abs (ticks - c) <= c / 50) return c;
    int best = kPPQ * 4;
    for (int f = best; f >= kPPQ / 8; f /= 2)
        if (std::abs (std::log ((double) juce::jmax (1, ticks) / f)) < std::abs (std::log ((double) juce::jmax (1, ticks) / best))) best = f;
    return best;
}

std::vector<int> ScoreCanvas::slotsFor (int measure, int figure) const
{
    figure = juce::jmax (1, figure);
    const auto ts = project.song.timeSigAt (measure);
    const int total = project.song.measureStart (measure + 1) - project.song.measureStart (measure);
    const int three = ts.beat() * 3;
    const bool compound = ts.den >= 8 && ts.num > 3 && ts.num % 3 == 0 && total % three == 0;
    const int group = compound && figure <= three ? three : total;
    int step = figure;
    if (! compound) // un puntillo: con la mitad que lo completa (negra con puntillo + corchea = una blanca)
        for (int f = kPPQ * 4; f >= 4; f /= 2)
            if (f * 3 / 2 == figure) { step = f * 2; break; }
    std::vector<int> out;
    for (int from = 0; from < total; from += group)
        for (int t = from; t + figure <= juce::jmin (from + group, total); t += step)
            out.push_back (t);
    if (out.empty()) out.push_back (0); // (no cabe en ningún sitio: al menos, al principio)
    return out;
}

int ScoreCanvas::rulerFigure() const
{
    return drag == Drag::Move && activeDragGrid > 0 ? activeDragGrid : project.inputLength();
}

int ScoreCanvas::slotNear (double raw, int figure, int also) const
{
    const int m = measureOf (juce::jmax (0, (int) std::lround (raw)));
    const int start = project.song.measureStart (m);
    int best = project.song.measureStart (m + 1); // (más cerca del compás siguiente: a su principio)
    for (const int s : slotsFor (m, figure))
        if (std::abs (start + s - raw) <= std::abs (best - raw)) best = start + s;
    return also >= 0 && std::abs (also - raw) <= std::abs (best - raw) ? also : best;
}

int ScoreCanvas::pitchForStaffStep (int trackIndex, int step, int staff, int tick) const noexcept
{
    const auto& t = project.song.tracks[(size_t) trackIndex];
    if (t.percussion != 0)
        return drumStaff (t).pitchAt (step - bottomLineStep (t.shownClef(), 0));
    const int written = midiFromStep (step, keyAlter (project.song.keyFifths, letterOfStep (step)));
    return juce::jlimit (0, 127, written - Track::displayOffsetFor (t.clefFor (staff, measureOf (tick))));
}

const percussion::Staff& ScoreCanvas::drumStaff (const Track& t) const
{
    const std::array<int, 4> key { t.percussion, t.program, (int) t.notes.size(), (int) t.drumLooks.size() };
    auto it = drumStaffs.find (t.id);
    if (it == drumStaffs.end() || it->second.first != key)
        it = drumStaffs.insert_or_assign (t.id, std::make_pair (key, percussion::Staff (t))).first;
    return it->second.second;
}

int ScoreCanvas::displayStep (const Track& t, const Note& n) const
{
    if (t.percussion != 0)
        return bottomLineStep (t.shownClef(), 0) + drumStaff (t).steps[(size_t) juce::jlimit (0, 127, n.pitch)];
    const auto c = t.clefFor (t.staffForPitch (n.pitch), measureOf (n.start));
    return spell (n.pitch + Track::displayOffsetFor (c), project.song.keyFifths, n.spelling).step();
}

int ScoreCanvas::endMeasure() const noexcept
{
    const auto& song = project.song;
    const int last = juce::jmax (song.endTick(), project.cursorTick + 1);
    const int m = song.measureAt (last - 1);
    return last > song.measureStart (m) ? m + 1 : m;
}

int ScoreCanvas::measureAtX (float x) const noexcept
{
    return project.song.measureAt ((int) std::floor (tickForX (x)));
}

ScoreCanvas::Hit ScoreCanvas::noteAt (juce::Point<float> p) const
{
    const int ti = trackAtY ((int) p.y);
    if (ti < 0)
        return {};

    const auto& t = project.song.tracks[(size_t) ti];
    const float headW = music.width (glyph::headBlack, sp);

    for (auto it = t.notes.rbegin(); it != t.notes.rend(); ++it)
    {
        const auto pos = staffPos (ti, t.staffForPitch (it->pitch), measureOf (it->start));
        const float x = xForTick (it->start);
        const float y = pos.yForStep (displayStep (t, *it));
        if (juce::Rectangle<float> (x - 3, y - sp * 0.75f, headW + 6, sp * 1.5f).contains (p))
            return { ti, it->id };
    }
    // Si no hay cabeza justo ahí, una nota larga también se coge por cualquier parte de lo que dura
    // (sus trozos ligados en otros compases y las ligaduras), aunque su principio esté tapado o lejos.
    const auto* best = (const Note*) nullptr;
    for (auto it = t.notes.rbegin(); it != t.notes.rend(); ++it)
    {
        const float x0 = xForTick (it->start), x1 = xForTick (it->end());
        if (p.x < x0 - 3 || p.x > x1)
            continue;
        const auto pos = staffPos (ti, t.staffForPitch (it->pitch), measureOf (it->start));
        const float y = pos.yForStep (displayStep (t, *it));
        if (std::abs (p.y - y) <= sp * 0.6f && (best == nullptr || it->start > best->start))
            best = &*it; // la que empezó más tarde, si se solapan
    }
    if (best != nullptr)
        return { ti, best->id };
    return {};
}

//==============================================================================
void ScoreCanvas::setBackground (juce::Colour paper, const juce::Image& image, float opacity, int mode, int alignX, int alignY)
{
    paperColour = paper;
    backgroundImage = image;
    backgroundOpacity = opacity;
    backgroundMode = mode;
    backgroundAlignX = alignX;
    backgroundAlignY = alignY;
    scaledBackground = {};
    scaledFor = {};
    repaint();
}

void ScoreCanvas::repaintPlayhead (double tick)
{
    // Desde el principio de la nota más antigua que suena (se pinta en rojo) hasta el cursor
    double from = tick;
    for (auto& t : project.song.tracks)
        for (auto& n : t.notes)
        {
            if (n.start > tick)
                break; // ordenadas por inicio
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
    const float x0 = xForTick (lo) - sp * 3.0f, x1 = xForTick (hi) + sp * 3.0f;
    if (x1 < 0.0f || x0 > (float) getWidth())
        return;
    repaint (juce::Rectangle<float> (x0, 0.0f, x1 - x0, (float) getHeight()).getSmallestIntegerContainer()
                 .getIntersection (getLocalBounds()));
}

juce::Colour ScoreCanvas::rowColour() const
{
    // La franja de la pista actual: un velo azulado sobre el papel (y la imagen). Si la pista tiene
    // color propio, con su tono; saturación, brillo y contraste (cuánto se marca), del tema.
    auto tint = colours.accent;
    float strength = 1.0f;
    if (project.currentTrack >= 0 && project.currentTrack < (int) project.song.tracks.size())
        if (const auto& t = project.song.tracks[(size_t) project.currentTrack]; t.hasColour())
        {
            tint = trackScoreLook.adjust (juce::Colour (t.colour));
            strength = std::pow (4.0f, trackScoreLook.con);
        }
    return backgroundImage.isValid() ? tint.withAlpha (juce::jlimit (0.0f, 1.0f, (float) 0x22 / 255.0f * strength))
                                     : paperColour.interpolatedWith (tint, juce::jlimit (0.0f, 1.0f, 0.045f * strength));
}

void ScoreCanvas::paintBackdrop (juce::Graphics& g, juce::Rectangle<int> area, bool currentRow, const juce::Rectangle<int>* viewGiven)
{
    const auto view = viewGiven != nullptr ? *viewGiven : viewArea();
    g.setColour (paperColour);
    g.fillRect (area);
    if (backgroundImage.isValid() && backgroundOpacity > 0.0f)
    {
        // La imagen ocupa lo que se ve de la partitura y no se mueve al desplazar en vertical
        if (view != scaledFor || ! scaledBackground.isValid())
        {
            scaledFor = view;
            const int w = juce::jmax (1, view.getWidth()), h = juce::jmax (1, view.getHeight());
            scaledBackground = juce::Image (juce::Image::ARGB, w, h, true);
            juce::Graphics ig (scaledBackground);
            const auto src = backgroundImage.getBounds().toFloat();
            const juce::Rectangle<float> dst (0.0f, 0.0f, (float) w, (float) h);
            using Place = juce::RectanglePlacement;
            const int side = (backgroundAlignX == 0 ? Place::xLeft : backgroundAlignX == 2 ? Place::xRight : Place::xMid)
                           | (backgroundAlignY == 0 ? Place::yTop : backgroundAlignY == 2 ? Place::yBottom : Place::yMid);
            // Sin escalar: dónde cae su esquina, según a qué lado se pega
            const int left = juce::roundToInt (((float) w - src.getWidth()) * 0.5f * (float) backgroundAlignX);
            const int top = juce::roundToInt (((float) h - src.getHeight()) * 0.5f * (float) backgroundAlignY);
            switch (backgroundMode)
            {
                case 0: // rellenar
                    ig.drawImage (backgroundImage, dst, Place (side | Place::fillDestination));
                    break;
                case 1: // ajustar
                    ig.drawImage (backgroundImage, dst, Place (side));
                    break;
                case 2: // mosaico
                    ig.setTiledImageFill (backgroundImage, left, top, 1.0f);
                    ig.fillAll();
                    break;
                default: // a su tamaño
                    ig.drawImageAt (backgroundImage, left, top);
                    break;
            }
        }
        juce::Graphics::ScopedSaveState save (g);
        g.reduceClipRegion (area);
        g.setOpacity (backgroundOpacity);
        g.drawImageAt (scaledBackground, view.getX(), view.getY());
    }
    if (currentRow)
    {
        g.setColour (rowColour());
        g.fillRect (area);
    }
    if (paperTexture.kind > 0 && paperTexture.amount > 0.01f)
    {
        // Textura propia del papel, encima de todo el fondo (también de la franja de la pista); su degradado,
        // a lo largo de lo que se ve
        juce::Graphics::ScopedSaveState save (g);
        g.reduceClipRegion (area);
        style::drawTexture (g, view.toFloat(), paperTexture);
    }
}

juce::Rectangle<int> ScoreCanvas::viewArea() const
{
    if (auto* vp = findParentComponentOfClass<juce::Viewport>())
        return vp->getViewArea();
    return getLocalBounds();
}

const Song::PlayContext& ScoreCanvas::playContextOf (int trackIndex)
{
    auto it = playContexts.find (trackIndex);
    if (it == playContexts.end())
        it = playContexts.emplace (trackIndex, project.song.playContext (project.song.tracks[(size_t) trackIndex])).first;
    return it->second;
}

int ScoreCanvas::soundingVelocity (int trackIndex, const Note& n)
{
    return juce::jlimit (1, 127, project.song.playedVelocity (project.song.tracks[(size_t) trackIndex], n, playContextOf (trackIndex)));
}

void ScoreCanvas::paint (juce::Graphics& g)
{
    playContexts.clear(); // (las pistas pueden haber cambiado)
    drumStaffs.clear();
    placeLyricEditor(); // sigue a su nota al desplazar o cambiar el zoom
    paintBackdrop (g, getLocalBounds(), false);

    const auto& song = project.song;
    int firstTick = juce::jmax (0, (int) scrollTick - kPPQ * 4);
    int lastTick = (int) (scrollTick + visibleTicks()) + kPPQ;
    const int zone = clefZoneWidth();
    const auto clip = g.getClipBounds();
    // Si solo se repinta una franja (la cabeza de reproducción, una nota), solo se calculan los
    // compases que toca, con uno de margen a cada lado: antes se rehacía toda la partitura visible.
    if (! printing && clip.getRight() > zone)
    {
        const int m0 = juce::jmax (0, measureOf (tickForX ((float) juce::jmax (zone, clip.getX()))) - 1);
        const int m1 = measureOf (tickForX ((float) clip.getRight())) + 2;
        firstTick = juce::jmax (firstTick, song.measureStart (m0));
        lastTick = juce::jmin (lastTick, song.measureStart (m1));
    }
    const double playhead = getPlayhead ? getPlayhead() : -1.0;

    for (int i = 0; i < (int) song.tracks.size(); ++i)
    {
        const auto& t = song.tracks[(size_t) i];
        const juce::Rectangle<int> row (0, rowTop (i), getWidth(), rowHeight (t));
        if (! row.intersects (clip))
            continue;

        if (i == project.currentTrack && ! printing)
        {
            g.setColour (rowColour());
            g.fillRect (row);
            if (paperTexture.kind > 0 && paperTexture.amount > 0.01f) // la textura del papel, también en la franja
            {
                juce::Graphics::ScopedSaveState save (g);
                g.reduceClipRegion (row);
                style::drawTexture (g, viewArea().toFloat(), paperTexture);
            }
        }

        // Líneas del pentagrama
        g.setColour (colours.line);
        for (int staff = 0; staff < t.numStaves(); ++staff)
        {
            const auto pos = staffPos (i, staff);
            for (int l = pos.oneLine() ? 2 : 0; l < (pos.oneLine() ? 3 : 5); ++l)
                g.fillRect (juce::Rectangle<float> (6.0f, pos.lineY (l) - 0.5f, (float) getWidth() - 6.0f, 1.0f));
        }

        // Zona con scroll
        {
            juce::Graphics::ScopedSaveState state (g);
            g.reduceClipRegion (zone, row.getY(), getWidth() - zone, row.getHeight());

            const auto top = staffPos (i, 0);
            const auto bottom = staffPos (i, t.numStaves() - 1);
            if (i == project.currentTrack && ! printing)
            {
                // Líneas de pulso, compás a compás (los compases pueden cambiar)
                g.setColour (colours.faint);
                for (int m = song.measureAt (firstTick); song.measureStart (m) <= lastTick; ++m)
                {
                    const int beat = song.timeSigAt (m).beat(), end = song.measureStart (m + 1);
                    for (int b = song.measureStart (m); b < end && b <= lastTick; b += beat)
                        g.fillRect (juce::Rectangle<float> (crispX (g, b), top.lineY (4) - 2 * sp, crispWidth (g), bottom.bottomY - top.lineY (4) + 4 * sp));
                }
            }

            g.setColour (colours.line);
            for (int m = song.measureAt (firstTick); song.measureStart (m) <= lastTick; ++m)
            {
                if (song.barlineAt (m) != Barline::Single)
                    continue; // las barras especiales las dibuja paintBarlines
                const float x = crispX (g, (double) song.measureStart (m));
                g.fillRect (juce::Rectangle<float> (x, top.barTop(), printing ? 1.0f : crispWidth (g), bottom.barBottom() - top.barTop()));
            }

            paintBarlines (g, i, firstTick, lastTick);

            // Cada pentagrama, por tramos de la misma clave (los cambios de clave son al empezar un compás)
            for (int staff = 0; staff < t.numStaves(); ++staff)
            {
                int segFrom = firstTick;
                const int firstM = measureOf (firstTick), lastM = measureOf (lastTick);
                for (int m = firstM + 1; m <= lastM + 1; ++m)
                {
                    const bool change = m <= lastM && t.clefFor (staff, m) != t.clefFor (staff, m - 1);
                    if (! change && m <= lastM)
                        continue;
                    const int segTo = m <= lastM ? song.measureStart (m) - 1 : lastTick;
                    juce::Graphics::ScopedSaveState seg (g);
                    const float x0 = segFrom == firstTick ? (float) zone : xForTick (segFrom) - 2.5f * sp;
                    const float x1 = m <= lastM ? xForTick (song.measureStart (m)) - 2.5f * sp : (float) getWidth();
                    g.reduceClipRegion (juce::Rectangle<float> (x0, (float) row.getY(), x1 - x0, (float) row.getHeight()).toNearestInt());
                    paintStaffMusic (g, i, staff, segFrom, segTo, playhead, staffPos (i, staff, measureOf (segFrom)));
                    segFrom = song.measureStart (m);
                }
            }
            paintClefChanges (g, i, firstTick, lastTick);
            paintMeterChanges (g, i, firstTick, lastTick);
            if (! printing)
                paintProgramChanges (g, i, firstTick, lastTick);
            paintMarks (g, i, firstTick, lastTick);
            paintLyrics (g, i, firstTick, lastTick);
            if (i == 0)
                paintTempoMarks (g, firstTick, lastTick);

            // Cursor de escritura
            if (i == project.currentTrack && ! printing)
            {
                const float x = xForTick (project.cursorTick);
                g.setColour (colours.accent.withAlpha (0.7f));
                // Desde la franja del nombre (también se ve ahí) hasta debajo del último pentagrama
                const float y0 = juce::jmin (top.lineY (4) - 2.2f * sp, labelArea (i).getY());
                g.fillRect (juce::Rectangle<float> (x - 1.0f, y0, 2.0f, bottom.bottomY + 2.2f * sp - y0));
            }
        }

        // Zona fija: claves, armadura y compás
        paintBackdrop (g, juce::Rectangle<int> (6, row.getY() + 20, zone - 6, row.getHeight() - 21), i == project.currentTrack && ! printing);
        g.setColour (colours.line);
        for (int staff = 0; staff < t.numStaves(); ++staff)
        {
            const auto pos = staffPos (i, staff);
            for (int l = pos.oneLine() ? 2 : 0; l < (pos.oneLine() ? 3 : 5); ++l)
                g.fillRect (juce::Rectangle<float> (6.0f, pos.lineY (l) - 0.5f, (float) zone - 6.0f, 1.0f));
        }
        paintHeaderZone (g, i);
        if (! printing || printLabels)
            paintTrackLabel (g, i);
    }

    if (printing)
        return;
    paintMeasureSelection (g);

    if (playhead >= 0)
    {
        const float x = xForTick (playhead);
        if (x >= zone)
        {
            g.setColour (colours.play.withAlpha (0.8f));
            g.fillRect (juce::Rectangle<float> (x - 1.0f, 0.0f, 2.0f, (float) getHeight()));
        }
    }
    else
    {
        // Parado: línea discontinua donde empezará la reproducción
        const float x = xForTick (project.playTick);
        if (x >= zone)
        {
            g.setColour (colours.play.withAlpha (0.45f));
            for (float y = 0.0f; y < (float) getHeight(); y += 8.0f)
                g.fillRect (juce::Rectangle<float> (x - 0.5f, y, 1.0f, 4.0f));
        }
    }

    paintGhost (g);
    paintRemote (g);
    if (lastGuideTick >= 0)
    {
        // Línea fina donde va a quedar lo que se coloca
        const float x = std::floor (xForTick (lastGuideTick)) + 0.5f;
        if (x >= clefZoneWidth())
        {
            // En un tiempo del compás: más marcada (y con el imán, cuesta salir de ahí)
            const bool onBeat = isOnBeat (lastGuideTick);
            g.setColour (onBeat ? colours.accent.withAlpha (0.6f) : colours.accent.withAlpha (0.25f));
            if (onBeat)
                g.drawLine (x, 0.0f, x, (float) getHeight(), 1.6f);
            else
            {
                const float dashes[] = { 3.0f, 3.0f };
                g.drawDashedLine (juce::Line<float> (x, 0.0f, x, (float) getHeight()), dashes, 2, 1.0f);
            }
        }
    }

    if (drag == Drag::Lasso)
    {
        g.setColour (colours.accent.withAlpha (0.12f));
        g.fillRect (lasso);
        g.setColour (colours.accent.withAlpha (0.7f));
        g.drawRect (lasso, 1.0f);
    }

    if (drag == Drag::Gliss)
        paintGlissDrag (g);
    if (drag == Drag::Hairpin)
        paintHairpinDrag (g);

    if (drag == Drag::TrackCopy && trackGhost.isValid())
    {
        // Dónde quedará: una línea entre pistas
        const int idx = trackDropIndex (trackGhostY + trackGrabOffset);
        const float lineY = idx < (int) project.song.tracks.size() ? (float) rowTop (idx) : (float) totalHeight();
        g.setColour (colours.accent);
        g.fillRect (juce::Rectangle<float> (0.0f, lineY - 2.0f, (float) getWidth(), 4.0f));
        // La pista, azul y transparente, con el ratón
        g.setOpacity (0.45f);
        g.drawImageAt (trackGhost, 0, juce::roundToInt (trackGhostY));
        g.setOpacity (1.0f);
        g.setColour (colours.accent.withAlpha (0.22f));
        g.fillRect (juce::Rectangle<float> (0.0f, trackGhostY, (float) trackGhost.getWidth(), (float) trackGhost.getHeight()));
        g.setColour (colours.accent.withAlpha (0.8f));
        g.drawRect (juce::Rectangle<float> (0.0f, trackGhostY, (float) trackGhost.getWidth(), (float) trackGhost.getHeight()), 2.0f);
    }
    if (dropToNewTrack && drag == Drag::Move)
    {
        // Arrastrando sobre el papel de debajo: aquí se crean las pistas nuevas
        auto area = juce::Rectangle<float> (0.0f, (float) totalHeight(), (float) getWidth(), (float) (getHeight() - totalHeight())).reduced (8.0f, 4.0f);
        g.setColour (colours.accent.withAlpha (0.10f));
        g.fillRoundedRectangle (area, 6.0f);
        juce::Path outline;
        outline.addRoundedRectangle (area, 6.0f);
        juce::Path dashed;
        const float dashes[] = { 7.0f, 5.0f };
        juce::PathStrokeType (1.6f).createDashedStroke (dashed, outline, dashes, 2);
        g.setColour (colours.accent);
        g.fillPath (dashed);
        g.setFont (juce::FontOptions (14.0f, juce::Font::bold));
        g.drawText (txt ("Soltar aquí: pista nueva"), area, juce::Justification::centred, false);
    }
    // Lo que cubre el audio grabado (al pasar el ratón por el candado)
    if (! lockSheenTracks.empty())
        for (int i = 0; i < (int) project.song.tracks.size(); ++i)
            if (lockSheenTracks.count (project.song.tracks[(size_t) i].id) > 0)
                style::drawLockSheen (g, rowBounds (i).toFloat(), lockSheen);
    paintWheelHint (g);
}

juce::Rectangle<int> ScoreCanvas::rowBounds (int trackIndex) const noexcept
{
    if (trackIndex < 0 || trackIndex >= (int) project.song.tracks.size())
        return {};
    return { 0, rowTop (trackIndex), getWidth(), rowHeight (project.song.tracks[(size_t) trackIndex]) };
}

ScoreCanvas::GlissDrop ScoreCanvas::glissDropAt (juce::Point<float> p) const
{
    GlissDrop d;
    if (glissTrack < 0 || glissTrack >= (int) project.song.tracks.size())
        return d;
    const auto& t = project.song.tracks[(size_t) glissTrack];
    const auto* src = t.findNote (glissFromId);
    if (src == nullptr)
        return d;
    if (trackAtY ((int) p.y) != glissTrack)
    {
        d.why = txt ("en la misma pista");
        return d;
    }
    int nextOnset = -1;
    for (auto& o : t.notes)
        if (o.start > src->start && (nextOnset < 0 || o.start < nextOnset))
            nextOnset = o.start;

    const auto hit = noteAt (p);
    if (hit.noteId != 0 && hit.noteId != glissFromId && hit.track == glissTrack)
    {
        if (const auto* n = t.findNote (hit.noteId))
        {
            d.tick = n->start;
            d.pitch = n->pitch;
            d.targetId = n->id;
        }
    }
    else
    {
        const float headW = music.width (glyph::headBlack, sp);
        const double raw = tickForX (p.x - headW * 0.5f);
        d.tick = magnet (raw, snapTick (raw));
        const int staff = staffAtY (glissTrack, p.y);
        d.pitch = pitchForStaffStep (glissTrack, staffPos (glissTrack, staff, measureOf (d.tick)).stepForY (p.y), staff, d.tick);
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

void ScoreCanvas::paintGlissDrag (juce::Graphics& g)
{
    if (glissTrack < 0 || glissTrack >= (int) project.song.tracks.size())
        return;
    const auto& t = project.song.tracks[(size_t) glissTrack];
    const auto* src = t.findNote (glissFromId);
    if (src == nullptr)
        return;
    const auto from = juce::Point<float> (xForTick (src->start) + sp * 1.3f,
                                          staffPos (glissTrack, t.staffForPitch (src->pitch), measureOf (src->start)).yForStep (displayStep (t, *src)));
    const auto d = glissDropAt (glissPos);
    juce::Point<float> to = glissPos;
    if (d.why.isEmpty() || d.ok)
    {
        // A la cabeza de destino (la que hay, o la nueva que se creará)
        Note ghost;
        ghost.pitch = d.pitch;
        ghost.start = d.tick;
        const auto pos = staffPos (glissTrack, t.staffForPitch (d.pitch), measureOf (d.tick));
        to = { xForTick (d.tick) - sp * 0.1f, pos.yForStep (displayStep (t, ghost)) };
        if (d.ok && d.targetId == 0)
        {
            g.setColour (colours.accent.withAlpha (0.45f));
            g.fillEllipse (juce::Rectangle<float> (sp * 1.3f, sp).withCentre ({ xForTick (d.tick) + sp * 0.6f, to.y }));
        }
    }
    const auto c = d.ok ? colours.accent : colours.warn; // (no se puede soltar ahí: rojo, sea cual sea el tema)
    g.setColour (c);
    juce::Path line;
    line.startNewSubPath (from);
    line.lineTo (to);
    juce::PathStrokeType (1.6f).createDashedStroke (line, line, std::array<float, 2> { 5.0f, 3.0f }.data(), 2);
    g.fillPath (line);
    if (! d.ok && d.why.isNotEmpty())
    {
        g.setFont (juce::FontOptions (12.0f));
        g.drawText (txt ("Glissando: ") + d.why, juce::Rectangle<float> (glissPos.x + 12.0f, glissPos.y + 8.0f, 360.0f, 16.0f),
                    juce::Justification::centredLeft, false);
    }
}

//==============================================================================
void ScoreCanvas::paintBarlines (juce::Graphics& g, int trackIndex, int firstTick, int lastTick)
{
    const auto& song = project.song;
    const auto& t = song.tracks[(size_t) trackIndex];
    const auto top = staffPos (trackIndex, 0), bottom = staffPos (trackIndex, t.numStaves() - 1);
    const float y0 = top.barTop(), h = bottom.barBottom() - y0;
    const float thin = juce::jmax (1.0f, sp * 0.12f), thick = sp * 0.45f, gap = sp * 0.35f, dotR = sp * 0.22f;

    auto line = [&] (float x, float w) { g.fillRect (juce::Rectangle<float> (x - w * 0.5f, y0, w, h)); };
    auto dots = [&] (float x)
    {
        for (int staff = 0; staff < t.numStaves(); ++staff)
        {
            const auto pos = staffPos (trackIndex, staff);
            for (float l : { 1.5f, 2.5f })
                g.fillEllipse (x - dotR, pos.bottomY - l * sp - dotR, dotR * 2, dotR * 2);
        }
    };

    g.setColour (colours.line);
    for (auto& [m, type] : song.barlines)
    {
        const int at = song.measureStart (m);
        if (at < firstTick - kPPQ * 8 || at > lastTick + kPPQ * 8)
            continue;
        const float x = xForTick ((double) at);
        switch (type)
        {
            case Barline::Single: line (x, thin); break;
            case Barline::Double: line (x - gap, thin); line (x, thin); break;
            case Barline::Final:  line (x - thick - gap, thin); line (x - thick * 0.5f, thick); break;
            case Barline::Dashed:
                for (float y = y0; y < y0 + h; y += sp * 0.8f)
                    g.fillRect (juce::Rectangle<float> (x - thin * 0.5f, y, thin, juce::jmin (sp * 0.45f, y0 + h - y)));
                break;
            case Barline::RepeatStart:
            {
                // Todo a la izquierda de la barra, para no tapar la primera nota del compás
                const float dx = x - dotR - 1.0f;
                dots (dx); line (dx - dotR - gap, thin); line (dx - dotR - gap * 2 - thick * 0.5f, thick);
                break;
            }
            case Barline::RepeatEnd:   line (x - thick * 0.5f, thick); line (x - thick - gap, thin); dots (x - thick - gap * 2 - dotR); break;
            case Barline::RepeatBoth:
            {
                const float cx = x - thick * 0.5f - gap * 2 - dotR * 2 - 1.0f;
                line (cx, thick);
                line (cx - thick * 0.5f - gap, thin); dots (cx - thick * 0.5f - gap * 2 - dotR);
                line (cx + thick * 0.5f + gap, thin); dots (cx + thick * 0.5f + gap * 2 + dotR);
                break;
            }
        }
    }
}

void ScoreCanvas::paintClefChanges (juce::Graphics& g, int trackIndex, int firstTick, int lastTick)
{
    const auto& t = project.song.tracks[(size_t) trackIndex];
    g.setColour (colours.ink);
    for (auto& c : t.clefChanges)
    {
        const int at = project.song.measureStart (c.measure);
        if (c.measure == 0 || at < firstTick - kPPQ * 8 || at > lastTick || c.staff >= t.numStaves())
            continue;
        const auto pos = staffPos (trackIndex, c.staff, c.measure);
        const float small = sp * 0.78f;
        const auto sym = clefGlyph (c.clef);
        const float x = xForTick ((double) at) - music.width (sym, small) - sp * 0.4f
                        - (project.song.meterChanges.count (c.measure) ? timeSigWidth (project.song.timeSigAt (c.measure)) + sp * 0.6f : 0.0f);
        music.draw (g, sym, x, pos.lineY (clefLine (c.clef)), small);
    }
}

juce::Rectangle<float> ScoreCanvas::programBounds (int trackIndex, const MidiEvent& e) const
{
    const auto pos = staffPos (trackIndex, 0);
    const juce::Font f (juce::FontOptions (juce::jmax (9.0f, sp * 1.2f), juce::Font::italic));
    const auto text = programName ? programName (trackIndex, e.data1) : juce::String (e.data1);
    const float w = juce::GlyphArrangement::getStringWidth (f, text) + sp * 1.6f;
    return { xForTick (e.tick), pos.lineY (4) - sp * 1.3f - f.getHeight(), w, f.getHeight() + 2.0f };
}

juce::Rectangle<float> ScoreCanvas::tempoMarkBounds (int tick, double bpm) const
{
    const auto pos = staffPos (0, 0);
    const juce::Font f (juce::FontOptions (juce::jmax (9.0f, sp * 1.35f), juce::Font::bold));
    const float w = sp * 1.4f + juce::GlyphArrangement::getStringWidth (f, " = " + juce::String (juce::roundToInt (bpm)));
    const float h = sp * 2.6f;
    // El del principio, a la derecha del nombre de la pista (antes se montaba encima)
    const float x = tick == 0 ? juce::jmax (xForTick (0) + sp * 0.5f, labelHitArea (0).getRight() + sp * 0.8f) : xForTick (tick);
    return { x, pos.lineY (4) - sp * 1.6f - h - f.getHeight() * 0.9f, w, h };
}

void ScoreCanvas::paintTempoMarks (juce::Graphics& g, int firstTick, int lastTick)
{
    const auto& song = project.song;
    if (song.tracks.empty())
        return;
    bool anyWritten = false;
    for (auto& [t, c] : song.tempoChanges) anyWritten = anyWritten || c.written;
    const juce::Font f (juce::FontOptions (juce::jmax (9.0f, sp * 1.35f), juce::Font::bold));
    auto draw = [&] (int tick, double bpm, bool approx, juce::Colour colour)
    {
        if (tick < firstTick - kPPQ * 8 || tick > lastTick) return;
        const auto r = tempoMarkBounds (tick, bpm);
        const bool hot = ! approx && hoverTempoTick == tick;
        g.setColour (hot ? colours.hover : colour); // bajo el ratón
        // La negra (con su plica) y « = 120» (« ≈ 96» si es el de una sección de la interpretación)
        music.draw (g, glyph::noteQuarter, r.getX(), r.getBottom() - sp * 0.4f, sp * 0.9f);
        g.setFont (f);
        g.drawText ((approx ? juce::String::fromUTF8 (" \xe2\x89\x88 ") : juce::String (" = ")) + juce::String (juce::roundToInt (bpm)),
                    r.withTrimmedLeft (sp * 1.3f).withTrimmedBottom (sp * 0.1f), juce::Justification::bottomLeft, false);
    };
    if (anyWritten) // sin cambios escritos, como siempre (el tempo está en la barra)
    {
        draw (0, song.tempo, false, colours.ink);
        for (auto& [t, c] : song.tempoChanges)
            if (c.written)
                draw (t, c.bpm, false, colours.ink);
    }

    // Lo que se lee en el tempo tocado (los cambios ocultos): rit., accel., a tempo, calderones y el tempo de
    // cada sección. En cursiva y algo más suave que lo escrito, para que se distinga.
    if (! project.options.showAgogics)
        return;
    if (const auto sig = agogics::signature (song); sig != agogicsFor)
    {
        agogicsFor = sig;
        // Los leídos y guardados en la obra (mandan o representan); si no los hay, lo que se lee al vuelo
        agogicMarks = song.tempoMarks.empty() ? agogics::fromTempoMap (song) : tempoFromPlaying::shown (song);
    }
    if (agogicMarks.empty())
        return;
    const auto softRead = colours.ink.withMultipliedAlpha (0.75f);
    const juce::Font fi (juce::FontOptions (juce::jmax (12.0f, sp * 1.6f), juce::Font::italic | juce::Font::bold));
    // A la altura de los «♩ = N» (por encima de las notas agudas, en lo posible)
    const float baseline = tempoMarkBounds (kPPQ, song.tempo).getBottom() - sp * 0.1f;
    bool firstTempo = true;
    for (auto& m : agogicMarks)
    {
        const bool first = m.kind == agogics::Mark::Tempo && firstTempo;
        if (m.kind == agogics::Mark::Tempo) firstTempo = false;
        if (m.tick < firstTick - kPPQ * 8 || m.tick > lastTick) continue;
        if (m.extra && printing) continue; // los extra no son de la partitura impresa
        const float x = xForTick (m.tick);
        // Los leídos: con el color de «manda» o «solo representa», y los extra, atenuados
        const auto soft = m.id == 0 ? softRead
                                    : (printing ? colours.ink : m.showOnly ? colours.markShown : colours.markEffect).withMultipliedAlpha (m.extra ? 0.42f : 1.0f);
        switch (m.kind)
        {
            case agogics::Mark::Tempo:
            {
                // Es el resultado (lo que mide el tempo tocado), no lo que se manda: siempre, nunca, o
                // fundido al pasar el ratón por la palabra que lleva a él
                const int mode = project.options.agogicTempo;
                // (de los leídos, el primero se ve siempre: es el tempo de la obra)
                const float lin = mode >= 2 || (first && m.id != 0) ? 1.0f : mode <= 0 ? 0.0f : (agogicAlpha.count (m.tick) > 0 ? agogicAlpha.at (m.tick) : 0.0f);
                const float a = lin * lin * (3.0f - 2.0f * lin); // suave al empezar y al acabar
                if (a > 0.01f)
                    draw (m.tick, m.bpm, m.id == 0 || m.showOnly, soft.withMultipliedAlpha (a));
                break;
            }
            case agogics::Mark::Fermata:
                g.setColour (soft);
                music.draw (g, glyph::fermataAbove, x - sp * 0.2f, baseline, sp);
                break;
            default:
            {
                g.setColour (soft);
                g.setFont (fi);
                const float w = juce::GlyphArrangement::getStringWidth (fi, m.text) + 2.0f;
                g.drawText (m.text, juce::Rectangle<float> (x, baseline - fi.getHeight(), w, fi.getHeight()), juce::Justification::bottomLeft, false);
                break;
            }
        }
    }
}

juce::Rectangle<float> ScoreCanvas::agogicWordBounds (const agogics::Mark& m) const
{
    const auto& song = project.song;
    if (m.kind == agogics::Mark::Tempo)
        return tempoMarkBounds (m.tick, m.bpm);
    const float baseline = tempoMarkBounds (kPPQ, song.tempo).getBottom() - sp * 0.1f;
    const float x = xForTick (m.tick);
    if (m.kind == agogics::Mark::Fermata)
        return { x - sp * 0.2f, baseline - sp * 1.6f, sp * 2.4f, sp * 1.9f };
    const juce::Font fi (juce::FontOptions (juce::jmax (12.0f, sp * 1.6f), juce::Font::italic | juce::Font::bold));
    const float w = juce::GlyphArrangement::getStringWidth (fi, m.text) + 2.0f;
    return { x, baseline - fi.getHeight(), w, fi.getHeight() };
}

const agogics::Mark* ScoreCanvas::readTempoMarkAt (juce::Point<float> p) const
{
    if (! project.options.showAgogics)
        return nullptr;
    for (auto& m : agogicMarks)
        if (m.id != 0 && agogicWordBounds (m).expanded (4.0f).contains (p))
            return &m;
    return nullptr;
}

int ScoreCanvas::agogicTempoAt (juce::Point<float> p) const
{
    // El «♩≈» que toca enseñar: el suyo si se está sobre su sitio; sobre una palabra (rit., accel.,
    // a tempo) o un calderón, el del tempo al que lleva (el siguiente; al final, el último)
    if (project.options.agogicTempo != 1 || ! project.options.showAgogics || agogicMarks.empty())
        return -1;
    for (auto& m : agogicMarks)
        if (m.kind == agogics::Mark::Tempo && agogicWordBounds (m).expanded (4.0f).contains (p))
            return m.tick;
    for (auto& m : agogicMarks)
    {
        if (m.kind == agogics::Mark::Tempo || ! agogicWordBounds (m).expanded (4.0f).contains (p))
            continue;
        int before = -1;
        for (auto& o : agogicMarks)
            if (o.kind == agogics::Mark::Tempo)
            {
                if (o.tick >= m.tick) return o.tick;
                before = o.tick;
            }
        return before;
    }
    return -1;
}

void ScoreCanvas::hoverTargetsAt (juce::Point<float> p)
{
    // Lo que hay bajo el ratón (sin teclas): el «♩≈» de una palabra del tempo, la pista de una dinámica o
    // de un regulador. Se apunta, y se enseña si el ratón se queda ahí un momento (agogicFadeStep)
    const int tempoTick = mouseInside ? agogicTempoAt (p) : -1;
    int dynamicsTrack = -1;
    if (mouseInside && liveMods == 0 && drag == Drag::None)
        if (const auto mh = markAt (p); mh.markId != 0)
            if (const auto* m = project.findMark (mh.track, mh.markId))
                if (m->type == Mark::Type::Dynamic || m->type == Mark::Type::Crescendo || m->type == Mark::Type::Decrescendo)
                    dynamicsTrack = mh.track;
    const auto now = juce::Time::getMillisecondCounter();
    bool changed = false;
    if (tempoTick != agogicPending) { agogicPending = tempoTick; agogicPendingSince = now; changed = true; }
    if (dynamicsTrack != dynamicsPending) { dynamicsPending = dynamicsTrack; dynamicsPendingSince = now; changed = true; }
    if (changed && ! agogicFade.isTimerRunning())
    {
        agogicFadeLast = now;
        agogicFade.startTimerHz (60);
    }
}

float ScoreCanvas::dynamicsAmount (int trackIndex) const
{
    // Con Alt (cambiándola) se ve del todo y enseguida; al pasar el ratón, con su fundido
    if (showingDynamicsOf (trackIndex) || (drag == Drag::Hairpin && trackIndex == hairpinTrack && hairpinId != 0))
        return 1.0f;
    const auto it = dynamicsAlpha.find (trackIndex);
    return it != dynamicsAlpha.end() ? it->second : 0.0f;
}

void ScoreCanvas::agogicFadeStep()
{
    const auto now = juce::Time::getMillisecondCounter();
    const float dt = juce::jlimit (0.0f, 0.1f, (float) (now - agogicFadeLast) / 1000.0f);
    agogicFadeLast = now;
    // Lo que está bajo el ratón pasa a verse cuando lleva ahí el momento de espera; al irse, se empieza
    // a ir enseguida (despacio)
    if (agogicPending != agogicHotTick && (agogicPending < 0 || now - agogicPendingSince >= (juce::uint32) hoverDelayMs))
        agogicHotTick = agogicPending;
    if (dynamicsPending != dynamicsHot && (dynamicsPending < 0 || now - dynamicsPendingSince >= (juce::uint32) hoverDelayMs))
        dynamicsHot = dynamicsPending;
    bool moving = agogicPending != agogicHotTick || dynamicsPending != dynamicsHot;
    auto step = [&] (float& a, float target)
    {
        // Suave al empezar y al acabar (no a tirones)
        a = target > a ? juce::jmin (1.0f, a + dt / fadeInSeconds) : juce::jmax (0.0f, a - dt / fadeOutSeconds);
        moving = moving || ! juce::exactlyEqual (a, target);
    };
    for (auto& m : agogicMarks)
        if (m.kind == agogics::Mark::Tempo)
            step (agogicAlpha[m.tick], m.tick == agogicHotTick ? 1.0f : 0.0f);
    if (dynamicsHot >= 0)
        dynamicsAlpha.try_emplace (dynamicsHot, 0.0f);
    for (auto& [track, a] : dynamicsAlpha)
        step (a, track == dynamicsHot ? 1.0f : 0.0f);
    if (! moving)
        agogicFade.stopTimer();
    repaint();
}

int ScoreCanvas::tempoMarkAt (juce::Point<float> p) const
{
    const auto& song = project.song;
    if (song.tracks.empty()) return -1;
    for (auto& [t, c] : song.tempoChanges)
        if (c.written && tempoMarkBounds (t, c.bpm).expanded (3.0f).contains (p))
            return t;
    bool anyWritten = false;
    for (auto& [t, c] : song.tempoChanges) anyWritten = anyWritten || c.written;
    if (anyWritten && tempoMarkBounds (0, song.tempo).expanded (3.0f).contains (p))
        return 0;
    return -1;
}

void ScoreCanvas::paintProgramChanges (juce::Graphics& g, int trackIndex, int firstTick, int lastTick)
{
    const auto& t = project.song.tracks[(size_t) trackIndex];
    const juce::Font f (juce::FontOptions (juce::jmax (9.0f, sp * 1.2f), juce::Font::italic));
    g.setFont (f);
    for (auto& e : t.events)
    {
        if (e.type != MidiEvent::Type::ProgramChange || e.tick < firstTick - kPPQ * 8 || e.tick > lastTick)
            continue;
        const auto r = programBounds (trackIndex, e);
        const bool hot = hoverMark == e.id;
        g.setColour ((hot ? colours.hover : (colours.text == juce::Colours::black ? juce::Colour (0xff3a5a80) : colours.text)).withAlpha (hot ? 0.14f : 0.08f));
        g.fillRoundedRectangle (r, 3.0f);
        g.setColour (hot ? colours.hover : (colours.text == juce::Colours::black ? juce::Colour (0xff3a5a80) : colours.text));
        // Banderita de "cambio de instrumento" y el nombre
        g.fillRect (juce::Rectangle<float> (r.getX(), r.getY(), 1.5f, r.getHeight() + sp * 1.2f));
        g.drawText (programName ? programName (trackIndex, e.data1) : juce::String (e.data1), r.withTrimmedLeft (sp * 0.8f),
                    juce::Justification::centredLeft, false);
    }
}

ScoreCanvas::MarkHit ScoreCanvas::programAt (juce::Point<float> p) const
{
    const int ti = trackAtY ((int) p.y);
    if (ti < 0)
        return {};
    for (auto& e : project.song.tracks[(size_t) ti].events)
        if (e.type == MidiEvent::Type::ProgramChange && programBounds (ti, e).expanded (2.0f).contains (p))
            return { ti, e.id };
    return {};
}

void ScoreCanvas::paintMeterChanges (juce::Graphics& g, int trackIndex, int firstTick, int lastTick)
{
    const auto& song = project.song;
    const auto& t = song.tracks[(size_t) trackIndex];
    g.setColour (colours.ink);
    for (auto& [m, ts] : song.meterChanges)
    {
        const int at = song.measureStart (m);
        if (at < firstTick - kPPQ * 8 || at > lastTick)
            continue;
        const float x = xForTick ((double) at) - timeSigWidth (ts) - sp * 0.4f;
        for (int staff = 0; staff < t.numStaves(); ++staff)
            paintTimeSig (g, staffPos (trackIndex, staff, m), ts, x);
    }
}

ScoreCanvas::PartHit ScoreCanvas::partAt (juce::Point<float> p) const
{
    const int ti = trackAtY ((int) p.y);
    if (ti < 0 || labelHitArea (ti).contains (p))
        return {};
    const auto& song = project.song;
    const auto& t = song.tracks[(size_t) ti];
    const int staff = staffAtY (ti, p.y);
    const auto pos = staffPos (ti, staff);
    if (p.y < pos.lineY (4) - sp * 2.5f || p.y > pos.bottomY + sp * 2.5f)
        return {};
    auto timePart = [&] { return p.y < pos.lineY (2) ? Part::TimeNum : Part::TimeDen; };

    // Cabecera (clave, armadura y compás del principio de lo que se ve)
    if (p.x < (float) clefZoneWidth())
    {
        const auto h = headerLayout();
        const int m = measureOf (scrollTick);
        if (p.x < h.keyX)  return { Part::Clef, ti, staff, m, true };
        if (p.x < h.timeX) return t.percussion != 0 ? PartHit {} : PartHit { Part::Key, ti, staff, m, true };
        return { timePart(), ti, staff, m, true };
    }

    // Cambios a mitad de la partitura (se dibujan justo antes de su barra)
    const int m = song.nearestBarline ((int) std::lround (tickForX (p.x)));
    if (m <= 0)
        return {};
    const float barX = xForTick ((double) song.measureStart (m));
    float left = barX;
    if (song.meterChanges.count (m))
    {
        left = barX - timeSigWidth (song.timeSigAt (m)) - sp * 0.4f;
        if (p.x >= left - 2.0f && p.x <= barX + 1.0f)
            return { timePart(), ti, staff, m };
    }
    if (t.clefFor (staff, m) != t.clefFor (staff, m - 1))
    {
        const float w = music.width (clefGlyph (t.clefFor (staff, m)), sp * 0.78f);
        if (p.x >= left - w - sp * 0.6f && p.x < left)
            return { Part::Clef, ti, staff, m };
    }
    return {};
}

float ScoreCanvas::marksBaseline (int trackIndex) const
{
    const auto& t = project.song.tracks[(size_t) trackIndex];
    // Gran pentagrama: entre los dos pentagramas (como en las partituras de piano); si no, debajo
    if (t.numStaves() == 2)
        return staffPos (trackIndex, 0).bottomY + (float) grandGap * 0.5f + sp * 0.7f;
    return staffPos (trackIndex, 0).bottomY + sp * 3.0f + lyricBand (t);
}

juce::Rectangle<float> ScoreCanvas::markBounds (int trackIndex, const Mark& m) const
{
    // Las extra (leídas de lo tocado; una partitura impresa no las llevaría), si no se ven, no están
    if (m.extra && project.song.reading.show == 0)
        return {};
    const auto& t = project.song.tracks[(size_t) trackIndex];
    const float x = xForTick (m.tick);
    const float base = marksBaseline (trackIndex);
    switch (m.type)
    {
        case Mark::Type::Dynamic:
        {
            const float w = music.width (glyph::dynamics[juce::jlimit (0, kNumDynamics - 1, m.value)], sp);
            return { x, base - sp * 1.6f, juce::jmax (w, sp), sp * 2.0f };
        }
        case Mark::Type::Crescendo:
        case Mark::Type::Decrescendo:
        {
            // Si empieza donde una dinámica («pp<»), después de ella; si acaba en una, antes
            float x0 = x, x1 = xForTick (m.tick + m.value);
            for (auto& o : t.marks)
                if (o.type == Mark::Type::Dynamic)
                {
                    if (o.tick == m.tick)
                        x0 = juce::jmax (x0, x + music.width (glyph::dynamics[juce::jlimit (0, kNumDynamics - 1, o.value)], sp) + sp * 0.4f);
                    else if (o.tick == m.tick + m.value)
                        x1 = juce::jmin (x1, xForTick (o.tick) - sp * 0.4f);
                }
            return { x0, base - sp * 1.5f, juce::jmax (sp, x1 - x0), sp * 1.6f };
        }
        case Mark::Type::Slur:
        {
            // Ligadura de expresión: un arco por encima de las notas que abarca (pentagrama de arriba)
            const float headW = music.width (glyph::headBlack, sp);
            const auto pos = staffPos (trackIndex, 0, measureOf (m.tick));
            float top = pos.lineY (4) - sp * 0.6f;
            for (auto& n : t.notes)
                if (n.start >= m.tick && n.start <= m.tick + m.value && t.staffForPitch (n.pitch) == 0)
                    top = juce::jmin (top, pos.yForStep (displayStep (t, n)) - sp * (n.length < kPPQ * 4 ? 4.0f : 1.4f));
            const float x1 = x + headW * 0.5f, x2 = xForTick (m.tick + m.value) + headW * 0.5f;
            return { x1, top - sp * 1.2f, juce::jmax (sp, x2 - x1), sp * 1.4f };
        }
        case Mark::Type::PedalDown:
        case Mark::Type::PedalUp:
        {
            const float y = staffPos (trackIndex, t.numStaves() - 1).bottomY + sp * 4.6f;
            const auto sym = m.type == Mark::Type::PedalDown ? glyph::pedalDown : glyph::pedalUp;
            return { x, y - sp * 1.8f, juce::jmax (music.width (sym, sp), sp), sp * 2.2f };
        }
    }
    return {};
}

void ScoreCanvas::paintMarks (juce::Graphics& g, int trackIndex, int firstTick, int lastTick)
{
    const auto& t = project.song.tracks[(size_t) trackIndex];
    for (auto& m : t.marks)
    {
        const int end = m.tick + (m.spans() ? m.value : 0);
        if (end < firstTick - kPPQ * 4 || m.tick > lastTick)
            continue;
        if (m.extra && (printing || project.song.reading.show == 0))
            continue; // (impresa, como una partitura de verdad: sin las extra)
        const auto r = markBounds (trackIndex, m);
        // Dinámicas y reguladores: los que mandan y los que solo representan lo leído, cada uno con su
        // color y su grosor (del tema)
        const bool dynamicKind = m.type == Mark::Type::Dynamic || m.type == Mark::Type::Crescendo || m.type == Mark::Type::Decrescendo;
        const float weight = ! dynamicKind ? 1.0f : m.showOnly ? colours.markShownWeight : colours.markEffectWeight;
        // (bajo el ratón, seleccionado o como sea: los mismos tres estados que las notas)
        g.setColour ((hoverMark == m.id ? colours.hover : project.selection.count (m.id) > 0 ? colours.accent
                      : ! dynamicKind || printing ? colours.ink : m.showOnly ? colours.markShown : colours.markEffect)
                         .withMultipliedAlpha (m.extra ? 0.42f : 1.0f)); // (las extra, atenuadas)
        switch (m.type)
        {
            case Mark::Type::Dynamic:
                music.drawBold (g, glyph::dynamics[juce::jlimit (0, kNumDynamics - 1, m.value)], r.getX(), r.getBottom() - sp * 0.4f, sp,
                                (weight - 1.0f) * sp * 0.12f);
                break;
            case Mark::Type::Crescendo:
            case Mark::Type::Decrescendo:
            {
                // Regulador: < (crescendo) o > (diminuendo)
                const bool cresc = m.type == Mark::Type::Crescendo;
                const float yc = r.getCentreY(), open = sp * 0.75f;
                const float xa = r.getX(), xb = r.getRight();
                const float narrowX = cresc ? xa : xb, wideX = cresc ? xb : xa;
                g.drawLine (narrowX, yc, wideX, yc - open, sp * 0.13f * weight);
                g.drawLine (narrowX, yc, wideX, yc + open, sp * 0.13f * weight);
                break;
            }
            case Mark::Type::PedalDown:
            case Mark::Type::PedalUp:
                music.draw (g, m.type == Mark::Type::PedalDown ? glyph::pedalDown : glyph::pedalUp, r.getX(), r.getBottom() - sp * 0.4f, sp);
                break;
            case Mark::Type::Slur:
            {
                // Más gruesa en el medio, fina en las puntas
                const float x1 = r.getX(), x2 = r.getRight(), yb = r.getBottom(), h = r.getHeight();
                juce::Path arc;
                arc.startNewSubPath (x1, yb);
                arc.cubicTo (x1 + (x2 - x1) * 0.2f, yb - h, x1 + (x2 - x1) * 0.8f, yb - h, x2, yb);
                arc.cubicTo (x1 + (x2 - x1) * 0.8f, yb - h + sp * 0.2f, x1 + (x2 - x1) * 0.2f, yb - h + sp * 0.2f, x1, yb);
                g.fillPath (arc);
                break;
            }
        }
    }
}

ScoreCanvas::MarkHit ScoreCanvas::markAt (juce::Point<float> p) const
{
    const int ti = trackAtY ((int) p.y);
    if (ti < 0)
        return {};
    const auto& t = project.song.tracks[(size_t) ti];
    // Primero las dinámicas: un regulador que empieza en el mismo sitio que una (pp<) la tapaba
    for (int pass = 0; pass < 2; ++pass)
        for (auto it = t.marks.rbegin(); it != t.marks.rend(); ++it)
            if ((it->type == Mark::Type::Dynamic) == (pass == 0) && markBounds (ti, *it).expanded (3.0f).contains (p))
                return { ti, it->id };
    return {};
}

void ScoreCanvas::paintTrackLabel (juce::Graphics& g, int trackIndex)
{
    const auto& t = project.song.tracks[(size_t) trackIndex];
    juce::String label;
    if (printing)
    {
        g.setColour (colours.text);
        g.setFont (juce::FontOptions (sp * 1.5f, juce::Font::plain));
        const auto pos = staffPos (trackIndex, 0);
        g.drawText (t.name, juce::Rectangle<float> (6.0f, pos.lineY (4) - sp * 4.6f, 300.0f, sp * 1.8f), juce::Justification::bottomLeft, true);
        return;
    }
    if (t.hasColour())
    {
        // Franja del color de la pista junto al nombre y a lo largo de sus pentagramas
        const auto top = labelArea (trackIndex);
        const auto bottom = staffPos (trackIndex, t.numStaves() - 1);
        g.setColour (juce::Colour (t.colour));
        g.fillRoundedRectangle (juce::Rectangle<float> (2.0f, top.getY() + 2.0f, 4.0f, bottom.lineY (0) - top.getY() - 2.0f), 2.5f);
    }
    label << (trackIndex + 1) << " - " << t.name;
    g.setColour (trackIndex == project.currentTrack ? colours.accent : colours.text);
    g.setFont (juce::FontOptions (14.0f, trackIndex == project.currentTrack ? juce::Font::bold : juce::Font::plain));
    g.drawText (label, labelArea (trackIndex), juce::Justification::centredLeft, true);
}

void ScoreCanvas::paintMeasureSelection (juce::Graphics& g)
{
    if (! project.measures.active())
        return;

    const float x1 = juce::jmax ((float) clefZoneWidth(), xForTick ((double) project.song.measureStart (project.measures.from)));
    const float x2 = xForTick ((double) project.song.measureStart (project.measures.to + 1));
    if (x2 <= x1)
        return;

    for (int i = 0; i < (int) project.song.tracks.size(); ++i)
    {
        const auto& t = project.song.tracks[(size_t) i];
        if (! project.measures.includes (t.id))
            continue;
        const auto top = staffPos (i, 0);
        const auto bottom = staffPos (i, t.numStaves() - 1);
        const juce::Rectangle<float> r (x1, top.lineY (4) - 1.5f * sp, x2 - x1, bottom.bottomY - top.lineY (4) + 3.0f * sp);
        g.setColour (colours.cut);
        g.fillRect (r);
        g.setColour (colours.accent.withAlpha (0.6f));
        g.drawRect (r, 1.0f);
    }
}

void ScoreCanvas::paintHeaderZone (juce::Graphics& g, int trackIndex)
{
    const auto& song = project.song;
    const auto& t = song.tracks[(size_t) trackIndex];

    if (t.numStaves() == 2)
    {
        g.setColour (colours.line);
        const auto a = staffPos (trackIndex, 0), b = staffPos (trackIndex, 1);
        g.fillRect (juce::Rectangle<float> (6.0f, a.lineY (4), 1.5f, b.bottomY - a.lineY (4)));
    }

    g.setColour (colours.ink);
    const auto h = headerLayout();
    const auto ts = song.timeSigAt (measureOf (scrollTick));
    for (int staff = 0; staff < t.numStaves(); ++staff)
    {
        const auto pos = staffPos (trackIndex, staff);
        music.draw (g, clefGlyph (pos.clef), h.clefX, pos.lineY (clefLine (pos.clef)), sp);
        paintKeySignature (g, pos, h.keyX, h.keyStep);
        paintTimeSig (g, pos, ts, h.timeX);
    }
}

void ScoreCanvas::paintKeySignature (juce::Graphics& g, const StaffPos& pos, float x, float step)
{
    // Posiciones de los sostenidos y bemoles en clave de sol; las demás claves se desplazan
    static const int sharpSteps[7] = { 38, 35, 39, 36, 33, 37, 34 };
    static const int flatSteps[7]  = { 34, 37, 33, 36, 32, 35, 31 };
    const int fifths = isPercussion (pos.clef) ? 0 : project.song.keyFifths; // (la percusión no lleva)
    for (int k = 0; k < std::abs (fifths); ++k)
    {
        int st = fifths > 0 ? sharpSteps[k] : flatSteps[k];
        switch (pos.clef)
        {
            case Clef::Bass: case Clef::Bass8va: case Clef::Bass8vb: st -= 14; break;
            case Clef::Alto:  st -= 7; break;
            case Clef::Tenor: st -= 7; if (fifths > 0 && st > pos.bottomStep + 8) st -= 7; break;
            default: break;
        }
        music.draw (g, fifths > 0 ? glyph::sharp : glyph::flat, x + (float) k * step, pos.yForStep (st), sp);
    }
}

void ScoreCanvas::paintTimeSig (juce::Graphics& g, const StaffPos& pos, TimeSig ts, float x)
{
    auto drawNumber = [&] (int value, float baseline)
    {
        float cx = x;
        for (auto c : juce::String (value))
        {
            const auto sym = (juce::juce_wchar) (glyph::timeSig0 + (c - '0'));
            music.draw (g, sym, cx, baseline, sp);
            cx += music.width (sym, sp);
        }
    };
    drawNumber (ts.num, pos.lineY (3));
    drawNumber (ts.den, pos.lineY (1));
}

float ScoreCanvas::timeSigWidth (TimeSig ts) const
{
    auto w = [this] (int v)
    {
        float total = 0;
        for (auto c : juce::String (v))
            total += music.width ((juce::juce_wchar) (glyph::timeSig0 + (c - '0')), sp);
        return total;
    };
    return juce::jmax (w (ts.num), w (ts.den));
}

void ScoreCanvas::paintLedgerLines (juce::Graphics& g, const StaffPos& pos, float x, float width, int step)
{
    const int rel = step - pos.bottomStep;
    for (int r = 10; r <= rel; r += 2)
        g.fillRect (juce::Rectangle<float> (x - sp * 0.35f, pos.yForStep (pos.bottomStep + r) - 0.6f, width + sp * 0.7f, 1.1f));
    for (int r = -2; r >= rel; r -= 2)
        g.fillRect (juce::Rectangle<float> (x - sp * 0.35f, pos.yForStep (pos.bottomStep + r) - 0.6f, width + sp * 0.7f, 1.1f));
}

void ScoreCanvas::paintRests (juce::Graphics& g, const StaffPos& pos, const std::vector<const Note*>& notes,
                              int firstTick, int lastTick)
{
    const auto& song = project.song;
    const int firstM = song.measureAt (firstTick);
    const int lastM = juce::jmin (song.measureAt (lastTick), endMeasure() - 1);
    if (lastM < firstM)
        return;

    int coveredUntil = 0;
    size_t idx = 0;
    while (idx < notes.size() && notes[idx]->start < song.measureStart (firstM))
        coveredUntil = std::max (coveredUntil, notes[idx++]->end());

    g.setColour (colours.rest);

    auto drawRest = [&] (int tick, int length, bool wholeMeasure, int measureStart)
    {
        if (wholeMeasure)
        {
            const float w = music.width (glyph::restWhole, sp);
            const float x = (xForTick (measureStart) + xForTick (measureStart + length)) * 0.5f - w * 0.5f;
            music.draw (g, glyph::restWhole, x, pos.lineY (pos.oneLine() ? 2 : 3), sp);
            return;
        }
        const auto gl = glyphFor (length);
        music.draw (g, glyph::rests[(int) gl.dur], xForTick (tick), gl.dur == Dur::Whole && ! pos.oneLine() ? pos.lineY (3) : pos.lineY (2), sp);
    };

    std::vector<std::pair<int, int>> pieces;
    for (int m = firstM; m <= lastM; ++m)
    {
        const int mStart = song.measureStart (m), mEnd = song.measureStart (m + 1);
        int cursor = juce::jlimit (mStart, mEnd, coveredUntil);
        bool any = coveredUntil > mStart;

        while (idx < notes.size() && notes[idx]->start < mEnd)
        {
            const auto* n = notes[idx++];
            if (n->start > cursor)
            {
                pieces.clear();
                splitIntoRests (cursor, n->start, mStart, pieces);
                for (auto& [t, len] : pieces)
                    drawRest (t, len, false, mStart);
            }
            cursor = juce::jlimit (mStart, mEnd, std::max (cursor, n->end()));
            coveredUntil = std::max (coveredUntil, n->end());
            any = true;
        }

        if (! any)
            drawRest (mStart, mEnd - mStart, true, mStart);
        else if (cursor < mEnd)
        {
            pieces.clear();
            splitIntoRests (cursor, mEnd, mStart, pieces);
            for (auto& [t, len] : pieces)
                drawRest (t, len, false, mStart);
        }
    }
}

void ScoreCanvas::paintStaffMusic (juce::Graphics& g, int trackIndex, int staff, int firstTick, int lastTick, double playhead,
                                   const StaffPos& pos)
{
    const auto& song = project.song;
    const auto& t = song.tracks[(size_t) trackIndex];
    const int fifths = song.keyFifths;
    auto measureBounds = [&song] (int tick)
    {
        const int m = song.measureAt (tick);
        return std::make_pair (song.measureStart (m), song.measureStart (m + 1));
    };

    // Percusión: cada golpe con su cabeza y su figura (la que cabe hasta el siguiente), en dos voces
    const bool drums = t.percussion != 0;
    std::vector<percussion::Written> written;
    std::vector<const Note*> notes;
    if (drums)
    {
        written = percussion::write (song, t, drumStaff (t), firstTick - kPPQ * 16, lastTick + kPPQ * 8);
        const auto sounding = percussion::forRests (song, written);
        for (auto& n : sounding) notes.push_back (&n);
        paintRests (g, pos, notes, firstTick, lastTick);
        notes.clear();
        for (auto& w : written) notes.push_back (&w.note);
    }
    else
    {
        for (auto& n : t.notes)
            if (t.staffForPitch (n.pitch) == staff)
                notes.push_back (&n);
        paintRests (g, pos, notes, firstTick, lastTick);
    }

    // Cada nota se divide en figuras dibujables (ligadas si hace falta).
    struct Piece
    {
        const Note* note;
        Segment seg;
        bool first, last;
        Spelled spelled;
        int step;
        const percussion::Written* drum = nullptr;
        int voice() const noexcept { return drum != nullptr && drum->look.feet ? 0 : 1; } // (los pies, antes)
    };
    std::vector<Piece> pieces;
    std::vector<Segment> segs;
    const int scanFrom = song.measureStart (song.measureAt (firstTick));

    for (auto& w : written)
    {
        if (w.note.end() < scanFrom || w.note.start > lastTick)
            continue;
        if (w.split) splitForDisplay (w.note.start, w.note.length, measureBounds, segs);
        else         segs.assign (1, { w.note.start, w.note.length, w.glyph });
        for (size_t k = 0; k < segs.size(); ++k)
            if (segs[k].start + segs[k].length >= scanFrom && segs[k].start <= lastTick)
                pieces.push_back ({ &w.note, segs[k], k == 0, k + 1 == segs.size(), {}, pos.bottomStep + w.step, &w });
    }
    for (auto* n : notes)
    {
        if (drums || n->end() < scanFrom || n->start > lastTick)
            continue;
        const auto sp1 = spell (n->pitch + pos.offset, fifths, n->spelling);
        splitForDisplay (n->start, n->length, measureBounds, segs);
        for (size_t k = 0; k < segs.size(); ++k)
            if (segs[k].start + segs[k].length >= scanFrom && segs[k].start <= lastTick)
                pieces.push_back ({ n, segs[k], k == 0, k + 1 == segs.size(), sp1, sp1.step() });
    }
    std::stable_sort (pieces.begin(), pieces.end(), [] (const Piece& a, const Piece& b)
    {
        return a.seg.start != b.seg.start ? a.seg.start < b.seg.start
             : a.voice() != b.voice() ? a.voice() < b.voice() : a.step < b.step;
    });

    const float headW = music.width (glyph::headBlack, sp);
    const float stemW = sp * 0.12f;

    // Bajo el ratón, una franja suave con todo lo que dura la nota: se ve dónde empieza aunque su
    // cabeza quede tapada por otras, y hasta dónde llega
    if (hoverNote != 0 && drag == Drag::None)
        for (auto* n : notes)
            if (n->id == hoverNote)
            {
                const float y = pos.yForStep (displayStep (t, *n));
                const float x0 = xForTick (n->start) - sp * 0.3f, x1 = xForTick (n->end());
                g.setColour (colours.hover.withAlpha (0.13f));
                g.fillRoundedRectangle (x0, y - sp * 0.6f, juce::jmax (headW, x1 - x0), sp * 1.2f, sp * 0.5f);
                break;
            }

    std::map<int, int> accidentals;
    int currentMeasure = -1;

    struct Head
    {
        const Piece* piece;
        float y;
        int accidental;
        bool displaced;
    };

    struct TieStart { float x, y; bool above; };
    std::map<uint32_t, TieStart> openTies;

    // La cabeza de la nota bajo el ratón se vuelve a pintar al final, encima de todo (con un borde
    // del color del papel), para que se vea aunque otras notas o una clave la tapen
    struct OnTop { juce::juce_wchar head = 0; float x = 0, y = 0, w = 0; bool dotted = false, onLine = false; };
    OnTop onTop;

    size_t i = 0;
    while (i < pieces.size())
    {
        const int start = pieces[i].seg.start;
        const int measure = song.measureAt (start);
        if (measure != currentMeasure)
        {
            accidentals.clear();
            currentMeasure = measure;
        }

        std::vector<Head> heads;
        const int voice = pieces[i].voice();
        for (; i < pieces.size() && pieces[i].seg.start == start && pieces[i].voice() == voice; ++i)
        {
            const auto& p = pieces[i];
            Head h { &p, pos.yForStep (p.step), 0, false };
            if (drums) { heads.push_back (h); continue; }
            auto found = accidentals.find (p.step);
            const int inForce = found != accidentals.end() ? found->second : keyAlter (fifths, p.spelled.letter);
            if (p.spelled.alter != inForce)
            {
                if (p.first) // una nota ligada no repite la alteración
                    h.accidental = p.spelled.alter == 0 ? 9 : p.spelled.alter; // 9 = becuadro
                accidentals[p.step] = p.spelled.alter;
            }
            heads.push_back (h);
        }

        // La plica y el corchete los decide la figura más corta del acorde
        Glyph gl = heads.front().piece->seg.glyph;
        for (auto& h : heads)
            if ((int) h.piece->seg.glyph.dur > (int) gl.dur)
                gl = h.piece->seg.glyph;

        double average = 0;
        for (auto& h : heads) average += h.piece->step - pos.bottomStep;
        average /= (double) heads.size();
        const bool stemUp = drums ? voice == 1 : average < 4.0;
        const int second = drums ? 0 : 1; // (en la percusión, dos cabezas en el mismo sitio también se apartan)
        auto close = [second] (int distance) { return distance >= second && distance <= 1; };

        if (stemUp)
        {
            for (size_t k = 1; k < heads.size(); ++k)
                if (close (heads[k].piece->step - heads[k - 1].piece->step) && ! heads[k - 1].displaced)
                    heads[k].displaced = true;
        }
        else
        {
            for (size_t k = heads.size() - 1; k-- > 0;)
                if (close (heads[k + 1].piece->step - heads[k].piece->step) && ! heads[k + 1].displaced)
                    heads[k].displaced = true;
        }

        const float x = xForTick (start);
        const bool anyLeft = ! stemUp && std::any_of (heads.begin(), heads.end(), [] (const Head& h) { return h.displaced; });

        // Con la combinación de la fuerza pulsada (Mayús), cada nota se ve más transparente cuanto más suave
        // suena (su fuerza, con las dinámicas y los reguladores); con la de la dinámica (Alt) sobre una
        // dinámica o un regulador, igual
        const bool velocityView = showingVelocity();
        const float dynamicsLin = velocityView ? 0.0f : dynamicsAmount (trackIndex);
        const float dynamicsMix = dynamicsLin * dynamicsLin * (3.0f - 2.0f * dynamicsLin); // suave al empezar y al acabar
        const bool dynamicsView = dynamicsMix > 0.001f;
        auto colourFor = [&] (const Note* n)
        {
            auto c = colours.ink;
            if ((n->id == hoverNote && drag == Drag::None)
                || (remote.visible && remote.track == trackIndex && n->start == remote.hoverStart && n->pitch == remote.hoverPitch))
                c = colours.hover; // bajo el ratón (el mío o el de quien miro)
            else if (project.selection.count (n->id) > 0)
                c = colours.accent;
            else if (playhead >= 0 && n->start <= playhead && playhead < n->start + n->soundingLength())
                c = colours.sounding; // "tipo karaoke"
            if (velocityView)
                c = c.withMultipliedAlpha (0.12f + 0.88f * (float) soundingVelocity (trackIndex, *n) / 127.0f);
            else if (dynamicsView)
            {
                const float full = 0.12f + 0.88f * (float) soundingVelocity (trackIndex, *n) / 127.0f;
                c = c.withMultipliedAlpha (1.0f - dynamicsMix * (1.0f - full));
            }
            return c;
        };

        int column = 0;
        int previousAccStep = -1000;
        for (auto it = heads.rbegin(); it != heads.rend(); ++it)
        {
            auto& h = *it;
            const auto* n = h.piece->note;
            const auto hg = h.piece->seg.glyph;
            const auto* drum = h.piece->drum;
            const auto head = drum != nullptr ? percussion::headGlyph (drum->look.head, hg.dur)
                            : hg.dur == Dur::Whole ? glyph::headWhole : (hg.dur == Dur::Half ? glyph::headHalf : glyph::headBlack);
            const float w = drum != nullptr ? music.width (head, sp) : hg.dur == Dur::Whole ? music.width (glyph::headWhole, sp) : headW;
            // (las cabezas de percusión no son todas igual de anchas: pegadas a su plica)
            const float hx = x + (h.displaced ? (stemUp ? headW : -headW) : 0.0f) + (drum != nullptr && stemUp && w < headW ? headW - w : 0.0f);

            g.setColour (colours.line);
            if (! pos.oneLine())
                paintLedgerLines (g, pos, hx, w, h.piece->step);

            g.setColour (colourFor (n));
            if (h.accidental != 0)
            {
                column = (previousAccStep - h.piece->step < 6) ? column + 1 : 0;
                previousAccStep = h.piece->step;
                const auto sym = h.accidental == 9  ? glyph::natural
                               : h.accidental == 2  ? glyph::doubleSharp
                               : h.accidental == -2 ? glyph::doubleFlat
                               : (h.accidental > 0 ? glyph::sharp : glyph::flat);
                const float ax = x - (anyLeft ? headW : 0.0f) - music.width (sym, sp) - sp * 0.3f - column * sp * 1.1f;
                music.draw (g, sym, ax, h.y, sp);
            }

            music.draw (g, head, hx, h.y, sp);
            if (n->id == hoverNote && drag == Drag::None && h.piece->first)
                onTop = { head, hx, h.y, w, hg.dotted, ((h.piece->step - pos.bottomStep) % 2) == 0 };

            if (hg.dotted)
            {
                const bool onLine = ((h.piece->step - pos.bottomStep) % 2) == 0;
                music.draw (g, glyph::dot, hx + w + sp * 0.35f, h.y - (onLine ? sp * 0.5f : 0.0f), sp);
            }

            // Ligadura de prolongación desde el trozo anterior
            if (auto tie = openTies.find (n->id); tie != openTies.end())
            {
                const float x1 = tie->second.x, x2 = hx - 1.0f;
                const float dir = tie->second.above ? -1.0f : 1.0f;
                const float y0 = h.y + dir * sp * 0.6f;
                juce::Path arc;
                arc.startNewSubPath (x1, y0);
                arc.cubicTo (x1 + (x2 - x1) * 0.25f, y0 + dir * sp * 0.9f, x1 + (x2 - x1) * 0.75f, y0 + dir * sp * 0.9f, x2, y0);
                arc.cubicTo (x1 + (x2 - x1) * 0.75f, y0 + dir * sp * 0.6f, x1 + (x2 - x1) * 0.25f, y0 + dir * sp * 0.6f, x1, y0);
                g.fillPath (arc);
                openTies.erase (tie);
            }
            if (! h.piece->last)
                openTies[n->id] = { hx + w + 1.0f, h.y, ! stemUp };

            // Glissando: línea hasta la nota siguiente (si está en este pentagrama)
            if (n->gliss && h.piece->last)
                if (const auto* target = t.glissTarget (*n); target != nullptr && t.staffForPitch (target->pitch) == staff)
                {
                    const float x2 = xForTick (target->start) - sp * 0.5f;
                    const float y2 = pos.yForStep (displayStep (t, *target));
                    const float x1 = hx + w + sp * 0.35f;
                    if (x2 > x1)
                        g.drawLine (x1, h.y, x2, y2, juce::jmax (1.0f, sp * 0.14f));
                }
        }

        // Plica y corchete
        const bool allSelected = std::all_of (heads.begin(), heads.end(),
                                              [this] (const Head& h) { return project.selection.count (h.piece->note->id) > 0; });
        const bool stemHovered = std::any_of (heads.begin(), heads.end(),
                                              [this] (const Head& h) { return h.piece->note->id == hoverNote; }) && drag == Drag::None;
        g.setColour (stemHovered ? colours.hover : allSelected ? colours.accent : colourFor (heads.front().piece->note));
        const float lowY = heads.front().y, highY = heads.back().y;
        const float middle = pos.lineY (2);
        // Dónde agarra la plica cada cabeza (el aspa, en la esquina del lado de la plica)
        auto grip = [stemUp] (const Head& h)
        {
            switch (h.piece->drum != nullptr ? h.piece->drum->look.head : percussion::Normal)
            {
                case percussion::Cross: case percussion::Square: return 0.45f;
                case percussion::CircleCross: case percussion::Diamond: return 0.05f;
                case percussion::TriangleUp:   return stemUp ? -0.45f : 0.45f;
                case percussion::TriangleDown: return stemUp ? 0.45f : -0.45f;
                default: return 0.15f;
            }
        };
        const float stemLength = drums ? 3.1f : 3.5f;
        // (la percusión no estira la plica hasta la línea de en medio: hay dos voces)
        const float stemTop = drums ? highY - stemLength * sp : juce::jmin (highY - stemLength * sp, middle);
        const float stemBottom = drums ? lowY + stemLength * sp : juce::jmax (lowY + stemLength * sp, middle);

        if (gl.dur != Dur::Whole)
        {
            const auto d = (int) gl.dur;
            if (stemUp)
            {
                const float sx = x + headW - stemW;
                const float topY = stemTop;
                g.fillRect (juce::Rectangle<float> (sx, topY, stemW, lowY - topY - sp * grip (heads.front())));
                if (glyph::flagsUp[d] != 0) music.draw (g, glyph::flagsUp[d], sx, topY, sp);
            }
            else
            {
                const float sx = x;
                const float bottomY = stemBottom;
                g.fillRect (juce::Rectangle<float> (sx, highY + sp * grip (heads.back()), stemW, bottomY - highY - sp * grip (heads.back())));
                if (glyph::flagsDown[d] != 0) music.draw (g, glyph::flagsDown[d], sx, bottomY, sp);
            }
        }

        if (gl.triplet)
        {
            const float y = stemUp ? stemTop - sp * 0.6f : drums ? stemBottom + sp * 1.5f : highY - sp * 1.6f;
            music.draw (g, glyph::tuplet3, x + headW * 0.2f, y, sp * 0.8f);
        }

        // Percusión: el charles abierto «o» y cerrado «+» (o apagado), y los acentos, por fuera de la plica
        float outside = stemUp ? (gl.dur == Dur::Whole ? highY - sp * 0.7f : stemTop) : (gl.dur == Dur::Whole ? lowY + sp * 0.7f : stemBottom);
        if (gl.triplet && drums) outside += stemUp ? -sp * 1.5f : sp * 1.5f;
        for (auto& h : heads)
            if (h.piece->drum != nullptr && h.piece->first && h.piece->drum->sign != percussion::Sign::None)
            {
                const float r = sp * 0.42f, cx = x + headW * 0.5f + (stemUp ? headW * 0.35f : -headW * 0.35f);
                outside += stemUp ? -sp * 0.75f : sp * 0.75f;
                const float line = juce::jmax (1.0f, sp * 0.14f);
                if (h.piece->drum->sign == percussion::Sign::Open)
                    g.drawEllipse (juce::Rectangle<float> (r * 2.0f, r * 2.0f).withCentre ({ cx, outside }), line);
                else
                {
                    g.fillRect (juce::Rectangle<float> (r * 2.0f, line).withCentre ({ cx, outside }));
                    g.fillRect (juce::Rectangle<float> (line, r * 2.0f).withCentre ({ cx, outside }));
                }
                outside += stemUp ? -sp * 0.45f : sp * 0.45f;
                break; // (uno por golpe)
            }

        // Articulaciones: junto a la cabeza, del lado contrario a la plica (solo en el primer trozo de la nota)
        int artFlags = 0;
        for (auto& h : heads)
            if (h.piece->first)
                artFlags |= h.piece->note->articulation;
        if (artFlags != 0)
        {
            const bool below = drums ? ! stemUp : stemUp;
            std::vector<juce::juce_wchar> syms; // de la cabeza hacia fuera
            const bool stacc = (artFlags & art::Staccato) != 0, ten = (artFlags & art::Tenuto) != 0;
            if (stacc && ten)                              syms.push_back (below ? glyph::portatoBelow : glyph::portatoAbove);
            else if (stacc)                                syms.push_back (below ? glyph::staccatoBelow : glyph::staccatoAbove);
            else if (ten)                                  syms.push_back (below ? glyph::tenutoBelow : glyph::tenutoAbove);
            if ((artFlags & art::Staccatissimo) != 0)      syms.push_back (below ? glyph::staccatissimoBelow : glyph::staccatissimoAbove);
            if ((artFlags & art::Accent) != 0)             syms.push_back (below ? glyph::accentBelow : glyph::accentAbove);
            if ((artFlags & art::Marcato) != 0)            syms.push_back (below ? glyph::marcatoBelow : glyph::marcatoAbove);
            float y = drums ? outside + (below ? sp * 0.8f : -sp * 0.8f) : below ? lowY + sp * 1.25f : highY - sp * 1.25f;
            for (auto sym : syms)
            {
                // Dentro del pentagrama, en el centro de un espacio (no sobre una línea)
                if (! drums && y > pos.lineY (4) - sp * 0.2f && y < pos.bottomY + sp * 0.2f)
                {
                    const float spaces = (pos.bottomY - y) / sp;
                    y = pos.bottomY - (std::floor (spaces) + 0.5f) * sp;
                }
                const auto area = juce::Rectangle<float> (sp * 2.4f, sp * 2.0f).withCentre ({ x + headW * 0.5f, y });
                music.drawCentred (g, sym, area, sp);
                y += below ? sp * 1.1f : -sp * 1.1f;
            }
        }
    }

    if (onTop.head != 0)
    {
        g.setColour (paperColour.withAlpha (0.85f));
        g.fillEllipse (juce::Rectangle<float> (onTop.w + sp * 0.5f, sp * 1.3f).withCentre ({ onTop.x + onTop.w * 0.5f, onTop.y }));
        g.setColour (colours.hover);
        music.draw (g, onTop.head, onTop.x, onTop.y, sp);
        if (onTop.dotted)
            music.draw (g, glyph::dot, onTop.x + onTop.w + sp * 0.35f, onTop.y - (onTop.onLine ? sp * 0.5f : 0.0f), sp);
    }
}

void ScoreCanvas::paintGhost (juce::Graphics& g)
{
    if (project.tool != Tool::Note || hoverTrack < 0 || drag != Drag::None
        || hoverTrack >= (int) project.song.tracks.size())
        return;

    const auto pos = staffPos (hoverTrack, hoverStaff, measureOf (hoverTick));
    const float x = xForTick (hoverTick);
    if (x < clefZoneWidth())
        return;

    const float w = music.width (glyph::headBlack, sp);
    if (const auto& t = project.song.tracks[(size_t) hoverTrack]; t.percussion != 0)
    {
        // Percusión: el sonido que va a sonar, en su sitio, con su cabeza y su nombre
        const auto& staff = drumStaff (t);
        const auto p = (size_t) staff.pitchAt (hoverStep - pos.bottomStep);
        const int step = pos.bottomStep + staff.steps[p];
        g.setColour (colours.accent.withAlpha (0.35f));
        if (! pos.oneLine())
            paintLedgerLines (g, pos, x, w, step);
        music.draw (g, percussion::headGlyph (staff.looks[p].head, Dur::Quarter), x, pos.yForStep (step), sp);
        const juce::Font f (juce::FontOptions (12.0f, juce::Font::bold));
        const auto name = percussion::noteLabel (t, (int) p, 0, 0);
        const float tw = juce::GlyphArrangement::getStringWidth (f, name) + 10.0f;
        auto box = juce::Rectangle<float> (tw, 17.0f).withPosition (x + w + sp * 0.8f, pos.yForStep (step) - 8.5f);
        if (box.getRight() > (float) getWidth()) box.setX (x - sp * 0.6f - tw);
        g.setColour (juce::Colour (0xe6fffff4));
        g.fillRoundedRectangle (box, 4.0f);
        g.setColour (juce::Colour (0xff333333));
        g.setFont (f);
        g.drawText (name, box, juce::Justification::centred, false);
        return;
    }
    g.setColour (colours.accent.withAlpha (0.35f));
    paintLedgerLines (g, pos, x, w, hoverStep);
    music.draw (g, glyph::headBlack, x, pos.yForStep (hoverStep), sp);
}

//==============================================================================
void ScoreCanvas::hairpinDragTo (juce::Point<float> p)
{
    hairpinPos = p;
    if (hairpinTrack < 0 || hairpinTrack >= (int) project.song.tracks.size())
        return;
    auto snapped = [this] (float x)
    {
        const double raw = juce::jmax (0.0, tickForX (x));
        return magnet (raw, snapTick (raw));
    };
    const int a = snapped (downPos.x), b = snapped (p.x);
    hairpinEnd = b;
    const float dx = p.x - downPos.x, dy = p.y - downPos.y;
    const bool moved = std::abs (dx) >= 4.0f || std::abs (dy) >= 4.0f;
    const juce::String before = dragInfo;
    if (! moved || a == b)
    {
        // Aún sin largo (o vuelto al principio): no hay regulador
        if (hairpinId != 0)
        {
            project.cancelEdit();
            hairpinId = 0;
        }
    }
    else
    {
        // Subir o bajar claramente manda; si no, hacia dónde se arrastra
        constexpr float vertical = 12.0f;
        const bool up = std::abs (dy) >= vertical ? dy < 0.0f : dx > 0.0f;
        const auto type = up ? Mark::Type::Crescendo : Mark::Type::Decrescendo;
        const int from = juce::jmin (a, b), length = std::abs (b - a);
        auto* m = hairpinId != 0 ? project.findMark (hairpinTrack, hairpinId) : nullptr;
        if (m == nullptr)
            hairpinId = project.addMark (hairpinTrack, type, from, length); // (un solo paso de deshacer)
        else if (m->tick != from || m->value != length || m->type != type)
        {
            m->tick = from;
            m->value = length;
            m->type = type;
            project.song.tracks[(size_t) hairpinTrack].sortMarks();
            project.notifyChanged();
        }
    }
    dragInfo = hairpinSummary();
    if (dragInfo != before && onDragGridChanged) onDragGridChanged();
    repaint();
}

void ScoreCanvas::endHairpinDrag (bool placed)
{
    drag = Drag::None;
    hairpinId = 0;
    hairpinTrack = -1;
    hairpinEnd = -1;
    dragInfo = {};
    if (onDragGridChanged) onDragGridChanged();
    if (placed)
    {
        // De un solo uso: puesto, vuelve la herramienta de antes
        project.tool = project.toolBeforeHairpin;
        project.notifyChanged (false);
    }
    repaint();
}

void ScoreCanvas::cancelHairpinDrag()
{
    if (hairpinId != 0)
        project.cancelEdit();
    hairpinId = 0;
    endHairpinDrag (false); // (la herramienta sigue armada: otro Esc la deja)
}

juce::String ScoreCanvas::hairpinSummary() const
{
    if (hairpinTrack < 0 || hairpinTrack >= (int) project.song.tracks.size())
        return {};
    const auto& t = project.song.tracks[(size_t) hairpinTrack];
    const Mark* m = nullptr;
    for (auto& k : t.marks)
        if (k.id == hairpinId)
            m = &k;
    if (hairpinId == 0 || m == nullptr)
        return txt ("Regulador: arrastra a la derecha o hacia arriba (crescendo), a la izquierda o hacia abajo (diminuendo)");
    auto nameOf = [] (double level)
    {
        int best = 0;
        for (int i = 1; i < kNumDynamics; ++i)
            if (std::abs (kDynamics[i].velocity - level) < std::abs (kDynamics[best].velocity - level))
                best = i;
        return juce::String (kDynamics[best].name);
    };
    const bool cresc = m->type == Mark::Type::Crescendo;
    return (cresc ? txt ("<  crescendo   ") : txt (">  diminuendo   "))
         + nameOf (t.dynamicLevelAt (m->tick)) + txt (" → ") + nameOf (t.dynamicLevelAt (m->tick + m->value));
}

void ScoreCanvas::paintHairpinDrag (juce::Graphics& g)
{
    const auto text = hairpinSummary();
    if (text.isEmpty())
        return;
    const juce::Font font (juce::FontOptions (13.0f));
    const float w = juce::GlyphArrangement::getStringWidth (font, text) + 12.0f;
    auto r = juce::Rectangle<float> (hairpinPos.x + 16.0f, hairpinPos.y + 12.0f, w, 20.0f);
    if (r.getRight() > (float) getWidth() - 4.0f)
        r.setX (juce::jmax (4.0f, hairpinPos.x - 16.0f - w));
    g.setColour (paperColour.withAlpha (0.92f));
    g.fillRoundedRectangle (r, 4.0f);
    g.setColour (colours.accent);
    g.drawRoundedRectangle (r.reduced (0.5f), 4.0f, 1.0f);
    g.setFont (font);
    g.drawText (text, r, juce::Justification::centred, false);
}

//==============================================================================
juce::MouseCursor ScoreCanvas::getMouseCursor()
{
    switch (project.tool)
    {
        case Tool::Scissors:
        case Tool::Copy:     return juce::MouseCursor::IBeamCursor;
        case Tool::Glue:     return juce::MouseCursor::PointingHandCursor;
        case Tool::Eraser:
        case Tool::Hairpin:  return juce::MouseCursor::CrosshairCursor;
        default:             return juce::MouseCursor::NormalCursor;
    }
}

void ScoreCanvas::mouseDoubleClick (const juce::MouseEvent& e)
{
    if (swallowClick) return;
    if (readOnly) return;
    if (const int tempoTick = tempoMarkAt (e.position); tempoTick >= 0 && onTempoMark)
    {
        onTempoMark (tempoTick);
        return;
    }
    // Doble toque con el puntero de precisión: donde está el puntero, no donde está el dedo
    if (! aimForwarding && touchAid.mode != TouchAid::Off && e.source.isTouch())
    {
        const juce::ScopedValueSetter<bool> svs (aimForwarding, true);
        mouseDoubleClick (e.withNewPosition (aimPoint));
        return;
    }
    {
        int lyricTrack = -1;
        const int tick = lyricAt (e.position, lyricTrack);
        if (tick >= 0)
        {
            startLyrics (lyricTrack, tick);
            return;
        }
    }
    const int ti = trackAtY ((int) e.position.y);
    if (ti < 0)
    {
        // Debajo de la última partitura, en el papel vacío
        if (e.position.y >= (float) totalHeight() && onEmptyPaperDoubleClick)
            onEmptyPaperDoubleClick();
        return;
    }
    if (labelHitArea (ti).expanded (4).contains (e.position))
    {
        if (onTrackSettings) onTrackSettings (ti);
        return;
    }
    const auto& t = project.song.tracks[(size_t) ti];
    const int staff = staffAtY (ti, e.position.y);

    // Doble clic en la clave, la armadura o el compás (cabecera o cambios a mitad)
    if (const auto part = partAt (e.position); part.part != Part::None)
    {
        if (part.part == Part::Clef && onClefMenu)
            onClefMenu (ti, part.staff, part.header ? (project.clefSegmentStart (ti, part.staff, part.measure) >= 0
                                                          ? project.clefSegmentStart (ti, part.staff, part.measure) : -1)
                                                    : part.measure);
        else if (part.part == Part::Key && onKeySignature)
            onKeySignature();
        else if ((part.part == Part::TimeNum || part.part == Part::TimeDen) && onMeterMenu)
            onMeterMenu (part.header ? project.meterSegmentStart (part.measure) : part.measure);
        return;
    }
    if (e.position.x < clefZoneWidth())
    {
        if (onClefMenu) onClefMenu (ti, staff, -1);
        return;
    }
    // ...en una nota: sus características
    if (const auto hit = noteAt (e.position); hit.noteId != 0 && onNoteProperties)
    {
        onNoteProperties (hit.track, hit.noteId);
        return;
    }
    // ...en una marca: su menú
    if (const auto mh = markAt (e.position); mh.markId != 0)
    {
        if (onMarkMenu) onMarkMenu (mh.track, mh.markId);
        return;
    }
    // ...en un cambio de clave, o junto a una barra de compás
    const int m = project.song.nearestBarline ((int) std::lround (tickForX (e.position.x)));
    const float barX = xForTick ((double) project.song.measureStart (m));
    const auto top = staffPos (ti, 0), bottom = staffPos (ti, t.numStaves() - 1);
    const bool inStaves = e.position.y > top.lineY (4) - sp && e.position.y < bottom.bottomY + sp;
    if (inStaves && e.position.x < barX && e.position.x > barX - sp * 3.0f && m > 0
        && t.clefFor (staff, m) != t.clefFor (staff, m - 1))
    {
        if (onClefMenu) onClefMenu (ti, staff, m);
        return;
    }
    if (inStaves && std::abs (e.position.x - barX) < sp * 0.8f && noteAt (e.position).noteId == 0)
    {
        if (onBarlineMenu) onBarlineMenu (m);
        return;
    }
    // ...en el espacio vacío de una pista: se seleccionan todos sus eventos (notas y marcas); con Mayús, se
    // suman a lo que ya hubiera (así se juntan varias pistas)
    if (project.currentTrack != ti)
        project.setCurrentTrack (ti);
    project.selectAllInTrack (e.mods.isShiftDown());
    repaint();
}

void ScoreCanvas::mouseDown (const juce::MouseEvent& e)
{
    swallowClick = mouseShortcut && ! aimForwarding && mouseShortcut (e, nullptr); // el atajo de algo: ya está hecho
    if (swallowClick)
        return;
    if (readOnly && listenOnly && e.mods.isLeftButtonDown() && onListenClick)
    {
        onListenClick ((int) std::lround (juce::jmax (0.0, tickForX (e.position.x)))); // llevar ahí la reproducción
        return;
    }
    if (readOnly) return;
    if (aimIntercept (e, 0)) return;
    const GuideRefresh guideRefresh { *this };
    if (lyricEditor != nullptr)
    {
        // Clic fuera de la casilla: se guarda lo escrito y se termina
        endLyrics (true);
        return;
    }
    downMods = e.mods;   // las teclas de antes del clic eligen qué hace el arrastre; las de después, su resolución
    grabKeyboardFocus();
    downPos = e.position;
    drag = Drag::None;
    pendingFromHeader = false;

    // Sílaba de la letra: arrastrarla la lleva a otra nota (y las siguientes con ella); clic derecho, su menú
    {
        int lt = -1;
        const int tick = lyricAt (e.position, lt);
        if (tick >= 0)
        {
            if (e.mods.isPopupMenu())
            {
                showLyricMenu (lt, tick);
                return;
            }
            drag = Drag::Lyric;
            dragLyricTrack = lt;
            dragLyricTick = tick;
            dragLyricX = e.position.x;
            return;
        }
    }

    const int ti = trackAtY ((int) e.position.y);
    if (ti < 0)
        return;
    if (ti != project.currentTrack)
        project.setCurrentTrack (ti);

    // Clic en el nombre o en la zona de la clave: solo selecciona la pista (y, con Alt después,
    // la pista entera se arrastra para duplicarla)
    if (labelHitArea (ti).contains (e.position) && e.mods.isPopupMenu())
    {
        if (onTrackMenu) onTrackMenu (ti);
        return;
    }
    if (labelHitArea (ti).contains (e.position) || e.position.x < clefZoneWidth())
    {
        trackGrab = ti;
        trackGrabOffset = e.position.y - (float) rowTop (ti);
        if (e.mods.isAltDown())
            startTrackCopy (e.position.y);
        else if (! labelHitArea (ti).contains (e.position))
        {
            // En la zona de claves, armadura y compás, arrastrar (sin Alt) es el lazo, como en un hueco;
            // un clic suelto solo elige la pista
            drag = Drag::Pending;
            pendingFromHeader = true;
        }
        repaint();
        return;
    }

    if (project.tool == Tool::Hairpin && ! e.mods.isPopupMenu())
    {
        drag = Drag::Hairpin;
        hairpinTrack = ti;
        hairpinId = 0;
        hairpinEnd = -1;
        hairpinPos = e.position;
        repaint();
        return;
    }

    if (project.tool == Tool::Scissors || project.tool == Tool::Copy)
    {
        drag = Drag::Scissors;
        scissorsCopy = project.tool == Tool::Copy;
        anchorTrack = ti;
        anchorMeasure = measureAtX (e.position.x);
        project.selectMeasures (anchorMeasure, anchorMeasure, false, { project.song.tracks[(size_t) ti].id });
        repaint();
        return;
    }

    if (project.tool == Tool::Glue)
    {
        project.pasteMeasuresAt (measureAtX (e.position.x), ti);
        repaint();
        return;
    }

    // Cambios de instrumento: menú o goma
    if (const auto ph = programAt (e.position); ph.markId != 0)
    {
        if (project.tool == Tool::Eraser)
            project.removeEvent (ph.track, ph.markId);
        else if (onProgramMenu)
            onProgramMenu (ph.track, ph.markId);
        repaint();
        return;
    }

    // Marcas (dinámicas, reguladores, pedal): menú, goma o arrastrar
    if (const auto mh = markAt (e.position); mh.markId != 0)
    {
        if (e.mods.isPopupMenu())
        {
            if (onMarkMenu) onMarkMenu (mh.track, mh.markId);
            return;
        }
        if (project.tool == Tool::Eraser)
        {
            project.removeMark (mh.track, mh.markId);
            repaint();
            return;
        }
        // Se seleccionan como las notas: clic (solo esta), Ctrl/Mayús+clic (añadir o quitar)
        if (e.mods.isShiftDown() || e.mods.isCommandDown())
        {
            if (project.selection.count (mh.markId) > 0)
            {
                project.selection.erase (mh.markId);
                project.notifyChanged (false);
                repaint();
                return;
            }
            project.selection.insert (mh.markId);
            project.notifyChanged (false);
        }
        else if (project.selection.count (mh.markId) == 0)
        {
            project.selection = { mh.markId };
            project.measures = {};
            project.notifyChanged (false);
        }
        if (auto* m = project.findMark (mh.track, mh.markId))
        {
            collectSelectedMarks();
            dragOriginals.clear();
            project.forEachSelected ([&] (Track&, Note& n) { dragOriginals.emplace_back (n.id, n); });
            drag = Drag::Mark;
            dragCopyActive = false;
            dragMarkId = mh.markId;
            dragMarkTrack = mh.track;
            dragMarkOrigTick = m->tick;
            dragCheckpointed = false;
            return;
        }
    }

    const auto hit = noteAt (e.position);

    if (e.mods.isPopupMenu())
    {
        juce::PopupMenu menu;
        if (hit.noteId != 0)
        {
            if (project.selection.count (hit.noteId) == 0)
                project.selection = { hit.noteId };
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
        if (addTrackMenuItems) addTrackMenuItems (menu, ti);
        const int tick = snapTick (tickForX (e.position.x));
        menu.showMenuAsync (juce::PopupMenu::Options().withTargetScreenArea ({ e.getScreenX(), e.getScreenY(), 1, 1 }),
                            [this, tick, ti] (int r)
                            {
                                switch (r)
                                {
                                    case 1: project.deleteSelection(); break;
                                    case 2: project.transposeSelection (1); break;
                                    case 3: project.transposeSelection (-1); break;
                                    case 4: project.flipEnharmonicSelection(); break;
                                    case 5: project.applyInputLengthToSelection(); break;
                                    case 10: project.setCursor (tick); break;
                                    case 11: project.setCursor (tick); if (onPaste) onPaste(); else project.paste(); break;
                                    case 20: if (onTrackSettings) onTrackSettings (ti); break;
                                    default: if (r >= 1000 && onTrackMenuItem) onTrackMenuItem (r, ti); break;
                                }
                                repaint();
                            });
        repaint();
        return;
    }

    if (project.tool == Tool::Eraser)
    {
        if (hit.noteId != 0)
        {
            project.selection = { hit.noteId };
            project.deleteSelection();
        }
        repaint();
        return;
    }

    if (hit.noteId != 0)
    {
        // Con el lápiz y una alteración de la paleta activa, el clic altera la nota (como en Midisoft)
        if (project.tool == Tool::Note && project.pendingAccidental != 0)
        {
            const int acc = project.pendingAccidental;
            project.selection = { hit.noteId };
            project.applyAccidentalToSelection (acc);
            project.pendingAccidental = 0;
            int pitch = -1;
            project.forEachSelected ([&] (Track&, Note& n) { pitch = n.pitch; });
            if (pitch >= 0 && onPreview) onPreview (pitch);
            repaint();
            return;
        }

        if (e.mods.isAltDown() && ! e.mods.isShiftDown() && ! e.mods.isCommandDown())
        {
            // Alt+arrastrar: glissando desde esta nota hasta donde se suelte
            drag = Drag::Gliss;
            glissFromId = hit.noteId;
            glissTrack = ti;
            glissPos = e.position;
            project.selection = { hit.noteId };
            project.notifyChanged (false);
            repaint();
            return;
        }

        pendingDeselectId = 0;
        if (e.mods.isShiftDown() && ! e.mods.isCommandDown() && project.selection.count (hit.noteId) > 0)
        {
            // Mayús+clic en una seleccionada: se quita de la selección al soltar, si no se arrastra
            // (arrastrando en vertical con Mayús se transpone todo el bloque)
            pendingDeselectId = hit.noteId;
        }
        else if (e.mods.isShiftDown() || e.mods.isCommandDown())
        {
            if (project.selection.count (hit.noteId) > 0)
            {
                project.selection.erase (hit.noteId);
                project.notifyChanged (false);
                repaint();
                return;
            }
            project.selection.insert (hit.noteId);
        }
        else if (project.selection.count (hit.noteId) == 0)
        {
            project.selection = { hit.noteId };
            project.measures = {};
        }

        drag = Drag::Move;
        dragCopyActive = false;
        dragCopyIds.clear();
        dragOriginals.clear();
        project.forEachSelected ([&] (Track&, Note& n) { dragOriginals.emplace_back (n.id, n); });
        dragOrigTrack.clear();
        for (int k = 0; k < (int) project.song.tracks.size(); ++k)
            for (auto& n : project.song.tracks[(size_t) k].notes)
                if (project.selection.count (n.id) > 0)
                    dragOrigTrack[n.id] = k;
        collectSelectedMarks();

        const auto& track = project.song.tracks[(size_t) ti];
        // El sitio de cada golpe de percusión, como estaba (al arrastrarlos cambian de sonido)
        dragDrumSteps.clear();
        dragStaffs.clear();
        for (auto& tr : project.song.tracks)
            if (tr.percussion != 0)
            {
                const auto& staff = dragStaffs.emplace (tr.id, percussion::Staff (tr)).first->second;
                for (auto& [id, n] : dragOriginals)
                    if (tr.findNote (id) != nullptr)
                        dragDrumSteps[id] = staff.steps[(size_t) juce::jlimit (0, 127, n.pitch)];
            }
        if (auto* n = track.findNote (hit.noteId))
        {
            anchorStep = staffPos (ti, track.staffForPitch (n->pitch), measureOf (n->start)).stepForY (e.position.y);
            // Lo que va del clic a la cabeza de la nota (en pasos), para que no salte al arrastrar
            dragAnchorNote = *n;
            dragAnchorTrack = ti;
            dragAnchorOffset = anchorStep - displayStep (track, *n);
            project.lastPitch = n->pitch;
            if (onPreview) onPreview (n->pitch);
            dragAnchorStart = n->start;
            // Su figura (un golpe tocado dura un instante, y lo que no se distingue con este zoom no sirve de muesca)
            dragFigure = figureOf (n->length);
            if (track.percussion != 0 || dragFigure * pxPerTick < 4.0) dragFigure = juce::jmax (dragFigure, fineStep (n->start));
        }
        anchorTick = (int) tickForX (e.position.x);
        dragCheckpointed = false;
        lastDragTicks = lastDragSteps = lastDragShift = 0;
        project.notifyChanged (false);
        repaint();
        return;
    }

    drag = Drag::Pending;
    if (! e.mods.isShiftDown())
        project.clearSelection();
    repaint();
}

//==============================================================================
struct ScoreCanvas::EdgeScroll : juce::Timer
{
    explicit EdgeScroll (ScoreCanvas& c) : canvas (c) {}
    void timerCallback() override
    {
        const double now = juce::Time::getMillisecondCounterHiRes();
        const double seconds = juce::jlimit (0.0, 0.1, (now - last) / 1000.0);
        last = now;
        if (! canvas.edgeScrollStep (seconds))
            stopTimer();
    }
    void start()
    {
        if (! isTimerRunning())
        {
            last = juce::Time::getMillisecondCounterHiRes();
            startTimerHz (60);
        }
    }
    ScoreCanvas& canvas;
    double last = 0.0;
    float carryY = 0.0f; // fracciones de píxel del desplazamiento vertical
};

bool ScoreCanvas::edgeScrollStep (double seconds)
{
    if (! lastDrag.has_value() || ! (drag == Drag::Move || drag == Drag::Lasso || drag == Drag::Scissors))
        return false;

    // Franja de 48 px junto a cada borde: profundidad 0 al empezarla, 1 en el borde, hasta 2 más allá.
    // Velocidad = 1100 px/s × profundidad²: muy lenta al principio (precisa), rápida pegado o fuera.
    constexpr float zone = 48.0f;
    auto depthNear = [] (float distanceInside) { return juce::jlimit (0.0f, 2.0f, (zone - distanceInside) / zone); };
    auto speed = [] (float depth) { return 1100.0 * depth * depth; };

    const auto screen = lastDrag->getScreenPosition().toFloat();
    const auto local = getLocalPoint (nullptr, screen);
    bool active = false, moved = false;

    // A los lados: entre el final de la zona de las claves y el borde derecho
    const float left = (float) clefZoneWidth(), right = (float) getWidth();
    const float dl = depthNear (local.x - left), dr = depthNear (right - local.x);
    const float dx = dr > 0.0f ? dr : -dl;
    if (! juce::exactlyEqual (dx, 0.0f))
    {
        active = true;
        const double before = scrollTick;
        scrollTick = juce::jmax (0.0, scrollTick + (dx > 0 ? 1.0 : -1.0) * speed (std::abs (dx)) * seconds / pxPerTick);
        moved = moved || ! juce::exactlyEqual (before, scrollTick);
    }

    // Arriba y abajo: los bordes de la vista con las pistas (si hay más pistas de las que caben)
    if (auto* vp = findParentComponentOfClass<juce::Viewport>(); vp != nullptr && totalHeight() > vp->getHeight())
    {
        const auto area = vp->getScreenBounds().toFloat();
        const float dt = depthNear (screen.y - area.getY()), db = depthNear (area.getBottom() - screen.y);
        const float dy = db > 0.0f ? db : -dt;
        if (! juce::exactlyEqual (dy, 0.0f))
        {
            active = true;
            edgeScroll->carryY += (float) ((dy > 0 ? 1.0 : -1.0) * speed (std::abs (dy)) * seconds);
            const int step = (int) edgeScroll->carryY;
            edgeScroll->carryY -= (float) step;
            if (step != 0)
            {
                const int before = vp->getViewPositionY();
                vp->setViewPosition (vp->getViewPositionX(), before + step);
                moved = moved || vp->getViewPositionY() != before;
            }
        }
    }

    if (moved)
    {
        if (onViewChanged) onViewChanged();
        // Lo arrastrado sigue al puntero, que ahora está sobre otro sitio de la partitura
        dragAt (lastDrag->withNewPosition (getLocalPoint (nullptr, screen)));
        repaint();
    }
    return active;
}

void ScoreCanvas::mouseDrag (const juce::MouseEvent& e)
{
    if (swallowClick) return;
    if (readOnly) return;
    if (aimIntercept (e, 1)) return;
    dragAt (e);
    if (drag == Drag::Move || drag == Drag::Lasso || drag == Drag::Scissors)
    {
        lastDrag.reset();
        lastDrag.emplace (e);
        if (edgeScroll == nullptr)
            edgeScroll = std::make_unique<EdgeScroll> (*this);
        if (edgeScrollStep (0.0))
            edgeScroll->start();
    }
}

void ScoreCanvas::startTrackCopy (float mouseY)
{
    if (trackGrab < 0 || trackGrab >= (int) project.song.tracks.size())
        return;
    // La pista tal como se ve, para llevarla con el ratón
    const juce::Rectangle<int> row (0, rowTop (trackGrab), getWidth(), rowHeight (project.song.tracks[(size_t) trackGrab]));
    trackGhost = createComponentSnapshot (row, true, 1.0f);
    trackGhostY = mouseY - trackGrabOffset;
    drag = Drag::TrackCopy;
    setMouseCursor (juce::MouseCursor::CopyingCursor);
    dragInfo = txt ("Duplicar la pista: suelta donde quieras ponerla");
    if (onDragGridChanged) onDragGridChanged();
    repaint();
}

int ScoreCanvas::trackDropIndex (float mouseY) const
{
    const int n = (int) project.song.tracks.size();
    for (int i = 0; i < n; ++i)
        if (mouseY < (float) rowTop (i) + (float) rowHeight (project.song.tracks[(size_t) i]) * 0.5f)
            return i;
    return n;
}

void ScoreCanvas::dragAt (const juce::MouseEvent& e)
{
    const GuideRefresh guideRefresh { *this };
    if ((drag == Drag::None || drag == Drag::Pending) && trackGrab >= 0 && e.mods.isAltDown())
        startTrackCopy (e.position.y);
    if (drag == Drag::TrackCopy)
    {
        trackGhostY = e.position.y - trackGrabOffset;
        repaint();
        return;
    }
    if (drag == Drag::Gliss)
    {
        glissPos = e.position;
        repaint();
        return;
    }
    if (drag == Drag::Hairpin)
    {
        hairpinDragTo (e.position);
        return;
    }
    if (drag == Drag::Lyric)
    {
        dragLyricX = e.position.x;
        repaint();
        return;
    }
    if (drag == Drag::Mark)
    {
        updateDragGrid (e.mods);
        const double rawMark = dragMarkOrigTick + (e.position.x - downPos.x) / pxPerTick;
        const int newTick = magnet (rawMark, snapToGrid ((int) std::lround (rawMark), activeDragGrid));
        auto* m = project.findMark (dragMarkTrack, dragMarkId);
        if (m != nullptr && m->tick != newTick)
        {
            if (! dragCheckpointed)
            {
                project.checkpoint();
                dragCheckpointed = true;
                m = project.findMark (dragMarkTrack, dragMarkId);
            }
            m->tick = newTick;
            // El resto de lo seleccionado (marcas y notas) va con ella; arrastrando una copia, solo la copia
            const int dTicks = newTick - dragMarkOrigTick;
            shiftSelectedMarks (dragCopyActive ? 0 : dTicks, dragMarkId);
            for (auto& [id, original] : dragOriginals)
                for (auto& t : project.song.tracks)
                    if (auto* n = t.findNote (id))
                        n->start = juce::jmax (0, original.start + (dragCopyActive ? 0 : dTicks));
            for (auto& t : project.song.tracks) { t.sortMarks(); t.sortNotes(); }
            project.notifyChanged();
        }
        return;
    }

    if (drag == Drag::Scissors)
    {
        const int m = measureAtX (e.position.x);
        project.selectMeasures (std::min (anchorMeasure, m), std::max (anchorMeasure, m), false,
                                { project.song.tracks[(size_t) anchorTrack].id });
        repaint();
        return;
    }

    if (drag == Drag::Pending && e.position.getDistanceFrom (downPos) > 5.0f)
    {
        // Con el dedo, arrastrar en un hueco desplaza la partitura (con Mayús de la barra: selección
        // con lazo, como con el ratón)
        // (con la ayuda táctil, dejar el dedo quieto y arrastrar es el lazo)
        if (e.source.isTouch() && ! e.mods.isShiftDown() && ! aimForwarding)
        {
            drag = Drag::Pan;
            panLast = downPos;
        }
        else
        {
            drag = Drag::Lasso;
            // Desde la zona de claves, el lazo empieza en lo primero que se ve de la partitura
            lassoAnchorTick = tickForX (juce::jmax (downPos.x, (float) clefZoneWidth()));
            if (pendingFromHeader && ! e.mods.isShiftDown())
                project.clearSelection();
        }
    }

    if (drag == Drag::Pan)
    {
        const auto delta = e.position - panLast;
        panLast = e.position;
        if (! juce::exactlyEqual (delta.x, 0.0f))
        {
            scrollTick = juce::jmax (0.0, scrollTick - delta.x / pxPerTick);
            if (onViewChanged) onViewChanged();
        }
        if (auto* vp = findParentComponentOfClass<juce::Viewport>(); vp != nullptr && ! juce::exactlyEqual (delta.y, 0.0f))
        {
            // panLast va en coordenadas del lienzo, que se mueve con la vista: se compensa
            const auto before = vp->getViewPositionY();
            vp->setViewPosition (vp->getViewPositionX(), before - juce::roundToInt (delta.y));
            panLast.y += (float) (vp->getViewPositionY() - before);
        }
        repaint();
        return;
    }

    if (drag == Drag::Lasso)
    {
        lasso = juce::Rectangle<float> ({ xForTick (lassoAnchorTick), downPos.y }, e.position);
        repaint();
        return;
    }

    if (drag != Drag::Move || dragOriginals.empty())
        return;

    const int ti = trackAtY ((int) downPos.y);
    if (ti < 0)
        return;

    // Por las muescas de la figura de la nota agarrada (no la de la paleta), que son las que enseña la regla;
    // con Mayús / Ctrl / Alt pulsadas después del clic, más fino
    updateDragGrid (e.mods);
    // Mayús (después del clic) arrastrando hacia arriba o abajo, no a los lados: transponer por
    // semitonos (con sostenidos subiendo y bemoles bajando), sin moverlas en el tiempo; vale para bloques
    const auto delta = e.position - downPos;
    // (Mayús pulsada antes o después del clic)
    const bool chromatic = e.mods.isShiftDown() && ! e.mods.isCommandDown()
                           && std::abs (delta.y) > std::abs (delta.x) && std::abs (delta.y) > 4.0f;
    if (e.getDistanceFromDragStart() > 3)
        pendingDeselectId = 0;
    const int semis = chromatic ? (int) std::lround (-delta.y / (sp * 0.5f * 7.0f / 12.0f)) : 0;

    const double rawStart = dragAnchorStart + tickForX (e.position.x) - anchorTick;
    const int dTicks = chromatic ? 0 : slotNear (rawStart, activeDragGrid, dragAnchorStart) - dragAnchorStart; // (donde estaba, siempre vale)

    // Soltando en el papel vacío de debajo: pistas nuevas; las notas no cambian de altura
    const bool overPaper = e.position.y >= (float) totalHeight();
    if (overPaper != dropToNewTrack)
    {
        dropToNewTrack = overPaper;
        repaint();
    }
    // Al salir de su pentagrama, las notas pasan al que hay bajo el ratón: el otro del gran pentagrama
    // u otra pista (con varias pistas, todas se desplazan igual). La altura sale de ese pentagrama y su clave.
    int shift = 0;
    if (! overPaper && dragAnchorTrack >= 0 && ! dragOrigTrack.empty())
    {
        int lo = INT_MAX, hi = INT_MIN;
        for (auto& [id, k] : dragOrigTrack) { lo = std::min (lo, k); hi = std::max (hi, k); }
        const int under = trackAtY ((int) e.position.y);
        if (under >= 0)
            shift = juce::jlimit (-lo, (int) project.song.tracks.size() - 1 - hi, under - dragAnchorTrack);
    }
    int dSteps = 0;
    if (chromatic)
        dSteps = 100000 + semis;
    else if (! overPaper && dragAnchorTrack >= 0)
    {
        const int tt = dragAnchorTrack + shift;
        const int tStaff = staffAtY (tt, e.position.y);
        const int written = staffPos (tt, tStaff, measureOf (dragAnchorNote.start)).stepForY (e.position.y) - dragAnchorOffset;
        const auto& to = project.song.tracks[(size_t) tt];
        // De percusión a percusión: por sitios del pentagrama (cada golpe, al sonido que va en el suyo)
        dragDrums = dragStaffs.count (to.id) > 0 && dragDrumSteps.count (dragAnchorNote.id) > 0;
        if (dragDrums)
        {
            const auto& there = dragStaffs.at (to.id);
            dSteps = there.steps[(size_t) there.pitchAt (written - bottomLineStep (to.shownClef(), 0), dragAnchorNote.pitch)]
                     - dragDrumSteps[dragAnchorNote.id];
        }
        else
        {
        const int target = pitchForStaffStep (tt, written, tStaff, dragAnchorNote.start);
        dSteps = spell (target, project.song.keyFifths, 0).step()
               - spell (dragAnchorNote.pitch, project.song.keyFifths, dragAnchorNote.spelling).step();
        }
    }

    {
        const auto info = overPaper ? txt ("Soltar aquí: una pista nueva por cada pista de origen, con su configuración")
                        : chromatic ? txt ("Transponer: ") + (semis > 0 ? "+" : "") + juce::String (semis)
                                          + (std::abs (semis) == 1 ? txt (" semitono") : txt (" semitonos"))
                                          + (semis > 0 ? txt (" (con #)") : semis < 0 ? txt (" (con b)") : juce::String())
                                    : juce::String();
        if (info != dragInfo)
        {
            dragInfo = info;
            if (onDragGridChanged) onDragGridChanged();
        }
    }

    if (dTicks == lastDragTicks && dSteps == lastDragSteps && shift == lastDragShift)
        return;

    if (! dragCheckpointed)
    {
        project.checkpoint();
        dragCheckpointed = true;
    }

    const bool pitchChanged = dSteps != lastDragSteps;
    lastDragTicks = dTicks;
    lastDragSteps = dSteps;
    lastDragShift = shift;

    int previewPitch = -1;
    for (auto& [id, original] : dragOriginals)
    {
        const auto copied = dragCopyIds.find (id);
        const uint32_t movingId = copied != dragCopyIds.end() ? copied->second : id;
        if (const auto o = dragOrigTrack.find (id); o != dragOrigTrack.end())
            moveNoteTo (movingId, o->second + shift);
        {
            auto* n = findAnyNote (movingId);
            if (n != nullptr)
            {
                n->start = juce::jmax (0, original.start + dTicks);
                if (chromatic)
                {
                    n->pitch = juce::jlimit (0, 127, original.pitch + semis);
                    // Teclas negras: con # subiendo y con b bajando; las blancas, naturales
                    const int pc = n->pitch % 12;
                    const bool black = pc == 1 || pc == 3 || pc == 6 || pc == 8 || pc == 10;
                    n->spelling = semis == 0 ? original.spelling : black ? (semis > 0 ? 1 : -1) : 0;
                }
                else if (dSteps != 0 && dragDrums)
                {
                    const auto o = dragOrigTrack.find (id);
                    const int k = juce::jlimit (0, (int) project.song.tracks.size() - 1, (o != dragOrigTrack.end() ? o->second : dragAnchorTrack) + shift);
                    const auto& to = project.song.tracks[(size_t) k];
                    const auto from = dragDrumSteps.find (id);
                    if (dragStaffs.count (to.id) > 0 && from != dragDrumSteps.end())
                        n->pitch = dragStaffs.at (to.id).pitchAt (from->second + dSteps, original.pitch);
                    n->spelling = 0;
                }
                else if (dSteps != 0)
                {
                    // Por grados de la escala (en la armadura), sea cual sea el pentagrama o la clave
                    const int step = spell (original.pitch, project.song.keyFifths, original.spelling).step() + dSteps;
                    n->pitch = juce::jlimit (0, 127, midiFromStep (step, keyAlter (project.song.keyFifths, letterOfStep (step))));
                    n->spelling = 0;
                }
                else
                {
                    n->pitch = original.pitch;
                    n->spelling = original.spelling;
                }
                if (previewPitch < 0) previewPitch = n->pitch;
            }
        }
    }

    // Las marcas seleccionadas (dinámicas, pedal...) se mueven en el tiempo con las notas
    shiftSelectedMarks (dTicks);

    for (auto& t : project.song.tracks)
        t.sortNotes();

    if (pitchChanged && previewPitch >= 0 && onPreview)
        onPreview (previewPitch);

    project.notifyChanged();
    repaint();
}

void ScoreCanvas::collectSelectedMarks()
{
    dragMarkOrigs.clear();
    project.forEachSelectedMark ([&] (int ti, Mark& m) { dragMarkOrigs.push_back ({ ti, m.id, m.tick }); });
}

void ScoreCanvas::shiftSelectedMarks (int dTicks, uint32_t except)
{
    for (auto& o : dragMarkOrigs)
        if (o.id != except)
            if (auto* m = project.findMark (o.track, o.id))
                m->tick = juce::jmax (0, o.tick + dTicks);
    for (auto& t : project.song.tracks)
        t.sortMarks();
}

void ScoreCanvas::mouseUp (const juce::MouseEvent& e)
{
    if (swallowClick) { swallowClick = false; return; }
    if (readOnly) return;
    if (aimIntercept (e, 2)) return;
    const GuideRefresh guideRefresh { *this };
    if (drag == Drag::Hairpin)
    {
        hairpinDragTo (e.position);
        endHairpinDrag (hairpinId != 0);
        return;
    }
    if (drag == Drag::TrackCopy)
    {
        drag = Drag::None;
        trackGhost = {};
        dragInfo = {};
        setMouseCursor (juce::MouseCursor::NormalCursor);
        if (onDragGridChanged) onDragGridChanged();
        if (e.mods.isAltDown() || e.getDistanceFromDragStart() > 4)
            project.duplicateTrack (trackGrab, trackDropIndex (e.position.y));
        trackGrab = -1;
        repaint();
        return;
    }
    trackGrab = -1;
    lastDrag.reset();
    if (edgeScroll != nullptr)
        edgeScroll->stopTimer();
    if (drag == Drag::Pan)
    {
        drag = Drag::None;
        return;
    }
    if (pendingDeselectId != 0)
    {
        // Mayús+clic sin arrastrar en una nota seleccionada: quitarla de la selección
        project.selection.erase (pendingDeselectId);
        pendingDeselectId = 0;
        drag = Drag::None;
        project.notifyChanged (false);
        repaint();
        return;
    }
    // La copia (si se pulsó Alt después del clic) ya está hecha: se queda donde se suelta
    dragCopyActive = false;
    dragCopyIds.clear();
    if (activeDragGrid != 0 || activeDragCopy || dragInfo.isNotEmpty())
    {
        dragInfo = {};
        activeDragGrid = 0;
        activeDragCopy = false;
        setMouseCursor (juce::MouseCursor::NormalCursor);
        if (onDragGridChanged) onDragGridChanged();
    }
    if (drag == Drag::Gliss)
    {
        drag = Drag::None;
        const auto d = glissDropAt (e.position);
        if (d.ok && e.getDistanceFromDragStart() > 4)
        {
            project.checkpoint();
            auto& t = project.song.tracks[(size_t) glissTrack];
            uint32_t target = d.targetId;
            if (target == 0)
            {
                int vel = 100, velOff = 64;
                if (auto* src = t.findNote (glissFromId)) { vel = src->velocity; velOff = src->velocityOff; }
                target = project.insertNote (glissTrack, d.tick, d.pitch, project.inputLength(), 0, false);
                if (auto* n = project.song.tracks[(size_t) glissTrack].findNote (target))
                {
                    n->velocity = vel;
                    n->velocityOff = velOff;
                }
            }
            if (auto* src = project.song.tracks[(size_t) glissTrack].findNote (glissFromId))
                src->gliss = true;
            project.selection = { glissFromId, target };
            project.notifyChanged();
            if (onPreview) onPreview (d.pitch);
        }
        glissFromId = 0;
        repaint();
        return;
    }
    if (drag == Drag::Lyric)
    {
        drag = Drag::None;
        const int ti = dragLyricTrack, from = dragLyricTick;
        if (e.getDistanceFromDragStart() > 4 && ti >= 0 && ti < (int) project.song.tracks.size())
        {
            const auto onsets = project.song.tracks[(size_t) ti].onsetTicks();
            const int steps = nearestOnsetSlot (ti, e.position.x) - Track::lyricSlotOf (from, onsets);
            if (steps != 0)
            {
                const bool alone = e.mods.isAltDown() || e.mods.isShiftDown();
                editLyrics (ti, [&] (Track& t)
                {
                    if (alone)
                    {
                        // Solo esta sílaba (las demás se quedan donde están)
                        const auto text = t.lyricAt (from) != nullptr ? t.lyricAt (from)->text : juce::String();
                        t.setLyric (from, {}, 0);
                        const int target = Track::slotTick (Track::lyricSlotOf (from, onsets) + steps, onsets);
                        const auto* there = t.lyricAt (target);
                        t.setLyric (target, there != nullptr ? there->text + juce::String::fromUTF8 ("\xe2\x80\xbf") + text : text,
                                    project.song.newId());
                    }
                    else
                        t.shiftLyrics (from, steps, [this] { return project.song.newId(); });
                });
            }
        }
        repaint();
        return;
    }
    if (drag == Drag::Mark)
    {
        drag = Drag::None;
        dragOriginals.clear();
        dragMarkOrigs.clear();
        return;
    }
    if (drag == Drag::Scissors)
    {
        // Las tijeras cortan lo seleccionado al soltar (como en Midisoft); se pega con el pegamento.
        // La herramienta de copiar hace lo mismo pero sin quitar nada.
        if (scissorsCopy) project.copyMeasures();
        else              project.cutMeasures();
    }
    else if (drag == Drag::Pending && pendingFromHeader)
    {
        // Clic suelto en la zona de claves: ya se eligió la pista al pulsar
    }
    else if (drag == Drag::Pending)
    {
        const int ti = trackAtY ((int) downPos.y);
        if (ti >= 0)
        {
            const float headW = music.width (glyph::headBlack, sp);
            const double rawTick = tickForX (downPos.x - headW * 0.5f);
            const int tick = project.tool == Tool::Note ? slotNear (rawTick, project.inputLength()) : magnet (rawTick, snapTick (rawTick));

            if (project.tool == Tool::Note)
            {
                const int staff = staffAtY (ti, downPos.y);
                int pitch = pitchForStaffStep (ti, staffPos (ti, staff, measureOf (tick)).stepForY (downPos.y), staff, tick);
                int spelling = 0;

                const int acc = project.song.tracks[(size_t) ti].percussion != 0 ? 0 : project.pendingAccidental;
                if (acc != 0)
                {
                    const auto s = spell (pitch, project.song.keyFifths, 0);
                    pitch = juce::jlimit (0, 127, pitch - s.alter + (acc == 2 ? 0 : acc));
                    spelling = acc == 2 ? 0 : acc;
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
                if (onPreview) onPreview (pitch);
            }
            else
            {
                project.setCursor (tick);
            }
        }
    }
    else if (drag == Drag::Move && dropToNewTrack)
    {
        // Soltado en el papel de debajo: a pistas nuevas (si se arrastraba una copia, la copia)
        if (! dragCheckpointed)
            project.checkpoint();
        project.moveSelectionToNewTracks();
    }
    else if (drag == Drag::Lasso)
    {
        if (! e.mods.isShiftDown())
            project.clearSelection();

        for (int ti = 0; ti < (int) project.song.tracks.size(); ++ti)
        {
            const auto& t = project.song.tracks[(size_t) ti];
            for (auto& n : t.notes)
            {
                const auto pos = staffPos (ti, t.staffForPitch (n.pitch), measureOf (n.start));
                const juce::Point<float> c (xForTick (n.start) + sp * 0.6f, pos.yForStep (displayStep (t, n)));
                if (lasso.contains (c))
                    project.selection.insert (n.id);
            }
            for (auto& m : t.marks)
                if (lasso.intersects (markBounds (ti, m)))
                    project.selection.insert (m.id);
        }
        project.notifyChanged (false);
    }

    drag = Drag::None;
    dropToNewTrack = false;
    dragOriginals.clear();
    repaint();
}

bool ScoreCanvas::aimIntercept (const juce::MouseEvent& e, int phase)
{
    if (aimForwarding || touchAid.mode == TouchAid::Off || ! e.source.isTouch())
        return false;
    if (phase != 0 && ! aiming)
        return false;
    // Muy lejos: el gesto se anula (entra un segundo dedo para desplazar)
    if (e.position.x < -10000.0f)
    {
        if (phase == 2)
        {
            aimTimer.stopTimer();
            aiming = false;
            if (aimHeld) aimForward (aimPoint, 2);
            aimHeld = aimSwipe = false;
            if (phone) mouseExit (e);
            repaint();
        }
        return true;
    }
    aimTimer.owner = this;
    if (phone && phase == 0) { aimSwipe = false; aimStart = juce::Time::getMillisecondCounter(); aimStartScreen = e.getScreenPosition().toFloat(); }
    if (phone && phase != 0 && ! aimHeld)
    {
        const auto here = e.getScreenPosition().toFloat();
        if (! aimSwipe && phase == 1 && juce::Time::getMillisecondCounter() - aimStart < 220 && here.getDistanceFrom (aimStartScreen) > 12.0f)
        {
            aimSwipe = true;
            aimTimer.stopTimer();
            panLast = aimStartScreen;
            mouseExit (e); // (fuera la nota fantasma)
            repaint();
        }
        if (aimSwipe)
        {
            if (phase == 2) { aimSwipe = aiming = false; repaint(); return true; }
            // (con la posición en la pantalla: la partitura se mueve debajo del dedo)
            const auto delta = here - panLast;
            panLast = here;
            if (! juce::exactlyEqual (delta.x, 0.0f))
            {
                scrollTick = juce::jmax (0.0, scrollTick - delta.x / pxPerTick);
                if (onViewChanged) onViewChanged();
            }
            if (auto* vp = findParentComponentOfClass<juce::Viewport>(); vp != nullptr && ! juce::exactlyEqual (delta.y, 0.0f))
                vp->setViewPosition (vp->getViewPositionX(), juce::jmax (0, vp->getViewPositionY() - juce::roundToInt (delta.y)));
            repaint();
            return true;
        }
    }
    // Al soltar, el puntero se queda donde estaba (el navegador no siempre da bien la posición al levantar)
    if (phase != 2)
    {
        aimFinger = e.position;
        aimPoint = e.position + touchAid.actionOffset();
        aimPoint = { juce::jlimit (0.0f, (float) getWidth(), aimPoint.x), juce::jlimit (0.0f, (float) getHeight(), aimPoint.y) };
    }
    aimEvent = std::make_unique<juce::MouseEvent> (e);
    const auto now = juce::Time::getMillisecondCounter();
    if (phase == 0)
    {
        aimDownEvent = std::make_unique<juce::MouseEvent> (e);
        aiming = true;
        aimHeld = false;
        aimStillAt = e.position;
        aimStillSince = now;
        aimTimer.startTimer (60);
    }
    else if (e.position.getDistanceFrom (aimStillAt) > 6.0f)
    {
        aimStillAt = e.position;
        aimStillSince = now;
    }

    if (phase == 2)
    {
        aimTimer.stopTimer();
        aiming = false;
        if (aimHeld)
            aimForward (aimPoint, 2);
        else
        {
            // Un toque donde está el puntero
            aimForward (aimPoint, 0);
            aimForward (aimPoint, 2);
        }
        aimHeld = false;
        repaint();
        return true;
    }
    if (aimHeld)
        aimForward (aimPoint, 1);
    else
    {
        // Mientras se apunta: la nota fantasma y el resaltado siguen al puntero
        const juce::ScopedValueSetter<bool> svs (aimForwarding, true);
        mouseMove (e.withNewPosition (aimPoint));
    }
    repaint();
    return true;
}

void ScoreCanvas::aimForward (juce::Point<float> at, int phase)
{
    const auto& base = phase == 0 && aimDownEvent != nullptr ? aimDownEvent : aimEvent;
    if (base == nullptr) return;
    const juce::ScopedValueSetter<bool> svs (aimForwarding, true);
    const auto ev = base->withNewPosition (at);
    if (phase == 0) mouseDown (ev);
    else if (phase == 1) mouseDrag (ev);
    else mouseUp (ev);
}

void ScoreCanvas::aimHoldCheck()
{
    // Dedo quieto un momento: se agarra lo que hay bajo el puntero y se arrastra con él
    if (! aiming || aimHeld)
    {
        aimTimer.stopTimer();
        return;
    }
    if (juce::Time::getMillisecondCounter() - aimStillSince > (juce::uint32) juce::roundToInt (touchAid.holdSeconds * 1000.0f))
    {
        if (phone && project.tool == Tool::Note && noteAt (aimPoint).noteId == 0)
        {
            repaint(); // escribiendo, en un hueco no hay nada que agarrar: se sigue apuntando hasta levantar el dedo
            return;
        }
        aimHeld = true;
        aimTimer.stopTimer();
        aimForward (aimPoint, 0);
        repaint();
    }
}

void ScoreCanvas::paintOverChildren (juce::Graphics& g)
{
    if (! aiming || lensPainting || aimSwipe) return;
    // (en el móvil, un toque corto no saca la lupa: parpadeaba)
    if (phone && ! aimHeld && juce::Time::getMillisecondCounter() - aimStart < 180) return;
    const auto& t = touchAid;
    if (t.mode == TouchAid::Magnifier)
    {
        // Lupa: lo que hay alrededor del dedo, aumentado, en un sitio que el dedo no tapa
        const float size = t.lensSize;
        auto centre = aimFinger + juce::Point<float> (t.lensX, t.lensY);
        if (auto* vp = phone ? findParentComponentOfClass<juce::Viewport>() : nullptr)
        {
            // Siempre entera a la vista; si arriba no cabe, a un lado del dedo
            const auto room = vp->getViewArea().toFloat().reduced (size * 0.5f + 3.0f);
            if (centre.y < room.getY())
                centre = { aimFinger.x + (aimFinger.x > room.getCentreX() ? -1.0f : 1.0f) * (size * 0.5f + 46.0f), juce::jmax (room.getY(), aimFinger.y - 20.0f) };
            centre = room.getConstrainedPoint (centre);
        }
        auto lens = juce::Rectangle<float> (size, size).withCentre (centre);
        const float src = size / t.zoom;
        const auto area = juce::Rectangle<float> (src, src).withCentre (aimFinger).getSmallestIntegerContainer();
        juce::Image snap;
        {
            const juce::ScopedValueSetter<bool> svs (lensPainting, true);
            snap = createComponentSnapshot (area, true, t.zoom); // nítida: a la resolución de la lupa
        }
        juce::Path shape;
        if (t.lensShape == TouchAid::Round) shape.addEllipse (lens);
        else shape.addRoundedRectangle (lens, t.lensShape == TouchAid::Rounded ? size * 0.15f : 2.0f);
        g.saveState();
        g.reduceClipRegion (shape);
        g.fillAll (juce::Colours::white);
        g.drawImage (snap, lens, juce::RectanglePlacement::stretchToFit);
        // Cruz fina en el centro: el punto exacto del dedo
        g.setColour (juce::Colour (0x90d0402a));
        g.drawLine ({ centre.translated (-10.0f, 0.0f), centre.translated (10.0f, 0.0f) }, 1.0f);
        g.drawLine ({ centre.translated (0.0f, -10.0f), centre.translated (0.0f, 10.0f) }, 1.0f);
        g.restoreState();
        g.setColour (aimHeld ? colours.accent : juce::Colour (0xff404040));
        g.strokePath (shape, juce::PathStrokeType (2.0f));
        return;
    }
    const auto colour = (aimHeld ? colours.accent : t.colour).withMultipliedAlpha (t.opacity);
    // Dónde está el dedo (tenue) y una línea hasta el puntero
    g.setColour (colour.withMultipliedAlpha (0.12f));
    g.fillEllipse (juce::Rectangle<float> (44.0f, 44.0f).withCentre (aimFinger));
    if (aimFinger.getDistanceFrom (aimPoint) > 30.0f)
    {
        g.setColour (colour.withMultipliedAlpha (0.45f));
        const float dash[] = { 4.0f, 4.0f };
        const juce::Line<float> l (aimFinger, aimPoint);
        g.drawDashedLine ({ l.getPointAlongLine (22.0f), l.getPointAlongLine (l.getLength() - 12.0f) }, dash, 2, 1.2f);
    }
    g.setColour (colour);
    const float w = t.thickness;
    const bool circle = t.pointerShape == TouchAid::CircleCross || t.pointerShape == TouchAid::CircleDot;
    const bool cross = t.pointerShape == TouchAid::Cross || t.pointerShape == TouchAid::CircleCross;
    if (circle)
        g.drawEllipse (juce::Rectangle<float> (22.0f, 22.0f).withCentre (aimPoint), w);
    if (cross)
        for (auto d : { juce::Point<float> (1, 0), juce::Point<float> (-1, 0), juce::Point<float> (0, 1), juce::Point<float> (0, -1) })
            g.drawLine ({ aimPoint + d * 5.0f, aimPoint + d * 16.0f }, w);
    const float dot = cross ? 2.5f : juce::jmax (4.0f, w * 2.5f);
    g.fillEllipse (juce::Rectangle<float> (dot, dot).withCentre (aimPoint));
}

void ScoreCanvas::mouseMove (const juce::MouseEvent& e)
{
    if (readOnly) return;
    const GuideRefresh guideRefresh { *this };
    // Resaltado y etiqueta de la rueda (solo con Alt, Ctrl o Mayús pulsado)
    {
        const bool hadHint = mouseInside && liveMods != 0;
        hoverPos = e.position;
        mouseInside = true;
        liveMods = Shortcuts::modsOf (e.mods);
        if (hadHint || liveMods != 0)
            repaint();
    }

    // Marca bajo el ratón (se resalta: la rueda la cambia, doble clic abre su menú)
    {
        auto mh = markAt (e.position);
        if (mh.markId == 0)
            mh = programAt (e.position);
        if (mh.markId != hoverMark)
        {
            hoverMark = mh.markId;
            repaint();
        }
        if (const int tt = tempoMarkAt (e.position); tt != hoverTempoTick)
        {
            hoverTempoTick = tt;
            repaint();
        }
        hoverTargetsAt (e.position);
        // Nota bajo el ratón: en rojo, para saber cuál se va a tocar
        const auto nh = mh.markId == 0 ? noteAt (e.position).noteId : 0u;
        if (nh != hoverNote)
        {
            hoverNote = nh;
            repaint();
        }
    }

    const int ti = trackAtY ((int) e.position.y);
    if (ti < 0 || project.tool != Tool::Note || e.position.x < clefZoneWidth() || labelHitArea (ti).contains (e.position))
    {
        if (hoverTrack >= 0) { hoverTrack = -1; repaint(); }
        return;
    }

    const float headW = music.width (glyph::headBlack, sp);
    hoverTrack = ti;
    hoverStaff = staffAtY (ti, e.position.y);
    {
        hoverTick = slotNear (tickForX (e.position.x - headW * 0.5f), project.inputLength());
    }
    hoverStep = staffPos (ti, hoverStaff, measureOf (hoverTick)).stepForY (e.position.y);
    if (soundOnAim && onPreview)
    {
        // Escuchar la nota que se va a escribir, cada vez que cambia de altura
        const int pitch = pitchForStaffStep (ti, hoverStep, hoverStaff, hoverTick);
        if (pitch != lastAimPitch)
        {
            lastAimPitch = pitch;
            onPreview (pitch);
        }
    }
    repaint();
}

void ScoreCanvas::mouseExit (const juce::MouseEvent&)
{
    const GuideRefresh guideRefresh { *this };
    mouseInside = false;
    hoverTrack = -1;
    hoverNote = 0;
    hoverTargetsAt ({}); // (fuera: todo se va, despacio)
    repaint();
}

void ScoreCanvas::applyClef (const PartHit& part, Clef c)
{
    const auto& t = project.song.tracks[(size_t) part.track];
    if (! part.header)
    {
        project.setClefChange (part.track, part.staff, part.measure, c);
        return;
    }
    // En la cabecera: la clave que rige en lo que se ve (la de la pista, o el último cambio)
    const int from = project.clefSegmentStart (part.track, part.staff, part.measure);
    if (from >= 0)
        project.setClefChange (part.track, part.staff, from, c);
    else if (t.numStaves() == 1)
        project.setClef (part.track, c);
    else
        project.setClefChange (part.track, part.staff, 0, c);
}

void ScoreCanvas::applyMeter (const PartHit& part, TimeSig ts)
{
    project.setMeterAt (part.header ? project.meterSegmentStart (part.measure) : part.measure, ts);
}

const Shortcuts& ScoreCanvas::keys() const
{
    static const Shortcuts factory;
    return shortcuts != nullptr ? *shortcuts : factory;
}

juce::Rectangle<float> ScoreCanvas::partBounds (const PartHit& part) const
{
    if (part.part == Part::None || part.track < 0)
        return {};
    const auto& song = project.song;
    const auto& t = song.tracks[(size_t) part.track];
    const auto pos = staffPos (part.track, part.staff, part.header ? -1 : part.measure);
    const float top = pos.lineY (4), mid = pos.lineY (2), bottom = pos.bottomY;
    auto vertical = [&] (float x, float w)
    {
        switch (part.part)
        {
            case Part::TimeNum: return juce::Rectangle<float> (x, top - 2.0f, w, mid - top + 2.0f);
            case Part::TimeDen: return juce::Rectangle<float> (x, mid, w, bottom - mid + 2.0f);
            case Part::Clef:    return juce::Rectangle<float> (x, top - sp * 1.6f, w, bottom - top + sp * 3.0f);
            default:            return juce::Rectangle<float> (x, top - sp * 0.8f, w, bottom - top + sp * 1.6f);
        }
    };
    if (part.header)
    {
        const auto h = headerLayout();
        switch (part.part)
        {
            case Part::Clef: return vertical (h.clefX - 3.0f, h.keyX - h.clefX + 1.0f);
            case Part::Key:  return vertical (h.keyX - 2.0f, juce::jmax (sp, h.timeX - h.keyX));
            case Part::TimeNum:
            case Part::TimeDen:
                return vertical (h.timeX - 2.0f, timeSigWidth (song.timeSigAt (measureOf (scrollTick))) + 4.0f);
            case Part::None: break;
        }
        return {};
    }
    const float barX = xForTick ((double) song.measureStart (part.measure));
    float left = barX;
    if (song.meterChanges.count (part.measure))
        left = barX - timeSigWidth (song.timeSigAt (part.measure)) - sp * 0.4f;
    if (part.part == Part::TimeNum || part.part == Part::TimeDen)
        return vertical (left - 2.0f, barX - left + 2.0f);
    const float w = music.width (clefGlyph (t.clefFor (part.staff, part.measure)), sp * 0.78f);
    return vertical (left - w - sp * 0.6f, w + sp * 0.5f);
}

ScoreCanvas::WheelHit ScoreCanvas::wheelTargetAt (juce::Point<float> p) const
{
    WheelHit h;
    if (const auto part = partAt (p); part.part != Part::None)
    {
        h.part = part;
        h.target = part.part == Part::Clef ? WheelTarget::Clef
                 : part.part == Part::Key  ? WheelTarget::Key
                 : part.part == Part::TimeNum ? WheelTarget::MeterNum : WheelTarget::MeterDen;
        h.bounds = partBounds (part);
        return h;
    }
    if (const auto n = noteAt (p); n.noteId != 0)
    {
        const auto& t = project.song.tracks[(size_t) n.track];
        if (const auto* note = t.findNote (n.noteId))
        {
            h.note = n;
            h.target = WheelTarget::Note;
            const auto pos = staffPos (n.track, t.staffForPitch (note->pitch), measureOf (note->start));
            const float x = xForTick (note->start), y = pos.yForStep (displayStep (t, *note));
            const float headW = music.width (glyph::headBlack, sp);
            h.bounds = { x - 3.0f, y - sp * 0.8f, headW + 6.0f, sp * 1.6f };
            return h;
        }
    }
    if (const auto ph = programAt (p); ph.markId != 0)
    {
        for (auto& e : project.song.tracks[(size_t) ph.track].events)
            if (e.id == ph.markId)
                h.bounds = programBounds (ph.track, e).expanded (2.0f);
        h.mark = ph;
        h.target = WheelTarget::Program;
        return h;
    }
    if (const auto mh = markAt (p); mh.markId != 0)
    {
        if (const auto* m = project.findMark (mh.track, mh.markId))
        {
            if (m->type == Mark::Type::Dynamic) h.target = WheelTarget::Dynamic;
            else if (m->type == Mark::Type::Crescendo || m->type == Mark::Type::Decrescendo) h.target = WheelTarget::Hairpin;
            else if (m->type == Mark::Type::Slur) h.target = WheelTarget::Slur;
            else return {};
            h.mark = mh;
            h.bounds = markBounds (mh.track, *m).expanded (3.0f);
        }
    }
    return h;
}

void ScoreCanvas::doWheel (WheelAction a, const WheelHit& hit, int dir, float anchorX, float delta)
{
    const auto& song = project.song;
    switch (a)
    {
        case WheelAction::ClefOctave:
        case WheelAction::ClefType:
        {
            const auto& t = song.tracks[(size_t) hit.part.track];
            const Clef cur = t.clefFor (hit.part.staff, hit.part.measure);
            Clef next = cur;
            if (isPercussion (cur)) // la de percusión: de cinco líneas o de una
                next = a == WheelAction::ClefOctave ? cur : dir > 0 ? Clef::Percussion : Clef::PercussionLine;
            else if (a == WheelAction::ClefType)
            {
                // sol -> do (contralto) -> do (tenor) -> fa (conserva el 8va o el 8vb)
                const int octave = clefOctave (cur);
                const Clef plain = clefWithoutOctave (cur);
                const Clef order[] = { Clef::Treble, Clef::Alto, Clef::Tenor, Clef::Bass };
                int idx = 0;
                for (int k = 0; k < 4; ++k)
                    if (order[k] == plain)
                        idx = k;
                next = clefWithOctave (order[juce::jlimit (0, 3, idx - dir)], octave);
            }
            else
            {
                // sin octava -> 8va -> 8vb -> sin octava (hacia arriba o hacia abajo con la rueda)
                const int octave = clefOctave (cur);
                next = clefWithOctave (cur, octave == 0 ? (dir > 0 ? 1 : -1) : (octave == 1 ? (dir > 0 ? -1 : 0) : (dir > 0 ? 0 : 1)));
            }
            if (next != cur)
                applyClef (hit.part, next);
            return;
        }
        case WheelAction::KeyFifths:
            project.setKeySignature (juce::jlimit (-7, 7, song.keyFifths + dir));
            return;
        case WheelAction::MeterNum:
        case WheelAction::MeterDen:
        {
            auto ts = song.timeSigAt (hit.part.measure);
            if (a == WheelAction::MeterNum) ts.num = juce::jlimit (1, 32, ts.num + dir);
            else                            ts.den = dir > 0 ? juce::jmin (32, ts.den * 2) : juce::jmax (1, ts.den / 2);
            applyMeter (hit.part, ts);
            return;
        }
        case WheelAction::NoteArticulation:
        case WheelAction::NoteVelocity:
        case WheelAction::NoteFill:
        {
            auto& t = project.song.tracks[(size_t) hit.note.track];
            const auto* hovered = t.findNote (hit.note.noteId);
            if (hovered == nullptr)
                return;
            // La nota de debajo del ratón; si está seleccionada, todas las seleccionadas
            const bool all = project.selection.count (hovered->id) > 0;
            static const int cycle[] = { 0, art::Staccato, art::Staccato | art::Tenuto, art::Tenuto, art::Accent, art::Marcato, art::Staccatissimo };
            int nextArt = 0;
            if (a == WheelAction::NoteArticulation)
            {
                int idx = 0;
                for (int k = 0; k < 7; ++k)
                    if (cycle[k] == hovered->articulation) idx = k;
                nextArt = cycle[(idx + (dir > 0 ? 1 : 6)) % 7];
            }
            project.checkpoint();
            auto apply = [&] (Track& track, Note& n)
            {
                if (a == WheelAction::NoteArticulation) n.articulation = nextArt;
                // La fuerza: lo que suena, 5 más o 5 menos (bajo una dinámica, la nota guarda el matiz que haga falta)
                else if (a == WheelAction::NoteVelocity)
                {
                    const auto ctx = project.song.playContext (track);
                    const int now = juce::jlimit (1, 127, track.playedVelocity (n, 1.0, ctx.typical, ctx.nuance, ctx.dynamics));
                    dynamicsFromPlaying::setSounding (project.song, track, n, now + dir * 5);
                }
                else n.fill = juce::jlimit (10, 100, n.fill + dir * 5);
            };
            if (all)
                project.forEachSelected ([&] (Track& track, Note& n) { apply (track, n); });
            else if (auto* n = t.findNote (hit.note.noteId))
                apply (t, *n);
            project.notifyChanged();
            // Que se note: el valor en la barra de estado (y la fuerza, además, se oye)
            if (const auto* n = project.song.tracks[(size_t) hit.note.track].findNote (hit.note.noteId))
            {
                if (a == WheelAction::NoteVelocity)
                {
                    playContexts.clear();
                    const int sounding = soundingVelocity (hit.note.track, *n);
                    if (onNotice) onNotice (txt ("Fuerza (velocidad): suena ") + juce::String (sounding)
                                            + (all ? txt (" (y las elegidas)") : juce::String()));
                    if (onPreviewVelocity) onPreviewVelocity (n->pitch, sounding); // como va a sonar
                }
                else if (a == WheelAction::NoteFill && onNotice)
                    onNotice (txt ("Cuánto suena: ") + juce::String (n->fill) + " %" + (all ? txt (" (y las elegidas)") : juce::String()));
            }
            return;
        }
        case WheelAction::NoteAlter:
        {
            auto& t = project.song.tracks[(size_t) hit.note.track];
            if (auto* n = t.findNote (hit.note.noteId); n != nullptr && t.percussion != 0)
            {
                // Un golpe: otro de los sonidos que van en su mismo sitio (caja, aro, palmas...)
                const int pitch = drumStaff (t).nextAt (n->pitch, dir);
                if (pitch == n->pitch)
                    return;
                project.checkpoint();
                n = t.findNote (hit.note.noteId);
                n->pitch = pitch;
                n->spelling = 0;
                t.sortNotes();
                project.notifyChanged();
                if (onNotice) onNotice (percussion::noteLabel (t, pitch, 0, 0));
                if (onPreview) onPreview (pitch);
            }
            else if (n != nullptr)
            {
                // La misma nota con otra alteración (bb, b, becuadro, #, ##)
                const int offset = Track::displayOffsetFor (t.clefFor (t.staffForPitch (n->pitch), measureOf (n->start)));
                const auto sp_ = spell (n->pitch + offset, project.song.keyFifths, n->spelling);
                const int alter = juce::jlimit (-2, 2, sp_.alter + dir);
                if (alter == sp_.alter)
                    return;
                const int pitch = midiFromStep (sp_.step(), alter) - offset;
                if (pitch < 0 || pitch > 127)
                    return;
                project.checkpoint();
                n = t.findNote (hit.note.noteId);
                n->pitch = pitch;
                n->spelling = kExactAlterBase + alter;
                t.sortNotes();
                project.notifyChanged();
                if (onPreview) onPreview (pitch);
            }
            return;
        }
        case WheelAction::NoteStretch:
        case WheelAction::NoteDuration:
        {
            auto& t = project.song.tracks[(size_t) hit.note.track];
            if (auto* n = t.findNote (hit.note.noteId); n != nullptr && project.selection.count (n->id) > 0 && project.selection.size() > 1)
            {
                // Varias seleccionadas: todas el doble o la mitad. Con la de la figura (Ctrl), sin moverlas;
                // con la de estirar (Ctrl+Mayús), además se recolocan (cuatro negras seguidas pasan a cuatro
                // corcheas seguidas, en medio compás)
                const bool move = a == WheelAction::NoteStretch;
                const double factor = dir > 0 ? 2.0 : 0.5;
                int anchor = std::numeric_limits<int>::max();
                bool fits = true;
                project.forEachSelected ([&] (Track&, Note& x)
                {
                    anchor = std::min (anchor, x.start);
                    const double len = x.length * factor;
                    if (len < kPPQ / 16.0 - 0.5 || len > kPPQ * 6.0 + 0.5 || std::abs (len - std::round (len)) > 0.01)
                        fits = false;
                });
                if (! fits)
                    return;
                project.checkpoint();
                project.forEachSelected ([&] (Track&, Note& x)
                {
                    if (move)
                        x.start = anchor + (int) std::lround ((x.start - anchor) * factor);
                    x.length = (int) std::lround (x.length * factor);
                });
                for (auto& tr : project.song.tracks)
                    tr.sortNotes();
                project.notifyChanged();
                return;
            }
            if (auto* n = t.findNote (hit.note.noteId))
            {
                // Figura más larga / más corta (conserva el puntillo)
                const int figures[] = { kPPQ * 4, kPPQ * 2, kPPQ, kPPQ / 2, kPPQ / 4, kPPQ / 8, kPPQ / 16 };
                int idx = 6;
                bool dotted = false;
                const int seen = percussion::writtenLength (song, t, *n); // (un golpe de un MIDI se ve más largo de lo que dura)
                for (int k = 0; k < 7; ++k)
                {
                    if (seen == figures[k] + figures[k] / 2) { idx = k; dotted = true; break; }
                    if (seen >= figures[k]) { idx = k; break; }
                }
                const int next = juce::jlimit (0, 6, idx - dir);
                const int length = figures[next] + (dotted ? figures[next] / 2 : 0);
                if (length != n->length)
                {
                    project.checkpoint();
                    n = t.findNote (hit.note.noteId);
                    n->length = length;
                    project.notifyChanged();
                }
            }
            return;
        }
        case WheelAction::Program:
            for (auto& ev : project.song.tracks[(size_t) hit.mark.track].events)
                if (ev.id == hit.mark.markId)
                {
                    const int tick = ev.tick, prog = juce::jlimit (0, 127, ev.data1 + dir);
                    project.setProgramAt (hit.mark.track, tick, prog);
                    for (auto& ev2 : project.song.tracks[(size_t) hit.mark.track].events)
                        if (ev2.tick == tick && ev2.type == MidiEvent::Type::ProgramChange)
                            hoverMark = ev2.id;
                    break;
                }
            return;
        case WheelAction::Dynamic:
        case WheelAction::Hairpin:
            if (auto* m = project.findMark (hit.mark.track, hit.mark.markId))
            {
                if (m->type == Mark::Type::Dynamic)
                    project.changeMark (hit.mark.track, hit.mark.markId, m->type, juce::jlimit (0, kNumDynamics - 1, m->value + dir));
                else
                    project.changeMark (hit.mark.track, hit.mark.markId, dir > 0 ? Mark::Type::Crescendo : Mark::Type::Decrescendo, m->value);
            }
            return;
        case WheelAction::DynamicEffect:
        case WheelAction::HairpinEffect:
            // Arriba: manda; abajo: solo representa lo leído (nada suena distinto al cambiarlo)
            project.setMarkEffect (hit.mark.track, hit.mark.markId, dir > 0);
            if (const auto* m = project.findMark (hit.mark.track, hit.mark.markId))
                if (onNotice) onNotice (m->showOnly ? txt ("Solo representa lo leído (sin efecto)") : txt ("Con efecto: manda sobre sus notas"));
            return;
        case WheelAction::HairpinLength:
        case WheelAction::SlurLength:
            if (auto* m = project.findMark (hit.mark.track, hit.mark.markId))
            {
                // Su duración, como la figura de una nota: el regulador, de pulso en pulso (el del compás
                // donde acaba); la ligadura de expresión, hasta la nota siguiente o la anterior
                const int end = m->tick + m->value;
                int newEnd = end;
                if (a == WheelAction::HairpinLength)
                {
                    const auto ts = song.timeSigAt (measureOf (juce::jmax (m->tick, end - 1)));
                    const int beat = juce::jmax (1, kPPQ * 4 / juce::jmax (1, ts.den));
                    newEnd = dir > 0 ? (end / beat + 1) * beat : ((end - 1) / beat) * beat;
                    if (newEnd - m->tick < beat) return; // al menos un pulso
                }
                else
                {
                    // Las notas de la pista (por dónde empiezan), sin repetir los acordes
                    std::vector<int> starts;
                    for (auto& n : song.tracks[(size_t) hit.mark.track].notes)
                        if (n.start > m->tick && (starts.empty() || starts.back() != n.start))
                            starts.push_back (n.start);
                    std::sort (starts.begin(), starts.end());
                    starts.erase (std::unique (starts.begin(), starts.end()), starts.end());
                    if (dir > 0)
                    {
                        const auto it = std::upper_bound (starts.begin(), starts.end(), end);
                        if (it == starts.end()) return;
                        newEnd = *it;
                    }
                    else
                    {
                        const auto it = std::lower_bound (starts.begin(), starts.end(), end);
                        if (it == starts.begin()) return; // ya llega a la nota siguiente a la primera
                        newEnd = *std::prev (it);
                    }
                }
                if (newEnd != end && newEnd > m->tick)
                    project.changeMark (hit.mark.track, hit.mark.markId, m->type, newEnd - m->tick);
            }
            return;
        case WheelAction::ZoomZone:
        {
            // Tamaño de toda la partitura (pentagramas y separación)
            const double before = scoreZoom;
            setScoreZoom (scoreZoom * (dir > 0 ? 1.1 : 1.0 / 1.1));
            if (! juce::exactlyEqual (before, scoreZoom))
                zoom (scoreZoom / before, anchorX);
            if (onViewChanged) onViewChanged();
            return;
        }
        case WheelAction::ZoomWidth:
            zoom (dir > 0 ? 1.15 : 1.0 / 1.15, anchorX);
            return;
        case WheelAction::ScrollSideways:
            wheelTime (delta);
            return;
        case WheelAction::count: break;
    }
}

void ScoreCanvas::mouseMagnify (const juce::MouseEvent& e, float scaleFactor)
{
    if (scaleFactor > 0.0f && ! juce::exactlyEqual (scaleFactor, 1.0f))
    {
        if (phone)
        {
            const double before = scoreZoom;
            setScoreZoom (scoreZoom * (double) scaleFactor);
            zoom (scoreZoom / before, e.position.x);
            if (onViewChanged) onViewChanged();
            return;
        }
        zoom (scaleFactor, e.position.x);
    }
}

void ScoreCanvas::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel)
{
    if (mouseShortcut && mouseShortcut (e, &wheel)) return;
    if (readOnly && ! listenOnly) { juce::Component::mouseWheelMove (e, wheel); return; }
    const float d = ! juce::exactlyEqual (wheel.deltaY, 0.0f) ? wheel.deltaY : wheel.deltaX;
    const int mods = Shortcuts::modsOf (e.mods);
    // Dos dedos en la pantalla: solo desplazar (nunca cambiar la nota que haya debajo)
    const bool fromTouch = e.source.isTouch();

    if (! juce::exactlyEqual (d, 0.0f) && ! fromTouch)
    {
        const int dir = d > 0 ? 1 : -1;
        // Sobre un símbolo del tempo leído: Alt, cambiarlo (el ♩= de la sección; cuánto frena o aprieta);
        // Alt+Mayús, que mande o que solo represente (como las dinámicas)
        if (! listenOnly && (mods == wheelmods::Alt || mods == (wheelmods::Alt | wheelmods::Shift)))
            if (const auto* tm = readTempoMarkAt (e.position))
            {
                const auto id = tm->id;
                if (mods == wheelmods::Alt)
                    project.changeTempoMark (id, dir);
                else
                {
                    project.setTempoMarkEffect (id, dir > 0);
                    for (auto& m : project.song.tempoMarks)
                        if (m.id == id && onNotice)
                            onNotice (m.showOnly ? txt ("Solo representa lo leído (sin efecto)") : txt ("Con efecto: manda sobre el tempo de lo que abarca"));
                }
                return;
            }
        // Sobre un elemento (nota, clave, armadura, compás, dinámica...) con su combinación (no al escuchar: cambia cosas)
        if (const auto hit = listenOnly ? WheelHit {} : wheelTargetAt (e.position); hit.target != WheelTarget::None)
            if (const auto a = keys().wheelFor (hit.target, mods))
            {
                // Estirar es de varias notas elegidas: sobre una suelta, esa combinación es la de cualquier sitio
                const bool several = hit.target == WheelTarget::Note && project.selection.count (hit.note.noteId) > 0 && project.selection.size() > 1;
                if (*a != WheelAction::NoteStretch || several)
                {
                    doWheel (*a, hit, dir, e.position.x, d);
                    return;
                }
            }
        // En cualquier sitio (zoom, desplazamiento)
        if (mods != 0)
            if (const auto a = keys().wheelFor (WheelTarget::Anywhere, mods))
            {
                doWheel (*a, {}, dir, e.position.x, d);
                return;
            }
    }

    // Alt+rueda en lo blanco (sin nada debajo que la use): avanzar o retroceder por la partitura
    if (! juce::exactlyEqual (d, 0.0f) && ! fromTouch && mods == wheelmods::Alt)
    {
        wheelTime (d);
        return;
    }

    auto* viewport = findParentComponentOfClass<juce::Viewport>();
    const bool canScrollVertically = viewport != nullptr && totalHeight() > viewport->getHeight();

    if (juce::exactlyEqual (wheel.deltaX, 0.0f) && canScrollVertically && (mods == 0 || fromTouch))
    {
        juce::Component::mouseWheelMove (e, wheel);
        return;
    }
    if (mods == 0 || fromTouch || ! juce::exactlyEqual (wheel.deltaX, 0.0f))
    {
        // Rueda sin modificadores sin nada que desplazar en vertical, o rueda horizontal
        // (a los lados, o con los dedos en la pantalla, la partitura sigue a la mano: sin invertir)
        const bool sideways = ! juce::exactlyEqual (wheel.deltaX, 0.0f);
        if (! sideways && ! fromTouch)
        {
            wheelTime (wheel.deltaY);
            return;
        }
        const float delta = sideways ? wheel.deltaX : wheel.deltaY;
        scrollTick = juce::jmax (0.0, scrollTick - delta * visibleTicks() * 0.3);
        if (onViewChanged) onViewChanged();
        repaint();
    }
}

void ScoreCanvas::modifierKeysChanged (const juce::ModifierKeys& m)
{
    if (readOnly) return;
    // Clic en la clave (aún pulsado) y luego Alt: la pista se despega para duplicarla
    if (trackGrab >= 0 && (drag == Drag::None || drag == Drag::Pending) && m.isAltDown() && m.isAnyMouseButtonDown())
        startTrackCopy ((float) getMouseXYRelative().y);
    if (drag == Drag::Move || drag == Drag::Mark)
        updateDragGrid (m);
    const int mods = Shortcuts::modsOf (m);
    if (mods != liveMods)
    {
        liveMods = mods;
        if (mouseInside)
        {
            hoverTargetsAt (hoverPos); // (al pulsar Alt sobre una dinámica, se ve con ella, no con el fundido)
            repaint();
        }
    }
}

bool ScoreCanvas::showingVelocity() const
{
    const auto m = keys().wheelMods (WheelAction::NoteVelocity);
    return mouseInside && liveMods != 0 && m == liveMods && drag == Drag::None;
}

bool ScoreCanvas::showingDynamicsOf (int trackIndex) const
{
    // Con la combinación que la cambia (Alt), enseguida; al pasar el ratón sin teclas, con su fundido
    // (dynamicsAmount)
    if (! mouseInside || liveMods == 0 || drag != Drag::None)
        return false;
    const bool dynamic = liveMods == keys().wheelMods (WheelAction::Dynamic);
    const bool hairpin = liveMods == keys().wheelMods (WheelAction::Hairpin);
    if (! dynamic && ! hairpin)
        return false;
    const auto mh = markAt (hoverPos);
    if (mh.markId == 0 || mh.track != trackIndex)
        return false;
    if (const auto* m = project.findMark (mh.track, mh.markId))
        return (dynamic && m->type == Mark::Type::Dynamic)
            || (hairpin && (m->type == Mark::Type::Crescendo || m->type == Mark::Type::Decrescendo));
    return false;
}

void ScoreCanvas::paintWheelHint (juce::Graphics& g)
{
    if (! mouseInside || liveMods == 0 || drag != Drag::None)
        return;
    const auto hit = wheelTargetAt (hoverPos);
    if (hit.target == WheelTarget::None)
        return;
    const auto action = keys().wheelFor (hit.target, liveMods);
    if (! action)
        return;

    // Con Ctrl, un color; con el resto (Alt, Mayús), otro
    const auto colour = (liveMods & wheelmods::Ctrl) ? juce::Colour (0xffe8770b) : juce::Colour (0xff1a73e8);
    const auto r = hit.bounds.isEmpty() ? juce::Rectangle<float> (hoverPos.x - 8, hoverPos.y - 8, 16, 16) : hit.bounds;
    g.setColour (colour.withAlpha (0.16f));
    g.fillRoundedRectangle (r, 3.0f);
    g.setColour (colour.withAlpha (0.9f));
    g.drawRoundedRectangle (r, 3.0f, 1.6f);

    // Etiqueta: lo que hace ahora, y debajo lo que hace con las otras combinaciones
    const auto& defs = Shortcuts::wheelDefs();
    const Track* drums = hit.target == WheelTarget::Note && hit.note.track >= 0 && hit.note.track < (int) project.song.tracks.size()
                             && project.song.tracks[(size_t) hit.note.track].percussion != 0 ? &project.song.tracks[(size_t) hit.note.track] : nullptr;
    const bool drumClef = hit.target == WheelTarget::Clef && project.song.tracks[(size_t) hit.part.track].percussion != 0;
    auto hintOf = [&] (WheelAction a)
    {
        if (a == WheelAction::NoteAlter && drums != nullptr) return txt ("otro sonido en el mismo sitio");
        if (drumClef) return a == WheelAction::ClefType ? txt ("percusión de cinco líneas / de una") : txt ("nada en la de percusión");
        return txt (defs[(size_t) a].hint);
    };
    juce::String main = Shortcuts::modsText (liveMods) + ": " + hintOf (*action);
    if (*action == WheelAction::NoteAlter && drums != nullptr)
        if (const auto* n = drums->findNote (hit.note.noteId))
            main << "   (" << percussion::noteLabel (*drums, n->pitch, 0, 0) << ")";
    // La fuerza: el valor de la nota de debajo (0 a 127, lo que va en el MIDI)
    if (*action == WheelAction::NoteVelocity && hit.note.track >= 0 && hit.note.track < (int) project.song.tracks.size())
        if (const auto* n = project.song.tracks[(size_t) hit.note.track].findNote (hit.note.noteId))
        {
            const int sounding = soundingVelocity (hit.note.track, *n);
            main = Shortcuts::modsText (liveMods) + ": " + txt ("fuerza: suena") + " " + juce::String (sounding) + " / 127"
                 + "   (" + txt ("rueda: +5 / -5") + ")";
        }
    juce::StringArray others;
    for (auto a : keys().wheelActionsOn (hit.target))
        if (a != *action)
            others.add (Shortcuts::modsText (keys().wheelMods (a)) + ": " + hintOf (a));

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
void ScoreCanvas::afterKeyboardEdit (int previewPitch)
{
    if (previewPitch >= 0 && onPreview)
        onPreview (previewPitch);
    ensureTickVisible (project.cursorTick);
    repaint();
}

bool ScoreCanvas::handlePianoKey (const juce::KeyPress& k)
{
    static const std::pair<juce::juce_wchar, int> keys[] = {
        { 'z', 0 }, { 's', 1 }, { 'x', 2 }, { 'd', 3 }, { 'c', 4 }, { 'v', 5 }, { 'g', 6 },
        { 'b', 7 }, { 'h', 8 }, { 'n', 9 }, { 'j', 10 }, { 'm', 11 }, { ',', 12 }, { 'l', 13 }, { '.', 14 },
        { 'q', 12 }, { '2', 13 }, { 'w', 14 }, { '3', 15 }, { 'e', 16 }, { 'r', 17 }, { '5', 18 },
        { 't', 19 }, { '6', 20 }, { 'y', 21 }, { '7', 22 }, { 'u', 23 }, { 'i', 24 }, { '9', 25 },
        { 'o', 26 }, { '0', 27 }, { 'p', 28 } };

    const auto ch = juce::CharacterFunctions::toLowerCase (k.getTextCharacter());
    const bool shift = k.getModifiers().isShiftDown();

    if (ch == 'a')
    {
        project.enterRest();
        afterKeyboardEdit (-1);
        return true;
    }

    for (auto& [key, offset] : keys)
        if (key == ch)
        {
            const int midi = (project.pianoOctave + 1) * 12 + offset;
            afterKeyboardEdit (project.enterPitch (midi, shift));
            return true;
        }
    return false;
}

bool ScoreCanvas::keyPressed (const juce::KeyPress& k)
{
    if (readOnly) return false;
    // Esc con el regulador: arrastrándolo, lo quita; si no, deja la herramienta
    if (k.getKeyCode() == juce::KeyPress::escapeKey && (drag == Drag::Hairpin || project.tool == Tool::Hairpin))
    {
        if (drag == Drag::Hairpin)
            cancelHairpinDrag();
        else
        {
            project.tool = project.toolBeforeHairpin;
            project.notifyChanged (false);
        }
        updateGuide();
        repaint();
        return true;
    }
    if (onShortcutKey && onShortcutKey (k))
        return true;
    return fixedKeyPressed (k);
}

void ScoreCanvas::changeSelected (WheelAction a, int dir)
{
    // Lo mismo que la rueda encima de lo elegido, sin tener que ir con el ratón
    WheelHit hit;
    const bool onMark = a == WheelAction::Dynamic || a == WheelAction::DynamicEffect || a == WheelAction::Hairpin || a == WheelAction::HairpinEffect
                        || a == WheelAction::HairpinLength || a == WheelAction::SlurLength;
    if (onMark)
    {
        std::vector<MarkHit> marks;
        project.forEachSelectedMark ([&] (int ti, Mark& m)
        {
            const bool dynamic = m.type == Mark::Type::Dynamic, hairpin = m.type == Mark::Type::Crescendo || m.type == Mark::Type::Decrescendo;
            const bool fits = a == WheelAction::Dynamic || a == WheelAction::DynamicEffect ? dynamic
                              : a == WheelAction::SlurLength ? m.type == Mark::Type::Slur : hairpin;
            if (fits) marks.push_back ({ ti, m.id });
        });
        for (auto& m : marks)
        {
            hit.mark = m;
            doWheel (a, hit, dir, 0.0f, (float) dir);
        }
        if (marks.empty() && onNotice)
            onNotice (txt ("Elige antes el símbolo en la partitura (un clic)"));
        repaint();
        return;
    }
    if (a == WheelAction::NoteAlter)
    {
        // Todas las elegidas, cada una con su alteración siguiente
        std::vector<Hit> notes;
        for (int ti = 0; ti < (int) project.song.tracks.size(); ++ti)
            for (auto& n : project.song.tracks[(size_t) ti].notes)
                if (project.selection.count (n.id) > 0)
                    notes.push_back ({ ti, n.id });
        for (auto& n : notes)
        {
            hit.note = n;
            doWheel (a, hit, dir, 0.0f, (float) dir);
        }
        if (! notes.empty()) return;
    }
    for (int ti = 0; ti < (int) project.song.tracks.size() && hit.note.track < 0; ++ti)
        for (auto& n : project.song.tracks[(size_t) ti].notes)
            if (project.selection.count (n.id) > 0)
            {
                hit.note = { ti, n.id };
                break;
            }
    if (hit.note.track < 0)
    {
        if (onNotice) onNotice (txt ("Elige antes las notas"));
        return;
    }
    doWheel (a, hit, dir, 0.0f, (float) dir);
    repaint();
}

void ScoreCanvas::scrollBy (double screens)
{
    scrollTick = juce::jmax (0.0, scrollTick + screens * visibleTicks());
    if (onViewChanged) onViewChanged();
    repaint();
}

bool ScoreCanvas::runAction (const juce::String& id)
{
    auto previewSelection = [this]
    {
        int pitch = -1;
        project.forEachSelected ([&] (Track&, Note& n) { pitch = std::max (pitch, n.pitch); });
        return pitch;
    };
    auto setTool = [this] (Tool t) { project.tool = t; project.notifyChanged (false); repaint(); return true; };
    auto setFigure = [this] (int ticks) { project.setDuration (ticks); repaint(); return true; };
    auto accidental = [&] (int a) { project.applyAccidentalToSelection (a); afterKeyboardEdit (previewSelection()); return true; };

    if (id == "herramienta.seleccionar") return setTool (Tool::Select);
    if (id == "herramienta.nota")        return setTool (Tool::Note);
    if (id == "herramienta.goma")        return setTool (Tool::Eraser);
    if (id == "herramienta.tijeras")     return setTool (Tool::Scissors);
    if (id == "herramienta.pegamento")   return setTool (Tool::Glue);
    if (id == "herramienta.copiar")      return setTool (Tool::Copy);
    if (id == "figura.redonda")     return setFigure (kPPQ * 4);
    if (id == "figura.blanca")      return setFigure (kPPQ * 2);
    if (id == "figura.negra")       return setFigure (kPPQ);
    if (id == "figura.corchea")     return setFigure (kPPQ / 2);
    if (id == "figura.semicorchea") return setFigure (kPPQ / 4);
    if (id == "figura.fusa")        return setFigure (kPPQ / 8);
    if (id == "figura.semifusa")    return setFigure (kPPQ / 16);
    if (id == "figura.puntillo")    { project.toggleDot(); repaint(); return true; }
    if (id == "figura.tresillo")    { project.toggleTriplet(); repaint(); return true; }
    if (id == "nota.ligar")         { project.stepEntry.tieToLast = ! project.stepEntry.tieToLast; project.notifyChanged (false); repaint(); return true; }
    if (id == "nota.silencio")      { project.enterRest(); afterKeyboardEdit (-1); return true; }
    if (id == "alteracion.sostenido") return accidental (1);
    if (id == "alteracion.bemol")     return accidental (-1);
    if (id == "alteracion.becuadro")  return accidental (2);
    if (id == "alteracion.enarmonico") { project.flipEnharmonicSelection(); repaint(); return true; }
    return false;
}

bool ScoreCanvas::fixedKeyPressed (const juce::KeyPress& k)
{
    const auto mods = k.getModifiers();
    const int code = k.getKeyCode();
    const bool shift = mods.isShiftDown(), ctrl = mods.isCommandDown(), alt = mods.isAltDown();

    auto previewSelection = [this]
    {
        int pitch = -1;
        project.forEachSelected ([&] (Track&, Note& n) { pitch = std::max (pitch, n.pitch); });
        return pitch;
    };

    if (code == juce::KeyPress::upKey || code == juce::KeyPress::downKey)
    {
        const int dir = code == juce::KeyPress::upKey ? 1 : -1;
        if (! project.selection.empty())
        {
            if (alt) project.moveSelectionDiatonic (dir);
            else     project.transposeSelection (ctrl ? 12 * dir : dir);
            afterKeyboardEdit (previewSelection());
        }
        else
        {
            project.setCurrentTrack (project.currentTrack - dir);
            repaint();
        }
        return true;
    }

    if (code == juce::KeyPress::leftKey || code == juce::KeyPress::rightKey)
    {
        const int dir = code == juce::KeyPress::rightKey ? 1 : -1;
        if (alt)       project.shiftSelection (dir * project.gridTicks());
        else if (ctrl) project.jumpToNote (dir);
        else           project.moveCursor (dir, shift);
        afterKeyboardEdit (project.selection.empty() || shift ? -1 : previewSelection());
        return true;
    }

    if (code == juce::KeyPress::homeKey) { project.setCursor (0); scrollTick = 0; if (onViewChanged) onViewChanged(); repaint(); return true; }
    if (code == juce::KeyPress::endKey)  { project.setCursor (project.song.endTick()); afterKeyboardEdit (-1); return true; }

    if (code == juce::KeyPress::pageUpKey || code == juce::KeyPress::pageDownKey)
    {
        const int dir = code == juce::KeyPress::pageUpKey ? 1 : -1;
        if (project.pianoMode)
        {
            project.pianoOctave = juce::jlimit (0, 8, project.pianoOctave + dir);
            project.notifyChanged (false);
        }
        else
        {
            scrollTick = juce::jmax (0.0, scrollTick - dir * visibleTicks() * 0.8);
            if (onViewChanged) onViewChanged();
            repaint();
        }
        return true;
    }

    if (code == juce::KeyPress::tabKey && ! ctrl && ! alt)
    {
        project.setCurrentTrack (project.currentTrack + (shift ? -1 : 1));
        repaint();
        return true;
    }

    if (code == juce::KeyPress::escapeKey)
    {
        project.clearSelection();
        project.pendingAccidental = 0;
        project.notifyChanged (false);
        repaint();
        return true;
    }

    if (code == juce::KeyPress::backspaceKey && ! ctrl && ! alt) { project.backspace(); afterKeyboardEdit (-1); return true; }

    if (ctrl || alt)
        return false; // el resto de combinaciones son atajos (personalizables)
    if (code >= juce::KeyPress::F1Key && code <= juce::KeyPress::F12Key)
        return false;

    if (project.pianoMode)
        return handlePianoKey (k);

    // Letras de las notas (Mayús = añadir al acorde)
    const auto ch = juce::CharacterFunctions::toLowerCase (k.getTextCharacter());
    static const juce::String letters ("cdefgab");
    const int letter = ch != 0 ? letters.indexOfChar (ch) : -1;
    if (letter >= 0)
    {
        afterKeyboardEdit (project.enterLetter (letter, shift));
        return true;
    }
    return false;
}

//==============================================================================
Ruler::Ruler (Project& p, ScoreCanvas& c) : project (p), canvas (c) {}

void Ruler::paint (juce::Graphics& g)
{
    // Con el tinte de su zona del tema («Regla»): fondo teñido; marcas y números legibles encima
    style::Tint tint;
    if (auto* tinted = dynamic_cast<const style::TintedLook*> (&getLookAndFeel()))
        tint = tinted->tint;
    const auto ink = tint.ink (juce::Colours::black);
    // Sin tinte, blanca como siempre; con tinte, del mismo color que las demás zonas con ese tinte
    // (el blanco puro no toma color)
    g.fillAll (tint.isNeutral() ? juce::Colours::white : tint.apply (style::face));
    g.setColour (juce::Colour (0xff808080));
    g.drawHorizontalLine (getHeight() - 1, 0.0f, (float) getWidth());

    juce::Graphics::ScopedSaveState state (g);
    g.reduceClipRegion (leftInset + canvas.clefZoneWidth(), 0, getWidth(), getHeight());

    const auto& song = project.song;
    const int first = juce::jmax (0, (int) canvas.scrollTick);
    const int last = (int) (canvas.scrollTick + canvas.visibleTicks()) + kPPQ * 8;

    // Bucle: franja de color suave, con sus bordes marcados
    if (song.loopStart >= 0)
    {
        const juce::Colour loopColour (0xff2f7fe0);
        const float x1 = std::floor ((float) leftInset + canvas.xForTick (song.loopStart)) + 0.5f;
        const float h = (float) getHeight();
        if (song.hasLoop())
        {
            const float x2 = std::floor ((float) leftInset + canvas.xForTick (song.loopEnd)) + 0.5f;
            g.setColour (loopColour.withAlpha (0.16f));
            g.fillRect (juce::Rectangle<float> (x1, 0.0f, x2 - x1, h - 1.0f));
            g.setColour (loopColour.withAlpha (0.75f));
            g.fillRect (juce::Rectangle<float> (x1, 0.0f, x2 - x1, 2.0f));
            for (float x : { x1, x2 })
                g.drawLine (x, 0.0f, x, h - 1.0f, 1.2f);
        }
        else
        {
            // A medio marcar: solo el principio (falta Alt+clic en el final)
            g.setColour (loopColour.withAlpha (0.75f));
            g.drawLine (x1, 0.0f, x1, h - 1.0f, 1.2f);
            g.fillRect (juce::Rectangle<float> (x1, 0.0f, 7.0f, 2.0f));
            g.setColour (loopColour.withAlpha (0.12f));
            g.fillRect (juce::Rectangle<float> (x1, 0.0f, 14.0f, h - 1.0f));
        }
    }

    // Una raya: un punto de ancho, encajada en los puntos de la pantalla (a medias entre dos saldría más ancha y más
    // clara que las otras). Devuelve dónde ha quedado
    const float pixels = juce::jmax (1.0f, g.getInternalContext().getPhysicalPixelScaleFactor());
    auto mark = [&] (int tick, int level)
    {
        static constexpr float lengths[] = { 1.0f, 0.5f, 0.33f, 0.2f, 0.12f }, opacity[] = { 1.0f, 0.78f, 0.55f, 0.4f, 0.28f };
        const float x = ScoreCanvas::crispX (*this, g, (float) leftInset + canvas.xForTick (tick));
        const float h = (float) getHeight() - 1.0f, len = std::round (h * lengths[level]);
        g.setColour (ink.withMultipliedAlpha (opacity[level]));
        g.fillRect (juce::Rectangle<float> (x, h - len, std::round (pixels) / pixels, len));
        return x;
    };

    // Las muescas son los sitios de la figura que manda (la elegida o, arrastrando, la de la nota): ninguna es más
    // pequeña que lo que dura. Todas las rayas, del mismo grosor: las distinguen el largo y la opacidad. El compás, de
    // arriba abajo y negro; una muesca en un tiempo, media regla; entre tiempos, más corta y más clara; y un tiempo
    // donde esa figura no puede empezar, solo una raya baja y clara, para orientarse
    const int figure = canvas.rulerFigure();
    g.setFont (juce::FontOptions (13.0f));
    for (int m = song.measureAt (first); song.measureStart (m) <= last; ++m)
    {
        const int start = song.measureStart (m), beat = song.timeSigAt (m).beat(), end = song.measureStart (m + 1);
        const auto slots = canvas.slotsFor (m, figure);
        for (int t = start; t < end; t += beat)
        {
            const bool bar = t == start;
            const float x = mark (t, bar ? 0 : std::binary_search (slots.begin(), slots.end(), t - start) ? 1 : 3);
            g.setColour (ink);
            g.setFont (juce::FontOptions (13.0f, juce::Font::bold));
            if (bar)
                g.drawText (juce::String (m + 1), juce::Rectangle<float> (x + 3, 2, 40, 14), juce::Justification::centredLeft);
        }
        // Entre tiempos (tan juntas que no se distinguen, solo las que se puedan)
        int keep = slots.size() > 1 ? slots[1] - slots[0] : beat;
        while (keep < beat && keep * canvas.pxPerTick < 4.0) keep *= 2;
        for (const int s : slots)
            if (const int rest = s % beat; rest != 0 && rest % keep == 0)
                mark (start + s, rest * 2 == beat || (rest * 3) % beat == 0 ? 2 : (rest * 4) % beat == 0 ? 3 : 4);
    }

    // Con el lápiz: lo que ocupa la figura elegida donde se va a poner
    const auto blue = ink.getPerceivedBrightness() > 0.5f ? juce::Colour (0xff8fd0ff) : juce::Colour (0xff0a5fd0);
    if (project.tool == Tool::Note && canvas.activeDragGrid <= 0)
    {
        if (const int at = canvas.guideTick(); at >= 0)
        {
            const float x1 = (float) leftInset + canvas.xForTick (at), x2 = (float) leftInset + canvas.xForTick (at + project.inputLength());
            g.setColour (blue.withAlpha (0.28f));
            g.fillRect (juce::Rectangle<float> (x1, 0.0f, x2 - x1, (float) getHeight() - 1.0f));
        }
    }

    // Arrastrando con más resolución: sus marcas, en azul, y cuál es
    if (const int dg = canvas.activeDragGrid; dg > 0)
    {
        g.setColour (juce::Colour (0xff0a5fd0));
        // (arrastrando notas, las muescas de la regla ya son esas: esto es para los símbolos)
        for (int m = song.measureAt (first); canvas.rulerFigure() != dg && song.measureStart (m) <= last; ++m)
            for (int t = song.measureStart (m) + dg; t < song.measureStart (m + 1); t += dg)
            {
                const float x = (float) leftInset + canvas.xForTick (t);
                g.fillRect (juce::Rectangle<float> (x, 2.0f, 1.0f, 5.0f));
            }
        g.setFont (juce::FontOptions (11.0f, juce::Font::bold));
        const auto label = (canvas.activeDragCopy ? txt ("Copiar · ") : juce::String())
                           + (canvas.dragInfo.isNotEmpty() ? canvas.dragInfo : txt ("Arrastre: ") + ScoreCanvas::gridName (dg));
        const auto area = juce::Rectangle<float> ((float) getWidth() - 230.0f, 1.0f, 224.0f, 13.0f);
        g.setColour (juce::Colours::white.withAlpha (0.85f));
        g.fillRect (area.withTrimmedLeft (area.getWidth() - (float) juce::GlyphArrangement::getStringWidthInt (g.getCurrentFont(), label) - 6.0f));
        g.setColour (juce::Colour (0xff0a5fd0));
        g.drawText (label, area.withTrimmedRight (3.0f), juce::Justification::centredRight);
    }

    if (const int gt = canvas.guideTick(); gt >= 0)
    {
        // Dónde va a quedar lo que se coloca (la misma línea que en la partitura)
        const float x = std::floor ((float) leftInset + canvas.xForTick (gt)) + 0.5f;
        const bool onBeat = canvas.isOnBeat (gt);
        g.setColour (blue.withAlpha (onBeat ? 0.9f : 0.5f));
        g.drawLine (x, 0.0f, x, (float) getHeight(), 1.0f);
        if (onBeat)
        {
            juce::Path p;   // un rombo pequeño: "en el tiempo"
            const float y = (float) getHeight() * 0.5f;
            p.addQuadrilateral (x, y - 4, x + 4, y, x, y + 4, x - 4, y);
            g.fillPath (p);
        }
    }

    const float cx = (float) leftInset + canvas.xForTick (project.cursorTick);
    g.setColour (blue);
    juce::Path marker;
    marker.addTriangle (cx - 5, 0, cx + 5, 0, cx, 7);
    g.fillPath (marker);

    // Cursor de reproducción: triángulo rojo abajo (donde empieza Reproducir)
    const float px = (float) leftInset + canvas.xForTick (project.playTick);
    const float h = (float) getHeight();
    juce::Path playMarker;
    playMarker.addTriangle (px - 6, h - 1, px + 6, h - 1, px, h - 9);
    g.setColour (juce::Colour (0xffd3202c));
    g.fillPath (playMarker);

    if (getPlayhead)
    {
        const double ph = getPlayhead();
        if (ph >= 0)
        {
            const float px = (float) leftInset + canvas.xForTick (ph);
            g.setColour (juce::Colour (0xffd3202c));
            g.fillRect (juce::Rectangle<float> (px - 1.0f, 0.0f, 2.0f, (float) getHeight()));
        }
    }
}

int Ruler::snappedTick (float x) const
{
    const double tick = canvas.tickForX (x - (float) leftInset);
    const int beat = project.song.beatAt (juce::jmax (0, (int) tick));
    return juce::jmax (0, (int) std::lround (tick / beat) * beat);
}

void Ruler::setLoop (int a, int b)
{
    auto& song = project.song;
    song.loopStart = a;
    song.loopEnd = b;
    project.notifyChanged();
    if (onLoopChanged) onLoopChanged();
    repaint();
}

void Ruler::mouseDown (const juce::MouseEvent& e)
{
    swallowClick = mouseShortcut && mouseShortcut (e, nullptr);
    if (swallowClick)
        return;
    const bool ctrl = e.mods.isCtrlDown() || e.mods.isCommandDown();
    const bool alt = e.mods.isAltDown() && ! ctrl;
    loopGesture = ctrl;
    loopDragging = false;
    zoomGesture = zoomDragging = false;
    auto& song = project.song;
    const int t = snappedTick (e.position.x);
    if (alt)
    {
        // Alt+clic: final del bucle (si queda antes del principio, se cambian)
        if (song.loopStart < 0)
            setLoop (0, t);
        else if (t != song.loopStart)
            setLoop (juce::jmin (song.loopStart, t), juce::jmax (song.loopStart, t));
        return;
    }
    if (ctrl)
    {
        // Ctrl+clic: principio del bucle (Ctrl+arrastrar: el bucle entero; Ctrl+doble clic: quitarlo)
        loopDownTick = t;
        if (e.getNumberOfClicks() >= 2)
        {
            setLoop (-1, -1);
            loopGesture = false;
            return;
        }
        if (song.loopEnd > t) setLoop (t, song.loopEnd);
        else                  setLoop (t, -1);
        return;
    }
    // Clic en la regla: elige desde dónde se reproduce (sin mover el cursor de escritura)
    const int target = snappedTick (e.position.x);
    if (onSetPlayTick) onSetPlayTick (target);
    else project.playTick = target;
    repaint();
    canvas.repaint();
    canvas.grabKeyboardFocus();
    zoomGesture = ! e.mods.isPopupMenu();
    zoomDownScale = canvas.pxPerTick;
    zoomDownTick = canvas.tickForX (e.position.x - (float) leftInset);
}

void Ruler::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel)
{
    if (mouseShortcut && mouseShortcut (e, &wheel)) return;
    // Aquí la rueda solo puede ser el tiempo
    if (Shortcuts::modsOf (e.mods) != 0 || juce::exactlyEqual (wheel.deltaY, 0.0f) || ! juce::exactlyEqual (wheel.deltaX, 0.0f))
        juce::Component::mouseWheelMove (e, wheel);
    else
        canvas.wheelTime (wheel.deltaY);
}

void Ruler::mouseDrag (const juce::MouseEvent& e)
{
    if (swallowClick) return;
    if (zoomGesture && (zoomDragging || e.getDistanceFromDragStart() >= 4))
    {
        // El punto que se pulsó sigue debajo del ratón; cada 60 píxeles hacia abajo (o hacia arriba, invertido), el doble de ancho
        zoomDragging = true;
        const double octaves = (double) (e.position.y - e.mouseDownPosition.y) / (project.options.rulerZoomInverted ? -60.0 : 60.0);
        canvas.zoomTo (zoomDownScale * std::pow (2.0, octaves), zoomDownTick, e.position.x - (float) leftInset);
        return;
    }
    if (! loopGesture || e.getDistanceFromDragStart() < 4)
        return;
    // Ctrl+arrastrar: el bucle entero de una vez
    loopDragging = true;
    const int t = snappedTick (e.position.x);
    if (t != loopDownTick)
        setLoop (juce::jmin (loopDownTick, t), juce::jmax (loopDownTick, t));
    else
        setLoop (loopDownTick, -1);
}

void Ruler::mouseUp (const juce::MouseEvent&)
{
    if (swallowClick) { swallowClick = false; return; }
    loopGesture = false;
    zoomGesture = zoomDragging = false;
}

//==============================================================================
// Letra

/** Casilla donde se escribe una sílaba, bajo su nota. Espacio o '-' = siguiente nota;
    Mayús+Espacio o Retroceso (vacía) = anterior; Intro = terminar; Esc = terminar sin guardar esta. */
class ScoreCanvas::LyricEditor : public juce::TextEditor
{
public:
    explicit LyricEditor (ScoreCanvas& c) : owner (c)
    {
        setJustification (juce::Justification::centred);
        setColour (juce::TextEditor::backgroundColourId, juce::Colour (0xfffffff4));
        setColour (juce::TextEditor::outlineColourId, juce::Colour (0xff0a5fd0));
        setColour (juce::TextEditor::focusedOutlineColourId, juce::Colour (0xff0a5fd0));
        setColour (juce::TextEditor::textColourId, juce::Colours::black);
        setIndents (2, 0);
        setEscapeAndReturnKeysConsumed (true);
    }

    bool keyPressed (const juce::KeyPress& k) override
    {
        const auto text = getText();
        const auto mods = k.getModifiers();
        // Correr la letra: '_' o Ctrl+Derecha = hueco aquí (esta sílaba y las siguientes, una nota adelante);
        // Ctrl+Izquierda = una nota atrás; Ctrl+Supr o Ctrl+Retroceso = borrar esta y traer las siguientes
        if (k.getTextCharacter() == '_' || k == juce::KeyPress (juce::KeyPress::rightKey, juce::ModifierKeys::commandModifier, 0))
        {
            juce::MessageManager::callAsync ([&o = owner] { o.lyricRipple (1, false); });
            return true;
        }
        if (k == juce::KeyPress (juce::KeyPress::leftKey, juce::ModifierKeys::commandModifier, 0))
        {
            juce::MessageManager::callAsync ([&o = owner] { o.lyricRipple (-1, false); });
            return true;
        }
        if (mods.isCommandDown() && (k.getKeyCode() == juce::KeyPress::deleteKey || k.getKeyCode() == juce::KeyPress::backspaceKey))
        {
            juce::MessageManager::callAsync ([&o = owner] { o.lyricRipple (-1, true); });
            return true;
        }
        if (k == juce::KeyPress::spaceKey || k == juce::KeyPress::tabKey)
        {
            juce::MessageManager::callAsync ([&o = owner, text] { o.lyricStep (1, text); });
            return true;
        }
        if (k.getTextCharacter() == '-' && ! k.getModifiers().isCommandDown())
        {
            juce::MessageManager::callAsync ([&o = owner, text] { o.lyricStep (1, text.trimEnd() + "-"); });
            return true;
        }
        if (k == juce::KeyPress (juce::KeyPress::spaceKey, juce::ModifierKeys::shiftModifier, 0)
            || k == juce::KeyPress (juce::KeyPress::tabKey, juce::ModifierKeys::shiftModifier, 0)
            || (k == juce::KeyPress::backspaceKey && text.isEmpty()))
        {
            juce::MessageManager::callAsync ([&o = owner, text] { o.lyricStep (-1, text); });
            return true;
        }
        if (k == juce::KeyPress::returnKey)
        {
            juce::MessageManager::callAsync ([&o = owner] { o.endLyrics (true); });
            return true;
        }
        if (k == juce::KeyPress::escapeKey)
        {
            juce::MessageManager::callAsync ([&o = owner] { o.endLyrics (false); });
            return true;
        }
        return juce::TextEditor::keyPressed (k);
    }

private:
    ScoreCanvas& owner;
};

ScoreCanvas::~ScoreCanvas() = default;

void ScoreCanvas::focusGained (FocusChangeType)
{
    // Mientras se escribe la letra, el teclado es para la casilla (no escribe notas)
    if (lyricEditor != nullptr)
        lyricEditor->grabKeyboardFocus();
}


juce::Font ScoreCanvas::lyricFont() const
{
    const auto& song = project.song;
    const float h = sp * 1.55f * (float) song.lyricFontSize / 100.0f;
    const int style = (song.lyricBold ? juce::Font::bold : 0) | (song.lyricItalic ? juce::Font::italic : 0);
    if (song.lyricFontName.isNotEmpty())
        return juce::Font (juce::FontOptions (song.lyricFontName, h, style));
    return juce::Font (juce::FontOptions (h, style));
}

float ScoreCanvas::lyricBand (const Track& t) const
{
    if (t.lyrics.empty() && ! (lyricEditor != nullptr && t.id == lyricTrackId))
        return 0.0f;
    return lyricFont().getHeight() + sp * 1.2f;
}

float ScoreCanvas::lyricsTop (int trackIndex) const
{
    const auto& t = project.song.tracks[(size_t) trackIndex];
    // Bajo el pentagrama (en el gran pentagrama, bajo el de abajo), con sitio para las plicas
    // (y para las articulaciones, si las hay)
    const bool articulations = std::any_of (t.notes.begin(), t.notes.end(), [] (const Note& n) { return n.articulation != 0; });
    return staffPos (trackIndex, t.numStaves() - 1).bottomY + sp * (articulations ? 3.4f : 2.2f);
}

std::vector<int> ScoreCanvas::onsetsOf (int trackIndex) const
{
    std::vector<int> out;
    for (auto& n : project.song.tracks[(size_t) trackIndex].notes)
        if (out.empty() || out.back() != n.start)
            out.push_back (n.start);
    std::sort (out.begin(), out.end());
    out.erase (std::unique (out.begin(), out.end()), out.end());
    return out;
}

juce::Rectangle<float> ScoreCanvas::lyricBounds (int trackIndex, const Lyric& l) const
{
    const auto font = lyricFont();
    auto text = l.text;
    if (text.endsWithChar ('-'))
        text = text.dropLastCharacters (1);
    const float w = juce::jmax (sp, juce::GlyphArrangement::getStringWidth (font, text));
    const float cx = xForTick (l.tick) + music.width (glyph::headBlack, sp) * 0.5f;
    return { cx - w * 0.5f, lyricsTop (trackIndex), w, font.getHeight() };
}

int ScoreCanvas::lyricAt (juce::Point<float> p, int& trackIndex) const
{
    for (int i = 0; i < (int) project.song.tracks.size(); ++i)
        for (auto& l : project.song.tracks[(size_t) i].lyrics)
            if (lyricBounds (i, l).expanded (3.0f, 2.0f).contains (p))
            {
                trackIndex = i;
                return l.tick;
            }
    return -1;
}

void ScoreCanvas::paintLyrics (juce::Graphics& g, int trackIndex, int firstTick, int lastTick)
{
    const auto& t = project.song.tracks[(size_t) trackIndex];
    if (t.lyrics.empty())
        return;
    const auto font = lyricFont();
    g.setFont (font);
    const float top = lyricsTop (trackIndex);
    const auto onsetList = t.onsetTicks();
    const std::set<int> onsetSet (onsetList.begin(), onsetList.end());
    for (size_t k = 0; k < t.lyrics.size(); ++k)
    {
        const auto& l = t.lyrics[k];
        if (l.tick > lastTick || (k + 1 < t.lyrics.size() ? t.lyrics[k + 1].tick : l.tick) < firstTick - kPPQ * 4)
            continue;
        if (lyricEditor != nullptr && t.id == lyricTrackId && l.tick == lyricTick)
            continue; // se está escribiendo encima
        if (drag == Drag::Lyric && trackIndex == dragLyricTrack && l.tick >= dragLyricTick)
        {
            // Arrastrando: esta y las siguientes se ven corridas hasta la nota de destino
            const auto onsets = t.onsetTicks();
            const int steps = nearestOnsetSlot (trackIndex, dragLyricX) - Track::lyricSlotOf (dragLyricTick, onsets);
            const bool alone = juce::ModifierKeys::currentModifiers.isAltDown() || juce::ModifierKeys::currentModifiers.isShiftDown();
            if (! alone || l.tick == dragLyricTick)
            {
                Lyric moved = l;
                moved.tick = Track::slotTick (Track::lyricSlotOf (l.tick, onsets) + steps, onsets);
                g.setColour (colours.accent);
                g.drawText (moved.text.endsWithChar ('-') ? moved.text.dropLastCharacters (1) : moved.text,
                            lyricBounds (trackIndex, moved).expanded (sp * 2.0f, 0.0f), juce::Justification::centred, false);
                continue;
            }
        }
        const auto r = lyricBounds (trackIndex, l);
        const bool hyphen = l.text.endsWithChar ('-');
        // Sin nota debajo (sobra o se borró su nota): en rojo, para recolocarla
        g.setColour (onsetSet.count (l.tick) > 0 || printing ? colours.text : juce::Colour (0xffc0102a));
        g.drawText (hyphen ? l.text.dropLastCharacters (1) : l.text, r.expanded (sp * 2.0f, 0.0f), juce::Justification::centred, false);
        // Guion entre esta sílaba y la siguiente (centrado en el hueco)
        if (hyphen && k + 1 < t.lyrics.size())
        {
            const auto next = lyricBounds (trackIndex, t.lyrics[k + 1]);
            const float gap0 = r.getRight(), gap1 = next.getX();
            const float hw = juce::jmin (sp * 0.9f, juce::jmax (2.0f, (gap1 - gap0) * 0.6f));
            const float cx = (gap0 + gap1) * 0.5f;
            g.fillRect (juce::Rectangle<float> (cx - hw * 0.5f, r.getCentreY() + font.getHeight() * 0.05f, hw, juce::jmax (1.0f, sp * 0.14f)));
        }
    }
}

void ScoreCanvas::startLyrics (int trackIndex, int tick)
{
    if (trackIndex < 0 || trackIndex >= (int) project.song.tracks.size())
        return;
    const auto onsets = onsetsOf (trackIndex);
    if (onsets.empty())
        return;
    auto it = std::lower_bound (onsets.begin(), onsets.end(), tick);
    if (it == onsets.end())
        it = std::prev (onsets.end());
    const bool wasEditing = lyricEditor != nullptr;
    lyricTrackId = project.song.tracks[(size_t) trackIndex].id;
    lyricTick = *it;
    if (! wasEditing)
    {
        lyricCheckpointed = false;
        lyricEditor = std::make_unique<LyricEditor> (*this);
        addAndMakeVisible (*lyricEditor);
        if (onLayoutChanged) onLayoutChanged(); // la fila crece: hay que volver a colocar las pistas
    }
    const auto& t = project.song.tracks[(size_t) trackIndex];
    lyricEditor->setFont (lyricFont());
    lyricEditor->setText (t.lyricAt (lyricTick) != nullptr ? t.lyricAt (lyricTick)->text : juce::String(), false);
    if (lyricEditor->getText().endsWithChar ('-'))
        lyricEditor->setText (lyricEditor->getText().dropLastCharacters (1), false);
    lyricEditor->selectAll();
    project.setCursor (lyricTick);
    ensureTickVisible (lyricTick);
    placeLyricEditor();
    lyricEditor->grabKeyboardFocus();
    repaint();
}

void ScoreCanvas::placeLyricEditor()
{
    if (lyricEditor == nullptr)
        return;
    const int index = project.song.indexOfTrack (lyricTrackId);
    if (index < 0)
    {
        endLyrics (false);
        return;
    }
    const auto font = lyricFont();
    const float w = juce::jmax (sp * 7.0f, juce::GlyphArrangement::getStringWidth (font, lyricEditor->getText() + "mm"));
    const float cx = xForTick (lyricTick) + music.width (glyph::headBlack, sp) * 0.5f;
    lyricEditor->setBounds (juce::Rectangle<float> (cx - w * 0.5f, lyricsTop (index) - 3.0f, w, font.getHeight() + 6.0f).toNearestInt());
}

void ScoreCanvas::commitLyric (const juce::String& text)
{
    const int index = project.song.indexOfTrack (lyricTrackId);
    if (index < 0)
        return;
    auto& t = project.song.tracks[(size_t) index];
    const auto* old = t.lyricAt (lyricTick);
    const auto clean = text.trim();
    if ((old == nullptr && clean.isEmpty()) || (old != nullptr && old->text == clean))
        return;
    if (! lyricCheckpointed)
    {
        project.checkpoint();
        lyricCheckpointed = true;
    }
    t.setLyric (lyricTick, clean, project.song.newId());
    project.notifyChanged();
}

void ScoreCanvas::lyricStep (int direction, const juce::String& text)
{
    if (lyricEditor == nullptr)
        return;
    commitLyric (text);
    const int index = project.song.indexOfTrack (lyricTrackId);
    if (index < 0)
        return;
    const auto onsets = onsetsOf (index);
    auto it = std::lower_bound (onsets.begin(), onsets.end(), lyricTick);
    if (direction > 0 && it != onsets.end() && std::next (it) != onsets.end())
        startLyrics (index, *std::next (it));
    else if (direction < 0 && it != onsets.begin())
        startLyrics (index, *std::prev (it));
    else
        startLyrics (index, lyricTick);
}

void ScoreCanvas::endLyrics (bool keepText)
{
    if (lyricEditor == nullptr)
        return;
    if (keepText)
        commitLyric (lyricEditor->getText());
    auto editor = std::move (lyricEditor); // se destruye después de quitarlo
    removeChildComponent (editor.get());
    juce::MessageManager::callAsync ([e = std::shared_ptr<LyricEditor> (editor.release())] {});
    if (onLayoutChanged) onLayoutChanged();
    grabKeyboardFocus();
    repaint();
}

int ScoreCanvas::nearestOnsetSlot (int trackIndex, float x) const
{
    const auto onsets = project.song.tracks[(size_t) trackIndex].onsetTicks();
    const double tick = tickForX (x - music.width (glyph::headBlack, sp) * 0.5f);
    int best = 0;
    double bestDist = 1.0e12;
    const int count = (int) onsets.size() + 64;
    for (int i = 0; i < count; ++i)
    {
        const double d = std::abs (Track::slotTick (i, onsets) - tick);
        if (d < bestDist) { bestDist = d; best = i; }
        else if (i >= (int) onsets.size()) break;
    }
    return best;
}

void ScoreCanvas::editLyrics (int trackIndex, const std::function<void (Track&)>& change)
{
    if (trackIndex < 0 || trackIndex >= (int) project.song.tracks.size())
        return;
    if (lyricEditor == nullptr || ! lyricCheckpointed)
    {
        project.checkpoint();
        if (lyricEditor != nullptr)
            lyricCheckpointed = true;
    }
    change (project.song.tracks[(size_t) trackIndex]);
    project.notifyChanged();
    if (onLayoutChanged) onLayoutChanged();
    repaint();
}

void ScoreCanvas::lyricRipple (int steps, bool deleteCurrent)
{
    if (lyricEditor == nullptr)
        return;
    const int index = project.song.indexOfTrack (lyricTrackId);
    if (index < 0)
        return;
    commitLyric (lyricEditor->getText());
    const auto onsets = project.song.tracks[(size_t) index].onsetTicks();
    const int slot = Track::lyricSlotOf (lyricTick, onsets);
    auto newId = [this] { return project.song.newId(); };
    if (deleteCurrent)
    {
        editLyrics (index, [&] (Track& t) { t.deleteLyricRipple (lyricTick, newId); });
        startLyrics (index, lyricTick);
        return;
    }
    if (steps < 0 && slot == 0)
        return;
    editLyrics (index, [&] (Track& t) { t.shiftLyrics (lyricTick, steps, newId); });
    // La casilla sigue a su sílaba
    startLyrics (index, Track::slotTick (slot + steps, onsets));
}

void ScoreCanvas::showLyricMenu (int trackIndex, int tick)
{
    juce::PopupMenu m;
    m.addSectionHeader (txt ("Letra"));
    m.addItem (1, txt ("Corregir esta sílaba (doble clic)"));
    m.addSeparator();
    m.addItem (2, txt ("Hueco aquí: esta y las siguientes, una nota adelante  (_  o  Ctrl+Derecha)"));
    m.addItem (3, txt ("Esta y las siguientes, una nota atrás  (Ctrl+Izquierda)"));
    m.addItem (4, txt ("Borrar esta y traer las siguientes  (Ctrl+Supr)"));
    m.addItem (5, txt ("Borrar solo esta"));
    m.addSeparator();
    m.addItem (6, txt ("Poner letra completa desde aquí..."));
    m.addItem (7, txt ("Borrar la letra desde aquí hasta el final"));
    juce::Component::SafePointer<ScoreCanvas> safe (this);
    m.showMenuAsync (juce::PopupMenu::Options().withMousePosition(), [safe, trackIndex, tick] (int r)
    {
        if (safe == nullptr || r == 0)
            return;
        auto& c = *safe;
        auto newId = [&c] { return c.project.song.newId(); };
        switch (r)
        {
            case 1: c.startLyrics (trackIndex, tick); break;
            case 2: c.editLyrics (trackIndex, [&] (Track& t) { t.shiftLyrics (tick, 1, newId); }); break;
            case 3: c.editLyrics (trackIndex, [&] (Track& t) { t.shiftLyrics (tick, -1, newId); }); break;
            case 4: c.editLyrics (trackIndex, [&] (Track& t) { t.deleteLyricRipple (tick, newId); }); break;
            case 5: c.editLyrics (trackIndex, [&] (Track& t) { t.setLyric (tick, {}, 0); }); break;
            case 6: if (c.onFullLyrics) c.onFullLyrics (trackIndex, tick); break;
            case 7: c.editLyrics (trackIndex, [&] (Track& t)
                    {
                        t.lyrics.erase (std::remove_if (t.lyrics.begin(), t.lyrics.end(), [tick] (const Lyric& l) { return l.tick >= tick; }), t.lyrics.end());
                    });
                    break;
            default: break;
        }
    });
}
//==============================================================================
juce::String ScoreCanvas::gestureJson (juce::Point<float> p, bool down) const
{
    const int ti = trackAtY ((int) p.y);
    if (ti < 0 || ti >= (int) project.song.tracks.size())
        return {};
    juce::String hover;
    if (hoverNote != 0)
        if (const auto* n = project.song.tracks[(size_t) ti].findNote (hoverNote))
            hover << ",\"hs\":" << n->start << ",\"hp\":" << n->pitch;
    return "{\"t\":" + juce::String (ti) + ",\"k\":" + juce::String (juce::roundToInt (tickForX (p.x)))
         + ",\"y\":" + juce::String ((p.y - (float) rowTop (ti)) / sp, 2)
         + ",\"d\":" + (down ? "1" : "0") + ",\"h\":" + juce::String ((int) project.tool) + hover + "}";
}

void ScoreCanvas::setRemoteGesture (const juce::var& v)
{
    Remote r;
    if (v.isObject() && v.hasProperty ("t"))
    {
        r.visible = true;
        r.track = (int) v.getProperty ("t", -1);
        r.tick = (double) v.getProperty ("k", 0.0);
        r.y = (float) (double) v.getProperty ("y", 0.0);
        r.down = (int) v.getProperty ("d", 0) != 0;
        r.tool = (int) v.getProperty ("h", -1);
        r.hoverStart = (int) v.getProperty ("hs", -1);
        r.hoverPitch = (int) v.getProperty ("hp", -1);
        if (r.track < 0 || r.track >= (int) project.song.tracks.size())
            r.visible = false;
    }
    const bool hoverChanged = r.hoverStart != remote.hoverStart || r.hoverPitch != remote.hoverPitch || r.track != remote.track;
    remote = r;
    juce::ignoreUnused (hoverChanged);
    repaint();
}

void ScoreCanvas::paintRemote (juce::Graphics& g)
{
    if (! remote.visible)
        return;
    const float x = xForTick (remote.tick);
    const float y = (float) rowTop (remote.track) + remote.y * sp;
    if (x < (float) clefZoneWidth() - 40.0f || x > (float) getWidth() + 20.0f)
        return;
    if (remote.down)
    {
        // Botón pulsado: un anillo
        g.setColour (colours.hover.withAlpha (0.35f));
        g.fillEllipse (x - 11.0f, y - 11.0f, 22.0f, 22.0f);
        g.setColour (colours.hover);
        g.drawEllipse (x - 11.0f, y - 11.0f, 22.0f, 22.0f, 2.0f);
    }
    // La flecha del ratón
    juce::Path arrow;
    arrow.startNewSubPath (0.0f, 0.0f);
    arrow.lineTo (0.0f, 17.0f);
    arrow.lineTo (4.2f, 13.2f);
    arrow.lineTo (7.2f, 20.0f);
    arrow.lineTo (10.0f, 18.8f);
    arrow.lineTo (7.0f, 12.2f);
    arrow.lineTo (12.5f, 12.2f);
    arrow.closeSubPath();
    arrow.applyTransform (juce::AffineTransform::translation (x, y));
    g.setColour (juce::Colours::white);
    g.fillPath (arrow);
    g.setColour (juce::Colours::black);
    g.strokePath (arrow, juce::PathStrokeType (1.2f));
}

} // namespace ss
