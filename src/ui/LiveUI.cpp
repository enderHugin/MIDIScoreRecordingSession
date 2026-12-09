// LiveUI.cpp
#include "LiveUI.h"
#include "Style.h"
#include "../model/SongIO.h"

namespace ss
{
namespace
{
juce::String ago (juce::int64 ms)
{
    if (ms <= 0) return {};
    const auto mins = (juce::Time::currentTimeMillis() - ms) / 60000;
    if (mins < 1) return txt ("ahora mismo");
    if (mins < 60) return txt ("hace ") + juce::String (mins) + " min";
    return txt ("hace ") + juce::String (mins / 60) + " h";
}
} // namespace

//==============================================================================
LiveDialog::LiveDialog (net::Live& l, Host h) : live (l), host (std::move (h))
{
    auto label = [this] (juce::Label& lb, const juce::String& t, bool bold = false)
    {
        lb.setText (t, juce::dontSendNotification);
        lb.setFont (juce::FontOptions (14.0f, bold ? juce::Font::bold : juce::Font::plain));
        addAndMakeVisible (lb);
    };
    label (nameLabel, txt ("Tu nombre para los demás:"));
    label (status, {});
    label (listHead, txt ("Compartiendo ahora"), true);
    label (note, txt ("Lo que compartes es público: cualquiera con el programa puede verlo mientras esté activado. "
                      "Mirar y recibir avisos no publica nada tuyo."));
    note.setFont (juce::FontOptions (12.5f));
    note.setColour (juce::Label::textColourId, juce::Colour (0xff505050));
    note.setJustificationType (juce::Justification::topLeft);
    note.setMinimumHorizontalScale (1.0f);

    name.setText (host.name ? host.name() : juce::String());
    name.onTextChange = [this] { if (host.setName) host.setName (name.getText().trim().substring (0, 40)); };
    addAndMakeVisible (name);

    share.setButtonText (txt ("Compartir lo que compongo, en directo"));
    share.setToggleState (live.isSharing(), juce::dontSendNotification);
    share.onClick = [this] { if (host.setSharing) host.setSharing (share.getToggleState()); timerCallback(); };
    addAndMakeVisible (share);
    notify.setButtonText (txt ("Avisarme cuando alguien empiece a compartir"));
    notify.setToggleState (host.notify && host.notify(), juce::dontSendNotification);
    notify.onClick = [this] { if (host.setNotify) host.setNotify (notify.getToggleState()); };
    addAndMakeVisible (notify);

    list.setModel (this);
    list.setRowHeight (40);
    list.setColour (juce::ListBox::backgroundColourId, juce::Colours::white);
    list.setOutlineThickness (1);
    addAndMakeVisible (list);
    watchButton.setButtonText (txt ("Mirar"));
    watchButton.onClick = [this] { watchSelected(); };
    watchButton.setEnabled (false);
    addAndMakeVisible (watchButton);

    peopleChanged();
    startTimer (1000);
}

LiveDialog::~LiveDialog()
{
    list.setModel (nullptr);
}

void LiveDialog::peopleChanged()
{
    rows.clear();
    for (auto& [id, p] : live.people())
        rows.push_back (p);
    std::sort (rows.begin(), rows.end(), [] (const auto& a, const auto& b) { return a.name.compareNatural (b.name) < 0; });
    list.updateContent();
    list.repaint();
    selectedRowsChanged (list.getSelectedRow());
}

void LiveDialog::timerCallback()
{
    status.setText (live.isConnected() ? txt ("Conectado. ") + juce::String ((int) rows.size()) + txt (" compartiendo.")
                                       : txt ("Conectando con el servidor de mensajes..."), juce::dontSendNotification);
    list.repaint();
}

void LiveDialog::paint (juce::Graphics& g) { g.fillAll (style::windowFace()); }

void LiveDialog::resized()
{
    auto r = getLocalBounds().reduced (12);
    auto line = r.removeFromTop (28);
    nameLabel.setBounds (line.removeFromLeft (190));
    name.setBounds (line.reduced (0, 2));
    r.removeFromTop (6);
    share.setBounds (r.removeFromTop (26));
    notify.setBounds (r.removeFromTop (26));
    note.setBounds (r.removeFromTop (36));
    r.removeFromTop (6);
    auto bottom = r.removeFromBottom (30);
    watchButton.setBounds (bottom.removeFromRight (110));
    status.setBounds (bottom);
    r.removeFromBottom (8);
    listHead.setBounds (r.removeFromTop (22));
    list.setBounds (r);
}

void LiveDialog::paintListBoxItem (int row, juce::Graphics& g, int w, int h, bool selected)
{
    if (row < 0 || row >= (int) rows.size()) return;
    const auto& p = rows[(size_t) row];
    const bool me = p.id == live.myId();
    if (selected) g.fillAll (juce::Colour (0xff000080));
    // Un punto verde: en directo
    g.setColour (juce::Colour (0xff2fb34a));
    g.fillEllipse (10.0f, (float) h * 0.5f - 5.0f, 10.0f, 10.0f);
    g.setColour (selected ? juce::Colours::white : juce::Colours::black);
    g.setFont (juce::FontOptions (15.0f, juce::Font::bold));
    g.drawText ((p.name.isNotEmpty() ? p.name : txt ("(sin nombre)")) + (me ? txt (" (tú)") : juce::String()), 30, 2, w - 140, h / 2,
                juce::Justification::bottomLeft, true);
    g.setFont (juce::FontOptions (13.0f));
    g.setColour (selected ? juce::Colours::white.withAlpha (0.8f) : juce::Colour (0xff505050));
    g.drawText (p.title.isNotEmpty() ? txt ("«") + p.title + txt ("»") : txt ("(obra sin título)"), 30, h / 2, w - 140, h / 2 - 2,
                juce::Justification::topLeft, true);
    g.drawText (ago (p.since), w - 110, 0, 102, h, juce::Justification::centredRight);
}

void LiveDialog::selectedRowsChanged (int row)
{
    watchButton.setEnabled (row >= 0 && row < (int) rows.size());
}

void LiveDialog::listBoxItemDoubleClicked (int, const juce::MouseEvent&) { watchSelected(); }

void LiveDialog::watchSelected()
{
    const int row = list.getSelectedRow();
    if (row >= 0 && row < (int) rows.size() && host.watch)
        host.watch (rows[(size_t) row].id);
}

//==============================================================================
WatchView::WatchView (const MusicFont& font, const juce::String& w) : canvas (project, font), who (w)
{
    canvas.readOnly = true;
    holder.addAndMakeVisible (canvas);
    viewport.setViewedComponent (&holder, false);
    viewport.setScrollBarsShown (true, false);
    addAndMakeVisible (viewport);
    hScroll.addListener (this);
    hScroll.setAutoHide (false);
    addAndMakeVisible (hScroll);
    info.setFont (juce::FontOptions (14.0f));
    info.setText (txt ("Esperando la partitura de ") + who + "...", juce::dontSendNotification);
    addAndMakeVisible (info);
    openCopy.setButtonText (txt ("Abrir una copia"));
    openCopy.setTooltip (txt ("Abrir lo que se ve ahora como una obra tuya (sin título), para copiar o seguir desde ahí"));
    openCopy.onClick = [this] { if (any && onOpenCopy) onOpenCopy (project.song); };
    openCopy.setEnabled (false);
    addAndMakeVisible (openCopy);
}

WatchView::~WatchView()
{
    hScroll.removeListener (this);
}

void WatchView::setWho (const juce::String& w, const juce::String& title)
{
    who = w;
    if (any)
        info.setText (txt ("En directo: ") + who + (title.isNotEmpty() ? txt (" — «") + title + txt ("»") : juce::String()),
                      juce::dontSendNotification);
}

void WatchView::scoreArrived (const juce::MemoryBlock& gz)
{
    if (gz.isEmpty())
    {
        info.setText (who + txt (" ha dejado de compartir. Lo último que se vio sigue aquí."), juce::dontSendNotification);
        return;
    }
    juce::MemoryInputStream raw (gz, false);
    juce::GZIPDecompressorInputStream unzip (raw);
    juce::MemoryBlock data;
    {
        juce::MemoryOutputStream out (data, false);
        out.writeFromInputStream (unzip, 32 * 1024 * 1024);
    }
    if (data.isEmpty()) return;
    const auto tmp = juce::File::createTempFile (".session");
    tmp.replaceWithData (data.getData(), data.getSize());
    Song song;
    juce::String error;
    const bool ok = io::loadProject (tmp, song, error);
    tmp.deleteFile();
    if (! ok) return;
    const double keepScroll = canvas.scrollTick;
    const auto keepY = viewport.getViewPositionY();
    project.setSong (std::move (song), {});
    canvas.scrollTick = keepScroll;
    any = true;
    openCopy.setEnabled (true);
    info.setText (txt ("En directo: ") + who, juce::dontSendNotification);
    layoutCanvas();
    viewport.setViewPosition (0, keepY);
    canvas.repaint();
}

void WatchView::layoutCanvas()
{
    const int width = viewport.getMaximumVisibleWidth();
    holder.setSize (width, juce::jmax (canvas.totalHeight() + 20, viewport.getMaximumVisibleHeight()));
    canvas.setBounds (holder.getLocalBounds());
    const double total = juce::jmax ((double) project.song.endTick() + project.song.ticksPerMeasure() * 4,
                                     canvas.scrollTick + canvas.visibleTicks() * 1.2);
    hScroll.setRangeLimits (0.0, total, juce::dontSendNotification);
    hScroll.setCurrentRange (canvas.scrollTick, canvas.visibleTicks(), juce::dontSendNotification);
}

void WatchView::scrollBarMoved (juce::ScrollBar*, double start)
{
    canvas.scrollTick = juce::jmax (0.0, start);
    canvas.repaint();
}

void WatchView::paint (juce::Graphics& g) { g.fillAll (style::windowFace()); }

void WatchView::resized()
{
    auto r = getLocalBounds();
    auto top = r.removeFromTop (34).reduced (8, 4);
    openCopy.setBounds (top.removeFromRight (140));
    info.setBounds (top);
    hScroll.setBounds (r.removeFromBottom (14));
    viewport.setBounds (r);
    layoutCanvas();
}

//==============================================================================
Toast::Toast()
{
    button.onClick = [this] { setVisible (false); if (action) action(); };
    addAndMakeVisible (button);
    setAlwaysOnTop (true);
}

void Toast::show (const juce::String& t, const juce::String& buttonText, std::function<void()> a)
{
    text = t;
    action = std::move (a);
    button.setButtonText (buttonText);
    button.setVisible (buttonText.isNotEmpty());
    setVisible (true);
    toFront (false);
    repaint();
    startTimer (9000);
}

void Toast::timerCallback()
{
    stopTimer();
    setVisible (false);
}

void Toast::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat().reduced (1.0f);
    g.setColour (juce::Colour (0xf0202830));
    g.fillRoundedRectangle (r, 8.0f);
    g.setColour (juce::Colour (0xff2fb34a));
    g.fillEllipse (14.0f, r.getCentreY() - 5.0f, 10.0f, 10.0f);
    g.setColour (juce::Colours::white);
    g.setFont (juce::FontOptions (14.0f));
    g.drawFittedText (text, 32, 0, getWidth() - (button.isVisible() ? 130 : 40), getHeight(), juce::Justification::centredLeft, 2);
}

void Toast::resized()
{
    button.setBounds (getWidth() - 96, (getHeight() - 28) / 2, 84, 28);
}

void Toast::mouseUp (const juce::MouseEvent&) { setVisible (false); }
} // namespace ss
