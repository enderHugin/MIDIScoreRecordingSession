// ShareBadge.h
#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include "Style.h"

namespace ss
{
/** El botón de la barra de estado para compartir este trabajo entre tus equipos: una pantalla y un móvil. Gris,
    sin compartir; azul, compartiendo; naranja, si algo no va (el texto lo dice al pasar el ratón). */
class ShareBadge : public juce::Component, public juce::SettableTooltipClient
{
public:
    enum class State { Off, On, Trouble };
    void setState (State s) { if (s != state) { state = s; repaint(); } }
    /** Una marca: en otro equipo hay otro proyecto esperando (el clic deja elegir). */
    void setMark (bool on) { if (on != mark) { mark = on; repaint(); } }
    std::function<void()> onClick;

    void paint (juce::Graphics& g) override
    {
        const auto back = juce::Colour (ss::style::face);
        g.fillAll (back); // el mismo fondo claro que la barra de estado
        const auto ink = state == State::On ? juce::Colour (0xff1668d8) : state == State::Trouble ? juce::Colour (0xffc75a00) : juce::Colour (0xff6a6a6a);
        const auto r = getLocalBounds().toFloat().withSizeKeepingCentre (20.0f, 13.0f);
        g.setColour (ink);
        const juce::Rectangle<float> screen (r.getX(), r.getY() + 0.5f, 14.0f, 9.0f), phone (r.getRight() - 6.5f, r.getY() + 3.5f, 6.0f, 9.0f);
        if (state == State::Off) g.drawRoundedRectangle (screen.reduced (0.6f), 1.2f, 1.3f);
        else                     g.fillRoundedRectangle (screen, 1.5f);
        g.fillRect (screen.getCentreX() - 3.5f, screen.getBottom() + 1.5f, 6.0f, 1.4f);
        g.setColour (back);
        g.fillRoundedRectangle (phone.expanded (1.3f), 2.0f);
        g.setColour (ink);
        if (state == State::Off) g.drawRoundedRectangle (phone.reduced (0.6f), 1.2f, 1.3f);
        else                     g.fillRoundedRectangle (phone, 1.5f);
        if (mark)
        {
            // Un punto naranja arriba a la derecha, con un filo del color del fondo para que se despegue del dibujo
            const juce::Rectangle<float> dot (r.getRight() - 4.5f, r.getY() - 3.5f, 8.0f, 8.0f);
            g.setColour (back);
            g.fillEllipse (dot.expanded (1.3f));
            g.setColour (juce::Colour (0xffe8830c));
            g.fillEllipse (dot);
        }
    }
    void mouseUp (const juce::MouseEvent& e) override
    {
        if (getLocalBounds().contains (e.getPosition()) && onClick) onClick();
    }

private:
    State state = State::Off;
    bool mark = false;
};
} // namespace ss
