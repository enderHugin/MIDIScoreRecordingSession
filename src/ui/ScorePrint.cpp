// ScorePrint.cpp
#include "ScorePrint.h"
#include "PdfGraphics.h"
#include "ScoreCanvas.h"
#include "../model/Project.h"
#include <set>

namespace ss
{
float PrintOptions::pageWidth() const noexcept
{
    const float w = paper == Letter ? 612.0f : paper == A3 ? 841.89f : 595.28f;
    const float h = paper == Letter ? 792.0f : paper == A3 ? 1190.55f : 841.89f;
    return landscape ? h : w;
}

float PrintOptions::pageHeight() const noexcept
{
    const float w = paper == Letter ? 612.0f : paper == A3 ? 841.89f : 595.28f;
    const float h = paper == Letter ? 792.0f : paper == A3 ? 1190.55f : 841.89f;
    return landscape ? w : h;
}

namespace
{
struct System
{
    int firstMeasure = 0, lastMeasure = 0; // ambos incluidos
    double pxPerTick = 0.1;
};

/** Reparte los compases en sistemas. Dentro de un sistema la distancia es proporcional a la duración;
    lo que manda es la nota más apretada: dos notas seguidas necesitan al menos ~2,6 espacios. */
std::vector<System> layoutSystems (const Song& song, const PrintOptions& o, float available)
{
    const int numMeasures = song.numMeasures();
    const float sp = o.staffSpace;
    const double natural = 5.5 * sp / kPPQ; // una negra = 5,5 espacios
    // Lo que necesita cada compás (px por tick), según su hueco más corto entre notas
    std::vector<double> need ((size_t) numMeasures, natural);
    for (int m = 0; m < numMeasures; ++m)
    {
        const int a = song.measureStart (m), b = song.measureStart (m + 1);
        std::set<int> onsets { a, b };
        for (auto& t : song.tracks)
            for (auto& n : t.notes)
                if (n.start >= a && n.start < b)
                    onsets.insert (n.start);
        int gap = b - a;
        for (auto it = onsets.begin(); std::next (it) != onsets.end(); ++it)
            gap = juce::jmin (gap, *std::next (it) - *it);
        gap = juce::jmax (gap, kPPQ / 8); // fusas y más cortas: no más sitio que una fusa
        need[(size_t) m] = juce::jmax (natural, 3.4 * sp / gap);
    }

    std::vector<System> systems;
    int m = 0;
    while (m < numMeasures)
    {
        System s;
        s.firstMeasure = m;
        double ticks = song.measureLength (m), req = need[(size_t) m];
        int last = m;
        while (last + 1 < numMeasures)
        {
            if (o.measuresPerSystem > 0 && last - m + 1 >= o.measuresPerSystem)
                break;
            const double t2 = ticks + song.measureLength (last + 1);
            const double r2 = juce::jmax (req, need[(size_t) last + 1]);
            if (o.measuresPerSystem <= 0 && t2 * r2 > available)
                break;
            ticks = t2;
            req = r2;
            ++last;
        }
        s.lastMeasure = last;
        s.pxPerTick = available / ticks;
        // El último sistema, si se queda corto, no se estira de lado a lado
        if (last == numMeasures - 1 && ticks * req < available * 0.65 && o.measuresPerSystem <= 0 && ! systems.empty())
            s.pxPerTick = juce::jmax (req, systems.back().pxPerTick * 0.85);
        systems.push_back (s);
        m = last + 1;
    }
    return systems;
}
} // namespace

struct ScorePdfWriter::Impl
{
    struct Placed { size_t system; int page; float y; };

