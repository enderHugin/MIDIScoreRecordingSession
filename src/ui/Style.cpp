// Style.cpp
#include "Style.h"

namespace ss::style
{
namespace
{
bool reliefOn = false;

void flatBevel (juce::Graphics& g, juce::Rectangle<float> r, bool sunken, juce::Colour dark = juce::Colour (0xff808080))
{
    g.setColour (sunken ? dark : juce::Colours::white);
    g.fillRect (r.getX(), r.getY(), r.getWidth(), 1.0f);
    g.fillRect (r.getX(), r.getY(), 1.0f, r.getHeight());
    g.setColour (sunken ? juce::Colours::white : dark);
    g.fillRect (r.getX(), r.getBottom() - 1.0f, r.getWidth(), 1.0f);
    g.fillRect (r.getRight() - 1.0f, r.getY(), 1.0f, r.getHeight());
}

juce::ColourGradient vertical (juce::Rectangle<float> r, juce::Colour top, juce::Colour bottom)
{
    return juce::ColourGradient (top, r.getX(), r.getY(), bottom, r.getX(), r.getBottom(), false);
}
} // namespace

bool relief() { return reliefOn; }
void setRelief (bool on) { reliefOn = on; }

void bevel (juce::Graphics& g, juce::Rectangle<float> r, bool sunken)
{
    if (! reliefOn)
    {
        flatBevel (g, r, sunken);
        return;
    }
    const float c = juce::jmin (3.0f, r.getHeight() * 0.25f);
    if (sunken)
    {
        // Hueco: sombra interior arriba y luz abajo
        g.setGradientFill (vertical (r, juce::Colours::black.withAlpha (0.16f), juce::Colours::transparentBlack));
        g.fillRoundedRectangle (r.withHeight (juce::jmin (6.0f, r.getHeight())), c);
        g.setColour (juce::Colour (0xff8c8880));
        g.drawRoundedRectangle (r.reduced (0.5f), c, 1.0f);
        g.setColour (juce::Colours::white.withAlpha (0.8f));
        g.drawHorizontalLine ((int) r.getBottom(), r.getX() + c, r.getRight() - c);
    }
    else
    {
        g.setColour (juce::Colours::white.withAlpha (0.9f));
        g.drawRoundedRectangle (r.reduced (1.0f), c, 1.0f);
        g.setColour (juce::Colour (0xff7a766e));
        g.drawRoundedRectangle (r.reduced (0.5f), c, 1.0f);
    }
}

void panel (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour base)
{
    if (! reliefOn)
    {
        g.setColour (base);
        g.fillRect (r);
        return;
    }
    g.setGradientFill (vertical (r, base.brighter (0.22f), base.darker (0.08f)));
    g.fillRect (r);
}

void led (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour colour, bool lit)
{
    if (! reliefOn)
    {
        g.setColour (lit ? colour : juce::Colour (0xff707070));
        g.fillRect (r);
        return;
    }
    const float c = juce::jmin (2.0f, r.getHeight() * 0.3f);
    if (lit)
    {
        // Halo
        g.setColour (colour.withAlpha (0.28f));
        g.fillRoundedRectangle (r.expanded (1.5f), c + 1.5f);
        // Cuerpo con degradado
        g.setGradientFill (juce::ColourGradient (colour.brighter (0.6f), r.getCentreX(), r.getY(),
                                                 colour.darker (0.35f), r.getCentreX(), r.getBottom(), false));
        g.fillRoundedRectangle (r, c);
    }
    else
    {
        g.setGradientFill (vertical (r, colour.withSaturation (0.25f).withBrightness (0.30f),
                                     colour.withSaturation (0.30f).withBrightness (0.18f)));
        g.fillRoundedRectangle (r, c);
    }
    // Reflejo
    g.setColour (juce::Colours::white.withAlpha (lit ? 0.55f : 0.18f));
    g.fillRoundedRectangle (r.reduced (1.0f).withHeight (juce::jmax (1.0f, r.getHeight() * 0.35f)), c);
    g.setColour (juce::Colours::black.withAlpha (0.45f));
    g.drawRoundedRectangle (r, c, 0.8f);
}

void colourButton (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour colour, bool on, bool down)
{
    if (! reliefOn)
    {
        g.setColour (on ? colour : colour.withMultipliedBrightness (0.45f).withMultipliedSaturation (0.5f));
        g.fillRect (r);
        flatBevel (g, r, ! (on || down));
        return;
    }
    led (g, r, colour, on || down);
}

void toolButton (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour fill, bool over, bool pressed, bool alwaysFramed)
{
    if (! reliefOn)
    {
        g.setColour (fill);
        g.fillRect (r);
        if (alwaysFramed || over || pressed)
            flatBevel (g, r, pressed, alwaysFramed ? juce::Colour (0xff404040) : juce::Colour (0xff808080));
        return;
    }
    const auto box = r.reduced (1.0f);
    const float c = 4.0f;
    if (pressed)
    {
        g.setGradientFill (vertical (box, fill.darker (0.18f), fill.brighter (0.12f)));
        g.fillRoundedRectangle (box, c);
        g.setColour (juce::Colours::black.withAlpha (0.18f));
        g.fillRoundedRectangle (box.withHeight (4.0f), c);
        g.setColour (juce::Colour (0xff6e6a62));
        g.drawRoundedRectangle (box, c, 1.0f);
    }
    else if (alwaysFramed || over)
    {
        g.setColour (juce::Colours::black.withAlpha (0.10f));
        g.fillRoundedRectangle (box.translated (0.0f, 1.0f), c);
        g.setGradientFill (vertical (box, fill.brighter (over ? 0.38f : 0.3f), fill.darker (0.1f)));
        g.fillRoundedRectangle (box, c);
        g.setColour (juce::Colours::white.withAlpha (0.7f));
        g.drawRoundedRectangle (box.reduced (1.0f), c - 1.0f, 1.0f);
        g.setColour (juce::Colour (0xff8a867e));
        g.drawRoundedRectangle (box, c, 1.0f);
    }
    else
    {
        g.setColour (fill);
        g.fillRect (r);
    }
}

void knob (juce::Graphics& g, juce::Rectangle<float> k, float angle)
{
    const auto c = k.getCentre();
    const float radius = k.getWidth() * 0.5f - 2.0f;
    if (! reliefOn)
    {
        g.setColour (juce::Colour (0xffe8e8e8));
        g.fillEllipse (k);
        g.setColour (juce::Colour (0xff404040));
        g.drawEllipse (k, 1.0f);
        g.drawLine (c.x, c.y, c.x + radius * std::sin (angle), c.y - radius * std::cos (angle), 1.6f);
        return;
    }
    // Sombra, cuerpo metálico con luz arriba a la izquierda, aro y marca
    g.setColour (juce::Colours::black.withAlpha (0.22f));
    g.fillEllipse (k.translated (0.8f, 1.2f));
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xfffbfbfb), k.getX() + k.getWidth() * 0.3f, k.getY() + k.getHeight() * 0.25f,
                                             juce::Colour (0xff9c9a96), k.getRight(), k.getBottom(), true));
    g.fillEllipse (k);
    g.setColour (juce::Colour (0xff55524c));
    g.drawEllipse (k, 0.9f);
    g.setColour (juce::Colours::white.withAlpha (0.8f));
    g.drawEllipse (k.reduced (1.5f), 0.6f);
    g.setColour (juce::Colour (0xff1c3f8c));
    const juce::Point<float> tip (c.x + radius * std::sin (angle), c.y - radius * std::cos (angle));
    g.drawLine (c.x + radius * 0.35f * std::sin (angle), c.y - radius * 0.35f * std::cos (angle), tip.x, tip.y, 2.0f);
}

