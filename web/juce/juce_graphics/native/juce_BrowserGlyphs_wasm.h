// juce_BrowserGlyphs_wasm.h
// Letras dibujadas por el navegador (versión web): JUCE coloca cada letra (mismas métricas, de
// Liberation), pero la imagen de la letra la hace el navegador con su motor de texto (con ajuste a
// los píxeles, como en Windows), en vez del rasterizador propio de JUCE, que las deja borrosas.
#pragma once

namespace juce::BrowserGlyphs
{
struct Glyph
{
    Image image;        // máscara (SingleChannel); nula = letra en blanco (espacio)
    int offsetX = 0;    // desde el píxel del origen de la letra (x entera, línea base) a la esquina
    int offsetY = 0;
};

/** La letra hecha por el navegador, o nullptr si esta fuente o letra la hace JUCE (las que no son
    Liberation, como la fuente musical, o si el navegador no puede). x: posición en píxeles.
    light: letra clara (sobre fondo oscuro): el navegador la hace distinta (más gruesa) que la oscura. */
const Glyph* get (const Font& deviceFont, uint16_t glyph, float x, bool light);
/** Encender o apagar (apagado: todas las hace JUCE, como antes). */
void setEnabled (bool);
bool isEnabled();
} // namespace juce::BrowserGlyphs
