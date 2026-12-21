// InstrumentChooser.h
#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include "TrackPanels.h"

namespace ss
{
/** Ventana para elegir el instrumento de una pista: a la izquierda, los cinco tipos (General MIDI con
    SoundFont, sintetizador FM, muestras, plugins y aparatos MIDI), con sus marcas de color; a la derecha,
    lo que hay de ese tipo. Un clic lo pone (y suena); doble clic lo pone y cierra. */
class InstrumentChooser : public juce::Component,
                          private juce::ListBoxModel,
                          private juce::Timer
{
public:
    using Kind = TrackActions::InstrumentKind;
    struct Source
    {
        std::function<juce::String()> heading;                  // "Pista 1 «Piano»: suena con ..."
        std::function<Kind()> currentKind;
        std::function<juce::StringArray (Kind)> items;
        std::function<int (Kind)> currentRow;                   // la fila que suena ahora (-1 = ninguna)
        std::function<void (Kind, int row)> choose;
        std::function<juce::StringArray (Kind)> actions;        // botones de abajo para ese tipo
        std::function<void (Kind, int action)> act;
        std::function<void()> close;
    };
    explicit InstrumentChooser (Source);
    void paint (juce::Graphics&) override;
    void resized() override;
    bool keyPressed (const juce::KeyPress&) override;
    void visibilityChanged() override;
    /** Volver a leerlo todo (después de elegir). */
    void refresh();
    /** Dentro de la ventana de la pista: los tipos en una fila arriba (no en columna) y sin título grande. */
    void setCompact (bool);
    static constexpr Kind order[] = { Kind::SoundFont, Kind::Fm, Kind::Samples, Kind::Plugin, Kind::MidiPort };
    static juce::String kindTitle (Kind);
    static juce::String kindHelp (Kind);

private:
    int getNumRows() override { return rows.size(); }
    void paintListBoxItem (int row, juce::Graphics&, int width, int height, bool selected) override;
    void listBoxItemClicked (int row, const juce::MouseEvent&) override;
    void listBoxItemDoubleClicked (int row, const juce::MouseEvent&) override;
    void returnKeyPressed (int row) override;
    void selectedRowsChanged (int lastRowSelected) override;
    void timerCallback() override;
    void search();
    void showKind (Kind);

    Source source;
    bool compact = false;
    Kind shown = Kind::SoundFont;
    juce::OwnedArray<juce::TextButton> kindButtons, actionButtons;
    juce::ListBox list;
    juce::Label heading, help, emptyNote;
    juce::StringArray rows;
    int playingRow = -1;
    // Con las flechas se recorre y suena cada uno (un poco después, si se pasa rápido); tecleando
    // el nombre o el número se salta a él
    bool quietSelection = false;
    int pendingRow = -1;
    juce::String typed;
    juce::uint32 typedAt = 0;
    juce::Label typedLabel;
};
} // namespace ss
