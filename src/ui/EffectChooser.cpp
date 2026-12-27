// EffectChooser.cpp
#include "EffectChooser.h"
#include "Style.h"
#include "../audio/EffectKinds.h"
#include "../model/Song.h"
#include <map>

namespace ss
{
EffectChooser::EffectChooser (Source s, juce::PropertiesFile& settings) : source (std::move (s)), props (settings)
{
    for (auto& d : source.effects)
    {
        Effect e;
        e.description = d;
        const auto kind = effects::kindOf (d.name, d.manufacturerName, d.category);
        e.kind = txt (effects::kindName (kind));
        e.kindOrder = (int) kind;
        e.maker = effects::makerOf (d.manufacturerName);
        if (e.maker.isEmpty()) e.maker = txt ("(sin marca)");
        e.search = d.name + " " + e.maker + " " + e.kind + " " + d.category;
        effects.push_back (std::move (e));
    }
    std::stable_sort (effects.begin(), effects.end(), [] (const Effect& a, const Effect& b)
        { return a.description.name.compareNatural (b.description.name) < 0; });

    groupLabel.setText (txt ("Agrupar por"), juce::dontSendNotification);
    addAndMakeVisible (groupLabel);
    grouping.addItemList ({ txt ("Tipo"), txt ("Marca"), txt ("Tipo y, dentro, marca"), txt ("Marca y, dentro, tipo"), txt ("Nada: lista seguida") }, 1);
    grouping.setSelectedItemIndex (juce::jlimit (0, 4, props.getIntValue ("efectosAgrupar", ByKind)), juce::dontSendNotification);
    grouping.onChange = [this] { save(); rebuild(); };
    addAndMakeVisible (grouping);

    search.setTextToShowWhenEmpty (txt ("Buscar por nombre, marca o tipo..."), style::fieldInk().withAlpha (0.55f));
    search.onTextChange = [this] { rebuild(); };
    search.onEscapeKey = [this]
    {
        if (search.isEmpty()) { if (auto* w = findParentComponentOfClass<juce::DialogWindow>()) w->closeButtonPressed(); }
        else { search.clear(); rebuild(); }
    };
    search.onReturnKey = [this] { pick (list.getSelectedRow()); };
    addAndMakeVisible (search);

    list.setModel (this);
    list.setRowHeight (25);
    addAndMakeVisible (list);
    emptyNote.setJustificationType (juce::Justification::centred);
    emptyNote.setInterceptsMouseClicks (false, false);
    addChildComponent (emptyNote);

    openAll.setButtonText (txt ("Abrir todo"));
    openAll.onClick = [this] { setAllOpen (true); };
    closeAll.setButtonText (txt ("Cerrar todo"));
    closeAll.onClick = [this] { setAllOpen (false); };
    scanButton.setButtonText (txt ("Buscar plugins VST3..."));
    scanButton.onClick = [this]
    {
        juce::MessageManager::callAsync ([scan = source.scan] { if (scan) scan(); });
        if (auto* w = findParentComponentOfClass<juce::DialogWindow>()) w->closeButtonPressed();
    };
    addButton.setButtonText (source.current.isNotEmpty() ? txt ("Cambiar") : txt ("Añadir"));
    addButton.onClick = [this] { pick (list.getSelectedRow()); };
    for (auto* b : { &openAll, &closeAll, &scanButton, &addButton })
        addAndMakeVisible (b);

    for (auto& key : juce::StringArray::fromLines (props.getValue ("efectosAbiertos")))
        if (key.isNotEmpty()) open.insert (key);
    setSize (620, 600);
    rebuild();
    juce::Timer::callAfterDelay (200, [safe = juce::Component::SafePointer<EffectChooser> (this)] // (cuando la ventana ya esté)
    {
        if (safe != nullptr && safe->isShowing()) safe->search.grabKeyboardFocus();
    });
}

void EffectChooser::save()
{
    props.setValue ("efectosAgrupar", grouping.getSelectedItemIndex());
    juce::StringArray keys;
    for (auto& k : open) keys.add (k);
    props.setValue ("efectosAbiertos", keys.joinIntoString ("\n"));
}

void EffectChooser::rebuild()
{
    const auto selectedRow = list.getSelectedRow();
    const auto before = selectedRow >= 0 && selectedRow < (int) items.size() ? items[(size_t) selectedRow] : Item();
    const auto words = juce::StringArray::fromTokens (search.getText().trim(), " ", {});
    const bool searching = search.getText().trim().isNotEmpty();
    std::vector<int> found;
    for (int i = 0; i < (int) effects.size(); ++i)
    {
        bool all = true;
        for (auto& w : words)
            all = all && (w.isEmpty() || effects[(size_t) i].search.containsIgnoreCase (w));
        if (all) found.push_back (i);
    }

    items.clear();
    if (! searching) items.push_back ({ 0, "ninguno", txt ("Ninguno"), 0, kNone });
    const int mode = grouping.getSelectedItemIndex();
    // Los grupos de un nivel, en orden (los tipos, en el suyo; las marcas, por orden alfabético), y lo de dentro
    std::function<void (const std::vector<int>&, std::vector<bool>, int, const juce::String&)> fill =
        [&] (const std::vector<int>& some, std::vector<bool> levels, int level, const juce::String& path)
    {
        if (levels.empty())
        {
            for (int i : some)
                items.push_back ({ level, path + "/" + effects[(size_t) i].description.createIdentifierString(), effects[(size_t) i].description.name, 0, i });
            return;
        }
        const bool byKind = levels.front();
        levels.erase (levels.begin());
        std::map<std::pair<int, juce::String>, std::pair<juce::String, std::vector<int>>> groups;
        for (int i : some)
        {
            const auto& e = effects[(size_t) i];
            auto& g = groups[byKind ? std::make_pair (e.kindOrder, juce::String()) : std::make_pair (0, e.maker.toLowerCase())];
            g.first = byKind ? e.kind : e.maker;
            g.second.push_back (i);
        }
        for (auto& [order, group] : groups)
        {
            const auto key = path + "/" + group.first;
            items.push_back ({ level, key, group.first, (int) group.second.size(), -1 });
            if (searching || open.count (key) > 0)
                fill (group.second, levels, level + 1, key);
        }
    };
    fill (found, mode == ByKind ? std::vector<bool> { true } : mode == ByMaker ? std::vector<bool> { false }
                 : mode == ByKindAndMaker ? std::vector<bool> { true, false } : mode == ByMakerAndKind ? std::vector<bool> { false, true } : std::vector<bool>(),
          0, juce::String (mode));

    list.updateContent();
    // Buscando, queda elegido el primero (Intro lo pone); si no, el que estaba
    int row = -1;
    for (int i = 0; i < (int) items.size() && row < 0; ++i)
        if (searching ? items[(size_t) i].effect >= 0 : before.key.isNotEmpty() && items[(size_t) i].key == before.key)
            row = i;
    if (row >= 0) list.selectRow (row);
    else          list.deselectAllRows();
    emptyNote.setText (effects.empty() ? txt ("No hay plugins de efecto.\nBúscalos con «Buscar plugins VST3...»") : txt ("Ninguno con eso"), juce::dontSendNotification);
    emptyNote.setColour (juce::Label::backgroundColourId, style::field()); // (va sobre la lista: su texto, el que se lea ahí)
    emptyNote.setVisible (found.empty());
    const bool grouped = mode != Ungrouped && ! searching;
    openAll.setEnabled (grouped);
    closeAll.setEnabled (grouped);
    updateButton();
    list.repaint();
}

void EffectChooser::updateButton()
{
    const int row = list.getSelectedRow();
    addButton.setEnabled (row >= 0 && row < (int) items.size() && items[(size_t) row].effect != -1);
}

void EffectChooser::toggle (int row)
{
    if (row < 0 || row >= (int) items.size() || items[(size_t) row].effect != -1 || search.getText().trim().isNotEmpty())
        return;
    const auto key = items[(size_t) row].key;
    if (open.erase (key) == 0) open.insert (key);
    save();
    rebuild();
}

void EffectChooser::setAllOpen (bool on)
{
    // Los de esta forma de agrupar (los de las otras se quedan como estén)
    const auto prefix = juce::String (grouping.getSelectedItemIndex()) + "/";
    for (auto it = open.begin(); it != open.end();)
        it = it->startsWith (prefix) ? open.erase (it) : std::next (it);
    if (on)
        for (size_t before = 0;;) // (al abrir unos aparecen los de dentro)
        {
            rebuild();
            for (auto& i : items) if (i.effect == -1) open.insert (i.key);
            if (open.size() == before) break;
            before = open.size();
        }
    save();
    rebuild();
}

void EffectChooser::pick (int row)
{
    if (row < 0 || row >= (int) items.size())
        return;
    if (items[(size_t) row].effect == -1) { toggle (row); return; }
    if (items[(size_t) row].effect == kNone)
    {
        juce::MessageManager::callAsync ([none = source.none] { if (none) none(); });
        if (auto* w = findParentComponentOfClass<juce::DialogWindow>()) w->closeButtonPressed();
        return;
    }
    juce::MessageManager::callAsync ([choose = source.choose, d = effects[(size_t) items[(size_t) row].effect].description] { if (choose) choose (d); });
    if (auto* w = findParentComponentOfClass<juce::DialogWindow>()) w->closeButtonPressed();
}

void EffectChooser::listBoxItemClicked (int row, const juce::MouseEvent& e) { if (e.getNumberOfClicks() == 1) toggle (row); }
void EffectChooser::listBoxItemDoubleClicked (int row, const juce::MouseEvent&) { if (row >= 0 && row < (int) items.size() && items[(size_t) row].effect != -1) pick (row); }
void EffectChooser::returnKeyPressed (int row) { pick (row); }

void EffectChooser::paintListBoxItem (int row, juce::Graphics& g, int width, int height, bool selected)
{
    if (row < 0 || row >= (int) items.size())
        return;
    const auto& it = items[(size_t) row];
    const auto bg = selected ? style::selectionColour() : style::field();
    if (selected) g.fillAll (bg);
    const auto ink = style::readable (juce::Colours::black, bg);
    auto r = juce::Rectangle<int> (width, height).reduced (8, 0);
    r.removeFromLeft (it.level * 18);
    g.setColour (ink);
    if (it.effect == kNone)
    {
        g.setFont (juce::FontOptions (14.0f));
        g.drawText (it.label, r.withTrimmedLeft (18), juce::Justification::centredLeft, true);
        return;
    }
    if (it.effect < 0)
    {
        const bool isOpen = open.count (it.key) > 0 || search.getText().trim().isNotEmpty();
        const auto c = r.removeFromLeft (12).toFloat().getCentre();
        juce::Path p;
        if (isOpen) p.addTriangle (c.x - 4.5f, c.y - 2.5f, c.x + 4.5f, c.y - 2.5f, c.x, c.y + 4.0f);
        else        p.addTriangle (c.x - 2.5f, c.y - 4.5f, c.x + 4.0f, c.y, c.x - 2.5f, c.y + 4.5f);
        g.fillPath (p);
        r.removeFromLeft (6);
        g.setFont (juce::FontOptions (14.0f, juce::Font::bold));
        g.drawText (it.label + "  (" + juce::String (it.count) + ")", r, juce::Justification::centredLeft, true);
        return;
    }
    const auto& e = effects[(size_t) it.effect];
    const int mode = grouping.getSelectedItemIndex();
    r.removeFromLeft (it.level > 0 ? 18 : 0);
    // A la derecha, lo que el grupo no dice ya
    const auto aside = mode == ByKind ? e.maker : mode == ByMaker ? e.kind : mode == Ungrouped ? e.maker : juce::String();
    if (aside.isNotEmpty())
    {
        const juce::Font f (juce::FontOptions (12.5f));
        g.setFont (f);
        g.setColour (ink.withMultipliedAlpha (0.75f));
        const auto text = mode == Ungrouped ? e.maker + txt (" · ") + e.kind : aside;
        const int w = juce::jmin (r.getWidth() / 2, juce::roundToInt (juce::GlyphArrangement::getStringWidth (f, text)) + 4);
        g.drawText (text, r.removeFromRight (w), juce::Justification::centredRight, true);
        r.removeFromRight (10);
    }
    g.setColour (ink);
    g.setFont (juce::FontOptions (14.0f, e.description.name == source.current ? juce::Font::bold : juce::Font::plain));
    g.drawText (it.label, r, juce::Justification::centredLeft, true);
}

void EffectChooser::paint (juce::Graphics& g) { style::fillSurface (g, style::windowFace(), getLocalBounds()); }

void EffectChooser::resized()
{
    auto r = getLocalBounds().reduced (12);
    search.setBounds (r.removeFromTop (28));
    r.removeFromTop (8);
    auto line = r.removeFromTop (28);
    groupLabel.setBounds (line.removeFromLeft (90));
    closeAll.setBounds (line.removeFromRight (100));
    line.removeFromRight (6);
    openAll.setBounds (line.removeFromRight (100));
    line.removeFromRight (10);
    grouping.setBounds (line);
    r.removeFromTop (8);
    auto bottom = r.removeFromBottom (30);
    r.removeFromBottom (10);
    addButton.setBounds (bottom.removeFromRight (120));
    scanButton.setBounds (bottom.removeFromLeft (juce::jmin (200, bottom.getWidth() - 10)));
    list.setBounds (r);
    emptyNote.setBounds (r.reduced (2));
}
} // namespace ss
