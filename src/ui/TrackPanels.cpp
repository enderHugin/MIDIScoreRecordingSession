// TrackPanels.cpp
#include "TrackPanels.h"
#include <juce_audio_basics/juce_audio_basics.h>

namespace ss
{
namespace
{
const juce::Colour face { 0xffd4d0c8 };

void bevel (juce::Graphics& g, juce::Rectangle<float> r, bool sunken)
{
    g.setColour (sunken ? juce::Colour (0xff808080) : juce::Colours::white);
    g.fillRect (r.getX(), r.getY(), r.getWidth(), 1.0f);
    g.fillRect (r.getX(), r.getY(), 1.0f, r.getHeight());
    g.setColour (sunken ? juce::Colours::white : juce::Colour (0xff808080));
    g.fillRect (r.getX(), r.getBottom() - 1.0f, r.getWidth(), 1.0f);
    g.fillRect (r.getRight() - 1.0f, r.getY(), 1.0f, r.getHeight());
}

/** Medidor de LEDs vertical, como el de cada pista en Midisoft. */
void drawLeds (juce::Graphics& g, juce::Rectangle<float> r, float level, bool enabled)
{
    const int segments = 8;
    const float db = juce::Decibels::gainToDecibels (level, -60.0f);
    const int lit = enabled ? juce::jlimit (0, segments, (int) std::ceil ((db + 54.0f) / 6.0f)) : 0;
    const float h = r.getHeight() / segments;
    for (int i = 0; i < segments; ++i)
    {
        const auto seg = juce::Rectangle<float> (r.getX(), r.getBottom() - (i + 1) * h + 1.0f, r.getWidth(), h - 2.0f);
        const auto on = i >= segments - 1 ? juce::Colours::red : (i >= segments - 3 ? juce::Colours::yellow : juce::Colour (0xff30e040));
        g.setColour (i < lit ? on : juce::Colour (0xff707070));
        g.fillRect (seg);
    }
}
} // namespace

//==============================================================================
Knob::Knob (const juce::String& l) : label (l)
{
    setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    setRotaryParameters (juce::MathConstants<float>::pi * 1.2f, juce::MathConstants<float>::pi * 2.8f, true);
    setWantsKeyboardFocus (false);
}

void Knob::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    auto knob = r.removeFromLeft (juce::jmin (r.getHeight(), 18.0f)).reduced (1.0f);
    g.setColour (juce::Colour (0xffe8e8e8));
    g.fillEllipse (knob);
    g.setColour (juce::Colour (0xff404040));
    g.drawEllipse (knob, 1.0f);

    const auto range = getRange();
    const double proportion = (getValue() - range.getStart()) / juce::jmax (1.0e-9, range.getLength());
    const auto params = getRotaryParameters();
    const float angle = params.startAngleRadians + (float) proportion * (params.endAngleRadians - params.startAngleRadians);
    const auto c = knob.getCentre();
    const float radius = knob.getWidth() * 0.5f - 2.0f;
    g.drawLine (c.x, c.y, c.x + radius * std::sin (angle), c.y - radius * std::cos (angle), 1.6f);

    g.setColour (juce::Colours::black);
    g.setFont (juce::FontOptions (10.0f));
    g.drawText (label, r.withTrimmedLeft (2), juce::Justification::centredLeft);
}

//==============================================================================
class MixerStrip::SquareButton : public juce::Button
{
public:
    SquareButton (const juce::String& name, juce::Colour c) : juce::Button (name), colour (c)
    {
        setClickingTogglesState (true);
        setWantsKeyboardFocus (false);
    }

    void paintButton (juce::Graphics& g, bool, bool down) override
    {
        auto r = getLocalBounds().toFloat();
        auto box = r.removeFromLeft (12).withSizeKeepingCentre (10, 10);
        g.setColour (getToggleState() ? colour : colour.withMultipliedBrightness (0.45f).withMultipliedSaturation (0.5f));
        g.fillRect (box);
        bevel (g, box, ! (getToggleState() || down));
        g.setColour (juce::Colours::black);
        g.setFont (juce::FontOptions (10.0f));
        g.drawText (getName(), r.withTrimmedLeft (2), juce::Justification::centredLeft);
    }

private:
    juce::Colour colour;
};

