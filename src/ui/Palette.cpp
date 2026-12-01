// Palette.cpp
#include "Palette.h"

namespace ss
{
class Palette::PaletteButton : public juce::Button
{
public:
    PaletteButton (std::function<void (juce::Graphics&, juce::Rectangle<float>)> d, std::function<bool()> on)
        : juce::Button ({}), drawer (std::move (d)), isOn (std::move (on))
    {
        setWantsKeyboardFocus (false);
    }

    void paintButton (juce::Graphics& g, bool over, bool down) override
    {
        auto r = getLocalBounds().toFloat().reduced (1.5f);
        const bool on = isOn && isOn();
        g.setColour (on ? juce::Colour (0xff8fd3ff) : juce::Colour (0xffe9e6df));
        g.fillRoundedRectangle (r, 3.0f);
        if (over || down)
        {
            g.setColour (juce::Colours::white.withAlpha (down ? 0.15f : 0.3f));
            g.fillRoundedRectangle (r, 3.0f);
        }
        g.setColour (on ? juce::Colour (0xff1e6fd9) : juce::Colour (0xff9a958a));
        g.drawRoundedRectangle (r, 3.0f, on ? 1.6f : 1.0f);
        g.setColour (juce::Colours::black);
        drawer (g, r);
    }

    std::function<void (juce::Graphics&, juce::Rectangle<float>)> drawer;
    std::function<bool()> isOn;
};

Palette::Palette (Project& p, const MusicFont& f) : project (p), music (f)
{
    auto glyphDrawer = [this] (juce::juce_wchar symbol, float size)
    {
        return [this, symbol, size] (juce::Graphics& g, juce::Rectangle<float> r) { music.drawCentred (g, symbol, r, size); };
    };

    auto done = [this] { refresh(); if (onAction) onAction(); };

    // Columna 1 (posiciones pares): herramientas, alteraciones y puntillo.
    // Columna 2 (posiciones impares): figuras y tresillo.
    auto figure = [this, glyphDrawer, done] (juce::juce_wchar symbol, int ticks, const char* name, const char* key)
    {
        add (glyphDrawer (symbol, 6.0f), txt (name) + " (" + key + ")",
             [this, ticks, done] { project.setDuration (ticks); done(); },
             [this, ticks] { return project.tool == Tool::Note && project.durationTicks == ticks; });
    };

    add ([] (juce::Graphics& g, juce::Rectangle<float> r)
         {
             juce::Path arrow;
             const auto c = r.getCentre();
             arrow.startNewSubPath (c.x - 5, c.y - 9);
             arrow.lineTo (c.x - 5, c.y + 7);
             arrow.lineTo (c.x - 1, c.y + 3);
             arrow.lineTo (c.x + 2, c.y + 9);
             arrow.lineTo (c.x + 4, c.y + 8);
             arrow.lineTo (c.x + 1, c.y + 2);
             arrow.lineTo (c.x + 6, c.y + 2);
             arrow.closeSubPath();
             g.fillPath (arrow);
         },
         txt ("Flecha: seleccionar y mover notas (V)"),
         [this, done] { project.tool = Tool::Select; project.notifyChanged (false); done(); },
         [this] { return project.tool == Tool::Select; });
    figure (glyph::noteWhole, kPPQ * 4, "Redonda", "1");

    add (glyphDrawer (glyph::noteQuarter, 6.0f), txt ("Lápiz: escribir notas con el ratón (N)"),
         [this, done] { project.tool = Tool::Note; project.notifyChanged (false); done(); },
         [this] { return project.tool == Tool::Note; });
    figure (glyph::noteHalf, kPPQ * 2, "Blanca", "2");

    add ([] (juce::Graphics& g, juce::Rectangle<float> r)
         {
             const auto c = r.getCentre();
             juce::Path eraser;
             eraser.addRoundedRectangle (c.x - 9, c.y - 5, 18, 10, 2.0f);
             eraser.applyTransform (juce::AffineTransform::rotation (-0.6f, c.x, c.y));
             g.setColour (juce::Colour (0xffe07a8a));
             g.fillPath (eraser);
             g.setColour (juce::Colours::black);
             g.strokePath (eraser, juce::PathStrokeType (1.0f));
         },
         txt ("Goma: borrar notas con un clic (X)"),
         [this, done] { project.tool = Tool::Eraser; project.notifyChanged (false); done(); },
         [this] { return project.tool == Tool::Eraser; });
    figure (glyph::noteQuarter, kPPQ, "Negra", "4");

    add (glyphDrawer (glyph::sharp, 7.0f), txt ("Sostenido: a la selección o a la próxima nota (+)"),
         [this, done] { project.applyAccidentalToSelection (1); done(); },
         [this] { return project.pendingAccidental == 1; });
    figure (glyph::note8, kPPQ / 2, "Corchea", "8");

    add (glyphDrawer (glyph::flat, 7.0f), txt ("Bemol: a la selección o a la próxima nota (-)"),
         [this, done] { project.applyAccidentalToSelection (-1); done(); },
         [this] { return project.pendingAccidental == -1; });
    figure (glyph::note16, kPPQ / 4, "Semicorchea", "6");

    add (glyphDrawer (glyph::natural, 7.0f), txt ("Becuadro: a la selección o a la próxima nota (=)"),
         [this, done] { project.applyAccidentalToSelection (2); done(); },
         [this] { return project.pendingAccidental == 2; });
    figure (glyph::note32, kPPQ / 8, "Fusa", "3");

    add (glyphDrawer (glyph::dot, 10.0f), txt ("Puntillo (.)"),
         [this, done] { project.toggleDot(); done(); },
         [this] { return project.dotted; });

    add (glyphDrawer (glyph::tuplet3, 9.0f), txt ("Tresillo (T)"),
         [this, done] { project.toggleTriplet(); done(); },
         [this] { return project.triplet; });
}

void Palette::add (std::function<void (juce::Graphics&, juce::Rectangle<float>)> drawer, const juce::String& tooltip,
                   std::function<void()> action, std::function<bool()> isOn)
{
    auto* b = buttons.add (new PaletteButton (std::move (drawer), std::move (isOn)));
    b->setTooltip (tooltip);
    b->onClick = std::move (action);
    addAndMakeVisible (b);
}

Palette::~Palette() = default;

void Palette::refresh()
{
    for (auto* b : buttons)
        b->repaint();
}

void Palette::paint (juce::Graphics& g)
{
    g.fillAll (juce::Colour (0xffd9d5cc));
    g.setColour (juce::Colour (0xffb5b0a5));
    g.drawVerticalLine (getWidth() - 1, 0.0f, (float) getHeight());
}

void Palette::resized()
{
    for (int i = 0; i < buttons.size(); ++i)
    {
        const int column = i % 2, row = i / 2;
        buttons[i]->setBounds (5 + column * buttonSize, 6 + row * buttonSize + (row >= 3 ? 8 : 0), buttonSize, buttonSize);
    }
}
} // namespace ss
