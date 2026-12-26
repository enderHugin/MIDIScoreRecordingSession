// MusicFont.h
#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include <map>
#include <mutex>

namespace ss
{
/** Símbolos musicales de la fuente Bravura (estándar SMuFL). */
namespace glyph
{
    constexpr juce::juce_wchar gClef = 0xE050, fClef = 0xE062, gClef8va = 0xE053, fClef8va = 0xE065,
                             gClef8vb = 0xE052, fClef8vb = 0xE064;
    constexpr juce::juce_wchar headWhole = 0xE0A2, headHalf = 0xE0A3, headBlack = 0xE0A4;
    constexpr juce::juce_wchar flag8Up = 0xE240, flag8Down = 0xE241;
    constexpr juce::juce_wchar flag16Up = 0xE242, flag16Down = 0xE243;
    constexpr juce::juce_wchar flag32Up = 0xE244, flag32Down = 0xE245;
    constexpr juce::juce_wchar flag64Up = 0xE246, flag64Down = 0xE247;
    constexpr juce::juce_wchar restWhole = 0xE4E3, restHalf = 0xE4E4, restQuarter = 0xE4E5;
    constexpr juce::juce_wchar rest8 = 0xE4E6, rest16 = 0xE4E7, rest32 = 0xE4E8, rest64 = 0xE4E9;
    constexpr juce::juce_wchar flat = 0xE260, natural = 0xE261, sharp = 0xE262, doubleSharp = 0xE263, doubleFlat = 0xE264;
    constexpr juce::juce_wchar cClef = 0xE05C;
    constexpr juce::juce_wchar percussionClef = 0xE069;
    constexpr juce::juce_wchar dot = 0xE1E7;
    constexpr juce::juce_wchar timeSig0 = 0xE080;
    constexpr juce::juce_wchar tuplet3 = 0xE883;
    // Dinámicas (ppp ... fff, en el orden de kDynamics), pedal y reguladores
    constexpr juce::juce_wchar dynamics[] = { 0xE52A, 0xE52B, 0xE520, 0xE52C, 0xE52D, 0xE522, 0xE52F, 0xE530 };
    constexpr juce::juce_wchar pedalDown = 0xE650, pedalUp = 0xE655;
    // Articulaciones (encima / debajo)
    constexpr juce::juce_wchar accentAbove = 0xE4A0, accentBelow = 0xE4A1, staccatoAbove = 0xE4A2, staccatoBelow = 0xE4A3,
                               tenutoAbove = 0xE4A4, tenutoBelow = 0xE4A5, staccatissimoAbove = 0xE4A6, staccatissimoBelow = 0xE4A7,
                               marcatoAbove = 0xE4AC, marcatoBelow = 0xE4AD, portatoAbove = 0xE4B2, portatoBelow = 0xE4B3;
    constexpr juce::juce_wchar fermataAbove = 0xE4C0;
    constexpr juce::juce_wchar repeatLeft = 0xE040, repeatRight = 0xE041, repeatBoth = 0xE042;
    // Figuras completas (para los botones de la paleta)
    constexpr juce::juce_wchar noteWhole = 0xE1D2, noteHalf = 0xE1D3, noteQuarter = 0xE1D5;
    constexpr juce::juce_wchar note8 = 0xE1D7, note16 = 0xE1D9, note32 = 0xE1DB, note64 = 0xE1DD;

    /** Figura completa, cabeza, silencio y corchetes para cada duración (índice = notation::Dur). */
    constexpr juce::juce_wchar figures[] = { noteWhole, noteHalf, noteQuarter, note8, note16, note32, note64 };
    constexpr juce::juce_wchar rests[]   = { restWhole, restHalf, restQuarter, rest8, rest16, rest32, rest64 };
    constexpr juce::juce_wchar flagsUp[]   = { 0, 0, 0, flag8Up, flag16Up, flag32Up, flag64Up };
    constexpr juce::juce_wchar flagsDown[] = { 0, 0, 0, flag8Down, flag16Down, flag32Down, flag64Down };
} // namespace glyph

class MusicFont
{
public:
    MusicFont();

    /** Fuente con el tamaño adecuado para un espacio de pentagrama dado (1 em = 4 espacios). */
    juce::Font font (float staffSpace) const;
    void draw (juce::Graphics& g, juce::juce_wchar symbol, float x, float baselineY, float staffSpace) const;
    /** Igual, con el trazo engordado (extra: grosor de más, en píxeles). */
    void drawBold (juce::Graphics& g, juce::juce_wchar symbol, float x, float baselineY, float staffSpace, float extra) const;
    void drawCentred (juce::Graphics& g, juce::juce_wchar symbol, juce::Rectangle<float> area, float staffSpace) const;
    /** Como drawCentred, pero lo reduce si no cabe en el área (con un margen). */
    void drawFitted (juce::Graphics& g, juce::juce_wchar symbol, juce::Rectangle<float> area, float staffSpace,
                     float fill = 0.72f) const;
    float width (juce::juce_wchar symbol, float staffSpace) const;

private:
    /** Un símbolo ya colocado en (0, 0) a un tamaño: hacerlo cuesta más que dibujarlo, y la partitura repite los mismos. */
    struct Ready
    {
        juce::GlyphArrangement glyphs;
        juce::Rectangle<float> ink; // los límites de la tinta (no los de la fuente, que en Bravura son enormes)
        float width = 0.0f;
    };
    std::shared_ptr<const Ready> ready (juce::juce_wchar symbol, float staffSpace) const;

    juce::Typeface::Ptr typeface;
    mutable std::mutex lock; // (también se dibuja en otros hilos: el PDF, compartir)
    mutable std::map<std::pair<juce::juce_wchar, float>, std::shared_ptr<const Ready>> cache;
};
} // namespace ss
