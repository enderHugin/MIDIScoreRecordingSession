// InstrumentChooser.h
#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include "TrackPanels.h"
#include <vector>

namespace ss
{
/** Para elegir el instrumento de una pista (en su ventana): arriba, los seis tipos (General MIDI con
    SoundFont, sintetizador FM, FM de seis operadores, muestras, plugins y aparatos MIDI), con sus marcas de color; debajo,
    lo que hay de ese tipo. Un clic lo pone (y suena). */
class InstrumentChooser : public juce::Component,
                          private juce::ChangeListener,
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
        std::function<juce::String (Kind)> status;              // lo que haya que saber ahora (vacío: la explicación de siempre)
        std::function<void (Kind)> shown;                       // se está mirando la lista de ese tipo
        /** Los de ese tipo, repartidos en grupos (los FM6: percusión y lo demás); vacío, sin repartir. */
        std::function<juce::StringArray (Kind)> groups;
        std::function<int (Kind, int row)> groupOf;
        std::function<void (Kind, int row, int group)> moveToGroup; // a mano, con clic derecho
        std::function<bool()> previewOn;                        // «Preescucha»: tres notas al elegir
        std::function<void (bool)> setPreview;
    };
    explicit InstrumentChooser (Source);
    ~InstrumentChooser() override;
    void paint (juce::Graphics&) override;
    void resized() override;
    bool keyPressed (const juce::KeyPress&) override;
    void visibilityChanged() override;
    /** Que las flechas y lo que se teclee vayan ya a la lista (al abrirse). */
    void takeFocus();
    /** Enseñar la lista de ese tipo. */
    void showKind (Kind);
    /** Volver a leerlo todo (después de elegir). */
    void refresh();
    /** Solo la explicación de arriba (cómo va el SF2 que se prepara). */
    void refreshStatus();
    /** Dentro de la ventana de la pista: los tipos en una fila arriba (no en columna) y sin título grande. */
    void setCompact (bool);
    static constexpr Kind order[] = { Kind::Opl, Kind::SoundFont, Kind::Fm, Kind::Fm6, Kind::Additive, Kind::Samples, Kind::Plugin, Kind::MidiPort };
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
    void changeListenerCallback (juce::ChangeBroadcaster*) override { refresh(); }
    void filter();
    void choose (int visibleRow);
    void groupMenu (int visibleRow);
    void fillActions();

    Source source;
    bool compact = false;
    Kind shown = Kind::Opl;
    juce::OwnedArray<juce::TextButton> kindButtons, actionButtons;
    juce::ListBox list;
    juce::Label heading, help, emptyNote;
    /** Lo que se ve: todo lo de ese tipo o, si se ha escrito algo, solo lo que lo contiene; y qué fila es
        cada uno en la lista entera. */
    juce::StringArray rows;
    std::vector<int> sourceRows;
    int playingRow = -1;
    // Con las flechas se recorre y suena cada uno (un poco después, si se pasa rápido); lo que se teclea,
    // esté donde esté el cursor, va a la casilla de buscar
    juce::ComboBox groupBox;   // «Todos», y cada grupo
    int group = -1;            // el que se ve (-1: todos)
    bool quietSelection = false;
    int pendingRow = -1;
    struct SearchBox : juce::TextEditor
    {
        std::function<void()> onDown;
        bool keyPressed (const juce::KeyPress&) override;
    } searchBox;
    /** El piloto encendido: al elegir suenan tres notas. (Mientras suena la obra, apagado si no se enciende.) */
    struct PreviewButton : juce::Button, juce::Timer
    {
        PreviewButton() : juce::Button ("Preescucha") {}
        std::function<bool()> isOn;
        void paintButton (juce::Graphics&, bool over, bool down) override;
        void timerCallback() override;
    } previewButton;
};
} // namespace ss
