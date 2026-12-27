// Dx7Editor.h
#pragma once
#include "../audio/Dx7Synth.h"

namespace ss
{
/** La ventana del FM de seis operadores: a la izquierda los bancos y sus sonidos; a la derecha, cómo se conectan
    los operadores, la envolvente del elegido y todos sus datos, y los comunes (vibrato, tono...). */
class Dx7Editor : public juce::AudioProcessorEditor, public juce::FileDragAndDropTarget, private juce::ListBoxModel,
                  private juce::ChangeListener
{
public:
    explicit Dx7Editor (Dx7Synth&);
    ~Dx7Editor() override;
    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
    bool isInterestedInFileDrag (const juce::StringArray& files) override;
    void filesDropped (const juce::StringArray& files, int, int) override;

private:
    struct Cell;                                   // un dato: su nombre y su mando
    int getNumRows() override;
    void paintListBoxItem (int row, juce::Graphics&, int w, int h, bool selected) override;
    void listBoxItemClicked (int row, const juce::MouseEvent&) override;
    void selectedRowsChanged (int row) override;

    void fillBanks (const juce::File& select = {});
    void changeListenerCallback (juce::ChangeBroadcaster*) override { fillBanks(); }
    void saveMenu();                               // el dueño de los de fábrica: en los suyos o en los de todos
    void useVoice (const Dx7Voice&);
    void changed();                                // se ha tocado un dato
    void refreshCells();
    void selectOperator (int op);
    void switchOperator (int op);                  // encenderlo o apagarlo
    void importFiles();
    void addFiles (const juce::Array<juce::File>&);
    void exportVoice (bool wholeBank);
    void saveMine();
    void removeCurrent();
    /** El banco que se ve: uno de los que hay o, el último de la lista, la percusión de todos juntos. */
    const dx7bank::Bank& shownBank() const;
    const std::vector<Dx7Voice>& shownVoices() const { return shownBank().voices; }
    dx7bank::Bank percussion;
    void layoutOperators();
    juce::String frequencyText() const;            // la del operador elegido: «2.00 veces la nota», «440 Hz (fija)»

    Dx7Synth& synth;
    Dx7Voice voice;
    int bankIndex = 0, op = 1;
    bool updating = false;
    juce::ComboBox bankBox;
    juce::ListBox list;
    juce::TextButton importButton, exportButton, saveButton, removeButton, testButton, otherButton;
    juce::ToggleButton lit;                        // el operador elegido, encendido
    juce::OwnedArray<Cell> opCells, commonCells;
    juce::Rectangle<int> algorithmArea, envelopeArea, opArea, commonArea;
    std::array<juce::Rectangle<float>, 7> opBoxes; // dónde está dibujado cada operador (1 a 6)
    std::unique_ptr<juce::FileChooser> chooser;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Dx7Editor)
};
} // namespace ss
