// TrackPanels.cpp
#include "TrackPanels.h"
#include <juce_audio_basics/juce_audio_basics.h>

namespace ss
{
namespace
{
const juce::Colour panelColour { 0xffd9d5cc };
const juce::Colour selectedColour { 0xffc9dcf0 };

void drawMeter (juce::Graphics& g, juce::Rectangle<float> r, float level)
{
    g.setColour (juce::Colour (0xff202020));
    g.fillRect (r);
    const float db = juce::Decibels::gainToDecibels (level, -60.0f);
    const float proportion = juce::jlimit (0.0f, 1.0f, (db + 60.0f) / 66.0f);
    auto lit = r.reduced (1.0f).removeFromBottom ((r.getHeight() - 2.0f) * proportion);
    juce::ColourGradient grad (juce::Colours::red, r.getX(), r.getY(), juce::Colour (0xff35c03e), r.getX(), r.getBottom(), false);
    grad.addColour (0.25, juce::Colours::yellow);
    g.setGradientFill (grad);
    g.fillRect (lit);
}

void noFocus (std::initializer_list<juce::Component*> components)
{
    for (auto* c : components)
        c->setWantsKeyboardFocus (false);
}
} // namespace

//==============================================================================
TrackHeader::TrackHeader (Project& p, TrackActions& a, int i) : project (p), actions (a), index (i)
{
    name.setEditable (false, true, false);
    name.setFont (juce::FontOptions (14.0f, juce::Font::bold));
    name.setTooltip ("Doble clic para cambiar el nombre");
    name.onTextChange = [this]
    {
        if (auto* t = index < (int) project.song.tracks.size() ? &project.song.tracks[(size_t) index] : nullptr)
        {
            t->name = name.getText();
            project.notifyChanged();
        }
    };
    addAndMakeVisible (name);

    clef.addItem ("Clave de sol", 1);
    clef.addItem ("Clave de fa", 2);
    clef.addItem ("Piano (sol + fa)", 3);
    clef.onChange = [this]
    {
        if (index >= (int) project.song.tracks.size()) return;
        auto& t = project.song.tracks[(size_t) index];
        const auto newClef = (Clef) (clef.getSelectedId() - 1);
        if (clef.getSelectedId() > 0 && newClef != t.clef)
        {
            t.clef = newClef;
            project.dirty = true;
            project.structureChanged();
        }
    };
    addAndMakeVisible (clef);
    noFocus ({ &clef });
    refresh();
}

void TrackHeader::refresh()
{
    if (index >= (int) project.song.tracks.size())
        return;
    const auto& t = project.song.tracks[(size_t) index];
    if (! name.isBeingEdited())
        name.setText (t.name, juce::dontSendNotification);
    clef.setSelectedId ((int) t.clef + 1, juce::dontSendNotification);
    repaint();
}

void TrackHeader::paint (juce::Graphics& g)
{
    g.fillAll (index == project.currentTrack ? selectedColour : panelColour);
    g.setColour (juce::Colour (0xffb5b0a5));
    g.drawHorizontalLine (getHeight() - 1, 0.0f, (float) getWidth());
    g.drawVerticalLine (getWidth() - 1, 0.0f, (float) getHeight());

    g.setColour (juce::Colours::black.withAlpha (0.55f));
    g.setFont (juce::FontOptions (11.0f));
    g.drawText ("Pista " + juce::String (index + 1), getLocalBounds().reduced (8, 6).removeFromBottom (14),
                juce::Justification::bottomLeft);
}

void TrackHeader::resized()
{
    auto r = getLocalBounds().reduced (6, 8);
    name.setBounds (r.removeFromTop (22));
    r.removeFromTop (4);
    clef.setBounds (r.removeFromTop (22));
}

void TrackHeader::mouseDown (const juce::MouseEvent&)
{
    if (actions.select) actions.select (index);
}

//==============================================================================
MixerStrip::MixerStrip (Project& p, TrackActions& a, int i) : project (p), actions (a), index (i)
{
    name.setJustificationType (juce::Justification::centred);
    name.setFont (juce::FontOptions (12.0f, juce::Font::bold));
    name.setInterceptsMouseClicks (false, false);
    addAndMakeVisible (name);

    instrument.setTooltip ("Elegir instrumento (sintetizador interno o plugin VST3)");
    instrument.onClick = [this] { if (actions.chooseInstrument) actions.chooseInstrument (index, instrument); };
    addAndMakeVisible (instrument);

    editor.setTooltip ("Abrir la ventana del plugin (Ctrl+I)");
    editor.onClick = [this] { if (actions.openEditor) actions.openEditor (index); };
    addAndMakeVisible (editor);

    pan.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    pan.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    pan.setRange (-1.0, 1.0, 0.01);
    pan.setDoubleClickReturnValue (true, 0.0);
    pan.setTooltip ("Panorama (doble clic = centro)");
    pan.onValueChange = [this]
    {
        if (index < (int) project.song.tracks.size())
        {
            project.song.tracks[(size_t) index].pan = (float) pan.getValue();
            project.notifyChanged();
        }
    };
    addAndMakeVisible (pan);

    for (auto* b : { &mute, &solo })
    {
        b->setClickingTogglesState (true);
        addAndMakeVisible (b);
    }
    mute.setColour (juce::TextButton::buttonOnColourId, juce::Colour (0xffe0a020));
    solo.setColour (juce::TextButton::buttonOnColourId, juce::Colour (0xff40b050));
    mute.setTooltip ("Silenciar");
    solo.setTooltip ("Solo");
    mute.onClick = [this]
    {
        if (index < (int) project.song.tracks.size())
        {
            project.song.tracks[(size_t) index].mute = mute.getToggleState();
            project.notifyChanged();
        }
    };
    solo.onClick = [this]
    {
        if (index < (int) project.song.tracks.size())
        {
            project.song.tracks[(size_t) index].solo = solo.getToggleState();
            project.notifyChanged();
        }
    };

    for (int c = 1; c <= 16; ++c)
        channel.addItem ("Canal " + juce::String (c), c);
    channel.setTooltip (txt ("Canal MIDI (útil con instrumentos multitímbricos como Philharmonik)"));
    channel.onChange = [this]
    {
        if (index < (int) project.song.tracks.size() && channel.getSelectedId() > 0)
        {
            project.song.tracks[(size_t) index].channel = channel.getSelectedId();
            project.notifyChanged();
        }
    };
    addAndMakeVisible (channel);

    volume.setSliderStyle (juce::Slider::LinearVertical);
    volume.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    volume.setRange (0.0, 1.2, 0.01);
    volume.setDoubleClickReturnValue (true, 0.8);
    volume.setTooltip ("Volumen");
    volume.onValueChange = [this]
    {
        if (index < (int) project.song.tracks.size())
        {
            project.song.tracks[(size_t) index].volume = (float) volume.getValue();
            project.notifyChanged();
        }
    };
    addAndMakeVisible (volume);

    noFocus ({ &instrument, &editor, &pan, &mute, &solo, &channel, &volume });
    refresh();
}

void MixerStrip::refresh()
{
    if (index >= (int) project.song.tracks.size())
        return;
    const auto& t = project.song.tracks[(size_t) index];
    name.setText (t.name, juce::dontSendNotification);
    instrument.setButtonText (actions.instrumentName ? actions.instrumentName (index) : juce::String());
    pan.setValue (t.pan, juce::dontSendNotification);
    volume.setValue (t.volume, juce::dontSendNotification);
    mute.setToggleState (t.mute, juce::dontSendNotification);
    solo.setToggleState (t.solo, juce::dontSendNotification);
    channel.setSelectedId (t.channel, juce::dontSendNotification);
    repaint();
}

void MixerStrip::updateMeter()
{
    const float l = actions.level ? actions.level (index) : 0.0f;
    if (std::abs (l - meter) > 0.001f)
    {
        meter = l;
        repaint (getLocalBounds().withTrimmedLeft (getWidth() - 22));
    }
}

void MixerStrip::paint (juce::Graphics& g)
{
    g.fillAll (index == project.currentTrack ? selectedColour : panelColour);
    g.setColour (juce::Colour (0xffb5b0a5));
    g.drawVerticalLine (getWidth() - 1, 0.0f, (float) getHeight());
    drawMeter (g, juce::Rectangle<float> ((float) getWidth() - 18.0f, 150.0f, 8.0f, (float) getHeight() - 158.0f), meter);

    g.setColour (juce::Colours::black.withAlpha (0.6f));
    g.setFont (juce::FontOptions (10.0f));
    g.drawText ("Pan", juce::Rectangle<int> (6, 98, 30, 12), juce::Justification::centredLeft);
}

void MixerStrip::resized()
{
    auto r = getLocalBounds().reduced (5);
    name.setBounds (r.removeFromTop (18));
    r.removeFromTop (2);
    instrument.setBounds (r.removeFromTop (24));
    r.removeFromTop (2);
    editor.setBounds (r.removeFromTop (20));
    r.removeFromTop (4);
    channel.setBounds (r.removeFromTop (20));
    r.removeFromTop (4);
    auto row = r.removeFromTop (40);
    pan.setBounds (row.removeFromLeft (40).withTrimmedTop (6));
    row.removeFromLeft (4);
    mute.setBounds (row.removeFromTop (19).removeFromLeft (26));
    row.removeFromTop (2);
    solo.setBounds (row.removeFromTop (19).removeFromLeft (26));
    r.removeFromTop (4);
    volume.setBounds (r.withTrimmedRight (20));
}

void MixerStrip::mouseDown (const juce::MouseEvent&)
{
    if (actions.select) actions.select (index);
}

//==============================================================================
MasterStrip::MasterStrip()
{
    volume.setSliderStyle (juce::Slider::LinearVertical);
    volume.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    volume.setRange (0.0, 1.2, 0.01);
    volume.setValue (1.0, juce::dontSendNotification);
    volume.setDoubleClickReturnValue (true, 1.0);
    volume.setWantsKeyboardFocus (false);
    volume.onValueChange = [this] { if (onVolume) onVolume ((float) volume.getValue()); };
    addAndMakeVisible (volume);
}

void MasterStrip::updateMeter()
{
    const float l = level ? level() : 0.0f;
    if (std::abs (l - meter) > 0.001f)
    {
        meter = l;
        repaint();
    }
}

void MasterStrip::paint (juce::Graphics& g)
{
    g.fillAll (juce::Colour (0xffc8c3b8));
    g.setColour (juce::Colours::black);
    g.setFont (juce::FontOptions (13.0f, juce::Font::bold));
    g.drawText ("MASTER", getLocalBounds().removeFromTop (26), juce::Justification::centred);
    drawMeter (g, juce::Rectangle<float> ((float) getWidth() - 22.0f, 34.0f, 12.0f, (float) getHeight() - 42.0f), meter);
}

void MasterStrip::resized()
{
    volume.setBounds (getLocalBounds().withTrimmedTop (30).withTrimmedBottom (6).withTrimmedRight (26));
}
} // namespace ss
