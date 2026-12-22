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

std::shared_ptr<const MusicFont::Ready> MusicFont::ready (juce::juce_wchar symbol, float staffSpace) const
{
    const auto key = std::make_pair (symbol, staffSpace);
    {
        const std::lock_guard<std::mutex> l (lock);
        if (const auto it = cache.find (key); it != cache.end())
            return it->second;
    }
    auto r = std::make_shared<Ready>();
    r->glyphs.addLineOfText (font (staffSpace), juce::String::charToString (symbol), 0.0f, 0.0f);
    r->width = r->glyphs.getBoundingBox (0, -1, true).getWidth();
    juce::Path p;
    r->glyphs.createPath (p);
    r->ink = p.getBounds();
    const std::lock_guard<std::mutex> l (lock);
    if (cache.size() > 1500) // (cambiando el zoom salen muchos tamaños)
        cache.clear();
    cache[key] = r;
    return r;
}

void MusicFont::draw (juce::Graphics& g, juce::juce_wchar symbol, float x, float baselineY, float staffSpace) const
{
    ready (symbol, staffSpace)->glyphs.draw (g, juce::AffineTransform::translation (x, baselineY));
}

void MusicFont::drawBold (juce::Graphics& g, juce::juce_wchar symbol, float x, float baselineY, float staffSpace, float extra) const
{
    juce::Path p;
    ready (symbol, staffSpace)->glyphs.createPath (p);
    p.applyTransform (juce::AffineTransform::translation (x, baselineY));
    g.fillPath (p);
    if (extra > 0.05f)
        g.strokePath (p, juce::PathStrokeType (extra, juce::PathStrokeType::curved));
}

float MusicFont::width (juce::juce_wchar symbol, float staffSpace) const { return ready (symbol, staffSpace)->width; }

void MusicFont::drawCentred (juce::Graphics& g, juce::juce_wchar symbol, juce::Rectangle<float> area, float staffSpace) const
{
    const auto r = ready (symbol, staffSpace);
    r->glyphs.draw (g, juce::AffineTransform::translation (area.getCentreX() - r->ink.getCentreX(), area.getCentreY() - r->ink.getCentreY()));
}

void MusicFont::drawFitted (juce::Graphics& g, juce::juce_wchar symbol, juce::Rectangle<float> area, float staffSpace,
                            float fill) const
{
    const auto box = ready (symbol, staffSpace)->ink;
    float scale = 1.0f;
    if (box.getWidth() > 0.0f && box.getHeight() > 0.0f)
        scale = juce::jmin (1.0f, area.getWidth() * fill / box.getWidth(), area.getHeight() * fill / box.getHeight());
    drawCentred (g, symbol, area, staffSpace * scale);
}
} // namespace ss
