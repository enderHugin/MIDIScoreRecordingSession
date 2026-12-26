// Dialogs.cpp
#include "Dialogs.h"
#include "../model/Percussion.h"
#include "Style.h"
#include "../model/Notation.h"

namespace ss
{
namespace
{

void launch (juce::Component* content, const juce::String& title)
{
    juce::DialogWindow::LaunchOptions options;
    options.content.setOwned (content);
    options.dialogTitle = title;
    options.dialogBackgroundColour = style::windowBackground();
    options.escapeKeyTriggersCloseButton = true;
    options.useNativeTitleBar = false; // barra propia, con el tema (como las paletas)
    options.resizable = false;
    style::launchDialog (options);
}

void closeDialog (juce::Component* c)
{
    if (auto* dw = c->findParentComponentOfClass<juce::DialogWindow>())
        dw->exitModalState (0);
}
} // namespace


//==============================================================================
class Form::ListModel : public juce::ListBoxModel
{
public:
    explicit ListModel (juce::StringArray i) : items (std::move (i)) {}
    int getNumRows() override { return items.size(); }
    void paintListBoxItem (int row, juce::Graphics& g, int width, int height, bool selected) override
    {
        g.fillAll (selected ? style::selectionColour() : style::field());
        g.setColour (selected ? juce::Colours::white : style::fieldInk());
        g.setFont (juce::FontOptions (13.0f));
        g.drawText (items[row], 4, 0, width - 8, height, juce::Justification::centredLeft, true);
    }
    juce::StringArray items;
};

Form::Form()
{
    ok.onClick = [this]
    {
        if (onOk) onOk (*this);
        closeDialog (this);
    };
    cancel.onClick = [this] { closeDialog (this); };
    addAndMakeVisible (ok);
    addAndMakeVisible (cancel);
}

Form::~Form() = default;

Form::Row& Form::addRow (const juce::String& id, const juce::String& label, std::unique_ptr<juce::Component> editor, int height)
{
    auto row = std::make_unique<Row>();
    row->id = id;
    row->label = label;
    row->height = height;
    if (editor != nullptr)
        addAndMakeVisible (*editor);
    row->editor = std::move (editor);
    rows.push_back (std::move (row));
    setSize (440, totalHeight());
    return *rows.back();
}

void Form::addCombo (const juce::String& id, const juce::String& label, const juce::StringArray& items, int selectedIndex)
{
    auto combo = std::make_unique<juce::ComboBox>();
    combo->addItemList (items, 1);
    combo->setSelectedItemIndex (juce::jlimit (0, juce::jmax (0, items.size() - 1), selectedIndex), juce::dontSendNotification);
    addRow (id, label, std::move (combo), 28);
}

void Form::addNumber (const juce::String& id, const juce::String& label, double min, double max, double value, double step)
{
    auto s = std::make_unique<juce::Slider> (juce::Slider::IncDecButtons, juce::Slider::TextBoxLeft);
    s->setRange (min, max, step);
    s->setValue (value, juce::dontSendNotification);
    s->setTextBoxStyle (juce::Slider::TextBoxLeft, false, 70, 22);
    addRow (id, label, std::move (s), 28);
}

void Form::addText (const juce::String& id, const juce::String& label, const juce::String& value)
{
    auto t = std::make_unique<juce::TextEditor>();
    t->setText (value, false);
    addRow (id, label, std::move (t), 28);
}

void Form::addRadio (const juce::String& id, const juce::String& label, const juce::StringArray& options, int selected)
{
    auto holder = std::make_unique<juce::Component>();
    auto& row = addRow (id, label, std::move (holder), 24 * options.size() + 4);
    static int groupId = 1000;
    ++groupId;
    for (int i = 0; i < options.size(); ++i)
    {
        auto b = std::make_unique<juce::ToggleButton> (options[i]);
        b->setRadioGroupId (groupId);
        b->setToggleState (i == selected, juce::dontSendNotification);
        row.editor->addAndMakeVisible (*b);
        b->setBounds (0, i * 24, 260, 22);
        row.radios.push_back (std::move (b));
    }
}

void Form::addCheck (const juce::String& id, const juce::String& label, bool value)
{
    auto b = std::make_unique<juce::ToggleButton> (label);
    b->setToggleState (value, juce::dontSendNotification);
    addRow (id, {}, std::move (b), 26);
}

void Form::addList (const juce::String& id, const juce::String& label, const juce::StringArray& items,
                    bool multipleSelection, const juce::Array<int>& selected, int height)
{
    listModels.push_back (std::make_unique<ListModel> (items));
    auto list = std::make_unique<juce::ListBox> (id, listModels.back().get());
    list->setMultipleSelectionEnabled (multipleSelection);
    list->setClickingTogglesRowSelection (multipleSelection);
    list->setOutlineThickness (1);
    list->setRowHeight (20);
    list->updateContent();
    for (int s : selected)
        list->selectRow (s, false, false);
    addRow (id, label, std::move (list), height);
}

void Form::addNote (const juce::String& text)
{
    auto l = std::make_unique<juce::Label> (juce::String(), text);
    l->setFont (juce::FontOptions (12.0f, juce::Font::italic));
    l->setJustificationType (juce::Justification::topLeft);
    addRow ({}, {}, std::move (l), 34);
}

const Form::Row* Form::find (const juce::String& id) const
{
    for (auto& r : rows)
        if (r->id == id)
            return r.get();
    return nullptr;
}

int Form::getInt (const juce::String& id) const
{
    if (auto* r = find (id))
    {
        if (auto* c = dynamic_cast<juce::ComboBox*> (r->editor.get())) return c->getSelectedItemIndex();
        if (auto* s = dynamic_cast<juce::Slider*> (r->editor.get())) return juce::roundToInt (s->getValue());
        for (size_t i = 0; i < r->radios.size(); ++i)
            if (r->radios[i]->getToggleState()) return (int) i;
        if (auto* t = dynamic_cast<juce::TextEditor*> (r->editor.get())) return t->getText().getIntValue();
    }
    return 0;
}

double Form::getDouble (const juce::String& id) const
{
    if (auto* r = find (id))
        if (auto* s = dynamic_cast<juce::Slider*> (r->editor.get()))
            return s->getValue();
    return getInt (id);
}

juce::String Form::getText (const juce::String& id) const
{
    if (auto* r = find (id))
    {
        if (auto* t = dynamic_cast<juce::TextEditor*> (r->editor.get())) return t->getText();
        if (auto* c = dynamic_cast<juce::ComboBox*> (r->editor.get())) return c->getText();
    }
    return {};
}

bool Form::getBool (const juce::String& id) const
{
    if (auto* r = find (id))
        if (auto* b = dynamic_cast<juce::ToggleButton*> (r->editor.get()))
            return b->getToggleState();
    return false;
}

juce::Array<int> Form::getSelected (const juce::String& id) const
{
    juce::Array<int> result;
    if (auto* r = find (id))
        if (auto* l = dynamic_cast<juce::ListBox*> (r->editor.get()))
        {
            const auto rowsSelected = l->getSelectedRows();
            for (int i = 0; i < rowsSelected.size(); ++i)
                result.add (rowsSelected[i]);
        }
    return result;
}

int Form::totalHeight() const
{
    int h = 14;
    for (auto& r : rows) h += r->height + 6;
    return h + 50;
}

void Form::paint (juce::Graphics& g)
{
    style::fillSurface (g, style::windowFace(), getLocalBounds());
    g.setColour (juce::Colours::black);
    g.setFont (juce::FontOptions (13.0f));
    int y = 14;
    for (auto& r : rows)
    {
        if (r->label.isNotEmpty())
            g.drawText (r->label, 14, y, 150, juce::jmin (r->height, 26), juce::Justification::centredLeft);
        y += r->height + 6;
    }
}

void Form::resized()
{
    int y = 14;
    for (auto& r : rows)
    {
        if (r->editor != nullptr)
        {
            const bool full = r->label.isEmpty();
            r->editor->setBounds (full ? 14 : 168, y, full ? getWidth() - 28 : getWidth() - 182, r->height);
        }
        y += r->height + 6;
    }
    ok.setBounds (getWidth() - 208, getHeight() - 40, 92, 28);
    cancel.setBounds (getWidth() - 108, getHeight() - 40, 92, 28);
}

void Form::show (std::unique_ptr<Form> form, const juce::String& title, std::function<void (Form&)> onOk)
{
    form->onOk = std::move (onOk);
    form->setSize (440, form->totalHeight());
    launch (form.release(), title);
}

//==============================================================================
TrackSettingsPanel::TrackSettingsPanel (const Track& track, const juce::String& currentInstrument,
                                        const juce::StringArray& plugins, const juce::Array<juce::MidiDeviceInfo>& outs,
                                        bool currentIsInternalGm, const juce::StringArray& inputs)
    : pluginNames (plugins), outputs (outs), list ("Instrumentos", this), inputDevices (inputs), midiInputs (track.midiInputs)
{
    program = juce::jmax (0, track.program);
    gmInternal = startedGm = currentIsInternalGm;
    // Sin instrumento elegido (el 0, piano, es el de por defecto): se propone el que dice el nombre de la pista
    {
        bool drums = false;
        const int guess = guessProgramFromName (track.name, drums);
        if (track.channel == 10)
            program = validDrumKit (program == 0 && drums ? guess : program);
        else if (program == 0 && guess > 0 && ! drums)
            program = guess;
    }
    list.addKeyListener (this);
    list.setWantsKeyboardFocus (true);

    instrumentTitle.setText (txt ("Instrumento (elígelo de la lista)"), juce::dontSendNotification);
    instrumentTitle.setFont (juce::FontOptions (13.0f, juce::Font::bold));
    addAndMakeVisible (instrumentTitle);
    currentLabel.setText ("Ahora: " + currentInstrument, juce::dontSendNotification);
    currentLabel.setFont (juce::FontOptions (12.0f, juce::Font::italic));
    addAndMakeVisible (currentLabel);

    list.setRowHeight (18);
    list.setOutlineThickness (1);
    addAndMakeVisible (list);

    outputLabel.setText ("Salida:", juce::dontSendNotification);
    channelLabel.setText ("Canal MIDI:", juce::dontSendNotification);
    bankLabel.setText (txt ("Número de banco:"), juce::dontSendNotification);
    nameLabel.setText (txt ("Descripción:"), juce::dontSendNotification);
    clefLabel.setText ("Clave:", juce::dontSendNotification);
    for (auto* l : { &outputLabel, &channelLabel, &bankLabel, &nameLabel, &clefLabel })
        addAndMakeVisible (l);

    output.addItem (txt ("Dentro del programa (sintetizador interno o plugin)"), 1);
    for (int i = 0; i < outputs.size(); ++i)
        output.addItem ("Puerto MIDI: " + outputs[i].name, i + 2);
    int selectedOutput = 1;
    for (int i = 0; i < outputs.size(); ++i)
        if (outputs[i].identifier == track.midiOutput || (track.midiOutput.isNotEmpty() && outputs[i].name == track.midiOutputName))
            selectedOutput = i + 2;
    output.setSelectedId (selectedOutput, juce::dontSendNotification);
    startedOnPort = selectedOutput > 1;
    output.onChange = [this] { updateList(); };
    // Qué fila es el instrumento de ahora (sintetizador interno o uno de los plugins)
    for (int i = 0; i < pluginNames.size(); ++i)
        if (currentInstrument.isNotEmpty() && pluginNames[i].startsWith (currentInstrument))
            currentPluginRow = pluginRow (i + 1);
    addAndMakeVisible (output);

    for (int c = 1; c <= 16; ++c)
        channel.addItem (juce::String (c) + (c == 10 ? txt (" (percusión)") : juce::String()), c);
    channel.setSelectedId (track.channel, juce::dontSendNotification);
    channel.onChange = [this]
    {
        // Canal 10: juegos de batería; los demás: los 128 instrumentos
        if (channel.getSelectedId() == 10) program = validDrumKit (program);
        updateList();
    };
    addAndMakeVisible (channel);

    bank.setSliderStyle (juce::Slider::IncDecButtons);
    bank.setTextBoxStyle (juce::Slider::TextBoxLeft, false, 50, 22);
    bank.setRange (0, 127, 1);
    bank.setValue (track.bank, juce::dontSendNotification);
    addAndMakeVisible (bank);

    gsBank.setToggleState (track.gsBankSelect, juce::dontSendNotification);
    gmNames.setToggleState (true, juce::dontSendNotification);
    gmNames.onClick = [this] { list.repaint(); };
    addAndMakeVisible (gsBank);
    addAndMakeVisible (gmNames);

    name.setText (track.name, false);
    addAndMakeVisible (name);

    clef.addItem ("Clave de sol", 1);
    clef.addItem ("Clave de fa", 2);
    clef.addItem ("Piano (sol + fa)", 3);
    clef.addItem ("Clave de sol 8va", 4);
    clef.addItem ("Clave de fa 8va", 5);
    clef.addItem (txt ("Clave de do en 3.ª (contralto)"), 6);
    clef.addItem (txt ("Clave de do en 4.ª (tenor)"), 7);
    clef.addItem ("Clave de sol 8vb", 8);
    clef.addItem ("Clave de fa 8vb", 9);
    clef.setSelectedId ((int) track.clef + 1, juce::dontSendNotification);
    addAndMakeVisible (clef);

    scan.onClick = [this] { if (onScanPlugins) onScanPlugins(); };
    addAndMakeVisible (scan);

    inputLabel.setText (txt ("Entrada MIDI:"), juce::dontSendNotification);
    addAndMakeVisible (inputLabel);
    inputButton.onClick = [this] { showInputMenu(); };
    addAndMakeVisible (inputButton);
    inputHint.setFont (juce::FontOptions (11.5f, juce::Font::italic));
    inputHint.setJustificationType (juce::Justification::topLeft);
    addAndMakeVisible (inputHint);
    updateInputButton();

    ok.onClick = [this] { accept(); };
    cancel.onClick = [this] { closeDialog (this); };
    addAndMakeVisible (ok);
    addAndMakeVisible (cancel);

    setSize (640, 430);
    updateList();
    // La lista empieza con el teclado: escribir busca, Intro elige
    juce::MessageManager::callAsync ([safe = juce::Component::SafePointer<juce::ListBox> (&list)]
    {
        if (safe != nullptr) safe->grabKeyboardFocus();
    });
}

TrackSettingsPanel::~TrackSettingsPanel()
{
    list.setModel (nullptr);
}

bool TrackSettingsPanel::usingMidiPort() const
{
    return output.getSelectedId() > 1;
}

int TrackSettingsPanel::gmPort() const
{
    if (usingMidiPort())
        return output.getSelectedId() - 2;
    // El sintetizador General MIDI de Windows, si está; si no, el primer puerto
    for (int i = 0; i < outputs.size(); ++i)
        if (outputs[i].name.containsIgnoreCase ("GS Wavetable"))
            return i;
    return 0;
}

void TrackSettingsPanel::accept()
{
    Result r;
    r.name = name.getText().trim();
    r.clef = (Clef) (clef.getSelectedId() - 1);
    const int out = output.getSelectedId() - 2;
    if (out >= 0 && out < outputs.size())
    {
        r.outputId = outputs[out].identifier;
        r.outputName = outputs[out].name;
    }
    r.channel = channel.getSelectedId();
    r.program = program;
    r.bank = (int) bank.getValue();
    r.gsBankSelect = gsBank.getToggleState();
    r.midiInputs = midiInputs;
    if (! usingMidiPort() && gmInternal)
        r.pluginChoice = -2; // General MIDI con el sintetizador interno
    else
        // Elegir el mismo instrumento que ya tenía no lo vuelve a cargar (se perderían sus ajustes)
        r.pluginChoice = (pluginChoice >= 0 && pluginRow (pluginChoice) == currentPluginRow && ! startedOnPort && ! startedGm) ? -1 : pluginChoice;
    if (onOk) onOk (r);
    closeDialog (this);
}

std::vector<int> TrackSettingsPanel::gmItems() const
{
    std::vector<int> items;
    if (channel.getSelectedId() == 10)
        for (auto& k : gmDrumKits()) items.push_back (k.program);
    else
        for (int p = 0; p < 128; ++p) items.push_back (p);
    return items;
}

int TrackSettingsPanel::gmRow (int prog) const
{
    const auto items = gmItems();
    for (size_t i = 0; i < items.size(); ++i)
        if (items[i] == prog)
            return gmHeaderRow() + 1 + (int) i;
    return gmHeaderRow() + 1;
}

void TrackSettingsPanel::selectQuietly (int row)
{
    const juce::ScopedValueSetter<bool> svs (quiet, true);
    list.selectRow (row, false, true);
    list.scrollToEnsureRowIsOnscreen (row);
}

void TrackSettingsPanel::updateList()
{
    const bool port = usingMidiPort();
    list.updateContent();
    if (port || gmInternal) selectQuietly (gmRow (program));
    else                    selectQuietly (pluginChoice >= 0 ? pluginRow (pluginChoice) : currentPluginRow);
    gsBank.setEnabled (port);
    bank.setEnabled (port);
    list.repaint();
}

int TrackSettingsPanel::getNumRows()
{
    return gmHeaderRow() + 1 + (int) gmItems().size();
}

juce::String TrackSettingsPanel::rowText (int row) const
{
    if (row == 0)
        return txt ("Dentro del programa");
    if (row == gmHeaderRow())
        return usingMidiPort() && outputs.size() > output.getSelectedId() - 2
                   ? txt ("General MIDI (") + outputs[output.getSelectedId() - 2].name + ")"
                   : txt ("General MIDI (sintetizador interno)");
    if (row < gmHeaderRow())
        return row == 1 ? txt ("Sintetizador interno (sonido propio)") : pluginNames[row - 2];
    const auto items = gmItems();
    const int i = row - gmHeaderRow() - 1;
    if (i < 0 || i >= (int) items.size())
        return {};
    const int prog = items[(size_t) i];
    if (channel.getSelectedId() == 10)
        return juce::String (prog) + " - " + txt ("Batería ") + gmDrumKitName (prog);
    return juce::String (prog) + (gmNames.getToggleState() ? " - " + juce::String (gmInstrumentName (prog)) : juce::String());
}

void TrackSettingsPanel::paintListBoxItem (int row, juce::Graphics& g, int width, int height, bool selected)
{
    const bool header = row == 0 || row == gmHeaderRow();
    if (header)
    {
        g.fillAll (style::onField (juce::Colour (0xffe4e2dc)));
        g.setColour (style::fieldInk (juce::Colour (0xff303030)));
        g.setFont (juce::FontOptions (12.5f, juce::Font::bold));
        g.drawText (rowText (row), 4, 0, width - 8, height, juce::Justification::centredLeft, true);
        return;
    }
    g.fillAll (selected ? style::selectionColour() : style::field());
    g.setColour (selected ? juce::Colours::white : style::fieldInk());
    g.setFont (juce::FontOptions (13.0f));
    g.drawText (rowText (row), 12, 0, width - 16, height, juce::Justification::centredLeft, true);
}

void TrackSettingsPanel::selectedRowsChanged (int row)
{
    if (quiet || row < 0)
        return;
    if (row == 0 || row == gmHeaderRow())
    {
        updateList(); // los títulos no se eligen
        return;
    }
    if (row < gmHeaderRow())
    {
        // Sintetizador interno (sonido propio) o un plugin: suena dentro del programa
        pluginChoice = row - 1;
        gmInternal = false;
        if (usingMidiPort())
            output.setSelectedId (1, juce::dontSendNotification);
        gsBank.setEnabled (false);
        bank.setEnabled (false);
        list.repaint();
        return;
    }
    // Un instrumento General MIDI (o un juego de batería): por el puerto elegido o con el sintetizador interno
    const auto items = gmItems();
    const int i = row - gmHeaderRow() - 1;
    if (i >= 0 && i < (int) items.size())
        program = items[(size_t) i];
    if (! usingMidiPort())
        gmInternal = true;
}

void TrackSettingsPanel::listBoxItemDoubleClicked (int row, const juce::MouseEvent&)
{
    if (row != 0 && row != gmHeaderRow())
        accept(); // doble clic: elegir y salir
}

void TrackSettingsPanel::returnKeyPressed (int)
{
    accept(); // Intro: elegir y salir
}

bool TrackSettingsPanel::keyPressed (const juce::KeyPress& key, juce::Component*)
{
    // Escribir para buscar: "f" -> Flute; "fr" -> French Horn; "42" -> el 42
    const auto c = key.getTextCharacter();
    if (c < 32 || key.getModifiers().isCommandDown() || key.getModifiers().isAltDown())
        return false;
    const auto now = juce::Time::getMillisecondCounter();
    if (now - lastTyped > 1200)
        typed.clear();
    lastTyped = now;
    typed << juce::String::charToString (c);
    const auto needle = typed.toLowerCase();
    auto find = [&] (bool prefixOnly) -> int
    {
        for (int row = 0; row < getNumRows(); ++row)
        {
            if (row == 0 || row == gmHeaderRow())
                continue;
            auto text = rowText (row).toLowerCase();
            const auto nameOnly = text.fromFirstOccurrenceOf (" - ", false, false);
            if (text.startsWith (needle) || nameOnly.startsWith (needle))
                return row;
            if (! prefixOnly && nameOnly.contains (needle))
                return row;
        }
        return -1;
    };
    int row = find (true);
    if (row < 0) row = find (false);
    if (row >= 0)
    {
        list.selectRow (row);
        list.scrollToEnsureRowIsOnscreen (row);
    }
    return true;
}

void TrackSettingsPanel::paint (juce::Graphics& g)
{
    style::fillSurface (g, style::windowFace(), getLocalBounds());
    g.setColour (juce::Colour (0xff808080));
    g.drawRect (outputGroup, 1);
    g.setColour (style::windowFace());
    g.fillRect (outputGroup.getX() + 8, outputGroup.getY() - 7, 136, 14);
    g.setColour (juce::Colours::black);
    g.setFont (juce::FontOptions (13.0f));
    g.drawText (txt ("Asignación de salida"), outputGroup.getX() + 12, outputGroup.getY() - 8, 160, 16, juce::Justification::centredLeft);
}

void TrackSettingsPanel::resized()
{
    instrumentTitle.setBounds (12, 8, 260, 20);
    list.setBounds (12, 30, 270, 330);
    currentLabel.setBounds (12, 362, 270, 18);
    scan.setBounds (12, 384, 150, 28);

    outputGroup = { 300, 18, 328, 96 };
    outputLabel.setBounds (310, 30, 60, 24);
    output.setBounds (372, 30, 246, 24);
    channelLabel.setBounds (310, 70, 90, 24);
    channel.setBounds (402, 70, 120, 24);

    bankLabel.setBounds (300, 128, 130, 24);
    bank.setBounds (432, 128, 120, 24);
    gsBank.setBounds (300, 160, 300, 24);
    gmNames.setBounds (300, 186, 300, 24);
    clefLabel.setBounds (300, 222, 80, 24);
    clef.setBounds (382, 222, 200, 24);
    nameLabel.setBounds (300, 262, 100, 20);
    name.setBounds (300, 284, 328, 26);
    inputLabel.setBounds (300, 320, 100, 24);
    inputButton.setBounds (402, 320, 226, 24);
    inputHint.setBounds (300, 346, 328, 32);

    ok.setBounds (430, 384, 96, 30);
    cancel.setBounds (532, 384, 96, 30);
}

void TrackSettingsPanel::updateInputButton()
{
    inputButton.setButtonText (midiInputs.isEmpty() ? txt ("Todos los teclados") : midiInputs.joinIntoString (", "));
    inputHint.setText (midiInputs.isEmpty()
                           ? txt ("Lo que se toca va a la pista elegida.")
                           : txt ("Lo de ese teclado suena y se graba solo aquí, a la vez que las demás pistas, por el canal de esta pista."),
                       juce::dontSendNotification);
}

void TrackSettingsPanel::showInputMenu()
{
    // Varios a la vez: el menú se vuelve a abrir tras marcar o desmarcar uno
    juce::PopupMenu menu;
    menu.addItem (1, txt ("Todos los teclados (a la pista elegida)"), true, midiInputs.isEmpty());
    menu.addSeparator();
    menu.addSectionHeader (txt ("Solo estos, siempre a esta pista:"));
    juce::StringArray shown (inputDevices);
    for (auto& d : midiInputs)
        shown.addIfNotAlreadyThere (d); // los elegidos que ahora no están conectados, también
    for (int i = 0; i < shown.size(); ++i)
        menu.addItem (100 + i, shown[i] + (inputDevices.contains (shown[i]) ? juce::String() : txt (" (no conectado)")),
                      true, midiInputs.contains (shown[i]));
    if (inputDevices.isEmpty())
        menu.addItem (2, txt ("(no hay teclados MIDI conectados)"), false, false);
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&inputButton),
                        [safe = juce::Component::SafePointer<TrackSettingsPanel> (this), shown] (int result)
    {
        if (safe == nullptr || result == 0)
            return;
        if (result == 1)
            safe->midiInputs.clear();
        else if (result >= 100 && result - 100 < shown.size())
        {
            const auto device = shown[result - 100];
            if (safe->midiInputs.contains (device)) safe->midiInputs.removeString (device);
            else                                    safe->midiInputs.add (device);
        }
        safe->updateInputButton();
        if (result >= 100)
            juce::MessageManager::callAsync ([safe] { if (safe != nullptr) safe->showInputMenu(); });
    });
}

