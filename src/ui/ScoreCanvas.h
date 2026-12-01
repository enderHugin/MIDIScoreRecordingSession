// ScoreCanvas.h
#pragma once
#include "../model/Project.h"
#include "../model/Notation.h"
#include "MusicFont.h"
#include <functional>

namespace ss
{
/** Vista de partitura: un pentagrama (o gran pentagrama) por pista, con su nombre encima,
    editable con ratón y teclado, como el "Score View" de Midisoft. */
class ScoreCanvas : public juce::Component
{
public:
    ScoreCanvas (Project& project, const MusicFont& font);

    static constexpr float sp = 9.0f;            // espacio entre líneas del pentagrama
    static constexpr int topMargin = 44;
    static constexpr int grandGap = 62;
    static int rowHeight (const Track& t) noexcept;
    int rowTop (int trackIndex) const noexcept;
    int totalHeight() const noexcept;
    int trackAtY (int y) const noexcept;

    // Vista horizontal
    double pxPerTick = 0.13;
    double scrollTick = 0.0;
    int clefZoneWidth() const noexcept;
    float xForTick (double tick) const noexcept;
    double tickForX (float x) const noexcept;
    double visibleTicks() const noexcept;
    void ensureTickVisible (double tick);
    void zoom (double factor, float anchorX);

    // Conexiones con el resto de la aplicación
    std::function<void (int pitch)> onPreview;
    std::function<double()> getPlayhead;      // devuelve < 0 si no se está reproduciendo
    std::function<void()> onTogglePlay;
    std::function<void()> onViewChanged;      // desplazamiento o zoom
    std::function<void (int trackIndex)> onTrackSettings;

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    bool keyPressed (const juce::KeyPress&) override;
    juce::MouseCursor getMouseCursor() override;

private:
    struct StaffPos
    {
        float bottomY;
        int bottomStep;
        float lineY (int line) const noexcept { return bottomY - (float) line * sp; }
        float yForStep (int step) const noexcept { return bottomY - (float) (step - bottomStep) * sp * 0.5f; }
        int stepForY (float y) const noexcept { return bottomStep + juce::roundToInt ((bottomY - y) / (sp * 0.5f)); }
    };

    struct Hit
    {
        int track = -1;
        uint32_t noteId = 0;
    };

    StaffPos staffPos (int trackIndex, int staff) const noexcept;
    int staffAtY (int trackIndex, float y) const noexcept;
    juce::Rectangle<float> labelArea (int trackIndex) const;
    Hit noteAt (juce::Point<float> p) const;
    int snapTick (double tick) const noexcept;
    int pitchForStaffStep (int trackIndex, int step) const noexcept;
    int displayStep (const Track& t, const Note& n) const;
    int endMeasure() const noexcept;
    int measureAtX (float x) const noexcept;

    void paintTrackLabel (juce::Graphics&, int trackIndex);
    void paintHeaderZone (juce::Graphics&, int trackIndex);
    void paintStaffMusic (juce::Graphics&, int trackIndex, int staff, int firstTick, int lastTick, double playhead);
    void paintRests (juce::Graphics&, const StaffPos&, const std::vector<const Note*>& notes, int firstTick, int lastTick);
    void paintLedgerLines (juce::Graphics&, const StaffPos&, float x, float width, int step);
    void paintMeasureSelection (juce::Graphics&);
    void paintGhost (juce::Graphics&);

    bool handlePianoKey (const juce::KeyPress&);
    void afterKeyboardEdit (int previewPitch);

    Project& project;
    const MusicFont& music;

    enum class Drag { None, Pending, Move, Lasso, Scissors };
    Drag drag = Drag::None;
    juce::Point<float> downPos;
    int anchorTick = 0, anchorStep = 0, anchorTrack = -1, anchorMeasure = 0;
    bool dragCheckpointed = false;
    int lastDragTicks = 0, lastDragSteps = 0;
    std::vector<std::pair<uint32_t, Note>> dragOriginals;
    juce::Rectangle<float> lasso;

    int hoverTrack = -1, hoverStaff = 0, hoverStep = 0, hoverTick = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ScoreCanvas)
};

/** Regla de compases sobre la partitura (como en Midisoft): números de compás y marcas de pulso.
    Un clic coloca el cursor en ese punto. */
class Ruler : public juce::Component
{
public:
    Ruler (Project& project, ScoreCanvas& canvas);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    std::function<double()> getPlayhead;
    std::function<void (int tick)> onSetPlayTick;
    int leftInset = 0; // ancho de lo que haya a la izquierda de la partitura

private:
    Project& project;
    ScoreCanvas& canvas;
};
} // namespace ss