MixerStrip::MixerStrip (Project& p, TrackActions& a, int i) : project (p), actions (a), index (i)
{
    mute = std::make_unique<SquareButton> ("Mute", juce::Colour (0xffffe000));
    solo = std::make_unique<SquareButton> ("Solo", juce::Colour (0xff2060ff));
    rec = std::make_unique<SquareButton> ("Rec", juce::Colour (0xffff2020));
    mute->setTooltip ("Silenciar la pista");
    solo->setTooltip ("Escuchar solo esta pista");
    rec->setTooltip (txt ("Grabar en esta pista al pulsar Grabar"));

    auto onTrack = [this] (std::function<void (Track&)> fn)
    {
        return [this, fn]
        {
            if (auto* t = track())
            {
                fn (*t);
                project.notifyChanged();
            }
        };
    };

    chorus.setRange (0, 127, 1);
    reverb.setRange (0, 127, 1);
    pan.setRange (-1.0, 1.0, 0.01);
    pan.setDoubleClickReturnValue (true, 0.0);
    chorus.setTooltip ("Chorus (efecto de coro)");
    reverb.setTooltip ("Reverb (efecto de sala)");
    pan.setTooltip ("Panorama: izquierda / derecha (doble clic = centro)");
    chorus.onValueChange = onTrack ([this] (Track& t) { t.chorus = (int) chorus.getValue(); });
    reverb.onValueChange = onTrack ([this] (Track& t) { t.reverb = (int) reverb.getValue(); });
    pan.onValueChange = onTrack ([this] (Track& t) { t.pan = (float) pan.getValue(); });
    mute->onClick = onTrack ([this] (Track& t) { t.mute = mute->getToggleState(); });
    solo->onClick = onTrack ([this] (Track& t) { t.solo = solo->getToggleState(); });
    rec->onClick = onTrack ([this] (Track& t) { t.record = rec->getToggleState(); });

    volume.setSliderStyle (juce::Slider::LinearVertical);
    volume.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    volume.setRange (0.0, 1.2, 0.01);
    volume.setDoubleClickReturnValue (true, 0.8);
    volume.setTooltip ("Volumen");
    volume.setWantsKeyboardFocus (false);
    volume.onValueChange = onTrack ([this] (Track& t) { t.volume = (float) volume.getValue(); });

    for (auto* c : std::initializer_list<juce::Component*> { &chorus, &reverb, &pan, mute.get(), solo.get(), rec.get(), &volume })
        addAndMakeVisible (c);

    setTooltip (txt ("Clic en el instrumento: elegir plugin. Clic en FX: efectos de inserción. "
                     "Doble clic en el nombre: ajustes de la pista (salida, canal)"));
    refresh();
}

MixerStrip::~MixerStrip() = default;

Track* MixerStrip::track()
{
    return index < (int) project.song.tracks.size() ? &project.song.tracks[(size_t) index] : nullptr;
}

void MixerStrip::refresh()
{
    auto* t = track();
    if (t == nullptr)
        return;
    chorus.setValue (t->chorus, juce::dontSendNotification);
    reverb.setValue (t->reverb, juce::dontSendNotification);
    pan.setValue (t->pan, juce::dontSendNotification);
    volume.setValue (t->volume, juce::dontSendNotification);
    mute->setToggleState (t->mute, juce::dontSendNotification);
    solo->setToggleState (t->solo, juce::dontSendNotification);
    rec->setToggleState (t->record, juce::dontSendNotification);
    repaint();
}

void MixerStrip::updateMeter()
{
    const float l = actions.level ? actions.level (index) : 0.0f;
    if (std::abs (l - meter) > 0.002f)
    {
        meter = l;
        repaint (meterArea);
    }
}

void MixerStrip::paint (juce::Graphics& g)
{
    g.fillAll (face); // la pista elegida se ve en el nombre (fondo azul oscuro)
    bevel (g, getLocalBounds().toFloat().reduced (1.0f), false);

    drawLeds (g, meterArea.toFloat(), meter, ! actions.showMeters || actions.showMeters());

    auto* t = track();
    if (t == nullptr)
        return;

    // Efectos de inserción
    g.setFont (juce::FontOptions (11.0f));
    g.setColour (juce::Colour (0xffe8e6e0));
    g.fillRect (fxArea);
    bevel (g, fxArea.toFloat(), true);
    {
        const auto summary = actions.insertSummary ? actions.insertSummary (index) : juce::String();
        g.setColour (summary.isEmpty() ? juce::Colour (0xff707070) : juce::Colours::black);
        g.drawText ("FX: " + (summary.isEmpty() ? juce::String ("-") : summary), fxArea.reduced (2, 0),
                    juce::Justification::centredLeft, true);
    }

    // Instrumento y nombre (como "PianoGrd" y "1 Piano H" en Midisoft)
    g.setColour (juce::Colours::white);
    g.fillRect (instrumentArea);
    bevel (g, instrumentArea.toFloat(), true);
    g.setColour (juce::Colours::black);
    g.drawText (actions.instrumentName ? actions.instrumentName (index) : juce::String(),
                instrumentArea.reduced (2, 0), juce::Justification::centredLeft, true);

    g.setColour (index == project.currentTrack ? juce::Colour (0xff000080) : juce::Colours::white);
    g.fillRect (nameArea);
    bevel (g, nameArea.toFloat(), true);
    g.setColour (index == project.currentTrack ? juce::Colours::white : juce::Colours::black);
    g.drawText (juce::String (index + 1) + " " + t->name, nameArea.reduced (2, 0), juce::Justification::centredLeft, true);
}