void TrackSettingsPanel::show (std::unique_ptr<TrackSettingsPanel> panel, const juce::String& title)
{
    launch (panel.release(), title);
}

//==============================================================================
namespace
{
const char* eventTypeName (MidiEvent::Type t)
{
    switch (t)
    {
        case MidiEvent::Type::Controller:        return "Controlador";
        case MidiEvent::Type::ProgramChange:     return "Cambio de programa";
        case MidiEvent::Type::ChannelAftertouch: return "Aftertouch de canal";
        case MidiEvent::Type::KeyAftertouch:     return "Aftertouch de nota";
        case MidiEvent::Type::PitchBend:         return "Pitch bend";
    }
    return "";
}

enum Columns { colType = 1, colChannel, colStart, colDuration, colPitch, colVelOn, colVelOff };

class InsertEventPanel : public juce::Component
{
public:
    explicit InsertEventPanel (std::function<void (int)> chosen) : onChosen (std::move (chosen))
    {
        const char* labels[] = { "Nota", "Aftertouch de canal", "Controlador", "Cambio de programa", "Aftertouch de nota", "Pitch bend" };
        for (int i = 0; i < 6; ++i)
        {
            auto* b = buttons.add (new juce::TextButton (txt (labels[i])));
            b->onClick = [this, i] { auto fn = onChosen; closeDialog (this); if (fn) fn (i); };
            addAndMakeVisible (b);
        }
        cancel.onClick = [this] { closeDialog (this); };
        addAndMakeVisible (cancel);
        setSize (520, 170);
    }

