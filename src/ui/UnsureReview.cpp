// UnsureReview.cpp
#include "UnsureReview.h"
#include "../model/Percussion.h"
#include "Style.h"
#include "../model/Notation.h"

namespace ss
{
UnsureReview::UnsureReview (Project& p, AudioEngine& e) : project (p), engine (e)
{
    intro.setText (txt ("Estas notas no traen su duración en el archivo (su final estaba antes que su principio, o no tenían final). "
                        "Elige una, escúchala en su contexto (ella suena más fuerte que lo demás) con cada duración, y quédate con la buena. "
                        "Teclas: ↑ ↓ nota; 1-9 duración; Espacio escuchar; Intro usar y pasar a la siguiente."),
                   juce::dontSendNotification);
    intro.setJustificationType (juce::Justification::topLeft);
    intro.setFont (juce::FontOptions (13.0f));
    addAndMakeVisible (intro);
    list.setModel (this);
    list.setRowHeight (22);
    list.setOutlineThickness (1);
    addAndMakeVisible (list);
    info.setJustificationType (juce::Justification::topLeft);
    info.setFont (juce::FontOptions (14.0f, juce::Font::bold));
    addAndMakeVisible (info);

    play.setButtonText (txt ("► Escuchar (Espacio)"));
    play.onClick = [this] { listen(); };
    use.setButtonText (txt ("Usar esta duración (Intro)"));
    use.onClick = [this] { accept(); };
    next.setButtonText (txt ("Dejarla como está y pasar"));
    next.onClick = [this] { showRow (list.getSelectedRow() + 1); };
    cutAll.setButtonText (txt ("Todas las que quedan: hasta la siguiente nota de su pista"));
    cutAll.setTooltip (txt ("El corte automático: cada nota dura hasta que empieza la siguiente nota de su misma pista. "
                            "Sale del propio archivo (no es una duración inventada), pero es una suposición: escucha antes alguna."));
    cutAll.onClick = [this] { cutAllRemaining(); };
    for (auto* b : { &play, &use, &next, &cutAll })
        addAndMakeVisible (b);

    collect();
    list.setWantsKeyboardFocus (false);   // las teclas (Intro, Espacio, 1-9) son de la revision, no de la lista
    setWantsKeyboardFocus (true);
    setSize (900, 560);
    if (! entries.empty())
        juce::MessageManager::callAsync ([safe = juce::Component::SafePointer<UnsureReview> (this)]
        {
            if (safe != nullptr) { safe->list.selectRow (0); safe->grabKeyboardFocus(); }
        });
}

UnsureReview::~UnsureReview()
{
    stopListening();
}

void UnsureReview::collect()
{
    entries.clear();
    const auto& song = project.song;
    for (int ti = 0; ti < (int) song.tracks.size(); ++ti)
        for (auto& n : song.tracks[(size_t) ti].notes)
            if (n.unsure)
                entries.push_back ({ ti, n.id, n.length });
    std::stable_sort (entries.begin(), entries.end(), [&song] (const Entry& a, const Entry& b)
    {
        const auto* na = song.tracks[(size_t) a.track].findNote (a.noteId);
        const auto* nb = song.tracks[(size_t) b.track].findNote (b.noteId);
        return (na != nullptr ? na->start : 0) < (nb != nullptr ? nb->start : 0);
    });
    list.updateContent();
}

const Note* UnsureReview::current (int* trackIndex) const
{
    const int row = list.getSelectedRow();
    if (row < 0 || row >= (int) entries.size())
        return nullptr;
    const auto& e = entries[(size_t) row];
    if (e.track >= (int) project.song.tracks.size())
        return nullptr;
    if (trackIndex != nullptr)
        *trackIndex = e.track;
    return project.song.tracks[(size_t) e.track].findNote (e.noteId);
}


int UnsureReview::getNumRows() { return (int) entries.size(); }

void UnsureReview::paintListBoxItem (int row, juce::Graphics& g, int width, int height, bool selected)
{
    if (row < 0 || row >= (int) entries.size())
        return;
    const auto& e = entries[(size_t) row];
    const auto& song = project.song;
    const auto& t = song.tracks[(size_t) e.track];
    const auto* n = t.findNote (e.noteId);
    if (selected)
        g.fillAll (style::onField (juce::Colour (0xffcfe0fb)));
    g.setColour (e.done ? style::readable (juce::Colour (0xff2e7d32), style::field()) : style::fieldInk());
    g.setFont (juce::FontOptions (13.0f));
    juce::String s;
    s << (e.done ? txt ("√ ") : "   ") << t.name << "  ·  " << (n != nullptr ? song.formatPosition (n->start) : juce::String ("?"))
      << "  ·  " << (n != nullptr ? percussion::noteLabel (t, n->pitch, song.keyFifths, n->spelling) : juce::String())
      << "  ·  " << (n != nullptr ? describe (song, n->length) : juce::String());
    g.drawText (s, 6, 0, width - 8, height, juce::Justification::centredLeft, true);
}

void UnsureReview::listBoxItemClicked (int, const juce::MouseEvent&)
{
    grabKeyboardFocus();
}

void UnsureReview::returnKeyPressed (int)
{
    accept();
}

void UnsureReview::selectedRowsChanged (int row)
{
    stopListening();
    int ti = -1;
    const auto* n = current (&ti);
    for (auto* b : optionButtons)
        removeChildComponent (b);
    optionButtons.clear();
    options.clear();
    if (n == nullptr)
    {
        info.setText (entries.empty() ? txt ("No quedan notas dudosas.") : juce::String(), juce::dontSendNotification);
        return;
    }
    const auto& t = project.song.tracks[(size_t) ti];
    options = optionsFor (project.song, t, *n, entries[(size_t) row].readLength);
    choice = 0;
    // Si ya se decidió, marcar la que tiene ahora
    for (int i = 0; i < (int) options.size(); ++i)
        if (options[(size_t) i].length == n->length) choice = i;
    for (int i = 0; i < (int) options.size(); ++i)
    {
        auto* b = optionButtons.add (new juce::ToggleButton (juce::String (i + 1) + ".  " + options[(size_t) i].name));
        b->setRadioGroupId (4242);
        b->setToggleState (i == choice, juce::dontSendNotification);
        b->onClick = [this, i] { choice = i; listen(); };
        b->setWantsKeyboardFocus (false);
        addAndMakeVisible (b);
    }
    info.setText (t.name + "  ·  " + project.song.formatPosition (n->start) + "  ·  "
                      + percussion::noteLabel (t, n->pitch, project.song.keyFifths, n->spelling) + txt ("  —  ¿cuánto dura?"),
                  juce::dontSendNotification);
    if (onShowNote)
        onShowNote (ti, n->id);
    resized();
}

void UnsureReview::showRow (int row)
{
    if (row >= 0 && row < (int) entries.size())
    {
        list.selectRow (row);
        list.scrollToEnsureRowIsOnscreen (row);
    }
}

void UnsureReview::listen()
{
    int ti = -1;
    const auto* n = current (&ti);
    if (n == nullptr || options.empty())
        return;
    stopListening();
    // Una copia de la obra para escuchar: la nota con la duración elegida y más fuerte; lo demás, más suave
    Song preview = project.song;
    for (auto& t : preview.tracks)
        for (auto& o : t.notes)
            o.velocity = juce::jmax (1, (int) (o.velocity * 0.4));
    auto& pt = preview.tracks[(size_t) ti];
    if (auto* pn = pt.findNote (n->id))
    {
        pn->length = options[(size_t) choice].length;
        pn->fill = 100;
        pn->velocity = 127;
    }
    pt.mute = false;
    const int measure = project.song.measureLength (project.song.measureAt (n->start));
    const int from = juce::jmax (0, n->start - measure);
    listenEnd = n->start + options[(size_t) choice].length + measure / 2;
    engine.stop();
    engine.updateSequence (preview);
    engine.play (from);
    startTimer (30);
}

void UnsureReview::stopListening()
{
    if (listenEnd < 0.0)
        return;
    stopTimer();
    listenEnd = -1.0;
    engine.stop();
    engine.updateSequence (project.song);
}

void UnsureReview::timerCallback()
{
    if (! engine.isPlaying() || engine.positionTicks() >= listenEnd)
        stopListening();
}

void UnsureReview::accept()
{
    int ti = -1;
    const auto* n = current (&ti);
    if (n == nullptr || options.empty())
        return;
    stopListening();
    project.checkpoint();
    if (auto* note = project.song.tracks[(size_t) ti].findNote (n->id))
    {
        note->length = options[(size_t) choice].length;
        note->unsure = false;
    }
    project.notifyChanged();
    const int row = list.getSelectedRow();
    entries[(size_t) row].done = true;
    list.repaintRow (row);
    // La siguiente sin decidir
    for (int r = row + 1; r < (int) entries.size(); ++r)
        if (! entries[(size_t) r].done) { showRow (r); return; }
    selectedRowsChanged (row);
}

void UnsureReview::cutAllRemaining()
{
    stopListening();
    int count = 0;
    for (auto& e : entries)
        if (! e.done) ++count;
    if (count == 0)
        return;
    juce::AlertWindow::showOkCancelBox (juce::MessageBoxIconType::QuestionIcon, txt ("Corte automático"),
        juce::String (count) + txt (" notas pasarán a durar hasta que empieza la siguiente nota de su pista. "
                                    "Sale del propio archivo, pero es una suposición; se puede deshacer con Ctrl+Z."),
        txt ("Cortar"), txt ("Cancelar"), this,
        juce::ModalCallbackFunction::create ([safe = juce::Component::SafePointer<UnsureReview> (this)] (int r)
        {
            if (r != 1 || safe == nullptr) return;
            auto& self = *safe;
            self.project.checkpoint();
            for (auto& e : self.entries)
            {
                if (e.done) continue;
                auto& t = self.project.song.tracks[(size_t) e.track];
                if (auto* note = t.findNote (e.noteId))
                {
                    note->length = untilNextOnset (t, *note);
                    note->unsure = false;
                    e.done = true;
                }
            }
            self.project.notifyChanged();
            self.list.repaint();
            self.selectedRowsChanged (self.list.getSelectedRow());
        }));
}

bool UnsureReview::keyPressed (const juce::KeyPress& k)
{
    const int row = list.getSelectedRow();
    if (k == juce::KeyPress::downKey) { showRow (row + 1); return true; }
    if (k == juce::KeyPress::upKey)   { showRow (row - 1); return true; }
    if (k == juce::KeyPress::spaceKey) { listen(); return true; }
    if (k == juce::KeyPress::returnKey) { accept(); return true; }
    const auto c = k.getTextCharacter();
    if (c >= '1' && c <= '9' && c - '1' < (int) options.size())
    {
        choice = c - '1';
        if (auto* b = optionButtons[choice]) b->setToggleState (true, juce::dontSendNotification);
        listen();
        return true;
    }
    return false;
}

void UnsureReview::paint (juce::Graphics& g)
{
    style::fillSurface (g, style::windowFace(), getLocalBounds());
}

void UnsureReview::resized()
{
    auto r = getLocalBounds().reduced (12);
    intro.setBounds (r.removeFromTop (52));
    r.removeFromTop (6);
    cutAll.setBounds (r.removeFromBottom (30).removeFromLeft (420));
    r.removeFromBottom (8);
    list.setBounds (r.removeFromLeft (430));
    r.removeFromLeft (12);
    info.setBounds (r.removeFromTop (44));
    for (auto* b : optionButtons)
        b->setBounds (r.removeFromTop (26));
    r.removeFromTop (10);
    auto buttons = r.removeFromTop (30);
    play.setBounds (buttons.removeFromLeft (150));
    buttons.removeFromLeft (6);
    use.setBounds (buttons.removeFromLeft (180));
    r.removeFromTop (6);
    next.setBounds (r.removeFromTop (28).removeFromLeft (200));
}
} // namespace ss
