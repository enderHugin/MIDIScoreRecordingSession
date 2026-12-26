// ShortcutEditor.cpp
#include "ShortcutEditor.h"
#include "Style.h"
#include "../model/Song.h"

namespace ss
{
using namespace wheelmods;

namespace
{
const juce::Colour ink { 0xff202020 }, grey { 0xff707070 }, accent { 0xff1a73e8 }, warn { 0xffc62828 };

/** Las combinaciones que se pueden elegir para la rueda. */
const int wheelChoices[] = { None, Alt, Shift, Ctrl, Ctrl | Shift, Ctrl | Alt, Alt | Shift, Ctrl | Alt | Shift, Off };

juce::String choiceText (int mods)
{
    return mods == None ? txt ("Rueda (sin teclas)") : Shortcuts::modsText (mods);
}

bool isNumpad (int c)
{
    using KP = juce::KeyPress;
    return (c >= KP::numberPad0 && c <= KP::numberPad9) || c == KP::numberPadAdd || c == KP::numberPadSubtract
           || c == KP::numberPadMultiply || c == KP::numberPadDivide || c == KP::numberPadDecimalPoint
           || c == KP::numberPadEquals || c == KP::numberPadSeparator || c == KP::numberPadDelete;
}

/** Deja la tecla pulsada como se guarda: signos por su carácter; el resto, código + Ctrl/Alt/Mayús. */
juce::KeyPress normalise (const juce::KeyPress& k)
{
    const auto m = k.getModifiers();
    const auto tc = k.getTextCharacter();
    const int code = k.getKeyCode();
    if (! isNumpad (code) && tc > 32 && tc < 127 && ! juce::CharacterFunctions::isLetterOrDigit (tc)
        && (! m.isCommandDown() || m.isAltDown()))
        return juce::KeyPress ((int) tc, juce::ModifierKeys(), tc);
    const int flags = m.getRawFlags() & (juce::ModifierKeys::shiftModifier | juce::ModifierKeys::ctrlModifier
                                         | juce::ModifierKeys::altModifier | juce::ModifierKeys::commandModifier);
    const int c = code < 256 ? (int) juce::CharacterFunctions::toUpperCase ((juce::juce_wchar) code) : code;
    return juce::KeyPress (c, juce::ModifierKeys (flags), 0);
}

/** Si la tecla tapa una de las fijas (letras de notas, flechas...), cuál. */
juce::String fixedClash (const juce::KeyPress& k)
{
    using KP = juce::KeyPress;
    const auto m = k.getModifiers();
    const int c = k.getKeyCode();
    if (m.isCommandDown() || m.isAltDown())
    {
        if (c == KP::upKey || c == KP::downKey || c == KP::leftKey || c == KP::rightKey)
            return txt ("las flechas");
        return {};
    }
    if (c < 256 && juce::String ("CDEFGAB").containsChar (juce::CharacterFunctions::toUpperCase ((juce::juce_wchar) c)))
        return txt ("escribir notas (C D E F G A B)");
    const std::pair<int, const char*> keys[] = {
        { KP::upKey, "las flechas" }, { KP::downKey, "las flechas" }, { KP::leftKey, "las flechas" },
        { KP::rightKey, "las flechas" }, { KP::homeKey, "Inicio" }, { KP::endKey, "Fin" },
        { KP::pageUpKey, "Re P\xc3\xa1g" }, { KP::pageDownKey, "Av P\xc3\xa1g" }, { KP::tabKey, "Tab" },
        { KP::escapeKey, "Esc" }, { KP::backspaceKey, "Retroceso" } };
    for (auto& [code, name] : keys)
        if (c == code)
            return txt (name);
    return {};
}

void styleButton (juce::TextButton& b, const juce::String& text, const juce::String& tip = {})
{
    b.setButtonText (text);
    if (tip.isNotEmpty()) b.setTooltip (tip);
}
} // namespace

//==============================================================================
/** Capa que tapa el editor mientras se espera la tecla. */
class ShortcutEditor::Overlay : public juce::Component
{
public:
    Overlay (const juce::String& what, std::function<void (juce::KeyPress)> done) : onDone (std::move (done))
    {
        message = txt ("Pulsa la tecla, gira la rueda o haz clic con el botón que quieras,\ncon Ctrl, Alt o Mayús si quieres, para:\n«") + what + txt ("»\n\n(Esc para cancelar)");
        cancel.setButtonText ("Cancelar");
        cancel.setWantsKeyboardFocus (false);
        cancel.onClick = [this] { finish ({}); };
        addAndMakeVisible (cancel);
        setWantsKeyboardFocus (true);
        previousExtra = extraMouseButton;
        extraMouseButton = [safe = juce::Component::SafePointer<Overlay> (this)] (int code)
        {
            if (safe != nullptr) safe->takeMouse (code, juce::ModifierKeys::getCurrentModifiersRealtime());
        };
    }
    ~Overlay() override { extraMouseButton = previousExtra; }
    void mouseDown (const juce::MouseEvent& e) override
    {
        const int code = mousekeys::codeFor (e, nullptr);
        // El clic normal y el derecho, solos, son los de siempre: hacen falta con alguna tecla
        if (code == mousekeys::MiddleClick || Shortcuts::modsOf (e.mods) != wheelmods::None)
            takeMouse (code, e.mods);
    }
    void mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w) override
    {
        const float d = juce::jmax (std::abs (w.deltaX), std::abs (w.deltaY));
        turned += w.isInertial ? 0.0f : d;
        if (! w.isSmooth || turned > 0.15f)
            takeMouse (mousekeys::codeFor (e, &w), e.mods);
    }
    void paint (juce::Graphics& g) override
    {
        g.fillAll (juce::Colours::black.withAlpha (0.35f));
        const auto box = panel();
        g.setColour (juce::Colour (0xfffffff4));
        g.fillRoundedRectangle (box, 8.0f);
        g.setColour (accent);
        g.drawRoundedRectangle (box, 8.0f, 2.0f);
        g.setColour (ink);
        g.setFont (juce::FontOptions (17.0f));
        g.drawFittedText (message, box.reduced (20, 16).withTrimmedBottom (40).toNearestInt(), juce::Justification::centred, 7);
    }
    void resized() override
    {
        const auto box = panel();
        cancel.setBounds (juce::Rectangle<int> (110, 28).withCentre ({ (int) box.getCentreX(), (int) box.getBottom() - 30 }));
    }
    bool keyPressed (const juce::KeyPress& k) override
    {
        if (k.getKeyCode() == juce::KeyPress::escapeKey && ! k.getModifiers().isAnyModifierKeyDown())
            finish ({});
        else
            finish (normalise (k));
        return true;
    }
    bool keyStateChanged (bool) override { return true; }

private:
    juce::Rectangle<float> panel() const { return getLocalBounds().toFloat().withSizeKeepingCentre (500.0f, 220.0f); }
    void takeMouse (int code, juce::ModifierKeys mods)
    {
        if (code == 0) return;
        const int flags = mods.getRawFlags() & (juce::ModifierKeys::shiftModifier | juce::ModifierKeys::ctrlModifier
                                                | juce::ModifierKeys::altModifier | juce::ModifierKeys::commandModifier);
        finish (juce::KeyPress (code, juce::ModifierKeys (flags), 0));
    }
    std::function<void (int)> previousExtra;
    float turned = 0.0f;
    bool finished = false;
    void finish (juce::KeyPress k)
    {
        if (finished) return;
        finished = true;
        auto f = onDone; // el callback puede destruir esta capa
        juce::MessageManager::callAsync ([f, k] { f (k); });
        setVisible (false);
    }
    juce::String message;
    juce::TextButton cancel;
    std::function<void (juce::KeyPress)> onDone;
};

