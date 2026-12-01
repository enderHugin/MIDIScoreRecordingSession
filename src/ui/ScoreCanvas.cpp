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
    const juce::Colour paper   { 0xffffffff };
    const juce::Colour row     { 0xfff4f8fb };
    const juce::Colour line    { 0xff505050 };
    const juce::Colour ink     { 0xff000000 };
    const juce::Colour rest    { 0xff202020 };
    const juce::Colour accent  { 0xff0a5fd0 };
    const juce::Colour play    { 0xffd3202c };
    const juce::Colour sounding{ 0xffd3202c };
    const juce::Colour faint   { 0x12000000 };
    const juce::Colour cut     { 0x3300a0c0 };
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
    return t.clef == Clef::Grand ? topMargin + staffHeight + grandGap + staffHeight + topMargin - 6
                                 : topMargin + staffHeight + topMargin - 6;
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

juce::Rectangle<float> ScoreCanvas::labelArea (int trackIndex) const
{
    const auto pos = staffPos (trackIndex, 0);
    return { 22.0f, pos.lineY (4) - 3.2f * sp - 14.0f, 260.0f, 16.0f };
}

int ScoreCanvas::clefZoneWidth() const noexcept
{
    return 34 + std::abs (project.song.keyFifths) * 8 + 26;
}

float ScoreCanvas::xForTick (double tick) const noexcept
{
    return (float) (clefZoneWidth() + 8 + (tick - scrollTick) * pxPerTick);
}

double ScoreCanvas::tickForX (float x) const noexcept
{
    return scrollTick + (x - (float) clefZoneWidth() - 8.0f) / pxPerTick;
}

double ScoreCanvas::visibleTicks() const noexcept
{
    return juce::jmax (1.0, (getWidth() - clefZoneWidth() - 8) / pxPerTick);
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
    scrollTick = juce::jmax (0.0, anchorTick - (anchorX - clefZoneWidth() - 8) / pxPerTick);
    if (onViewChanged) onViewChanged();
    repaint();
}

int ScoreCanvas::snapTick (double tick) const noexcept
{
    const int g = project.gridTicks();
    return juce::jmax (0, (int) std::lround (tick / g) * g);
}

int ScoreCanvas::pitchForStaffStep (int trackIndex, int step) const noexcept
{
    const auto& t = project.song.tracks[(size_t) trackIndex];
    const int written = midiFromStep (step, keyAlter (project.song.keyFifths, letterOfStep (step)));
    return juce::jlimit (0, 127, written - t.displayOffset());
}

int ScoreCanvas::displayStep (const Track& t, const Note& n) const
{
    return spell (n.pitch + t.displayOffset(), project.song.keyFifths, n.spelling).step();
}

int ScoreCanvas::endMeasure() const noexcept
{
    const int tpm = project.song.ticksPerMeasure();
    const int last = juce::jmax (project.song.endTick(), project.cursorTick + 1);
    return (last + tpm - 1) / tpm;
}

