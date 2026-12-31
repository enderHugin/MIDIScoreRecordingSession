// AdditiveEditor.h
#pragma once
#include "../audio/AdditiveSynth.h"

namespace ss
{
/** Cómo se ven los parciales y el ruido en la ventana del aditivo: barras o una curva dibujada. Lo recuerda quien
    tenga los ajustes del programa (onCurveChanged). */
namespace additiveview
{
bool& curve();
std::function<void (bool)>& onCurveChanged();
} // namespace additiveview

/** La ventana del instrumento aditivo: a la izquierda los bancos y sus sonidos; a la derecha, las zonas (cada nota
    medida), los momentos, las barras de los parciales y del ruido en el momento elegido, y los datos de todo el
    sonido (vibrato, eco...). Se arrastra una barra y suena ya cambiado. */
class AdditiveEditor : public juce::AudioProcessorEditor, public juce::FileDragAndDropTarget, private juce::ListBoxModel
{
public:
    explicit AdditiveEditor (AdditiveSynth&);
    ~AdditiveEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;
    bool keyPressed (const juce::KeyPress&) override;
    bool isInterestedInFileDrag (const juce::StringArray& files) override;
    void filesDropped (const juce::StringArray& files, int, int) override;

private:
    struct Cell;                                   // un dato: su nombre y su mando
    struct Bars;                                   // las barras (parciales o bandas de ruido) del momento elegido
    struct Timeline;                               // los momentos, y cómo va el parcial elegido de uno a otro
    struct ZoneStrip;                              // las zonas, sobre las teclas
    int getNumRows() override;
    void paintListBoxItem (int row, juce::Graphics&, int w, int h, bool selected) override;
    void listBoxItemClicked (int row, const juce::MouseEvent&) override;
    void selectedRowsChanged (int row) override;

    const additivebank::Bank& shownBank() const;
    void fillBanks (const juce::File& select = {});
    void usePatch (const AdditivePatch&);
    void changed();                                // se ha tocado un dato: suena ya cambiado
    void audition();                               // la nota de la zona elegida
    void remember();                               // antes de tocar algo: para poder deshacerlo
    void undo (bool redo);
    /** Retoques de una vez, sin ir barra por barra: más brillante, más apagado, suavizar, más larga... */
    void retouch (int what);
    void refresh();                                // todo lo que se ve, otra vez desde el sonido
    AdditivePatch::Zone& zone();
    void say (const juce::String&);
    void ask (const juce::String& title, const juce::String& question, const juce::String& value, std::function<void (const juce::String&)> then);
    void importFiles();
    void addFiles (const juce::Array<juce::File>&);
    void exportPatch (bool wholeBank);
    void saveMine();
    void removeCurrent();
    void partialMenu (int partial);
    void noiseMenu (int band);
    void pointMenu (int point);
    static juce::String timeText (float seconds);
    static juce::String noteText (float note);

    AdditiveSynth& synth;
    AdditivePatch patch;
    int bankIndex = 0, zoneIndex = 0, point = 0, partial = 0;
    bool updating = false;
    juce::ComboBox bankBox;
    juce::ListBox list;
    juce::TextButton importButton, exportButton, saveButton, removeButton, testButton, otherButton;
    juce::TextButton addZoneButton, removeZoneButton, addPointButton, removePointButton, addPartialButton, barsButton, curveButton;
    juce::ToggleButton sustainedBox, oneShotBox, blendBox, percussionBox, allZonesBox;
    juce::TextButton undoButton, redoButton;
    juce::OwnedArray<juce::TextButton> retouchButtons;
    juce::Label retouchLabel;
    std::vector<AdditivePatch> undoStack, redoStack;
    juce::Label status;
    std::unique_ptr<Bars> partialBars, noiseBars;
    std::unique_ptr<Timeline> timeline;
    std::unique_ptr<ZoneStrip> zoneStrip;
    juce::OwnedArray<Cell> commonCells, zoneCells;
    juce::Rectangle<int> zoneArea, timeArea, partialArea, noiseArea, commonArea, retouchArea;
    std::unique_ptr<juce::FileChooser> chooser;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AdditiveEditor)
};
} // namespace ss
