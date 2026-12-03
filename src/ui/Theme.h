// Theme.h
#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include "Style.h"
#include <array>
#include <vector>

namespace ss
{
/** Tinte de una zona: tono, saturación, brillo y contraste. Se aplica a los fondos (ver style::Tint);
    los textos e iconos no se tiñen y, sobre un fondo oscuro, pasan a claro. */
using ZoneTint = style::Tint;

enum class ThemeZone { Palettes, Mixer, Menu, Toolbar, count };
constexpr int kNumThemeZones = (int) ThemeZone::count;

struct Theme
{
    juce::String name { juce::String::fromUTF8 ("Cl\xc3\xa1sico") };
    std::array<ZoneTint, kNumThemeZones> zones {};
    std::array<bool, kNumThemeZones> linked {};  // zonas enlazadas: cambiar una cambia todas las enlazadas
    juce::Colour window { 0xff808080 };   // fondo de la ventana (alrededor de las zonas)
    juce::Colour paper { 0xffffffff };    // fondo de la partitura
    juce::Colour staff { 0xff505050 };    // partitura: pentagrama, barras de compás
    juce::Colour notes { 0xff000000 };    // partitura: notas, silencios, claves y demás símbolos
    juce::Colour text { 0xff000000 };     // partitura: nombres de pista y letra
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

} // namespace ss
