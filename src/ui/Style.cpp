// Style.cpp
#include "Style.h"
#include <BinaryData.h>
#include <unordered_map>
#include <tuple>
#include <cmath>
#include <map>
#include <functional>

namespace ss::style
{
namespace
{
bool reliefOn = false;
Shape currentShape;

/** Opacidad de una luz o sombra dibujada encima, según el contraste de la zona. */
float ca (float alpha) { return juce::jlimit (0.0f, 1.0f, alpha * currentTint().contrastFactor()); }
float ck() { return currentTint().contrastFactor(); }

/** Imágenes ya dibujadas (LEDs, cifras del contador): las sombras y resplandores difuminados son
    caros, y estas piezas se repintan muchas veces por segundo. */
juce::Image cachedImage (juce::Graphics& g, const juce::String& key, float w, float h, const std::function<void (juce::Graphics&)>& draw)
{
    static std::map<juce::String, juce::Image> cache;
    const float scale = juce::jmax (1.0f, g.getInternalContext().getPhysicalPixelScaleFactor());
    const auto fullKey = key + "@" + juce::String (scale, 2);
    if (auto it = cache.find (fullKey); it != cache.end())
        return it->second;
    if (cache.size() > 600)
        cache.clear();
    juce::Image img (juce::Image::ARGB, juce::jmax (1, juce::roundToInt (w * scale)), juce::jmax (1, juce::roundToInt (h * scale)), true);
    {
        juce::Graphics ig (img);
        ig.addTransform (juce::AffineTransform::scale (scale));
        draw (ig);
    }
    cache[fullKey] = img;
    return img;
}


juce::String shapeKey()
{
    const auto& s = currentShape;
    return juce::String (s.roundness, 2) + "," + juce::String (s.gloss, 2) + "," + juce::String (s.hardness, 2) + ","
           + juce::String (s.shadow, 2) + "," + juce::String (s.depth, 2) + "," + juce::String (s.volumeStyle) + "," + juce::String (s.glossStyle)
           + "," + juce::String (s.edgeStyle) + "," + juce::String (s.bevelWidth, 2) + "," + juce::String (s.bevelOpacity, 2) + "," + juce::String (s.bevelFade, 2)
           + "," + juce::String (s.spotSize, 2) + "," + juce::String (s.spotAnchor) + "," + juce::String (s.spotX, 2) + "," + juce::String (s.spotY, 2)
           + "," + s.glossColour.toString() + "," + s.edgeColour.toString();
}

/** Una pieza plana: el color, la textura y (si hay borde) una línea clara y otra oscura, con el «Redondeo» del tema;
    a 0, cuadrada como siempre. */
juce::Path flatShape (juce::Rectangle<float> r, float radius)
{
    const float c = juce::jmin (juce::jmax (0.0f, radius * currentShape.roundness), r.getHeight() * 0.5f, r.getWidth() * 0.5f);
    juce::Path p;
    if (c < 0.5f) p.addRectangle (r);
    else          p.addRoundedRectangle (r, c);
    return p;
}

void flatBevel (juce::Graphics& g, juce::Rectangle<float> r, bool sunken, juce::Colour dark = juce::Colour (0xff808080), float radius = 4.0f)
{
    dark = bg (dark);
    const auto light = bg (juce::Colours::white);
    const auto first = sunken ? dark : light, last = sunken ? light : dark;
    if (juce::jmin (radius * currentShape.roundness, r.getHeight() * 0.5f, r.getWidth() * 0.5f) >= 0.5f)
    {
        // Redondeada: la misma línea, siguiendo la curva; clara (u oscura) arriba a la izquierda y al revés abajo a la
        // derecha, y cambia en las otras dos esquinas
        const auto inner = r.reduced (0.5f);
        const auto line = flatShape (inner, radius);
        const auto c = inner.getCentre();
        const float w = inner.getWidth(), h = inner.getHeight(), k = w * h / juce::jmax (1.0f, w * w + h * h);
        const juce::Point<float> towards (h * k, w * k); // perpendicular a la diagonal que une las dos esquinas del cambio
        juce::ColourGradient grad (first, c - towards, last, c + towards, false);
        grad.addColour (0.46, first);
        grad.addColour (0.54, last);
        g.setGradientFill (grad);
        g.strokePath (line, juce::PathStrokeType (1.0f));
        return;
    }
    g.setColour (first);
    g.fillRect (r.getX(), r.getY(), r.getWidth(), 1.0f);
    g.fillRect (r.getX(), r.getY(), 1.0f, r.getHeight());
    g.setColour (last);
    g.fillRect (r.getX(), r.getBottom() - 1.0f, r.getWidth(), 1.0f);
    g.fillRect (r.getRight() - 1.0f, r.getY(), 1.0f, r.getHeight());
}

void flatFill (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour colour, float radius, bool textured = true)
{
    const auto shape = flatShape (r, radius);
    g.setColour (colour);
    g.fillPath (shape);
    if (textured && currentShape.texture > 0 && currentShape.textureAmount > 0.01f)
    {
        juce::Graphics::ScopedSaveState save (g);
        g.reduceClipRegion (shape);
        drawTexture (g, r, shapeTexture());
    }
}

juce::ColourGradient vertical (juce::Rectangle<float> r, juce::Colour top, juce::Colour bottom)
{
    return juce::ColourGradient (top, r.getX(), r.getY(), bottom, r.getX(), r.getBottom(), false);
}

/** Una sombra difuminada: su color, cuánto se difumina y dónde cae. */
struct ShadowLayer { juce::Colour colour; int radius; juce::Point<int> offset; };

/** Lo mismo que juce::DropShadow::drawForPath (una o varias, una encima de otra), pero guardando
    el resultado: difuminar es lo más caro de dibujar una pieza con relieve, y casi todas son iguales
    (mismos botones, mismas franjas). Se guarda ya con su color y se dibuja de una vez. */
void cachedShadows (juce::Graphics& g, const juce::Path& shape, std::initializer_list<ShadowLayer> layersIn)
{
    std::vector<ShadowLayer> layers;
    for (auto& l : layersIn)
        if (! l.colour.isTransparent() && l.radius > 0)
            layers.push_back (l);
    if (layers.empty())
        return;
    struct Entry { juce::Image image; int x = 0, y = 0; uint32_t used = 0; };
    static std::unordered_map<std::string, Entry> cache;
    static uint32_t clock = 0;
    const auto origin = shape.getBounds().getPosition();
    const juce::Point<int> whole ((int) std::floor (origin.x), (int) std::floor (origin.y));
    // La forma, llevada a (0, 0) salvo la parte fraccionaria (en cuartos de píxel: no se nota)
    const juce::Point<float> frac (std::round ((origin.x - (float) whole.x) * 4.0f) * 0.25f, std::round ((origin.y - (float) whole.y) * 4.0f) * 0.25f);
    juce::Path local (shape);
    local.applyTransform (juce::AffineTransform::translation (frac.x - origin.x, frac.y - origin.y));
    auto key = local.toString().toStdString();
    int reach = 0;
    for (auto& l : layers)
    {
        key += "|" + std::to_string (l.radius) + "," + std::to_string (l.colour.getARGB()) + "," + std::to_string (l.offset.x) + "," + std::to_string (l.offset.y);
        reach = juce::jmax (reach, l.radius + 1 + juce::jmax (std::abs (l.offset.x), std::abs (l.offset.y)));
    }
    if (cache.size() > 400)
    {
        // Demasiadas (al cambiar de tema o de tamaño): fuera las que hace más que no se usan
        for (auto it = cache.begin(); it != cache.end();)
            it = clock - it->second.used > 200 ? cache.erase (it) : std::next (it);
    }
    auto& e = cache[key];
    if (e.image.isNull())
    {
        const auto area = local.getBounds().getSmallestIntegerContainer().expanded (reach);
        // Ya con su color: dibujar una imagen normal en una posición entera es una copia, lo más rápido
        juce::Image img (juce::Image::ARGB, juce::jmax (1, area.getWidth()), juce::jmax (1, area.getHeight()), true);
        {
            juce::Graphics g2 (img);
            juce::Path p (local);
            p.applyTransform (juce::AffineTransform::translation ((float) -area.getX(), (float) -area.getY()));
            for (auto& l : layers)
                juce::DropShadow (l.colour, l.radius, l.offset).drawForPath (g2, p);
        }
        e.image = img;
        e.x = area.getX();
        e.y = area.getY();
    }
    e.used = ++clock;
    g.drawImageAt (e.image, whole.x + e.x, whole.y + e.y, false);
}

/** Sombra difuminada de verdad (sin bordes dibujados). */
void softShadow (juce::Graphics& g, const juce::Path& shape, float alpha, int blur, juce::Point<int> offset)
{
    const float k = currentShape.shadow;
    if (k <= 0.01f)
        return;
    cachedShadows (g, shape, { { juce::Colours::black.withAlpha (ca (juce::jmin (1.0f, alpha * k))),
                                 juce::jmax (1, juce::roundToInt ((float) blur * juce::jmax (0.6f, k))), offset } });
}

/** Sombra que cabe en el sitio que hay alrededor de la pieza (room px): si se sale del componente,
    se ve cortada en recto. La cantidad de sombra del tema cambia su intensidad, no su tamaño. */
ShadowLayer shadowWithin (float alpha, int room, juce::Point<int> offset)
{
    const float k = currentShape.shadow;
    if (k <= 0.01f || room <= 0)
        return { juce::Colours::transparentBlack, 0, offset };
    const int reach = juce::jmax (std::abs (offset.x), std::abs (offset.y));
    return { juce::Colours::black.withAlpha (ca (juce::jmin (1.0f, alpha * k))), juce::jmax (1, room - reach), offset };
}

void softShadowWithin (juce::Graphics& g, const juce::Path& shape, float alpha, int room, juce::Point<int> offset)
{
    cachedShadows (g, shape, { shadowWithin (alpha, room, offset) });
}

/** La luz del brillo con una opacidad: del color del brillo del tema (blanco, si no se ha tocado). */
juce::Colour shine (float alpha) { return currentShape.glossColour.withAlpha (juce::jlimit (0.0f, 1.0f, alpha)); }
/** Un color de la nieve, teñido con el del brillo (con blanco se queda como es). */
juce::Colour shineTint (juce::uint32 argb)
{
    const juce::Colour c (argb), k (currentShape.glossColour);
    return juce::Colour::fromFloatRGBA (c.getFloatRed() * k.getFloatRed(), c.getFloatGreen() * k.getFloatGreen(),
                                        c.getFloatBlue() * k.getFloatBlue(), 1.0f);
}

/** Brillo de arriba: con dureza, el borde de abajo es nítido (charol); sin ella, se difumina. */
juce::ColourGradient sheenGradient (juce::Rectangle<float> r, float alpha)
{
    const float a = ca (juce::jlimit (0.0f, 1.0f, alpha * currentShape.gloss * 2.0f));
    juce::ColourGradient grad (shine (a), r.getX(), r.getY(), shine (0.0f), r.getX(), r.getBottom(), false);
    const float h = currentShape.hardness;
    if (h > 0.01f)
    {
        grad.addColour (juce::jlimit (0.05, 0.98, 0.5 + 0.48 * h), shine (a * (0.35f + 0.5f * h)));
        grad.addColour (0.99, shine (a * 0.3f * h));
    }
    return grad;
}

/** Pieza "de goma": sin líneas de borde; sombra blanda debajo, cuerpo con volumen y brillo arriba.
    Devuelve el rectángulo del cuerpo (para centrar el icono encima). */
/** Volumen, bisel y brillo de una pieza con la forma que sea (botón, mando redondo, piloto),
    siguiendo el tipo de volumen y de brillo del tema. body: el rectángulo que la contiene. */
/** Texturas hechas aquí (sin archivos): 128 x 128, que se repiten sin costura. Blanco donde aclara,
    negro donde oscurece, con más o menos opacidad. */
namespace
{
/** Ruido suave que se repite sin costura cada n píxeles (rejilla de 'cells' celdas por lado). */
struct TileNoise
{
    int cells;
    std::vector<float> lattice;
    TileNoise (int c, juce::Random& rnd) : cells (c), lattice ((size_t) (c * c))
    {
        for (auto& v : lattice) v = rnd.nextFloat() * 2.0f - 1.0f;
    }
    /** sx < 1: estirada a lo ancho (menos celdas en ese sentido), sin dejar de repetirse sin juntas. */
    float at (float x, float y, int n, float sx = 1.0f) const
    {
        const int cx = juce::jmax (1, juce::roundToInt ((float) cells * sx));
        const float fx = x / (float) n * (float) cx, fy = y / (float) n * (float) cells;
        const int x0 = (int) std::floor (fx), y0 = (int) std::floor (fy);
        float tx = fx - (float) x0, ty = fy - (float) y0;
        tx = tx * tx * (3.0f - 2.0f * tx); ty = ty * ty * (3.0f - 2.0f * ty);
        auto L = [this, cx] (int i, int j) { return lattice[(size_t) (((j % cells + cells) % cells) * cells + ((i % cx + cx) % cx))]; };
        const float a = L (x0, y0), b = L (x0 + 1, y0), c = L (x0, y0 + 1), d = L (x0 + 1, y0 + 1);
        return a + (b - a) * tx + ((c + (d - c) * tx) - (a + (b - a) * tx)) * ty;
    }
};

float fbm (const std::vector<TileNoise>& octaves, float x, float y, int n, float sx = 1.0f)
{
    float acc = 0, amp = 1, total = 0;
    for (auto& o : octaves) { acc += o.at (x, y, n, sx) * amp; total += amp; amp *= 0.5f; }
    return acc / total;
}
} // namespace

const juce::Image& textureImageCached (int kind)
{
    static std::array<juce::Image, Shape::customTexture> cache;
    kind = juce::jlimit (0, Shape::customTexture - 1, kind);
    auto& img = cache[(size_t) kind];
    if (img.isValid())
        return img;
    if (kind >= Shape::firstSnow && kind <= Shape::lastSnow)
    {
        // Copos de nieve: de una imagen (blanco sobre negro, que se repite sin costura): lo blanco aclara
        const char* data[] = { BinaryData::copos_muchos_png, BinaryData::copos_estampado_png, BinaryData::copos_sueltos_png };
        const int sizes[] = { BinaryData::copos_muchos_pngSize, BinaryData::copos_estampado_pngSize, BinaryData::copos_sueltos_pngSize };
        const int k = kind - Shape::firstSnow;
        const auto src = juce::ImageFileFormat::loadFrom (data[k], (size_t) sizes[k]);
        img = juce::Image (juce::Image::ARGB, juce::jmax (1, src.getWidth()), juce::jmax (1, src.getHeight()), true);
        for (int y = 0; y < src.getHeight(); ++y)
            for (int x = 0; x < src.getWidth(); ++x)
                img.setPixelAt (x, y, juce::Colours::white.withAlpha (src.getPixelAt (x, y).getPerceivedBrightness()));
        return img;
    }
    const int n = kind >= 14 ? 256 : 128; // las nuevas, más grandes: se nota menos que se repiten
    img = juce::Image (juce::Image::ARGB, n, n, true);
    juce::Random rnd (1234 + kind);
    std::vector<float> v ((size_t) (n * n), 0.0f);
    auto at = [&v, n] (int x, int y) -> float& { return v[(size_t) (((y % n + n) % n) * n + ((x % n + n) % n))]; };
    const float twoPi = juce::MathConstants<float>::twoPi;
    auto noise = [&rnd] { return rnd.nextFloat() * 2.0f - 1.0f; };
    // Distancia en una dirección contando con que la textura se repite
    auto wrapD = [n] (float d) { const float h = (float) n * 0.5f; while (d > h) d -= (float) n; while (d < -h) d += (float) n; return d; };
    // Suavizar (vecinos) a lo ancho, a lo alto o en los dos sentidos
    auto blur = [&v, &at, n] (int rx, int ry)
    {
        auto copy = v;
        auto src = [&copy, n] (int x, int y) { return copy[(size_t) (((y % n + n) % n) * n + ((x % n + n) % n))]; };
        for (int y = 0; y < n; ++y)
            for (int x = 0; x < n; ++x)
            {
                float acc = 0;
                for (int dy = -ry; dy <= ry; ++dy)
                    for (int dx = -rx; dx <= rx; ++dx)
                        acc += src (x + dx, y + dy);
                at (x, y) = acc / (float) ((2 * rx + 1) * (2 * ry + 1));
            }
    };
    // Poros de la madera: rayitas oscuras a lo largo de la veta
    auto pores = [&] (int count, int maxLen, float depth, bool vertical)
    {
        for (int p = 0; p < count; ++p)
        {
            const int x = rnd.nextInt (n), y = rnd.nextInt (n), len = 3 + rnd.nextInt (maxLen);
            for (int k = 0; k < len; ++k)
                at (vertical ? x : x + k, vertical ? y + k : y) -= depth;
        }
    };
    switch (kind)
    {
        case 1: // grano: ruido fino
            for (auto& x : v) x = rnd.nextFloat() * 2.0f - 1.0f;
            break;
        case 2: // metal cepillado: rayas horizontales finas (ruido estirado)
        {
            std::vector<float> row ((size_t) n);
            for (int y = 0; y < n; ++y)
            {
                const float base = rnd.nextFloat() * 2.0f - 1.0f;
                for (int x = 0; x < n; ++x)
                    row[(size_t) x] = base * 0.6f + (rnd.nextFloat() * 2.0f - 1.0f) * 0.4f;
                for (int x = 0; x < n; ++x)
                {
                    float acc = 0;
                    for (int k = -6; k <= 6; ++k) acc += row[(size_t) ((x + k + n) % n)];
                    at (x, y) = acc / 13.0f * 1.6f;
                }
            }
            break;
        }
        case 3: // tela: trama de hilos cruzados
            for (int y = 0; y < n; ++y)
                for (int x = 0; x < n; ++x)
                {
                    const bool over = ((x / 2) + (y / 2)) % 2 == 0;
                    const float thread = over ? std::sin ((float) y * 1.5708f) : std::sin ((float) x * 1.5708f);
                    at (x, y) = thread * 0.5f + (rnd.nextFloat() - 0.5f) * 0.4f;
                }
            break;
        case 4: // madera: vetas onduladas (se repite: ondas de periodo entero)
            for (int y = 0; y < n; ++y)
                for (int x = 0; x < n; ++x)
                {
                    const float wave = 6.0f * std::sin ((float) x / n * juce::MathConstants<float>::twoPi * 2.0f)
                                     + 3.0f * std::sin ((float) x / n * juce::MathConstants<float>::twoPi * 5.0f + 1.0f);
                    const float rings = std::sin (((float) y + wave) / n * juce::MathConstants<float>::twoPi * 9.0f);
                    at (x, y) = rings * 0.7f + (rnd.nextFloat() - 0.5f) * 0.25f;
                }
            break;
        case 5: // papel: manchas suaves y fibras
        {
            for (auto& x : v) x = rnd.nextFloat() * 2.0f - 1.0f;
            // suavizar (manchas)
            for (int pass = 0; pass < 3; ++pass)
            {
                auto copy = v;
                for (int y = 0; y < n; ++y)
                    for (int x = 0; x < n; ++x)
                    {
                        float acc = 0;
                        for (int dy = -1; dy <= 1; ++dy)
                            for (int dx = -1; dx <= 1; ++dx)
                                acc += copy[(size_t) (((y + dy + n) % n) * n + (x + dx + n) % n)];
                        at (x, y) = acc / 9.0f * 2.2f;
                    }
            }
            for (int f = 0; f < 60; ++f)
            {
                int x = rnd.nextInt (n), y = rnd.nextInt (n);
                const int len = 4 + rnd.nextInt (10), dx = rnd.nextBool() ? 1 : 0;
                for (int k = 0; k < len; ++k)
                    at (x + k * dx, y + k * (1 - dx)) += 0.5f;
            }
            break;
        }
        case 6: // piedra (mármol): vetas finas retorcidas sobre manchas suaves
        {
            std::vector<TileNoise> o { TileNoise (4, rnd), TileNoise (8, rnd), TileNoise (16, rnd), TileNoise (32, rnd) };
            for (int y = 0; y < n; ++y)
                for (int x = 0; x < n; ++x)
                {
                    const float f = fbm (o, (float) x, (float) y, n);
                    const float vein = std::abs (std::sin (((float) x + (float) y) / n * juce::MathConstants<float>::twoPi * 2.0f + f * 6.0f));
                    at (x, y) = f * 0.6f - std::pow (1.0f - vein, 8.0f) * 1.2f;
                }
            break;
        }
        case 7: // cuero: arrugas finas (crestas de ruido) y poro
        {
            std::vector<TileNoise> o { TileNoise (16, rnd), TileNoise (32, rnd) };
            for (int y = 0; y < n; ++y)
                for (int x = 0; x < n; ++x)
                {
                    const float ridge = 1.0f - 2.0f * std::abs (fbm (o, (float) x, (float) y, n));
                    at (x, y) = (ridge > 0.7f ? -(ridge - 0.7f) * 3.0f : ridge * 0.25f) + (rnd.nextFloat() - 0.5f) * 0.3f;
                }
            break;
        }
        case 8: // hormigón: grano, manchas grandes y poros oscuros
        {
            std::vector<TileNoise> o { TileNoise (4, rnd), TileNoise (8, rnd) };
            for (int y = 0; y < n; ++y)
                for (int x = 0; x < n; ++x)
                    at (x, y) = fbm (o, (float) x, (float) y, n) * 0.5f + (rnd.nextFloat() - 0.5f) * 0.6f;
            for (int p = 0; p < 70; ++p)
            {
                const int cx = rnd.nextInt (n), cy = rnd.nextInt (n), r = 1 + rnd.nextInt (2);
                for (int dy = -r; dy <= r; ++dy)
                    for (int dx = -r; dx <= r; ++dx)
                        if (dx * dx + dy * dy <= r * r) at (cx + dx, cy + dy) = -0.9f;
            }
            break;
        }
        case 9: // fibra de carbono: sarga de bloques en diagonal
            for (int y = 0; y < n; ++y)
                for (int x = 0; x < n; ++x)
                {
                    const int cell = ((x / 4) + (y / 4)) % 4;
                    const bool horizontal = cell < 2;
                    const float u = horizontal ? (float) (y % 4) : (float) (x % 4);
                    at (x, y) = std::sin ((u + 0.5f) / 4.0f * juce::MathConstants<float>::pi) * (horizontal ? 0.8f : 0.35f) - 0.4f;
                }
            break;
        case 10: // corcho: grumos claros y oscuros
            for (auto& x : v) x = (rnd.nextFloat() - 0.5f) * 0.4f;
            for (int p = 0; p < 420; ++p)
            {
                const int cx = rnd.nextInt (n), cy = rnd.nextInt (n), r = 1 + rnd.nextInt (3);
                const float value = rnd.nextBool() ? 0.6f : -0.7f;
                for (int dy = -r; dy <= r; ++dy)
                    for (int dx = -r; dx <= r; ++dx)
                        if (dx * dx + dy * dy <= r * r) at (cx + dx, cy + dy) = value * (1.0f - (float) (dx * dx + dy * dy) / (float) (r * r + 1));
            }
            break;
        case 11: // lino: hilos irregulares, más marcados a lo ancho
        {
            std::vector<float> rowW ((size_t) n), colW ((size_t) n);
            for (auto& w : rowW) w = 0.5f + rnd.nextFloat() * 0.6f;
            for (auto& w : colW) w = 0.3f + rnd.nextFloat() * 0.4f;
            for (int y = 0; y < n; ++y)
                for (int x = 0; x < n; ++x)
                    at (x, y) = std::sin ((float) y * 1.5708f) * rowW[(size_t) (y / 2 % n)] * 0.6f
                              + std::sin ((float) x * 1.5708f) * colW[(size_t) (x / 2 % n)] * 0.4f
                              + (rnd.nextFloat() - 0.5f) * 0.25f;
            break;
        }
        case 12: // ranuras: acanaladuras verticales (luz a un lado, sombra al otro)
            for (int y = 0; y < n; ++y)
                for (int x = 0; x < n; ++x)
                {
                    const int u = x % 8;
                    at (x, y) = (u == 0 ? 0.8f : u == 1 ? -0.9f : u == 2 ? -0.4f : 0.0f) + (rnd.nextFloat() - 0.5f) * 0.1f;
                }
            break;
        case 13: // rejilla perforada: agujeros redondos al tresbolillo
            for (int y = 0; y < n; ++y)
                for (int x = 0; x < n; ++x)
                {
                    const int row = y / 8;
                    const float cx = (float) ((x + (row % 2) * 4) % 8) - 3.5f, cy = (float) (y % 8) - 3.5f;
                    const float d = std::sqrt (cx * cx + cy * cy);
                    at (x, y) = d < 2.3f ? -1.0f : d < 3.0f ? 0.5f : 0.05f;
                }
            break;
        //---- Papeles (sobre todo para la partitura) ----
        case 14: // verjurado: líneas finas muy juntas y, cada tanto, los «corondeles» que las cruzan
            for (int y = 0; y < n; ++y)
                for (int x = 0; x < n; ++x)
                    at (x, y) = std::sin ((float) y / 4.0f * twoPi) * 0.3f + (x % 32 == 0 ? -0.35f : 0.0f) + noise() * 0.12f;
            break;
        case 15: // acuarela: papel rugoso, de grano fino (para escribir encima)
        {
            std::vector<TileNoise> o { TileNoise (64, rnd), TileNoise (128, rnd) };
            for (int y = 0; y < n; ++y)
                for (int x = 0; x < n; ++x)
                    at (x, y) = fbm (o, (float) x, (float) y, n) * 0.9f + noise() * 0.12f;
            break;
        }
        case 16: // pergamino: manchas grandes y suaves, alguna fibra
        {
            std::vector<TileNoise> o { TileNoise (3, rnd), TileNoise (6, rnd), TileNoise (12, rnd) };
            for (int y = 0; y < n; ++y)
                for (int x = 0; x < n; ++x)
                    at (x, y) = fbm (o, (float) x, (float) y, n) * 1.1f + noise() * 0.06f;
            pores (40, 14, 0.25f, rnd.nextBool());
            break;
        }
        case 17: // reciclado: fibras claras y oscuras en todas direcciones, y motas
            for (auto& x : v) x = noise() * 0.18f;
            for (int f = 0; f < 260; ++f)
            {
                float x = (float) rnd.nextInt (n), y = (float) rnd.nextInt (n);
                const float a = rnd.nextFloat() * twoPi, value = rnd.nextBool() ? 0.5f : -0.45f;
                const int len = 5 + rnd.nextInt (14);
                for (int k = 0; k < len; ++k) { at ((int) x, (int) y) = value; x += std::cos (a); y += std::sin (a); }
            }
            for (int p = 0; p < 90; ++p) at (rnd.nextInt (n), rnd.nextInt (n)) = -0.9f;
            break;
        case 18: // kraft: fibra a lo ancho sobre manchas
        {
            std::vector<TileNoise> o { TileNoise (4, rnd), TileNoise (8, rnd) };
            for (auto& x : v) x = noise();
            blur (10, 0);
            for (int y = 0; y < n; ++y)
                for (int x = 0; x < n; ++x)
                    at (x, y) = at (x, y) * 2.4f + fbm (o, (float) x, (float) y, n) * 0.5f;
            break;
        }
        //---- Granos ----
        case 19: // grueso: granos de 2 x 2
            for (int y = 0; y < n; y += 2)
                for (int x = 0; x < n; x += 2)
                {
                    const float g = noise();
                    at (x, y) = at (x + 1, y) = at (x, y + 1) = at (x + 1, y + 1) = g;
                }
            break;
        case 20: // suave: como el de una foto
            for (auto& x : v) x = noise();
            blur (1, 1);
            for (auto& x : v) x *= 2.2f;
            break;
        case 21: // arena: motas sueltas
            for (auto& x : v) x = rnd.nextFloat() < 0.16f ? (rnd.nextBool() ? 0.8f : -0.8f) : noise() * 0.08f;
            break;
        //---- Metales ----
        case 22: // cepillado vertical
            for (auto& x : v) x = noise();
            blur (0, 9);
            for (int x = 0; x < n; ++x)
            {
                const float column = noise() * 0.35f;
                for (int y = 0; y < n; ++y) at (x, y) = at (x, y) * 2.6f + column;
            }
            break;
        case 23: // martillado: golpes redondos, con luz de un lado y sombra del otro
            for (int p = 0; p < 150; ++p)
            {
                const float cx = (float) rnd.nextInt (n), cy = (float) rnd.nextInt (n), r = 9.0f + rnd.nextFloat() * 10.0f;
                for (int dy = (int) -r; dy <= (int) r; ++dy)
                    for (int dx = (int) -r; dx <= (int) r; ++dx)
                    {
                        const float d = std::sqrt ((float) (dx * dx + dy * dy));
                        if (d < r) at ((int) cx + dx, (int) cy + dy) = (float) (dx + dy) / r * 0.55f * (1.0f - d / r * 0.3f);
                    }
            }
            break;
        case 24: // rayado: arañazos finos cruzados
            for (auto& x : v) x = noise() * 0.1f;
            for (int f = 0; f < 240; ++f)
            {
                int x = rnd.nextInt (n), y = rnd.nextInt (n);
                const int len = 20 + rnd.nextInt (90), dir = rnd.nextBool() ? 1 : -1;
                const float value = rnd.nextBool() ? 0.6f : -0.55f;
                for (int k = 0; k < len; ++k) at (x + k, y + k * dir) = value;
            }
            break;
        case 25: // chapa de rombos: rombos en relieve, alternando su dirección
            for (int y = 0; y < n; ++y)
                for (int x = 0; x < n; ++x)
                {
                    const int cx = x / 32, cy = y / 32;
                    const float u = (float) (x % 32) - 15.5f, w = (float) (y % 32) - 15.5f;
                    const bool flip = (cx + cy) % 2 == 0;
                    const float a = flip ? u + w : u - w, b = flip ? u - w : u + w; // a lo largo y a lo ancho del rombo
                    const float d = std::abs (a) / 17.0f + std::abs (b) / 5.5f;
                    at (x, y) = d < 1.0f ? (b < 0 ? 0.75f : -0.6f) * (0.5f + d * 0.5f) : noise() * 0.06f;
                }
            break;
        //---- Maderas ----
        case 26: // veta recta: líneas finas a lo largo, con poros
        {
            std::vector<float> line ((size_t) n);
            for (auto& l : line) l = noise();
            for (int y = 0; y < n; ++y)
            {
                const float l = (line[(size_t) y] + line[(size_t) ((y + 1) % n)] + line[(size_t) ((y + n - 1) % n)]) / 3.0f;
                const float phase = line[(size_t) y] * 3.0f;
                for (int x = 0; x < n; ++x)
                    at (x, y) = l * 1.3f + std::sin ((float) x / n * twoPi * 2.0f + phase) * 0.12f + noise() * 0.08f;
            }
            pores (500, 16, 0.35f, false);
            break;
        }
        case 27: // raíz (lupa): veta en remolinos, con ojitos, como el chapado de un piano
        {
            std::vector<TileNoise> o { TileNoise (5, rnd), TileNoise (10, rnd), TileNoise (20, rnd) };
            for (int y = 0; y < n; ++y)
                for (int x = 0; x < n; ++x)
                    at (x, y) = std::sin (fbm (o, (float) x, (float) y, n) * twoPi * 5.0f) * 0.45f + noise() * 0.06f;
            for (int k = 0; k < 34; ++k)
            {
                const float cx = (float) rnd.nextInt (n), cy = (float) rnd.nextInt (n), r = 3.0f + rnd.nextFloat() * 4.0f;
                for (int dy = (int) -r; dy <= (int) r; ++dy)
                    for (int dx = (int) -r; dx <= (int) r; ++dx)
                    {
                        const float d = std::sqrt ((float) (dx * dx + dy * dy));
                        if (d < r) at ((int) cx + dx, (int) cy + dy) = std::cos (d / r * twoPi * 1.2f) * 0.5f - 0.3f;
                    }
            }
            break;
        }
        case 28: // roble: veta ancha ondulada, muchos poros y espejuelos claros
        {
            std::vector<TileNoise> o { TileNoise (3, rnd), TileNoise (6, rnd) };
            for (int y = 0; y < n; ++y)
                for (int x = 0; x < n; ++x)
                {
                    const float coord = (float) y + fbm (o, (float) x, (float) y, n, 0.5f) * 34.0f;
                    at (x, y) = std::sin (coord / n * twoPi * 7.0f) * 0.45f + noise() * 0.08f;
                }
            pores (900, 12, 0.4f, false);
            for (int p = 0; p < 160; ++p) // espejuelos
            {
                const int x = rnd.nextInt (n), y = rnd.nextInt (n), len = 3 + rnd.nextInt (7);
                for (int k = 0; k < len; ++k) at (x + k / 3, y + k) += 0.45f;
            }
            break;
        }
        case 29: // caoba: bandas anchas que cambian con la luz y poro fino
        {
            std::vector<TileNoise> o { TileNoise (3, rnd), TileNoise (6, rnd) };
            for (int y = 0; y < n; ++y)
                for (int x = 0; x < n; ++x)
                {
                    const float coord = (float) y + fbm (o, (float) x, (float) y, n, 0.5f) * 10.0f;
                    at (x, y) = std::sin (coord / n * twoPi * 5.0f) * 0.28f + std::sin (coord / n * twoPi * 40.0f) * 0.08f + noise() * 0.06f;
                }
            pores (1100, 7, 0.28f, false);
            break;
        }
        case 30: // abeto: veta recta, muy fina y regular (la tapa de un violín o de un piano)
        {
            std::vector<TileNoise> o { TileNoise (2, rnd), TileNoise (4, rnd) };
            std::vector<float> line ((size_t) n);
            for (auto& l : line) l = noise() * 0.12f;
            for (int y = 0; y < n; ++y)
                for (int x = 0; x < n; ++x)
                {
                    const float coord = (float) y + fbm (o, (float) x, (float) y, n) * 3.0f;
                    const float t = coord / n * 52.0f, f = t - std::floor (t);
                    // la línea oscura del invierno, fina; el resto, claro
                    at (x, y) = (f > 0.72f ? -0.55f : 0.12f) + line[(size_t) y] + noise() * 0.05f;
                }
            break;
        }
        case 31: // ébano: veta muy fina y apretada, con alguna veta más clara
        {
            std::vector<TileNoise> o { TileNoise (4, rnd), TileNoise (8, rnd), TileNoise (16, rnd) };
            for (int y = 0; y < n; ++y)
                for (int x = 0; x < n; ++x)
                {
                    const float f = fbm (o, (float) x, (float) y, n, 0.5f);
                    const float coord = (float) y + f * 12.0f;
                    at (x, y) = std::sin (coord / n * twoPi * 42.0f) * 0.28f + juce::jlimit (0.0f, 0.35f, (f - 0.15f) * 1.5f) + noise() * 0.06f;
                }
            break;
        }
        case 32: // arce atigrado: veta fina y, cruzándola, las «llamas» que brillan (fondo de un violín)
        {
            std::vector<TileNoise> o { TileNoise (3, rnd), TileNoise (6, rnd), TileNoise (12, rnd) };
            for (int y = 0; y < n; ++y)
                for (int x = 0; x < n; ++x)
                {
                    const float f = fbm (o, (float) x, (float) y, n);
                    const float flame = std::sin ((float) x / n * twoPi * 13.0f + f * 5.0f + std::sin ((float) y / n * twoPi * 2.0f) * 0.8f);
                    const float grain = std::sin (((float) y + f * 4.0f) / n * twoPi * 44.0f);
                    at (x, y) = flame * 0.42f * (0.7f + 0.3f * f) + grain * 0.07f + noise() * 0.04f;
                }
            break;
        }
        case 33: // nogal: veta revuelta, con aguas
        {
            std::vector<TileNoise> o { TileNoise (2, rnd), TileNoise (4, rnd), TileNoise (8, rnd) };
            for (int y = 0; y < n; ++y)
                for (int x = 0; x < n; ++x)
                {
                    const float f = fbm (o, (float) x, (float) y, n);
                    at (x, y) = std::sin (((float) y / n + f * 0.55f) * twoPi * 9.0f) * 0.5f + f * 0.3f + noise() * 0.07f;
                }
            pores (350, 10, 0.3f, false);
            break;
        }
        case 34: // cerezo: veta fina y suave, apenas ondulada
        {
            std::vector<TileNoise> o { TileNoise (3, rnd), TileNoise (6, rnd) };
            for (int y = 0; y < n; ++y)
                for (int x = 0; x < n; ++x)
                {
                    const float coord = (float) y + std::sin ((float) x / n * twoPi) * 5.0f + fbm (o, (float) x, (float) y, n, 0.5f) * 9.0f;
                    at (x, y) = std::sin (coord / n * twoPi * 24.0f) * 0.25f + std::sin (coord / n * twoPi * 5.0f) * 0.15f + noise() * 0.05f;
                }
            break;
        }
        case 35: // palisandro: veta fina con vetas oscuras irregulares
        {
            std::vector<TileNoise> o { TileNoise (3, rnd), TileNoise (6, rnd), TileNoise (12, rnd) };
            for (int y = 0; y < n; ++y)
                for (int x = 0; x < n; ++x)
                {
                    const float f = fbm (o, (float) x, (float) y, n, 0.4f);
                    const float coord = (float) y + f * 16.0f;
                    const float streak = std::sin (coord / n * twoPi * 9.0f + f * 3.0f);
                    at (x, y) = std::sin (coord / n * twoPi * 34.0f) * 0.16f - juce::jlimit (0.0f, 0.75f, (streak - 0.45f) * 2.2f) + noise() * 0.05f;
                }
            pores (500, 8, 0.2f, false);
            break;
        }
        case 36: // papel antiguo: tono desigual y manchitas de óxido
        {
            std::vector<TileNoise> o { TileNoise (3, rnd), TileNoise (7, rnd), TileNoise (16, rnd) };
            for (int y = 0; y < n; ++y)
                for (int x = 0; x < n; ++x)
                    at (x, y) = fbm (o, (float) x, (float) y, n) * 0.55f + noise() * 0.07f;
            for (int k = 0; k < 46; ++k)
            {
                const float cx = (float) rnd.nextInt (n), cy = (float) rnd.nextInt (n), r = 1.5f + rnd.nextFloat() * 4.5f;
                const float depth = 0.25f + rnd.nextFloat() * 0.4f;
                for (int dy = (int) (-r * 2); dy <= (int) (r * 2); ++dy)
                    for (int dx = (int) (-r * 2); dx <= (int) (r * 2); ++dx)
                        at ((int) cx + dx, (int) cy + dy) -= depth * std::exp (-(float) (dx * dx + dy * dy) / (r * r));
            }
            break;
        }
        case 37: // lienzo fino: trama pequeña y regular, con hilos desiguales
        {
            std::vector<float> rowW ((size_t) n), colW ((size_t) n);
            for (auto& w : rowW) w = 0.7f + rnd.nextFloat() * 0.5f;
            for (auto& w : colW) w = 0.7f + rnd.nextFloat() * 0.5f;
            for (int y = 0; y < n; ++y)
                for (int x = 0; x < n; ++x)
                {
                    // hilos que se cruzan: los de un sentido y los del otro, cada uno con su grosor
                    at (x, y) = std::sin (((float) (y % 4) + 0.5f) / 4.0f * twoPi) * rowW[(size_t) (y / 4)] * 0.2f
                              + std::sin (((float) (x % 4) + 0.5f) / 4.0f * twoPi) * colW[(size_t) (x / 4)] * 0.2f
                              + noise() * 0.1f;
                }
            break;
        }
        default: break;
    }
    for (int y = 0; y < n; ++y)
        for (int x = 0; x < n; ++x)
        {
            const float t = juce::jlimit (-1.0f, 1.0f, at (x, y));
            img.setPixelAt (x, y, (t >= 0 ? juce::Colours::white : juce::Colours::black).withAlpha (std::abs (t) * 0.35f));
        }
    return img;
}

uint32_t snowSeed = 0; // (la pone TintScope: del componente que se dibuja, por su sitio entre sus hermanos)

/** Nieve acumulada sobre una pieza de la forma que sea: sigue su contorno de arriba, se amontona donde es llano,
    se acaba donde cae en vertical, y por debajo hace montoncitos. No pasa de un tercio de la pieza (ni de unos
    píxeles, en las altas), para no tapar lo que lleva escrito. */
void drawSnow (juce::Graphics& g, const juce::Path& shape, juce::Rectangle<float> body, float alpha)
{
    const float amount = juce::jlimit (0.0f, 1.0f, currentShape.gloss) * 2.0f;
    const float deep = juce::jmin (9.0f, body.getHeight() * (body.getHeight() < 9.0f ? 0.18f : 0.27f)) * (amount < 1.0f ? amount : 1.0f + (amount - 1.0f) * 0.5f);
    const auto area = shape.getBounds();
    if (deep < 0.4f || area.getWidth() < 3.0f)
        return;

    // El contorno de arriba, columna a columna
    const int n = juce::jlimit (8, 2400, (int) std::ceil (area.getWidth() * 1.5f));
    const float dx = area.getWidth() / (float) n;
    std::vector<float> top ((size_t) n + 1, area.getBottom());
    for (juce::PathFlatteningIterator it (shape); it.next();)
    {
        const float xa = juce::jmin (it.x1, it.x2), xb = juce::jmax (it.x1, it.x2);
        const int a = juce::jlimit (0, n, (int) std::ceil ((xa - area.getX()) / dx - 0.01f)), b = juce::jlimit (0, n, (int) std::floor ((xb - area.getX()) / dx + 0.01f));
        for (int i = a; i <= b; ++i)
        {
            const float t = xb - xa < 0.0001f ? 0.0f : juce::jlimit (0.0f, 1.0f, (area.getX() + (float) i * dx - it.x1) / (it.x2 - it.x1));
            const float y = xb - xa < 0.0001f ? juce::jmin (it.y1, it.y2) : it.y1 + (it.y2 - it.y1) * t;
            top[(size_t) i] = juce::jmin (top[(size_t) i], y);
        }
    }
    // Montoncitos: ruido suave, siempre el mismo para la misma pieza
    const uint32_t seed = snowSeed * 2654435761u + (uint32_t) juce::roundToInt (body.getWidth() * 7.0f + body.getHeight() * 13.0f) /* (ni la x ni la y: no cambia al mover un mando) */;
    const auto noise = [seed] (float x, uint32_t salt)
    {
        const auto value = [seed, salt] (int k)
        {
            uint32_t h = (uint32_t) k * 374761393u + (seed ^ salt) * 668265263u;
            h = (h ^ (h >> 13)) * 1274126177u;
            return (float) ((h ^ (h >> 16)) & 0xffff) / 65535.0f;
        };
        const float f = std::floor (x);
        float t = x - f;
        t = t * t * (3.0f - 2.0f * t);
        return value ((int) f) + (value ((int) f + 1) - value ((int) f)) * t;
    };
    const float wave = juce::jmax (4.0f, deep * 1.5f);
    std::vector<float> thick ((size_t) n + 1);
    for (int i = 0; i <= n; ++i)
    {
        const float x = (float) i * dx;
        const int back = juce::jmax (0, i - 1), next = juce::jmin (n, i + 1);
        const float slope = (top[(size_t) next] - top[(size_t) back]) / (dx * (float) (next - back));
        const float ends = juce::jmin (1.0f, juce::jmin (x, area.getWidth() - x) / juce::jmax (1.0f, deep * 0.7f)); // redondeada en las puntas
        thick[(size_t) i] = deep * (0.40f + 0.28f * noise (x / (wave * 2.7f), 11) + 0.32f * noise (x / wave, 77))
                            * std::sqrt (juce::jmax (0.0f, ends * (2.0f - ends))) / (1.0f + slope * slope * 0.8f);
    }
    // down: cuánto más baja por debajo; up: cuánto asoma por encima de la pieza
    const auto blanket = [&] (float down, float up)
    {
        juce::Path p;
        for (int i = 0; i <= n; ++i)
        {
            const float rise = up * juce::jmin (1.0f, thick[(size_t) i] / (deep * 0.5f));
            const juce::Point<float> q (area.getX() + (float) i * dx, top[(size_t) i] - rise);
            if (i == 0) p.startNewSubPath (q); else p.lineTo (q);
        }
        for (int i = n; i >= 0; --i)
        {
            const float more = down * juce::jmin (1.0f, thick[(size_t) i] / (deep * 0.3f));
            p.lineTo (area.getX() + (float) i * dx, top[(size_t) i] + juce::jmax (0.0f, thick[(size_t) i] + more));
        }
        p.closeSubPath();
        return p;
    };
    const float h = juce::jlimit (0.0f, 1.0f, currentShape.hardness);
    const float up = juce::jmin (1.2f, deep * 0.2f);
    // Su sombra en la pieza
    g.setColour (juce::Colours::black.withAlpha (ca (0.20f * juce::jlimit (0.0f, 2.0f, currentShape.shadow)) * alpha));
    g.fillPath (blanket (1.0f, 0.0f));
    // En polvo (sin dureza), el borde de abajo se deshace un poco
    if (h < 0.95f)
        for (float d : { 1.4f, 0.7f })
        {
            g.setColour (shineTint (0xffeaf2fb).withAlpha (0.35f * (1.0f - h) * alpha));
            g.fillPath (blanket (d, up));
        }
    // Azulada por debajo, donde no le da la luz, y blanca encima (por capas, siguiendo su propia forma);
    // con otro color de brillo en el tema, de ese color (arena, musgo, lo que sea)
    g.setColour (shineTint (0xffc6d8eb).withAlpha (alpha));
    g.fillPath (blanket (0.0f, up));
    for (float k : { 0.12f, 0.24f, 0.36f })
    {
        g.setColour (shine (0.6f * alpha));
        g.fillPath (blanket (-k * deep, up));
    }
}

// (solo para rubberPiece: el reflejo con el tamaño de una parte de la pieza, y lo que sigue por debajo)
juce::Rectangle<float> glossBody, glossTail;

/** El tratamiento del borde de una pieza (ya recortado a su forma): canto de luz, contorno, chaflán o hundido. */
void drawEdge (juce::Graphics& g, const juce::Path& shape, juce::Rectangle<float> body, bool pressed)
{
    const float w = juce::jlimit (0.5f, 6.0f, currentShape.bevelWidth);
    const float fade = juce::jlimit (0.0f, 1.0f, currentShape.bevelFade);
    const float op = ca (juce::jmin (1.0f, currentShape.bevelOpacity));
    // Con degradado, varias líneas cada vez más anchas y más tenues: fuerte en el borde y nada por dentro
    const int layers = fade > 0.01f ? juce::jlimit (2, 5, juce::roundToInt (w * 1.5f)) : 1;
    auto strokes = [&] (const std::function<void (float)>& fillFor)
    {
        for (int k = 0; k < layers; ++k)
        {
            const float t = w * (float) (k + 1) / (float) layers;
            fillFor (fade / (float) layers + (k == layers - 1 ? 1.0f - fade : 0.0f));
            g.strokePath (shape, juce::PathStrokeType (t * 2.0f)); // (la mitad de fuera la quita el recorte)
        }
    };
    switch (currentShape.edgeStyle)
    {
        case 1: // canto de luz: una línea clara por dentro de todo el borde, más viva arriba
            strokes ([&] (float share)
            {
                g.setGradientFill (vertical (body, juce::Colours::white.withAlpha (op * share * (pressed ? 0.5f : 1.0f)),
                                             juce::Colours::white.withAlpha (op * share * 0.3f)));
            });
            break;
        case 2: // contorno: una línea fina del color del tema (negro, si no se ha tocado: como era)
            strokes ([&] (float share) { g.setColour (currentShape.edgeColour.withAlpha (juce::jlimit (0.0f, 1.0f, op * share * 0.8f))); });
            break;
        case 3: // chaflán: claro arriba y a la izquierda, oscuro abajo y a la derecha; pulsado, al revés
        {
            juce::Path upper, lower;
            upper.addTriangle (body.getX(), body.getY(), body.getRight(), body.getY(), body.getX(), body.getBottom());
            lower.addTriangle (body.getRight(), body.getBottom(), body.getRight(), body.getY(), body.getX(), body.getBottom());
            for (int half = 0; half < 2; ++half)
            {
                juce::Graphics::ScopedSaveState save (g);
                g.reduceClipRegion (half == 0 ? upper : lower);
                const bool light = (half == 0) != pressed;
                strokes ([&] (float share)
                {
                    g.setColour (light ? juce::Colours::white.withAlpha (op * share) : juce::Colours::black.withAlpha (op * share * 0.55f));
                });
            }
            break;
        }
        case 4: // hundido: sombra por dentro de todo el borde, más honda arriba
            strokes ([&] (float share)
            {
                g.setGradientFill (vertical (body, juce::Colours::black.withAlpha (op * share * 0.75f),
                                             juce::Colours::black.withAlpha (op * share * 0.25f)));
            });
            break;
        default: break;
    }
}

void rubberShape (juce::Graphics& g, const juce::Path& shape, juce::Rectangle<float> body, float radius,
                  juce::Colour fill, bool pressed, bool hover)
{
    const float d = currentShape.depth * ck();
    // Volumen
    const auto base = hover && ! pressed ? fill.brighter (0.08f) : fill;
    // Pulsado (o seleccionado en la paleta): el mismo tipo de volumen, pero hundido (al revés)
    switch (currentShape.volumeStyle)
    {
        case 1: // cojín: abombado, con el centro (un poco arriba) más claro y los bordes más oscuros
            g.setGradientFill (pressed
                ? juce::ColourGradient (base.darker (0.18f * d), body.getCentreX(), body.getY() + body.getHeight() * 0.38f,
                                        base.brighter (0.06f * d), body.getX(), body.getBottom(), true)
                : juce::ColourGradient (base.brighter (0.22f * d), body.getCentreX(), body.getY() + body.getHeight() * 0.38f,
                                        base.darker (0.22f * d), body.getX(), body.getBottom(), true));
            break;
        case 2: // cóncavo: más oscuro arriba y más claro abajo (como una cubeta); pulsado, más hondo
            g.setGradientFill (pressed ? vertical (body, base.darker (0.26f * d), base.brighter (0.04f * d))
                                       : vertical (body, base.darker (0.16f * d), base.brighter (0.14f * d)));
            break;
        case 3: // bisel: plano; los bordes se dibujan después
            g.setColour (pressed ? base.darker (0.15f * d) : base);
            break;
        default: // degradado: más claro arriba, más oscuro abajo; pulsado, al revés
            g.setGradientFill (pressed ? vertical (body, base.darker (0.20f * d), base.darker (0.02f))
                                       : vertical (body, base.brighter (0.18f * d), base.darker (0.16f * d)));
            break;
    }
    g.fillPath (shape);
    // Todo lo de encima (bisel, brillo, sombra de dentro), recortado a la forma una sola vez:
    // recortar con una forma es caro (sobre todo con la tarjeta gráfica, en Windows)
    {
    juce::Graphics::ScopedSaveState clipToShape (g);
    g.reduceClipRegion (shape);
    if (currentShape.volumeStyle == 3 && currentShape.bevelOpacity > 0.005f)
    {
        // Bisel: luz en el borde de arriba e izquierda, sombra en el de abajo y derecha. Su grosor y su
        // opacidad son del tema (no del volumen ni del contraste); con degradado, la línea es fuerte en
        // el borde y se desvanece hacia dentro (varias capas, cada una más estrecha que la anterior)
        juce::Graphics::ScopedSaveState save (g);
        const float w = juce::jlimit (0.5f, 6.0f, currentShape.bevelWidth);
        const float fade = juce::jlimit (0.0f, 1.0f, currentShape.bevelFade);
        const int layers = fade > 0.01f ? juce::jlimit (2, 6, juce::roundToInt (w * 2.0f)) : 1;
        const float litA = ca (juce::jmin (1.0f, currentShape.bevelOpacity)), darkA = ca (juce::jmin (1.0f, currentShape.bevelOpacity * 0.5f));
        for (int k = 0; k < layers; ++k)
        {
            // Capa k: de 0 a w·(k+1)/layers; la más ancha lleva lo que no es degradado
            const float t = w * (float) (k + 1) / (float) layers;
            const float share = fade / (float) layers + (k == layers - 1 ? 1.0f - fade : 0.0f);
            juce::Path rim (shape);
            rim.setUsingNonZeroWinding (false);
            juce::Path litEdge (rim), darkEdge (rim);
            juce::Path lit (shape), dark (shape);
            lit.applyTransform (juce::AffineTransform::translation (t, t));
            dark.applyTransform (juce::AffineTransform::translation (-t, -t));
            litEdge.addPath (lit);
            darkEdge.addPath (dark);
            // Pulsado: la sombra arriba a la izquierda y la luz abajo a la derecha (hundido)
            g.setColour (pressed ? juce::Colours::black.withAlpha (darkA * share * 1.1f) : juce::Colours::white.withAlpha (litA * share));
            g.fillPath (litEdge);
            g.setColour (pressed ? juce::Colours::white.withAlpha (litA * share * 0.7f) : juce::Colours::black.withAlpha (darkA * share));
            g.fillPath (darkEdge);
        }
    }

    // Textura de la superficie (encima del color, debajo del brillo)
    if (currentShape.texture > 0 && currentShape.textureAmount > 0.01f)
    {
        juce::Graphics::ScopedSaveState clip (g);
        g.reduceClipRegion (shape);
        drawTexture (g, shape.getBounds(), shapeTexture());
    }

    if (pressed)
    {
        // Hundido: sombra interior arriba
        juce::Graphics::ScopedSaveState save (g);
        g.setGradientFill (vertical (body.withHeight (body.getHeight() * 0.45f), juce::Colours::black.withAlpha (ca (0.22f)),
                                     juce::Colours::transparentBlack));
        g.fillRect (body);
    }
    else
    {
        const float strength = hover ? 0.62f : 0.50f;
        const float glossAlpha = ca (juce::jlimit (0.0f, 1.0f, strength * currentShape.gloss * 2.0f));
        // El reflejo, del tamaño de la pieza; o del de una parte de ella (la pestaña de una pestaña con su página)
        const auto gb = glossBody.isEmpty() ? body : glossBody;
        // Esa parte no tiene borde abajo: sigue en la página. Ningún brillo puede acabar ahí en seco
        const bool open = ! glossTail.isEmpty();
        switch (currentShape.glossStyle)
        {
            case 1: // reflejo en diagonal: una banda de luz que cruza de arriba a la izquierda
            {
                juce::Graphics::ScopedSaveState save (g);
                        juce::ColourGradient grad (shine (glossAlpha * 0.9f), gb.getX(), gb.getY(),
                                           shine (0.0f), gb.getCentreX(), gb.getCentreY(), false);
                const float h = currentShape.hardness;
                if (h > 0.01f)
                    grad.addColour (juce::jlimit (0.05, 0.95, 0.55 + 0.4 * h), shine (glossAlpha * 0.5f * h));
                g.setGradientFill (grad);
                if (! glossTail.isEmpty())
                {
                    // Una pieza mayor que su reflejo (la pestaña con su página): el reflejo, del tamaño de
                    // la pestaña, y por debajo sigue un poco hacia la página, desvaneciéndose. Por fuera de la
                    // pestaña (a su izquierda) también se desvanece, en vez de cortarse en una raya
                    const float k = 0.35f;
                    const juce::Point<float> a (gb.getX(), gb.getY()), b (gb.getCentreX(), gb.getCentreY());
                    juce::ColourGradient soft (shine (0.0f), a - (b - a) * k,
                                               shine (0.0f), b, false);
                    soft.addColour (k / (1.0f + k), shine (glossAlpha * 0.9f));
                    if (h > 0.01f)
                        soft.addColour ((k + juce::jlimit (0.05f, 0.95f, 0.55f + 0.4f * h)) / (1.0f + k),
                                        shine (glossAlpha * 0.5f * h));
                    g.setGradientFill (soft);
                    g.fillRect (gb.withBottom (glossTail.getY()));
                    const auto wideTail = glossTail.withLeft (glossTail.getX() - glossTail.getWidth());
                    const int slices = juce::jmax (12, (int) std::ceil (glossTail.getHeight())); // de píxel en píxel: sin escalones
                    for (int i = 0; i < slices; ++i)
                    {
                        const auto slice = wideTail.withY (wideTail.getY() + wideTail.getHeight() * (float) i / slices)
                                                   .withHeight (wideTail.getHeight() / slices + 0.5f);
                        g.setOpacity (1.0f - ((float) i + 0.5f) / slices);
                        g.fillRect (slice);
                    }
                    break;
                }
                g.fillRect (gb);
                break;
            }
            case 2: // punto de luz: un reflejo redondo arriba a la izquierda
            {
                juce::Graphics::ScopedSaveState save (g);
                        // Un óvalo con las proporciones de la pieza: en un botón ancho, ancho (antes era un círculo
                // del tamaño del lado corto, y en los botones de texto quedaba diminuto)
                const float size = 0.55f * juce::jlimit (0.2f, 3.0f, currentShape.spotSize);
                const float rx = gb.getWidth() * size, ry = gb.getHeight() * size;
                // Anclaje en una rejilla de 3 x 3 y desplazamiento a partir de ahí
                static const float place[] = { 0.28f, 0.5f, 0.72f };
                const int anchor = juce::jlimit (0, 8, currentShape.spotAnchor);
                const juce::Point<float> c (gb.getX() + gb.getWidth() * (place[anchor % 3] + currentShape.spotX * 0.5f),
                                            gb.getY() + gb.getHeight() * (place[anchor / 3] + currentShape.spotY * 0.5f));
                if (rx < 0.5f || ry < 0.5f)
                    break;
                // El degradado es redondo: se dibuja un círculo de radio ry, estirado en horizontal
                g.addTransform (juce::AffineTransform::scale (rx / ry, 1.0f, c.x, c.y));
                juce::ColourGradient grad (shine (glossAlpha), c.x, c.y,
                                           shine (0.0f), c.x + ry, c.y, true);
                const float h = currentShape.hardness;
                if (h > 0.01f)
                    grad.addColour (juce::jlimit (0.05, 0.95, 0.35 + 0.5 * h), shine (glossAlpha * 0.6f));
                g.setGradientFill (grad);
                g.fillEllipse (juce::Rectangle<float> (ry * 2.0f, ry * 2.0f).withCentre (c));
                break;
            }
            case 3: // línea de luz justo por dentro del borde de arriba
            {
                juce::Graphics::ScopedSaveState save (g);
                        // Dureza: blanda = una franja más ancha que se desvanece hacia abajo; dura = una línea fina y nítida.
                // La franja no pasa de unos pocos píxeles aunque la pieza sea alta (franjas del mezclador),
                // y va de lado a lado: la recorta la propia forma, así sigue sus esquinas
                const float h = currentShape.hardness;
                const float cap = 4.0f + 12.0f * (1.0f - h);
                auto line = gb.reduced (juce::jmax (0.5f, radius * 0.6f * h), 0.0f)
                                .withHeight (juce::jlimit (1.5f, juce::jmax (1.5f, cap), gb.getHeight() * (0.20f - 0.12f * h)))
                                .translated (0.0f, 1.0f);
                g.setGradientFill (vertical (line, shine (glossAlpha),
                                             shine (glossAlpha * 0.9f * h)));
                if (h > 0.5f)
                    g.fillRoundedRectangle (line, line.getHeight() * 0.5f);
                else
                    g.fillRect (line);
                break;
            }
            case 4: break; // nieve: al final, que asoma un poco por encima de la pieza
            case 5: // cristal: la mitad de arriba clara, con el borde de abajo curvo (como un cristal abombado)
            {
                juce::Graphics::ScopedSaveState save (g);
                const float h = currentShape.hardness;
                const float edge = gb.getY() + gb.getHeight() * 0.42f, sag = gb.getHeight() * 0.16f;
                juce::Path glass;
                glass.startNewSubPath (gb.getX(), gb.getY());
                glass.lineTo (gb.getRight(), gb.getY());
                glass.lineTo (gb.getRight(), edge);
                glass.quadraticTo (gb.getCentreX(), edge + sag * 2.0f, gb.getX(), edge);
                glass.closeSubPath();
                g.setGradientFill (vertical (gb.withBottom (edge + sag), shine (glossAlpha * 0.95f),
                                             shine (glossAlpha * (0.18f + 0.55f * h))));
                g.fillPath (glass);
                break;
            }
            case 6: // satinado: una banda ancha y suave a media altura, como un cilindro de metal
            {
                juce::Graphics::ScopedSaveState save (g);
                const double centre = 0.36, half = 0.30 - 0.18 * (double) currentShape.hardness;
                juce::ColourGradient grad (juce::Colours::black.withAlpha (ca (0.10f)), 0.0f, gb.getY(),
                                           juce::Colours::black.withAlpha (open ? 0.0f : ca (0.12f)), 0.0f, gb.getBottom(), false);
                grad.addColour (juce::jmax (0.02, centre - half), shine (0.0f));
                grad.addColour (centre, shine (glossAlpha * 0.85f));
                grad.addColour (juce::jmin (0.98, centre + half), shine (0.0f));
                g.setGradientFill (grad);
                g.fillRect (gb);
                break;
            }
            case 7: // doble: franja arriba y, abajo, la luz que rebota en el borde
            {
                juce::Graphics::ScopedSaveState save (g);
                const float inset = juce::jmin (3.0f, gb.getWidth() * 0.1f);
                auto top = gb.reduced (inset, 1.0f).withHeight (gb.getHeight() * 0.42f);
                juce::Path sheen;
                sheen.addRoundedRectangle (top, juce::jmax (0.0f, radius - 1.5f));
                g.setGradientFill (sheenGradient (top, strength));
                g.fillPath (sheen);
                // (el rebote, en el borde de abajo de la pieza entera: el de la página, no en la unión con su pestaña)
                const auto low = (open ? body : gb).withTop ((open ? body : gb).getBottom() - juce::jmax (3.0f, gb.getHeight() * 0.22f));
                g.setGradientFill (vertical (low, shine (0.0f),
                                             shine (glossAlpha * (0.45f + 0.4f * currentShape.hardness))));
                g.fillRect (low);
                break;
            }
            case 8: // destellos: dos rayas de luz en diagonal, como en un cristal
            {
                juce::Graphics::ScopedSaveState save (g);
                const float h = currentShape.hardness, lean = gb.getHeight() * 0.9f;
                auto streak = [&] (float x, float width, float alpha)
                {
                    juce::Path p;
                    p.startNewSubPath (x + lean, gb.getY());
                    p.lineTo (x + lean + width, gb.getY());
                    p.lineTo (x + width, gb.getBottom());
                    p.lineTo (x, gb.getBottom());
                    p.closeSubPath();
                    // (blanda: se desvanece hacia abajo; dura: igual de viva de arriba abajo)
                    g.setGradientFill (vertical (gb, shine (alpha), shine (open ? 0.0f : alpha * (0.15f + 0.85f * h))));
                    g.fillPath (p);
                };
                const float wide = juce::jmax (3.0f, juce::jmin (gb.getWidth() * 0.16f, gb.getHeight() * 0.9f));
                const float x = gb.getX() + gb.getWidth() * 0.10f;
                streak (x, wide, glossAlpha * 0.75f);
                streak (x + wide * 1.5f, wide * 0.35f, glossAlpha * 0.55f);
                break;
            }
            default:
            {
                // Brillo de goma: franja suave en la mitad de arriba
                juce::Graphics::ScopedSaveState save (g);
                        juce::Path sheen;
                // Mismo margen en todos los botones, sean anchos o estrechos
                const float inset = juce::jmin (3.0f, gb.getWidth() * 0.1f);
                auto top = gb.reduced (inset, 1.0f).withHeight (gb.getHeight() * 0.46f);
                sheen.addRoundedRectangle (top, juce::jmax (0.0f, radius - 1.5f));
                g.setGradientFill (sheenGradient (top, strength));
                g.fillPath (sheen);
                break;
            }
        }
        // Rebote de luz abajo (con el brillo doble, ahí va su luz)
        if (currentShape.glossStyle != 7)
        {
            juce::Graphics::ScopedSaveState save (g);
            auto bottom = body.withTrimmedTop (body.getHeight() * 0.75f);
            g.setGradientFill (vertical (bottom, juce::Colours::transparentBlack, juce::Colours::black.withAlpha (ca (0.10f))));
            g.fillRect (bottom);
        }
    }
    if (currentShape.edgeStyle != 0 && currentShape.bevelOpacity > 0.005f)
        drawEdge (g, shape, body, pressed);
    }
    // (pulsada, se le ha caído)
    if (currentShape.glossStyle == 4 && ! pressed)
        drawSnow (g, shape, glossBody.isEmpty() ? body : glossBody, 1.0f);
}

juce::Rectangle<float> rubber (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour fill, float radius, bool pressed, bool hover,
                               bool joined = false)
{
    // Sitio alrededor para la sombra: siempre el mismo (la cantidad de sombra del tema cambia lo
    // oscura que es, no el tamaño de la pieza). Pegados unos a otros (botonera de arriba), solo
    // arriba y abajo: a los lados toca el vecino
    const int room = 2;
    auto body = (joined ? r.reduced (0.0f, (float) room) : r.reduced ((float) room)).withTrimmedBottom (1.0f);
    if (pressed)
        body = body.translated (0.0f, 1.0f);
    radius = juce::jmin (rounded (radius), body.getHeight() * 0.5f, body.getWidth() * 0.5f);
    juce::Path shape;
    shape.addRoundedRectangle (body, radius);

    if (! pressed)
    {
        // La sombra que lo separa del fondo (abajo hay 1 px más) y la de contacto, de una vez
        cachedShadows (g, shape, { shadowWithin (0.38f, room + 1, { 0, 1 }), shadowWithin (0.18f, 1, { 0, 1 }) });
    }
    else
        softShadowWithin (g, shape, 0.18f, room - 1, { 0, 0 });

    rubberShape (g, shape, body, radius, fill, pressed, hover);
    return body;
}
} // namespace

float rounded (float r) { return juce::jmax (0.0f, r * currentShape.roundness); }

//==============================================================================
namespace
{
const Tint neutralTint;
const Tint* activeTint = &neutralTint;

void hsbTint (const Tint& t, float& r, float& g, float& b) noexcept
{
    const float sat = juce::jlimit (0.0f, 1.0f, t.sat), bri = juce::jlimit (-1.0f, 1.0f, t.bri);
    const float mx = juce::jmax (r, g, b), mn = juce::jmin (r, g, b);
    const float origSat = mx > 0.0f ? (mx - mn) / mx : 0.0f;
    // Brillo
    if (bri >= 0.0f) { r += (1.0f - r) * bri; g += (1.0f - g) * bri; b += (1.0f - b) * bri; }
    else             { r *= 1.0f + bri; g *= 1.0f + bri; b *= 1.0f + bri; }
    if (sat <= 0.0f)
        return;
    // Color: los grises lo toman (lo que ya tiene color, casi no cambia)
    const auto hc = juce::Colour::fromHSV (std::fmod (t.hue / 360.0f + 1.0f, 1.0f), 1.0f, 1.0f, 1.0f);
    const float hr = hc.getFloatRed(), hg = hc.getFloatGreen(), hb = hc.getFloatBlue();
    const float hl = 0.299f * hr + 0.587f * hg + 0.114f * hb;
    const float l = 0.299f * r + 0.587f * g + 0.114f * b;
    const float room = 2.0f * juce::jmin (l, 1.0f - l);
    const float tr = l + sat * (hr - hl) * room, tg = l + sat * (hg - hl) * room, tb = l + sat * (hb - hl) * room;
    const float w = (1.0f - origSat) * (1.0f - origSat);
    r = juce::jlimit (0.0f, 1.0f, r + (tr - r) * w);
    g = juce::jlimit (0.0f, 1.0f, g + (tg - g) * w);
    b = juce::jlimit (0.0f, 1.0f, b + (tb - b) * w);
}

float luminance (juce::Colour c) noexcept
{
    return 0.299f * c.getFloatRed() + 0.587f * c.getFloatGreen() + 0.114f * c.getFloatBlue();
}
} // namespace

juce::Colour Tint::applyHsb (juce::Colour c) const noexcept
{
    if (sat < 0.005f && std::abs (bri) < 0.005f)
        return c;
    float r = c.getFloatRed(), g = c.getFloatGreen(), b = c.getFloatBlue();
    hsbTint (*this, r, g, b);
    return juce::Colour::fromFloatRGBA (r, g, b, c.getFloatAlpha());
}

const char* blendName (Blend b)
{
    switch (b)
    {
        case Blend::Normal:     return "Normal (mezclar)";
        case Blend::Multiply:   return "Multiplicar";
        case Blend::Screen:     return "Trama";
        case Blend::Overlay:    return "Superponer";
        case Blend::SoftLight:  return "Luz suave";
        case Blend::Add:        return "Sumar";
        case Blend::Subtract:   return "Restar";
        case Blend::Difference: return "Diferencia";
        case Blend::Darken:     return "Oscurecer";
        case Blend::Lighten:    return "Aclarar";
        case Blend::Colour:     return "Color";
        case Blend::Hue:        return "Tono";
        case Blend::Luminosity: return "Luminosidad";
        default:                return "";
    }
}

juce::Colour blend (juce::Colour base, juce::Colour top, Blend mode, float amount) noexcept
{
    amount = juce::jlimit (0.0f, 1.0f, amount);
    if (amount <= 0.0f || top.isTransparent())
        return base;
    const float b[3] = { base.getFloatRed(), base.getFloatGreen(), base.getFloatBlue() };
    const float t[3] = { top.getFloatRed(), top.getFloatGreen(), top.getFloatBlue() };
    float r[3];
    auto lum = [] (float x, float y, float z) { return 0.3f * x + 0.59f * y + 0.11f * z; };
    if (mode == Blend::Colour || mode == Blend::Hue || mode == Blend::Luminosity)
    {
        // Componentes de tono / saturación / brillo, en HSB
        float bh, bs, bv, th, ts, tv;
        base.getHSB (bh, bs, bv);
        top.getHSB (th, ts, tv);
        juce::Colour c;
        if (mode == Blend::Colour)    c = juce::Colour::fromHSV (th, ts, bv, 1.0f);
        else if (mode == Blend::Hue)  c = juce::Colour::fromHSV (th, bs, bv, 1.0f);
        else
        {
            // Luminosidad: la luz de la capa con el color del fondo
            const float d = lum (t[0], t[1], t[2]) - lum (b[0], b[1], b[2]);
            c = juce::Colour::fromFloatRGBA (juce::jlimit (0.0f, 1.0f, b[0] + d), juce::jlimit (0.0f, 1.0f, b[1] + d),
                                             juce::jlimit (0.0f, 1.0f, b[2] + d), 1.0f);
        }
        r[0] = c.getFloatRed(); r[1] = c.getFloatGreen(); r[2] = c.getFloatBlue();
    }
    else
    {
        for (int i = 0; i < 3; ++i)
        {
            const float x = b[i], y = t[i];
            float v = y;
            switch (mode)
            {
                case Blend::Multiply:   v = x * y; break;
                case Blend::Screen:     v = 1.0f - (1.0f - x) * (1.0f - y); break;
                case Blend::Overlay:    v = x < 0.5f ? 2.0f * x * y : 1.0f - 2.0f * (1.0f - x) * (1.0f - y); break;
                case Blend::SoftLight:  v = (1.0f - 2.0f * y) * x * x + 2.0f * y * x; break;
                case Blend::Add:        v = x + y; break;
                case Blend::Subtract:   v = x - y; break;
                case Blend::Difference: v = std::abs (x - y); break;
                case Blend::Darken:     v = std::min (x, y); break;
                case Blend::Lighten:    v = std::max (x, y); break;
                default:                v = y; break;
            }
            r[i] = juce::jlimit (0.0f, 1.0f, v);
        }
    }
    return juce::Colour::fromFloatRGBA (b[0] + (r[0] - b[0]) * amount, b[1] + (r[1] - b[1]) * amount,
                                        b[2] + (r[2] - b[2]) * amount, base.getFloatAlpha());
}

juce::Colour Tint::apply (juce::Colour c) const noexcept
{
    if (hasOver())
    {
        Tint plain = *this;
        plain.overAmount = 0.0f;
        return blend (plain.apply (c), over, overMode, overAmount);
    }
    const auto t = applyHsb (c);
    if (std::abs (con) < 0.005f)
        return t;
    // Contraste: alejar (o acercar) del fondo base de la zona
    const auto pivot = applyHsb (face);
    const float k = contrastFactor();
    auto stretch = [k] (float v, float p) { return juce::jlimit (0.0f, 1.0f, p + (v - p) * k); };
    return juce::Colour::fromFloatRGBA (stretch (t.getFloatRed(), pivot.getFloatRed()), stretch (t.getFloatGreen(), pivot.getFloatGreen()),
                                        stretch (t.getFloatBlue(), pivot.getFloatBlue()), c.getFloatAlpha());
}

bool Tint::darkBackground() const noexcept
{
    return luminance (hasOver() ? apply (face) : applyHsb (face)) < 0.5f;
}

juce::Colour Tint::ink (juce::Colour normal) const noexcept
{
    if (! darkBackground())
        return normal;
    return normal.withBrightness (juce::jlimit (0.0f, 1.0f, 0.95f - normal.getBrightness() * 0.8f));
}

TintScope::TintScope (const juce::Component& c) : previous (activeTint), previousSnow (snowSeed)
{
    if (currentShape.glossStyle == 4 || currentShape.texture == Shape::firstSnow || currentShape.texture == Shape::firstSnow + 2)
    {
        snowSeed = 1;
        for (auto* p = &c; p->getParentComponent() != nullptr; p = p->getParentComponent())
            snowSeed = snowSeed * 131u + (uint32_t) p->getParentComponent()->getIndexOfChildComponent (p) + 7u;
    }

    if (auto* look = dynamic_cast<const TintedLook*> (&c.getLookAndFeel()))
        activeTint = &look->tint;
    else
        activeTint = &neutralTint;

    // Una capa de color propia (franja de una pista en el mezclador) en el componente o en sus padres
    for (auto* p = &c; p != nullptr; p = p->getParentComponent())
    {
        const auto& props = p->getProperties();
        if (const auto* v = props.getVarPointer ("tintOver"))
        {
            local = *activeTint;
            // El tono, de la pista; saturación, brillo y contraste, del tema
            const auto& look = mixerTrackLook();
            local.over = look.adjust (juce::Colour ((juce::uint32) (juce::int64) *v), luminance (activeTint->applyHsb (face)));
            if (! look.keepCon)
                local.con = juce::jlimit (-1.0f, 1.0f, local.con + look.con);
            local.overMode = (Blend) (int) props.getWithDefault ("tintOverMode", 0);
            local.overAmount = (float) (double) props.getWithDefault ("tintOverAmount", 0.0);
            activeTint = &local;
            break;
        }
    }
}

TintScope::TintScope (const Tint& t) : previous (activeTint), previousSnow (snowSeed) { activeTint = &t; }
TintScope::~TintScope() { activeTint = previous; snowSeed = previousSnow; }
const Tint& currentTint() { return *activeTint; }

juce::Colour TrackLook::adjust (juce::Colour c, float themeLuminance) const noexcept
{
    if (! keepBri)
        return adjust (c);
    // El tono y la saturación de la pista, con la luminosidad del fondo del tema:
    // desde el color puro, hacia el negro o hacia el blanco hasta igualarla
    float h, s, v;
    c.getHSB (h, s, v);
    const auto pure = juce::Colour::fromHSV (h, juce::jlimit (0.0f, 1.0f, s * sat), 1.0f, c.getFloatAlpha());
    auto at = [&pure] (float t) { return t < 0.0f ? pure.interpolatedWith (juce::Colours::black, -t) : pure.interpolatedWith (juce::Colours::white, t); };
    float lo = -1.0f, hi = 1.0f;
    for (int i = 0; i < 18; ++i)
    {
        const float mid = 0.5f * (lo + hi);
        (luminance (at (mid)) < themeLuminance ? lo : hi) = mid;
    }
    return at (0.5f * (lo + hi));
}

namespace { TrackLook mixerLook; }
void setMixerTrackLook (const TrackLook& l) { mixerLook = l; }
const TrackLook& mixerTrackLook() { return mixerLook; }

bool relief() { return reliefOn; }

namespace { juce::Colour selectionAccent { 0xff000080 }, activeAccent { 0xff00e0e8 }; }
void setAccents (juce::Colour selection, juce::Colour active) { selectionAccent = selection; activeAccent = active; }
juce::Colour selectionColour() { return selectionAccent; }

namespace { LockGlow currentLockGlow; }
void setLockGlow (const LockGlow& l) { currentLockGlow = l; }

float lockSheenProgress (juce::uint32 ms)
{
    // Como el reflejo de vidrio de referencia: cada 4 s, una pasada de 0,9 s, con la curva
    // «0.4 0 0.2 1» (arranca suave y frena al final); el resto, quieto fuera de la vista
    constexpr juce::uint32 cycle = 4000, sweep = 900;
    const auto t = ms % cycle;
    if (t >= sweep)
        return -1.0f;
    const float x = (float) t / (float) sweep;
    // Bézier cúbica (0,0) (0.4,0) (0.2,1) (1,1): se busca el u con x(u) = x y se da y(u)
    auto bx = [] (float u) { const float v = 1.0f - u; return 3.0f * v * v * u * 0.4f + 3.0f * v * u * u * 0.2f + u * u * u; };
    auto by = [] (float u) { const float v = 1.0f - u; return 3.0f * v * u * u + u * u * u; };
    float lo = 0.0f, hi = 1.0f;
    for (int i = 0; i < 24; ++i)
    {
        const float mid = 0.5f * (lo + hi);
        (bx (mid) < x ? lo : hi) = mid;
    }
    return by (0.5f * (lo + hi));
}

namespace { float lockSheenSlant (juce::Rectangle<float> area) { return 0.327f * area.getHeight(); } }
juce::Rectangle<float> lockSheenBounds (juce::Rectangle<float> area, float progress)
{
    if (progress < 0.0f)
        return {};
    // El ancho, el de la parte que se veía del haz difuminado de antes (el 40 % de 0,225)
    const float total = juce::jmax (10.0f, 0.09f * area.getWidth()) + lockSheenSlant (area);
    return area.withX (area.getX() + juce::jmap (progress, -total, area.getWidth())).withWidth (total);
}

void drawLockSheen (juce::Graphics& g, juce::Rectangle<float> area, float progress) { drawLockSheen (g, area, progress, currentLockGlow); }

void drawLockSheen (juce::Graphics& g, juce::Rectangle<float> area, float progress, const LockGlow& look)
{
    if (area.isEmpty())
        return;
    juce::Graphics::ScopedSaveState save (g);
    g.reduceClipRegion (area.getSmallestIntegerContainer());
    const auto c = look.colour;
    const float alpha = juce::jlimit (0.0f, 1.0f, look.opacity * (1.0f + 0.7f * juce::jmin (0.0f, look.contrast)));
    // Un filo de vidrio arriba
    g.setGradientFill (juce::ColourGradient (c.withAlpha (juce::jmin (1.0f, alpha * 0.72f)), 0.0f, area.getY(), c.withAlpha (0.0f), 0.0f, area.getY() + 2.0f, false));
    g.fillRect (area.withHeight (2.0f));
    if (progress < 0.0f)
        return;
    // El haz inclinado, de un solo tono y con los bordes nítidos
    const auto b = lockSheenBounds (area, progress);
    const float slant = lockSheenSlant (area);
    juce::Path p;
    p.startNewSubPath (b.getX() + slant, b.getY());
    p.lineTo (b.getRight(), b.getY());
    p.lineTo (b.getRight() - slant, b.getBottom());
    p.lineTo (b.getX(), b.getBottom());
    p.closeSubPath();
    g.setColour (c.withAlpha (alpha));
    g.fillPath (p);
    if (look.contrast > 0.0f)
    {
        // El canto de delante, encendido, y el de detrás, en sombra (dentro del haz: sin salirse de lo que se repinta)
        const float w = juce::jmin (3.0f, (b.getWidth() - slant) * 0.25f), strength = look.contrast * juce::jmin (1.0f, alpha * 2.0f);
        auto edge = [&] (float x)
        {
            juce::Path e;
            e.startNewSubPath (x + slant, b.getY());
            e.lineTo (x + slant + w, b.getY());
            e.lineTo (x + w, b.getBottom());
            e.lineTo (x, b.getBottom());
            e.closeSubPath();
            return e;
        };
        g.setColour (juce::Colours::white.withAlpha (strength));
        g.fillPath (edge (b.getRight() - slant - w));
        g.setColour (juce::Colours::black.withAlpha (strength * 0.7f));
        g.fillPath (edge (b.getX()));
    }
}
juce::Colour activeColour() { return activeAccent; }
juce::Colour markColour()
{
    return selectionAccent == juce::Colour (0xff000080) ? juce::Colour (0xff1c3f8c) : activeAccent;
}

juce::Colour readable (juce::Colour text, juce::Colour background)
{
    // Contraste como en las pautas de accesibilidad (luminancia relativa, con la curva de sRGB)
    auto lin = [] (float c) { return c <= 0.04045f ? c / 12.92f : std::pow ((c + 0.055f) / 1.055f, 2.4f); };
    auto lum = [&] (juce::Colour c) { return 0.2126f * lin (c.getFloatRed()) + 0.7152f * lin (c.getFloatGreen()) + 0.0722f * lin (c.getFloatBlue()); };
    const auto bgOpaque = background.withAlpha (1.0f);
    const float lb = lum (bgOpaque);
    const float lt = lum (text.withAlpha (1.0f));
    const float ratio = (juce::jmax (lb, lt) + 0.05f) / (juce::jmin (lb, lt) + 0.05f);
    if (ratio >= 3.2f)
        return text;
    const float withBlack = (lb + 0.05f) / 0.05f, withWhite = 1.05f / (lb + 0.05f);
    return (withBlack >= withWhite ? juce::Colour (0xff101010) : juce::Colour (0xfff4f4f4)).withAlpha (text.getAlpha());
}

namespace { Tint windowTintValue, fieldTintValue; }
void setFieldTint (const Tint& t) { fieldTintValue = t; }
const Tint& fieldTint() { return fieldTintValue; }
juce::Colour field() { return fieldTintValue.apply (juce::Colours::white); }
juce::Colour onField (juce::Colour c) { return fieldTintValue.isNeutral() ? c : fieldTintValue.apply (c); }
juce::Colour fieldInk (juce::Colour normal)
{
    // Sobre un campo oscuro, el texto en claro (como en las zonas); sobre uno claro, como es
    if (fieldTintValue.isNeutral() || field().getPerceivedBrightness() >= 0.5f)
        return normal;
    return normal.withBrightness (juce::jlimit (0.0f, 1.0f, 0.95f - normal.getBrightness() * 0.8f));
}
void markField (juce::Component& c) { c.getProperties().set ("campo", true); }
bool overField (const juce::Component& c)
{
    for (auto* p = &c; p != nullptr; p = p->getParentComponent())
        if (dynamic_cast<const juce::ListBox*> (p) != nullptr || p->getProperties().contains ("campo"))
            return true;
    return false;
}
void setWindowTint (const Tint& t) { windowTintValue = t; }
const Tint& windowTint() { return windowTintValue; }
juce::Colour windowFace() { return windowTintValue.apply (face); }
juce::Colour windowBackground()
{
    // (254: para el sistema es una ventana con transparencia, y así sus esquinas pueden ser redondas)
    return relief() || windowRadius() >= 0.5f ? windowFace().withAlpha ((juce::uint8) 254) : windowFace();
}

float windowRadius() { return rounded (6.0f); }

namespace
{
juce::Image customTexture, customTextureInverted;
int customTextureVersion = 0;

juce::Image invertedTexture (const juce::Image& src)
{
    // El blanco (aclara) pasa a negro (oscurece) y al revés, con la misma opacidad
    juce::Image out (juce::Image::ARGB, src.getWidth(), src.getHeight(), true);
    for (int y = 0; y < src.getHeight(); ++y)
        for (int x = 0; x < src.getWidth(); ++x)
        {
            const auto c = src.getPixelAt (x, y);
            out.setPixelAt (x, y, (c.getBrightness() > 0.5f ? juce::Colours::black : juce::Colours::white).withAlpha (c.getAlpha()));
        }
    return out;
}
} // namespace

void setCustomTexture (const juce::Image& source)
{
    customTexture = {};
    customTextureInverted = {};
    ++customTextureVersion;
    if (! source.isValid())
        return;
    // A lo sumo 256 de lado (se repite como mosaico); por su luz: lo más claro que la media aclara
    auto img = source;
    const int longest = juce::jmax (img.getWidth(), img.getHeight());
    if (longest > 256)
        img = img.rescaled (juce::jmax (1, img.getWidth() * 256 / longest), juce::jmax (1, img.getHeight() * 256 / longest),
                            juce::Graphics::highResamplingQuality);
    double sum = 0.0;
    for (int y = 0; y < img.getHeight(); ++y)
        for (int x = 0; x < img.getWidth(); ++x)
            sum += img.getPixelAt (x, y).getPerceivedBrightness();
    const float mean = (float) (sum / juce::jmax (1, img.getWidth() * img.getHeight()));
    juce::Image out (juce::Image::ARGB, img.getWidth(), img.getHeight(), true);
    for (int y = 0; y < img.getHeight(); ++y)
        for (int x = 0; x < img.getWidth(); ++x)
        {
            const float d = img.getPixelAt (x, y).getPerceivedBrightness() - mean;
            out.setPixelAt (x, y, (d > 0.0f ? juce::Colours::white : juce::Colours::black).withAlpha (juce::jlimit (0.0f, 1.0f, std::abs (d) * 1.6f)));
        }
    customTexture = out;
}

const juce::Image& textureImage (int kind, bool invert)
{
    if (kind == Shape::customTexture)
    {
        if (! invert || ! customTexture.isValid())
            return customTexture;
        if (! customTextureInverted.isValid())
            customTextureInverted = invertedTexture (customTexture);
        return customTextureInverted;
    }
    kind = juce::jlimit (0, Shape::customTexture - 1, kind);
    if (! invert)
        return textureImageCached (kind);
    static std::array<juce::Image, Shape::customTexture> inverted;
    auto& img = inverted[(size_t) kind];
    if (! img.isValid())
        img = invertedTexture (textureImageCached (kind));
    return img;
}

namespace
{
/** La textura partida en dos máscaras (lo que aclara y lo que oscurece), ya con su zoom: se repiten sin
    costura (al cambiar el tamaño se lee dando la vuelta por los bordes). */
struct TextureMasks { juce::Image light, dark; };

const TextureMasks& textureMasks (int kind, bool invert, float scale)
{
    static std::map<std::tuple<int, bool, int, int>, TextureMasks> cache;
    const int s100 = juce::roundToInt (juce::jlimit (0.25f, 4.0f, scale) * 100.0f);
    const auto key = std::make_tuple (kind, invert, s100, kind == Shape::customTexture ? customTextureVersion : 0);
    if (auto it = cache.find (key); it != cache.end())
        return it->second;
    if (cache.size() > 24)
        cache.clear();
    auto& out = cache[key];
    const auto& src = textureImage (kind, invert);
    if (! src.isValid())
        return out;
    const int sw = src.getWidth(), sh = src.getHeight();
    std::vector<float> L ((size_t) (sw * sh)), D ((size_t) (sw * sh));
    {
        const juce::Image::BitmapData bd (src, juce::Image::BitmapData::readOnly);
        for (int y = 0; y < sh; ++y)
            for (int x = 0; x < sw; ++x)
            {
                const auto c = bd.getPixelColour (x, y);
                const float a = c.getFloatAlpha();
                (c.getBrightness() > 0.5f ? L : D)[(size_t) (y * sw + x)] = a;
            }
    }
    const float s = (float) s100 / 100.0f;
    const int w = juce::jmax (4, juce::roundToInt ((float) sw * s)), h = juce::jmax (4, juce::roundToInt ((float) sh * s));
    const float fx = (float) sw / (float) w, fy = (float) sh / (float) h;
    const int ss = juce::jlimit (1, 4, (int) std::ceil (juce::jmax (fx, fy))); // al reducir: varias muestras por píxel
    auto sample = [sw, sh] (const std::vector<float>& m, float u, float v)
    {
        const float fu = std::floor (u), fv = std::floor (v);
        const int x0 = ((int) fu % sw + sw) % sw, y0 = ((int) fv % sh + sh) % sh;
        const int x1 = (x0 + 1) % sw, y1 = (y0 + 1) % sh;
        const float tx = u - fu, ty = v - fv;
        auto at = [&m, sw] (int x, int y) { return m[(size_t) (y * sw + x)]; };
        return (at (x0, y0) * (1 - tx) + at (x1, y0) * tx) * (1 - ty) + (at (x0, y1) * (1 - tx) + at (x1, y1) * tx) * ty;
    };
    out.light = juce::Image (juce::Image::SingleChannel, w, h, true);
    out.dark = juce::Image (juce::Image::SingleChannel, w, h, true);
    juce::Image::BitmapData lb (out.light, juce::Image::BitmapData::writeOnly), db (out.dark, juce::Image::BitmapData::writeOnly);
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x)
        {
            float l = 0, d = 0;
            for (int j = 0; j < ss; ++j)
                for (int i = 0; i < ss; ++i)
                {
                    const float u = ((float) x + ((float) i + 0.5f) / (float) ss) * fx - 0.5f;
                    const float v = ((float) y + ((float) j + 0.5f) / (float) ss) * fy - 0.5f;
                    l += sample (L, u, v);
                    d += sample (D, u, v);
                }
            const float n = (float) (ss * ss);
            *lb.getPixelPointer (x, y) = (juce::uint8) juce::jlimit (0, 255, juce::roundToInt (l / n * 255.0f));
            *db.getPixelPointer (x, y) = (juce::uint8) juce::jlimit (0, 255, juce::roundToInt (d / n * 255.0f));
        }
    return out;
}

/** Las dos máscaras juntas (oscurece, aclara, oscurece, aclara…), ya al tamaño real de los píxeles de la
    pantalla: así, al dibujar, solo hay que copiarlas en mosaico. */
struct PixelMasks { int w = 0, h = 0; std::vector<juce::uint8> da; };

const PixelMasks& pixelMasks (const TextureLook& t, float pixels)
{
    static std::map<std::tuple<int, bool, int, int, int>, PixelMasks> cache;
    const auto key = std::make_tuple (t.kind, t.invert, juce::roundToInt (juce::jlimit (0.25f, 4.0f, t.scale) * 100.0f),
                                      t.kind == Shape::customTexture ? customTextureVersion : 0, juce::roundToInt (pixels * 1000.0f));
    if (auto it = cache.find (key); it != cache.end())
        return it->second;
    if (cache.size() > 24)
        cache.clear();
    auto& out = cache[key];
    const auto& m = textureMasks (t.kind, t.invert, t.scale);
    if (! m.light.isValid())
        return out;
    const int sw = m.light.getWidth(), sh = m.light.getHeight();
    out.w = juce::jmax (1, juce::roundToInt ((float) sw * pixels));
    out.h = juce::jmax (1, juce::roundToInt ((float) sh * pixels));
    out.da.resize ((size_t) out.w * (size_t) out.h * 2);
    const juce::Image::BitmapData lb (m.light, juce::Image::BitmapData::readOnly), db (m.dark, juce::Image::BitmapData::readOnly);
    const float fx = (float) sw / (float) out.w, fy = (float) sh / (float) out.h;
    for (int y = 0; y < out.h; ++y)
        for (int x = 0; x < out.w; ++x)
        {
            const float u = ((float) x + 0.5f) * fx - 0.5f, v = ((float) y + 0.5f) * fy - 0.5f;
            const float fu = std::floor (u), fv = std::floor (v), tx = u - fu, ty = v - fv;
            const int x0 = ((int) fu + sw) % sw, y0 = ((int) fv + sh) % sh, x1 = (x0 + 1) % sw, y1 = (y0 + 1) % sh;
            auto mix = [&] (const juce::Image::BitmapData& b)
            {
                const float a = (float) *b.getPixelPointer (x0, y0) * (1 - tx) + (float) *b.getPixelPointer (x1, y0) * tx;
                const float c = (float) *b.getPixelPointer (x0, y1) * (1 - tx) + (float) *b.getPixelPointer (x1, y1) * tx;
                return (juce::uint8) juce::jlimit (0, 255, juce::roundToInt (a * (1 - ty) + c * ty));
            };
            auto* d = &out.da[((size_t) y * (size_t) out.w + (size_t) x) * 2];
            d[0] = mix (db);
            d[1] = mix (lb);
        }
    return out;
}

/** Los copos de nieve que no son un estampado: esparcidos uno a uno (sitio, giro y tamaño al azar, sin pisarse) en
    una superficie grande, ya al tamaño de los píxeles de la pantalla. Se hace una vez y se guarda; después se dibuja
    como cualquier otra textura. Los que pasan de un borde siguen por el contrario, así que también casa al repetirse. */
bool isScatteredSnow (int kind) { return kind == Shape::firstSnow || kind == Shape::firstSnow + 2; }

const PixelMasks& scatteredSnow (int kind, bool invert, float scale, float pixels)
{
    static std::map<std::tuple<int, bool, int, int>, PixelMasks> cache;
    const auto key = std::make_tuple (kind, invert, juce::roundToInt (juce::jlimit (0.25f, 4.0f, scale) * 100.0f), juce::roundToInt (pixels * 1000.0f));
    if (auto it = cache.find (key); it != cache.end())
        return it->second;
    if (cache.size() >= 6) // (cada una son unos megas)
        cache.clear();
    auto& out = cache[key];

    // Los copos sueltos: 8 x 4 casillas de 48 (los diez primeros son los de «muchos»; de grandes a pequeños)
    static constexpr int cell = 48, across = 8, pieces = 31;
    static const std::vector<juce::uint8> atlas = []
    {
        const auto img = juce::ImageFileFormat::loadFrom (BinaryData::copos_piezas_png, (size_t) BinaryData::copos_piezas_pngSize);
        std::vector<juce::uint8> v ((size_t) (cell * across * cell * 4), 0);
        if (img.getWidth() == cell * across && img.getHeight() == cell * 4)
            for (int y = 0; y < cell * 4; ++y)
                for (int x = 0; x < cell * across; ++x)
                    v[(size_t) (y * cell * across + x)] = img.getPixelAt (x, y).getRed();
        return v;
    }();
    static const std::array<float, pieces> radius = []
    {
        std::array<float, pieces> r {};
        for (int n = 0; n < pieces; ++n)
            for (int y = 0; y < cell; ++y)
                for (int x = 0; x < cell; ++x)
                    if (atlas[(size_t) ((n / across * cell + y) * cell * across + n % across * cell + x)] > 40)
                        r[(size_t) n] = juce::jmax (r[(size_t) n], std::hypot ((float) x - 23.5f, (float) y - 23.5f) + 0.5f);
        return r;
    }();

    const float k = juce::jlimit (0.25f, 4.0f, scale) * pixels; // píxeles de pantalla por cada uno del copo
    const float side = juce::jlimit (0.5f, 1.0f, k * 2.0f) * (pixels > 1.05f ? 1.3f : 1.0f);
    out.w = juce::roundToInt (2048.0f * side);
    out.h = juce::roundToInt (1280.0f * side);
    out.da.assign ((size_t) out.w * (size_t) out.h * 2, 0);
    const int channel = invert ? 0 : 1;
    const float fw = (float) out.w, fh = (float) out.h;

    // Para no pisarse: los ya puestos, por casillas del tamaño del copo más grande
    struct Placed { float x, y, r; };
    const float box = juce::jmax (8.0f, 58.0f * k);
    const int bw = juce::jmax (3, (int) (fw / box)), bh = juce::jmax (3, (int) (fh / box));
    std::vector<std::vector<Placed>> boxes ((size_t) (bw * bh));
    auto boxOf = [] (float v, float size, int n) { return juce::jlimit (0, n - 1, (int) (v / size * (float) n)); };
    auto isFree = [&] (float x, float y, float r, float gap)
    {
        const int bx = boxOf (x, fw, bw), by = boxOf (y, fh, bh);
        for (int j = -1; j <= 1; ++j)
            for (int i = -1; i <= 1; ++i)
                for (auto& o : boxes[(size_t) (((by + j + bh) % bh) * bw + (bx + i + bw) % bw)])
                {
                    float dx = std::abs (x - o.x), dy = std::abs (y - o.y);
                    dx = juce::jmin (dx, fw - dx);
                    dy = juce::jmin (dy, fh - dy);
                    const float d = r + o.r + gap;
                    if (dx * dx + dy * dy < d * d)
                        return false;
                }
        return true;
    };
    auto stamp = [&] (int piece, float cx, float cy, float angle, float size)
    {
        const float r = radius[(size_t) piece] * size + 1.0f, c = std::cos (angle) / size, sn = std::sin (angle) / size;
        const int ss = size < 0.75f ? 2 : 1; // al encoger, varias muestras por punto
        const int ox = piece % across * cell, oy = piece / across * cell;
        auto texel = [ox, oy] (int x, int y)
        {
            return x < 0 || y < 0 || x >= cell || y >= cell ? 0.0f : (float) atlas[(size_t) ((oy + y) * cell * across + ox + x)];
        };
        for (int y = (int) std::floor (cy - r); y <= (int) std::ceil (cy + r); ++y)
            for (int x = (int) std::floor (cx - r); x <= (int) std::ceil (cx + r); ++x)
            {
                float sum = 0.0f;
                for (int q = 0; q < ss * ss; ++q)
                {
                    const float dx = (float) x + ((float) (q % ss) + 0.5f) / (float) ss - cx, dy = (float) y + ((float) (q / ss) + 0.5f) / (float) ss - cy;
                    const float u = dx * c + dy * sn + 23.5f, v = dy * c - dx * sn + 23.5f;
                    const float fu = std::floor (u), fv = std::floor (v), tx = u - fu, ty = v - fv;
                    const int iu = (int) fu, iv = (int) fv;
                    sum += (texel (iu, iv) * (1 - tx) + texel (iu + 1, iv) * tx) * (1 - ty) + (texel (iu, iv + 1) * (1 - tx) + texel (iu + 1, iv + 1) * tx) * ty;
                }
                auto& d = out.da[((size_t) ((y % out.h + out.h) % out.h) * (size_t) out.w + (size_t) ((x % out.w + out.w) % out.w)) * 2 + (size_t) channel];
                d = juce::jmax (d, (juce::uint8) juce::jlimit (0, 255, juce::roundToInt (sum / (float) (ss * ss))));
            }
    };
    juce::Random rnd (2412 + kind);
    // Una tanda: tantos copos de entre esas piezas, cada uno donde quepa (y si no cabe tras unos intentos, no se pone)
    const float unit = fw * fh / (k * k) / 65536.0f; // cuántas baldosas de las de antes (256 x 256) caben
    auto scatter = [&] (float perUnit, int first, int last, float minSize, float maxSize, float gap, int tries)
    {
        for (int n = juce::roundToInt (perUnit * unit); --n >= 0;)
        {
            const int piece = first + rnd.nextInt (last - first + 1);
            const float size = (minSize + (maxSize - minSize) * rnd.nextFloat()) * k, r = radius[(size_t) piece] * size;
            for (int t = 0; t < tries; ++t)
            {
                const float x = rnd.nextFloat() * fw, y = rnd.nextFloat() * fh;
                if (! isFree (x, y, r, gap * k))
                    continue;
                boxes[(size_t) (boxOf (y, fh, bh) * bw + boxOf (x, fw, bw))].push_back ({ x, y, r });
                stamp (piece, x, y, rnd.nextFloat() * juce::MathConstants<float>::twoPi, size);
                break;
            }
        }
    };
    if (kind == Shape::firstSnow) // muchos: apretados, los grandes primero y los pequeños en los huecos
    {
        scatter (40.0f, 0, 7, 0.8f, 1.08f, 0.0f, 25);
        scatter (50.0f, 8, 15, 0.6f, 0.95f, 0.0f, 20);
        scatter (90.0f, 16, 23, 0.6f, 0.9f, 0.0f, 16);
        scatter (120.0f, 24, 30, 0.5f, 0.9f, 0.0f, 12);
    }
    else // sueltos, nevando
    {
        scatter (4.5f, 14, 17, 0.85f, 1.15f, 3.0f, 10);
        scatter (9.0f, 17, 21, 0.8f, 1.15f, 3.0f, 10);
        scatter (17.0f, 21, 30, 0.8f, 1.1f, 2.0f, 10);
        scatter (12.0f, 24, 30, 0.45f, 0.75f, 2.0f, 10);
    }
    return out;
}

/** La textura de una zona en una sola pasada, punto a punto. Con las órdenes de dibujo normales, el programa sin
    tarjeta gráfica recorta por cada grano de la máscara, tesela a tesela: con la partitura a pantalla completa en
    un iPad antiguo, segundos enteros por cada redibujado. */
void drawTextureDirect (juce::Graphics& g, juce::Rectangle<float> area, juce::Rectangle<int> clip,
                        const TextureLook& t, float amount, float pixels)
{
    const auto& m = isScatteredSnow (t.kind) ? scatteredSnow (t.kind, t.invert, t.scale, pixels) : pixelMasks (t, pixels);
    if (m.w <= 0)
        return;
    const int px = (int) std::floor ((float) clip.getX() * pixels), py = (int) std::floor ((float) clip.getY() * pixels);
    const int w = (int) std::ceil ((float) clip.getRight() * pixels) - px, h = (int) std::ceil ((float) clip.getBottom() * pixels) - py;
    if (w <= 0 || h <= 0)
        return;

    // El color de lo que aclara, a lo largo del degradado (ya multiplicado por su opacidad)
    constexpr int steps = 512;
    struct Rgba { int r, g, b, a; };
    std::array<Rgba, steps> ramp;
    for (int i = 0; i < steps; ++i)
    {
        const auto c = t.from.interpolatedWith (t.to, (float) i / (float) (steps - 1));
        const float a = c.getFloatAlpha() * amount;
        ramp[(size_t) i] = { juce::roundToInt ((float) c.getRed() * a), juce::roundToInt ((float) c.getGreen() * a),
                             juce::roundToInt ((float) c.getBlue() * a), juce::roundToInt (255.0f * a) };
    }
    juce::Point<float> p1 (area.getCentreX(), area.getY()), p2 (area.getCentreX(), area.getBottom());
    switch (t.gradient)
    {
        case 1:  p1 = { area.getX(), area.getCentreY() }; p2 = { area.getRight(), area.getCentreY() }; break;
        case 2:  p1 = area.getTopLeft();    p2 = area.getBottomRight(); break;
        case 3:  p1 = area.getBottomLeft(); p2 = area.getTopRight(); break;
        case 4:  p1 = area.getCentre();     p2 = area.getTopLeft(); break;
        default: break;
    }
    const bool flat = t.from == t.to, radial = t.gradient == 4;
    const auto dir = p2 - p1;
    const float len2 = juce::jmax (1.0e-3f, dir.x * dir.x + dir.y * dir.y), len = std::sqrt (len2), inv = 1.0f / pixels;
    const float stepX = dir.x * inv / len2 * (float) (steps - 1);
    const int amount256 = juce::roundToInt (amount * 256.0f);

    juce::Image layer (juce::Image::ARGB, w, h, false, juce::SoftwareImageType());
    {
        juce::Image::BitmapData out (layer, juce::Image::BitmapData::writeOnly);
        // La nieve empieza en un sitio distinto en cada pieza: si no, todos los botones y pistas llevarían los mismos copos
        const bool snow = isScatteredSnow (t.kind) && t.seed != 0;
        const uint32_t mixed = (t.seed ^ (t.seed >> 13)) * 2654435761u;
        const int moveX = snow ? (int) ((mixed >> 4) % (uint32_t) m.w) : 0, moveY = snow ? (int) ((mixed >> 15) % (uint32_t) m.h) : 0;
        const int startX = (((px + moveX) % m.w) + m.w) % m.w;
        for (int y = 0; y < h; ++y)
        {
            const auto* row = &m.da[(size_t) ((((py + moveY + y) % m.h) + m.h) % m.h) * (size_t) m.w * 2];
            auto* dst = reinterpret_cast<juce::PixelARGB*> (out.getLinePointer (y));
            const float ly = ((float) (py + y) + 0.5f) * inv - p1.y, lx = ((float) px + 0.5f) * inv - p1.x;
            const float t0 = (lx * dir.x + ly * dir.y) / len2 * (float) (steps - 1);
            int mx = startX;
            for (int x = 0; x < w; ++x)
            {
                const int dark = (row[mx * 2] * amount256) >> 8, light = row[mx * 2 + 1];
                if (++mx == m.w)
                    mx = 0;
                if (light == 0)
                {
                    dst[x].setARGB ((juce::uint8) dark, 0, 0, 0);
                    continue;
                }
                int i = 0;
                if (! flat)
                {
                    float at;
                    if (radial)
                    {
                        const float dx = lx + (float) x * inv;
                        at = std::sqrt (dx * dx + ly * ly) / len * (float) (steps - 1);
                    }
                    else
                        at = t0 + (float) x * stepX;
                    i = (int) juce::jlimit (0.0f, (float) (steps - 1), at);
                }
                const auto& c = ramp[(size_t) i];
                const int k = light + (light >> 7); // 0…256
                const int a = (c.a * k) >> 8;
                dst[x].setARGB ((juce::uint8) (a + ((dark * (255 - a)) + 127) / 255),
                                (juce::uint8) ((c.r * k) >> 8), (juce::uint8) ((c.g * k) >> 8), (juce::uint8) ((c.b * k) >> 8));
            }
        }
    }
    g.setOpacity (1.0f);
    g.drawImageTransformed (layer, juce::AffineTransform::translation ((float) px, (float) py).scaled (inv));
}
} // namespace

