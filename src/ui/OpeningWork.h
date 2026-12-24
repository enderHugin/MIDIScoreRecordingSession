// OpeningWork.h
#pragma once
#include "PreviewStream.h"
#include "Style.h"

namespace ss
{
/** Lo que se ve desde que se pulsa «Abrir» en Nube / Social hasta que la obra está abierta: cuánto ha bajado
    de verdad, cuánto queda, y «Abriendo...» mientras se lee. Sigue la descarga que ya hubiera (la precarga). */
class OpeningWork : public juce::Component, private juce::Timer
{
public:
    explicit OpeningWork (const juce::String& workName);
    /** Sigue esta descarga; again hace otra desde el principio («Reintentar»). Al acabar, onLoaded. */
    void follow (std::unique_ptr<PreviewStream> load, std::function<std::unique_ptr<PreviewStream>()> again);
    /** Pone «Abriendo...» y llama a open cuando ya se ha visto (abrir una obra grande para la pantalla un momento). */
    void showOpening (std::function<void()> open);

    std::function<void (juce::File)> onLoaded;
    std::function<void()> onCancel;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    enum class State { loading, failed, opening };
    State state = State::loading;
    juce::String name, text;
    double fraction = 0.0;
    std::unique_ptr<PreviewStream> stream;
    std::function<std::unique_ptr<PreviewStream>()> makeAgain;
    std::function<void()> openNow;
    int ticksSeen = 0;
    bool openingPainted = false;
    juce::TextButton retry, cancel;
    juce::Rectangle<int> nameArea, barArea, textArea;
    void timerCallback() override;
    void show (State, double newFraction, const juce::String& newText);
};

class OpeningWindow : public style::RoundedWindow<juce::DocumentWindow>
{
public:
    explicit OpeningWindow (const juce::String& workName);
    OpeningWork& work() { return *content; }
    void closeButtonPressed() override { if (content->onCancel) content->onCancel(); }
    bool keyPressed (const juce::KeyPress& k) override
    {
        if (k == juce::KeyPress::escapeKey) { closeButtonPressed(); return true; }
        return juce::DocumentWindow::keyPressed (k);
    }

private:
    OpeningWork* content = nullptr;
};
} // namespace ss