//==============================================================================
class ShortcutEditor::KeyRow : public juce::TreeViewItem
{
public:
    KeyRow (ShortcutEditor& e, const Shortcuts::KeyAction& a) : editor (e), id (a.id) {}
    bool mightContainSubItems() override { return false; }
    int getItemHeight() const override { return 30; }
    juce::String getUniqueName() const override { return id; }
    std::unique_ptr<juce::Component> createItemComponent() override { return std::make_unique<Comp> (editor, id); }

    class Comp : public juce::Component
    {
    public:
        Comp (ShortcutEditor& e, const juce::String& actionId) : editor (e), id (actionId)
        {
            const auto* a = editor.shortcuts.actionFor (id);
            name = a != nullptr ? a->name : id;
            fixed = a != nullptr && a->fixed;
            if (fixed)
                return;
            const auto keys = editor.shortcuts.keysFor (id);
            for (int i = 0; i < keys.size(); ++i)
            {
                auto* b = chips.add (new juce::TextButton (Shortcuts::describe (keys[i])));
                b->setTooltip (txt ("Clic: cambiar o quitar este atajo"));
                b->setColour (juce::TextButton::buttonColourId, juce::Colour (0xfff4f6fb));
                b->onClick = [this, i, b]
                {
                    juce::PopupMenu m;
                    m.addItem (1, txt ("Cambiar..."));
                    m.addItem (2, txt ("Quitar"));
                    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (b), [this, i] (int r)
                    {
                        auto& ed = editor;
                        const auto actionId = id;
                        if (r == 1) ed.capture (actionId, i);
                        if (r == 2)
                        {
                            auto list = ed.shortcuts.keysFor (actionId);
                            list.remove (i);
                            ed.shortcuts.setKeys (actionId, list);
                            ed.refresh();
                        }
                    });
                };
                addAndMakeVisible (b);
            }
            add.setButtonText ("+");
            add.setTooltip (txt ("A\xc3\xb1" "adir otro atajo"));
            add.onClick = [this] { editor.capture (id, -1); };
            addAndMakeVisible (add);
            if (editor.shortcuts.isCustomised (id))
            {
                undo.setButtonText (txt ("\xe2\x86\xba"));
                undo.setTooltip (txt ("Volver al atajo de f\xc3\xa1" "brica: ") + defaultsText (a));
                undo.onClick = [this]
                {
                    auto& ed = editor;
                    ed.shortcuts.resetKeys (id);
                    juce::MessageManager::callAsync ([&ed] { ed.refresh(); });
                };
                addAndMakeVisible (undo);
            }
        }
        static juce::String defaultsText (const Shortcuts::KeyAction* a)
        {
            juce::StringArray parts;
            if (a != nullptr)
                for (auto& k : a->defaults)
                    parts.add (Shortcuts::describe (k));
            return parts.isEmpty() ? txt ("ninguno") : parts.joinIntoString (", ");
        }
        void paint (juce::Graphics& g) override
        {
            g.setColour (fixed ? grey : ink);
            g.setFont (juce::FontOptions (14.0f));
            g.drawText (name, nameArea(), juce::Justification::centredLeft, true);
            if (fixed)
            {
                g.setFont (juce::FontOptions (14.0f, juce::Font::bold));
                g.drawText (editor.shortcuts.textFor (id), getLocalBounds().withTrimmedLeft (nameArea().getRight() + 8),
                            juce::Justification::centredLeft, true);
            }
            if (editor.shortcuts.isCustomised (id))
            {
                g.setColour (accent);
                g.fillEllipse (2.0f, (float) getHeight() * 0.5f - 3.0f, 6.0f, 6.0f);
            }
        }
        void resized() override
        {
            auto r = getLocalBounds().reduced (0, 3).withTrimmedLeft (nameArea().getRight() + 8);
            for (auto* b : chips)
            {
                const int w = juce::jmax (44, juce::GlyphArrangement::getStringWidthInt (juce::FontOptions (14.0f), b->getButtonText()) + 20);
                b->setBounds (r.removeFromLeft (w));
                r.removeFromLeft (4);
            }
            if (! fixed)
            {
                add.setBounds (r.removeFromLeft (26));
                r.removeFromLeft (8);
                undo.setBounds (r.removeFromLeft (26));
            }
        }

