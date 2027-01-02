// PhoneBar.cpp
#include "PhoneBar.h"
#include "Palette.h"
#include "Style.h"
#include "TransportBar.h"

namespace ss
{
class PhoneBar::Item : public juce::Component, public juce::SettableTooltipClient, private juce::Timer
{
public:
    Item (PhoneBar& b, Button w) : bar (b), which (w) { setRepaintsOnMouseActivity (true); }

    void paint (juce::Graphics& g) override
    {
        const style::TintScope scope (bar);
        const auto& s = bar.state;
        const auto r = getLocalBounds().toFloat().reduced (1.5f);
        const bool on = (which == Tools && s.tools) || (which == Roll && s.roll) || (which == Keys && s.keys);
        const bool off = (which == Undo && ! s.canUndo) || (which == Redo && ! s.canRedo);
        style::toolButton (g, r, on ? juce::Colour (0xffe8e4dc) : style::face, false, down, false);
        const auto ink = style::ink().withMultipliedAlpha (off ? 0.3f : 1.0f);
        g.setColour (ink);
        const auto c = r.getCentre();
        switch (which)
        {
            case Menu:
                for (int i = -1; i <= 1; ++i) g.fillRoundedRectangle (c.x - 10.0f, c.y + (float) i * 7.0f - 1.3f, 20.0f, 2.6f, 1.3f);
                break;
            case Play: TransportBar::drawToolIcon (g, s.recording || s.playing ? TransportBar::ToolIcon::Stop : TransportBar::ToolIcon::Play, r); break;
            case File: TransportBar::drawToolIcon (g, TransportBar::ToolIcon::Open, r); break;
            case Tools: bar.palette.drawChosen (g, r.reduced (3.0f)); break;
            case Undo:
            case Redo:
            {
                // Una flecha que vuelve
                juce::Path p;
                p.addCentredArc (c.x, c.y + 2.0f, 8.0f, 8.0f, 0.0f, -1.45f, 1.9f, true);
                const juce::Point<float> tip (c.x - 8.0f, c.y + 1.5f);
                p.startNewSubPath (tip.translated (-3.8f, -5.0f));
                p.lineTo (tip);
                p.lineTo (tip.translated (5.0f, -3.2f));
                if (which == Redo) p.applyTransform (juce::AffineTransform::scale (-1.0f, 1.0f, c.x, c.y));
                g.strokePath (p, juce::PathStrokeType (2.2f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
                break;
            }
            case Roll:
                // Tres notas de un piano roll
                g.fillRoundedRectangle (c.x - 12.0f, c.y + 3.5f, 9.0f, 4.0f, 1.0f);
                g.fillRoundedRectangle (c.x - 4.0f,  c.y - 2.0f, 11.0f, 4.0f, 1.0f);
                g.fillRoundedRectangle (c.x + 4.0f,  c.y - 7.5f, 8.0f, 4.0f, 1.0f);
                break;
            case Keys:
                g.drawRoundedRectangle (juce::Rectangle<float> (26.0f, 17.0f).withCentre (c), 2.5f, 1.6f);
                for (int row = 0; row < 2; ++row)
                    for (int k = 0; k < 4; ++k) g.fillRect (c.x - 9.0f + (float) k * 5.0f, c.y - 4.8f + (float) row * 4.0f, 2.6f, 2.2f);
                g.fillRect (c.x - 5.5f, c.y + 3.6f, 11.0f, 2.0f);
                break;
            case count: break;
        }
        // Mantener pulsado hace otra cosa: una esquina lo dice
        if (which == Play || which == File)
        {
            juce::Path corner;
            corner.addTriangle (r.getRight() - 3.0f, r.getBottom() - 9.0f, r.getRight() - 3.0f, r.getBottom() - 3.0f, r.getRight() - 9.0f, r.getBottom() - 3.0f);
            g.setColour (which == Play ? juce::Colour (0xffd01818) : ink.withMultipliedAlpha (0.6f));
            g.fillPath (corner);
        }
    }

    void mouseDown (const juce::MouseEvent&) override
    {
        down = true;
        held = false;
        if (which == Play || which == File) startTimer (which == Play ? 1000 : 500); // (grabar: más de un segundo, para que no salga sin querer)
        repaint();
    }
    void mouseUp (const juce::MouseEvent& e) override
    {
        stopTimer();
        down = false;
        repaint();
        if (! std::exchange (held, false) && getLocalBounds().expanded (8).contains (e.getPosition()) && bar.onTap) bar.onTap (which, *this);
    }
    void timerCallback() override
    {
        stopTimer();
        held = true;
        down = false;
        repaint();
        if (bar.onHold) bar.onHold (which, *this);
    }

private:
    PhoneBar& bar;
    const Button which;
    bool down = false, held = false;
};

PhoneBar::PhoneBar (const Palette& p) : palette (p)
{
    for (int i = 0; i < count; ++i)
        addAndMakeVisible (items.add (new Item (*this, (Button) i)));
}
PhoneBar::~PhoneBar() = default;

void PhoneBar::setState (const State& s)
{
    if (s == state) return;
    state = s;
    for (auto* i : items) i->repaint();
}

void PhoneBar::refresh() { items[Tools]->repaint(); }

void PhoneBar::paint (juce::Graphics& g)
{
    const style::TintScope scope (*this);
    style::panel (g, getLocalBounds().toFloat(), style::face);
}

void PhoneBar::resized()
{
    const auto r = getLocalBounds();
    const int h = juce::jmin (56, r.getHeight() / (int) count);
    for (int i = 0; i < items.size(); ++i)
        items[i]->setBounds (r.getRight() - width, i * h, width, h);
}
} // namespace ss
