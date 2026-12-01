// TransportBar.cpp
#include "TransportBar.h"
#include "../model/Notation.h"

namespace ss
{
class TransportBar::IconButton : public juce::Button
{
public:
    enum class Icon { Rewind, Stop, Play };
    IconButton (Icon i, const juce::String& tip) : juce::Button (tip), icon (i)
    {
        setTooltip (tip);
        setWantsKeyboardFocus (false);
    }

    bool active = false;

    void paintButton (juce::Graphics& g, bool over, bool down) override
    {
        auto r = getLocalBounds().toFloat().reduced (1.0f);
        g.setColour (active ? juce::Colour (0xffbfe7c4) : juce::Colour (over ? 0xfff4f1ea : 0xffe6e2d9));
        g.fillRoundedRectangle (r, 3.0f);
        g.setColour (juce::Colour (0xff8f8a80));
        g.drawRoundedRectangle (r, 3.0f, down ? 2.0f : 1.0f);

        const auto c = r.getCentre();
        juce::Path p;
        if (icon == Icon::Play)
        {
            p.addTriangle (c.x - 6, c.y - 8, c.x - 6, c.y + 8, c.x + 8, c.y);
            g.setColour (juce::Colour (0xff1f8a2e));
        }
        else if (icon == Icon::Stop)
        {
            p.addRectangle (c.x - 6, c.y - 6, 12, 12);
            g.setColour (juce::Colour (0xff222222));
        }
        else
        {
            p.addRectangle (c.x - 9, c.y - 7, 2.5f, 14);
            p.addTriangle (c.x + 1, c.y - 7, c.x + 1, c.y + 7, c.x - 7, c.y);
            p.addTriangle (c.x + 9, c.y - 7, c.x + 9, c.y + 7, c.x + 1, c.y);
            g.setColour (juce::Colour (0xff222222));
        }
        g.fillPath (p);
    }

private:
    Icon icon;
};

/** Contador estilo pantalla LCD: Compás : Tiempo : Tick. */
class TransportBar::Counter : public juce::Component
{
public:
    juce::String text { "001:1:000" };