    void paint (juce::Graphics& g) override { style::fillSurface (g, style::windowFace(), getLocalBounds()); }
    void resized() override
    {
        for (int i = 0; i < buttons.size(); ++i)
            buttons[i]->setBounds (16 + (i % 3) * 166, 16 + (i / 3) * 48, 156, 36);
        cancel.setBounds (getWidth() / 2 - 50, 122, 100, 30);
    }

private:
    std::function<void (int)> onChosen;
    juce::OwnedArray<juce::TextButton> buttons;
    juce::TextButton cancel { "Cancelar" };
};
} // namespace

MidiListPanel::MidiListPanel (Project& p) : project (p)
{
    trackSelector.onChange = [this]
    {
        const int i = trackSelector.getSelectedItemIndex();
        if (i >= 0 && i != project.currentTrack)
            project.setCurrentTrack (i);
    };
    addAndMakeVisible (trackSelector);

    insert.onClick = [this] { insertEvent(); };
    remove.onClick = [this] { deleteSelected(); };
    addAndMakeVisible (insert);
    addAndMakeVisible (remove);

    auto& header = table.getHeader();
    header.addColumn ("Tipo", colType, 130);
    header.addColumn ("Canal", colChannel, 50);
    header.addColumn ("Inicio", colStart, 90);
    header.addColumn (txt ("Duración/Dato"), colDuration, 100);
    header.addColumn ("Altura", colPitch, 70);
    header.addColumn ("Vel. on", colVelOn, 60);
    header.addColumn ("Vel. off", colVelOff, 60);
    table.setModel (this);
    table.setMultipleSelectionEnabled (true);
    table.setRowHeight (20);
    addAndMakeVisible (table);

    project.addChangeListener (this);
    setSize (600, 360);
    refresh();
}