void lcd (juce::Graphics& g, juce::Rectangle<float> r)
{
    if (! reliefOn)
    {
        g.setColour (juce::Colours::black);
        g.fillRect (r);
        return;
    }
    g.setColour (juce::Colours::black);
    g.fillRoundedRectangle (r, 4.0f);
    auto glass = r.reduced (2.0f);
    g.setGradientFill (vertical (glass, juce::Colour (0xff0d1f12), juce::Colour (0xff020804)));
    g.fillRoundedRectangle (glass, 3.0f);
    // Reflejo del cristal
    g.setGradientFill (vertical (glass, juce::Colours::white.withAlpha (0.13f), juce::Colours::transparentWhite));
    g.fillRoundedRectangle (glass.withHeight (glass.getHeight() * 0.45f), 3.0f);
    g.setColour (juce::Colour (0xff6e6a62));
    g.drawRoundedRectangle (r, 4.0f, 1.0f);
}

void dropShadow (juce::Graphics& g, juce::Rectangle<float> r, float radius)
{
    if (! reliefOn)
        return;
    for (int i = 1; i <= 3; ++i)
    {
        g.setColour (juce::Colours::black.withAlpha (0.07f));
        g.fillRoundedRectangle (r.translated (0.0f, (float) i).expanded ((float) i * 0.5f), radius);
    }
}
} // namespace ss::style