    private:
        juce::Rectangle<int> nameArea() const { return { 12, 0, juce::jmin (430, getWidth() / 2), getHeight() }; }
        ShortcutEditor& editor;
        juce::String id, name;
        bool fixed = false;
        juce::OwnedArray<juce::TextButton> chips;
        juce::TextButton add, undo;
    };

private:
    ShortcutEditor& editor;
    juce::String id;
};

//==============================================================================
class ShortcutEditor::WheelRow : public juce::TreeViewItem
{
public:
    WheelRow (ShortcutEditor& e, WheelAction a) : editor (e), action (a) {}
    bool mightContainSubItems() override { return false; }
    int getItemHeight() const override { return 30; }
    juce::String getUniqueName() const override { return Shortcuts::wheelDefs()[(size_t) action].id; }
    std::unique_ptr<juce::Component> createItemComponent() override { return std::make_unique<Comp> (editor, action); }

    class Comp : public juce::Component
    {
    public:
        Comp (ShortcutEditor& e, WheelAction a) : editor (e), action (a)
        {
            const int current = editor.shortcuts.wheelMods (action);
            for (int i = 0; i < (int) std::size (wheelChoices); ++i)
                combo.addItem (choiceText (wheelChoices[i]), i + 1);
            for (int i = 0; i < (int) std::size (wheelChoices); ++i)
                if (wheelChoices[i] == current)
                    combo.setSelectedId (i + 1, juce::dontSendNotification);
            combo.onChange = [this]
            {
                const int i = combo.getSelectedId() - 1;
                if (i < 0) return;
                auto& ed = editor;
                ed.shortcuts.setWheelMods (action, wheelChoices[i]);
                juce::MessageManager::callAsync ([&ed] { ed.refresh(); });
            };
            addAndMakeVisible (combo);
            if (editor.shortcuts.isCustomised (action))
            {
                undo.setButtonText (txt ("\xe2\x86\xba"));
                undo.setTooltip (txt ("Volver a la de f\xc3\xa1" "brica: ")
                                 + choiceText (Shortcuts::wheelDefs()[(size_t) action].defaultMods));
                undo.onClick = [this]
                {
                    auto& ed = editor;
                    ed.shortcuts.resetWheel (action);
                    juce::MessageManager::callAsync ([&ed] { ed.refresh(); });
                };
                addAndMakeVisible (undo);
            }
        }
        void paint (juce::Graphics& g) override
        {
            g.setColour (ink);
            g.setFont (juce::FontOptions (14.0f));
            g.drawText (txt (Shortcuts::wheelDefs()[(size_t) action].name), nameArea(), juce::Justification::centredLeft, true);
            if (editor.shortcuts.isCustomised (action))
            {
                g.setColour (accent);
                g.fillEllipse (2.0f, (float) getHeight() * 0.5f - 3.0f, 6.0f, 6.0f);
            }
        }
        void resized() override
        {
            auto r = getLocalBounds().reduced (0, 3).withTrimmedLeft (nameArea().getRight() + 8);
            combo.setBounds (r.removeFromLeft (220));
            r.removeFromLeft (8);
            undo.setBounds (r.removeFromLeft (26));
        }