    Impl (const Song& original, const MusicFont& music, const PrintOptions& options, juce::String& error)
        : o (options), canvas (project, music)
    {
        // Una copia con solo las pistas elegidas, sin selección ni cursor
        project.song = original;
        if (! o.tracks.empty())
        {
            std::vector<Track> kept;
            for (int i : o.tracks)
                if (i >= 0 && i < (int) original.tracks.size())
                    kept.push_back (original.tracks[(size_t) i]);
            project.song.tracks = std::move (kept);
        }
        if (project.song.tracks.empty())
        {
            error = txt ("No hay ninguna pista que imprimir.");
            return;
        }
        project.currentTrack = 0;
        project.cursorTick = 0;

        canvas.configureForPrint (o.staffSpace);
        if (o.themeColours)
            canvas.setScoreColours (o.staff, o.notes, o.text);
        else
            canvas.setScoreColours (juce::Colours::black, juce::Colours::black, juce::Colours::black);

        pageW = o.pageWidth();
        pageH = o.pageHeight();
        contentW = pageW - margin * 2.0f;
        zone = (float) canvas.clefZoneWidth() + canvas.leftPad();
        systems = layoutSystems (project.song, o, contentW - zone - 2.0f);

        systemH = (float) canvas.totalHeight();
        labelPad = o.staffSpace * 2.4f;   // el primer sistema lleva los nombres de las pistas encima
        const float gap = o.staffSpace * 3.0f;
        // Sin número de compás, el sistema no necesita tanto sitio arriba
        trimTop = juce::jmax (0.0f, (float) canvas.topMargin - o.staffSpace * 3.2f);

        hasTitle = o.title.isNotEmpty() || o.subtitle.isNotEmpty() || o.composer.isNotEmpty();
        titleH = hasTitle ? 30.0f + (o.subtitle.isNotEmpty() ? 18.0f : 0.0f) + (o.composer.isNotEmpty() ? 14.0f : 0.0f) + 10.0f : 0.0f;
        const float footer = o.pageNumbers ? 22.0f : 0.0f;

        // Reparto en páginas
        int page = 0;
        float y = margin + titleH;
        for (size_t i = 0; i < systems.size(); ++i)
        {
            const float h = systemH - (i == 0 ? -labelPad : trimTop);
            if (y + h > pageH - margin - footer && y > margin + (page == 0 ? titleH : 0.0f) + 1.0f)
            {
                ++page;
                y = margin;
            }
            placed.push_back ({ i, page, y });
            y += h + gap;
        }
        pages = page + 1;
        pdf = std::make_unique<PdfDocument> (pageW, pageH);
        pdf->title = o.title;
        pdf->author = o.composer;
    }

