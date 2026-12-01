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

float MusicFont::width (juce::juce_wchar symbol, float staffSpace) const
{
    juce::GlyphArrangement ga;
    ga.addLineOfText (font (staffSpace), juce::String::charToString (symbol), 0.0f, 0.0f);
    return ga.getBoundingBox (0, -1, true).getWidth();
}

void MusicFont::drawCentred (juce::Graphics& g, juce::juce_wchar symbol, juce::Rectangle<float> area, float staffSpace) const
{
    juce::GlyphArrangement ga;
    ga.addLineOfText (font (staffSpace), juce::String::charToString (symbol), 0.0f, 0.0f);
    const auto box = ga.getBoundingBox (0, -1, true);
    ga.moveRangeOfGlyphs (0, -1, area.getCentreX() - box.getCentreX(), area.getCentreY() - box.getCentreY());
    ga.draw (g);
}
} // namespace ss
