// TouchAid.h
#pragma once
#include <juce_gui_basics/juce_gui_basics.h>

namespace ss
{
/** Ayuda para escribir con el dedo (tableta, móvil): un puntero desplazado del dedo, o una lupa
    que enseña aumentado lo que hay bajo el dedo. Con las dos se apunta moviendo el dedo y se actúa
    al levantarlo; dejando el dedo quieto un momento, se arrastra (en un hueco: selección con lazo). */
struct TouchAid
{
    enum Mode { Off = 0, Pointer, Magnifier };
    enum PointerShape { Cross = 0, Dot, CircleCross, CircleDot };
    enum LensShape { Round = 0, Rounded, Square };

    int mode = Off;
    float holdSeconds = 0.45f;   // dedo quieto este tiempo: agarrar y arrastrar (o lazo)
    // Puntero
    juce::Colour colour { 0xffd0402a };
    float opacity = 1.0f, thickness = 1.6f;
    int pointerShape = CircleCross;
    float pointerX = 0.0f, pointerY = -70.0f;     // dónde está el puntero respecto al dedo
    // Lupa
    int lensShape = Round;
    float lensSize = 130.0f, zoom = 2.0f;
    float lensX = 0.0f, lensY = -110.0f;          // dónde se ve la lupa respecto al dedo

    /** El punto donde se actúa respecto al dedo (con la lupa, el propio dedo). */
    juce::Point<float> actionOffset() const { return mode == Pointer ? juce::Point<float> (pointerX, pointerY) : juce::Point<float>(); }

    juce::var toVar() const;
    static TouchAid fromVar (const juce::var&);
};

/** Ventana para elegir la ayuda táctil y ajustar el puntero y la lupa (se ve al momento). */
class TouchAidEditor : public juce::Component
{
public:
    TouchAidEditor (TouchAid start, std::function<void (const TouchAid&)> onChange);
    void resized() override;
    void paint (juce::Graphics&) override;

private:
    TouchAid aid;
    std::function<void (const TouchAid&)> changed;
    bool updating = false;

    juce::Label modeLabel, pointerTitle, lensTitle;
    juce::ComboBox mode, pointerShape, lensShape;
    juce::TextButton colourButton;
    struct Row { juce::Label label; juce::Slider slider; };
    Row hold, opacity, thickness, pointerX, pointerY, lensSize, zoom, lensX, lensY;
    juce::Label shapeLabel, lensShapeLabel, colourLabel, hint;
    juce::Rectangle<int> previewArea;   // ejemplo: un trozo de partitura con el dedo y el puntero o la lupa
    void paintPreview (juce::Graphics&, juce::Rectangle<float>) const;

    void setupRow (Row&, const juce::String& name, double lo, double hi, double step, const juce::String& suffix,
                   std::function<void (double)> set);
    void refresh();
    void apply();
};
} // namespace ss
