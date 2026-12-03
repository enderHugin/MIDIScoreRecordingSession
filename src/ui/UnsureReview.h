// UnsureReview.h
#pragma once
#include "../model/Project.h"
#include "../audio/AudioEngine.h"
#include <juce_gui_basics/juce_gui_basics.h>

namespace ss
{
/** Revisar una a una las notas cuya duración no traía el archivo MIDI: se escucha cada una en su
    contexto (ella más fuerte que lo demás) con cada duración posible, y se elige. Las duraciones
    que se proponen salen del propio archivo (no se inventan): como la toca un reproductor, hasta la
    siguiente nota de su pista, como las demás notas de su acorde; o la figura que se elija. */
class UnsureReview : public juce::Component, private juce::ListBoxModel, private juce::Timer
{
public:
    UnsureReview (Project& project, AudioEngine& engine);
    ~UnsureReview() override;

    /** Para enseñar la nota en la partitura (seleccionarla y llevar el cursor). */
    std::function<void (int trackIndex, uint32_t noteId)> onShowNote;

    /** Duraciones posibles de una nota dudosa, con su nombre. */
    struct Option { juce::String name; int length; };
    static std::vector<Option> optionsFor (const Song& song, const Track& t, const Note& n, int readLength);
    /** Hasta la siguiente nota que empieza en su pista (el "corte" automático). */
    static int untilNextOnset (const Track& t, const Note& n);
    static juce::String describe (const Song& song, int ticks);

    void resized() override;
    void paint (juce::Graphics&) override;
    bool keyPressed (const juce::KeyPress&) override;

private:
    struct Entry { int track; uint32_t noteId; int readLength; bool done = false; };

    int getNumRows() override;
    void paintListBoxItem (int row, juce::Graphics&, int width, int height, bool selected) override;
    void selectedRowsChanged (int row) override;
    void listBoxItemClicked (int row, const juce::MouseEvent&) override;
    void returnKeyPressed (int row) override;
    void timerCallback() override;

    void collect();
    void showRow (int row);
    void listen();
    void stopListening();
    void accept();
    void cutAllRemaining();
    const Note* current (int* trackIndex = nullptr) const;

    Project& project;
    AudioEngine& engine;
    std::vector<Entry> entries;
    std::vector<Option> options;
    int choice = 0;
    double listenEnd = -1.0;

    juce::Label intro, info;
    juce::ListBox list;
    juce::OwnedArray<juce::ToggleButton> optionButtons;
    juce::TextButton play, use, next, cutAll;
};
} // namespace ss