    private:
        juce::Rectangle<int> nameArea() const { return { 12, 0, juce::jmin (430, getWidth() / 2), getHeight() }; }
        ShortcutEditor& editor;
        WheelAction action;
        juce::ComboBox combo;
        juce::TextButton undo;
    };

private:
    ShortcutEditor& editor;
    WheelAction action;
};

//==============================================================================
class ShortcutEditor::Category : public juce::TreeViewItem
{
public:
    explicit Category (const juce::String& n) : name (n) {}
    bool mightContainSubItems() override { return true; }
    int getItemHeight() const override { return 28; }
    juce::String getUniqueName() const override { return name; }
    bool canBeSelected() const override { return false; }
    void paintItem (juce::Graphics& g, int width, int height) override
    {
        g.setColour (juce::Colour (0xffe6e9f0));
        g.fillRect (0, 1, width, height - 2);
        g.setColour (ink);
        g.setFont (juce::FontOptions (14.5f, juce::Font::bold));
        g.drawText (name + "  (" + juce::String (getNumSubItems()) + ")", 6, 0, width - 6, height, juce::Justification::centredLeft);
    }
    void itemClicked (const juce::MouseEvent&) override { setOpen (! isOpen()); }

private:
    juce::String name;
};

class RootItem : public juce::TreeViewItem
{
public:
    bool mightContainSubItems() override { return true; }
    juce::String getUniqueName() const override { return "raiz"; }
};