MidiListPanel::~MidiListPanel()
{
    project.removeChangeListener (this);
    table.setModel (nullptr);
}

Track* MidiListPanel::track() const
{
    return project.track();
}

void MidiListPanel::changeListenerCallback (juce::ChangeBroadcaster*)
{
    refresh();
}

void MidiListPanel::refresh()
{
    trackSelector.clear (juce::dontSendNotification);
    for (int i = 0; i < (int) project.song.tracks.size(); ++i)
        trackSelector.addItem (juce::String (i + 1) + " - " + project.song.tracks[(size_t) i].name, i + 1);
    trackSelector.setSelectedItemIndex (project.currentTrack, juce::dontSendNotification);

    items.clear();
    if (auto* t = track())
    {
        struct Sortable { int tick; Item item; };
        std::vector<Sortable> all;
        for (auto& n : t->notes) all.push_back ({ n.start, { true, n.id } });
        for (auto& e : t->events) all.push_back ({ e.tick, { false, e.id } });
        std::stable_sort (all.begin(), all.end(), [] (const Sortable& a, const Sortable& b) { return a.tick < b.tick; });
        for (auto& s : all) items.push_back (s.item);
    }
    table.updateContent();
    table.repaint();
}

int MidiListPanel::getNumRows()
{
    return (int) items.size();
}

