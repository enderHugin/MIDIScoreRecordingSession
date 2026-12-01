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

/** Sombra difuminada de verdad (sin bordes dibujados). */
void softShadow (juce::Graphics& g, const juce::Path& shape, float alpha, int blur, juce::Point<int> offset)
{
    juce::DropShadow (juce::Colours::black.withAlpha (alpha), blur, offset).drawForPath (g, shape);
}

/** Pieza "de goma": sin líneas de borde; sombra blanda debajo, cuerpo con volumen y brillo arriba.
    Devuelve el rectángulo del cuerpo (para centrar el icono encima). */
juce::Rectangle<float> rubber (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour fill, float radius, bool pressed, bool hover)
{
    auto body = r.reduced (2.0f).withTrimmedBottom (1.0f);
    if (pressed)
        body = body.translated (0.0f, 1.0f);
    juce::Path shape;
    shape.addRoundedRectangle (body, radius);

    if (! pressed)
    {
        softShadow (g, shape, 0.30f, 4, { 0, 2 });   // sombra que lo separa del fondo
        softShadow (g, shape, 0.18f, 1, { 0, 1 });   // contacto
    }
    else
        softShadow (g, shape, 0.18f, 2, { 0, 0 });

    // Volumen: más claro arriba, más oscuro abajo
    const auto base = hover && ! pressed ? fill.brighter (0.08f) : fill;
    g.setGradientFill (pressed ? vertical (body, base.darker (0.20f), base.darker (0.02f))
                               : vertical (body, base.brighter (0.18f), base.darker (0.16f)));
    g.fillPath (shape);

    if (pressed)
    {
        // Hundido: sombra interior arriba
        juce::Graphics::ScopedSaveState save (g);
        g.reduceClipRegion (shape);
        g.setGradientFill (vertical (body.withHeight (body.getHeight() * 0.45f), juce::Colours::black.withAlpha (0.22f),
                                     juce::Colours::transparentBlack));
        g.fillRect (body);
    }
    else
    {
        // Brillo de goma: franja suave en la mitad de arriba
        juce::Path sheen;
        auto top = body.reduced (body.getWidth() * 0.08f, 1.0f).withHeight (body.getHeight() * 0.48f);
        sheen.addRoundedRectangle (top, juce::jmax (1.0f, radius - 1.5f));
        g.setGradientFill (vertical (top, juce::Colours::white.withAlpha (hover ? 0.62f : 0.50f), juce::Colours::white.withAlpha (0.0f)));
        g.fillPath (sheen);
        // Rebote de luz abajo
        juce::Graphics::ScopedSaveState save (g);
        g.reduceClipRegion (shape);
        auto bottom = body.withTrimmedTop (body.getHeight() * 0.75f);
        g.setGradientFill (vertical (bottom, juce::Colours::transparentBlack, juce::Colours::black.withAlpha (0.10f)));
        g.fillRect (bottom);
    }
    return body;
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
    const float c = juce::jmin (4.0f, r.getHeight() * 0.3f);
    juce::Path shape;
    shape.addRoundedRectangle (r, c);
    juce::Graphics::ScopedSaveState save (g);
    if (sunken)
    {
        // Hueco: sombra interior difuminada arriba y luz abajo, sin líneas
        g.reduceClipRegion (shape);
        g.setGradientFill (vertical (r.withHeight (juce::jmin (7.0f, r.getHeight())), juce::Colours::black.withAlpha (0.24f),
                                     juce::Colours::transparentBlack));
        g.fillRect (r);
        g.setGradientFill (juce::ColourGradient (juce::Colours::black.withAlpha (0.12f), r.getX(), r.getCentreY(),
                                                 juce::Colours::transparentBlack, r.getX() + 4.0f, r.getCentreY(), false));
        g.fillRect (r);
        g.setGradientFill (vertical (r.withTrimmedTop (r.getHeight() - 3.0f), juce::Colours::transparentWhite,
                                     juce::Colours::white.withAlpha (0.6f)));
        g.fillRect (r);
    }
    else
    {
        // Saliente: brillo arriba y sombra abajo, difuminados
        g.reduceClipRegion (shape);
        g.setGradientFill (vertical (r.withHeight (5.0f), juce::Colours::white.withAlpha (0.75f), juce::Colours::transparentWhite));
        g.fillRect (r);
        g.setGradientFill (vertical (r.withTrimmedTop (r.getHeight() - 5.0f), juce::Colours::transparentBlack,
                                     juce::Colours::black.withAlpha (0.22f)));
        g.fillRect (r);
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
    {
        juce::Path rim;
        rim.addRoundedRectangle (r, c);
        softShadow (g, rim, 0.45f, 2, { 0, 1 });
    }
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
    // Botón de goma de color: encendido brillante, apagado apagado
    const auto fill = (on || down) ? colour : colour.withMultipliedSaturation (0.35f).withMultipliedBrightness (0.55f);
    if (on)
    {
        g.setColour (colour.withAlpha (0.30f));
        g.fillRoundedRectangle (r.expanded (1.0f), 4.0f);
    }
    rubber (g, r.expanded (1.0f), fill, 3.0f, down, false);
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
    if (alwaysFramed || over || pressed)
        rubber (g, r, fill, 5.0f, pressed, over);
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
    // Mando de goma: sombra blanda, cuerpo con volumen, brillo arriba a la izquierda, marca azul
    juce::Path disc;
    disc.addEllipse (k);
    softShadow (g, disc, 0.35f, 3, { 1, 2 });
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xfff4f3f0), k.getX() + k.getWidth() * 0.3f, k.getY() + k.getHeight() * 0.2f,
                                             juce::Colour (0xff97938b), k.getRight() - k.getWidth() * 0.1f, k.getBottom(), true));
    g.fillPath (disc);
    auto shine = k.reduced (k.getWidth() * 0.2f).translated (-k.getWidth() * 0.08f, -k.getHeight() * 0.14f);
    g.setGradientFill (juce::ColourGradient (juce::Colours::white.withAlpha (0.75f), shine.getCentreX(), shine.getCentreY(),
                                             juce::Colours::white.withAlpha (0.0f), shine.getRight(), shine.getBottom(), true));
    g.fillEllipse (shine);
    const juce::Point<float> tip (c.x + radius * 0.85f * std::sin (angle), c.y - radius * 0.85f * std::cos (angle));
    const juce::Point<float> from (c.x + radius * 0.3f * std::sin (angle), c.y - radius * 0.3f * std::cos (angle));
    g.setColour (juce::Colour (0xff1c3f8c));
    g.drawLine ({ from, tip }, 2.2f);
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

juce::Rectangle<float> rubberBody (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour fill, float radius, bool pressed, bool hover)
{
    return rubber (g, r, fill, radius, pressed, hover);
}

juce::Rectangle<float> toolIconArea (juce::Rectangle<float> r, bool pressed)
{
    // El mismo cuerpo que dibuja rubber(): el icono queda centrado en el botón y baja con él al pulsar
    auto body = r.reduced (2.0f).withTrimmedBottom (1.0f);
    return pressed ? body.translated (0.0f, 1.0f) : body;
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