//==============================================================================
ShortcutEditor::ShortcutEditor (Shortcuts& s, juce::File profilesFolder) : shortcuts (s), folder (std::move (profilesFolder))
{
    info.setText (txt ("A todo lo que hace el programa se le puede poner una tecla, la rueda del ratón o un botón, solos o con Ctrl, Alt o "
                       "Mayús: busca lo que quieras y pulsa +. Clic en un atajo para cambiarlo o quitarlo. El punto azul marca lo cambiado; "
                       "↺ lo devuelve a como venía. Si a «subir» le pones la rueda, «bajar» se lleva el otro sentido. "
                       "Aparte, la rueda cambia lo que haya debajo del ratón: es el primer grupo."),
                  juce::dontSendNotification);
    info.setJustificationType (juce::Justification::topLeft);
    info.setFont (juce::FontOptions (14.0f));
    addAndMakeVisible (info);

    addAndMakeVisible (profileLabel);
    profiles.setTextWhenNothingSelected (txt ("(esquemas guardados)"));
    addAndMakeVisible (profiles);
    styleButton (saveAs, txt ("Guardar como..."), txt ("Guarda los atajos actuales con un nombre"));
    styleButton (import, txt ("Importar..."), txt ("A\xc3\xb1" "ade un esquema desde un archivo .json"));
    styleButton (exportButton, txt ("Exportar..."), txt ("Guarda los atajos actuales en un archivo .json"));
    styleButton (reset, txt ("Restaurar los de f\xc3\xa1" "brica"));
    load.setTooltip (txt ("Usa el esquema elegido"));
    load.onClick = [this] { loadProfile(); };
    saveAs.onClick = [this] { saveProfile(); };
    remove.onClick = [this] { deleteProfile(); };
    import.onClick = [this] { importProfile(); };
    exportButton.onClick = [this] { exportProfile(); };
    reset.onClick = [this] { resetAll(); };
    for (auto* b : { &load, &saveAs, &remove, &import, &exportButton, &reset })
        addAndMakeVisible (b);

    search.setTextToShowWhenEmpty (txt ("Buscar funci\xc3\xb3n o atajo..."), style::fieldInk().withAlpha (0.55f));
    search.onTextChange = [this] { refresh(); };
    addAndMakeVisible (search);
    styleButton (expand, txt ("Abrir todo"));
    styleButton (collapse, txt ("Cerrar todo"));
    expand.onClick = [this] { for (int i = 0; root != nullptr && i < root->getNumSubItems(); ++i) root->getSubItem (i)->setOpen (true); };
    collapse.onClick = [this] { for (int i = 0; root != nullptr && i < root->getNumSubItems(); ++i) root->getSubItem (i)->setOpen (false); };
    addAndMakeVisible (expand);
    addAndMakeVisible (collapse);

    tree.setRootItemVisible (false);
    tree.setDefaultOpenness (false); // (son muchas: se abre la que se busca)
    tree.setIndentSize (14);
    tree.setColour (juce::TreeView::backgroundColourId, juce::Colours::white);
    addAndMakeVisible (tree);

    conflicts.setFont (juce::FontOptions (14.0f));
    conflicts.setJustificationType (juce::Justification::topLeft);
    addAndMakeVisible (conflicts);

    fillProfiles();
    refresh();
}

ShortcutEditor::~ShortcutEditor()
{
    tree.setRootItem (nullptr);
}

void ShortcutEditor::paint (juce::Graphics& g)
{
    style::fillSurface (g, style::windowFace(), getLocalBounds());
}

void ShortcutEditor::resized()
{
    auto r = getLocalBounds().reduced (10);
    info.setBounds (r.removeFromTop (58));
    r.removeFromTop (4);
    auto row = r.removeFromTop (28);
    profileLabel.setBounds (row.removeFromLeft (70));
    profiles.setBounds (row.removeFromLeft (180));
    row.removeFromLeft (6);
    for (auto* b : { &load, &saveAs, &remove, &import, &exportButton, &reset })
    {
        const int w = juce::GlyphArrangement::getStringWidthInt (juce::FontOptions (15.0f), b->getButtonText()) + 22;
        b->setBounds (row.removeFromLeft (w));
        row.removeFromLeft (4);
    }
    r.removeFromTop (6);
    row = r.removeFromTop (28);
    collapse.setBounds (row.removeFromRight (100));
    row.removeFromRight (4);
    expand.setBounds (row.removeFromRight (90));
    row.removeFromRight (6);
    search.setBounds (row);
    r.removeFromTop (6);
    const int conflictLines = juce::jlimit (1, 5, juce::StringArray::fromLines (conflicts.getText()).size());
    conflicts.setBounds (r.removeFromBottom (8 + 18 * conflictLines));
    r.removeFromBottom (4);
    tree.setBounds (r);
    if (overlay != nullptr)
        overlay->setBounds (getLocalBounds());
}