void MidiListPanel::paintRowBackground (juce::Graphics& g, int, int, int, bool selected)
{
    g.fillAll (selected ? style::onField (juce::Colour (0xffc8d8f0)) : style::field());
}

juce::String MidiListPanel::cellText (int row, int column) const
{
    auto* t = track();
    if (t == nullptr || row < 0 || row >= (int) items.size())
        return {};

    const auto& item = items[(size_t) row];
    if (item.isNote)
    {
        const auto* n = t->findNote (item.id);
        if (n == nullptr) return {};
        switch (column)
        {
            case colType:     return "Nota";
            case colChannel:  return juce::String (t->channel);
            case colStart:    return project.song.formatPosition (n->start);
            case colDuration: return juce::String (n->length);
            case colPitch:    return percussion::noteLabel (*t, n->pitch, project.song.keyFifths, n->spelling);
            case colVelOn:    return juce::String (n->velocity);
            case colVelOff:   return juce::String (n->velocityOff);
            default: return {};
        }
    }

    for (auto& e : t->events)
        if (e.id == item.id)
            switch (column)
            {
                case colType:     return txt (eventTypeName (e.type));
                case colChannel:  return juce::String (t->channel);
                case colStart:    return project.song.formatPosition (e.tick);
                case colDuration: return juce::String (e.data1);
                case colPitch:    return e.type == MidiEvent::Type::KeyAftertouch ? notation::noteName (e.data1, project.song.keyFifths, 0) : juce::String();
                case colVelOn:    return e.type == MidiEvent::Type::Controller || e.type == MidiEvent::Type::KeyAftertouch ? juce::String (e.data2) : juce::String();
                default: return {};
            }
    return {};
}