void MixerStrip::resized()
{
    auto r = getLocalBounds().reduced (4);
    nameArea = r.removeFromBottom (16);
    r.removeFromBottom (1);
    instrumentArea = r.removeFromBottom (16);
    r.removeFromBottom (1);
    fxArea = r.removeFromBottom (16);
    r.removeFromBottom (3);

    auto top = r.removeFromTop (60);
    meterArea = top.removeFromLeft (10).withTrimmedTop (2);
    top.removeFromLeft (4);
    chorus.setBounds (top.removeFromTop (20));
    reverb.setBounds (top.removeFromTop (20));
    pan.setBounds (top.removeFromTop (20));

    auto bottom = r;
    volume.setBounds (bottom.removeFromLeft (24));
    bottom.removeFromLeft (4);
    bottom = bottom.withSizeKeepingCentre (bottom.getWidth(), 60);
    mute->setBounds (bottom.removeFromTop (20));
    solo->setBounds (bottom.removeFromTop (20));
    rec->setBounds (bottom.removeFromTop (20));
}

void MixerStrip::mouseDown (const juce::MouseEvent& e)
{
    if (actions.select) actions.select (index);
    if (instrumentArea.contains (e.getPosition()) && actions.instrumentMenu)
        actions.instrumentMenu (index);
    else if (fxArea.contains (e.getPosition()) && actions.insertMenu)
        actions.insertMenu (index);
}

void MixerStrip::mouseDoubleClick (const juce::MouseEvent& e)
{
    if (instrumentArea.contains (e.getPosition()) || fxArea.contains (e.getPosition()))
        return;
    if (actions.trackSettings)
        actions.trackSettings (index);
}

//==============================================================================
MasterStrip::MasterStrip()
{
    for (auto* k : { &reverb, &chorus })
    {
        k->setRange (0.0, 1.0, 0.01);
        k->setValue (1.0, juce::dontSendNotification);
        k->onValueChange = [this] { if (onEffects) onEffects ((float) reverb.getValue(), (float) chorus.getValue()); };
        addAndMakeVisible (k);
    }
    reverb.setTooltip ("Reverb general");
    chorus.setTooltip ("Chorus general");

    volume.setSliderStyle (juce::Slider::LinearVertical);
    volume.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    volume.setRange (0.0, 1.2, 0.01);
    volume.setValue (1.0, juce::dontSendNotification);
    volume.setDoubleClickReturnValue (true, 1.0);
    volume.setWantsKeyboardFocus (false);
    volume.setTooltip ("Volumen general (Master)");
    volume.onValueChange = [this] { if (onVolume) onVolume ((float) volume.getValue()); };
    addAndMakeVisible (volume);
}

void MasterStrip::updateMeter()
{
    const float l = level ? level() : 0.0f;
    if (std::abs (l - meter) > 0.002f)
    {
        meter = l;
        repaint();
    }
}

void MasterStrip::paint (juce::Graphics& g)
{
    g.fillAll (face);
    bevel (g, getLocalBounds().toFloat().reduced (1.0f), false);

    auto r = getLocalBounds().reduced (6);
    auto logo = r.removeFromRight (26);
    g.setColour (juce::Colours::black);
    g.setFont (juce::FontOptions (juce::Font::getDefaultSerifFontName(), 15.0f, juce::Font::bold));
    const juce::String letters ("SCORE");
    const float lh = (float) logo.getHeight() / (float) (letters.length() + 1);
    for (int i = 0; i < letters.length(); ++i)
        g.drawText (juce::String::charToString (letters[i]), logo.getX(), (int) (logo.getY() + i * lh), logo.getWidth(), (int) lh,
                    juce::Justification::centred);
    g.setColour (juce::Colour (0xff00b0c0));
    g.fillEllipse ((float) logo.getCentreX() - 6.0f, logo.getY() + letters.length() * lh + 2.0f, 12.0f, 12.0f);

    g.setColour (juce::Colours::black);
    g.setFont (juce::FontOptions (11.0f));
    g.drawText ("Master", juce::Rectangle<int> (r.getX() + 40, r.getBottom() - 14, 50, 14), juce::Justification::centred);
    drawLeds (g, juce::Rectangle<float> ((float) r.getX() + 94, (float) r.getY() + 54, 10.0f, (float) r.getHeight() - 70), meter, true);
}

void MasterStrip::resized()
{
    auto r = getLocalBounds().reduced (6);
    r.removeFromRight (26);
    reverb.setBounds (r.getX(), r.getY() + 2, 90, 22);
    chorus.setBounds (r.getX(), r.getY() + 26, 90, 22);
    volume.setBounds (r.getX() + 52, r.getY() + 52, 26, r.getHeight() - 68);
}
} // namespace ss