void ShortcutEditor::refresh()
{
    std::unique_ptr<juce::XmlElement> openness;
    if (root != nullptr)
        openness = tree.getOpennessState (true);
    tree.setRootItem (nullptr);
    root = std::make_unique<RootItem>();

    const auto filter = search.getText().trim().toLowerCase();
    auto matches = [&] (const juce::String& name, const juce::String& keys)
    {
        return filter.isEmpty() || name.toLowerCase().contains (filter) || keys.toLowerCase().contains (filter);
    };

    // La rueda del ratón, lo primero
    {
        auto cat = std::make_unique<Category> (txt ("Rueda, sobre lo que haya debajo del ratón"));
        for (auto& d : Shortcuts::wheelDefs())
            if (matches (txt (d.name), choiceText (shortcuts.wheelMods (d.action))))
                cat->addSubItem (new WheelRow (*this, d.action));
        if (cat->getNumSubItems() > 0)
            root->addSubItem (cat.release());
    }
    // El teclado, por categorías (en el orden de la lista)
    juce::StringArray order;
    for (auto& a : shortcuts.actions)
        order.addIfNotAlreadyThere (a.category);
    for (auto& c : order)
    {
        auto cat = std::make_unique<Category> (c);
        for (auto& a : shortcuts.actions)
            if (a.category == c && matches (a.name, shortcuts.textFor (a.id)))
                cat->addSubItem (new KeyRow (*this, a));
        if (cat->getNumSubItems() > 0)
            root->addSubItem (cat.release());
    }
    tree.setRootItem (root.get());
    // Buscando, todo a la vista; al dejar de buscar, abierto lo que lo estaba
    if (filter.isNotEmpty())
        for (int i = 0; i < root->getNumSubItems(); ++i)
            root->getSubItem (i)->setOpen (true);
    else if (const auto* state = beforeSearch != nullptr ? beforeSearch.get() : openness.get())
        tree.restoreOpennessState (*state, true);
    if (filter.isEmpty()) beforeSearch.reset();
    else if (beforeSearch == nullptr) beforeSearch = std::move (openness);

    const auto list = shortcuts.conflicts();
    if (list.isEmpty())
    {
        conflicts.setText (txt ("Sin conflictos."), juce::dontSendNotification);
        conflicts.setColour (juce::Label::textColourId, juce::Colour (0xff2e7d32));
    }
    else
    {
        conflicts.setText (txt ("Conflictos (la misma tecla en dos sitios; gana la primera de la lista):\n") + list.joinIntoString ("\n"),
                           juce::dontSendNotification);
        conflicts.setColour (juce::Label::textColourId, warn);
    }
    resized();
}

void ShortcutEditor::capture (const juce::String& id, int replaceIndex)
{
    const auto* a = shortcuts.actionFor (id);
    if (a == nullptr)
        return;
    overlay = std::make_unique<Overlay> (a->name, [this, id, replaceIndex] (juce::KeyPress k)
    {
        overlay.reset();
        if (k.isValid())
            assign (id, replaceIndex, k);
    });
    addAndMakeVisible (*overlay);
    overlay->setBounds (getLocalBounds());
    if (auto* top = getTopLevelComponent())
        top->toFront (true);
    overlay->grabKeyboardFocus();
}

