// Main.cpp
#include "ui/MainComponent.h"

namespace ss
{
class MainWindow : public juce::DocumentWindow
{
public:
    MainWindow() : juce::DocumentWindow ("MIDI Score Recording Session", juce::Colour (0xffd9d5cc), juce::DocumentWindow::allButtons)
    {
        setUsingNativeTitleBar (true);
        content = new MainComponent();
        content->onTitleChanged = [this] (const juce::String& title) { setName (title); };
        setContentOwned (content, true);
        setMenuBar (content);
        setResizable (true, false);
        setResizeLimits (900, 600, 10000, 10000);
        centreWithSize (1320, 860);
        setVisible (true);
        juce::MessageManager::callAsync ([safe = juce::Component::SafePointer<MainWindow> (this)]
        {
            if (safe != nullptr && safe->content != nullptr)
            {
                safe->content->restoreFloatingWindows();
                safe->content->focusScore();
            }
        });
    }

    /** Teclas que ningún componente ha atendido (por ejemplo, si nada tiene el foco). */
    bool keyPressed (const juce::KeyPress& key) override
    {
        return content != nullptr && content->keyPressed (key);
    }

    ~MainWindow() override
    {
        setMenuBar (nullptr);
        clearContentComponent();
    }

    void closeButtonPressed() override
    {
        juce::JUCEApplication::getInstance()->systemRequestedQuit();
    }

    MainComponent* content = nullptr;
};

class Application : public juce::JUCEApplication
{
public:
    const juce::String getApplicationName() override { return JUCE_APPLICATION_NAME_STRING; }
    const juce::String getApplicationVersion() override { return JUCE_APPLICATION_VERSION_STRING; }
    bool moreThanOneInstanceAllowed() override { return true; }

    void initialise (const juce::String& commandLine) override
    {
        window = std::make_unique<MainWindow>();

        // Permite abrir un archivo arrastrándolo sobre el .exe o con "Abrir con..."
        const auto path = commandLine.unquoted().trim();
        if (path.isNotEmpty())
        {
            const juce::File file (path);
            if (file.existsAsFile())
                window->content->openFile (file);
        }
    }

    void shutdown() override
    {
        window = nullptr;
    }

    void systemRequestedQuit() override
    {
        if (window == nullptr || window->content == nullptr)
        {
            quit();
            return;
        }
        window->content->maybeSave ([] { juce::JUCEApplication::quit(); });
    }

private:
    std::unique_ptr<MainWindow> window;
};
} // namespace ss

START_JUCE_APPLICATION (ss::Application)
