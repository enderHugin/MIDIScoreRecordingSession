// Dialogs.h
#pragma once
#include "../model/GeneralMidi.h"
#include "../model/Project.h"
#include <juce_gui_basics/juce_gui_basics.h>
#include <juce_audio_devices/juce_audio_devices.h>
#include <functional>
#include <map>

namespace ss
{
/** Formulario sencillo para los diálogos de los menús (campos con etiqueta y botones Aceptar / Cancelar). */
class Form : public juce::Component
{
public:
    Form();
    ~Form() override;

    void addCombo (const juce::String& id, const juce::String& label, const juce::StringArray& items, int selectedIndex);
    void addNumber (const juce::String& id, const juce::String& label, double min, double max, double value, double step = 1.0);
    void addText (const juce::String& id, const juce::String& label, const juce::String& value);
    void addRadio (const juce::String& id, const juce::String& label, const juce::StringArray& options, int selected);
    void addCheck (const juce::String& id, const juce::String& label, bool value);
    void addList (const juce::String& id, const juce::String& label, const juce::StringArray& items,
                  bool multipleSelection, const juce::Array<int>& selected, int height = 140);
    void addNote (const juce::String& text);

    int getInt (const juce::String& id) const;
    double getDouble (const juce::String& id) const;
    juce::String getText (const juce::String& id) const;
    bool getBool (const juce::String& id) const;
    juce::Array<int> getSelected (const juce::String& id) const;

    /** Muestra el formulario en un diálogo. onOk se llama al pulsar Aceptar. */
    static void show (std::unique_ptr<Form> form, const juce::String& title, std::function<void (Form&)> onOk);

    void resized() override;
    void paint (juce::Graphics&) override;

private:
    struct Row
    {
        juce::String id, label;
        std::unique_ptr<juce::Component> editor;
        int height = 28;
        std::vector<std::unique_ptr<juce::ToggleButton>> radios;
    };
    class ListModel;

    Row& addRow (const juce::String& id, const juce::String& label, std::unique_ptr<juce::Component> editor, int height);
    const Row* find (const juce::String& id) const;
    int totalHeight() const;

    std::vector<std::unique_ptr<Row>> rows;
    std::vector<std::unique_ptr<ListModel>> listModels;
    juce::TextButton ok { "Aceptar" }, cancel { "Cancelar" };
    std::function<void (Form&)> onOk;
};

/** Ajustes de pista (Track Settings de Midisoft): instrumento, salida, canal, banco, nombre y clave. */
class TrackSettingsPanel : public juce::Component,
                           private juce::ListBoxModel,
                           private juce::KeyListener
{
public:
    struct Result
    {
        juce::String name;
        Clef clef = Clef::Treble;
        juce::String outputId, outputName;  // vacío = instrumento de la pista
        int channel = 1;
        int program = 0;
        int bank = 0;
        bool gsBankSelect = true;
        int pluginChoice = -1;   // -1 = no cambiar, -2 = General MIDI interno, 0 = sintetizador interno, 1.. = plugin
        juce::StringArray midiInputs; // vacío = todos (a la pista elegida); si no, solo estos teclados
    };

    TrackSettingsPanel (const Track& track, const juce::String& currentInstrument,
                        const juce::StringArray& pluginNames, const juce::Array<juce::MidiDeviceInfo>& outputs,
                        bool currentIsInternalGm = false, const juce::StringArray& inputDevices = {});
    ~TrackSettingsPanel() override;

    std::function<void (const Result&)> onOk;
    std::function<void()> onScanPlugins;

    void resized() override;
    void paint (juce::Graphics&) override;

    static void show (std::unique_ptr<TrackSettingsPanel> panel, const juce::String& title);

private:
    int getNumRows() override;
    void paintListBoxItem (int row, juce::Graphics&, int width, int height, bool selected) override;
    void selectedRowsChanged (int lastRowSelected) override;
    void listBoxItemDoubleClicked (int row, const juce::MouseEvent&) override;
    void returnKeyPressed (int lastRowSelected) override;
    bool keyPressed (const juce::KeyPress&, juce::Component*) override;
    juce::String rowText (int row) const;
    void accept();
    void updateList();
    bool usingMidiPort() const;
    // La lista junta todo: dentro del programa (sintetizador interno y plugins) y General MIDI (puerto)
    int pluginRow (int choice) const { return 1 + choice; }            // choice 0 = sintetizador interno
    int gmHeaderRow() const { return pluginNames.size() + 2; }
    /** Lo que ofrece la sección General MIDI: los 128 instrumentos, o los juegos de batería en el canal 10. */
    std::vector<int> gmItems() const;
    int gmRow (int prog) const;
    bool hasGm() const { return true; } // siempre: el sintetizador interno también es General MIDI
    int gmPort() const;
    void selectQuietly (int row);
    void updateInputButton();
    void showInputMenu();

    juce::StringArray pluginNames;
    juce::Array<juce::MidiDeviceInfo> outputs;
    juce::ListBox list;
    juce::Label instrumentTitle, outputLabel, channelLabel, bankLabel, nameLabel, clefLabel, currentLabel;
    juce::ComboBox output, channel, clef;
    juce::Slider bank;
    juce::ToggleButton gsBank { "Usar Bank Select GS" }, gmNames { "Usar nombres General MIDI" };
    juce::TextEditor name;
    juce::TextButton scan { "Buscar plugins..." }, ok { "Aceptar" }, cancel { "Cancelar" };
    // Entrada MIDI: todos los teclados (a la pista elegida) o solo los elegidos (a esta pista, siempre)
    juce::Label inputLabel, inputHint;
    juce::TextButton inputButton;
    juce::StringArray inputDevices, midiInputs;
    juce::Rectangle<int> outputGroup;
    int program = 0;
    int pluginChoice = -1, currentPluginRow = 1;
    bool quiet = false, startedOnPort = false, gmInternal = false, startedGm = false;
    juce::String typed;
    juce::uint32 lastTyped = 0;
};

/** Ventana "Lista MIDI": todos los eventos de una pista, editables. */
class MidiListPanel : public juce::Component,
                      private juce::TableListBoxModel,
                      private juce::ChangeListener
{
public:
    explicit MidiListPanel (Project& project);
    ~MidiListPanel() override;
    void refresh();
    void resized() override;
    void paint (juce::Graphics&) override;
    std::function<void (int pitch)> onPreview;

private:
    struct Item
    {
        bool isNote;
        uint32_t id;
    };

    int getNumRows() override;
    void paintRowBackground (juce::Graphics&, int row, int width, int height, bool selected) override;
    void paintCell (juce::Graphics&, int row, int column, int width, int height, bool selected) override;
    juce::Component* refreshComponentForCell (int row, int column, bool selected, juce::Component* existing) override;
    void changeListenerCallback (juce::ChangeBroadcaster*) override;

    juce::String cellText (int row, int column) const;
    void setCellText (int row, int column, const juce::String& text);
    Track* track() const;
    void insertEvent();
    void deleteSelected();

    Project& project;
    juce::ComboBox trackSelector;
    juce::TextButton insert { "Insertar" }, remove { "Borrar" };
    juce::TableListBox table;
    std::vector<Item> items;
    int shownTrackVersion = -1;
};

/** Nombres de los 128 instrumentos General MIDI. */
// gmInstrumentName: en ../model/GeneralMidi.h
} // namespace ss