void ShortcutEditor::assign (const juce::String& id, int replaceIndex, juce::KeyPress key)
{
    auto apply = [this, id, replaceIndex, key] (const juce::String& takeFrom)
    {
        if (takeFrom.isNotEmpty())
        {
            auto other = shortcuts.keysFor (takeFrom);
            for (int i = other.size(); --i >= 0;)
                if (Shortcuts::matches (other[i], key) || Shortcuts::matches (key, other[i]))
                    other.remove (i);
            shortcuts.setKeys (takeFrom, other);
        }
        auto list = shortcuts.keysFor (id);
        if (replaceIndex >= 0 && replaceIndex < list.size()) list.set (replaceIndex, key);
        else list.addIfNotAlreadyThere (key);
        shortcuts.setKeys (id, list);
        // La rueda, en un sentido: el otro, para la contraria (si no lo usa nadie)
        const int code = key.getKeyCode();
        const auto* a = shortcuts.actionFor (id);
        if (mousekeys::isWheel (code) && a != nullptr && a->opposite.isNotEmpty())
        {
            const int back = code == mousekeys::WheelUp ? mousekeys::WheelDown : code == mousekeys::WheelDown ? mousekeys::WheelUp
                             : code == mousekeys::WheelLeft ? mousekeys::WheelRight : mousekeys::WheelLeft;
            const juce::KeyPress other (back, key.getModifiers(), 0);
            if (const auto opposite = a->opposite; shortcuts.whoUses (other).isEmpty())
            {
                auto keys = shortcuts.keysFor (opposite);
                keys.add (other);
                shortcuts.setKeys (opposite, keys);
            }
        }
        refresh();
    };

    const auto keyText = Shortcuts::describe (key);
    if (const auto who = shortcuts.whoUses (key, id); who.isNotEmpty())
    {
        const auto* other = shortcuts.actionFor (who);
        juce::AlertWindow::showOkCancelBox (juce::MessageBoxIconType::QuestionIcon, txt ("Atajo ocupado"),
            txt ("\xc2\xab") + keyText + txt ("\xc2\xbb ya es de \xc2\xab") + (other != nullptr ? other->name : who)
                + txt ("\xc2\xbb.\n\n\xc2\xbfQuit\xc3\xa1rselo y ponerlo aqu\xc3\xad?"),
            txt ("S\xc3\xad, cambiarlo"), "Cancelar", nullptr,
            juce::ModalCallbackFunction::create ([apply, who] (int r) { if (r == 1) apply (who); }));
        return;
    }
    // La rueda y los clics ya hacen cosas en la partitura y el mezclador, según lo que haya debajo
    if (mousekeys::isMouse (key.getKeyCode()) && key.getKeyCode() < mousekeys::Back)
    {
        const int mods = Shortcuts::modsOf (key.getModifiers());
        juce::String now;
        if (mousekeys::isWheel (key.getKeyCode()))
        {
            auto uses = shortcuts.wheelUses (mods);
            const int more = uses.size() - 4;
            if (more > 0) { uses.removeRange (4, more); uses.add (txt ("y ") + juce::String (more) + txt (" más")); }
            now = mods == None ? txt ("Moverse por la obra y cambiar los mandos") : uses.joinIntoString ("\n");
        }
        else if (key.getKeyCode() != mousekeys::MiddleClick)
            now = key.getKeyCode() == mousekeys::LeftClick ? txt ("Elegir, copiar o arrastrar con esa tecla") : txt ("El menú de lo que hay debajo");
        if (now.isNotEmpty())
        {
            juce::AlertWindow::showOkCancelBox (juce::MessageBoxIconType::QuestionIcon, txt ("Esa combinación ya hace cosas"),
                txt ("«") + keyText + txt ("», en la partitura y el mezclador, ya es:\n\n") + now + txt ("\n\nSi la usas aquí, mandará esto en todas partes. ¿Ponerla?"),
                txt ("Sí"), "Cancelar", nullptr, juce::ModalCallbackFunction::create ([apply] (int r) { if (r == 1) apply ({}); }));
            return;
        }
    }
    if (const auto clash = fixedClash (key); clash.isNotEmpty())
    {
        juce::AlertWindow::showOkCancelBox (juce::MessageBoxIconType::WarningIcon, txt ("Tecla fija"),
            txt ("\xc2\xab") + keyText + txt ("\xc2\xbb es una tecla fija (") + clash
                + txt (").\nSi la usas aqu\xc3\xad, dejar\xc3\xa1 de hacer eso.\n\n\xc2\xbfPonerla igualmente?"),
            txt ("S\xc3\xad"), "Cancelar", nullptr,
            juce::ModalCallbackFunction::create ([apply] (int r) { if (r == 1) apply ({}); }));
        return;
    }
    apply ({});
}

//==============================================================================
void ShortcutEditor::fillProfiles()
{
    const auto current = profiles.getText();
    profiles.clear (juce::dontSendNotification);
    auto files = folder.findChildFiles (juce::File::findFiles, false, "*.json");
    files.sort();
    int id = 1;
    for (auto& f : files)
        profiles.addItem (f.getFileNameWithoutExtension(), id++);
    for (int i = 0; i < profiles.getNumItems(); ++i)
        if (profiles.getItemText (i) == current)
            profiles.setSelectedItemIndex (i, juce::dontSendNotification);
}