void MidiListPanel::setCellText (int row, int column, const juce::String& text)
{
    auto* t = track();
    if (t == nullptr || row < 0 || row >= (int) items.size())
        return;

    auto parseTick = [this] (const juce::String& s)
    {
        auto parts = juce::StringArray::fromTokens (s, ":", "");
        const auto& song = project.song;
        const int m = parts.size() > 0 ? parts[0].getIntValue() : 1;
        const int b = parts.size() > 1 ? parts[1].getIntValue() : 1;
        const int k = parts.size() > 2 ? parts[2].getIntValue() : 0;
        const int measure = juce::jmax (0, m - 1);
        return juce::jmax (0, song.measureStart (measure) + (b - 1) * song.timeSigAt (measure).beat() + k);
    };
    auto parsePitch = [t] (const juce::String& s)
    {
        if (s.containsOnly ("0123456789")) return juce::jlimit (0, 127, s.getIntValue());
        static const char* names[] = { "do", "re", "mi", "fa", "sol", "la", "si" };
        static const int pcs[] = { 0, 2, 4, 5, 7, 9, 11 };
        const auto lower = s.toLowerCase().trim();
        if (t->percussion != 0) // por su nombre: «Caja»
        {
            const int kit = percussion::Staff (*t).kit;
            for (int p = 0; p < 128; ++p)
                if (percussion::soundName (p, kit).toLowerCase() == lower) return p;
        }
        for (int i = 6; i >= 0; --i)
            if (lower.startsWith (names[i]))
            {
                auto rest = lower.substring ((int) strlen (names[i]));
                int alter = 0;
                while (rest.startsWithChar ('#')) { ++alter; rest = rest.substring (1); }
                while (rest.startsWithChar ('b')) { --alter; rest = rest.substring (1); }
                return juce::jlimit (0, 127, (rest.getIntValue() + 1) * 12 + pcs[i] + alter);
            }
        return -1;
    };

    project.checkpoint();
    const auto& item = items[(size_t) row];
    if (item.isNote)
    {
        if (auto* n = t->findNote (item.id))
        {
            switch (column)
            {
                case colStart:    n->start = parseTick (text); break;
                case colDuration: n->length = juce::jmax (1, text.getIntValue()); break;
                case colPitch:    { const int p = parsePitch (text); if (p >= 0) { n->pitch = p; n->spelling = 0; if (onPreview) onPreview (p); } break; }
                case colVelOn:    n->velocity = juce::jlimit (1, 127, text.getIntValue()); break;
                case colVelOff:   n->velocityOff = juce::jlimit (0, 127, text.getIntValue()); break;
                default: break;
            }
            t->sortNotes();
        }
    }
    else
    {
        for (auto& e : t->events)
            if (e.id == item.id)
            {
                switch (column)
                {
                    case colStart:    e.tick = parseTick (text); break;
                    case colDuration: e.data1 = e.type == MidiEvent::Type::PitchBend ? juce::jlimit (0, 16383, text.getIntValue())
                                                                                     : juce::jlimit (0, 127, text.getIntValue()); break;
                    case colPitch:    { const int p = parsePitch (text); if (p >= 0) e.data1 = p; break; }
                    case colVelOn:    e.data2 = juce::jlimit (0, 127, text.getIntValue()); break;
                    default: break;
                }
            }
        t->sortEvents();
    }
    project.notifyChanged();
}