namespace
{
TextureLook windowTex, menuTex;
}

void setSurfaceTextures (const TextureLook& window, const TextureLook& menu)
{
    windowTex = window;
    menuTex = menu;
}

const TextureLook& windowTexture() { return windowTex; }
const TextureLook& menuTexture() { return menuTex; }

void drawSurfaceTexture (juce::Graphics& g, juce::Rectangle<float> area, const TextureLook& look)
{
    if (look.kind > 0 && look.amount > 0.01f && ! area.isEmpty())
        drawTexture (g, area, look);
}

TextureLook shapeTexture()
{
    TextureLook t;
    t.kind = currentShape.texture;
    t.amount = currentShape.textureAmount;
    t.invert = currentShape.textureInvert;
    t.scale = currentShape.textureScale;
    t.from = currentShape.textureFrom;
    t.to = currentShape.textureTo;
    t.gradient = currentShape.textureGradient;
    t.seed = snowSeed;
    return t;
}

void drawTexture (juce::Graphics& g, juce::Rectangle<float> area, const TextureLook& t, float factor)
{
    const float amount = juce::jlimit (0.0f, 1.0f, t.amount * factor);
    if (t.kind <= 0 || amount <= 0.01f || area.isEmpty())
        return;
    juce::Graphics::ScopedSaveState save (g);
    g.reduceClipRegion (area.getSmallestIntegerContainer());
    const auto clip = g.getClipBounds();
    if (clip.isEmpty())
        return;
    // Sin tarjeta gráfica (la web, Linux, macOS sin CoreGraphics…): punto a punto, mucho más rápido
    // Y la nieve esparcida siempre: su superficie es grande, y así solo se manda a la tarjeta el trozo que se ve
    if (isScatteredSnow (t.kind) || dynamic_cast<juce::LowLevelGraphicsSoftwareRenderer*> (&g.getInternalContext()) != nullptr)
    {
        drawTextureDirect (g, area, clip, t, amount, g.getInternalContext().getPhysicalPixelScaleFactor());
        return;
    }
    const auto& m = textureMasks (t.kind, t.invert, t.scale);
    if (! m.light.isValid())
        return;
    const int tw = m.light.getWidth(), th = m.light.getHeight();
    auto floorTo = [] (int v, int step) { return (v >= 0 ? v / step : -((-v + step - 1) / step)) * step; };
    const int x0 = floorTo (clip.getX(), tw), y0 = floorTo (clip.getY(), th);
    auto tiles = [&] (const juce::Image& img)
    {
        for (int y = y0; y < clip.getBottom(); y += th)
            for (int x = x0; x < clip.getRight(); x += tw)
                g.drawImageAt (img, x, y, true); // la máscara, rellena con el color (o el degradado) de ahora
    };
    // Lo que oscurece: negro, como siempre
    g.setColour (juce::Colours::black.withAlpha (amount));
    tiles (m.dark);
    // Lo que aclara: el degradado del tema (blanco si no se ha cambiado)
    const auto a = t.from.withMultipliedAlpha (amount), b = t.to.withMultipliedAlpha (amount);
    if (t.from == t.to)
        g.setColour (a);
    else
    {
        const auto r = area;
        switch (t.gradient)
        {
            case 1:  g.setGradientFill (juce::ColourGradient (a, r.getX(), r.getCentreY(), b, r.getRight(), r.getCentreY(), false)); break;
            case 2:  g.setGradientFill (juce::ColourGradient (a, r.getX(), r.getY(), b, r.getRight(), r.getBottom(), false)); break;
            case 3:  g.setGradientFill (juce::ColourGradient (a, r.getX(), r.getBottom(), b, r.getRight(), r.getY(), false)); break;
            case 4:  g.setGradientFill (juce::ColourGradient (a, r.getCentreX(), r.getCentreY(), b, r.getX(), r.getY(), true)); break;
            default: g.setGradientFill (juce::ColourGradient (a, r.getCentreX(), r.getY(), b, r.getCentreX(), r.getBottom(), false)); break;
        }
    }
    tiles (m.light);
}

