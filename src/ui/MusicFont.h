// MusicFont.h
#pragma once
#include <juce_gui_basics/juce_gui_basics.h>

namespace ss
{
/** Símbolos musicales de la fuente Bravura (estándar SMuFL). */
namespace glyph
{
    constexpr juce::juce_wchar gClef = 0xE050, fClef = 0xE062;
    constexpr juce::juce_wchar headWhole = 0xE0A2, headHalf = 0xE0A3, headBlack = 0xE0A4;
    constexpr juce::juce_wchar flag8Up = 0xE240, flag8Down = 0xE241;
    constexpr juce::juce_wchar flag16Up = 0xE242, flag16Down = 0xE243;
    constexpr juce::juce_wchar flag32Up = 0xE244, flag32Down = 0xE245;
    constexpr juce::juce_wchar restWhole = 0xE4E3, restHalf = 0xE4E4, restQuarter = 0xE4E5;
    constexpr juce::juce_wchar rest8 = 0xE4E6, rest16 = 0xE4E7, rest32 = 0xE4E8;
    constexpr juce::juce_wchar flat = 0xE260, natural = 0xE261, sharp = 0xE262;
    constexpr juce::juce_wchar dot = 0xE1E7;
    constexpr juce::juce_wchar timeSig0 = 0xE080;
    constexpr juce::juce_wchar tuplet3 = 0xE883;
    // Figuras completas (para los botones de la paleta)
    constexpr juce::juce_wchar noteWhole = 0xE1D2, noteHalf = 0xE1D3, noteQuarter = 0xE1D5;
    constexpr juce::juce_wchar note8 = 0xE1D7, note16 = 0xE1D9, note32 = 0xE1DB;
} // namespace glyph

class MusicFont
{
public:
    MusicFont();

    /** Fuente con el tamaño adecuado para un espacio de pentagrama dado (1 em = 4 espacios). */
    juce::Font font (float staffSpace) const;
    void draw (juce::Graphics& g, juce::juce_wchar symbol, float x, float baselineY, float staffSpace) const;
    void drawCentred (juce::Graphics& g, juce::juce_wchar symbol, juce::Rectangle<float> area, float staffSpace) const;
    float width (juce::juce_wchar symbol, float staffSpace) const;

private:
    juce::Typeface::Ptr typeface;
};
} // namespace ss