void MidiListPanel::paintCell (juce::Graphics& g, int row, int column, int width, int height, bool)
{
    g.setColour (style::fieldInk());
    g.setFont (juce::FontOptions (13.0f));
    g.drawText (cellText (row, column), 4, 0, width - 8, height, juce::Justification::centredLeft, true);
}

juce::Component* MidiListPanel::refreshComponentForCell (int row, int column, bool, juce::Component* existing)
{
    if (column == colType || column == colChannel)
    {
        delete existing;
        return nullptr;
    }

    auto* label = dynamic_cast<juce::Label*> (existing);
    if (label == nullptr)
    {
        delete existing;
        label = new juce::Label();
        label->setEditable (false, true, false);
        label->setFont (juce::FontOptions (13.0f));
        label->setColour (juce::Label::textColourId, style::fieldInk()); // (va sobre la lista: el texto de los campos)
    }
    label->setText (cellText (row, column), juce::dontSendNotification);
    label->onTextChange = [this, row, column, label] { setCellText (row, column, label->getText()); };
    label->setInterceptsMouseClicks (true, false);
    return label;
}

void MidiListPanel::insertEvent()
{
    launch (new InsertEventPanel ([this] (int type)
    {
        auto* t = track();
        if (t == nullptr)
            return;
        project.checkpoint();
        const int tick = project.cursorTick;
        if (type == 0)
        {
            const auto id = project.insertNote (project.currentTrack, tick, project.lastPitch, project.inputLength(), 0, false);
            if (auto* n = t->findNote (id)) n->velocity = project.stepEntry.velocityOn;
        }
        else
        {
            static const MidiEvent::Type types[] = { MidiEvent::Type::ChannelAftertouch, MidiEvent::Type::ChannelAftertouch,
                                                     MidiEvent::Type::Controller, MidiEvent::Type::ProgramChange,
                                                     MidiEvent::Type::KeyAftertouch, MidiEvent::Type::PitchBend };
            MidiEvent e;
            e.id = project.song.newId();
            e.tick = tick;
            e.type = types[type];
            e.data1 = e.type == MidiEvent::Type::PitchBend ? 8192 : (e.type == MidiEvent::Type::Controller ? 7 : 0);
            e.data2 = e.type == MidiEvent::Type::Controller ? 100 : 0;
            t->events.push_back (e);
            t->sortEvents();
        }
        project.notifyChanged();
    }), "Insertar evento MIDI");
}

