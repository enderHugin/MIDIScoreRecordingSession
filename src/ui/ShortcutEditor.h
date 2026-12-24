// ShortcutEditor.h
#pragma once
#include "Shortcuts.h"

namespace ss
{
/** Editor de atajos (como el de Widget Arena): funciones por categorías, buscador,
    aviso de conflictos y esquemas guardados (cargar, guardar, importar, exportar). */
class ShortcutEditor : public juce::Component
{
public:
    ShortcutEditor (Shortcuts& shortcuts, juce::File profilesFolder);
    ~ShortcutEditor() override;
    void resized() override;
    void paint (juce::Graphics&) override;

    /** Reconstruye la lista (tras cualquier cambio), conservando lo abierto y el desplazamiento. */
    void refresh();
    /** Pide una tecla para la acción: replaceIndex < 0 = añadir otra. */
    void capture (const juce::String& actionId, int replaceIndex);

    Shortcuts& shortcuts;

private:
    class Overlay;
    class Category;
    class KeyRow;
    class WheelRow;

    void fillProfiles();
    void loadProfile();
    void saveProfile();
    void deleteProfile();
    void importProfile();
    void exportProfile();
    void resetAll();
    void assign (const juce::String& id, int replaceIndex, juce::KeyPress key);

    juce::File folder;
    juce::Label info, conflicts;
    juce::Label profileLabel { {}, "Esquema:" };
    juce::ComboBox profiles;
    juce::TextButton load { "Cargar" }, saveAs, remove { "Eliminar" }, import, exportButton, reset;
    juce::TextEditor search;
    juce::TextButton expand, collapse;
    juce::TreeView tree;
    std::unique_ptr<juce::TreeViewItem> root;
    std::unique_ptr<juce::XmlElement> beforeSearch; // lo que estaba abierto al empezar a buscar
    std::unique_ptr<Overlay> overlay;
    std::unique_ptr<juce::FileChooser> chooser;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ShortcutEditor)
};
} // namespace ss