void ShortcutEditor::loadProfile()
{
    const auto name = profiles.getText();
    if (name.isEmpty())
        return;
    if (! shortcuts.loadFrom (folder.getChildFile (name + ".json")))
        juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, txt ("Esquema"), txt ("No se pudo leer el esquema."));
    refresh();
}

void ShortcutEditor::saveProfile()
{
    auto* w = new juce::AlertWindow (txt ("Guardar esquema de atajos"), txt ("Nombre del esquema:"), juce::MessageBoxIconType::NoIcon);
    w->addTextEditor ("name", profiles.getText());
    w->addButton ("Guardar", 1, juce::KeyPress (juce::KeyPress::returnKey));
    w->addButton ("Cancelar", 0, juce::KeyPress (juce::KeyPress::escapeKey));
    w->enterModalState (true, juce::ModalCallbackFunction::create ([this, w] (int r)
    {
        const auto name = juce::File::createLegalFileName (w->getTextEditorContents ("name").trim());
        if (r != 1 || name.isEmpty())
            return;
        folder.createDirectory();
        if (shortcuts.saveTo (folder.getChildFile (name + ".json"), false))
        {
            fillProfiles();
            for (int i = 0; i < profiles.getNumItems(); ++i)
                if (profiles.getItemText (i) == name)
                    profiles.setSelectedItemIndex (i, juce::dontSendNotification);
        }
    }), true);
}

void ShortcutEditor::deleteProfile()
{
    const auto name = profiles.getText();
    if (name.isEmpty())
        return;
    juce::AlertWindow::showOkCancelBox (juce::MessageBoxIconType::QuestionIcon, txt ("Eliminar esquema"),
        txt ("\xc2\xbf" "Eliminar el esquema \xc2\xab") + name + txt ("\xc2\xbb?\n(Los atajos que usas ahora no cambian.)"),
        "Eliminar", "Cancelar", nullptr,
        juce::ModalCallbackFunction::create ([this, name] (int r)
        {
            if (r == 1)
            {
                folder.getChildFile (name + ".json").deleteFile();
                profiles.setText ({}, juce::dontSendNotification);
                fillProfiles();
            }
        }));
}

void ShortcutEditor::importProfile()
{
    chooser = std::make_unique<juce::FileChooser> (txt ("Importar esquema de atajos"), juce::File(), "*.json");
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                          [this] (const juce::FileChooser& fc)
    {
        const auto f = fc.getResult();
        if (! f.existsAsFile())
            return;
        if (! shortcuts.loadFrom (f))
        {
            juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, txt ("Importar"),
                                                    txt ("Ese archivo no es un esquema de atajos."));
            return;
        }
        folder.createDirectory();
        f.copyFileTo (folder.getChildFile (f.getFileName()));
        profiles.setText (f.getFileNameWithoutExtension(), juce::dontSendNotification);
        fillProfiles();
        refresh();
    });
}

void ShortcutEditor::exportProfile()
{
    chooser = std::make_unique<juce::FileChooser> (txt ("Exportar los atajos"),
                                                   juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("mis-atajos.json"),
                                                   "*.json");
    chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::warnAboutOverwriting,
                          [this] (const juce::FileChooser& fc)
    {
        const auto f = fc.getResult();
        if (f != juce::File())
            shortcuts.saveTo (f.withFileExtension (".json"), false);
    });
}

void ShortcutEditor::resetAll()
{
    juce::AlertWindow::showOkCancelBox (juce::MessageBoxIconType::QuestionIcon, txt ("Restaurar"),
        txt ("\xc2\xbfVolver a los atajos de f\xc3\xa1" "brica (teclado y rueda)?\n"
             "Si quieres conservar los tuyos, gu\xc3\xa1rdalos antes como esquema."),
        "Restaurar", "Cancelar", nullptr,
        juce::ModalCallbackFunction::create ([this] (int r)
        {
            if (r == 1)
            {
                shortcuts.resetAll();
                refresh();
            }
        }));
}
} // namespace ss
