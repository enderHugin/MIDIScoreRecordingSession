// InstrumentChooser.cpp
#include "InstrumentChooser.h"
#include "Style.h"
#include "../model/Song.h"

namespace ss
{
juce::String InstrumentChooser::kindTitle (Kind k)
{
    switch (k)
    {
        case Kind::SoundFont: return txt ("General MIDI");
        case Kind::Fm:        return txt ("Sintetizador FM");
        case Kind::Samples:   return txt ("Muestras");
        case Kind::Plugin:    return txt ("Plugins VST3");
        case Kind::MidiPort:  return txt ("Aparato MIDI");
    }
    return {};
}

juce::String InstrumentChooser::kindHelp (Kind k)
{
    switch (k)
    {
        case Kind::SoundFont: return txt ("Los 128 instrumentos de siempre, con sonidos grabados (SoundFont) o, si no hay, con el sintetizador interno.");
        case Kind::Fm:        return txt ("Sonidos del sintetizador interno (de fábrica y los que guardes). Se retocan en su ventana.");
        case Kind::Samples:   return txt ("Sonidos grabados: WAV, AIFF, FLAC, OGG, MP3, IFF/8SVX, S3I, XI, ITS, ITI. En su ventana se ponen el bucle, las teclas, la envolvente...");
        case Kind::Plugin:    return txt ("Instrumentos VST3 instalados en el ordenador.");
        case Kind::MidiPort:  return txt ("Un teclado, un módulo o un sintetizador de fuera (o el de Windows), por un puerto MIDI.");
    }
    return {};
}

InstrumentChooser::InstrumentChooser (Source s) : source (std::move (s))
{
    for (auto k : order)
    {
        auto* b = kindButtons.add (new juce::TextButton (TrackActions::kindTag (k) + "   " + kindTitle (k)));
        b->setClickingTogglesState (false);
        b->setRadioGroupId (7101);
        b->onClick = [this, k] { showKind (k); };
        addAndMakeVisible (b);
    }
    heading.setFont (juce::FontOptions (15.0f, juce::Font::bold));
    addAndMakeVisible (heading);
    help.setFont (juce::FontOptions (13.0f));
    help.setJustificationType (juce::Justification::topLeft);
    help.setMinimumHorizontalScale (1.0f);
    emptyNote.setJustificationType (juce::Justification::centred);
    emptyNote.setColour (juce::Label::textColourId, juce::Colours::grey);
    emptyNote.setInterceptsMouseClicks (false, false);
    addAndMakeVisible (help);
    list.setModel (this);
    list.setRowHeight (24);
    addAndMakeVisible (list);
    addChildComponent (emptyNote);
    shown = source.currentKind ? source.currentKind() : Kind::SoundFont;
    setSize (760, 520);
    showKind (shown);
}

void InstrumentChooser::showKind (Kind k)
{
    shown = k;
    for (int i = 0; i < kindButtons.size(); ++i)
        kindButtons[i]->setToggleState (order[i] == k, juce::dontSendNotification);
    actionButtons.clear();
    const auto names = source.actions ? source.actions (k) : juce::StringArray();
    for (int i = 0; i < names.size(); ++i)
    {
        // Lo que es con los demás (explorar los de otros, publicar el tuyo): botón de Social
        const bool social = names[i] == txt ("Explorar otros") || names[i] == txt ("Publicar este");
        auto* b = actionButtons.add (social ? new style::SocialButton (names[i]) : new juce::TextButton (names[i]));
        b->onClick = [this, k, i] { if (source.act) source.act (k, i); refresh(); };
        addAndMakeVisible (b);
    }
    help.setText (kindHelp (k), juce::dontSendNotification);
    refresh();
    resized();
}

void InstrumentChooser::refresh()
{
    rows = source.items ? source.items (shown) : juce::StringArray();
    playingRow = source.currentKind && source.currentKind() == shown && source.currentRow ? source.currentRow (shown) : -1;
    heading.setText (source.heading ? source.heading() : juce::String(), juce::dontSendNotification);
    list.updateContent();
    if (playingRow >= 0)
    {
        list.selectRow (playingRow, true, true);
        list.scrollToEnsureRowIsOnscreen (playingRow);
    }
    else
        list.deselectAllRows();
    emptyNote.setText (shown == Kind::Samples ? txt ("Aquí salen los sonidos que vayas abriendo.\nPara empezar: «Abrir archivo...»")
                     : shown == Kind::Plugin ? txt ("No hay plugins de instrumento: «Buscar plugins VST3...»")
                     : txt ("No hay ninguno"), juce::dontSendNotification);
    emptyNote.setVisible (rows.isEmpty());
    repaint();
}

void InstrumentChooser::paintListBoxItem (int row, juce::Graphics& g, int width, int height, bool selected)
{
    if (row < 0 || row >= rows.size())
        return;
    const auto bg = selected ? style::selectionColour() : (row % 2 ? juce::Colours::white : juce::Colour (0xfff4f5f7));
    g.fillAll (bg);
    auto r = juce::Rectangle<int> (width, height).reduced (8, 0);
    if (row == playingRow)
    {
        g.setColour (TrackActions::kindColour (shown));
        g.fillEllipse (r.removeFromLeft (10).withSizeKeepingCentre (8, 8).toFloat());
        r.removeFromLeft (6);
    }
    g.setColour (style::readable (juce::Colours::black, bg));
    g.setFont (juce::FontOptions (14.0f, row == playingRow ? juce::Font::bold : juce::Font::plain));
    g.drawText (rows[row], r, juce::Justification::centredLeft, true);
}

void InstrumentChooser::listBoxItemClicked (int row, const juce::MouseEvent&)
{
    if (source.choose && row >= 0 && row < rows.size())
        source.choose (shown, row);
    refresh();
}

void InstrumentChooser::listBoxItemDoubleClicked (int row, const juce::MouseEvent& e)
{
    juce::ignoreUnused (row, e);
    if (source.close) source.close();
}

void InstrumentChooser::returnKeyPressed (int row)
{
    if (source.choose && row >= 0 && row < rows.size())
        source.choose (shown, row);
    if (source.close) source.close();
}

void InstrumentChooser::paint (juce::Graphics& g)
{
    style::fillSurface (g, style::windowFace());
    // La marca de color de cada tipo, junto a su botón
    for (int i = 0; i < kindButtons.size(); ++i)
    {
        const auto b = kindButtons[i]->getBounds();
        g.setColour (TrackActions::kindColour (order[i]));
        g.fillRoundedRectangle (juce::Rectangle<float> (6.0f, (float) b.getHeight() - 10.0f).withPosition ((float) b.getX() - 10.0f, (float) b.getY() + 5.0f), 2.0f);
    }
    heading.setColour (juce::Label::textColourId, style::readable (juce::Colours::black, style::windowFace()));
    help.setColour (juce::Label::textColourId, style::readable (juce::Colour (0xff303030), style::windowFace()));
}

void InstrumentChooser::resized()
{
    auto r = getLocalBounds().reduced (12);
    auto left = r.removeFromLeft (200);
    r.removeFromLeft (12);
    left.removeFromLeft (14);
    for (auto* b : kindButtons)
    {
        b->setBounds (left.removeFromTop (40));
        left.removeFromTop (6);
    }
    heading.setBounds (r.removeFromTop (24));
    help.setBounds (r.removeFromTop (40));
    r.removeFromTop (4);
    auto buttons = r.removeFromBottom (30);
    r.removeFromBottom (8);
    list.setBounds (r);
    emptyNote.setBounds (r);
    // Cada botón a su ancho; si no caben todos, se reparten el sitio (sin que se quede ninguno fuera)
    int total = 0;
    for (auto* b : actionButtons)
        total += b->getBestWidthForHeight (30) + 20 + 8 + (dynamic_cast<style::SocialButton*> (b) != nullptr ? 30 : 0);
    const float shrink = total > buttons.getWidth() ? (float) buttons.getWidth() / (float) total : 1.0f;
    for (auto* b : actionButtons)
    {
        b->setBounds (buttons.removeFromLeft ((int) ((float) (b->getBestWidthForHeight (30) + 20 + (dynamic_cast<style::SocialButton*> (b) != nullptr ? 30 : 0)) * shrink)));
        buttons.removeFromLeft ((int) (8 * shrink));
    }
}
} // namespace ss
