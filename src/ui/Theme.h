// Theme.h
#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include "Style.h"
#include <array>
#include <vector>

namespace ss
{
/** Tinte de una zona: tono (0-360), saturación (0-1, cuánto color se da a los grises) y brillo (-1..1).
    Los grises toman el color; lo que ya tiene color (LEDs, iconos) casi no cambia; el blanco y el
    negro puros se mantienen, para que el texto se siga leyendo. */
struct ZoneTint
{
    float hue = 0.0f, sat = 0.0f, bri = 0.0f;

    bool isNeutral() const noexcept { return sat < 0.005f && std::abs (bri) < 0.005f; }
    juce::Colour apply (juce::Colour c) const noexcept;
    void applyToImage (juce::Image& image) const;
    bool operator== (const ZoneTint& o) const noexcept { return hue == o.hue && sat == o.sat && bri == o.bri; }
};

enum class ThemeZone { Palettes, Mixer, Menu, Toolbar, count };
constexpr int kNumThemeZones = (int) ThemeZone::count;

struct Theme
{
    juce::String name { juce::String::fromUTF8 ("Cl\xc3\xa1sico") };
    std::array<ZoneTint, kNumThemeZones> zones {};
    std::array<bool, kNumThemeZones> linked {};  // zonas enlazadas: cambiar una cambia todas las enlazadas
    juce::Colour window { 0xff808080 };   // fondo de la ventana (alrededor de las zonas)
    juce::Colour paper { 0xffffffff };    // fondo de la partitura
    juce::String imageFile;               // imagen tras la partitura (en la carpeta de imágenes)
    float imageOpacity = 0.35f;
    enum ImageMode { Fill, Fit, Tile, Centre };
    int imageMode = Fill;
    style::Shape shape;                   // forma de las piezas con relieve
    style::Icons icons;                   // iconos de la barra superior

    ZoneTint& zone (ThemeZone z) { return zones[(size_t) z]; }
    const ZoneTint& zone (ThemeZone z) const { return zones[(size_t) z]; }

    /** embedImage: con la imagen dentro (para exportar). imagesDir: dónde están / dónde dejarlas al importar. */
    juce::var toVar (bool embedImage, const juce::File& imagesDir) const;
    static Theme fromVar (const juce::var& v, const juce::File& imagesDir);
    bool saveTo (const juce::File& f, bool embedImage, const juce::File& imagesDir) const;
    static bool loadFrom (const juce::File& f, const juce::File& imagesDir, Theme& out);

    static const std::vector<Theme>& builtIns();
    static const char* zoneName (ThemeZone z);
    static const char* zoneId (ThemeZone z);
};

/** Filtro que tiñe una zona entera (sus componentes y los hijos) al dibujarla. */
class TintEffect : public juce::ImageEffectFilter
{
public:
    ZoneTint tint;
    void applyEffect (juce::Image& source, juce::Graphics& g, float scaleFactor, float alpha) override;
};
} // namespace ss
