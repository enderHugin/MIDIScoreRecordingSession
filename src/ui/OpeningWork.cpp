// OpeningWork.cpp
#include "OpeningWork.h"

namespace ss
{
namespace
{
juce::String megabytes (juce::int64 bytes)
{
    return juce::String ((double) bytes / 1.0e6, 1).replaceCharacter ('.', ',');
}

juce::String timeLeft (double seconds)
{
    const int s = juce::jmax (1, (int) std::ceil (seconds));
    if (s < 90)
        return (s == 1 ? txt ("queda ") : txt ("quedan ")) + (s == 1 ? txt ("1 s") : txt ("unos ") + juce::String (s) + " s");
    return txt ("quedan unos ") + juce::String (juce::roundToInt (s / 60.0)) + " min";
}
} // namespace

OpeningWork::OpeningWork (const juce::String& workName) : name (workName)
{
    retry.setButtonText (txt ("Reintentar"));
    cancel.setButtonText (txt ("Cancelar"));
    retry.onClick = [this]
    {
        if (! makeAgain) return;
        stream = makeAgain();
        stream->justSave();
        show (State::loading, 0.0, txt ("Conectando..."));
    };
    cancel.onClick = [this] { if (onCancel) onCancel(); };
    addChildComponent (retry);
    addAndMakeVisible (cancel);
    startTimer (50);
}

void OpeningWork::follow (std::unique_ptr<PreviewStream> load, std::function<std::unique_ptr<PreviewStream>()> again)
{
    stream = std::move (load);
    makeAgain = std::move (again);
    stream->justSave();
    show (State::loading, stream->loadedFraction(), txt ("Conectando..."));
    timerCallback(); // por donde va, desde el primer momento
}

void OpeningWork::showOpening (std::function<void()> open)
{
    stream.reset();
    openNow = std::move (open);
    ticksSeen = 0;
    openingPainted = false;
    cancel.setEnabled (false);
    show (State::opening, 1.0, txt ("Abriendo..."));
    repaint();
}

void OpeningWork::show (State s, double f, const juce::String& t)
{
    if (s == state && t == text && std::abs (f - fraction) < 0.0005)
        return;
    state = s;
    fraction = f;
    text = t;
    retry.setVisible (state == State::failed);
    repaint();
}

void OpeningWork::timerCallback()
{
    if (state == State::opening)
    {
        // Pintado, y con tiempo de que llegue a la pantalla (en la web, después de dibujar)
        if (openNow && openingPainted && ++ticksSeen >= 2)
        {
            auto go = std::move (openNow);
            openNow = nullptr;
            go();
        }
        return;
    }
    if (stream == nullptr || state == State::failed)
        return;
    if (stream->failed())
    {
        show (State::failed, fraction, stream->error());
        return;
    }
    if (stream->complete())
    {
        const auto file = stream->file();
        stream.reset();
        show (State::opening, 1.0, txt ("Abriendo..."));
        if (onLoaded) onLoaded (file);
        return;
    }
    const auto got = stream->receivedBytes(), all = stream->totalBytes();
    juce::String t;
    if (got > 0)
        t = all > 0 ? megabytes (juce::jmin (got, all)) + " de " + megabytes (all) + " MB" : megabytes (got) + " MB";
    if (stream->stalled())
        t << (t.isEmpty() ? txt ("Esperando datos...") : txt (" · esperando datos..."));
    else if (got <= 0)
        t = txt ("Conectando...");
    else if (const double left = stream->secondsLeft(); left >= 0.0)
        t << txt (" · ") << timeLeft (left);
    show (State::loading, stream->loadedFraction(), t);
}

void OpeningWork::paint (juce::Graphics& g)
{
    style::fillSurface (g, style::windowFace(), getLocalBounds());
    const auto ink = style::readable (juce::Colours::black, style::windowFace());
    g.setColour (ink);
    g.setFont (juce::FontOptions (15.0f, juce::Font::bold));
    g.drawText (name, nameArea, juce::Justification::centredLeft, true);
    const auto bar = barArea.toFloat();
    const auto accent = style::selectionColour();
    g.setColour (ink.withAlpha (0.12f));
    g.fillRoundedRectangle (bar, 3.0f);
    g.setColour (accent);
    g.fillRoundedRectangle (bar.withWidth (bar.getWidth() * (float) fraction), 3.0f);
    g.setColour (ink);
    g.setFont (juce::FontOptions (14.0f));
    g.drawFittedText (text, textArea, juce::Justification::centredLeft, 2);
    if (state == State::opening && openNow)
        openingPainted = true;
}

void OpeningWork::resized()
{
    auto r = getLocalBounds().reduced (16, 12);
    auto buttons = r.removeFromBottom (28);
    cancel.setBounds (buttons.removeFromRight (100));
    buttons.removeFromRight (8);
    retry.setBounds (buttons.removeFromRight (110));
    nameArea = r.removeFromTop (22);
    r.removeFromTop (8);
    barArea = r.removeFromTop (12);
    r.removeFromTop (6);
    textArea = r.removeFromTop (36);
}

OpeningWindow::OpeningWindow (const juce::String& workName)
    : RoundedWindow (txt ("Abrir de Nube / Social"), style::windowBackground(), juce::DocumentWindow::closeButton)
{
    setUsingNativeTitleBar (false); // barra propia, con el tema
    content = new OpeningWork (workName);
    const auto area = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay()->userArea;
    content->setSize (juce::jmin (480, area.getWidth() - 24), 146);
    setContentOwned (content, true);
    setResizable (false, false);
    setCentrePosition (area.getCentre());
    style::floatAbove (*this);
}
} // namespace ss
