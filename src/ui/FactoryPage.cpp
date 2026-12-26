// FactoryPage.cpp
#include "FactoryPage.h"
#include "../model/Song.h"

namespace ss
{
FactoryList::FactoryList (Host h) : host (std::move (h))
{
    list.setModel (this);
    list.setRowHeight (22);
    list.setOutlineThickness (1);
    addAndMakeVisible (list);
    auto button = [this] (juce::TextButton& b, const juce::String& text, std::function<void()> run)
    {
        b.setButtonText (text);
        b.onClick = std::move (run);
        addAndMakeVisible (b);
    };
    button (add, txt ("Añadir ▾"), [this]
    {
        juce::PopupMenu m;
        auto items = std::make_shared<std::vector<Addition>> (host.additions());
        for (int i = 0; i < (int) items->size(); ++i)
        {
            const auto& a = (*items)[(size_t) i];
            if (a.run) m.addItem (i + 1, a.text);
            else       m.addSectionHeader (a.text);
        }
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (add), [items] (int r)
        {
            if (r > 0) (*items)[(size_t) (r - 1)].run();
        });
    });
    if (host.rename)
        button (rename, txt ("Renombrar..."), [this] { askName(); });
    button (up, txt ("Subir"), [this] { const int i = list.getSelectedRow(); selectNext = names[i]; host.move (i, -1); updateButtons(); });
    button (down, txt ("Bajar"), [this] { const int i = list.getSelectedRow(); selectNext = names[i]; host.move (i, 1); updateButtons(); });
    button (remove, txt ("Quitar..."), [this] { host.remove (list.getSelectedRow()); });
    if (host.listen)
        button (listen, txt ("Escuchar"), [this] { host.listen (list.getSelectedRow()); });
    factory::changes().addChangeListener (this);
    refresh();
}

FactoryList::~FactoryList()
{
    factory::changes().removeChangeListener (this);
    list.setModel (nullptr);
}

void FactoryList::refresh()
{
    const auto before = selectNext.isNotEmpty() ? selectNext : names[list.getSelectedRow()];
    names = host.names();
    list.updateContent();
    if (const int i = names.indexOf (before); i >= 0)
    {
        list.selectRow (i);
        selectNext.clear();
    }
    else
        list.deselectAllRows();
    list.repaint();
    updateButtons();
}

void FactoryList::updateButtons()
{
    const int i = list.getSelectedRow();
    const bool one = i >= 0 && i < names.size(), free = ! host.busy();
    add.setEnabled (free);
    rename.setEnabled (one && free);
    up.setEnabled (one && free && i > 0);
    down.setEnabled (one && free && i < names.size() - 1);
    remove.setEnabled (one && free && names.size() > host.atLeast);
    listen.setEnabled (one);
}

void FactoryList::listBoxItemDoubleClicked (int row, const juce::MouseEvent&)
{
    if (host.listen && row >= 0 && row < names.size()) host.listen (row);
}

void FactoryList::askName()
{
    const int i = list.getSelectedRow();
    if (i < 0 || i >= names.size()) return;
    const auto name = names[i];
    auto* w = new juce::AlertWindow (txt ("Renombrar, para todos"), txt ("Nombre nuevo de «") + name + txt ("»:"), juce::MessageBoxIconType::NoIcon);
    w->addTextEditor ("name", name);
    w->addButton (txt ("Renombrar"), 1, juce::KeyPress (juce::KeyPress::returnKey));
    w->addButton (txt ("Cancelar"), 0, juce::KeyPress (juce::KeyPress::escapeKey));
    w->enterModalState (true, juce::ModalCallbackFunction::create ([safe = juce::Component::SafePointer<FactoryList> (this), w, name] (int r)
    {
        const auto next = w->getTextEditorContents ("name").trim();
        if (safe == nullptr || r != 1 || next.isEmpty() || next == name) return;
        const int at = safe->names.indexOf (name);
        if (at < 0) return;
        safe->selectNext = next;
        safe->host.rename (at, next);
        safe->updateButtons();
    }), true);
    if (auto* ed = w->getTextEditor ("name")) { ed->grabKeyboardFocus(); ed->selectAll(); }
}

void FactoryList::paintListBoxItem (int row, juce::Graphics& g, int w, int h, bool selected)
{
    if (row < 0 || row >= names.size()) return;
    const auto back = selected ? style::selectionColour() : style::field();
    g.fillAll (back);
    g.setColour (style::readable (style::fieldInk(), back));
    g.setFont (juce::FontOptions (14.0f));
    g.drawText (names[row], 8, 0, w - 12, h, juce::Justification::centredLeft, true);
}

void FactoryList::resized()
{
    auto r = getLocalBounds();
    // Los botones en una columna a la derecha; si es estrecho, en dos filas debajo
    std::vector<juce::TextButton*> all { &add, &up, &down, &remove };
    if (host.rename) all.insert (all.begin() + 1, &rename);
    if (host.listen) all.push_back (&listen);
    if (r.getWidth() >= 380)
    {
        auto col = r.removeFromRight (120);
        r.removeFromRight (8);
        for (auto* b : all)
        {
            b->setBounds (col.removeFromTop (26));
            col.removeFromTop (4);
        }
    }
    else
    {
        auto rows = r.removeFromBottom (60);
        for (int i = 0; i < (int) all.size(); ++i)
            all[(size_t) i]->setBounds (rows.getX() + (i % 3) * (rows.getWidth() / 3), rows.getY() + 6 + (i / 3) * 28, rows.getWidth() / 3 - 4, 25);
    }
    list.setBounds (r);
}
} // namespace ss
