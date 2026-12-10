// juce_BrowserGlyphs_wasm.cpp
#include <emscripten.h>

namespace juce::BrowserGlyphs
{
namespace
{
struct Key
{
    String face;       // nombre y estilo de la fuente
    uint16_t glyph;
    int size64;        // tamaño (em) en 1/64 de píxel
    int hscale1000;
    int quarter;       // fracción de píxel en x, en cuartos
    bool light;
    bool operator== (const Key& o) const noexcept
    {
        return glyph == o.glyph && size64 == o.size64 && hscale1000 == o.hscale1000 && quarter == o.quarter
            && light == o.light && face == o.face;
    }
};
struct KeyHash
{
    size_t operator() (const Key& k) const noexcept
    {
        return (size_t) k.face.hashCode64() ^ ((size_t) k.glyph << 1) ^ ((size_t) k.size64 << 17) ^ ((size_t) k.hscale1000 << 7) ^ (size_t) k.quarter ^ ((size_t) k.light << 3);
    }
};
struct Entry { Glyph glyph; bool ok = false; };

std::unordered_map<Key, Entry, KeyHash>& cache()
{
    static std::unordered_map<Key, Entry, KeyHash> c;
    return c;
}

// De número de letra (de la fuente) a carácter, para pedírselo al navegador
const std::unordered_map<uint16_t, uint32_t>& charsOf (const Typeface& tf)
{
    static std::unordered_map<String, std::unordered_map<uint16_t, uint32_t>> maps;
    const auto name = tf.getName() + "|" + tf.getStyle();
    auto it = maps.find (name);
    if (it != maps.end())
        return it->second;
    auto& m = maps[name];
    if (auto* font = tf.getNativeDetails().getFont())
    {
        auto* face = hb_font_get_face (font);
        auto* set = hb_set_create();
        hb_face_collect_unicodes (face, set);
        hb_codepoint_t u = HB_SET_VALUE_INVALID;
        while (hb_set_next (set, &u))
        {
            hb_codepoint_t g = 0;
            if (hb_font_get_nominal_glyph (font, u, &g) && g < 65536 && m.find ((uint16_t) g) == m.end())
                m[(uint16_t) g] = (uint32_t) u;
        }
        hb_set_destroy (set);
    }
    return m;
}

constexpr int maxSide = 320;
uint8_t buffer[16 + maxSide * maxSide];
} // namespace

namespace { bool enabledFlag = true; }
void setEnabled (bool on) { enabledFlag = on; }
bool isEnabled() { return enabledFlag; }

const Glyph* get (const Font& f, uint16_t glyph, float x, bool light)
{
    static const bool available = MAIN_THREAD_EM_ASM_INT ({ return Module.juceGlyph ? 1 : 0; }) != 0;
    if (! available || ! enabledFlag)
        return nullptr;
    auto tf = f.getTypefacePtr();
    if (tf == nullptr)
        return nullptr;
    const auto name = tf->getName();
    const int family = name == "Liberation Sans" ? 0 : name == "Liberation Serif" ? 1 : name == "Liberation Mono" ? 2 : -1;
    if (family < 0)
        return nullptr; // la fuente musical y otras: las hace JUCE
    const auto style = tf->getStyle();
    const bool bold = style.containsIgnoreCase ("bold") || f.isBold();
    const bool italic = style.containsIgnoreCase ("italic") || style.containsIgnoreCase ("oblique") || f.isItalic();

    const float em = f.getHeightInPoints();
    const float hs = f.getHorizontalScale();
    if (em < 3.0f || em > 160.0f)
        return nullptr;
    const int quarter = jlimit (0, 3, (int) std::floor ((x - std::floor (x)) * 4.0f));
    Key key { name + "|" + style + (f.isBold() ? "|b" : "") + (f.isItalic() ? "|i" : ""), glyph,
              roundToInt (em * 64.0f), roundToInt (hs * 1000.0f), quarter, light };

    auto& c = cache();
    if (auto it = c.find (key); it != c.end())
        return it->second.ok ? &it->second.glyph : nullptr;
    if (c.size() > 6000)
        c.clear(); // de vez en cuando se empieza de cero (cambios de tamaño, de zoom...)

    Entry e;
    const auto& chars = charsOf (*tf);
    if (auto ch = chars.find (glyph); ch != chars.end())
    {
        const int r = MAIN_THREAD_EM_ASM_INT ({ return Module.juceGlyph ($0, $1, $2, $3, $4, $5, $6, $7, $8, $9); },
                                              (int) ch->second, family, bold ? 1 : 0, italic ? 1 : 0, (double) em, (double) hs,
                                              (double) quarter * 0.25, (int) (intptr_t) buffer, maxSide, light ? 1 : 0);
        if (r == 0)
            e.ok = true; // en blanco
        else if (r == 1)
        {
            int head[4];
            std::memcpy (head, buffer, sizeof (head));
            const int w = head[0], h = head[1];
            Image img (Image::SingleChannel, w, h, false, SoftwareImageType());
            {
                Image::BitmapData data (img, Image::BitmapData::writeOnly);
                for (int y = 0; y < h; ++y)
                    std::memcpy (data.getLinePointer (y), buffer + 16 + y * w, (size_t) w);
            }
            e.glyph.image = img;
            e.glyph.offsetX = head[2];
            e.glyph.offsetY = head[3];
            e.ok = true;
        }
    }
    auto& stored = c.emplace (std::move (key), std::move (e)).first->second;
    return stored.ok ? &stored.glyph : nullptr;
}
} // namespace juce::BrowserGlyphs
