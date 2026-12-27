// PluginWindow.h
#pragma once
#include "PluginKeys.h"
#include "Style.h"
#include <juce_audio_processors/juce_audio_processors.h>
#include <functional>

namespace ss
{
/** Ventana flotante con la interfaz propia de un plugin (Pianoteq, Philharmonik...). */
class PluginWindow : public juce::DocumentWindow
{
public:
    PluginWindow (juce::AudioProcessor& processor, const juce::String& title)
        : juce::DocumentWindow (title, juce::Colours::darkgrey, juce::DocumentWindow::closeButton)
    {
        setUsingNativeTitleBar (false); // barra propia, con el tema
        if (auto* editor = processor.createEditorIfNeeded())
        {
            setContentOwned (editor, true);
            setResizable (editor->isResizable(), false);
        }
        centreWithSize (juce::jmax (200, getWidth()), juce::jmax (100, getHeight()));
        // Delante de la ventana principal (como la paleta): al hacer clic en la partitura no se esconde detrás
        setVisible (true);
        style::floatAbove (*this);
        // Algunos plugins (HALion...) tardan en preparar su ventana y Windows deja delante la
        // anterior: un segundo intento cuando ya está lista
        // Con el teclado dentro del plugin, Espacio también es del programa
        pluginkeys::watch (*this, [this] { if (onKey) onKey (juce::KeyPress (juce::KeyPress::spaceKey)); });
        juce::Timer::callAfterDelay (600, [safe = juce::Component::SafePointer<juce::Component> (this)]
        {
            if (safe != nullptr && safe->isShowing())
                safe->toFront (true);
        });
    }

    /** Las teclas que la ventana no usa van a la principal (Espacio = reproducir / parar, etc.). */
    std::function<bool (const juce::KeyPress&)> onKey;
    bool keyPressed (const juce::KeyPress& key) override
    {
        if (key == juce::KeyPress::escapeKey) { closeButtonPressed(); return true; } // Esc cierra la ventana
        return onKey != nullptr && onKey (key);
    }

    ~PluginWindow() override
    {
        pluginkeys::forget (*this);
        clearContentComponent(); // el editor debe destruirse antes que el plugin
    }

    std::function<void()> onClose;
    void closeButtonPressed() override { if (onClose) onClose(); }

private:
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PluginWindow)
};
} // namespace ss
