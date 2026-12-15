// SampleEditor.h
#pragma once
#include "../audio/Sampler.h"

namespace ss
{
/** Ventana del instrumento de muestras: las muestras, su forma de onda con el principio, el final y los
    bucles (se arrastran), el tipo de bucle (adelante, ida y vuelta, hacia atrás), la nota base, la
    afinación, las teclas de cada muestra, la envolvente y ediciones (invertir, normalizar, recortar...). */
class SampleEditor : public juce::AudioProcessorEditor,
                     public juce::FileDragAndDropTarget,
                     private juce::Timer
{
public:
    explicit SampleEditor (Sampler&);
    ~SampleEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;
    bool isInterestedInFileDrag (const juce::StringArray& files) override;
    void filesDropped (const juce::StringArray& files, int x, int y) override;

    /** La forma de onda con sus marcas (para las pruebas). */
    class WaveView;
    class KeyStrip;

private:
    void timerCallback() override;
    void changed (bool destructive = false);  // destructive: guarda antes una copia para "Deshacer"
    void refresh();                           // los controles, según la muestra elegida
    void selectSample (int index);
    SampleInstrument::Sample* current();
    void openFile (bool add);
    void loadFile (const juce::File&, bool add);
    void exportWav();
    void undo();

    Sampler& sampler;
    SampleInstrument inst;
    int selected = 0;
    bool pending = false, updating = false, wasPlaying = false;
    std::vector<SampleInstrument> undoStack;

    // Grabar audio (micrófono, línea...) como una muestra nueva
    struct Recorder;
    std::unique_ptr<Recorder> recorder;
    juce::TextButton recordButton;
    void toggleRecording();
    void finishRecording();
    juce::TextButton openButton, addButton, removeButton, exportButton, testButton, undoButton;
    juce::TextButton reverseButton, normaliseButton, trimButton, fadeInButton, fadeOutButton, zoomFitButton, dropEnvButton;
    juce::ComboBox sampleList;
    juce::Label nameLabel, info;
    std::unique_ptr<WaveView> wave;
    std::unique_ptr<KeyStrip> keys;
    juce::ComboBox loopMode, susMode;
    struct Field { juce::Label label; juce::Slider slider; };
    juce::OwnedArray<Field> fields;
    juce::OwnedArray<juce::MouseListener> lights; // al pasar por un mando, su marca se ilumina en la onda
    void lightUp (const juce::String& name);
    Field* field (const juce::String& name);
    std::unique_ptr<juce::FileChooser> chooser;
    juce::Rectangle<int> sampleBox, envBox, editBox;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SampleEditor)
};
} // namespace ss