void drawSocialIcon (juce::Graphics& g, juce::Rectangle<float> area, juce::Colour colour)
{
    // Dos personas, una delante de otra (cabeza y hombros): se lee bien hasta en 16 px
    const float side = juce::jmin (area.getWidth(), area.getHeight());
    auto r = area.withSizeKeepingCentre (side, side);
    auto person = [&] (float cx, float headY, float headR, float bodyW, juce::Colour c)
    {
        g.setColour (c);
        g.fillEllipse (cx - headR, headY - headR, headR * 2.0f, headR * 2.0f);
        const float top = headY + headR * 1.25f, bottom = r.getBottom();
        juce::Path body;
        body.addRoundedRectangle (cx - bodyW * 0.5f, top, bodyW, (bottom - top) * 2.0f, bodyW * 0.45f, bodyW * 0.45f,
                                  true, true, false, false);
        juce::Graphics::ScopedSaveState save (g);
        g.reduceClipRegion (r.withBottom (bottom).getSmallestIntegerContainer());
        g.fillPath (body);
    };
    person (r.getX() + side * 0.68f, r.getY() + side * 0.27f, side * 0.15f, side * 0.48f, colour.withMultipliedAlpha (0.55f));
    person (r.getX() + side * 0.38f, r.getY() + side * 0.33f, side * 0.18f, side * 0.60f, colour);
}

