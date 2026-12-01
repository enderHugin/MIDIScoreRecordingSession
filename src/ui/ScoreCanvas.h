// ScoreCanvas.h
#pragma once
#include "../model/Project.h"
#include "../model/Notation.h"
#include "MusicFont.h"
#include <functional>

namespace ss
{
/** Vista de partitura: un pentagrama (o gran pentagrama) por pista, editable con ratón y teclado. */
class ScoreCanvas : public juce::Component
{
public:
    ScoreCanvas (Project& project, const MusicFont& font);

    static constexpr float sp = 10.0f;          // espacio entre líneas del pentagrama
    static constexpr int topMargin = 46;
    static constexpr int grandGap = 70;
    static int rowHeight (const Track& t) noexcept;
    int rowTop (int trackIndex) const noexcept;
    int totalHeight() const noexcept;

    // Vista horizontal
    double pxPerTick = 0.15;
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

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    bool keyPressed (const juce::KeyPress&) override;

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
    int trackAtY (int y) const noexcept;
    int staffAtY (int trackIndex, float y) const noexcept;
    Hit noteAt (juce::Point<float> p) const;
    int snapTick (double tick) const noexcept;
    int pitchForStaffStep (int step) const noexcept;
    int endMeasure() const noexcept;

    void paintHeaderZone (juce::Graphics&, int trackIndex);
    void paintStaffMusic (juce::Graphics&, int trackIndex, int staff, int firstTick, int lastTick);
    void paintRests (juce::Graphics&, const StaffPos&, const std::vector<const Note*>& notes, int firstTick, int lastTick);
    void paintLedgerLines (juce::Graphics&, const StaffPos&, float x, float width, int step);
    void paintGhost (juce::Graphics&);

    bool handlePianoKey (const juce::KeyPress&);
    void afterKeyboardEdit (int previewPitch);

    Project& project;
    const MusicFont& music;

    enum class Drag { None, Pending, Move, Lasso };
    Drag drag = Drag::None;
    juce::Point<float> downPos;
    int anchorTick = 0, anchorStep = 0;
    bool dragCheckpointed = false;
    int lastDragTicks = 0, lastDragSteps = 0;
    std::vector<std::pair<uint32_t, Note>> dragOriginals;
    juce::Rectangle<float> lasso;

    int hoverTrack = -1, hoverStaff = 0, hoverStep = 0, hoverTick = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ScoreCanvas)
};
} // namespace ss
