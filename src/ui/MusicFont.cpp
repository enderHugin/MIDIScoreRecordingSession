// MusicFont.cpp
#include "MusicFont.h"
#include <BinaryData.h>

namespace ss
{
MusicFont::MusicFont()
{
    typeface = juce::Typeface::createSystemTypefaceFor (BinaryData::Bravura_otf, BinaryData::Bravura_otfSize);
}

juce::Font MusicFont::font (float staffSpace) const
{
    return juce::Font (juce::FontOptions (typeface).withPointHeight (staffSpace * 4.0f));
}

void MusicFont::draw (juce::Graphics& g, juce::juce_wchar symbol, float x, float baselineY, float staffSpace) const
{
    juce::GlyphArrangement ga;
    ga.addLineOfText (font (staffSpace), juce::String::charToString (symbol), x, baselineY);
    ga.draw (g);
}

void MusicFont::drawBold (juce::Graphics& g, juce::juce_wchar symbol, float x, float baselineY, float staffSpace, float extra) const
{
    juce::GlyphArrangement ga;
    ga.addLineOfText (font (staffSpace), juce::String::charToString (symbol), x, baselineY);
    juce::Path p;
    ga.createPath (p);
    g.fillPath (p);
    if (extra > 0.05f)
        g.strokePath (p, juce::PathStrokeType (extra, juce::PathStrokeType::curved));
}

float MusicFont::width (juce::juce_wchar symbol, float staffSpace) const
{
    juce::GlyphArrangement ga;
    ga.addLineOfText (font (staffSpace), juce::String::charToString (symbol), 0.0f, 0.0f);
    return ga.getBoundingBox (0, -1, true).getWidth();
}

/** Límites de la tinta del símbolo (no los de la fuente, que en Bravura son enormes). */
static juce::Rectangle<float> inkBounds (const juce::GlyphArrangement& ga)
{
    juce::Path p;
    ga.createPath (p);
    return p.getBounds();
}

void MusicFont::drawCentred (juce::Graphics& g, juce::juce_wchar symbol, juce::Rectangle<float> area, float staffSpace) const
{
    juce::GlyphArrangement ga;
    ga.addLineOfText (font (staffSpace), juce::String::charToString (symbol), 0.0f, 0.0f);
    const auto box = inkBounds (ga);
    ga.moveRangeOfGlyphs (0, -1, area.getCentreX() - box.getCentreX(), area.getCentreY() - box.getCentreY());
    ga.draw (g);
}

void MusicFont::drawFitted (juce::Graphics& g, juce::juce_wchar symbol, juce::Rectangle<float> area, float staffSpace,
                            float fill) const
{
    juce::GlyphArrangement ga;
    ga.addLineOfText (font (staffSpace), juce::String::charToString (symbol), 0.0f, 0.0f);
    const auto box = inkBounds (ga);
    float scale = 1.0f;
    if (box.getWidth() > 0.0f && box.getHeight() > 0.0f)
        scale = juce::jmin (1.0f, area.getWidth() * fill / box.getWidth(), area.getHeight() * fill / box.getHeight());
    drawCentred (g, symbol, area, staffSpace * scale);
}
} // namespace ss
