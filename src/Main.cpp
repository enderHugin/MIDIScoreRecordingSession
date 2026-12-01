// Main.cpp
#include <iostream>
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
        juce::StringArray args;
        args.addTokens (commandLine, true);
        for (auto& a : args)
            a = a.unquoted(); // los vacíos se conservan: "--original" "" es un valor

        // Sin ventanas, para las pruebas del instalador: --actualizar-ahora / --volver-atras
        if (args.contains ("--actualizar-ahora") || args.contains ("--volver-atras"))
        {
            setApplicationReturnValue (runUpdaterCommand (args.contains ("--volver-atras")));
            quit();
            return;
        }

        // Tras una actualización: el programa anterior está terminando de cerrarse
        if (args.contains ("--tras-actualizar"))
            juce::Thread::sleep (1500);

        window = std::make_unique<MainWindow>();

        auto valueOf = [&args] (const char* flag)
        {
            const int i = args.indexOf (flag);
            return i >= 0 && i + 1 < args.size() ? args[i + 1] : juce::String();
        };
        const juce::File recovered (juce::File::isAbsolutePath (valueOf ("--recuperar")) ? valueOf ("--recuperar") : juce::String());
        if (recovered.existsAsFile())
        {
            const auto original = valueOf ("--original");
            window->content->openRecovered (recovered,
                                            juce::File::isAbsolutePath (original) ? juce::File (original) : juce::File(),
                                            valueOf ("--sucio") == "1");
            return;
        }

        // Permite abrir un archivo arrastrándolo sobre el .exe o con "Abrir con..."
        juce::File file;
        const auto whole = commandLine.unquoted().trim();
        if (juce::File::isAbsolutePath (whole) && juce::File (whole).existsAsFile())
            file = juce::File (whole);
        else
            for (auto& a : args)
                if (! a.startsWith ("--") && juce::File::isAbsolutePath (a) && juce::File (a).existsAsFile())
                {
                    file = juce::File (a);
                    break;
                }
        if (file != juce::File())
            window->content->openFile (file);
    }

    /** 0 = actualizado (o vuelto atrás), 2 = no hay versión nueva, 1 = error. */
    static int runUpdaterCommand (bool rollback)
    {
        Updater updater;
        if (rollback)
        {
            const auto r = updater.rollback();
            std::cout << (r.ok ? "vuelto a la version anterior" : r.error.toStdString()) << std::endl;
            return r.ok ? 0 : 1;
        }
        const auto c = updater.check();
        if (! c.ok)
        {
            std::cout << "no se pudo comprobar: " << c.error << std::endl;
            return 1;
        }
        if (c.state != "newer")
        {
            std::cout << "sin version nueva (" << c.state << ")" << std::endl;
            return 2;
        }
        const auto r = updater.apply (c.info);
        std::cout << (r.ok ? "actualizado a " + Updater::label (c.info) : r.error) << std::endl;
        return r.ok ? 0 : 1;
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