juce::Image socialIconImage (int size)
{
    juce::Image img (juce::Image::ARGB, size, size, true);
    juce::Graphics g (img);
    drawSocialIcon (g, juce::Rectangle<float> ((float) size, (float) size).reduced ((float) size * 0.05f));
    return img;
}

void SocialButton::paintButton (juce::Graphics& g, bool over, bool down)
{
    auto& lf = getLookAndFeel();
    lf.drawButtonBackground (g, *this, findColour (juce::TextButton::buttonColourId), over, down);
    auto r = getLocalBounds().toFloat().reduced (2.0f);
    g.setColour (juce::Colour (socialColour).withAlpha (isEnabled() ? 0.8f : 0.3f));
    g.drawRoundedRectangle (r, juce::jmin (rounded (6.0f), r.getHeight() * 0.3f), 1.4f);   // con el «Redondeo» del tema
    const float iconSide = juce::jmin (r.getHeight() - 6.0f, 22.0f);
    const auto text = getButtonText();
    const auto font = lf.getTextButtonFont (*this, getHeight());
    const float textW = juce::GlyphArrangement::getStringWidth (font, text);
    const float total = iconSide + 6.0f + textW;
    float x = r.getCentreX() - total * 0.5f;
    drawSocialIcon (g, { x, r.getCentreY() - iconSide * 0.5f, iconSide, iconSide },
                    juce::Colour (socialColour).withAlpha (isEnabled() ? 1.0f : 0.4f));
    x += iconSide + 6.0f;
    g.setFont (font);
    g.setColour (findColour (getToggleState() ? juce::TextButton::textColourOnId : juce::TextButton::textColourOffId)
                     .withMultipliedAlpha (isEnabled() ? 1.0f : 0.5f));
    g.drawText (text, juce::Rectangle<float> (x, r.getY(), r.getRight() - x, r.getHeight()), juce::Justification::centredLeft, true);
}

