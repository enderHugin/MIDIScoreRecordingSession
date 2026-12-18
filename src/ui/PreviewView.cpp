// PreviewView.cpp
#include "PreviewView.h"
#include "Style.h"

namespace ss
{
PreviewView::PreviewView (const MusicFont& font) : canvas (project, font)
{
    canvas.readOnly = true;
    canvas.listenOnly = true;
    canvas.getPlayhead = [this] { return playhead ? playhead() : -1.0; };
    holder.addAndMakeVisible (canvas);
    viewport.setViewedComponent (&holder, false);
    viewport.setScrollBarsShown (true, false);
    addAndMakeVisible (viewport);
    viewport.setVisible (false);
    setInterceptsMouseClicks (true, true);
    startTimerHz (30);
}

PreviewView::~PreviewView() { stopTimer(); }

void PreviewView::setSong (const Song& s)
{
    Song copy = s;
    copy.rendered.reset();
    project.setSong (std::move (copy), {});
    canvas.scrollTick = 0.0;
    hasScore = true;
    viewport.setVisible (true);
    layoutCanvas();
    repaint();
}

void PreviewView::setCaption (const juce::String& t, const juce::String& s)
{
    if (t == title && s == state) return;
    title = t;
    state = s;
    repaint (getLocalBounds().removeFromTop (34));
}

void PreviewView::timerCallback()
{
    if (onTick) onTick(); // (puede parar la prueba: esta vista se borra después, no ahora)
    if (isVisible() && playhead)
        follow (playhead());
}

void PreviewView::layoutCanvas()
{
    const int width = viewport.getMaximumVisibleWidth();
    holder.setSize (width, juce::jmax (canvas.totalHeight() + 20, viewport.getMaximumVisibleHeight()));
    canvas.setBounds (holder.getLocalBounds());
}

void PreviewView::follow (double tick)
{
    if (tick < 0.0 || ! hasScore)
        return;
    const double vis = canvas.visibleTicks();
    if (tick > canvas.scrollTick + vis * 0.92 || tick < canvas.scrollTick)
    {
        canvas.scrollTick = juce::jmax (0.0, tick - vis * 0.05);
        canvas.repaint();
    }
    else
        canvas.repaintPlayhead (tick);
}

void PreviewView::paint (juce::Graphics& g)
{
    style::fillSurface (g, style::windowFace(), getLocalBounds());
    auto top = getLocalBounds().removeFromTop (34).reduced (12, 4);
    const auto ink = style::readable (juce::Colours::black, style::windowFace());
    g.setColour (ink);
    g.setFont (juce::FontOptions (15.0f, juce::Font::bold));
    const auto t = txt ("Escuchando sin abrirla: ") + title;
    const int tw = juce::jmin (top.getWidth() * 2 / 3, juce::GlyphArrangement::getStringWidthInt (g.getCurrentFont(), t) + 16);
    g.drawText (t, top.removeFromLeft (tw), juce::Justification::centredLeft, true);
    g.setFont (juce::FontOptions (13.0f));
    g.setColour (ink.withAlpha (0.75f));
    g.drawText (state, top, juce::Justification::centredLeft, true);
    if (! hasScore)
    {
        g.setFont (juce::FontOptions (16.0f));
        g.drawText (txt ("Llegando la partitura..."), getLocalBounds().withTrimmedTop (34), juce::Justification::centred);
    }
}

void PreviewView::resized()
{
    auto r = getLocalBounds();
    r.removeFromTop (34);
    viewport.setBounds (r);
    layoutCanvas();
}
} // namespace ss
