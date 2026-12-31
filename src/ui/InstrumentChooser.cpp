// InstrumentChooser.cpp
#include "InstrumentChooser.h"
#include "Style.h"
#include "../audio/FactoryHooks.h"
#include "../model/Song.h"

namespace ss
{
juce::String InstrumentChooser::kindTitle (Kind k)
{
    switch (k)
    {
        case Kind::Opl:       return txt ("General MIDI");
        case Kind::SoundFont: return txt ("General MIDI");
        case Kind::Fm:        return txt ("Sintetizador FM");
        case Kind::Fm6:       return txt ("FM de 6 (DX7)");
        case Kind::Additive:  return txt ("Aditivo");
        case Kind::Samples:   return txt ("Muestras");
        case Kind::Plugin:    return txt ("Plugins VST3");
        case Kind::MidiPort:  return txt ("Aparato MIDI");
    }
    return {};
}

juce::String InstrumentChooser::kindHelp (Kind k)
{
    switch (k)
    {
        case Kind::Opl:       return txt ("Los 128 instrumentos de siempre, con el sintetizador interno (FM): el sabor de las tarjetas de sonido OPL.");
        case Kind::SoundFont: return txt ("Los instrumentos de un archivo SF2: sonidos grabados (SoundFont).");
        case Kind::Fm:        return txt ("Sonidos del sintetizador interno (de fábrica y los que guardes). Se retocan en su ventana.");
        case Kind::Fm6:       return txt ("Seis operadores, como el Yamaha DX7: abre sus sonidos (.syx). El timbre cambia con la fuerza. En su ventana se retoca cada operador.");
        case Kind::Additive:  return txt ("Cada parcial y el ruido, uno a uno y momento a momento: para calcar un instrumento que ya suena en una grabación. En su ventana se arrastran las barras.");
        case Kind::Samples:   return txt ("Sonidos grabados: WAV, AIFF, FLAC, OGG, MP3, IFF/8SVX, S3I, XI, ITS, ITI. En su ventana se ponen el bucle, las teclas, la envolvente...");
        case Kind::Plugin:    return txt ("Instrumentos VST3 instalados en el ordenador.");
        case Kind::MidiPort:  return txt ("Un teclado, un módulo o un sintetizador de fuera (o el de Windows), por un puerto MIDI.");
    }
    return {};
}

InstrumentChooser::InstrumentChooser (Source s) : source (std::move (s))
{
    for (auto k : order)
    {
        auto* b = kindButtons.add (new juce::TextButton (TrackActions::kindTag (k) + "   " + kindTitle (k)));
        b->setClickingTogglesState (false);
        b->setRadioGroupId (7101);
        b->onClick = [this, k] { showKind (k); };
        addAndMakeVisible (b);
    }
    heading.setFont (juce::FontOptions (15.0f, juce::Font::bold));
    addAndMakeVisible (heading);
    help.setFont (juce::FontOptions (13.0f));
    help.setJustificationType (juce::Justification::topLeft);
    help.setMinimumHorizontalScale (1.0f);
    emptyNote.setJustificationType (juce::Justification::centred);
    emptyNote.setAlpha (0.6f); // (más suave que el texto normal, con el color del tema)
    emptyNote.setInterceptsMouseClicks (false, false);
    addAndMakeVisible (help);
    list.setModel (this);
    list.setRowHeight (24);
    list.setWantsKeyboardFocus (true);
    addAndMakeVisible (list);
    searchBox.setFont (juce::FontOptions (14.0f));
    searchBox.setTextToShowWhenEmpty (txt ("Buscar por nombre o número..."), style::fieldInk().withAlpha (0.55f));
    searchBox.setSelectAllWhenFocused (true);
    searchBox.onTextChange = [this] { filter(); };
    searchBox.onDown = [this]
    {
        if (rows.isEmpty()) return;
        list.grabKeyboardFocus();
        if (list.getSelectedRow() < 0) list.selectRow (0);
    };
    searchBox.onReturnKey = [this] // Intro: el primero de los que quedan
    {
        if (rows.isEmpty()) return;
        list.grabKeyboardFocus();
        if (list.getSelectedRow() < 0) choose (0);
        else                           returnKeyPressed (list.getSelectedRow());
    };
    searchBox.onEscapeKey = [this]
    {
        searchBox.clear();
        filter();
        list.grabKeyboardFocus();
    };
    addAndMakeVisible (searchBox);
    groupBox.setTooltip (txt ("Clic derecho en un sonido: pasarlo de un grupo a otro"));
    groupBox.onChange = [this]
    {
        group = groupBox.getSelectedId() - 2;
        filter();
    };
    addChildComponent (groupBox);
    previewButton.isOn = source.previewOn;
    previewButton.setTooltip (txt ("Al elegir un instrumento suenan tres notas. Mientras suena la obra, apagada, si no la enciendes"));
    previewButton.setWantsKeyboardFocus (false);
    previewButton.setMouseClickGrabsKeyboardFocus (false);
    previewButton.onClick = [this]
    {
        if (source.setPreview && source.previewOn) source.setPreview (! source.previewOn());
        previewButton.repaint();
    };
    previewButton.startTimerHz (6);
    addChildComponent (previewButton);
    previewButton.setVisible (source.previewOn != nullptr);
    addChildComponent (emptyNote);
    shown = source.currentKind ? source.currentKind() : Kind::Opl;
    setSize (760, 520);
    showKind (shown);
    factory::changes().addChangeListener (this); // (los sonidos de fábrica pueden cambiar)
}

InstrumentChooser::~InstrumentChooser()
{
    factory::changes().removeChangeListener (this);
    list.setModel (nullptr);
}

void InstrumentChooser::setCompact (bool c)
{
    compact = c;
    static const char* const shortTitles[] = { "GM OPL", "GM SF2", "FM", "FM6 (DX7)", "Aditivo", "Muestras", "Plugins", "MIDI" };
    for (int i = 0; i < kindButtons.size(); ++i)
    {
        kindButtons[i]->setButtonText (c ? txt (shortTitles[i]) : TrackActions::kindTag (order[i]) + "   " + kindTitle (order[i]));
        kindButtons[i]->setTooltip (c ? TrackActions::kindTag (order[i]) + " - " + kindTitle (order[i]) : juce::String());
    }
    heading.setFont (juce::FontOptions (c ? 13.0f : 15.0f, juce::Font::bold));
    help.setFont (juce::FontOptions (c ? 12.5f : 13.0f));
    resized();
    repaint();
}

void InstrumentChooser::showKind (Kind k)
{
    shown = k;
    for (int i = 0; i < kindButtons.size(); ++i)
        kindButtons[i]->setToggleState (order[i] == k, juce::dontSendNotification);
    fillActions();
    group = -1;
    if (source.shown) source.shown (k);
    refresh();
    if (playingRow < 0) list.scrollToEnsureRowIsOnscreen (0); // (no donde se quedó la de otro tipo)
    resized();
}

void InstrumentChooser::fillActions()
{
    const auto k = shown;
    actionButtons.clear();
    const auto names = source.actions ? source.actions (k) : juce::StringArray();
    for (int i = 0; i < names.size(); ++i)
    {
        // Lo que es con los demás (explorar los de otros, publicar el tuyo): botón de Social
        const bool social = names[i] == txt ("Explorar otros") || names[i] == txt ("Publicar este");
        auto* b = actionButtons.add (social ? new style::SocialButton (names[i]) : new juce::TextButton (names[i]));
        b->onClick = [this, k, i] { if (source.act) source.act (k, i); refresh(); };
        addAndMakeVisible (b);
    }
}

void InstrumentChooser::refreshStatus()
{
    const auto now = source.status ? source.status (shown) : juce::String();
    help.setText (now.isNotEmpty() ? now : kindHelp (shown), juce::dontSendNotification);
}

void InstrumentChooser::refresh()
{
    const juce::ScopedValueSetter<bool> quiet (quietSelection, true);
    const auto all = source.items ? source.items (shown) : juce::StringArray();
    const int playing = source.currentKind && source.currentKind() == shown && source.currentRow ? source.currentRow (shown) : -1;
    // Escribiendo algo, solo los que lo contienen (sin mirar mayúsculas ni acentos)
    auto plain = [] (const juce::String& s) { return s.toLowerCase().replaceCharacters (txt ("áàéèíìóòúùüñç"), "aaeeiioouuunc"); };
    const auto wanted = plain (searchBox.getText().trim());
    const auto groups = source.groups ? source.groups (shown) : juce::StringArray();
    if (groups.isEmpty()) group = -1;
    std::vector<int> inGroup ((size_t) groups.size(), 0);
    rows.clear();
    sourceRows.clear();
    playingRow = -1;
    for (int i = 0; i < all.size(); ++i)
        if (wanted.isEmpty() || plain (all[i]).contains (wanted))
        {
            if (! groups.isEmpty() && source.groupOf)
            {
                const int own = source.groupOf (shown, i);
                if (own >= 0 && own < groups.size()) ++inGroup[(size_t) own];
                if (group >= 0 && own != group) continue;
            }
            if (i == playing) playingRow = rows.size();
            rows.add (all[i]);
            sourceRows.push_back (i);
        }
    heading.setText (source.heading ? source.heading() : juce::String(), juce::dontSendNotification);
    refreshStatus();
    // «Todos» y los grupos, cada uno con cuántos hay
    groupBox.setVisible (! groups.isEmpty());
    if (! groups.isEmpty())
    {
        int total = 0;
        for (int n : inGroup) total += n;
        groupBox.clear (juce::dontSendNotification);
        groupBox.addItem (txt ("Todos (") + juce::String (total) + ")", 1);
        for (int i = 0; i < groups.size(); ++i)
            groupBox.addItem (groups[i] + " (" + juce::String (inGroup[(size_t) i]) + ")", i + 2);
        groupBox.setSelectedId (group + 2, juce::dontSendNotification);
    }
    list.updateContent();
    if (playingRow >= 0)
    {
        list.selectRow (playingRow, true, true);
        list.scrollToEnsureRowIsOnscreen (playingRow);
    }
    else
        list.deselectAllRows();
    emptyNote.setText (! all.isEmpty() && wanted.isEmpty() ? txt ("Ninguno en este grupo")
                     : ! all.isEmpty() ? txt ("Ninguno contiene «") + searchBox.getText().trim() + txt ("»")
                     : shown == Kind::Samples ? txt ("Aquí salen los sonidos que vayas abriendo.\nPara empezar: «Abrir archivo...»")
                     : shown == Kind::Plugin ? txt ("No hay plugins de instrumento: «Buscar plugins VST3...»")
                     : shown == Kind::MidiPort ? txt ("No hay ninguna salida MIDI. Al enchufar un aparato, sale aquí.")
                     : txt ("No hay ninguno"), juce::dontSendNotification);
    emptyNote.setColour (juce::Label::backgroundColourId, style::field()); // (va sobre la lista: su texto, el que se lea ahí)
    emptyNote.setVisible (rows.isEmpty());
    // Los botones dependen del instrumento que tenga (editar, publicar): si han cambiado, se ponen los de ahora
    // (después: esto puede venir del clic en uno de ellos)
    const auto names = source.actions ? source.actions (shown) : juce::StringArray();
    bool same = names.size() == actionButtons.size();
    for (int i = 0; same && i < names.size(); ++i)
        same = actionButtons[i]->getButtonText() == names[i];
    if (! same)
        juce::MessageManager::callAsync ([safe = juce::Component::SafePointer<InstrumentChooser> (this)]
        {
            if (safe == nullptr) return;
            safe->fillActions();
            safe->resized();
        });
    repaint();
}

void InstrumentChooser::paintListBoxItem (int row, juce::Graphics& g, int width, int height, bool selected)
{
    if (row < 0 || row >= rows.size())
        return;
    const auto bg = selected ? style::selectionColour() : style::field(); // (todas las filas iguales)
    g.fillAll (bg);
    auto r = juce::Rectangle<int> (width, height).reduced (8, 0);
    if (row == playingRow)
    {
        g.setColour (TrackActions::kindColour (shown));
        g.fillEllipse (r.removeFromLeft (10).withSizeKeepingCentre (8, 8).toFloat());
        r.removeFromLeft (6);
    }
    g.setColour (style::readable (juce::Colours::black, bg));
    g.setFont (juce::FontOptions (14.0f, row == playingRow ? juce::Font::bold : juce::Font::plain));
    g.drawText (rows[row], r, juce::Justification::centredLeft, true);
}

void InstrumentChooser::listBoxItemClicked (int row, const juce::MouseEvent& e)
{
    if (e.mods.isPopupMenu())
    {
        groupMenu (row);
        return;
    }
    pendingRow = -1; // el clic ya lo pone: que no lo repita la espera de selectedRowsChanged (sonaba dos veces)
    if (e.getNumberOfClicks() > 1)
        return; // el segundo de un doble clic: ya está puesto
    choose (row);
}

void InstrumentChooser::choose (int row)
{
    if (source.choose && row >= 0 && row < rows.size())
        source.choose (shown, sourceRows[(size_t) row]);
    refresh();
}

void InstrumentChooser::groupMenu (int row)
{
    pendingRow = -1; // (el clic derecho no lo pone)
    const auto groups = source.groups ? source.groups (shown) : juce::StringArray();
    if (groups.isEmpty() || ! source.groupOf || ! source.moveToGroup || row < 0 || row >= rows.size())
    {
        refresh();
        return;
    }
    const int real = sourceRows[(size_t) row], own = source.groupOf (shown, real);
    juce::PopupMenu m;
    m.addSectionHeader (rows[row]);
    for (int i = 0; i < groups.size(); ++i)
        m.addItem (i + 1, txt ("Está en «") + groups[i] + txt ("»"), true, i == own);
    m.showMenuAsync (juce::PopupMenu::Options().withMousePosition(), [safe = juce::Component::SafePointer<InstrumentChooser> (this), real, k = shown] (int r)
    {
        if (safe == nullptr) return;
        if (r > 0) safe->source.moveToGroup (k, real, r - 1);
        safe->refresh();
    });
}

void InstrumentChooser::filter()
{
    pendingRow = -1; // (escribir no elige: solo enseña)
    stopTimer();
    refresh();
    if (playingRow < 0) list.scrollToEnsureRowIsOnscreen (0);
}

bool InstrumentChooser::SearchBox::keyPressed (const juce::KeyPress& key)
{
    if (key == juce::KeyPress::downKey)
    {
        if (onDown) onDown(); // a los que quedan
        return true;
    }
    if (key == juce::KeyPress::escapeKey && isEmpty())
        return false; // (nada que vaciar: cierra la ventana)
    return juce::TextEditor::keyPressed (key);
}

void InstrumentChooser::PreviewButton::timerCallback()
{
    // (cambia solo al empezar y al acabar de sonar la obra)
    if (const bool now = isOn && isOn(); now != getToggleState())
    {
        setToggleState (now, juce::dontSendNotification);
        repaint();
    }
}

void InstrumentChooser::PreviewButton::paintButton (juce::Graphics& g, bool over, bool down)
{
    const bool lit = isOn && isOn();
    auto r = getLocalBounds();
    getLookAndFeel().drawButtonBackground (g, *this, findColour (juce::TextButton::buttonColourId), over, down);
    auto lamp = r.removeFromLeft (26).toFloat().withSizeKeepingCentre (14.0f, 7.0f).translated (3.0f, 0.0f);
    style::led (g, lamp, juce::Colour (0xff3ddc4a), lit);
    g.setColour (findColour (juce::TextButton::textColourOffId).withMultipliedAlpha (lit ? 1.0f : 0.75f));
    g.setFont (juce::FontOptions (13.0f));
    g.drawText (txt ("Preescucha"), r.withTrimmedLeft (6), juce::Justification::centredLeft, true);
}

void InstrumentChooser::listBoxItemDoubleClicked (int row, const juce::MouseEvent& e)
{
    juce::ignoreUnused (row, e);
    if (source.close) source.close();
}

void InstrumentChooser::visibilityChanged()
{
    if (isShowing())
        takeFocus();
}

void InstrumentChooser::takeFocus()
{
        juce::MessageManager::callAsync ([safe = juce::Component::SafePointer<InstrumentChooser> (this)]
        {
            if (safe != nullptr && safe->isShowing()) safe->list.grabKeyboardFocus();
        });
}

void InstrumentChooser::selectedRowsChanged (int row)
{
    if (quietSelection || row < 0 || row >= rows.size() || row == playingRow || juce::ModifierKeys::currentModifiers.isPopupMenu())
        return;
    // Con las flechas (o al buscar): se pone ese, un poco después (si se pasa por varios rápido, solo el último)
    pendingRow = row;
    startTimer (250);
}

void InstrumentChooser::timerCallback()
{
    if (pendingRow >= 0)
    {
        stopTimer();
        const int row = pendingRow;
        pendingRow = -1;
        if (row < rows.size() && list.getSelectedRow() == row)
            choose (row);
    }
    stopTimer();
}

bool InstrumentChooser::keyPressed (const juce::KeyPress& key)
{
    // Izquierda / derecha: el tipo de antes o el de después (OPL, SF2, FM, muestras...)
    if (key == juce::KeyPress::leftKey || key == juce::KeyPress::rightKey)
    {
        int i = 0;
        while (i < (int) std::size (order) && order[i] != shown) ++i;
        i = juce::jlimit (0, (int) std::size (order) - 1, i + (key == juce::KeyPress::rightKey ? 1 : -1));
        showKind (order[i]);
        list.grabKeyboardFocus();
        return true;
    }
    // Lo que se teclea en la lista, a la casilla de buscar (con las flechas se sigue en la lista); Esc la vacía
    const auto typed = searchBox.getText();
    if (typed.isNotEmpty() && (key == juce::KeyPress::backspaceKey || key == juce::KeyPress::escapeKey))
    {
        searchBox.setText (key == juce::KeyPress::escapeKey ? juce::String() : typed.dropLastCharacters (1), false);
        filter();
        return true;
    }
    const auto c = key.getTextCharacter();
    if (c >= ' ' && ! key.getModifiers().isCommandDown() && ! key.getModifiers().isCtrlDown())
    {
        searchBox.setText (typed + juce::String::charToString (c), false);
        filter();
        return true;
    }
    return false;
}

void InstrumentChooser::returnKeyPressed (int row)
{
    const bool already = pendingRow < 0 && row == playingRow; // ya puesto (y ya ha sonado)
    pendingRow = -1;
    if (source.choose && ! already && row >= 0 && row < rows.size())
        source.choose (shown, sourceRows[(size_t) row]);
    if (source.close) source.close();
}

void InstrumentChooser::paint (juce::Graphics& g)
{
    style::fillSurface (g, style::windowFace(), getLocalBounds());
    // La marca de color de cada tipo, junto a su botón (en fila: debajo)
    for (int i = 0; i < kindButtons.size(); ++i)
    {
        const auto b = kindButtons[i]->getBounds().toFloat();
        g.setColour (TrackActions::kindColour (order[i]));
        if (compact)
            g.fillRoundedRectangle (b.getX() + 4.0f, b.getBottom() + 2.0f, b.getWidth() - 8.0f, 4.0f, 1.5f);
        else
            g.fillRoundedRectangle (juce::Rectangle<float> (6.0f, b.getHeight() - 10.0f).withPosition (b.getX() - 10.0f, b.getY() + 5.0f), 2.0f);
    }
    heading.setColour (juce::Label::textColourId, style::readable (juce::Colours::black, style::windowFace()));
    help.setColour (juce::Label::textColourId, style::readable (juce::Colour (0xff303030), style::windowFace()));
}

void InstrumentChooser::resized()
{
    auto r = getLocalBounds().reduced (compact ? 0 : 12);
    if (compact)
    {
        heading.setBounds (r.removeFromTop (20));
        r.removeFromTop (2);
        auto row = r.removeFromTop (28);
        const int gap = 4, n = kindButtons.size();
        const int w = (row.getWidth() - gap * (n - 1)) / juce::jmax (1, n);
        for (auto* b : kindButtons)
        {
            b->setBounds (row.removeFromLeft (w));
            row.removeFromLeft (gap);
        }
        r.removeFromTop (8); // (la marca de color, debajo de cada uno)
        help.setBounds (r.removeFromTop (32));
    }
    else
    {
        auto left = r.removeFromLeft (200);
        r.removeFromLeft (12);
        left.removeFromLeft (14);
        for (auto* b : kindButtons)
        {
            b->setBounds (left.removeFromTop (40));
            left.removeFromTop (6);
        }
        heading.setBounds (r.removeFromTop (24));
        help.setBounds (r.removeFromTop (40));
    }
    r.removeFromTop (4);
    {
        auto line = r.removeFromTop (26);
        if (source.previewOn)
        {
            previewButton.setBounds (line.removeFromRight (116));
            line.removeFromRight (8);
        }
        if (groupBox.isVisible())
        {
            groupBox.setBounds (line.removeFromRight (juce::jmin (150, line.getWidth() / 2)));
            line.removeFromRight (8);
        }
        searchBox.setBounds (line);
        r.removeFromTop (6);
    }
    // (en la ventana de la pista, sin botones para ese tipo no queda el hueco)
    const bool noButtons = compact && actionButtons.isEmpty();
    auto buttons = noButtons ? juce::Rectangle<int>() : r.removeFromBottom (compact ? 28 : 30);
    if (! noButtons) r.removeFromBottom (compact ? 6 : 8);
    list.setBounds (r);
    emptyNote.setBounds (r.reduced (2));
    // Cada botón a su ancho; si no caben todos, se reparten el sitio (sin que se quede ninguno fuera)
    int total = 0;
    for (auto* b : actionButtons)
        total += b->getBestWidthForHeight (buttons.getHeight()) + 20 + 8 + (dynamic_cast<style::SocialButton*> (b) != nullptr ? 30 : 0);
    const float shrink = total > buttons.getWidth() ? (float) buttons.getWidth() / (float) total : 1.0f;
    for (auto* b : actionButtons)
    {
        b->setBounds (buttons.removeFromLeft ((int) ((float) (b->getBestWidthForHeight (buttons.getHeight()) + 20 + (dynamic_cast<style::SocialButton*> (b) != nullptr ? 30 : 0)) * shrink)));
        buttons.removeFromLeft ((int) (8 * shrink));
    }
}
} // namespace ss