void fillSurface (juce::Graphics& g, juce::Colour colour, juce::Rectangle<int> area)
{
    g.fillAll (colour);
    // La textura, también en los fondos (no solo en las piezas), con algo menos de fuerza; el degradado,
    // a lo largo de todo el fondo (area; si no se da, lo que se repinta)
    if (currentShape.texture > 0 && currentShape.textureAmount > 0.01f)
        drawTexture (g, (area.isEmpty() ? g.getClipBounds() : area).toFloat(), shapeTexture(), 0.8f);
}

bool roundedWindow (const juce::Component& window)
{
    if (windowRadius() < 0.5f)
        return false;
    auto* peer = window.getPeer();
    return peer != nullptr && (peer->getStyleFlags() & juce::ComponentPeer::windowIsSemiTransparent) != 0;
}

namespace
{
class ThemedDialog : public RoundedWindow<juce::DialogWindow>
{
public:
    explicit ThemedDialog (juce::DialogWindow::LaunchOptions& o)
        // (sin decírselo a JUCE: le pondría Esc al botón de cerrar, saltándose escapeKeyPressed)
        : RoundedWindow<juce::DialogWindow> (o.dialogTitle, windowBackground(), false, false),
          escapeCloses (o.escapeKeyTriggersCloseButton)
    {
        setUsingNativeTitleBar (false);
        if (o.content.willDeleteObject())
            setContentOwned (o.content.release(), true);
        else
            setContentNonOwned (o.content.release(), true);
        setResizable (o.resizable, o.useBottomRightCornerResizer);
        addToDesktop (getDesktopWindowStyleFlags());
        floatAbove (*this); // por encima del programa (no de otras aplicaciones)
        centreAroundComponent (o.componentToCentreAround, getWidth(), getHeight());
    }
    void closeButtonPressed() override
    {
        if (auto* c = dynamic_cast<DialogContent*> (getContentComponent()); c != nullptr && ! c->tryToClose())
            return;
        setVisible (false);
    }
    bool escapeKeyPressed() override
    {
        if (! escapeCloses)
            return false;
        if (auto* c = dynamic_cast<DialogContent*> (getContentComponent()); c != nullptr && ! c->escapeCloses())
            return true;
        closeButtonPressed();
        return true;
    }
    bool canModalEventBeSentToComponent (const juce::Component* target) override
    {
        auto* c = dynamic_cast<DialogContent*> (getContentComponent());
        return c != nullptr && target != nullptr && c->allowsWindow (*target->getTopLevelComponent());
    }
private:
    const bool escapeCloses;
};
} // namespace

