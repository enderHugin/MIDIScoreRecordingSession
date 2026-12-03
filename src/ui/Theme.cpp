// Theme.cpp
#include "Theme.h"

namespace ss
{
namespace
{
struct TintMath
{
    float hr, hg, hb, hl, sat, bri;
    explicit TintMath (const ZoneTint& t) : sat (juce::jlimit (0.0f, 1.0f, t.sat)), bri (juce::jlimit (-1.0f, 1.0f, t.bri))
    {
        const auto c = juce::Colour::fromHSV (std::fmod (t.hue / 360.0f + 1.0f, 1.0f), 1.0f, 1.0f, 1.0f);
        hr = c.getFloatRed(); hg = c.getFloatGreen(); hb = c.getFloatBlue();
        hl = 0.299f * hr + 0.587f * hg + 0.114f * hb;
    }

    void operator() (float& r, float& g, float& b) const noexcept
    {
        const float mx = juce::jmax (r, g, b), mn = juce::jmin (r, g, b);
        const float origSat = mx > 0.0f ? (mx - mn) / mx : 0.0f;
        // Brillo
        if (bri >= 0.0f) { r += (1.0f - r) * bri; g += (1.0f - g) * bri; b += (1.0f - b) * bri; }
        else             { r *= 1.0f + bri; g *= 1.0f + bri; b *= 1.0f + bri; }
        if (sat <= 0.0f)
            return;
        // Color: los grises lo toman; el blanco y el negro puros, no (el texto se sigue leyendo)
        const float l = 0.299f * r + 0.587f * g + 0.114f * b;
        const float room = 2.0f * juce::jmin (l, 1.0f - l);
        const float tr = l + sat * (hr - hl) * room, tg = l + sat * (hg - hl) * room, tb = l + sat * (hb - hl) * room;
        const float w = (1.0f - origSat) * (1.0f - origSat);
        r = juce::jlimit (0.0f, 1.0f, r + (tr - r) * w);
        g = juce::jlimit (0.0f, 1.0f, g + (tg - g) * w);
        b = juce::jlimit (0.0f, 1.0f, b + (tb - b) * w);
    }
};

template <typename Pixel>
void tintPixels (juce::Image::BitmapData& data, const TintMath& math)
{
    for (int y = 0; y < data.height; ++y)
    {
        auto* p = reinterpret_cast<Pixel*> (data.getLinePointer (y));
        for (int x = 0; x < data.width; ++x, p = juce::addBytesToPointer (p, data.pixelStride))
        {
            const auto a = p->getAlpha();
            if (a == 0)
                continue;
            float r, g, b;
            if constexpr (std::is_same_v<Pixel, juce::PixelARGB>)
            {
                // Premultiplicado: se quita el alfa, se tiñe y se vuelve a poner
                const float k = 1.0f / (float) a;
                r = (float) p->getRed() * k; g = (float) p->getGreen() * k; b = (float) p->getBlue() * k;
                math (r, g, b);
                const float m = (float) a;
                p->setARGB (a, (juce::uint8) (r * m + 0.5f), (juce::uint8) (g * m + 0.5f), (juce::uint8) (b * m + 0.5f));
            }
            else
            {
                r = (float) p->getRed() / 255.0f; g = (float) p->getGreen() / 255.0f; b = (float) p->getBlue() / 255.0f;
                math (r, g, b);
                p->setARGB (255, (juce::uint8) (r * 255.0f + 0.5f), (juce::uint8) (g * 255.0f + 0.5f), (juce::uint8) (b * 255.0f + 0.5f));
            }
        }
    }
}

juce::String modeId (int m)
{
    static const char* ids[] = { "rellenar", "ajustar", "mosaico", "centrada" };
    return ids[juce::jlimit (0, 3, m)];
}

int modeFromId (const juce::String& s)
{
    for (int m = 0; m < 4; ++m)
        if (modeId (m) == s)
            return m;
    return Theme::Fill;
}
} // namespace

juce::Colour ZoneTint::apply (juce::Colour c) const noexcept
{
    if (isNeutral())
        return c;
    float r = c.getFloatRed(), g = c.getFloatGreen(), b = c.getFloatBlue();
    TintMath (*this) (r, g, b);
    return juce::Colour::fromFloatRGBA (r, g, b, c.getFloatAlpha());
}

void ZoneTint::applyToImage (juce::Image& image) const
{
    if (isNeutral() || ! image.isValid())
        return;
    const TintMath math (*this);
    juce::Image::BitmapData data (image, juce::Image::BitmapData::readWrite);
    if (image.getFormat() == juce::Image::ARGB)
        tintPixels<juce::PixelARGB> (data, math);
    else if (image.getFormat() == juce::Image::RGB)
        tintPixels<juce::PixelRGB> (data, math);
}

void TintEffect::applyEffect (juce::Image& source, juce::Graphics& g, float, float alpha)
{
    tint.applyToImage (source);
    g.setOpacity (alpha);
    g.drawImageAt (source, 0, 0);
}

//==============================================================================
const char* Theme::zoneName (ThemeZone z)
{
    switch (z)
    {
        case ThemeZone::Palettes: return "Paletas";
        case ThemeZone::Mixer:    return "Mezclador";
        case ThemeZone::Menu:     return "Men\xc3\xba";
        case ThemeZone::Toolbar:  return "Botones superiores";
        case ThemeZone::count:    break;
    }
    return "";
}

const char* Theme::zoneId (ThemeZone z)
{
    switch (z)
    {
        case ThemeZone::Palettes: return "paletas";
        case ThemeZone::Mixer:    return "mezclador";
        case ThemeZone::Menu:     return "menu";
        case ThemeZone::Toolbar:  return "barra";
        case ThemeZone::count:    break;
    }
    return "";
}

juce::var Theme::toVar (bool embedImage, const juce::File& imagesDir) const
{
    auto* root = new juce::DynamicObject();
    root->setProperty ("tipo", "tema-midi-score-recording-session");
    root->setProperty ("version", 1);
    root->setProperty ("nombre", name);
    auto* zonesObj = new juce::DynamicObject();
    for (int i = 0; i < kNumThemeZones; ++i)
    {
        const auto& z = zones[(size_t) i];
        auto* o = new juce::DynamicObject();
        o->setProperty ("tono", juce::roundToInt (z.hue));
        o->setProperty ("saturacion", juce::roundToInt (z.sat * 100.0f));
        o->setProperty ("brillo", juce::roundToInt (z.bri * 100.0f));
        zonesObj->setProperty (zoneId ((ThemeZone) i), juce::var (o));
    }
    root->setProperty ("zonas", juce::var (zonesObj));
    juce::Array<juce::var> links;
    for (int i = 0; i < kNumThemeZones; ++i)
        if (linked[(size_t) i])
            links.add (zoneId ((ThemeZone) i));
    root->setProperty ("enlazadas", links);
    auto* form = new juce::DynamicObject();
    form->setProperty ("redondeo", juce::roundToInt (shape.roundness * 100.0f));
    form->setProperty ("brillo", juce::roundToInt (shape.gloss * 100.0f));
    form->setProperty ("dureza", juce::roundToInt (shape.hardness * 100.0f));
    form->setProperty ("sombra", juce::roundToInt (shape.shadow * 100.0f));
    form->setProperty ("volumen", juce::roundToInt (shape.depth * 100.0f));
    root->setProperty ("forma", juce::var (form));
    auto* ic = new juce::DynamicObject();
    static const char* sets[] = { "clasicos", "lineas", "redondos" };
    ic->setProperty ("estilo", sets[juce::jlimit (0, 2, icons.set)]);
    ic->setProperty ("color", "#" + icons.colour.toDisplayString (false));
    ic->setProperty ("texto", icons.labels);
    root->setProperty ("iconos", juce::var (ic));
    root->setProperty ("fondoVentana", "#" + window.toDisplayString (false));
    root->setProperty ("papel", "#" + paper.toDisplayString (false));
    if (imageFile.isNotEmpty())
    {
        auto* img = new juce::DynamicObject();
        img->setProperty ("archivo", imageFile);
        img->setProperty ("opacidad", juce::roundToInt (imageOpacity * 100.0f));
        img->setProperty ("modo", modeId (imageMode));
        if (embedImage)
        {
            juce::MemoryBlock data;
            if (imagesDir.getChildFile (imageFile).loadFileAsData (data))
                img->setProperty ("datos", data.toBase64Encoding());
        }
        root->setProperty ("imagen", juce::var (img));
    }
    return juce::var (root);
}

Theme Theme::fromVar (const juce::var& v, const juce::File& imagesDir)
{
    Theme t;
    t.name = v.getProperty ("nombre", t.name).toString();
    if (auto* zonesObj = v["zonas"].getDynamicObject())
        for (int i = 0; i < kNumThemeZones; ++i)
        {
            const auto z = zonesObj->getProperty (zoneId ((ThemeZone) i));
            auto& out = t.zones[(size_t) i];
            out.hue = juce::jlimit (0.0f, 360.0f, (float) (double) z.getProperty ("tono", 0));
            out.sat = juce::jlimit (0.0f, 1.0f, (float) (double) z.getProperty ("saturacion", 0) / 100.0f);
            out.bri = juce::jlimit (-1.0f, 1.0f, (float) (double) z.getProperty ("brillo", 0) / 100.0f);
        }
    if (auto* links = v["enlazadas"].getArray())
        for (int i = 0; i < kNumThemeZones; ++i)
            t.linked[(size_t) i] = links->contains (juce::var (zoneId ((ThemeZone) i)));
    auto colour = [&v] (const char* key, juce::Colour fallback)
    {
        const auto s = v.getProperty (key, {}).toString().trimCharactersAtStart ("#");
        return s.length() == 6 ? juce::Colour::fromString ("ff" + s) : fallback;
    };
    if (const auto form = v["forma"]; form.isObject())
    {
        auto pct = [&form] (const char* key, float def, float lo, float hi)
        {
            return juce::jlimit (lo, hi, (float) (double) form.getProperty (key, def * 100.0f) / 100.0f);
        };
        t.shape.roundness = pct ("redondeo", 1.0f, 0.0f, 3.0f);
        t.shape.gloss = pct ("brillo", 0.5f, 0.0f, 1.0f);
        t.shape.hardness = pct ("dureza", 0.0f, 0.0f, 1.0f);
        t.shape.shadow = pct ("sombra", 1.0f, 0.0f, 2.0f);
        t.shape.depth = pct ("volumen", 1.0f, 0.0f, 2.0f);
    }
    if (const auto ic = v["iconos"]; ic.isObject())
    {
        const auto set = ic.getProperty ("estilo", {}).toString();
        t.icons.set = set == "lineas" ? style::Icons::Lines : set == "redondos" ? style::Icons::Round : style::Icons::Classic;
        const auto c = ic.getProperty ("color", {}).toString().trimCharactersAtStart ("#");
        if (c.length() == 6) t.icons.colour = juce::Colour::fromString ("ff" + c);
        t.icons.labels = (bool) ic.getProperty ("texto", true);
    }
    t.window = colour ("fondoVentana", t.window);
    t.paper = colour ("papel", t.paper);
    if (const auto img = v["imagen"]; img.isObject())
    {
        t.imageFile = juce::File::createLegalFileName (img.getProperty ("archivo", {}).toString());
        t.imageOpacity = juce::jlimit (0.0f, 1.0f, (float) (double) img.getProperty ("opacidad", 35) / 100.0f);
        t.imageMode = modeFromId (img.getProperty ("modo", {}).toString());
        const auto data = img.getProperty ("datos", {}).toString();
        if (data.isNotEmpty() && t.imageFile.isNotEmpty())
        {
            // Imagen dentro del tema (importado): se guarda en la carpeta de imágenes
            juce::MemoryBlock block;
            if (block.fromBase64Encoding (data))
            {
                imagesDir.createDirectory();
                auto target = imagesDir.getChildFile (t.imageFile);
                juce::MemoryBlock existing;
                if (target.existsAsFile() && (! target.loadFileAsData (existing) || existing != block))
                    target = target.getNonexistentSibling (false);
                if (! target.existsAsFile())
                    target.replaceWithData (block.getData(), block.getSize());
                t.imageFile = target.getFileName();
            }
        }
    }
    return t;
}

bool Theme::saveTo (const juce::File& f, bool embedImage, const juce::File& imagesDir) const
{
    return f.replaceWithText (juce::JSON::toString (toVar (embedImage, imagesDir)));
}

bool Theme::loadFrom (const juce::File& f, const juce::File& imagesDir, Theme& out)
{
    const auto v = juce::JSON::parse (f.loadFileAsString());
    if (! v.isObject() || ! v.hasProperty ("zonas"))
        return false;
    out = fromVar (v, imagesDir);
    return true;
}

const std::vector<Theme>& Theme::builtIns()
{
    static const std::vector<Theme> themes = []
    {
        std::vector<Theme> list;
        auto make = [&list] (const char* name, float hue, float sat, float bri, juce::Colour window, juce::Colour paper,
                             style::Shape shape)
        {
            Theme t;
            t.name = juce::String::fromUTF8 (name);
            for (auto& z : t.zones)
                z = { hue, sat, bri };
            t.linked.fill (true); // las cuatro zonas van a la par
            t.window = window;
            t.paper = paper;
            t.shape = shape;
            list.push_back (t);
        };
        //               redondeo brillo dureza sombra volumen
        list.push_back (Theme());   // Clásico: los grises de Midisoft
        make ("Pizarra", 210.0f, 0.30f, -0.08f, juce::Colour (0xff5a6470), juce::Colour (0xfffbfcfe), style::Shape { 0.35f, 0.35f, 0.0f, 0.8f, 0.7f });
        make ("Sepia", 35.0f, 0.38f, 0.02f, juce::Colour (0xff8a7a62), juce::Colour (0xfffbf5e8), style::Shape { 1.2f, 0.4f, 0.0f, 1.0f, 1.0f });
        make ("Menta", 150.0f, 0.26f, 0.04f, juce::Colour (0xff6f8a7c), juce::Colour (0xfff9fdfa), style::Shape { 1.8f, 0.55f, 0.2f, 0.8f, 1.1f });
        make ("Lavanda", 265.0f, 0.24f, 0.04f, juce::Colour (0xff7d7690), juce::Colour (0xfffcfbff), style::Shape { 2.0f, 0.6f, 0.0f, 0.7f, 0.9f });
        make ("Coral", 12.0f, 0.30f, 0.03f, juce::Colour (0xff92766e), juce::Colour (0xfffffaf8), style::Shape { 1.4f, 0.75f, 0.9f, 1.3f, 1.4f });
        make ("Grafito", 220.0f, 0.10f, -0.20f, juce::Colour (0xff3a3d42), juce::Colour (0xfff4f4f2), style::Shape { 0.0f, 0.8f, 1.0f, 1.4f, 1.3f });
        auto icons = [&list] (const char* name, int set, juce::Colour colour, bool labels)
        {
            for (auto& t : list)
                if (t.name == juce::String::fromUTF8 (name))
                    t.icons = { set, colour, labels };
        };
        icons ("Pizarra", style::Icons::Lines, juce::Colour (0xff2c3e57), true);
        icons ("Menta", style::Icons::Round, juce::Colour (0xff2f7d62), true);
        icons ("Lavanda", style::Icons::Round, juce::Colour (0xff6a5a9a), true);
        icons ("Grafito", style::Icons::Lines, juce::Colour (0xff20242a), false);
        return list;
    }();
    return themes;
}
} // namespace ss