void MidiListPanel::deleteSelected()
{
    auto* t = track();
    if (t == nullptr)
        return;
    const auto rowsSelected = table.getSelectedRows();
    if (rowsSelected.isEmpty())
        return;

    project.checkpoint();
    std::set<uint32_t> noteIds, eventIds;
    for (int i = 0; i < rowsSelected.size(); ++i)
    {
        const int r = rowsSelected[i];
        if (r < 0 || r >= (int) items.size()) continue;
        (items[(size_t) r].isNote ? noteIds : eventIds).insert (items[(size_t) r].id);
    }
    t->notes.erase (std::remove_if (t->notes.begin(), t->notes.end(), [&] (const Note& n) { return noteIds.count (n.id) > 0; }), t->notes.end());
    t->events.erase (std::remove_if (t->events.begin(), t->events.end(), [&] (const MidiEvent& e) { return eventIds.count (e.id) > 0; }), t->events.end());
    project.selection.clear();
    table.deselectAllRows();
    project.notifyChanged();
}

void MidiListPanel::paint (juce::Graphics& g)
{
    style::fillSurface (g, style::windowFace(), getLocalBounds());
}

void MidiListPanel::resized()
{
    auto r = getLocalBounds().reduced (6);
    auto top = r.removeFromTop (28);
    trackSelector.setBounds (top.removeFromLeft (juce::jmin (300, top.getWidth() - 200)));
    top.removeFromLeft (10);
    insert.setBounds (top.removeFromLeft (90));
    top.removeFromLeft (6);
    remove.setBounds (top.removeFromLeft (90));
    r.removeFromTop (6);
    table.setBounds (r);
}
} // namespace ss