juce::DialogWindow* launchDialog (juce::DialogWindow::LaunchOptions& o)
{
    auto* d = new ThemedDialog (o);
    // Que quepa en lo que se ve (en un iPad, con la web, la pantalla es más baja que muchas ventanas):
    // si es más alta o más ancha, se encoge (y su contenido se recoloca) y se mete dentro
    if (const auto* display = juce::Desktop::getInstance().getDisplays().getDisplayForRect (d->getScreenBounds()))
    {
        const auto area = display->userArea.reduced (4);
        auto b = d->getBounds();
        if (b.getHeight() > area.getHeight() || b.getWidth() > area.getWidth())
            d->setBounds (b.withSize (juce::jmin (b.getWidth(), area.getWidth()), juce::jmin (b.getHeight(), area.getHeight()))
                           .constrainedWithin (area));
    }
    d->enterModalState (true, nullptr, true);
    return d;
}

juce::Colour windowTitle (bool active)
{
    // Verde azulado de Windows 3.1 (gris si no es la activa), con el tono, saturación y brillo del tema
    if (! active)
        return windowTintValue.apply (juce::Colour (0xff808080));
    if (windowTintValue.isNeutral())
        return juce::Colour (0xff008080);
    // El tono del fondo de las ventanas, más saturado y oscuro: el texto blanco se lee bien
    const auto f = windowFace();
    return juce::Colour::fromHSV (f.getHue(), juce::jlimit (0.35f, 0.75f, f.getSaturation() * 2.0f + 0.3f), 0.42f, 1.0f);
}
void setRelief (bool on) { reliefOn = on; }
namespace { juce::Colour ledLit (0xff3dff6a); bool ledInv = false; }
void setLed (juce::Colour lit, bool inverted) { ledLit = lit; ledInv = inverted; }
juce::Colour ledColour() { return ledInv ? ledLit.withMultipliedBrightness (0.09f).withSaturation (0.6f) : ledLit; }
bool ledInverted() { return ledInv; }
const Shape& shape() { return currentShape; }
namespace { Icons currentIcons; }
const Icons& icons() { return currentIcons; }
void setIcons (const Icons& i) { currentIcons = i; }
namespace { bool paletteIconsOn = false; }
bool paletteUsesIcons() { return paletteIconsOn; }
void setPaletteUsesIcons (bool on) { paletteIconsOn = on; }
void setShape (const Shape& s) { currentShape = s; }

