// TouchAid.cpp
#include "TouchAid.h"
#include "Style.h"
#include <juce_gui_extra/juce_gui_extra.h>

namespace ss
{
namespace { juce::String txt (const char* s) { return juce::String::fromUTF8 (s); } }

juce::var TouchAid::toVar() const
{
    auto* o = new juce::DynamicObject();
    o->setProperty ("modo", mode);
    o->setProperty ("agarrar", holdSeconds);
    o->setProperty ("color", colour.toString());
    o->setProperty ("opacidad", opacity);
    o->setProperty ("grosor", thickness);
    o->setProperty ("forma", pointerShape);
    o->setProperty ("punteroH", pointerX);
    o->setProperty ("punteroV", pointerY);
    o->setProperty ("lupaForma", lensShape);
    o->setProperty ("lupaTamano", lensSize);
    o->setProperty ("aumento", zoom);
    o->setProperty ("lupaH", lensX);
    o->setProperty ("lupaV", lensY);
    return juce::var (o);
}

TouchAid TouchAid::fromVar (const juce::var& v)
{
    TouchAid t;
    if (! v.isObject()) return t;
    auto num = [&v] (const char* k, float def, float lo, float hi) { return juce::jlimit (lo, hi, (float) (double) v.getProperty (k, def)); };
    t.mode = juce::jlimit (0, 2, (int) v.getProperty ("modo", 0));
    t.holdSeconds = num ("agarrar", 0.45f, 0.15f, 2.0f);
    if (v.hasProperty ("color")) t.colour = juce::Colour::fromString (v["color"].toString());
    t.opacity = num ("opacidad", 1.0f, 0.1f, 1.0f);
    t.thickness = num ("grosor", 1.6f, 0.5f, 6.0f);
    t.pointerShape = juce::jlimit (0, 3, (int) v.getProperty ("forma", (int) CircleCross));
    t.pointerX = num ("punteroH", 0.0f, -200.0f, 200.0f);
    t.pointerY = num ("punteroV", -70.0f, -200.0f, 200.0f);
    t.lensShape = juce::jlimit (0, 2, (int) v.getProperty ("lupaForma", 0));
    t.lensSize = num ("lupaTamano", 130.0f, 60.0f, 300.0f);
    t.zoom = num ("aumento", 2.0f, 1.25f, 5.0f);
    t.lensX = num ("lupaH", 0.0f, -250.0f, 250.0f);
    t.lensY = num ("lupaV", -110.0f, -300.0f, 300.0f);
    return t;
}

//==============================================================================
TouchAidEditor::TouchAidEditor (TouchAid start, std::function<void (const TouchAid&)> onChange)
    : aid (start), changed (std::move (onChange))
{
    auto label = [this] (juce::Label& l, const juce::String& t, bool bold = false)
    {
        l.setText (t, juce::dontSendNotification);
        l.setFont (juce::FontOptions (14.0f, bold ? juce::Font::bold : juce::Font::plain));
        addAndMakeVisible (l);
    };
    label (modeLabel, txt ("Al escribir con el dedo:"));
    mode.addItemList ({ txt ("Sin ayuda (el dedo actúa donde toca)"), txt ("Puntero desplazado del dedo"),
                        txt ("Lupa: lo que hay bajo el dedo, aumentado") }, 1);
    mode.onChange = [this] { if (! updating) { aid.mode = mode.getSelectedItemIndex(); apply(); } };
    addAndMakeVisible (mode);

    setupRow (hold, txt ("Dedo quieto para agarrar"), 0.15, 2.0, 0.05, " s", [this] (double v) { aid.holdSeconds = (float) v; });
    hold.slider.setTooltip (txt ("Cuánto tiempo hay que dejar el dedo quieto para agarrar lo que hay bajo el puntero (y arrastrarlo) "
                                 "o, en un hueco, empezar el lazo. Menos: más rápido, pero es más fácil agarrar sin querer al apuntar."));
    label (pointerTitle, txt ("Puntero"), true);
    label (shapeLabel, txt ("Forma:"));
    pointerShape.addItemList ({ txt ("Solo cruz"), txt ("Un puntito"), txt ("Círculo con cruz"), txt ("Círculo con puntito") }, 1);
    pointerShape.onChange = [this] { if (! updating) { aid.pointerShape = pointerShape.getSelectedItemIndex(); apply(); } };
    addAndMakeVisible (pointerShape);
    label (colourLabel, txt ("Color:"));
    colourButton.onClick = [this]
    {
        auto sel = std::make_unique<juce::ColourSelector> (juce::ColourSelector::showColourAtTop | juce::ColourSelector::showSliders
                                                           | juce::ColourSelector::showColourspace);
        sel->setCurrentColour (aid.colour, juce::dontSendNotification);
        sel->setSize (280, 320);
        struct L : juce::ChangeListener
        {
            TouchAidEditor* e;
            void changeListenerCallback (juce::ChangeBroadcaster* b) override
            {
                e->aid.colour = static_cast<juce::ColourSelector*> (b)->getCurrentColour().withAlpha (1.0f);
                e->apply();
            }
        };
        static L listener;
        listener.e = this;
        sel->addChangeListener (&listener);
        juce::CallOutBox::launchAsynchronously (std::move (sel), colourButton.getScreenBounds(), nullptr);
    };
    addAndMakeVisible (colourButton);
    setupRow (opacity, txt ("Opacidad"), 10, 100, 1, "%", [this] (double v) { aid.opacity = (float) v / 100.0f; });
    setupRow (thickness, txt ("Grosor de línea"), 0.5, 6, 0.1, " px", [this] (double v) { aid.thickness = (float) v; });
    setupRow (pointerX, txt ("Desplazamiento horizontal"), -200, 200, 1, " px", [this] (double v) { aid.pointerX = (float) v; });
    setupRow (pointerY, txt ("Desplazamiento vertical"), -200, 200, 1, " px", [this] (double v) { aid.pointerY = (float) v; });

    label (lensTitle, txt ("Lupa"), true);
    label (lensShapeLabel, txt ("Forma:"));
    lensShape.addItemList ({ txt ("Redonda"), txt ("Rectángulo redondeado"), txt ("Cuadrada") }, 1);
    lensShape.onChange = [this] { if (! updating) { aid.lensShape = lensShape.getSelectedItemIndex(); apply(); } };
    addAndMakeVisible (lensShape);
    setupRow (lensSize, txt ("Tamaño"), 60, 300, 1, " px", [this] (double v) { aid.lensSize = (float) v; });
    setupRow (zoom, txt ("Aumento"), 1.25, 5, 0.05, "x", [this] (double v) { aid.zoom = (float) v; });
    setupRow (lensX, txt ("Desplazamiento horizontal"), -250, 250, 1, " px", [this] (double v) { aid.lensX = (float) v; });
    setupRow (lensY, txt ("Desplazamiento vertical"), -300, 300, 1, " px", [this] (double v) { aid.lensY = (float) v; });

    label (hint, txt ("Con la ayuda activada: mueve el dedo para apuntar y levántalo para actuar. Deja el dedo quieto "
                      "medio segundo para arrastrar lo que hay debajo (en un hueco, para seleccionar con lazo). "
                      "Con dos dedos se desplaza la partitura. Desplazamientos negativos: arriba y a la izquierda."));
    hint.setFont (juce::FontOptions (13.0f));
    hint.setJustificationType (juce::Justification::topLeft);
    hint.setMinimumHorizontalScale (1.0f);
    refresh();
}

void TouchAidEditor::setupRow (Row& r, const juce::String& name, double lo, double hi, double step, const juce::String& suffix,
                               std::function<void (double)> set)
{
    r.label.setText (name, juce::dontSendNotification);
    r.label.setFont (juce::FontOptions (14.0f));
    addAndMakeVisible (r.label);
    r.slider.setSliderStyle (juce::Slider::LinearHorizontal);
    r.slider.setTextBoxStyle (juce::Slider::TextBoxRight, false, 64, 20);
    r.slider.setRange (lo, hi, step);
    r.slider.setTextValueSuffix (suffix);
    r.slider.onValueChange = [this, set, &r] { if (! updating) { set (r.slider.getValue()); apply(); } };
    addAndMakeVisible (r.slider);
}

void TouchAidEditor::refresh()
{
    const juce::ScopedValueSetter<bool> svs (updating, true);
    mode.setSelectedItemIndex (aid.mode, juce::dontSendNotification);
    pointerShape.setSelectedItemIndex (aid.pointerShape, juce::dontSendNotification);
    lensShape.setSelectedItemIndex (aid.lensShape, juce::dontSendNotification);
    opacity.slider.setValue (aid.opacity * 100.0, juce::dontSendNotification);
    hold.slider.setValue (aid.holdSeconds, juce::dontSendNotification);
    hold.slider.setEnabled (aid.mode != TouchAid::Off);
    thickness.slider.setValue (aid.thickness, juce::dontSendNotification);
    pointerX.slider.setValue (aid.pointerX, juce::dontSendNotification);
    pointerY.slider.setValue (aid.pointerY, juce::dontSendNotification);
    lensSize.slider.setValue (aid.lensSize, juce::dontSendNotification);
    zoom.slider.setValue (aid.zoom, juce::dontSendNotification);
    lensX.slider.setValue (aid.lensX, juce::dontSendNotification);
    lensY.slider.setValue (aid.lensY, juce::dontSendNotification);
    colourButton.setColour (juce::TextButton::buttonColourId, aid.colour);
    colourButton.setButtonText ({});
    // Solo se puede tocar lo del modo elegido
    for (auto* c : std::initializer_list<juce::Component*> { &pointerShape, &colourButton, &opacity.slider, &thickness.slider,
                                                             &pointerX.slider, &pointerY.slider })
        c->setEnabled (aid.mode == TouchAid::Pointer);
    for (auto* c : std::initializer_list<juce::Component*> { &lensShape, &lensSize.slider, &zoom.slider, &lensX.slider, &lensY.slider })
        c->setEnabled (aid.mode == TouchAid::Magnifier);
    repaint();
}

void TouchAidEditor::apply()
{
    refresh();
    if (changed) changed (aid);
}

void TouchAidEditor::paint (juce::Graphics& g)
{
    style::fillSurface (g, style::windowFace(), getLocalBounds());
    if (! previewArea.isEmpty())
        paintPreview (g, previewArea.toFloat());
}

void TouchAidEditor::paintPreview (juce::Graphics& g, juce::Rectangle<float> r) const
{
    // Un trozo de pentagrama con unas notas, el dedo, y el puntero o la lupa tal como se verán
    auto drawStaff = [] (juce::Graphics& gg, juce::Rectangle<float> box, juce::Point<float> origin, float scale)
    {
        gg.setColour (juce::Colours::white);
        gg.fillRect (box);
        const float gap = 9.0f * scale, top = origin.y;
        gg.setColour (juce::Colour (0xff606060));
        for (int i = 0; i < 5; ++i)
            gg.drawLine (box.getX(), top + (float) i * gap, box.getRight(), top + (float) i * gap, juce::jmax (1.0f, scale * 0.9f));
        gg.setColour (juce::Colours::black);
        const int steps[] = { 8, 6, 5, 3, 4, 2, 1, 3, 5, 7 };
        for (int i = 0; i < 10; ++i)
        {
            const float x = origin.x + (float) (i * 34) * scale, y = top + (float) steps[i] * gap * 0.5f;
            gg.fillEllipse (x - 5.5f * scale, y - 4.0f * scale, 11.0f * scale, 8.0f * scale);
            gg.drawLine (x + 5.0f * scale, y, x + 5.0f * scale, y - 30.0f * scale, scale);
        }
    };
    const auto frame = r;
    g.saveState();
    g.reduceClipRegion (r.toNearestInt());
    const juce::Point<float> staffOrigin (r.getX() + 30.0f, r.getY() + r.getHeight() * 0.62f);
    drawStaff (g, r, staffOrigin, 1.0f);
    const juce::Point<float> finger (r.getCentreX(), staffOrigin.y + 18.0f);

    if (aid.mode == TouchAid::Off)
    {
        g.setColour (juce::Colour (0x40000000));
        g.fillEllipse (juce::Rectangle<float> (44.0f, 44.0f).withCentre (finger));
        g.setColour (juce::Colour (0xff505050));
        g.setFont (juce::FontOptions (13.0f));
        g.drawText (juce::String::fromUTF8 ("Sin ayuda: el dedo tapa lo que toca"), r.removeFromTop (22), juce::Justification::centred);
    }
    else if (aid.mode == TouchAid::Magnifier)
    {
        const float size = aid.lensSize, z = aid.zoom;
        const auto centre = finger + juce::Point<float> (aid.lensX, aid.lensY);
        const auto lens = juce::Rectangle<float> (size, size).withCentre (centre);
        juce::Path shape;
        if (aid.lensShape == TouchAid::Round) shape.addEllipse (lens);
        else shape.addRoundedRectangle (lens, aid.lensShape == TouchAid::Rounded ? size * 0.15f : 2.0f);
        g.setColour (juce::Colour (0x40000000));
        g.fillEllipse (juce::Rectangle<float> (44.0f, 44.0f).withCentre (finger));
        g.saveState();
        g.reduceClipRegion (shape);
        // La misma partitura, aumentada alrededor del dedo
        drawStaff (g, lens, centre + (staffOrigin - finger) * z, z);
        g.setColour (juce::Colour (0x90d0402a));
        g.drawLine ({ centre.translated (-10.0f, 0.0f), centre.translated (10.0f, 0.0f) }, 1.0f);
        g.drawLine ({ centre.translated (0.0f, -10.0f), centre.translated (0.0f, 10.0f) }, 1.0f);
        g.restoreState();
        g.setColour (juce::Colour (0xff404040));
        g.strokePath (shape, juce::PathStrokeType (2.0f));
    }
    else
    {
        const auto p = finger + juce::Point<float> (aid.pointerX, aid.pointerY);
        const auto colour = aid.colour.withMultipliedAlpha (aid.opacity);
        g.setColour (colour.withMultipliedAlpha (0.15f));
        g.fillEllipse (juce::Rectangle<float> (44.0f, 44.0f).withCentre (finger));
        g.setColour (colour);
        const float w = aid.thickness;
        const bool circle = aid.pointerShape == TouchAid::CircleCross || aid.pointerShape == TouchAid::CircleDot;
        const bool cross = aid.pointerShape == TouchAid::Cross || aid.pointerShape == TouchAid::CircleCross;
        if (circle) g.drawEllipse (juce::Rectangle<float> (22.0f, 22.0f).withCentre (p), w);
        if (cross)
            for (auto d : { juce::Point<float> (1, 0), juce::Point<float> (-1, 0), juce::Point<float> (0, 1), juce::Point<float> (0, -1) })
                g.drawLine ({ p + d * 5.0f, p + d * 16.0f }, w);
        const float dot = cross ? 2.5f : juce::jmax (4.0f, w * 2.5f);
        g.fillEllipse (juce::Rectangle<float> (dot, dot).withCentre (p));
    }
    g.restoreState();
    g.setColour (juce::Colour (0xff808080));
    g.drawRect (frame, 1.0f);
}

void TouchAidEditor::resized()
{
    auto r = getLocalBounds().reduced (14);
    auto line = r.removeFromTop (28);
    modeLabel.setBounds (line.removeFromLeft (180));
    mode.setBounds (line.reduced (0, 2));
    r.removeFromTop (6);
    {
        auto ln = r.removeFromTop (30);
        hold.label.setBounds (ln.removeFromLeft (190));
        hold.slider.setBounds (ln.reduced (0, 4));
    }
    r.removeFromTop (6);

    auto row = [&r] (juce::Label& l, juce::Component& c)
    {
        auto ln = r.removeFromTop (30);
        l.setBounds (ln.removeFromLeft (190));
        c.setBounds (ln.reduced (0, 4));
    };
    pointerTitle.setBounds (r.removeFromTop (24));
    row (shapeLabel, pointerShape);
    {
        auto ln = r.removeFromTop (30);
        colourLabel.setBounds (ln.removeFromLeft (190));
        colourButton.setBounds (ln.removeFromLeft (60).reduced (0, 4));
    }
    row (opacity.label, opacity.slider);
    row (thickness.label, thickness.slider);
    row (pointerX.label, pointerX.slider);
    row (pointerY.label, pointerY.slider);
    r.removeFromTop (10);
    lensTitle.setBounds (r.removeFromTop (24));
    row (lensShapeLabel, lensShape);
    row (lensSize.label, lensSize.slider);
    row (zoom.label, zoom.slider);
    row (lensX.label, lensX.slider);
    row (lensY.label, lensY.slider);
    r.removeFromTop (8);
    hint.setBounds (r.removeFromTop (52));
    r.removeFromTop (6);
    previewArea = r;
}
} // namespace ss
