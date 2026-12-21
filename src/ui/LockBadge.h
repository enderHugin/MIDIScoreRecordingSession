// LockBadge.h
#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include "Style.h"

namespace ss
{
/** El candado de la barra de estado, en las obras con su sonido grabado: cerrado = modo escucha
    (suena lo grabado, la partitura no se cambia); abierto = modo edición. */
class LockBadge : public juce::Component, public juce::SettableTooltipClient
{
public:
    enum class State { Locked, Open, OpenLocalSound };
    void setState (State s) { if (s != state) { state = s; repaint(); } }
    State getState() const noexcept { return state; }
    std::function<void()> onClick;
    std::function<void (bool over)> onHover; // al pasar el ratón: se señala lo que cubre

    void paint (juce::Graphics& g) override
    {
        g.fillAll (juce::Colour (ss::style::face)); // el mismo fondo claro que la barra de estado
        auto r = getLocalBounds().toFloat().withSizeKeepingCentre (12.0f, 14.0f).translated (0.0f, 0.5f);
        const auto ink = state == State::OpenLocalSound ? juce::Colour (0xff8a8a8a) : juce::Colour (0xff404040);
        auto body = r.removeFromBottom (8.0f);
        // El arco: cerrado, entra en el cuerpo por los dos lados; abierto, levantado y a un lado
        juce::Path shackle;
        const float w = body.getWidth() - 4.0f, x = body.getX() + 2.0f, top = r.getY() + (state == State::Locked ? 0.0f : -2.5f);
        const float shift = state == State::Locked ? 0.0f : 4.0f;
        shackle.startNewSubPath (x + shift, body.getY() - (state == State::Locked ? 0.0f : 2.5f));
        shackle.lineTo (x + shift, top + w * 0.5f);
        shackle.addCentredArc (x + shift + w * 0.5f, top + w * 0.5f, w * 0.5f, w * 0.5f, 0.0f, -juce::MathConstants<float>::halfPi,
                               juce::MathConstants<float>::halfPi);
        shackle.lineTo (x + shift + w, state == State::Locked ? body.getY() : top + w * 0.5f + 1.5f);
        g.setColour (ink);
        g.strokePath (shackle, juce::PathStrokeType (1.6f));
        g.fillRoundedRectangle (body, 1.5f);
        g.setColour (juce::Colour (ss::style::face));
        g.fillEllipse (body.getCentreX() - 1.2f, body.getCentreY() - 1.6f, 2.4f, 2.4f);
    }
    void mouseEnter (const juce::MouseEvent&) override { if (onHover) onHover (true); }
    void mouseExit (const juce::MouseEvent&) override { if (onHover) onHover (false); }
    void mouseUp (const juce::MouseEvent& e) override
    {
        if (getLocalBounds().contains (e.getPosition()) && onClick) onClick();
    }

private:
    State state = State::Locked;
};
} // namespace ss