void well (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour fill)
{
    g.setColour (fill);
    g.fillPath (flatShape (r, 4.0f));
    bevel (g, r, true);
}

void bevel (juce::Graphics& g, juce::Rectangle<float> r, bool sunken)
{
    if (! reliefOn)
    {
        flatBevel (g, r, sunken);
        return;
    }
    const float c = juce::jmin (rounded (4.0f), r.getHeight() * 0.5f);
    juce::Path shape;
    shape.addRoundedRectangle (r, c);
    juce::Graphics::ScopedSaveState save (g);
    if (sunken)
    {
        // Hueco: sombra interior difuminada arriba y luz abajo, sin líneas
        g.reduceClipRegion (shape);
        // La sombra de dentro, con la «Sombra» del tema (como la de los botones)
        const float sh = juce::jlimit (0.0f, 2.0f, currentShape.shadow);
        g.setGradientFill (vertical (r.withHeight (juce::jmin (7.0f, r.getHeight())), juce::Colours::black.withAlpha (ca (0.24f * sh)),
                                     juce::Colours::transparentBlack));
        g.fillRect (r);
        g.setGradientFill (juce::ColourGradient (juce::Colours::black.withAlpha (ca (0.12f * sh)), r.getX(), r.getCentreY(),
                                                 juce::Colours::transparentBlack, r.getX() + 4.0f, r.getCentreY(), false));
        g.fillRect (r);
        g.setGradientFill (vertical (r.withTrimmedTop (r.getHeight() - 3.0f), juce::Colours::transparentWhite,
                                     juce::Colours::white.withAlpha (ca (0.6f))));
        g.fillRect (r);
    }
    else
    {
        // Saliente: brillo arriba y sombra abajo, difuminados
        g.reduceClipRegion (shape);
        const float gl = juce::jlimit (0.0f, 1.5f, 0.5f + currentShape.gloss), sh = juce::jlimit (0.0f, 2.0f, currentShape.shadow);
        g.setGradientFill (vertical (r.withHeight (5.0f), juce::Colours::white.withAlpha (ca (0.75f * gl)), juce::Colours::transparentWhite));
        g.fillRect (r);
        g.setGradientFill (vertical (r.withTrimmedTop (r.getHeight() - 5.0f), juce::Colours::transparentBlack,
                                     juce::Colours::black.withAlpha (ca (0.22f * sh))));
        g.fillRect (r);
    }
}

void engravedText (juce::Graphics& g, const juce::String& text, juce::Rectangle<float> area, juce::Justification justification,
                   juce::Colour surface, float angle)
{
    if (text.isEmpty())
        return;
    juce::GlyphArrangement glyphs;
    glyphs.addFittedText (g.getCurrentFont(), text, area.getX(), area.getY(), area.getWidth(), area.getHeight(), justification, 1, 1.0f);
    juce::Path letters;
    glyphs.createPath (letters);

    // Los bordes del hueco, del tema: luz abajo a la derecha y sombra arriba a la izquierda (en la pantalla)
    float offset = 1.0f;
    juce::Colour light, dark;
    if (! reliefOn)
    {
        light = bg (juce::Colours::white); // como flatBevel
        dark = bg (juce::Colour (0xff808080));
    }
    else if (currentShape.volumeStyle == 3)
    {
        offset = juce::jlimit (0.5f, 2.0f, currentShape.bevelWidth);
        light = juce::Colours::white.withAlpha (ca (juce::jmin (1.0f, currentShape.bevelOpacity)));
        dark = juce::Colours::black.withAlpha (ca (juce::jmin (1.0f, currentShape.bevelOpacity * 0.5f * 1.1f)));
    }
    else
    {
        light = juce::Colours::white.withAlpha (ca (0.6f));
        dark = juce::Colours::black.withAlpha (ca (0.24f * juce::jlimit (0.0f, 2.0f, currentShape.shadow)));
    }
    // En letra pequeña, los bordes no pueden separarse más que el grosor de un trazo: con un bisel ancho la luz y la
    // sombra se despegaban y parecían dos textos, uno encima de otro
    offset = juce::jmin (offset, juce::jmax (0.5f, g.getCurrentFont().getHeight() * 0.065f));
    // De la pantalla a las coordenadas de g (si está girado)
    const auto local = [angle] (float dx, float dy)
    {
        const float c = std::cos (-angle), s = std::sin (-angle);
        return juce::Point<float> (dx * c - dy * s, dx * s + dy * c);
    };
    const auto edge = [&] (juce::Colour colour, juce::Point<float> d)
    {
        if (colour.getAlpha() == 0)
            return;
        // Solo por fuera de las letras: lo de dentro es el hueco
        juce::Graphics::ScopedSaveState save (g);
        juce::Path outside;
        outside.addRectangle (letters.getBounds().expanded (offset + 2.0f));
        outside.addPath (letters);
        outside.setUsingNonZeroWinding (false);
        g.reduceClipRegion (outside);
        g.setColour (colour);
        g.fillPath (letters, juce::AffineTransform::translation (d.x, d.y));
    };
    edge (light, local (offset, offset));
    edge (dark, local (-offset, -offset));
    // Por dentro: la superficie, más oscura (con su tono, no gris), al 20 %
    g.setColour (surface.withMultipliedBrightness (0.3f).withMultipliedSaturation (1.2f).withAlpha (0.2f));
    g.fillPath (letters);
}