int ScoreCanvas::measureAtX (float x) const noexcept
{
    return juce::jmax (0, (int) std::floor (tickForX (x) / project.song.ticksPerMeasure()));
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
        const float y = pos.yForStep (displayStep (t, *it));
        if (juce::Rectangle<float> (x - 3, y - sp * 0.75f, headW + 6, sp * 1.5f).contains (p))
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
    const double playhead = getPlayhead ? getPlayhead() : -1.0;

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

        // Líneas del pentagrama
        g.setColour (colours::line);
        for (int staff = 0; staff < t.numStaves(); ++staff)
        {
            const auto pos = staffPos (i, staff);
            for (int l = 0; l < 5; ++l)
                g.fillRect (juce::Rectangle<float> (6.0f, pos.lineY (l) - 0.5f, (float) getWidth() - 6.0f, 1.0f));
        }

        // Zona con scroll
        {
            juce::Graphics::ScopedSaveState state (g);
            g.reduceClipRegion (zone, row.getY(), getWidth() - zone, row.getHeight());

            const auto top = staffPos (i, 0);
            const auto bottom = staffPos (i, t.numStaves() - 1);
            const int tpm = song.ticksPerMeasure();

            if (i == project.currentTrack)
            {
                g.setColour (colours::faint);
                const int beat = song.ticksPerBeat();
                for (int b = (firstTick / beat) * beat; b <= lastTick; b += beat)
                    g.fillRect (juce::Rectangle<float> (xForTick (b), top.lineY (4) - 2 * sp, 1.0f, bottom.bottomY - top.lineY (4) + 4 * sp));
            }

            g.setColour (colours::line);
            for (int m = firstTick / tpm; m * tpm <= lastTick; ++m)
            {
                const float x = xForTick ((double) m * tpm);
                g.fillRect (juce::Rectangle<float> (x - 0.5f, top.lineY (4), 1.0f, bottom.bottomY - top.lineY (4)));
            }

            for (int staff = 0; staff < t.numStaves(); ++staff)
                paintStaffMusic (g, i, staff, firstTick, lastTick, playhead);

            // Cursor de escritura
            if (i == project.currentTrack)
            {
                const float x = xForTick (project.cursorTick);
                g.setColour (colours::accent.withAlpha (0.7f));
                g.fillRect (juce::Rectangle<float> (x - 1.0f, top.lineY (4) - 2.2f * sp, 2.0f, bottom.bottomY - top.lineY (4) + 4.4f * sp));
            }
        }

        // Zona fija: claves, armadura y compás
        g.setColour (i == project.currentTrack ? colours::row : colours::paper);
        g.fillRect (juce::Rectangle<int> (6, row.getY() + 20, zone - 6, row.getHeight() - 21));
        g.setColour (colours::line);
        for (int staff = 0; staff < t.numStaves(); ++staff)
        {
            const auto pos = staffPos (i, staff);
            for (int l = 0; l < 5; ++l)
                g.fillRect (juce::Rectangle<float> (6.0f, pos.lineY (l) - 0.5f, (float) zone - 6.0f, 1.0f));
        }
        paintHeaderZone (g, i);
        paintTrackLabel (g, i);
    }

    paintMeasureSelection (g);

    if (playhead >= 0)
    {
        const float x = xForTick (playhead);
        if (x >= zone)
        {
            g.setColour (colours::play.withAlpha (0.8f));
            g.fillRect (juce::Rectangle<float> (x - 1.0f, 0.0f, 2.0f, (float) getHeight()));
        }
    }
    else
    {
        // Parado: línea discontinua donde empezará la reproducción
        const float x = xForTick (project.playTick);
        if (x >= zone)
        {
            g.setColour (colours::play.withAlpha (0.45f));
            for (float y = 0.0f; y < (float) getHeight(); y += 8.0f)
                g.fillRect (juce::Rectangle<float> (x - 0.5f, y, 1.0f, 4.0f));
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

void ScoreCanvas::paintTrackLabel (juce::Graphics& g, int trackIndex)
{
    const auto& t = project.song.tracks[(size_t) trackIndex];
    juce::String label;
    label << (trackIndex + 1) << " - " << t.name;
    g.setColour (trackIndex == project.currentTrack ? colours::accent : colours::ink);
    g.setFont (juce::FontOptions (14.0f, trackIndex == project.currentTrack ? juce::Font::bold : juce::Font::plain));
    g.drawText (label, labelArea (trackIndex), juce::Justification::centredLeft, true);
}

void ScoreCanvas::paintMeasureSelection (juce::Graphics& g)
{
    if (! project.measures.active())
        return;

    const int tpm = project.song.ticksPerMeasure();
    const float x1 = juce::jmax ((float) clefZoneWidth(), xForTick ((double) project.measures.from * tpm));
    const float x2 = xForTick ((double) (project.measures.to + 1) * tpm);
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
        g.setColour (colours::cut);
        g.fillRect (r);
        g.setColour (colours::accent.withAlpha (0.6f));
        g.drawRect (r, 1.0f);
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
        g.fillRect (juce::Rectangle<float> (6.0f, a.lineY (4), 1.5f, b.bottomY - a.lineY (4)));
    }

    g.setColour (colours::ink);
    for (int staff = 0; staff < t.numStaves(); ++staff)
    {
        const auto pos = staffPos (trackIndex, staff);
        const bool bass = isBassLike (t.clef, staff);
        const bool octave = t.clef == Clef::Treble8va || t.clef == Clef::Bass8va;

        if (bass) music.draw (g, octave ? glyph::fClef8va : glyph::fClef, 10, pos.lineY (3), sp);
        else      music.draw (g, octave ? glyph::gClef8va : glyph::gClef, 10, pos.lineY (1), sp);

        static const int sharpSteps[7] = { 38, 35, 39, 36, 33, 37, 34 };
        static const int flatSteps[7]  = { 34, 37, 33, 36, 32, 35, 31 };
        const int fifths = song.keyFifths;
        for (int k = 0; k < std::abs (fifths); ++k)
        {
            const int trebleStep = fifths > 0 ? sharpSteps[k] : flatSteps[k];
            const int step = bass ? trebleStep - 14 : trebleStep;
            const float y = pos.bottomY - (float) (step - pos.bottomStep) * sp * 0.5f;
            music.draw (g, fifths > 0 ? glyph::sharp : glyph::flat, 36.0f + k * 8.0f, y, sp);
        }

        const float tx = 36.0f + std::abs (fifths) * 8.0f + 4.0f;
        auto drawNumber = [&] (int value, float baseline)
        {
            float x = tx;
            for (auto c : juce::String (value))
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
        g.fillRect (juce::Rectangle<float> (x - sp * 0.35f, pos.yForStep (pos.bottomStep + r) - 0.6f, width + sp * 0.7f, 1.1f));
    for (int r = -2; r >= rel; r -= 2)
        g.fillRect (juce::Rectangle<float> (x - sp * 0.35f, pos.yForStep (pos.bottomStep + r) - 0.6f, width + sp * 0.7f, 1.1f));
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
        const auto gl = glyphFor (length);
        music.draw (g, glyph::rests[(int) gl.dur], xForTick (tick), gl.dur == Dur::Whole ? pos.lineY (3) : pos.lineY (2), sp);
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

void ScoreCanvas::paintStaffMusic (juce::Graphics& g, int trackIndex, int staff, int firstTick, int lastTick, double playhead)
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

    // Cada nota se divide en figuras dibujables (ligadas si hace falta).
    struct Piece
    {
        const Note* note;
        Segment seg;
        bool first, last;
        Spelled spelled;
        int step;
    };
    std::vector<Piece> pieces;
    std::vector<Segment> segs;
    const int scanFrom = (firstTick / tpm) * tpm;

    for (auto* n : notes)
    {
        if (n->end() < scanFrom || n->start > lastTick)
            continue;
        const auto sp1 = spell (n->pitch + t.displayOffset(), fifths, n->spelling);
        splitForDisplay (n->start, n->length, tpm, segs);
        for (size_t k = 0; k < segs.size(); ++k)
            if (segs[k].start + segs[k].length >= scanFrom && segs[k].start <= lastTick)
                pieces.push_back ({ n, segs[k], k == 0, k + 1 == segs.size(), sp1, sp1.step() });
    }
    std::stable_sort (pieces.begin(), pieces.end(), [] (const Piece& a, const Piece& b)
    {
        return a.seg.start != b.seg.start ? a.seg.start < b.seg.start : a.step < b.step;
    });

    const float headW = music.width (glyph::headBlack, sp);
    const float stemW = sp * 0.12f;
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

    size_t i = 0;
    while (i < pieces.size())
    {
        const int start = pieces[i].seg.start;
        const int measure = start / tpm;
        if (measure != currentMeasure)
        {
            accidentals.clear();
            currentMeasure = measure;
        }

        std::vector<Head> heads;
        for (; i < pieces.size() && pieces[i].seg.start == start; ++i)
        {
            const auto& p = pieces[i];
            Head h { &p, pos.yForStep (p.step), 0, false };
            auto found = accidentals.find (p.step);
            const int inForce = found != accidentals.end() ? found->second : keyAlter (fifths, p.spelled.letter);
            if (p.spelled.alter != inForce)
            {
                if (p.first) // una nota ligada no repite la alteración
                    h.accidental = p.spelled.alter == 0 ? 2 : p.spelled.alter;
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
        const bool stemUp = average < 4.0;

        if (stemUp)
        {
            for (size_t k = 1; k < heads.size(); ++k)
                if (heads[k].piece->step - heads[k - 1].piece->step == 1 && ! heads[k - 1].displaced)
                    heads[k].displaced = true;
        }
        else
        {
            for (size_t k = heads.size() - 1; k-- > 0;)
                if (heads[k + 1].piece->step - heads[k].piece->step == 1 && ! heads[k + 1].displaced)
                    heads[k].displaced = true;
        }

        const float x = xForTick (start);
        const bool anyLeft = ! stemUp && std::any_of (heads.begin(), heads.end(), [] (const Head& h) { return h.displaced; });

        auto colourFor = [&] (const Note* n)
        {
            if (project.selection.count (n->id) > 0)
                return colours::accent;
            if (playhead >= 0 && n->start <= playhead && playhead < n->start + n->soundingLength())
                return colours::sounding; // "tipo karaoke"
            return colours::ink;
        };

        int column = 0;
        int previousAccStep = -1000;
        for (auto it = heads.rbegin(); it != heads.rend(); ++it)
        {
            auto& h = *it;
            const auto* n = h.piece->note;
            const auto hg = h.piece->seg.glyph;
            const auto head = hg.dur == Dur::Whole ? glyph::headWhole : (hg.dur == Dur::Half ? glyph::headHalf : glyph::headBlack);
            const float w = hg.dur == Dur::Whole ? music.width (glyph::headWhole, sp) : headW;
            const float hx = x + (h.displaced ? (stemUp ? headW : -headW) : 0.0f);

            g.setColour (colours::ink);
            paintLedgerLines (g, pos, hx, w, h.piece->step);

            g.setColour (colourFor (n));
            if (h.accidental != 0)
            {
                column = (previousAccStep - h.piece->step < 6) ? column + 1 : 0;
                previousAccStep = h.piece->step;
                const auto sym = h.accidental == 2 ? glyph::natural : (h.accidental > 0 ? glyph::sharp : glyph::flat);
                const float ax = x - (anyLeft ? headW : 0.0f) - music.width (sym, sp) - sp * 0.3f - column * sp * 1.1f;
                music.draw (g, sym, ax, h.y, sp);
            }

            music.draw (g, head, hx, h.y, sp);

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
        }

        // Plica y corchete
        const bool allSelected = std::all_of (heads.begin(), heads.end(),
                                              [this] (const Head& h) { return project.selection.count (h.piece->note->id) > 0; });
        g.setColour (allSelected ? colours::accent : colourFor (heads.front().piece->note));
        const float lowY = heads.front().y, highY = heads.back().y;
        const float middle = pos.lineY (2);

        if (gl.dur != Dur::Whole)
        {
            const auto d = (int) gl.dur;
            if (stemUp)
            {
                const float sx = x + headW - stemW;
                const float topY = juce::jmin (highY - 3.5f * sp, middle);
                g.fillRect (juce::Rectangle<float> (sx, topY, stemW, lowY - topY - sp * 0.15f));
                if (glyph::flagsUp[d] != 0) music.draw (g, glyph::flagsUp[d], sx, topY, sp);
            }
            else
            {
                const float sx = x;
                const float bottomY = juce::jmax (lowY + 3.5f * sp, middle);
                g.fillRect (juce::Rectangle<float> (sx, highY + sp * 0.15f, stemW, bottomY - highY - sp * 0.15f));
                if (glyph::flagsDown[d] != 0) music.draw (g, glyph::flagsDown[d], sx, bottomY, sp);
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
juce::MouseCursor ScoreCanvas::getMouseCursor()
{
    switch (project.tool)
    {
        case Tool::Scissors: return juce::MouseCursor::IBeamCursor;
        case Tool::Glue:     return juce::MouseCursor::PointingHandCursor;
        case Tool::Eraser:   return juce::MouseCursor::CrosshairCursor;
        default:             return juce::MouseCursor::NormalCursor;
    }
}

void ScoreCanvas::mouseDoubleClick (const juce::MouseEvent& e)
{
    const int ti = trackAtY ((int) e.position.y);
    if (ti >= 0 && (labelArea (ti).expanded (4).contains (e.position) || e.position.x < clefZoneWidth()))
        if (onTrackSettings)
            onTrackSettings (ti);
}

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

    // Clic en el nombre o en la zona de la clave: solo selecciona la pista
    if (labelArea (ti).contains (e.position) || e.position.x < clefZoneWidth())
    {
        repaint();
        return;
    }

    if (project.tool == Tool::Scissors)
    {
        drag = Drag::Scissors;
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
                                    case 11: project.setCursor (tick); project.paste(); break;
                                    case 20: if (onTrackSettings) onTrackSettings (ti); break;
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
            project.measures = {};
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
        project.clearSelection();
    repaint();
}

void ScoreCanvas::mouseDrag (const juce::MouseEvent& e)
{
    if (drag == Drag::Scissors)
    {
        const int m = measureAtX (e.position.x);
        project.selectMeasures (std::min (anchorMeasure, m), std::max (anchorMeasure, m), false,
                                { project.song.tracks[(size_t) anchorTrack].id });
        repaint();
        return;
    }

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
    const int staff = track.staffForPitch (dragOriginals.front().second.pitch);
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
        for (int k = 0; k < (int) project.song.tracks.size(); ++k)
        {
            auto& t = project.song.tracks[(size_t) k];
            if (auto* n = t.findNote (id))
            {
                n->start = juce::jmax (0, original.start + dTicks);
                if (dSteps != 0)
                {
                    const auto s = spell (original.pitch + t.displayOffset(), project.song.keyFifths, original.spelling);
                    n->pitch = pitchForStaffStep (k, s.step() + dSteps);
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

    for (auto& t : project.song.tracks)
        t.sortNotes();

    if (pitchChanged && previewPitch >= 0 && onPreview)
        onPreview (previewPitch);

    project.notifyChanged();
    repaint();
}

void ScoreCanvas::mouseUp (const juce::MouseEvent& e)
{
    if (drag == Drag::Scissors)
    {
        // Las tijeras cortan lo seleccionado al soltar (como en Midisoft); se pega con el pegamento.
        project.cutMeasures();
    }
    else if (drag == Drag::Pending)
    {
        const int ti = trackAtY ((int) downPos.y);
        if (ti >= 0)
        {
            const float headW = music.width (glyph::headBlack, sp);
            const int tick = snapTick (tickForX (downPos.x - headW * 0.5f));

            if (project.tool == Tool::Note)
            {
                const int staff = staffAtY (ti, downPos.y);
                int pitch = pitchForStaffStep (ti, staffPos (ti, staff).stepForY (downPos.y));
                int spelling = 0;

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
    else if (drag == Drag::Lasso)
    {
        if (! e.mods.isShiftDown())
            project.clearSelection();

        for (int ti = 0; ti < (int) project.song.tracks.size(); ++ti)
        {
            const auto& t = project.song.tracks[(size_t) ti];
            for (auto& n : t.notes)
            {
                const auto pos = staffPos (ti, t.staffForPitch (n.pitch));
                const juce::Point<float> c (xForTick (n.start) + sp * 0.6f, pos.yForStep (displayStep (t, n)));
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
    if (ti < 0 || project.tool != Tool::Note || e.position.x < clefZoneWidth() || labelArea (ti).contains (e.position))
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

    if (! e.mods.isShiftDown() && juce::exactlyEqual (wheel.deltaX, 0.0f) && canScrollVertically)
    {
        juce::Component::mouseWheelMove (e, wheel);
        return;
    }

    const float delta = ! juce::exactlyEqual (wheel.deltaX, 0.0f) ? wheel.deltaX : wheel.deltaY;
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
        project.clearSelection();
        project.pendingAccidental = 0;
        project.notifyChanged (false);
        repaint();
        return true;
    }

    // Supr y Retroceso (Mayús+Supr = Cortar, lo gestiona la ventana principal)
    if (code == juce::KeyPress::deleteKey && ! shift)
    {
        if (project.measures.active()) project.cutMeasures();
        else project.deleteSelection();
        repaint();
        return true;
    }
    if (code == juce::KeyPress::backspaceKey && ! k.getModifiers().isAltDown()) { project.backspace(); afterKeyboardEdit (-1); return true; }

    if (ctrl || (shift && (code == juce::KeyPress::deleteKey || code == juce::KeyPress::insertKey)))
        return false; // atajos de menú: los gestiona la ventana principal

    // Las teclas de función son del transporte (F2...F8, como en Midisoft): las gestiona la ventana principal
    if (code >= juce::KeyPress::F1Key && code <= juce::KeyPress::F12Key)
        return false;

    const std::pair<int, int> numpad[] = {
        { juce::KeyPress::numberPad1, kPPQ * 4 }, { juce::KeyPress::numberPad2, kPPQ * 2 },
        { juce::KeyPress::numberPad4, kPPQ },     { juce::KeyPress::numberPad8, kPPQ / 2 },
        { juce::KeyPress::numberPad6, kPPQ / 4 }, { juce::KeyPress::numberPad3, kPPQ / 8 },
        { juce::KeyPress::numberPad7, kPPQ / 16 } };
    for (auto& [key, ticks] : numpad)
        if (code == key) { project.setDuration (ticks); repaint(); return true; }
    if (code == juce::KeyPress::numberPad0)            { project.enterRest(); afterKeyboardEdit (-1); return true; }
    if (code == juce::KeyPress::numberPadDecimalPoint) { project.toggleDot(); repaint(); return true; }
    if (code == juce::KeyPress::numberPadAdd)          { project.applyAccidentalToSelection (1); afterKeyboardEdit (previewSelection()); return true; }
    if (code == juce::KeyPress::numberPadSubtract)     { project.applyAccidentalToSelection (-1); afterKeyboardEdit (previewSelection()); return true; }

    if (project.pianoMode)
        return handlePianoKey (k);

    const auto ch = juce::CharacterFunctions::toLowerCase (k.getTextCharacter());

    // Mayús + número: figura (para teclados sin teclado numérico). No pisa # + = de algunos teclados.
    if (shift && code >= '1' && code <= '8' && ! juce::String ("#+=").containsChar (ch))
    {
        const std::pair<int, int> byDigit[] = { { '1', kPPQ * 4 }, { '2', kPPQ * 2 }, { '4', kPPQ }, { '8', kPPQ / 2 },
                                                { '6', kPPQ / 4 }, { '3', kPPQ / 8 }, { '7', kPPQ / 16 } };
        for (auto& [digit, ticks] : byDigit)
            if (code == digit) { project.setDuration (ticks); repaint(); return true; }
    }

    static const juce::String letters ("cdefgab");
    const int letter = ch != 0 ? letters.indexOfChar (ch) : -1;
    if (letter >= 0)
    {
        afterKeyboardEdit (project.enterLetter (letter, shift));
        return true;
    }

    switch (ch)
    {
        // 1...5: herramientas, en el orden de la paleta
        case '1': project.tool = Tool::Select; project.notifyChanged (false); break;
        case '2': project.tool = Tool::Note; project.notifyChanged (false); break;
        case '3': project.tool = Tool::Eraser; project.notifyChanged (false); break;
        case '4': project.tool = Tool::Scissors; project.notifyChanged (false); break;
        case '5': project.tool = Tool::Glue; project.notifyChanged (false); break;
        // Figuras que siguen en la fila de números (el resto, en el teclado numérico)
        case '8': project.setDuration (kPPQ / 2); break;
        case '6': project.setDuration (kPPQ / 4); break;
        case '7': project.setDuration (kPPQ / 16); break;
        case '.': project.toggleDot(); break;
        case 't': project.toggleTriplet(); break;
        case 'l': project.stepEntry.tieToLast = ! project.stepEntry.tieToLast; project.notifyChanged (false); break;
        case '0': project.enterRest(); afterKeyboardEdit (-1); return true;
        case '+':
        case '#': project.applyAccidentalToSelection (1); afterKeyboardEdit (previewSelection()); return true;
        case '-': project.applyAccidentalToSelection (-1); afterKeyboardEdit (previewSelection()); return true;
        case '=': project.applyAccidentalToSelection (2); afterKeyboardEdit (previewSelection()); return true;
        case 'j': project.flipEnharmonicSelection(); break;
        case 'v': project.tool = Tool::Select; project.notifyChanged (false); break;
        case 'n': project.tool = Tool::Note; project.notifyChanged (false); break;
        case 'x': project.tool = Tool::Eraser; project.notifyChanged (false); break;
        case 'k': project.tool = Tool::Scissors; project.notifyChanged (false); break;
        case 'p': project.tool = Tool::Glue; project.notifyChanged (false); break;
        default: return false;
    }
    repaint();
    return true;
}

//==============================================================================
Ruler::Ruler (Project& p, ScoreCanvas& c) : project (p), canvas (c) {}

void Ruler::paint (juce::Graphics& g)
{
    g.fillAll (juce::Colours::white);
    g.setColour (juce::Colour (0xff808080));
    g.drawHorizontalLine (getHeight() - 1, 0.0f, (float) getWidth());

    juce::Graphics::ScopedSaveState state (g);
    g.reduceClipRegion (leftInset + canvas.clefZoneWidth(), 0, getWidth(), getHeight());

    const auto& song = project.song;
    const int tpm = song.ticksPerMeasure();
    const int beat = song.ticksPerBeat();
    const int first = juce::jmax (0, (int) canvas.scrollTick);
    const int last = (int) (canvas.scrollTick + canvas.visibleTicks()) + tpm;

    g.setFont (juce::FontOptions (13.0f));
    for (int t = (first / beat) * beat; t <= last; t += beat)
    {
        const float x = (float) leftInset + canvas.xForTick (t);
        const bool bar = t % tpm == 0;
        g.setColour (juce::Colours::black);
        g.fillRect (juce::Rectangle<float> (x, bar ? 2.0f : (float) getHeight() - 8.0f, 1.0f, bar ? (float) getHeight() - 3.0f : 7.0f));
        if (bar)
            g.drawText (juce::String (t / tpm + 1), juce::Rectangle<float> (x + 3, 2, 40, 14), juce::Justification::centredLeft);

        // subdivisiones (corcheas)
        const float half = (float) leftInset + canvas.xForTick (t + beat / 2);
        g.fillRect (juce::Rectangle<float> (half, (float) getHeight() - 5.0f, 1.0f, 4.0f));
    }

    const float cx = (float) leftInset + canvas.xForTick (project.cursorTick);
    g.setColour (juce::Colour (0xff0a5fd0));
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

void Ruler::mouseDown (const juce::MouseEvent& e)
{
    // Clic en la regla: elige desde dónde se reproduce (sin mover el cursor de escritura)
    const double tick = canvas.tickForX (e.position.x - (float) leftInset);
    const int beat = project.song.ticksPerBeat();
    const int target = juce::jmax (0, (int) std::lround (tick / beat) * beat);
    if (onSetPlayTick) onSetPlayTick (target);
    else project.playTick = target;
    repaint();
    canvas.repaint();
    canvas.grabKeyboardFocus();
}
} // namespace ss
