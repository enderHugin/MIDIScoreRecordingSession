// ScreenView.h
#pragma once
#include "../net/ScreenShare.h"

namespace ss
{
/** Lo que se ve al mirar a alguien en directo: su ventana tal cual (imagen y ratón) y su sonido. */
class ScreenView : public juce::Component
{
public:
    ScreenView (net::Live& live, const juce::String& sharerId, const juce::String& name);
    ~ScreenView() override;

    void signal (const juce::var& message) { receiver.signal (message); }
    void setPresent (bool present);

    void paint (juce::Graphics&) override;

private:
    net::ScreenReceiver receiver;
    juce::String name, status;
    bool problem = false, everSeen = false;
    juce::Image image;
};
} // namespace ss
