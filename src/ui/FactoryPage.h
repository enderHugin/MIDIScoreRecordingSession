// FactoryPage.h
#pragma once
#include "Style.h"
#include "../audio/FactoryHooks.h"

namespace ss
{
/** Una lista de cosas de fábrica (sonidos FM, bancos), con lo que su dueño puede hacer con ella: añadir, renombrar,
    ordenar, quitar y escuchar. Va en Configuración > De fábrica. */
class FactoryList : public juce::Component, private juce::ListBoxModel, private juce::ChangeListener
{
public:
    struct Addition { juce::String text; std::function<void()> run; };   // (sin run: un título)
    struct Host
    {
        std::function<juce::StringArray()> names;
        std::function<std::vector<Addition>()> additions;
        std::function<void (int index, const juce::String& name)> rename; // (nada: sin botón)
        int atLeast = 1;                                                  // cuántas tienen que quedar
        std::function<void (int index, int by)> move;
        std::function<void (int index)> remove;
        std::function<void (int index)> listen;                          // (nada: sin botón)
        std::function<bool()> busy;                                      // guardándose: no se toca
    };
    explicit FactoryList (Host);
    ~FactoryList() override;
    void resized() override;
    void refresh();
    void select (const juce::String& name) { selectNext = name; }

private:
    int getNumRows() override { return names.size(); }
    void paintListBoxItem (int row, juce::Graphics&, int w, int h, bool selected) override;
    void selectedRowsChanged (int) override { updateButtons(); }
    void listBoxItemDoubleClicked (int row, const juce::MouseEvent&) override;
    void changeListenerCallback (juce::ChangeBroadcaster*) override { refresh(); }
    void updateButtons();
    void askName();

    Host host;
    juce::StringArray names;
    juce::String selectNext;
    juce::ListBox list;
    juce::TextButton add, rename, up, down, remove, listen;
};
} // namespace ss
