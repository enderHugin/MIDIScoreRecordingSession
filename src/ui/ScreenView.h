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
    /** Sus sesiones (si comparte desde más de un sitio a la vez): cuál se mira, y si se le sigue sola. */
    void setSessions (const std::vector<net::Live::Person>& sessions, const juce::String& current, bool follow);
    std::function<void (const juce::String& id)> onChooseSession;
    std::function<void (bool)> onFollowChanged;

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseUp (const juce::MouseEvent&) override;

private:
    net::ScreenReceiver receiver;
    juce::ComboBox sessionBox;
    juce::ToggleButton followToggle;
    juce::Rectangle<int> followText;
    juce::StringArray sessionIds;
    juce::Rectangle<int> videoArea() const;
    juce::String name, status;
    bool problem = false, everSeen = false;
    juce::Image image;
};
} // namespace ss
