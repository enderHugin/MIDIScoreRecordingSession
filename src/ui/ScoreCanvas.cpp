// ScoreCanvas.cpp
#include "ScoreCanvas.h"
#include <algorithm>
#include <cmath>
#include <map>

namespace ss
{
using namespace notation;

namespace colours
{
    const juce::Colour paper   { 0xfffbf8f1 };
    const juce::Colour row     { 0xfff3eee2 };
    const juce::Colour line    { 0xff6b6b6b };
    const juce::Colour ink     { 0xff151515 };
    const juce::Colour rest    { 0xff3a3a3a };
    const juce::Colour accent  { 0xff1e6fd9 };
    const juce::Colour play    { 0xffd33b2c };
    const juce::Colour faint   { 0x14000000 };
} // namespace colours

ScoreCanvas::ScoreCanvas (Project& p, const MusicFont& f) : project (p), music (f)
{
    setWantsKeyboardFocus (true);
    setMouseClickGrabsKeyboardFocus (true);
}

//==============================================================================
int ScoreCanvas::rowHeight (const Track& t) noexcept
{
    const int staffHeight = (int) (4 * sp);
    return t.clef == Clef::Grand ? topMargin + staffHeight + grandGap + staffHeight + topMargin
                                 : topMargin + staffHeight + topMargin;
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

ScoreCanvas::StaffPos ScoreCanvas::staffPos (int trackIndex, int staff) const noexcept
{
    const auto& t = project.song.tracks[(size_t) trackIndex];
    float top = (float) (rowTop (trackIndex) + topMargin);
    if (staff == 1)
        top += 4 * sp + (float) grandGap;
    return { top + 4 * sp, bottomLineStep (t.clef, staff) };
}

int ScoreCanvas::staffAtY (int trackIndex, float y) const noexcept
{
    const auto& t = project.song.tracks[(size_t) trackIndex];
    if (t.clef != Clef::Grand)
        return 0;
    const float split = staffPos (trackIndex, 0).bottomY + (float) grandGap * 0.5f;
    return y < split ? 0 : 1;
}

int ScoreCanvas::clefZoneWidth() const noexcept
{
    return 40 + std::abs (project.song.keyFifths) * 9 + 30;
}

float ScoreCanvas::xForTick (double tick) const noexcept
{
    return (float) (clefZoneWidth() + 10 + (tick - scrollTick) * pxPerTick);
}

double ScoreCanvas::tickForX (float x) const noexcept
{
    return scrollTick + (x - (float) clefZoneWidth() - 10.0f) / pxPerTick;
}

double ScoreCanvas::visibleTicks() const noexcept
{
    return juce::jmax (1.0, (getWidth() - clefZoneWidth() - 10) / pxPerTick);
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
    scrollTick = juce::jmax (0.0, anchorTick - (anchorX - clefZoneWidth() - 10) / pxPerTick);
    if (onViewChanged) onViewChanged();
    repaint();
}

int ScoreCanvas::snapTick (double tick) const noexcept
{
    const int g = project.gridTicks();
    return juce::jmax (0, (int) std::lround (tick / g) * g);
}

int ScoreCanvas::pitchForStaffStep (int step) const noexcept
{
    return juce::jlimit (0, 127, midiFromStep (step, keyAlter (project.song.keyFifths, letterOfStep (step))));
}

int ScoreCanvas::endMeasure() const noexcept
{
    const int tpm = project.song.ticksPerMeasure();
    const int last = juce::jmax (project.song.endTick(), project.cursorTick + 1);
    return (last + tpm - 1) / tpm;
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
        const auto pos = staffPos (ti, t.staffForPitch (it->pitch));
        const float x = xForTick (it->start);
        const float y = pos.yForStep (spell (it->pitch, project.song.keyFifths, it->spelling).step());
        if (juce::Rectangle<float> (x - 3, y - sp * 0.7f, headW + 6, sp * 1.4f).contains (p))
            return { ti, it->id };
    }
    return {};
}

//==============================================================================
void ScoreCanvas::paint (juce::Graphics& g)
{
    g.fillAll (colours::paper);

    const auto& song = project.song;
    const int firstTick = juce::jmax (0, (int) scrollTick - kPPQ * 4);
    const int lastTick = (int) (scrollTick + visibleTicks()) + kPPQ;
    const int zone = clefZoneWidth();
    const auto clip = g.getClipBounds();

    for (int i = 0; i < (int) song.tracks.size(); ++i)
    {
        const auto& t = song.tracks[(size_t) i];
        const juce::Rectangle<int> row (0, rowTop (i), getWidth(), rowHeight (t));
        if (! row.intersects (clip))
            continue;

        if (i == project.currentTrack)
        {
            g.setColour (colours::row);
            g.fillRect (row);
        }
        g.setColour (juce::Colours::black.withAlpha (0.08f));
        g.drawHorizontalLine (row.getBottom() - 1, 0.0f, (float) getWidth());

        // Líneas del pentagrama
        g.setColour (colours::line);
        for (int staff = 0; staff < t.numStaves(); ++staff)
        {
            const auto pos = staffPos (i, staff);
            for (int l = 0; l < 5; ++l)
                g.fillRect (juce::Rectangle<float> (4.0f, pos.lineY (l) - 0.5f, (float) getWidth() - 4.0f, 1.0f));
        }

        // Zona con scroll
        {
            juce::Graphics::ScopedSaveState state (g);
            g.reduceClipRegion (zone, row.getY(), getWidth() - zone, row.getHeight());

            const auto top = staffPos (i, 0);
            const auto bottom = staffPos (i, t.numStaves() - 1);
            const int tpm = song.ticksPerMeasure();

            // Marcas de pulso (solo en la pista activa)
            if (i == project.currentTrack)
            {
                g.setColour (colours::faint);
                const int beat = song.ticksPerBeat();
                for (int b = (firstTick / beat) * beat; b <= lastTick; b += beat)
                    g.fillRect (juce::Rectangle<float> (xForTick (b), top.lineY (4) - 2 * sp, 1.0f, bottom.bottomY - top.lineY (4) + 4 * sp));
            }

            // Barras de compás y números
            g.setFont (juce::FontOptions (11.0f));
            for (int m = firstTick / tpm; m * tpm <= lastTick; ++m)
            {
                const float x = xForTick ((double) m * tpm);
                g.setColour (colours::line);
                g.fillRect (juce::Rectangle<float> (x - 0.5f, top.lineY (4), 1.2f, bottom.bottomY - top.lineY (4)));
                if (i == 0 || i == project.currentTrack)
                {
                    g.setColour (juce::Colours::grey);
                    g.drawText (juce::String (m + 1), juce::Rectangle<float> (x + 2, top.lineY (4) - 3.6f * sp, 40, 12),
                                juce::Justification::centredLeft);
                }
            }

            for (int staff = 0; staff < t.numStaves(); ++staff)
                paintStaffMusic (g, i, staff, firstTick, lastTick);

            // Cursor de escritura
            if (i == project.currentTrack)
            {
                const float x = xForTick (project.cursorTick);
                g.setColour (colours::accent.withAlpha (0.75f));
                g.fillRect (juce::Rectangle<float> (x - 1.0f, top.lineY (4) - 2.5f * sp, 2.0f, bottom.bottomY - top.lineY (4) + 5 * sp));

                // Indicador de la figura activa sobre el cursor
                const auto gl = glyphFor (project.inputLength());
                static const juce::juce_wchar figures[] = { glyph::noteWhole, glyph::noteHalf, glyph::noteQuarter,
                                                            glyph::note8, glyph::note16, glyph::note32 };
                g.setColour (colours::accent);
                music.draw (g, figures[(int) gl.dur], x + 3, top.lineY (4) - 1.2f * sp, sp * 0.8f);
                juce::String extra;
                if (gl.dotted) extra << ".";
                if (gl.triplet) extra << "3";
                if (project.pendingAccidental == 1) extra << "#";
                if (project.pendingAccidental == -1) extra << "b";
                if (project.pendingAccidental == 2) extra << "nat";
                if (extra.isNotEmpty())
                {
                    g.setFont (juce::FontOptions (11.0f, juce::Font::bold));
                    g.drawText (extra, juce::Rectangle<float> (x + 14, top.lineY (4) - 2.4f * sp, 40, 12), juce::Justification::centredLeft);
                }
            }
        }

        // Zona fija: claves, armadura y compás
        g.setColour (i == project.currentTrack ? colours::row : colours::paper);
        g.fillRect (juce::Rectangle<int> (4, row.getY(), zone - 4, row.getHeight() - 1));
        g.setColour (colours::line);
        for (int staff = 0; staff < t.numStaves(); ++staff)
        {
            const auto pos = staffPos (i, staff);
            for (int l = 0; l < 5; ++l)
                g.fillRect (juce::Rectangle<float> (4.0f, pos.lineY (l) - 0.5f, (float) zone - 4.0f, 1.0f));
        }
        paintHeaderZone (g, i);
    }

    // Línea de reproducción
    if (getPlayhead)
    {
        const double ph = getPlayhead();
        if (ph >= 0)
        {
            const float x = xForTick (ph);
            if (x >= zone)
            {
                g.setColour (colours::play);
                g.fillRect (juce::Rectangle<float> (x - 1.0f, 0.0f, 2.0f, (float) getHeight()));
            }
        }
    }

    paintGhost (g);

    if (drag == Drag::Lasso)
    {
        g.setColour (colours::accent.withAlpha (0.12f));
        g.fillRect (lasso);
        g.setColour (colours::accent.withAlpha (0.7f));
        g.drawRect (lasso, 1.0f);
    }
}

void ScoreCanvas::paintHeaderZone (juce::Graphics& g, int trackIndex)
{
    const auto& song = project.song;
    const auto& t = song.tracks[(size_t) trackIndex];

    if (t.clef == Clef::Grand)
    {
        g.setColour (colours::line);
        const auto a = staffPos (trackIndex, 0), b = staffPos (trackIndex, 1);
        g.fillRect (juce::Rectangle<float> (4.0f, a.lineY (4), 1.5f, b.bottomY - a.lineY (4)));
    }

    g.setColour (colours::ink);
    for (int staff = 0; staff < t.numStaves(); ++staff)
    {
        const auto pos = staffPos (trackIndex, staff);
        const bool bass = pos.bottomStep == bottomLineStep (Clef::Bass, 0);

        if (bass) music.draw (g, glyph::fClef, 10, pos.lineY (3), sp);
        else      music.draw (g, glyph::gClef, 10, pos.lineY (1), sp);

        // Armadura (posiciones en clave de sol; en clave de fa, dos octavas más abajo)
        static const int sharpSteps[7] = { 38, 35, 39, 36, 33, 37, 34 };
        static const int flatSteps[7]  = { 34, 37, 33, 36, 32, 35, 31 };
        const int fifths = song.keyFifths;
        for (int k = 0; k < std::abs (fifths); ++k)
        {
            const int trebleStep = fifths > 0 ? sharpSteps[k] : flatSteps[k];
            const int step = bass ? trebleStep - 14 : trebleStep;
            const float y = pos.bottomY - (float) (step - pos.bottomStep) * sp * 0.5f;
            music.draw (g, fifths > 0 ? glyph::sharp : glyph::flat, 40.0f + k * 9.0f, y, sp);
        }

        // Compás
        const float tx = 40.0f + std::abs (fifths) * 9.0f + 6.0f;
        auto drawNumber = [&] (int value, float baseline)
        {
            const auto text = juce::String (value);
            float x = tx;
            for (auto c : text)
            {
                const auto sym = (juce::juce_wchar) (glyph::timeSig0 + (c - '0'));
                music.draw (g, sym, x, baseline, sp);
                x += music.width (sym, sp);
            }
        };
        drawNumber (song.timeSigNum, pos.lineY (3));
        drawNumber (song.timeSigDen, pos.lineY (1));
    }
}

void ScoreCanvas::paintLedgerLines (juce::Graphics& g, const StaffPos& pos, float x, float width, int step)
{
    const int rel = step - pos.bottomStep;
    for (int r = 10; r <= rel; r += 2)
        g.fillRect (juce::Rectangle<float> (x - sp * 0.35f, pos.yForStep (pos.bottomStep + r) - 0.6f, width + sp * 0.7f, 1.2f));
    for (int r = -2; r >= rel; r -= 2)
        g.fillRect (juce::Rectangle<float> (x - sp * 0.35f, pos.yForStep (pos.bottomStep + r) - 0.6f, width + sp * 0.7f, 1.2f));
}

void ScoreCanvas::paintRests (juce::Graphics& g, const StaffPos& pos, const std::vector<const Note*>& notes,
                              int firstTick, int lastTick)
{
    const int tpm = project.song.ticksPerMeasure();
    const int firstM = firstTick / tpm;
    const int lastM = juce::jmin (lastTick / tpm, endMeasure() - 1);
    if (lastM < firstM)
        return;

    int coveredUntil = 0;
    size_t idx = 0;
    while (idx < notes.size() && notes[idx]->start < firstM * tpm)
        coveredUntil = std::max (coveredUntil, notes[idx++]->end());

    g.setColour (colours::rest);

    auto drawRest = [&] (int tick, int length, bool wholeMeasure, int measureStart)
    {
        if (wholeMeasure)
        {
            const float w = music.width (glyph::restWhole, sp);
            const float x = (xForTick (measureStart) + xForTick (measureStart + tpm)) * 0.5f - w * 0.5f;
            music.draw (g, glyph::restWhole, x, pos.lineY (3), sp);
            return;
        }
        static const juce::juce_wchar rests[] = { glyph::restWhole, glyph::restHalf, glyph::restQuarter,
                                                  glyph::rest8, glyph::rest16, glyph::rest32 };
        const auto gl = glyphFor (length);
        music.draw (g, rests[(int) gl.dur], xForTick (tick), gl.dur == Dur::Whole ? pos.lineY (3) : pos.lineY (2), sp);
    };

    std::vector<std::pair<int, int>> pieces;
    for (int m = firstM; m <= lastM; ++m)
    {
        const int mStart = m * tpm, mEnd = mStart + tpm;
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
            drawRest (mStart, tpm, true, mStart);
        else if (cursor < mEnd)
        {
            pieces.clear();
            splitIntoRests (cursor, mEnd, mStart, pieces);
            for (auto& [t, len] : pieces)
                drawRest (t, len, false, mStart);
        }
    }
}

void ScoreCanvas::paintStaffMusic (juce::Graphics& g, int trackIndex, int staff, int firstTick, int lastTick)
{
    const auto& song = project.song;
    const auto& t = song.tracks[(size_t) trackIndex];
    const auto pos = staffPos (trackIndex, staff);
    const int fifths = song.keyFifths;
    const int tpm = song.ticksPerMeasure();

    std::vector<const Note*> notes;
    for (auto& n : t.notes)
        if (t.staffForPitch (n.pitch) == staff)
            notes.push_back (&n);

    paintRests (g, pos, notes, firstTick, lastTick);

    const float headW = music.width (glyph::headBlack, sp);
    const float stemW = sp * 0.12f;
    const int scanFrom = (firstTick / tpm) * tpm;

    std::map<int, int> accidentals; // paso del pentagrama -> alteración vigente en el compás
    int currentMeasure = -1;

    struct Head
    {
        const Note* note;
        Spelled spelled;
        int step;
        float y;
        int accidental; // 0 = ninguna, -1, +1, 2 = becuadro
        bool displaced;
    };

    size_t i = 0;
    while (i < notes.size() && notes[i]->start < scanFrom) ++i;

    while (i < notes.size() && notes[i]->start <= lastTick)
    {
        const int start = notes[i]->start;
        std::vector<Head> heads;

        const int measure = start / tpm;
        if (measure != currentMeasure)
        {
            accidentals.clear();
            currentMeasure = measure;
        }

        for (; i < notes.size() && notes[i]->start == start; ++i)
        {
            const auto* n = notes[i];
            Head h { n, spell (n->pitch, fifths, n->spelling), 0, 0.0f, 0, false };
            h.step = h.spelled.step();
            h.y = pos.yForStep (h.step);
            auto found = accidentals.find (h.step);
            const int inForce = found != accidentals.end() ? found->second : keyAlter (fifths, h.spelled.letter);
            if (h.spelled.alter != inForce)
            {
                h.accidental = h.spelled.alter == 0 ? 2 : h.spelled.alter;
                accidentals[h.step] = h.spelled.alter;
            }
            heads.push_back (h);
        }

        std::sort (heads.begin(), heads.end(), [] (const Head& a, const Head& b) { return a.step < b.step; });

        const auto gl = glyphFor (heads.front().note->length);
        double average = 0;
        for (auto& h : heads) average += h.step - pos.bottomStep;
        average /= (double) heads.size();
        const bool stemUp = average < 4.0;

        // Segundas en acordes: se desplaza una de las dos cabezas
        if (stemUp)
        {
            for (size_t k = 1; k < heads.size(); ++k)
                if (heads[k].step - heads[k - 1].step == 1 && ! heads[k - 1].displaced)
                    heads[k].displaced = true;
        }
        else
        {
            for (size_t k = heads.size() - 1; k-- > 0;)
                if (heads[k + 1].step - heads[k].step == 1 && ! heads[k + 1].displaced)
                    heads[k].displaced = true;
        }

        const float x = xForTick (start);
        const bool anyLeft = ! stemUp && std::any_of (heads.begin(), heads.end(), [] (const Head& h) { return h.displaced; });

        int column = 0;
        int previousAccStep = -1000;
        for (auto it = heads.rbegin(); it != heads.rend(); ++it)
        {
            auto& h = *it;
            const bool selected = project.selection.count (h.note->id) > 0;
            const auto hg = glyphFor (h.note->length);
            const auto head = hg.dur == Dur::Whole ? glyph::headWhole : (hg.dur == Dur::Half ? glyph::headHalf : glyph::headBlack);
            const float w = hg.dur == Dur::Whole ? music.width (glyph::headWhole, sp) : headW;
            const float hx = x + (h.displaced ? (stemUp ? headW : -headW) : 0.0f);

            g.setColour (colours::ink);
            paintLedgerLines (g, pos, hx, w, h.step);

            g.setColour (selected ? colours::accent : colours::ink);
            if (h.accidental != 0)
            {
                column = (previousAccStep - h.step < 6) ? column + 1 : 0;
                previousAccStep = h.step;
                const auto sym = h.accidental == 2 ? glyph::natural : (h.accidental > 0 ? glyph::sharp : glyph::flat);
                const float ax = x - (anyLeft ? headW : 0.0f) - music.width (sym, sp) - sp * 0.3f - column * sp * 1.1f;
                music.draw (g, sym, ax, h.y, sp);
            }

            music.draw (g, head, hx, h.y, sp);

            if (hg.dotted)
            {
                const bool onLine = ((h.step - pos.bottomStep) % 2) == 0;
                music.draw (g, glyph::dot, hx + w + sp * 0.35f, h.y - (onLine ? sp * 0.5f : 0.0f), sp);
            }
        }

        // Plica y corchete
        const bool allSelected = std::all_of (heads.begin(), heads.end(),
                                              [this] (const Head& h) { return project.selection.count (h.note->id) > 0; });
        g.setColour (allSelected ? colours::accent : colours::ink);
        const float lowY = heads.front().y, highY = heads.back().y;
        const float middle = pos.lineY (2);

        if (gl.dur != Dur::Whole)
        {
            if (stemUp)
            {
                const float sx = x + headW - stemW;
                const float topY = juce::jmin (highY - 3.5f * sp, middle);
                g.fillRect (juce::Rectangle<float> (sx, topY, stemW, lowY - topY - sp * 0.15f));
                if (gl.dur == Dur::Eighth)        music.draw (g, glyph::flag8Up, sx, topY, sp);
                if (gl.dur == Dur::Sixteenth)     music.draw (g, glyph::flag16Up, sx, topY, sp);
                if (gl.dur == Dur::ThirtySecond)  music.draw (g, glyph::flag32Up, sx, topY, sp);
            }
            else
            {
                const float sx = x;
                const float bottomY = juce::jmax (lowY + 3.5f * sp, middle);
                g.fillRect (juce::Rectangle<float> (sx, highY + sp * 0.15f, stemW, bottomY - highY - sp * 0.15f));
                if (gl.dur == Dur::Eighth)        music.draw (g, glyph::flag8Down, sx, bottomY, sp);
                if (gl.dur == Dur::Sixteenth)     music.draw (g, glyph::flag16Down, sx, bottomY, sp);
                if (gl.dur == Dur::ThirtySecond)  music.draw (g, glyph::flag32Down, sx, bottomY, sp);
            }
        }

        if (gl.triplet)
        {
            const float y = stemUp ? juce::jmin (highY - 3.5f * sp, middle) - sp * 0.6f : highY - sp * 1.6f;
            music.draw (g, glyph::tuplet3, x + headW * 0.2f, y, sp * 0.8f);
        }
    }
}

void ScoreCanvas::paintGhost (juce::Graphics& g)
{
    if (project.tool != Tool::Note || hoverTrack < 0 || drag != Drag::None
        || hoverTrack >= (int) project.song.tracks.size())
        return;

    const auto pos = staffPos (hoverTrack, hoverStaff);
    const float x = xForTick (hoverTick);
    if (x < clefZoneWidth())
        return;

    const float w = music.width (glyph::headBlack, sp);
    g.setColour (colours::accent.withAlpha (0.35f));
    paintLedgerLines (g, pos, x, w, hoverStep);
    music.draw (g, glyph::headBlack, x, pos.yForStep (hoverStep), sp);
}

//==============================================================================
void ScoreCanvas::mouseDown (const juce::MouseEvent& e)
{
    grabKeyboardFocus();
    downPos = e.position;
    drag = Drag::None;

    const int ti = trackAtY ((int) e.position.y);
    if (ti < 0)
        return;
    if (ti != project.currentTrack)
        project.setCurrentTrack (ti);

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
        const int tick = snapTick (tickForX (e.position.x));
        menu.showMenuAsync (juce::PopupMenu::Options().withTargetScreenArea ({ e.getScreenX(), e.getScreenY(), 1, 1 }),
                            [this, tick] (int r)
                            {
                                switch (r)
                                {
                                    case 1: project.deleteSelection(); break;
                                    case 2: project.transposeSelection (1); break;
                                    case 3: project.transposeSelection (-1); break;
                                    case 4: project.flipEnharmonicSelection(); break;
                                    case 5: project.applyInputLengthToSelection(); break;
                                    case 10: project.setCursor (tick); break;
                                    case 11: project.setCursor (tick); project.paste(); break;
                                    default: break;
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
        if (e.mods.isShiftDown() || e.mods.isCommandDown())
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
        }

        drag = Drag::Move;
        dragOriginals.clear();
        project.forEachSelected ([&] (Track&, Note& n) { dragOriginals.emplace_back (n.id, n); });

        const auto& track = project.song.tracks[(size_t) ti];
        if (auto* n = track.findNote (hit.noteId))
        {
            anchorStep = staffPos (ti, track.staffForPitch (n->pitch)).stepForY (e.position.y);
            project.lastPitch = n->pitch;
            if (onPreview) onPreview (n->pitch);
        }
        anchorTick = (int) tickForX (e.position.x);
        dragCheckpointed = false;
        lastDragTicks = lastDragSteps = 0;
        project.notifyChanged (false);
        repaint();
        return;
    }

    drag = Drag::Pending;
    if (! e.mods.isShiftDown())
        project.selection.clear();
    repaint();
}

void ScoreCanvas::mouseDrag (const juce::MouseEvent& e)
{
    if (drag == Drag::Pending && e.position.getDistanceFrom (downPos) > 5.0f)
        drag = Drag::Lasso;

    if (drag == Drag::Lasso)
    {
        lasso = juce::Rectangle<float> (downPos, e.position);
        repaint();
        return;
    }

    if (drag != Drag::Move || dragOriginals.empty())
        return;

    const int ti = trackAtY ((int) downPos.y);
    if (ti < 0)
        return;

    const int g = project.gridTicks();
    const int dTicks = (int) std::lround ((tickForX (e.position.x) - anchorTick) / g) * g;

    auto& track = project.song.tracks[(size_t) ti];
    const auto* first = track.findNote (dragOriginals.front().first);
    const int staff = first != nullptr ? track.staffForPitch (dragOriginals.front().second.pitch) : 0;
    const int dSteps = staffPos (ti, staff).stepForY (e.position.y) - anchorStep;

    if (dTicks == lastDragTicks && dSteps == lastDragSteps)
        return;

    if (! dragCheckpointed)
    {
        project.checkpoint();
        dragCheckpointed = true;
    }

    const bool pitchChanged = dSteps != lastDragSteps;
    lastDragTicks = dTicks;
    lastDragSteps = dSteps;

    int previewPitch = -1;
    for (auto& [id, original] : dragOriginals)
        for (auto& t : project.song.tracks)
            if (auto* n = t.findNote (id))
            {
                n->start = juce::jmax (0, original.start + dTicks);
                if (dSteps != 0)
                {
                    const auto s = spell (original.pitch, project.song.keyFifths, original.spelling);
                    n->pitch = pitchForStaffStep (s.step() + dSteps);
                    n->spelling = 0;
                }
                else
                {
                    n->pitch = original.pitch;
                    n->spelling = original.spelling;
                }
                if (previewPitch < 0) previewPitch = n->pitch;
            }

    for (auto& t : project.song.tracks)
        t.sortNotes();

    if (pitchChanged && previewPitch >= 0 && onPreview)
        onPreview (previewPitch);

    project.notifyChanged();
    repaint();
}

void ScoreCanvas::mouseUp (const juce::MouseEvent& e)
{
    if (drag == Drag::Pending)
    {
        const int ti = trackAtY ((int) downPos.y);
        if (ti >= 0)
        {
            const float headW = music.width (glyph::headBlack, sp);
            const int tick = snapTick (tickForX (downPos.x - headW * 0.5f));

            if (project.tool == Tool::Note)
            {
                const int staff = staffAtY (ti, downPos.y);
                int pitch = pitchForStaffStep (staffPos (ti, staff).stepForY (downPos.y));
                int spelling = 0;

                // Alteración elegida en la paleta (de un solo uso)
                const int acc = project.pendingAccidental;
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
                project.selection = { id };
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
    else if (drag == Drag::Lasso)
    {
        if (! e.mods.isShiftDown())
            project.selection.clear();

        for (int ti = 0; ti < (int) project.song.tracks.size(); ++ti)
        {
            const auto& t = project.song.tracks[(size_t) ti];
            for (auto& n : t.notes)
            {
                const auto pos = staffPos (ti, t.staffForPitch (n.pitch));
                const juce::Point<float> c (xForTick (n.start) + sp * 0.6f,
                                            pos.yForStep (spell (n.pitch, project.song.keyFifths, n.spelling).step()));
                if (lasso.contains (c))
                    project.selection.insert (n.id);
            }
        }
        project.notifyChanged (false);
    }

    drag = Drag::None;
    dragOriginals.clear();
    repaint();
}

void ScoreCanvas::mouseMove (const juce::MouseEvent& e)
{
    const int ti = trackAtY ((int) e.position.y);
    if (ti < 0 || project.tool != Tool::Note || e.position.x < clefZoneWidth())
    {
        if (hoverTrack >= 0) { hoverTrack = -1; repaint(); }
        return;
    }

    const float headW = music.width (glyph::headBlack, sp);
    hoverTrack = ti;
    hoverStaff = staffAtY (ti, e.position.y);
    hoverStep = staffPos (ti, hoverStaff).stepForY (e.position.y);
    hoverTick = snapTick (tickForX (e.position.x - headW * 0.5f));
    repaint();
}

void ScoreCanvas::mouseExit (const juce::MouseEvent&)
{
    hoverTrack = -1;
    repaint();
}

void ScoreCanvas::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel)
{
    if (e.mods.isCommandDown())
    {
        zoom (wheel.deltaY > 0 ? 1.15 : 1.0 / 1.15, e.position.x);
        return;
    }

    auto* viewport = findParentComponentOfClass<juce::Viewport>();
    const bool canScrollVertically = viewport != nullptr && totalHeight() > viewport->getHeight();

    if (! e.mods.isShiftDown() && wheel.deltaX == 0.0f && canScrollVertically)
    {
        juce::Component::mouseWheelMove (e, wheel); // lo gestiona el Viewport (vertical)
        return;
    }

    const float delta = wheel.deltaX != 0.0f ? wheel.deltaX : wheel.deltaY;
    scrollTick = juce::jmax (0.0, scrollTick - delta * visibleTicks() * 0.3);
    if (onViewChanged) onViewChanged();
    repaint();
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
    // Fila inferior (Z...) = octava base; fila superior (Q...) = octava siguiente.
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

    if (code == juce::KeyPress::tabKey)
    {
        project.setCurrentTrack (project.currentTrack + (shift ? -1 : 1));
        repaint();
        return true;
    }

    if (code == juce::KeyPress::spaceKey) { if (onTogglePlay) onTogglePlay(); return true; }

    if (code == juce::KeyPress::escapeKey)
    {
        project.selection.clear();
        project.pendingAccidental = 0;
        project.notifyChanged (false);
        repaint();
        return true;
    }

    if (code == juce::KeyPress::deleteKey)    { project.deleteSelection(); repaint(); return true; }
    if (code == juce::KeyPress::backspaceKey) { project.backspace(); afterKeyboardEdit (-1); return true; }

    if (ctrl)
        return false; // atajos con Ctrl: los gestiona la ventana principal

    // Figuras con F5...F10 (en cualquier modo)
    static const int durations[] = { kPPQ * 4, kPPQ * 2, kPPQ, kPPQ / 2, kPPQ / 4, kPPQ / 8 };
    for (int d = 0; d < 6; ++d)
        if (code == juce::KeyPress::F5Key + d)
        {
            project.setDuration (durations[d]);
            repaint();
            return true;
        }

    // Teclado numérico (en cualquier modo)
    const std::pair<int, int> numpad[] = {
        { juce::KeyPress::numberPad1, kPPQ * 4 }, { juce::KeyPress::numberPad2, kPPQ * 2 },
        { juce::KeyPress::numberPad4, kPPQ },     { juce::KeyPress::numberPad8, kPPQ / 2 },
        { juce::KeyPress::numberPad6, kPPQ / 4 }, { juce::KeyPress::numberPad3, kPPQ / 8 } };
    for (auto& [key, ticks] : numpad)
        if (code == key) { project.setDuration (ticks); repaint(); return true; }
    if (code == juce::KeyPress::numberPad0)            { project.enterRest(); afterKeyboardEdit (-1); return true; }
    if (code == juce::KeyPress::numberPadDecimalPoint) { project.toggleDot(); repaint(); return true; }
    if (code == juce::KeyPress::numberPadAdd)          { project.applyAccidentalToSelection (1); afterKeyboardEdit (previewSelection()); return true; }
    if (code == juce::KeyPress::numberPadSubtract)     { project.applyAccidentalToSelection (-1); afterKeyboardEdit (previewSelection()); return true; }

    if (project.pianoMode)
        return handlePianoKey (k);

    const auto ch = juce::CharacterFunctions::toLowerCase (k.getTextCharacter());

    // Notas por su nombre: C D E F G A B (Do Re Mi Fa Sol La Si)
    static const juce::String letters ("cdefgab");
    const int letter = letters.indexOfChar (ch);
    if (letter >= 0)
    {
        afterKeyboardEdit (project.enterLetter (letter, shift));
        return true;
    }

    switch (ch)
    {
        case '1': project.setDuration (kPPQ * 4); break;
        case '2': project.setDuration (kPPQ * 2); break;
        case '4': project.setDuration (kPPQ); break;
        case '8': project.setDuration (kPPQ / 2); break;
        case '6': project.setDuration (kPPQ / 4); break;
        case '3': project.setDuration (kPPQ / 8); break;
        case '.': project.toggleDot(); break;
        case 't': project.toggleTriplet(); break;
        case '0': project.enterRest(); afterKeyboardEdit (-1); return true;
        case '+':
        case '#': project.applyAccidentalToSelection (1); afterKeyboardEdit (previewSelection()); return true;
        case '-': project.applyAccidentalToSelection (-1); afterKeyboardEdit (previewSelection()); return true;
        case '=': project.applyAccidentalToSelection (2); afterKeyboardEdit (previewSelection()); return true;
        case 'j': project.flipEnharmonicSelection(); break;
        case 'v': project.tool = Tool::Select; project.notifyChanged (false); break;
        case 'n': project.tool = Tool::Note; project.notifyChanged (false); break;
        case 'x': project.tool = Tool::Eraser; project.notifyChanged (false); break;
        default: return false;
    }
    repaint();
    return true;
}
} // namespace ss