    void paint (juce::Graphics& g) override
    {
        auto r = getLocalBounds().toFloat();
        g.setColour (juce::Colour (0xff101a12));
        g.fillRoundedRectangle (r, 3.0f);
        g.setColour (juce::Colour (0xff7dff8e));
        g.setFont (juce::FontOptions (juce::Font::getDefaultMonospacedFontName(), 20.0f, juce::Font::bold));
        g.drawText (text, r.withTrimmedBottom (10), juce::Justification::centred);
        g.setColour (juce::Colour (0xff7dff8e).withAlpha (0.6f));
        g.setFont (juce::FontOptions (9.0f));
        g.drawText (txt ("Compás   Tiempo   Tick"), r.removeFromBottom (11), juce::Justification::centred);
    }
};

TransportBar::TransportBar (Project& p) : project (p)
{
    for (auto* b : { &newButton, &openButton, &saveButton, &keyboardMode, &zoomIn, &zoomOut })
    {
        b->setWantsKeyboardFocus (false);
        addAndMakeVisible (b);
    }
    newButton.onClick = [this] { if (onNew) onNew(); };
    openButton.onClick = [this] { if (onOpen) onOpen(); };
    saveButton.onClick = [this] { if (onSave) onSave(); };
    zoomIn.setTooltip ("Acercar (Ctrl + rueda)");
    zoomOut.setTooltip ("Alejar (Ctrl + rueda)");
    zoomIn.onClick = [this] { if (onZoom) onZoom (1.25); };
    zoomOut.onClick = [this] { if (onZoom) onZoom (0.8); };

    rewindButton = std::make_unique<IconButton> (IconButton::Icon::Rewind, "Al principio (Inicio)");
    stopButton = std::make_unique<IconButton> (IconButton::Icon::Stop, "Parar (Espacio)");
    playButton = std::make_unique<IconButton> (IconButton::Icon::Play, txt ("Reproducir desde el cursor (Espacio)"));
    rewindButton->onClick = [this] { if (onRewind) onRewind(); };
    stopButton->onClick = [this] { if (onStop) onStop(); };
    playButton->onClick = [this] { if (onPlay) onPlay(); };
    addAndMakeVisible (*rewindButton);
    addAndMakeVisible (*stopButton);
    addAndMakeVisible (*playButton);

    counter = std::make_unique<Counter>();
    addAndMakeVisible (*counter);

    tempoLabel.setText ("Tempo", juce::dontSendNotification);
    timeSigLabel.setText (txt ("Compás"), juce::dontSendNotification);
    keyLabel.setText ("Tonalidad", juce::dontSendNotification);
    for (auto* l : { &tempoLabel, &timeSigLabel, &keyLabel })
    {
        l->setFont (juce::FontOptions (12.0f));
        l->setJustificationType (juce::Justification::centredRight);
        addAndMakeVisible (l);
    }

    tempo.setSliderStyle (juce::Slider::IncDecButtons);
    tempo.setTextBoxStyle (juce::Slider::TextBoxLeft, false, 44, 24);
    tempo.setRange (20.0, 300.0, 1.0);
    tempo.setWantsKeyboardFocus (false);
    tempo.onValueChange = [this]
    {
        if (std::abs (project.song.tempo - tempo.getValue()) > 0.01)
        {
            project.checkpoint();
            project.song.tempo = tempo.getValue();
            project.notifyChanged();
        }
    };
    addAndMakeVisible (tempo);

    for (auto ts : { std::pair<int, int> { 2, 4 }, { 3, 4 }, { 4, 4 }, { 5, 4 }, { 2, 2 }, { 3, 8 }, { 6, 8 }, { 9, 8 }, { 12, 8 } })
        timeSigs.add (ts);
    for (int i = 0; i < timeSigs.size(); ++i)
        timeSig.addItem (juce::String (timeSigs[i].first) + "/" + juce::String (timeSigs[i].second), i + 1);
    timeSig.setWantsKeyboardFocus (false);
    timeSig.onChange = [this]
    {
        const int i = timeSig.getSelectedId() - 1;
        if (i < 0) return;
        const auto [num, den] = timeSigs[i];
        if (num != project.song.timeSigNum || den != project.song.timeSigDen)
        {
            project.checkpoint();
            project.song.timeSigNum = num;
            project.song.timeSigDen = den;
            project.notifyChanged();
        }
        if (onFocusScore) onFocusScore();
    };
    addAndMakeVisible (timeSig);

    for (int f = -7; f <= 7; ++f)
        key.addItem (notation::keyName (f), f + 8 + 100);
    key.setWantsKeyboardFocus (false);
    key.onChange = [this]
    {
        const int f = key.getSelectedId() - 108;
        if (key.getSelectedId() > 0 && f != project.song.keyFifths)
        {
            project.checkpoint();
            project.song.keyFifths = f;
            project.notifyChanged();
        }
        if (onFocusScore) onFocusScore();
    };
    addAndMakeVisible (key);

    keyboardMode.setClickingTogglesState (false);
    keyboardMode.setTooltip (txt ("Letras: escribe las notas por su nombre (C D E F G A B).\n"
                                  "Piano: el teclado QWERTY funciona como un piano (Z = Do, S = Do#...). F2 cambia de modo."));
    keyboardMode.onClick = [this]
    {
        project.pianoMode = ! project.pianoMode;
        project.notifyChanged (false);
        if (onFocusScore) onFocusScore();
    };

    refresh (false);
}

TransportBar::~TransportBar() = default;

void TransportBar::refresh (bool playing)
{
    tempo.setValue (project.song.tempo, juce::dontSendNotification);

    for (int i = 0; i < timeSigs.size(); ++i)
        if (timeSigs[i].first == project.song.timeSigNum && timeSigs[i].second == project.song.timeSigDen)
            timeSig.setSelectedId (i + 1, juce::dontSendNotification);

    key.setSelectedId (project.song.keyFifths + 108, juce::dontSendNotification);

    keyboardMode.setButtonText (project.pianoMode
                                    ? txt ("Teclado: piano (oct. ") + juce::String (project.pianoOctave) + ")"
                                    : txt ("Teclado: letras"));

    playButton->active = playing;
    playButton->repaint();
}

void TransportBar::setPosition (double ticks)
{
    const int t = juce::jmax (0, (int) ticks);
    const int tpm = project.song.ticksPerMeasure();
    const int beat = project.song.ticksPerBeat();
    const auto text = juce::String (t / tpm + 1).paddedLeft ('0', 3) + ":" + juce::String ((t % tpm) / beat + 1)
                    + ":" + juce::String (t % beat).paddedLeft ('0', 3);
    if (text != counter->text)
    {
        counter->text = text;
        counter->repaint();
    }
}

void TransportBar::paint (juce::Graphics& g)
{
    g.fillAll (juce::Colour (0xffd9d5cc));
    g.setColour (juce::Colour (0xffb5b0a5));
    g.drawHorizontalLine (getHeight() - 1, 0.0f, (float) getWidth());
}

void TransportBar::resized()
{
    auto r = getLocalBounds().reduced (6, 6);
    auto place = [&r] (juce::Component& c, int width, int gap = 4) { c.setBounds (r.removeFromLeft (width)); r.removeFromLeft (gap); };

    place (newButton, 58);
    place (openButton, 58);
    place (saveButton, 64, 16);
    place (*rewindButton, 36);
    place (*stopButton, 36);
    place (*playButton, 44, 12);
    place (*counter, 128, 14);
    place (tempoLabel, 50);
    place (tempo, 96, 10);
    place (timeSigLabel, 56);
    place (timeSig, 66, 10);
    place (keyLabel, 70);
    place (key, 140, 14);
    place (keyboardMode, 168, 14);
    place (zoomOut, 28);
    place (zoomIn, 28);
}
} // namespace ss