    void renderPage (int p)
    {
        auto& g = pdf->newPage();
        const auto textColour = o.themeColours ? o.text : juce::Colours::black;
        if (p == 0 && hasTitle)
        {
            float ty = margin;
            g.setColour (textColour);
            g.setFont (juce::FontOptions (22.0f, juce::Font::bold));
            g.drawText (o.title, juce::Rectangle<float> (margin, ty, contentW, 30.0f), juce::Justification::centred, true);
            ty += 30.0f;
            if (o.subtitle.isNotEmpty())
            {
                g.setFont (juce::FontOptions (14.0f));
                g.drawText (o.subtitle, juce::Rectangle<float> (margin, ty, contentW, 18.0f), juce::Justification::centred, true);
                ty += 18.0f;
            }
            if (o.composer.isNotEmpty())
            {
                g.setFont (juce::FontOptions (11.0f, juce::Font::italic));
                g.drawText (o.composer, juce::Rectangle<float> (margin, ty, contentW, 14.0f), juce::Justification::centredRight, true);
            }
        }

        for (auto& pl : placed)
        {
            if (pl.page != p)
                continue;
            const auto& s = systems[pl.system];
            const double startTick = project.song.measureStart (s.firstMeasure);
            const double ticks = project.song.measureStart (s.lastMeasure + 1) - startTick;
            canvas.scrollTick = startTick;
            canvas.pxPerTick = s.pxPerTick;
            canvas.printLabels = pl.system == 0;
            const float w = zone + (float) (ticks * s.pxPerTick) + 1.0f;
            canvas.setSize (juce::roundToInt (w), (int) systemH);

            const float top = pl.system == 0 ? -labelPad : trimTop;
            juce::Graphics::ScopedSaveState save (g);
            g.addTransform (juce::AffineTransform::translation (margin, pl.y - top));
            // Solo se recorta de lado: las notas muy agudas o muy graves pueden salirse del sistema
            g.reduceClipRegion (juce::Rectangle<float> (0.0f, top - systemH, w + 0.5f, systemH * 3.0f).getSmallestIntegerContainer());
            canvas.paint (g);

            // Línea (y corchete) que une los pentagramas del sistema, si hay más de una pista
            const int numTracks = (int) project.song.tracks.size();
            if (numTracks > 1)
            {
                const float y0 = (float) canvas.topMargin;
                const auto& lastTrack = project.song.tracks.back();
                const float y1 = (float) (canvas.rowTop (numTracks - 1) + canvas.topMargin)
                                 + (lastTrack.numStaves() == 2 ? 8.0f * o.staffSpace + (float) canvas.grandGap : 4.0f * o.staffSpace);
                g.setColour (o.themeColours ? o.staff : juce::Colours::black);
                g.fillRect (juce::Rectangle<float> (5.5f, y0, juce::jmax (1.0f, o.staffSpace * 0.16f), y1 - y0));
                g.fillRect (juce::Rectangle<float> (2.0f, y0, o.staffSpace * 0.5f, y1 - y0));
            }

            // Número del primer compás, encima del principio del sistema
            if (o.measureNumbers && pl.system > 0)
            {
                g.setColour (textColour);
                g.setFont (juce::FontOptions (o.staffSpace * 1.6f, juce::Font::italic));
                const float staffTop = (float) canvas.topMargin;
                g.drawText (juce::String (s.firstMeasure + 1), juce::Rectangle<float> (2.0f, staffTop - o.staffSpace * 3.0f, 40.0f, o.staffSpace * 2.2f),
                            juce::Justification::bottomLeft, false);
            }
        }

        if (o.pageNumbers && pages > 1)
        {
            g.setColour (textColour);
            g.setFont (juce::FontOptions (10.0f));
            g.drawText (juce::String (p + 1) + " / " + juce::String (pages),
                        juce::Rectangle<float> (margin, pageH - margin * 0.5f - 12.0f, contentW, 12.0f), juce::Justification::centred, false);
        }
    }

    PrintOptions o;
    Project project;
    ScoreCanvas canvas;
    std::unique_ptr<PdfDocument> pdf;
    std::vector<System> systems;
    std::vector<Placed> placed;
    int pages = 0;
    const float margin = 42.0f; // 15 mm
    float pageW = 0, pageH = 0, contentW = 0, zone = 0, systemH = 0, labelPad = 0, trimTop = 0, titleH = 0;
    bool hasTitle = false;
};

ScorePdfWriter::ScorePdfWriter (const Song& song, const MusicFont& music, const PrintOptions& options)
    : impl (std::make_unique<Impl> (song, music, options, error)) {}
ScorePdfWriter::~ScorePdfWriter() = default;
int ScorePdfWriter::numPages() const noexcept { return ok() ? impl->pages : 0; }
void ScorePdfWriter::renderPage (int page) { if (ok()) impl->renderPage (page); }
bool ScorePdfWriter::write (const juce::File& file, juce::String& errorOut)
{
    if (! ok())
    {
        errorOut = error;
        return false;
    }
    return impl->pdf->write (file, errorOut);
}

bool exportScorePdf (const Song& song, const MusicFont& music, const PrintOptions& options,
                     const juce::File& file, juce::String& error, int* numPagesOut)
{
    ScorePdfWriter writer (song, music, options);
    if (! writer.ok())
    {
        error = writer.error;
        return false;
    }
    for (int p = 0; p < writer.numPages(); ++p)
        writer.renderPage (p);
    if (numPagesOut != nullptr)
        *numPagesOut = writer.numPages();
    return writer.write (file, error);
}
} // namespace ss