void panel (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour base, bool textured)
{
    base = bg (base);
    if (! reliefOn)
    {
        g.setColour (base);
        g.fillRect (r);
        if (textured && currentShape.texture > 0 && currentShape.textureAmount > 0.01f)
            drawTexture (g, r, shapeTexture());
        return;
    }
    // Con el mismo volumen que los botones del tema («Volumen» y su tipo)
    const float d = juce::jlimit (0.0f, 2.0f, currentShape.depth) * ck();
    switch (currentShape.volumeStyle)
    {
        case 3: // bisel: plano, con borde de luz arriba y de sombra abajo (grosor, opacidad y degradado del tema)
        {
            g.setColour (base);
            g.fillRect (r);
            const float w = juce::jlimit (0.5f, 6.0f, currentShape.bevelWidth);
            const float op = juce::jlimit (0.0f, 1.0f, currentShape.bevelOpacity) * 0.5f * ck();
            const float fade = currentShape.bevelFade;
            g.setGradientFill (vertical (r.withHeight (w), juce::Colours::white.withAlpha (op), juce::Colours::white.withAlpha (op * (1.0f - fade))));
            g.fillRect (r.withHeight (w));
            const auto low = r.withTop (r.getBottom() - w);
            g.setGradientFill (vertical (low, juce::Colours::black.withAlpha (op * 0.8f * (1.0f - fade)), juce::Colours::black.withAlpha (op * 0.8f)));
            g.fillRect (low);
            break;
        }
        case 2: // cóncavo: claro abajo
            g.setGradientFill (vertical (r, base.darker (0.08f * d), base.brighter (0.18f * d)));
            g.fillRect (r);
            break;
        case 1: // cojín: centro claro
        {
            juce::ColourGradient cg (base.darker (0.06f * d), 0.0f, r.getY(), base.darker (0.06f * d), 0.0f, r.getBottom(), false);
            cg.addColour (0.5, base.brighter (0.18f * d));
            g.setGradientFill (cg);
            g.fillRect (r);
            break;
        }
        default:
            g.setGradientFill (vertical (r, base.brighter (0.22f * d), base.darker (0.08f * d)));
            g.fillRect (r);
            break;
    }
    if (textured && currentShape.texture > 0 && currentShape.textureAmount > 0.01f)
        drawTexture (g, r, shapeTexture());
}

void ledUncached (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour colour, bool lit)
{
    if (! reliefOn)
    {
        flatFill (g, r, lit ? colour : juce::Colour (0xff707070), 2.0f, false);
        return;
    }
    const float c = juce::jmin (rounded (2.0f), r.getHeight() * 0.5f);
    juce::Path rim;
    rim.addRoundedRectangle (r, c);
    softShadowWithin (g, rim, 0.45f, 2, { 0, 1 });
    if (lit)
    {
        // Halo
        g.setColour (colour.withAlpha (0.28f));
        g.fillRoundedRectangle (r.expanded (1.5f), c + 1.5f);
    }
    // El mismo volumen y brillo que los botones del tema: encendido, su color; apagado, oscuro
    rubberShape (g, rim, r, c, lit ? colour.brighter (0.15f) : colour.withSaturation (0.28f).withBrightness (0.24f), false, false);
}

void led (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour colour, bool lit)
{
    if (! reliefOn)
    {
        ledUncached (g, r, colour, lit);
        return;
    }
    // Con relieve (sombra y halo difuminados): de la caché
    constexpr float pad = 4.0f;
    const juce::String key = "led" + juce::String (r.getWidth(), 2) + "x" + juce::String (r.getHeight(), 2) + colour.toString()
                             + (lit ? "1" : "0") + shapeKey();
    const auto image = cachedImage (g, key, r.getWidth() + pad * 2.0f, r.getHeight() + pad * 2.0f, [=] (juce::Graphics& ig)
    {
        const juce::ScopedValueSetter<uint32_t> sameSnow (snowSeed, 0); // es la misma imagen para todos
        ledUncached (ig, juce::Rectangle<float> (pad, pad, r.getWidth(), r.getHeight()), colour, lit);
    });
    g.drawImage (image, r.expanded (pad));
}

void colourButton (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour colour, bool on, bool down)
{
    if (! reliefOn)
    {
        flatFill (g, r, on ? colour : colour.withMultipliedBrightness (0.45f).withMultipliedSaturation (0.5f), 3.0f, false);
        flatBevel (g, r, ! (on || down), juce::Colour (0xff808080), 3.0f);
        return;
    }
    // Botón de goma de color: encendido brillante, apagado apagado
    const auto fill = (on || down) ? colour : colour.withMultipliedSaturation (0.35f).withMultipliedBrightness (0.55f);
    if (on)
    {
        g.setColour (colour.withAlpha (0.30f));
        g.fillRoundedRectangle (r.expanded (1.0f), rounded (4.0f));
    }
    rubber (g, r.expanded (1.0f), fill, 3.0f, down, false);
}

void joinedButton (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour fill, bool over, bool pressed)
{
    fill = bg (fill);
    if (! reliefOn)
    {
        flatFill (g, r, over && ! pressed ? fill.brighter (0.08f) : fill, 5.0f);
        flatBevel (g, r, pressed, juce::Colour (0xff404040), 5.0f);
        return;
    }
    rubber (g, r, fill, 5.0f, pressed, over, true);
}

void toolButton (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour fill, bool over, bool pressed, bool alwaysFramed)
{
    fill = bg (fill);
    if (! reliefOn)
    {
        flatFill (g, r, over && ! pressed ? fill.brighter (0.08f) : fill, 5.0f);
        if (alwaysFramed || over || pressed)
            flatBevel (g, r, pressed, alwaysFramed ? juce::Colour (0xff404040) : juce::Colour (0xff808080), 5.0f);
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
        g.setColour (bg (juce::Colour (0xffe8e8e8)));
        g.fillEllipse (k);
        g.setColour (bg (juce::Colour (0xff404040)));
        g.drawEllipse (k, 1.0f);
        g.drawLine (c.x, c.y, c.x + radius * std::sin (angle), c.y - radius * std::cos (angle), 1.6f);
        return;
    }
    // Mando de goma: sombra blanda y el mismo volumen y brillo que los botones del tema; marca azul
    juce::Path disc;
    disc.addEllipse (k);
    softShadowWithin (g, disc, 0.35f, 3, { 0, 1 });
    rubberShape (g, disc, k, k.getWidth() * 0.5f, bg (juce::Colour (0xffd9d6cf)), false, false);
    const juce::Point<float> tip (c.x + radius * 0.85f * std::sin (angle), c.y - radius * 0.85f * std::cos (angle));
    const juce::Point<float> from (c.x + radius * 0.3f * std::sin (angle), c.y - radius * 0.3f * std::cos (angle));
    g.setColour (markColour());
    g.drawLine ({ from, tip }, 2.2f);
}

void lcd (juce::Graphics& g, juce::Rectangle<float> r)
{
    // Invertido: el fondo es lo que se enciende (con el tono elegido), y las cifras, oscuras
    const auto back = ledInv ? ledLit.withMultipliedBrightness (0.85f) : juce::Colours::black;
    if (! reliefOn)
    {
        flatFill (g, r, back, 4.0f, false);
        return;
    }
    g.setColour (juce::Colours::black);
    g.fillRoundedRectangle (r, rounded (4.0f));
    auto glass = r.reduced (2.0f);
    if (ledInv)
        g.setGradientFill (vertical (glass, ledLit.interpolatedWith (juce::Colours::white, 0.25f), ledLit.withMultipliedBrightness (0.7f)));
    else
        g.setGradientFill (vertical (glass, ledLit.withMultipliedBrightness (0.12f).withMultipliedSaturation (0.6f),
                                     ledLit.withMultipliedBrightness (0.03f)));
    g.fillRoundedRectangle (glass, rounded (3.0f));
    // Reflejo del cristal
    g.setGradientFill (sheenGradient (glass.withHeight (glass.getHeight() * 0.45f), 0.13f));
    g.fillRoundedRectangle (glass.withHeight (glass.getHeight() * 0.45f), rounded (3.0f));
    g.setColour (juce::Colour (0xff6e6a62));
    g.drawRoundedRectangle (r, rounded (4.0f), 1.0f);
}

juce::Rectangle<float> rubberBody (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour fill, float radius, bool pressed, bool hover)
{
    return rubber (g, r, bg (fill), radius, pressed, hover);
}

void rubberPiece (juce::Graphics& g, const juce::Path& shape, juce::Colour fill, float radius,
                  juce::Rectangle<float> reflection, juce::Rectangle<float> tail)
{
    // Una pieza de forma cualquiera (la pestaña elegida unida a su página): volumen, bisel y textura
    // por la pieza entera; el reflejo, del tamaño de «reflection» (la pestaña, como cuando iba suelta), y
    // en «tail» sigue desvaneciéndose (entra en la página sin hacerse más grande)
    glossBody = reflection;
    glossTail = tail;
    rubberShape (g, shape, shape.getBounds(), rounded (radius), bg (fill), false, false);
    glossBody = glossTail = {};
}

juce::Rectangle<float> toolIconArea (juce::Rectangle<float> r, bool pressed)
{
    // El mismo cuerpo que dibuja rubber(): el icono queda centrado en el botón y baja con él al pulsar
    auto body = r.reduced (2.0f).withTrimmedBottom (1.0f);
    return pressed ? body.translated (0.0f, 1.0f) : body;
}

namespace
{
/** Segmentos a b c d e f g (a arriba, en el sentido de las agujas del reloj; g el del centro). */
constexpr unsigned char kDigitSegments[10] = { 0x3f, 0x06, 0x5b, 0x4f, 0x66, 0x6d, 0x7d, 0x07, 0x7f, 0x6f };

juce::Path segmentPath (int index, juce::Rectangle<float> cell, float t)
{
    // Segmento hexagonal (con puntas), como en los displays de verdad
    const float x0 = cell.getX(), y0 = cell.getY(), w = cell.getWidth(), h = cell.getHeight();
    const float hh = h * 0.5f, gap = t * 0.18f, half = t * 0.5f;
    auto horizontal = [&] (float y)
    {
        juce::Path p;
        const float l = x0 + gap + half, r = x0 + w - gap - half;
        p.startNewSubPath (l - half, y);
        p.lineTo (l, y - half); p.lineTo (r, y - half); p.lineTo (r + half, y);
        p.lineTo (r, y + half); p.lineTo (l, y + half); p.closeSubPath();
        return p;
    };
    auto vertical = [&] (float x, float top, float bottom)
    {
        juce::Path p;
        const float t0 = top + gap + half, b0 = bottom - gap - half;
        p.startNewSubPath (x, t0 - half);
        p.lineTo (x + half, t0); p.lineTo (x + half, b0); p.lineTo (x, b0 + half);
        p.lineTo (x - half, b0); p.lineTo (x - half, t0); p.closeSubPath();
        return p;
    };
    switch (index)
    {
        case 0: return horizontal (y0 + half);
        case 1: return vertical (x0 + w - half, y0 + half, y0 + hh);
        case 2: return vertical (x0 + w - half, y0 + hh, y0 + h - half);
        case 3: return horizontal (y0 + h - half);
        case 4: return vertical (x0 + half, y0 + hh, y0 + h - half);
        case 5: return vertical (x0 + half, y0 + half, y0 + hh);
        default: return horizontal (y0 + hh);
    }
}
} // namespace

void sevenSegment (juce::Graphics& g, const juce::String& text, juce::Rectangle<float> area, juce::Colour colour)
{
    // Ancho: dígito = 1, dos puntos = 0.35, con separación
    float units = 0.0f;
    for (auto c : text)
        units += (c == ':' ? 0.35f : 1.0f) + 0.22f;
    units -= 0.22f;
    const float digitH = area.getHeight();
    const float digitW = juce::jmin (digitH * 0.56f, area.getWidth() / juce::jmax (1.0f, units));
    const float t = juce::jmax (1.5f, digitW * 0.19f);
    const float totalW = digitW * units;
    const float pad = t * 3.0f;
    float x = area.getCentreX() - totalW * 0.5f;

    // Cada carácter (con su resplandor) se dibuja una vez y se guarda: al reproducir, el contador
    // cambia 30 veces por segundo y el resplandor es lo más costoso
    for (auto c : text)
    {
        const bool colon = c == ':';
        const float cw = colon ? digitW * 0.35f : digitW;
        const juce::String key = "7seg" + juce::String::charToString (c) + "/" + juce::String (digitW, 2) + "/" + juce::String (digitH, 2)
                                 + "/" + colour.toString() + (reliefOn ? "r" : "p") + (ledInv ? "i" : "");
        const auto image = cachedImage (g, key, cw + pad * 2.0f, digitH + pad * 2.0f, [=] (juce::Graphics& ig)
        {
            juce::Path lit, ghost;
            if (colon)
            {
                const float cx = pad + cw * 0.5f, d = t * 1.05f;
                lit.addEllipse (cx - d / 2, pad + digitH * 0.3f - d / 2, d, d);
                lit.addEllipse (cx - d / 2, pad + digitH * 0.72f - d / 2, d, d);
            }
            else
            {
                const auto cell = juce::Rectangle<float> (pad, pad, digitW, digitH);
                const int mask = juce::CharacterFunctions::isDigit (c) ? kDigitSegments[c - '0'] : (c == '-' ? 0x40 : 0);
                for (int sgm = 0; sgm < 7; ++sgm)
                    ((mask >> sgm) & 1 ? lit : ghost).addPath (segmentPath (sgm, cell, t));
            }
            // Ligeramente inclinados, como los displays reales
            const auto lean = juce::AffineTransform::shear (-0.08f, 0.0f).translated ((pad + digitH) * 0.08f, 0.0f);
            lit.applyTransform (lean);
            ghost.applyTransform (lean);
            ig.setColour (colour.withAlpha (0.09f));
            ig.fillPath (ghost);
            if (! lit.isEmpty())
            {
                if (reliefOn && ! ledInv)
                    juce::DropShadow (colour.withAlpha (0.85f), juce::roundToInt (t * 2.2f), {}).drawForPath (ig, lit);
                ig.setColour (colour);
                ig.fillPath (lit);
                if (! reliefOn || ledInv)
                    return; // plano (o invertido, con cifras oscuras): sin brillo
                // Centro más claro, como si la luz saliera de dentro
                ig.setColour (colour.interpolatedWith (juce::Colours::white, 0.45f).withAlpha (0.55f));
                ig.strokePath (lit, juce::PathStrokeType (t * 0.12f));
            }
        });
        g.drawImage (image, juce::Rectangle<float> (x - pad, area.getY() - pad, cw + pad * 2.0f, digitH + pad * 2.0f));
        x += cw + digitW * 0.22f;
    }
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
const char* textureId (int kind)
{
    static const char* ids[] = { "ninguna", "grano", "metal", "tela", "madera", "papel", "piedra", "cuero", "hormigon",
                                 "carbono", "corcho", "lino", "ranuras", "rejilla",
                                 "papel-verjurado", "papel-acuarela", "pergamino", "papel-reciclado", "papel-kraft",
                                 "grano-grueso", "grano-suave", "arena",
                                 "metal-vertical", "metal-martillado", "metal-rayado", "chapa-diamante",
                                 "madera-recta", "raiz", "roble", "caoba", "abeto", "ebano", "arce-atigrado", "nogal", "cerezo",
                                 "palisandro", "papel-antiguo", "lienzo",
                                 "copos-muchos", "copos-estampado", "copos-sueltos",
                                 "propia" };
    static_assert (std::size (ids) == Shape::numTextures);
    return ids[juce::jlimit (0, Shape::numTextures - 1, kind)];
}

int textureFamily (int kind)
{
    if (kind == 5 || (kind >= 14 && kind <= 18) || kind == 36 || kind == 37) return 1;
    if (kind == 1 || (kind >= 19 && kind <= 21)) return 2;
    if (kind == 2 || (kind >= 22 && kind <= 25)) return 3;
    if (kind == 4 || (kind >= 26 && kind <= 35)) return 4;
    if (kind >= Shape::firstSnow && kind <= Shape::lastSnow) return 5;
    return 0;
}

const char* textureLabel (int kind)
{
    static const char* labels[] = { "Ninguna", "Grano", "Metal cepillado", "Tela", "Madera ondulada", "Papel", "Piedra (mármol)", "Cuero",
                                    "Hormigón", "Fibra de carbono", "Corcho", "Lino", "Ranuras", "Rejilla perforada",
                                    "Papel verjurado", "Papel de acuarela", "Pergamino", "Papel reciclado", "Papel kraft",
                                    "Grano grueso", "Grano suave", "Arena",
                                    "Metal cepillado vertical", "Metal martillado", "Metal rayado", "Chapa de rombos",
                                    "Madera de veta recta", "Raíz (lupa, de mueble de piano)", "Roble", "Caoba", "Abeto (tapa de violín, de piano)", "Ébano (diapasón, teclas)", "Arce atigrado (fondo de violín)", "Nogal (mueble de piano)", "Cerezo (veta suave)",
                                    "Palisandro", "Papel antiguo (de partitura vieja)", "Lienzo fino",
                                    "Copos de nieve (muchos)", "Copos de nieve (estampado)", "Copos de nieve (sueltos, nevando)",
                                    "Propia (una imagen tuya)..." };
    static_assert (std::size (labels) == Shape::numTextures);
    return labels[juce::jlimit (0, Shape::numTextures - 1, kind)];
}

} // namespace ss::style
