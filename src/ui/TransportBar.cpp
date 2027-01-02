// TransportBar.cpp
#include "TransportBar.h"
#include "Style.h"
#include <map>

namespace ss
{
namespace
{
enum Icon { iconNew, iconOpen, iconSave, iconPrint, iconStop, iconPause, iconRewind, iconPlay, iconForward, iconRecord, iconStep,
            iconFullScreen, iconShrink, iconExpand, iconLoop };

/** Bucle: una flecha que da la vuelta (en sentido de las agujas del reloj). */
juce::Path loopIconPath (juce::Point<float> c)
{
    juce::Path p;
    const float r = 6.5f;
    p.addCentredArc (c.x, c.y, r, r, 0.0f, 0.45f, juce::MathConstants<float>::twoPi - 0.35f, true);
    // punta de flecha al final del arco
    const float a = juce::MathConstants<float>::twoPi - 0.35f;
    const juce::Point<float> tip (c.x + r * std::sin (a), c.y - r * std::cos (a));
    p.startNewSubPath (tip.x - 4.0f, tip.y - 2.5f);
    p.lineTo (tip.x + 0.5f, tip.y);
    p.lineTo (tip.x - 2.0f, tip.y + 4.0f);
    return p;
}

/** Pantalla completa (cuatro esquinas) y encoger / desplegar la barra (flecha arriba / abajo). */
juce::Path windowIconPath (int icon, juce::Point<float> c)
{
    juce::Path p;
    if (icon == iconFullScreen)
    {
        const float a = 7.0f, b = 3.0f;
        for (int sx : { -1, 1 })
            for (int sy : { -1, 1 })
            {
                p.startNewSubPath (c.x + sx * a, c.y + sy * (a - b));
                p.lineTo (c.x + sx * a, c.y + sy * a);
                p.lineTo (c.x + sx * (a - b), c.y + sy * a);
            }
    }
    else
    {
        const float d = icon == iconShrink ? -1.0f : 1.0f;
        for (float off : { -3.5f, 2.5f })
        {
            p.startNewSubPath (c.x - 6, c.y + off - d * 2.5f);
            p.lineTo (c.x, c.y + off + d * 2.5f);
            p.lineTo (c.x + 6, c.y + off - d * 2.5f);
        }
    }
    return p;
}


void drawClassicIcon (juce::Graphics& g, int icon, juce::Rectangle<float> r)
{
    const auto c = r.getCentre();
    juce::Path p;
    switch (icon)
    {
        case iconNew:
        case iconOpen:
        case iconSave:
        case iconPrint:
        {
            // Hoja de papel (con carpeta, disquete o impresora)
            g.setColour (juce::Colour (0xffffffcc));
            g.fillRect (c.x - 6, c.y - 8, 12.0f, 15.0f);
            g.setColour (juce::Colours::black);
            g.drawRect (c.x - 6, c.y - 8, 12.0f, 15.0f, 1.0f);
            if (icon == iconOpen)
            {
                g.setColour (juce::Colour (0xffe8c050));
                g.fillRect (c.x - 9, c.y - 1, 12.0f, 9.0f);
                g.setColour (juce::Colours::black);
                g.drawRect (c.x - 9, c.y - 1, 12.0f, 9.0f, 1.0f);
            }
            if (icon == iconSave)
            {
                g.setColour (juce::Colour (0xff3050a0));
                g.fillRect (c.x - 1, c.y, 10.0f, 9.0f);
                g.setColour (juce::Colours::white);
                g.fillRect (c.x + 1, c.y + 1, 6.0f, 3.0f);
            }
            if (icon == iconPrint)
            {
                g.setColour (juce::Colour (0xff909090));
                g.fillRect (c.x - 9, c.y + 1, 18.0f, 7.0f);
                g.setColour (juce::Colours::black);
                g.drawRect (c.x - 9, c.y + 1, 18.0f, 7.0f, 1.0f);
            }
            return;
        }
        case iconStop:    p.addRectangle (c.x - 5, c.y - 5, 10, 10); g.setColour (juce::Colours::black); break;
        case iconPause:   p.addRectangle (c.x - 5, c.y - 6, 3, 12); p.addRectangle (c.x + 2, c.y - 6, 3, 12); g.setColour (juce::Colours::black); break;
        case iconRewind:  p.addTriangle (c.x, c.y - 6, c.x, c.y + 6, c.x - 7, c.y); p.addTriangle (c.x + 7, c.y - 6, c.x + 7, c.y + 6, c.x, c.y); g.setColour (juce::Colour (0xff2040c0)); break;
        case iconPlay:    p.addTriangle (c.x - 5, c.y - 7, c.x - 5, c.y + 7, c.x + 7, c.y); g.setColour (juce::Colour (0xff109020)); break;
        case iconForward: p.addTriangle (c.x - 7, c.y - 6, c.x - 7, c.y + 6, c.x, c.y); p.addTriangle (c.x, c.y - 6, c.x, c.y + 6, c.x + 7, c.y); g.setColour (juce::Colour (0xff2040c0)); break;
        case iconRecord:  p.addEllipse (c.x - 5, c.y - 5, 10, 10); g.setColour (juce::Colour (0xffd01010)); break;
        case iconStep:
            p.addRectangle (c.x - 7, c.y + 2, 5, 5); p.addRectangle (c.x - 2, c.y - 2, 5, 9); p.addRectangle (c.x + 3, c.y - 6, 5, 13);
            g.setColour (juce::Colour (0xffd01010));
            break;
        case iconLoop:
            g.setColour (juce::Colour (0xff109020));
            g.strokePath (loopIconPath (c), juce::PathStrokeType (2.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            {
                juce::Path t; // el triángulo de reproducir, pequeño, dentro
                t.addTriangle (c.x - 2, c.y - 3, c.x - 2, c.y + 3, c.x + 3, c.y);
                g.fillPath (t);
            }
            return;
        case iconFullScreen:
        case iconShrink:
        case iconExpand:
            g.setColour (juce::Colours::black);
            g.strokePath (windowIconPath (icon, c), juce::PathStrokeType (1.8f, juce::PathStrokeType::mitered, juce::PathStrokeType::square));
            return;
        default: break;
    }
    g.fillPath (p);
}

/** Iconos de línea: trazos finos de un solo color (el del tema); grabar sigue en rojo. */
void drawLineIcon (juce::Graphics& g, int icon, juce::Rectangle<float> r, juce::Colour colour, float stroke)
{
    const auto c = r.getCentre();
    juce::Path p;
    switch (icon)
    {
        case iconNew:
            p.startNewSubPath (c.x - 6, c.y - 8); p.lineTo (c.x + 2, c.y - 8); p.lineTo (c.x + 6, c.y - 4);
            p.lineTo (c.x + 6, c.y + 8); p.lineTo (c.x - 6, c.y + 8); p.closeSubPath();
            p.startNewSubPath (c.x + 2, c.y - 8); p.lineTo (c.x + 2, c.y - 4); p.lineTo (c.x + 6, c.y - 4);
            break;
        case iconOpen:
            p.startNewSubPath (c.x - 8, c.y + 7); p.lineTo (c.x - 8, c.y - 6); p.lineTo (c.x - 3, c.y - 6); p.lineTo (c.x - 1, c.y - 4);
            p.lineTo (c.x + 7, c.y - 4); p.lineTo (c.x + 7, c.y - 1);
            p.startNewSubPath (c.x - 8, c.y + 7); p.lineTo (c.x - 5, c.y - 1); p.lineTo (c.x + 9, c.y - 1); p.lineTo (c.x + 6, c.y + 7); p.closeSubPath();
            break;
        case iconSave:
            p.addRoundedRectangle (c.x - 7, c.y - 7, 14, 14, 2);
            p.addRectangle (c.x - 4, c.y - 7, 8, 5);
            p.addRectangle (c.x - 4, c.y + 2, 8, 5);
            break;
        case iconPrint:
            p.addRectangle (c.x - 5, c.y - 8, 10, 6);
            p.addRoundedRectangle (c.x - 8, c.y - 2, 16, 8, 2);
            p.addRectangle (c.x - 5, c.y + 3, 10, 6);
            break;
        case iconStop:    p.addRoundedRectangle (c.x - 6, c.y - 6, 12, 12, 2); break;
        case iconPause:   p.addRoundedRectangle (c.x - 6, c.y - 7, 4, 14, 1.5f); p.addRoundedRectangle (c.x + 2, c.y - 7, 4, 14, 1.5f); break;
        case iconRewind:  p.startNewSubPath (c.x, c.y - 6); p.lineTo (c.x - 6, c.y); p.lineTo (c.x, c.y + 6);
                          p.startNewSubPath (c.x + 7, c.y - 6); p.lineTo (c.x + 1, c.y); p.lineTo (c.x + 7, c.y + 6); break;
        case iconForward: p.startNewSubPath (c.x, c.y - 6); p.lineTo (c.x + 6, c.y); p.lineTo (c.x, c.y + 6);
                          p.startNewSubPath (c.x - 7, c.y - 6); p.lineTo (c.x - 1, c.y); p.lineTo (c.x - 7, c.y + 6); break;
        case iconPlay:    p.addTriangle (c.x - 5, c.y - 7, c.x - 5, c.y + 7, c.x + 7, c.y); break;
        case iconRecord:
            g.setColour (juce::Colour (0xffd01010));
            g.drawEllipse (c.x - 7, c.y - 7, 14, 14, stroke);
            g.fillEllipse (c.x - 3.5f, c.y - 3.5f, 7, 7);
            return;
        case iconStep:
            p.startNewSubPath (c.x - 8, c.y + 7); p.lineTo (c.x - 8, c.y + 2); p.lineTo (c.x - 3, c.y + 2); p.lineTo (c.x - 3, c.y - 2);
            p.lineTo (c.x + 2, c.y - 2); p.lineTo (c.x + 2, c.y - 6); p.lineTo (c.x + 8, c.y - 6); p.lineTo (c.x + 8, c.y + 7); p.closeSubPath();
            break;
        case iconFullScreen:
        case iconShrink:
        case iconExpand:
            p = windowIconPath (icon, c);
            break;
        case iconLoop:
            p = loopIconPath (c);
            p.addTriangle (c.x - 2, c.y - 3, c.x - 2, c.y + 3, c.x + 3, c.y);
            break;
        default: break;
    }
    g.setColour (colour);
    g.strokePath (p, juce::PathStrokeType (stroke, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
}

/** Botones redondos: un disco de color con el icono en blanco. */
void drawRoundIcon (juce::Graphics& g, int icon, juce::Rectangle<float> r, juce::Colour colour)
{
    const float d = juce::jmin (r.getWidth(), r.getHeight()) - 2.0f;
    const auto disc = juce::Rectangle<float> (d, d).withCentre (r.getCentre());
    const auto fill = icon == iconRecord ? juce::Colour (0xffd01010)
                    : icon == iconPlay || icon == iconLoop ? juce::Colour (0xff1b8a3a) : colour;
    juce::Path circle;
    circle.addEllipse (disc);
    juce::DropShadow (juce::Colours::black.withAlpha (0.3f), 3, { 0, 1 }).drawForPath (g, circle);
    g.setGradientFill (juce::ColourGradient (fill.brighter (0.25f), disc.getCentreX(), disc.getY(), fill.darker (0.2f), disc.getCentreX(), disc.getBottom(), false));
    g.fillPath (circle);
    // El icono, en blanco y algo más pequeño
    juce::Graphics::ScopedSaveState save (g);
    const auto inner = disc.reduced (d * 0.12f);
    g.addTransform (juce::AffineTransform::scale (0.78f, 0.78f, inner.getCentreX(), inner.getCentreY()));
    if (icon == iconRecord)
    {
        g.setColour (juce::Colours::white);
        g.fillEllipse (juce::Rectangle<float> (8, 8).withCentre (inner.getCentre()));
        return;
    }
    drawLineIcon (g, icon, inner, juce::Colours::white, 2.0f);
    if (icon == iconPlay || icon == iconStop || icon == iconPause)
    {
        // Los de transporte, rellenos
        g.setColour (juce::Colours::white);
        const auto c = inner.getCentre();
        juce::Path p;
        if (icon == iconPlay) p.addTriangle (c.x - 5, c.y - 7, c.x - 5, c.y + 7, c.x + 7, c.y);
        if (icon == iconStop) p.addRoundedRectangle (c.x - 6, c.y - 6, 12, 12, 2);
        if (icon == iconPause) { p.addRoundedRectangle (c.x - 6, c.y - 7, 4, 14, 1.5f); p.addRoundedRectangle (c.x + 2, c.y - 7, 4, 14, 1.5f); }
        g.fillPath (p);
    }
}

/** Las piezas de un icono "lleno": cada una con su color (planos y píxel); en los rellenos de un
    solo color, las piezas "cut" se recortan (huecos) para que se distinga la forma. */
struct IconPart
{
    juce::Path path;
    juce::Colour colour;
    float stroke = 0.0f; // 0 = relleno
    bool cut = false;
};

std::vector<IconPart> iconParts (int icon, juce::Point<float> c)
{
    std::vector<IconPart> parts;
    auto fill = [&parts] (juce::Path p, juce::Colour col, bool cut = false) { parts.push_back ({ std::move (p), col, 0.0f, cut }); };
    auto line = [&parts] (juce::Path p, juce::Colour col, float w, bool cut = false) { parts.push_back ({ std::move (p), col, w, cut }); };
    const juce::Colour paper (0xfffbfbf8), edge (0xff3a404a), blue (0xff2f6fd0), green (0xff1f9d4a);
    // Parar, pausa y los de la ventana, en gris oscuro; sobre un fondo oscuro, en claro
    const juce::Colour dark = style::currentTint().darkBackground() ? juce::Colour (0xffe4e7ec) : juce::Colour (0xff353a42);
    juce::Path p;
    switch (icon)
    {
        case iconNew:
            p.startNewSubPath (c.x - 6, c.y - 8); p.lineTo (c.x + 2, c.y - 8); p.lineTo (c.x + 6, c.y - 4);
            p.lineTo (c.x + 6, c.y + 8); p.lineTo (c.x - 6, c.y + 8); p.closeSubPath();
            fill (p, paper);
            line (p, edge, 1.3f);
            { juce::Path f; f.addTriangle (c.x + 2, c.y - 8, c.x + 2, c.y - 4, c.x + 6, c.y - 4); fill (f, juce::Colour (0xffbfc6d0), true); }
            { juce::Path l; for (int i = 0; i < 3; ++i) l.addRectangle (c.x - 3.5f, c.y + (float) i * 3.0f - 1.0f, 7.0f, 1.2f); fill (l, juce::Colour (0xff9aa3b0), true); }
            break;
        case iconOpen:
            p.startNewSubPath (c.x - 8, c.y - 6); p.lineTo (c.x - 3, c.y - 6); p.lineTo (c.x - 1, c.y - 4); p.lineTo (c.x + 7, c.y - 4);
            p.lineTo (c.x + 7, c.y + 7); p.lineTo (c.x - 8, c.y + 7); p.closeSubPath();
            fill (p, juce::Colour (0xffd99a20));
            {
                juce::Path f;
                f.startNewSubPath (c.x - 8, c.y + 7); f.lineTo (c.x - 5, c.y - 1); f.lineTo (c.x + 9, c.y - 1); f.lineTo (c.x + 6, c.y + 7); f.closeSubPath();
                fill (f, juce::Colour (0xfff3c24f));
                juce::Path e; e.startNewSubPath (c.x - 8, c.y + 7); e.lineTo (c.x - 5, c.y - 1); e.lineTo (c.x + 9, c.y - 1);
                line (e, juce::Colour (0xffb07a10), 1.3f, true);
            }
            break;
        case iconSave:
            // Disquete: la esquina de arriba a la derecha cortada, la etiqueta arriba y la chapa abajo
            p.startNewSubPath (c.x - 7, c.y - 7); p.lineTo (c.x + 4, c.y - 7); p.lineTo (c.x + 7, c.y - 4);
            p.lineTo (c.x + 7, c.y + 7); p.lineTo (c.x - 7, c.y + 7); p.closeSubPath();
            fill (p, blue);
            { juce::Path a; a.addRoundedRectangle (c.x - 4.5f, c.y - 7, 8, 5.5f, 0.8f); fill (a, paper, true); }
            { juce::Path a; a.addRectangle (c.x - 2, c.y + 2.5f, 7, 4.5f); fill (a, juce::Colour (0xffc9d3e0), true);
              juce::Path h; h.addRectangle (c.x + 1.5f, c.y + 3.5f, 2, 2.5f); fill (h, blue); }
            break;
        case iconPrint:
            { juce::Path a; a.addRectangle (c.x - 5, c.y - 8, 10, 6); fill (a, paper); line (a, edge, 1.1f); }
            p.addRoundedRectangle (c.x - 8, c.y - 3, 16, 8, 2);
            fill (p, juce::Colour (0xff6b7380));
            { juce::Path a; a.addRectangle (c.x - 5, c.y + 2, 10, 6); fill (a, paper); line (a, edge, 1.1f, true); }
            break;
        case iconStop:    p.addRoundedRectangle (c.x - 6, c.y - 6, 12, 12, 2); fill (p, dark); break;
        case iconPause:   p.addRoundedRectangle (c.x - 6, c.y - 7, 4.5f, 14, 1.5f); p.addRoundedRectangle (c.x + 1.5f, c.y - 7, 4.5f, 14, 1.5f); fill (p, dark); break;
        case iconRewind:  p.addTriangle (c.x + 0.5f, c.y - 6, c.x + 0.5f, c.y + 6, c.x - 7, c.y); p.addTriangle (c.x + 8, c.y - 6, c.x + 8, c.y + 6, c.x + 0.5f, c.y); fill (p, blue); break;
        case iconForward: p.addTriangle (c.x - 0.5f, c.y - 6, c.x - 0.5f, c.y + 6, c.x + 7, c.y); p.addTriangle (c.x - 8, c.y - 6, c.x - 8, c.y + 6, c.x - 0.5f, c.y); fill (p, blue); break;
        case iconPlay:    p.addTriangle (c.x - 5, c.y - 7.5f, c.x - 5, c.y + 7.5f, c.x + 8, c.y); fill (p, green); break;
        case iconRecord:  p.addEllipse (c.x - 6.5f, c.y - 6.5f, 13, 13); fill (p, juce::Colour (0xffd8322e)); break;
        case iconStep:
            p.startNewSubPath (c.x - 8, c.y + 7); p.lineTo (c.x - 8, c.y + 2); p.lineTo (c.x - 3, c.y + 2); p.lineTo (c.x - 3, c.y - 2);
            p.lineTo (c.x + 2, c.y - 2); p.lineTo (c.x + 2, c.y - 6); p.lineTo (c.x + 8, c.y - 6); p.lineTo (c.x + 8, c.y + 7); p.closeSubPath();
            fill (p, juce::Colour (0xffe07b1a));
            break;
        case iconLoop:
            line (loopIconPath (c), green, 2.4f);
            p.addTriangle (c.x - 2, c.y - 3, c.x - 2, c.y + 3, c.x + 3, c.y);
            fill (p, green);
            break;
        case iconFullScreen:
        case iconShrink:
        case iconExpand:
            line (windowIconPath (icon, c), dark, 2.2f);
            break;
        default: break;
    }
    return parts;
}

void strokeOrFill (juce::Graphics& g, const IconPart& part)
{
    if (part.stroke > 0.0f)
        g.strokePath (part.path, juce::PathStrokeType (part.stroke, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    else
        g.fillPath (part.path);
}

/** Planos: cada pieza con su color (al estilo de los iconos actuales de Windows y macOS). */
void drawFlatIcon (juce::Graphics& g, int icon, juce::Rectangle<float> r)
{
    for (auto& part : iconParts (icon, r.getCentre()))
    {
        g.setColour (part.colour);
        strokeOrFill (g, part);
    }
}

/** Rellenos: siluetas de un solo color (el del tema); los detalles, recortados. Grabar sigue en rojo. */
void drawSolidIcon (juce::Graphics& g, int icon, juce::Rectangle<float> r, juce::Colour colour)
{
    const auto parts = iconParts (icon, r.getCentre());
    juce::Path holes;
    for (auto& part : parts)
        if (part.cut)
        {
            if (part.stroke > 0.0f)
                juce::PathStrokeType (part.stroke + 0.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded).createStrokedPath (holes, part.path);
            else
                holes.addPath (part.path);
        }
    juce::Graphics::ScopedSaveState save (g);
    if (! holes.isEmpty())
    {
        // La zona de dibujo menos los huecos
        juce::Path clip;
        clip.addRectangle (r.expanded (4.0f));
        clip.addPath (holes);
        clip.setUsingNonZeroWinding (false);
        g.reduceClipRegion (clip);
    }
    g.setColour (icon == iconRecord ? juce::Colour (0xffd01010) : colour);
    for (auto& part : parts)
        if (! part.cut)
            strokeOrFill (g, part);
}

/** Píxel: los planos, pasados a una rejilla de 18 x 18 píxeles, con el borde de cada pieza oscurecido
    (como los iconos de 16 colores de los 90). Se guardan hechos: dibujar una imagen es lo más barato. */
void drawPixelIcon (juce::Graphics& g, int icon, juce::Rectangle<float> r, bool small)
{
    static std::map<int, juce::Image> cache;
    // Encogida la barra, en una rejilla más pequeña (los píxeles no se pueden escalar sin emborronarse)
    const int n = small ? 14 : 18;
    auto& img = cache[(icon * 2 + (style::currentTint().darkBackground() ? 1 : 0)) * 2 + (small ? 1 : 0)];
    if (img.isNull())
    {
        juce::Image smooth (juce::Image::ARGB, n, n, true);
        {
            juce::Graphics sg (smooth);
            sg.addTransform (juce::AffineTransform::scale ((float) n / 18.0f));
            drawFlatIcon (sg, icon, juce::Rectangle<float> (18.0f, 18.0f));
        }
        img = juce::Image (juce::Image::ARGB, n, n, true);
        auto opaque = [&smooth, n] (int x, int y) { return x >= 0 && y >= 0 && x < n && y < n && smooth.getPixelAt (x, y).getAlpha() >= 110; };
        for (int y = 0; y < n; ++y)
            for (int x = 0; x < n; ++x)
                if (opaque (x, y))
                {
                    auto col = smooth.getPixelAt (x, y).withAlpha (1.0f);
                    const bool rim = ! opaque (x - 1, y) || ! opaque (x + 1, y) || ! opaque (x, y - 1) || ! opaque (x, y + 1);
                    if (rim) col = col.getBrightness() > 0.85f ? juce::Colour (0xff3a3f48) : col.darker (0.9f);
                    img.setPixelAt (x, y, col);
                }
    }
    // En píxeles enteros, sin suavizar
    const auto c = r.getCentre();
    g.setImageResamplingQuality (juce::Graphics::lowResamplingQuality);
    g.drawImageAt (img, juce::roundToInt (c.x - (float) n * 0.5f), juce::roundToInt (c.y - (float) n * 0.5f));
}

void drawIcon (juce::Graphics& g, int icon, juce::Rectangle<float> r, bool compact)
{
    const auto& set = style::icons();
    // Encogida, la barra tiene botones más pequeños: los iconos, también (si no, quedan apretados)
    juce::Graphics::ScopedSaveState save (g);
    if (compact && set.set != style::Icons::Pixel)
        g.addTransform (juce::AffineTransform::scale (0.8f, 0.8f, r.getCentreX(), r.getCentreY()));
    switch (set.set)
    {
        case style::Icons::Lines: drawLineIcon (g, icon, r, set.colour, 1.6f); break;
        case style::Icons::Bold:  drawLineIcon (g, icon, r, set.colour, 2.4f); break;
        case style::Icons::Round: drawRoundIcon (g, icon, r, set.colour); break;
        case style::Icons::Solid: drawSolidIcon (g, icon, r, set.colour); break;
        case style::Icons::Flat:  drawFlatIcon (g, icon, r); break;
        case style::Icons::Pixel: drawPixelIcon (g, icon, r, compact); break;
        default:                  drawClassicIcon (g, icon, r); break;
    }
}
} // namespace

class TransportBar::ToolButton : public juce::Button
{
public:
    ToolButton (int i, const juce::String& caption) : juce::Button (caption), icon (i)
    {
        setWantsKeyboardFocus (false);
    }

    bool latched = false;
    bool rightClick = false; // el último clic fue con el botón derecho

    void clicked (const juce::ModifierKeys& mods) override
    {
        rightClick = mods.isPopupMenu();
        juce::Button::clicked (mods);
    }

    void paintButton (juce::Graphics& g, bool over, bool down) override
    {
        const style::TintScope scope (*this);
        auto r = getLocalBounds().toFloat();
        const bool pressed = down || latched;
        // Como los botones de la paleta: con relieve, siempre con su forma (salvo con iconos de
        // botones redondos, que ya lo son)
        const bool framed = style::relief() && style::icons().set != style::Icons::Round;
        if (style::relief() && ! framed && ! (over || pressed))
            ; // el fondo degradado de la barra se ve a través
        else
        {
            if (framed)
                // Pegados, pero cada uno con sus dos lados: un punto a cada lado para su sombra (un tema sin
                // borde, como el predeterminado, solo la tiene a ella para separarlos), como las pistas del mezclador
                style::joinedButton (g, r.reduced (1.0f, 0.0f), latched ? juce::Colour (0xffe8e4dc) : style::face, over, pressed);
            else
                style::toolButton (g, r, latched ? juce::Colour (0xffe8e4dc) : style::face, over, pressed, false);
        }
        const float shift = pressed ? 1.0f : 0.0f;
        auto* bar = findParentComponentOfClass<TransportBar>();
        const bool labels = style::icons().labels && (bar == nullptr || ! bar->isCompact());
        auto iconArea = (labels ? r.removeFromTop (r.getHeight() - 13) : r).translated (style::relief() ? 0.0f : shift, shift);
        drawIcon (g, icon, iconArea, bar != nullptr && bar->isCompact());
        if (! labels)
            return;
        g.setColour (style::ink());
        g.setFont (juce::FontOptions (11.0f));
        g.drawText (getName(), r, juce::Justification::centred);
    }

    void setIcon (int i)  { icon = i; repaint(); }

private:
    int icon;
};

/** Contador estilo pantalla LCD: Compás : Tiempo : Tick. */
class TransportBar::Counter : public juce::Component
{
public:
    juce::String text { "1:1:0" };
    bool compact = false;

    /** Cada campo con un número fijo de dígitos (los que sobran, apagados), como un display real:
        los dígitos no cambian de sitio al pasar de 9 a 10 o de 0 a 120. */
    juce::String fixedWidth() const
    {
        static const int widths[] = { 3, 2, 3 };
        auto parts = juce::StringArray::fromTokens (text, ":", {});
        juce::String out;
        for (int i = 0; i < parts.size(); ++i)
        {
            auto field = parts[i].trim();
            const int w = i < 3 ? widths[i] : 1;
            while (field.length() < w)
                field = " " + field;
            out << (i > 0 ? ":" : "") << field;
        }
        return out;
    }

    void paint (juce::Graphics& g) override
    {
        // El borde de arriba del panel, en la misma raya que el de los botones (su borde se ve a 2 px de su
        // caja; el del panel, trazado sobre su caja, se veía 1 px más arriba)
        auto r = getLocalBounds().toFloat().withTrimmedTop (2.5f).withTrimmedLeft (0.5f).withTrimmedRight (0.5f);
        const auto shown = fixedWidth();
        // Números de display de LEDs (segmentos); con relieve, además, con resplandor
        if (compact)
        {
            style::lcd (g, r);
            style::sevenSegment (g, shown, r.reduced (6.0f, 4.0f), style::ledColour());
            return;
        }
        // Las etiquetas, debajo y fuera del panel (como en Midisoft Studio), pequeñas: el panel entero es
        // para las cifras (antes iban dentro y lo dejaban medio vacío)
        const style::TintScope scope (*this);
        auto labels = r.removeFromBottom (11.0f);
        style::lcd (g, r);
        const auto digits = r.reduced (7.0f, 4.0f);
        style::sevenSegment (g, shown, digits, style::ledColour());
        // Cada etiqueta, centrada bajo su grupo de cifras (3 : 2 : 3), con las medidas de sevenSegment
        constexpr float unit = 1.22f, colon = 0.57f;
        const float units = 8 * unit + 2 * colon - 0.22f;
        const float digitW = juce::jmin (digits.getHeight() * 0.56f, digits.getWidth() / units);
        const float x0 = digits.getCentreX() - digitW * units * 0.5f;
        const float centres[] = { (3 * unit - 0.22f) * 0.5f, 3 * unit + colon + (2 * unit - 0.22f) * 0.5f,
                                  5 * unit + 2 * colon + (3 * unit - 0.22f) * 0.5f };
        const juce::String names[] = { txt ("Compás"), "Tiempo", "Tick" };
        g.setFont (juce::FontOptions (9.5f));
        g.setColour (style::ink().withAlpha (0.8f));
        for (int i = 0; i < 3; ++i)
            g.drawText (names[i], juce::Rectangle<float> (60.0f, labels.getHeight()).withCentre ({ x0 + centres[i] * digitW, labels.getCentreY() }),
                        juce::Justification::centred, false);
    }
};

/** Pilotos In / Out de MIDI (como los de Midisoft Studio 4, arriba a la derecha): se encienden al llegar o
    salir algo; «In» brilla flojo si solo llega la señal de vida del teclado (la conexión está bien). */
class TransportBar::MidiLeds : public juce::Component, public juce::SettableTooltipClient, private juce::Timer
{
public:
    explicit MidiLeds (TransportBar& b) : bar (b)
    {
        setTooltip (txt ("MIDI: «In» se enciende cuando llega algo por una entrada MIDI (flojo si solo llega la señal de vida del teclado); "
                         "«Out», cuando sale por un puerto MIDI. Clic: Dispositivos de audio y MIDI (con el monitor de lo que llega)"));
        setMouseCursor (juce::MouseCursor::PointingHandCursor);
        startTimerHz (20);
    }
    void paint (juce::Graphics& g) override
    {
        const style::TintScope scope (*this);
        auto r = getLocalBounds().toFloat();
        const float rowH = r.getHeight() / 2.0f;
        auto draw = [&] (juce::Rectangle<float> row, float level, const juce::String& name)
        {
            const float d = juce::jmin (9.0f, row.getHeight() - 4.0f);
            const auto dot = juce::Rectangle<float> (d, d).withCentre ({ row.getX() + d * 0.5f + 2.0f, row.getCentreY() });
            const auto on = juce::Colour (0xff3cff5a), off = juce::Colour (0xff1d3a22);
            if (level > 0.0f)
            {
                g.setColour (on.withAlpha (0.35f * level));
                g.fillEllipse (dot.expanded (2.5f));
            }
            g.setColour (off.interpolatedWith (on, level));
            g.fillEllipse (dot);
            g.setColour (juce::Colours::black.withAlpha (0.6f));
            g.drawEllipse (dot, 0.8f);
            g.setColour (style::ink());
            g.setFont (juce::FontOptions (9.5f));
            g.drawText (name, row.withTrimmedLeft (d + 5.0f), juce::Justification::centredLeft, false);
        };
        draw (r.removeFromTop (rowH), inLevel, "In");
        draw (r, outLevel, "Out");
    }
    void mouseUp (const juce::MouseEvent& e) override
    {
        if (e.mouseWasClicked() && bar.onMidiLeds) bar.onMidiLeds();
    }

private:
    TransportBar& bar;
    int lastIn = -1, lastOut = -1, lastAlive = -1;
    juce::uint32 inUntil = 0, outUntil = 0, aliveUntil = 0;
    float inLevel = 0.0f, outLevel = 0.0f;
    void timerCallback() override
    {
        if (! bar.getMidiCounts || ! isShowing()) return;
        const auto c = bar.getMidiCounts();
        const auto now = juce::Time::getMillisecondCounter();
        if (lastIn >= 0 && c.in != lastIn) inUntil = now + 140;
        if (lastOut >= 0 && c.out != lastOut) outUntil = now + 140;
        if (lastAlive >= 0 && c.alive != lastAlive) aliveUntil = now + 700;
        lastIn = c.in; lastOut = c.out; lastAlive = c.alive;
        const float in = now < inUntil ? 1.0f : (now < aliveUntil ? 0.35f : 0.0f), out = now < outUntil ? 1.0f : 0.0f;
        if (! juce::exactlyEqual (in, inLevel) || ! juce::exactlyEqual (out, outLevel))
        {
            inLevel = in;
            outLevel = out;
            repaint();
        }
    }
};

TransportBar::TransportBar (Project& p) : project (p)
{
    add (iconNew, "Nuevo", "Nuevo (Ctrl+N)", [this] { if (onNew) onNew(); });
    add (iconOpen, "Abrir", "Abrir (Ctrl+O)", [this] { if (onOpen) onOpen(); });
    saveButton = add (iconSave, "Guardar", "Guardar (Ctrl+S)", [this] { if (onSave) onSave(); });
    addChildComponent (cloudBadge);
    add (iconPrint, "Imprimir", txt ("Imprimir la partitura"), [this] { if (onPrint) onPrint(); });
    separators.push_back (buttons.size());
    stopButton = add (iconStop, "Parar", "Parar (Espacio)", [this] { if (onStop) onStop(); });
    pauseButton = add (iconPause, "Pausa", "Pausa", [this] { if (onPause) onPause(); });
    auto* rewind = add (iconRewind, "Rebob.", txt ("Rebobinar un compás (clic derecho o Inicio = al principio)"), {});
    rewind->onClick = [this, rewind]
    {
        if (rewind->rightClick) { if (onRewindToStart) onRewindToStart(); }
        else if (onRewind) onRewind();
    };
    playButton = add (iconPlay, "Reproducir", "Reproducir desde el triángulo rojo de la regla (Espacio, F5)", [this] { if (onPlay) onPlay(); });
    loopButton = add (iconLoop, "Bucle", txt ("Reproducir en bucle: del principio al final del bucle una y otra vez (otra vez = parar). "
                                               "El bucle se marca en la regla: Ctrl+clic = principio, Alt+clic = final "
                                               "(o Ctrl+arrastrar; Ctrl+doble clic lo quita)"),
                      [this] { if (onLoop) onLoop(); });
    add (iconForward, "Avanzar", txt ("Avanzar un compás"), [this] { if (onForward) onForward(); });
    recordButton = add (iconRecord, "Grabar", txt ("Grabar en tiempo real desde el teclado MIDI, en las pistas con Rec activado"),
                        [this] { if (onRecord) onRecord(); });
    stepButton = add (iconStep, "Paso", txt ("Entrada paso a paso: cada nota del teclado MIDI se escribe en el cursor"),
                      [this] { if (onStep) onStep(); });
    separators.push_back (buttons.size());

    counter = std::make_unique<Counter>();
    addAndMakeVisible (*counter);

    tempoScale.setSliderStyle (juce::Slider::LinearHorizontal);
    tempoScale.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    tempoScale.setRange (25.0, 200.0, 1.0);
    tempoScale.setValue (100.0, juce::dontSendNotification);
    tempoScale.setDoubleClickReturnValue (true, 100.0);
    tempoScale.setWantsKeyboardFocus (false);
    tempoScale.setTooltip (txt ("Velocidad de reproducción (doble clic = 100%); se guarda con la obra. El tempo escrito de la canción se cambia en Música > Tempo."));
    tempoScale.onValueChange = [this]
    {
        if (onTempoScale) onTempoScale (tempoScale.getValue() / 100.0);
        setTempoScale (tempoScale.getValue() / 100.0);
    };
    addAndMakeVisible (tempoScale);
    for (auto* l : { &tempoPercent, &tempoValue })
    {
        l->setJustificationType (juce::Justification::centred);
        l->setFont (juce::FontOptions (11.0f));
        addAndMakeVisible (l);
    }
    setTempoScale (1.0);

    // A la derecha: pantalla completa y encoger la barra (para pantallas pequeñas)
    fullScreenButton = add (iconFullScreen, "Pantalla", txt ("Pantalla completa (F11)"), [this] { if (onFullScreen) onFullScreen(); });
    compactButton = add (iconShrink, "Encoger", txt ("Encoger la barra: solo los iconos"), [this] { if (onToggleCompact) onToggleCompact(); });
    midiLeds = std::make_unique<MidiLeds> (*this);
    addAndMakeVisible (*midiLeds);
}

TransportBar::~TransportBar() = default;

void TransportBar::setCompact (bool c)
{
    compact = c;
    counter->compact = c;
    compactButton->setIcon (c ? iconExpand : iconShrink);
    compactButton->setTooltip (c ? txt ("Desplegar la barra: iconos con su nombre") : txt ("Encoger la barra: solo los iconos"));
    tempoPercent.setVisible (! c);
    tempoValue.setVisible (! c);
    resized();
    repaint();
}

TransportBar::ToolButton* TransportBar::add (int icon, const juce::String& caption, const juce::String& tip, std::function<void()> action)
{
    auto* b = buttons.add (new ToolButton (icon, caption));
    b->setTooltip (tip);
    b->onClick = std::move (action);
    addAndMakeVisible (b);
    return b;
}

void TransportBar::drawToolIcon (juce::Graphics& g, ToolIcon icon, juce::Rectangle<float> r)
{
    drawIcon (g, icon == ToolIcon::Play ? iconPlay : icon == ToolIcon::Stop ? iconStop : iconOpen, r, false);
}

void TransportBar::refresh (const State& s)
{
    playButton->latched = s.playing && ! s.recording && ! s.looping;
    loopButton->latched = s.playing && s.looping;
    pauseButton->latched = s.paused;
    recordButton->latched = s.recording;
    stepButton->latched = s.stepping;
    stopButton->latched = false;
    for (auto* b : buttons) b->repaint();
    setTempoScale (tempoScale.getValue() / 100.0);
}

void TransportBar::setTempoScale (double scale)
{
    tempoScale.setValue (scale * 100.0, juce::dontSendNotification);
    tempoPercent.setText (juce::String (juce::roundToInt (scale * 100.0)) + "%", juce::dontSendNotification);
    tempoValue.setText ("Tempo " + juce::String (juce::roundToInt (project.song.tempoAt (shownTick) * scale)), juce::dontSendNotification);
}

void TransportBar::setPosition (double ticks)
{
    // «Tempo ...»: el de donde va la reproducción (con un mapa de tempo, cambia)
    shownTick = (int) std::floor (juce::jmax (0.0, ticks));
    const auto tempoText = "Tempo " + juce::String (juce::roundToInt (project.song.tempoAt (shownTick) * tempoScale.getValue() / 100.0));
    if (tempoText != tempoValue.getText())
        tempoValue.setText (tempoText, juce::dontSendNotification);
    const auto text = project.song.formatPosition ((int) std::floor (ticks));
    if (text != counter->text)
    {
        counter->text = text;
        counter->repaint();
    }
}

void TransportBar::paint (juce::Graphics& g)
{
    const style::TintScope scope (*this);
    style::panel (g, getLocalBounds().toFloat(), style::face);
    g.setColour (style::bg (juce::Colour (0xff808080)));
    g.drawHorizontalLine (getHeight() - 2, 0.0f, (float) getWidth());
    g.setColour (style::bg (juce::Colours::white));
    g.drawHorizontalLine (getHeight() - 1, 0.0f, (float) getWidth());

    for (int index : separators)
        if (index > 0 && index <= buttons.size())
        {
            const int x = buttons[index - 1]->getRight() + 4;
            g.setColour (style::bg (juce::Colour (0xff808080)));
            g.drawVerticalLine (x, 4.0f, (float) getHeight() - 6);
            g.setColour (style::bg (juce::Colours::white));
            g.drawVerticalLine (x + 1, 4.0f, (float) getHeight() - 6);
        }
}

void TransportBar::CloudBadge::paint (juce::Graphics& g)
{
    // Una nube pequeña (tres bultos sobre una base), con borde para que se vea sobre cualquier tema
    auto r = getLocalBounds().toFloat().reduced (1.0f);
    juce::Path cloud;
    const float w = r.getWidth(), h = r.getHeight(), x = r.getX(), y = r.getY();
    cloud.addEllipse (x + w * 0.05f, y + h * 0.45f, w * 0.40f, h * 0.50f);
    cloud.addEllipse (x + w * 0.25f, y + h * 0.15f, w * 0.45f, h * 0.60f);
    cloud.addEllipse (x + w * 0.52f, y + h * 0.38f, w * 0.43f, h * 0.57f);
    cloud.addRectangle (x + w * 0.25f, y + h * 0.62f, w * 0.50f, h * 0.33f);
    g.setColour (juce::Colours::black.withAlpha (0.55f));
    g.strokePath (cloud, juce::PathStrokeType (2.0f));
    g.setColour (juce::Colour (0xff6ec6ff));
    g.fillPath (cloud);
}

void TransportBar::setCloudWork (bool inCloud)
{
    cloudBadge.setVisible (inCloud);
    if (saveButton != nullptr)
        saveButton->setTooltip (inCloud ? txt ("Guardar, también en tu nube (Ctrl+S)") : juce::String ("Guardar (Ctrl+S)"));
    resized();
}

void TransportBar::resized()
{
    // Los dos de la derecha, pegados al borde
    // Medidas a 100 % con las proporciones de Midisoft Studio 4 y Recording Session 1.x: un botón de la
    // paleta (38) es 0,9 veces uno de la barra (42), y una columna del mezclador (74), unas 1,8 veces.
    // Así, sin zoom (líneas limpias, sin escalar), la barra, la paleta y el mezclador guardan su proporción.
    const int side = compact ? 30 : 40;
    int right = getWidth() - 4;
    for (auto* b : { compactButton, fullScreenButton })
    {
        right -= side;
        b->setBounds (right, 3, side, getHeight() - 7); // pegados: entre uno y otro, solo su borde
    }
    // Los pilotos MIDI, a su izquierda (como en Studio 4)
    right -= compact ? 30 : 34;
    midiLeds->setBounds (right, compact ? 3 : 8, compact ? 28 : 32, getHeight() - (compact ? 7 : 17));
    right -= 4;

    int x = 4;
    for (int i = 0; i < buttons.size(); ++i)
    {
        if (buttons[i] == fullScreenButton || buttons[i] == compactButton)
            continue;
        if (std::find (separators.begin(), separators.end(), i) != separators.end())
            x += compact ? 6 : 10;
        const int w = compact ? (buttons[i]->getName() == "Reproducir" ? 36 : 30)
                              : (buttons[i]->getName() == "Reproducir" ? 54 : 42);
        buttons[i]->setBounds (x, 3, w, getHeight() - 7);
        x += w; // pegados: entre uno y otro, solo su borde
    }
    x += compact ? 6 : 12;
    counter->setBounds (x, compact ? 3 : 3, compact ? 112 : 156, getHeight() - (compact ? 7 : 6));
    x += compact ? 118 : 168;
    const int tw = juce::jlimit (60, 140, right - x - 4);
    if (compact)
    {
        tempoScale.setBounds (x, 3, tw, getHeight() - 7);
    }
    else
    {
        tempoPercent.setBounds (x, 2, tw, 14);
        tempoScale.setBounds (x, 15, tw, 20);
        tempoValue.setBounds (x, 33, tw, 14);
    }
    // Si no cabe (un iPad en vertical), fuera entero: sus dos textos se quedaban montados sobre los pilotos MIDI
    const bool room = right - x > 64;
    tempoScale.setVisible (room);
    tempoPercent.setVisible (room && ! compact);
    tempoValue.setVisible (room && ! compact);
    if (saveButton != nullptr)
    {
        const auto b = saveButton->getBounds();
        const int side = compact ? 12 : 16;
        cloudBadge.setBounds (b.getRight() - side - 2, b.getY() + 2, side, side * 3 / 4);
        cloudBadge.toFront (false);
    }
}
} // namespace ss
