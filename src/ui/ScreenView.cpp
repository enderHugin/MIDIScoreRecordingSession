// ScreenView.cpp
#include "ScreenView.h"
#include "Style.h"

namespace ss
{
ScreenView::ScreenView (net::Live& live, const juce::String& sharerId, const juce::String& n)
    : receiver (live, sharerId), name (n)
{
    setOpaque (true);
    status = juce::String::fromUTF8 ("Conectando con ") + name + juce::String::fromUTF8 ("…");
    receiver.onFrame = [this]
    {
        image = receiver.frame();
        if (image.isValid() && ! everSeen) { everSeen = true; if (! problem) status.clear(); }
        repaint();
    };
    receiver.onStatus = [this] (const juce::String& s, bool isProblem)
    {
        status = s;
        problem = isProblem;
        repaint();
    };
}

ScreenView::~ScreenView() = default;

void ScreenView::setPresent (bool present)
{
    if (! present)
    {
        status = name + juce::String::fromUTF8 (" se ha desconectado.");
        problem = true;
        repaint();
    }
}

void ScreenView::paint (juce::Graphics& g)
{
    g.fillAll (juce::Colour (0xff202124));
    auto area = getLocalBounds().toFloat();
    if (image.isValid())
    {
        // Entera y sin deformar, lo más grande que quepa
        const float s = juce::jmin (area.getWidth() / (float) image.getWidth(), area.getHeight() / (float) image.getHeight());
        const auto dest = juce::Rectangle<float> (image.getWidth() * s, image.getHeight() * s).withCentre (area.getCentre());
        g.setImageResamplingQuality (s < 1.0f ? juce::Graphics::mediumResamplingQuality : juce::Graphics::lowResamplingQuality);
        g.drawImage (image, dest);
        const auto c = receiver.cursor();
        if (c.x >= 0 && c.y >= 0 && c.x <= image.getWidth() && c.y <= image.getHeight())
        {
            // El ratón de quien compone (una flecha; con un punto si tiene un botón pulsado)
            const auto p = dest.getTopLeft() + c.toFloat() * s;
            juce::Path arrow;
            arrow.startNewSubPath (0, 0);
            arrow.lineTo (0, 17); arrow.lineTo (4.5f, 13); arrow.lineTo (7.5f, 20); arrow.lineTo (10.5f, 18.6f);
            arrow.lineTo (7.6f, 12); arrow.lineTo (13, 12); arrow.closeSubPath();
            arrow.applyTransform (juce::AffineTransform::translation (p));
            g.setColour (juce::Colours::white);
            g.fillPath (arrow);
            g.setColour (juce::Colours::black);
            g.strokePath (arrow, juce::PathStrokeType (1.2f));
            if (receiver.cursorDown())
            {
                g.setColour (juce::Colour (0xccd81e1e));
                g.fillEllipse (juce::Rectangle<float> (14, 14).withCentre (p));
            }
        }
    }
    if (status.isNotEmpty())
    {
        auto box = area.withSizeKeepingCentre (juce::jmin (area.getWidth() - 40, 560.0f), 70.0f);
        g.setColour (juce::Colours::black.withAlpha (0.65f));
        g.fillRoundedRectangle (box, 8.0f);
        g.setColour (problem ? juce::Colour (0xffffb0a0) : juce::Colours::white);
        g.setFont (juce::FontOptions (16.0f));
        g.drawFittedText (status, box.reduced (14, 6).toNearestInt(), juce::Justification::centred, 3);
    }
}
} // namespace ss
