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
    label (accountLabel, {});
    label (worksHead, txt ("Tu nube"), true);
    auto button = [this] (juce::TextButton& b, const juce::String& text, std::function<void()> f, const juce::String& tip)
    {
        b.setButtonText (text);
        b.setTooltip (tip);
        b.onClick = [f] { if (f) f(); };
        addAndMakeVisible (b);
    };
    button (accountButton, {}, host.openAccount, txt ("Conectar tu cuenta de GitHub (para publicar, valorar y llevar tus cosas a tus otros aparatos)"));
    button (openMusicButton, txt ("Abrir publicaciones..."), host.openMusic, txt ("Abrir una obra publicada: tuya o de otro"));
    button (publishButton, txt ("Publicar esta obra..."), host.publishMusic, txt ("Poner la obra que tienes abierta para que otros la abran"));
    button (syncButton, txt ("Tus ajustes en tus aparatos..."), host.syncSettings, txt ("Temas, instrumentos y lo que elijas, iguales en el programa, la web y el móvil"));
    label (status, {});
    label (listHead, txt ("Emitiendo ahora"), true);
    label (liveHead, txt ("Con los demás"), true);
    label (note, txt ("Lo que compartes es público: cualquiera con el programa puede verlo mientras esté activado. "
                      "Mirar y recibir avisos no publica nada tuyo."));
    note.setFont (juce::FontOptions (12.5f));
    note.setAlpha (0.72f); // (más suave que el texto normal, con el color del tema)
    note.setJustificationType (juce::Justification::topLeft);
    note.setMinimumHorizontalScale (1.0f);

    name.setText (host.name ? host.name() : juce::String());
    name.onTextChange = [this] { if (host.setName) host.setName (name.getText().trim().substring (0, 40)); };
    addAndMakeVisible (name);

    share.setButtonText (txt ("Emitir en directo (quien mire ve y oye el programa)"));
    share.setToggleState (live.isSharing(), juce::dontSendNotification);
    share.onClick = [this] { if (host.setSharing) host.setSharing (share.getToggleState()); timerCallback(); };
    addAndMakeVisible (share);
    notify.setButtonText (txt ("Avisarme cuando alguien empiece a compartir"));
    notify.setToggleState (host.notify && host.notify(), juce::dontSendNotification);
    notify.onClick = [this] { if (host.setNotify) host.setNotify (notify.getToggleState()); };
    addAndMakeVisible (notify);

    autoPick.setButtonText (txt ("Elegir automáticamente el equipo (el que esté usando)"));
    autoPick.setTooltip (txt ("Si alguien emite desde varios equipos a la vez (el PC y el iPad, p. ej.): "
                              "ver siempre aquel en el que ha hecho algo lo último, saltando solo de uno a otro. "
                              "Si eliges un equipo de la lista, se quita."));
    autoPick.setToggleState (host.autoPick && host.autoPick(), juce::dontSendNotification);
    autoPick.onClick = [this] { if (host.setAutoPick) host.setAutoPick (autoPick.getToggleState()); list.repaint(); };
    addAndMakeVisible (autoPick);

    list.setModel (this);
    list.setRowHeight (40);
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
    // Una entrada por persona: la misma cuenta (o, sin cuenta, el mismo nombre) desde varios
    // equipos va junta, y debajo cada equipo con su nombre
    std::map<juce::String, std::vector<net::Live::Person>> groups;
    for (auto& [id, p] : live.people())
        groups[p.account.isNotEmpty() ? "a:" + p.account : "n:" + p.name + (p.name.isEmpty() ? id : juce::String())].push_back (p);
    std::vector<std::vector<net::Live::Person>> sorted;
    for (auto& [key, g] : groups)
    {
        std::stable_sort (g.begin(), g.end(), [] (const auto& a, const auto& b)
        {
            return juce::jmax (a.active, a.since) > juce::jmax (b.active, b.since);
        });
        sorted.push_back (g);
    }
    std::sort (sorted.begin(), sorted.end(), [] (const auto& a, const auto& b) { return a[0].name.compareNatural (b[0].name) < 0; });
    // Lo que estaba elegido sigue elegido (aunque cambie el orden)
    const int sel = list.getSelectedRow();
    const auto selId = sel >= 0 && sel < (int) rows.size() ? rows[(size_t) sel].p.id + juce::String ((int) rows[(size_t) sel].kind) : juce::String();
    rows.clear();
    peopleCount = (int) sorted.size();
    for (auto& g : sorted)
    {
        if (g.size() == 1)
        {
            rows.push_back ({ Row::single, g[0], 1 });
            continue;
        }
        // La persona: con el equipo que no es este (si eres tú en varios) y que ha usado lo último
        auto head = g[0];
        for (auto& p : g)
            if (p.id != live.myId()) { head = p; break; }
        rows.push_back ({ Row::person, head, (int) g.size() });
        for (auto& p : g)
            rows.push_back ({ Row::device, p, 1 });
    }
    list.updateContent();
    int keep = -1;
    for (size_t i = 0; i < rows.size(); ++i)
        if (selId.isNotEmpty() && rows[i].p.id + juce::String ((int) rows[i].kind) == selId)
            keep = (int) i;
    if (keep >= 0) list.selectRow (keep, true, true);
    else list.deselectAllRows();
    list.repaint();
    selectedRowsChanged (list.getSelectedRow());
}

void LiveDialog::timerCallback()
{
    const auto acc = host.account ? host.account() : juce::String();
    accountLabel.setText (acc.isNotEmpty() ? txt ("Tu cuenta: ") + acc : txt ("Sin cuenta: puedes mirar y abrir, no publicar"), juce::dontSendNotification);
    accountButton.setButtonText (acc.isNotEmpty() ? txt ("Cuenta...") : txt ("Conectar..."));
    autoPick.setToggleState (host.autoPick && host.autoPick(), juce::dontSendNotification);
    status.setText (live.isConnected() ? txt ("Conectado. ") + juce::String (peopleCount) + txt (" compartiendo.")
                                       : txt ("Conectando con el servidor de mensajes..."), juce::dontSendNotification);
    list.repaint();
}

void LiveDialog::paint (juce::Graphics& g) { style::fillSurface (g, style::windowFace(), getLocalBounds()); }

void LiveDialog::resized()
{
    // Solo el directo: tu nombre, emitir, avisos y quién está emitiendo (la cuenta, las obras y los
    // ajustes tienen su entrada en Archivo › Nube / Social)
    for (auto* c : std::initializer_list<juce::Component*> { &worksHead, &accountLabel, &accountButton, &publishButton, &syncButton, &openMusicButton, &liveHead })
        c->setVisible (false);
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
    r.removeFromBottom (6);
    autoPick.setBounds (r.removeFromBottom (26));
    r.removeFromBottom (4);
    listHead.setBounds (r.removeFromTop (22));
    list.setBounds (r);
}

void LiveDialog::paintListBoxItem (int row, juce::Graphics& g, int w, int h, bool selected)
{
    if (row < 0 || row >= (int) rows.size()) return;
    const auto& r = rows[(size_t) row];
    const auto& p = r.p;
    const bool me = p.id == live.myId();
    // La misma cuenta en otro aparato (la web, el móvil...): también eres tú
    const bool mine = p.account.isNotEmpty() && p.account == live.myAccount;
    const bool meElsewhere = ! me && mine;
    if (selected) g.fillAll (style::selectionColour());
    const auto ink = selected ? juce::Colours::white : style::fieldInk();
    const auto soft = selected ? juce::Colours::white.withAlpha (0.8f) : style::fieldInk (juce::Colour (0xff505050));
    const auto who = p.name.isNotEmpty() ? p.name : txt ("(sin nombre)");
    const auto device = p.device.isNotEmpty() ? p.device : txt ("(equipo sin nombre)");
    const auto title = p.title.isNotEmpty() ? txt ("«") + p.title + txt ("»") : txt ("(obra sin título)");
    if (r.kind == Row::device)
    {
        // Uno de sus equipos, debajo de su nombre: el punto, más pequeño y más adentro
        int head = row;
        while (head > 0 && rows[(size_t) head].kind != Row::person) --head;
        const bool latest = ! me && rows[(size_t) head].p.id == p.id;   // en el que ha hecho algo lo último
        g.setColour (juce::Colour (0xff2fb34a));
        g.fillEllipse (34.0f, (float) h * 0.5f - 4.0f, 8.0f, 8.0f);
        g.setColour (ink);
        g.setFont (juce::FontOptions (14.0f, juce::Font::bold));
        g.drawText (device + (me ? txt (" (este, aquí)") : juce::String()), 50, 2, w - 160, h / 2, juce::Justification::bottomLeft, true);
        g.setFont (juce::FontOptions (13.0f));
        g.setColour (soft);
        g.drawText (title, 50, h / 2, w - 160, h / 2 - 2, juce::Justification::topLeft, true);
        g.drawText (latest ? txt ("el último usado") : ago (juce::jmax (p.active, p.since)), w - 120, 0, 112, h, juce::Justification::centredRight);
        return;
    }
    // Un punto verde: en directo
    g.setColour (juce::Colour (0xff2fb34a));
    g.fillEllipse (10.0f, (float) h * 0.5f - 5.0f, 10.0f, 10.0f);
    g.setColour (ink);
    g.setFont (juce::FontOptions (15.0f, juce::Font::bold));
    if (r.kind == Row::person)
    {
        g.drawText (who + (mine ? txt (" (tú)") : juce::String()) + txt (" · desde ") + juce::String (r.count) + txt (" equipos"),
                    30, 2, w - 140, h / 2, juce::Justification::bottomLeft, true);
        g.setFont (juce::FontOptions (13.0f));
        g.setColour (soft);
        g.drawText (host.autoPick && host.autoPick() ? txt ("Se ve el que esté usando: ahora, ") + device
                                                     : txt ("Elige debajo cuál ver"),
                    30, h / 2, w - 140, h / 2 - 2, juce::Justification::topLeft, true);
        return;
    }
    g.drawText (who + (me ? txt (" (tú, aquí)")
                          : meElsewhere ? txt (" (tú, en ") + device + ")"
                          : p.device.isNotEmpty() ? txt (" (desde ") + p.device + ")"
                          : juce::String()), 30, 2, w - 140, h / 2,
                juce::Justification::bottomLeft, true);
    g.setFont (juce::FontOptions (13.0f));
    g.setColour (soft);
    g.drawText (title, 30, h / 2, w - 140, h / 2 - 2, juce::Justification::topLeft, true);
    g.drawText (ago (p.since), w - 110, 0, 102, h, juce::Justification::centredRight);
}

void LiveDialog::selectedRowsChanged (int row)
{
    // (este mismo programa no se puede mirar)
    watchButton.setEnabled (row >= 0 && row < (int) rows.size() && rows[(size_t) row].p.id != live.myId());
}

void LiveDialog::listBoxItemDoubleClicked (int, const juce::MouseEvent&) { watchSelected(); }

void LiveDialog::watchSelected()
{
    const int row = list.getSelectedRow();
    if (row < 0 || row >= (int) rows.size() || ! host.watch) return;
    const auto& r = rows[(size_t) row];
    if (r.p.id == live.myId()) return;
    // Un equipo elegido: ese (y ya no salta solo a otro); su nombre: el que esté usando
    if (r.kind == Row::device && host.setAutoPick)
    {
        host.setAutoPick (false);
        autoPick.setToggleState (false, juce::dontSendNotification);
    }
    host.watch (r.p.id);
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
    hear.setButtonText (txt ("Oír"));
    hear.setTooltip (txt ("Oír lo que reproduce mientras lo miras (si no está sonando lo tuyo)"));
    hear.setToggleState (true, juce::dontSendNotification);
    hear.onClick = [this] { if (hear.getToggleState()) { if (remotePlaying) startSound(); } else stopSound(); };
    addAndMakeVisible (hear);
    canvas.getPlayhead = [this] { return playheadNow(); };
}

WatchView::~WatchView()
{
    stopSound();
    hScroll.removeListener (this);
}

void WatchView::setPresent (bool now)
{
    if (now == present || (! now && ! any)) return; // antes de ver nada, aún no cuenta
    present = now;
    info.setText (now ? txt ("En directo: ") + who + txt (" (ha vuelto: se sigue viendo)")
                      : who + txt (" se ha desconectado. Lo último que se vio sigue aquí, y en cuanto vuelva se sigue viendo solo."),
                  juce::dontSendNotification);
}

void WatchView::setWho (const juce::String& w, const juce::String& title)
{
    who = w;
    if (! present) return;
    if (any)
        info.setText (txt ("En directo: ") + who + (title.isNotEmpty() ? txt (" — «") + title + txt ("»") : juce::String()),
                      juce::dontSendNotification);
}

void WatchView::scoreArrived (const juce::MemoryBlock& gz)
{
    if (gz.isEmpty())
    {
        info.setText (who + txt (" ha dejado de compartir. Lo último que se vio sigue aquí, y si vuelve a compartir se sigue viendo solo."),
                      juce::dontSendNotification);
        return;
    }
    present = true;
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
    if (sounding && onSongWhilePlaying)
        onSongWhilePlaying (project.song);
    canvas.scrollTick = keepScroll;
    any = true;
    openCopy.setEnabled (true);
    info.setText (txt ("En directo: ") + who, juce::dontSendNotification);
    layoutCanvas();
    viewport.setViewPosition (0, keepY);
    canvas.repaint();
}

void WatchView::gestureArrived (const juce::var& v)
{
    if (! any)
        return;
    canvas.setRemoteGesture (v);
    // Su puntero siempre a la vista (salvo mientras suena: entonces manda el cursor)
    if (! remotePlaying)
        follow (canvas.remoteGestureTick());
}

void WatchView::playbackArrived (const juce::var& v)
{
    const bool on = v.isObject() && (int) v.getProperty ("on", 0) != 0;
    if (on)
    {
        const double tick = (double) v.getProperty ("k", 0.0);
        ticksPerMs = (double) v.getProperty ("tpm", 0.0);
        const bool wasPlaying = remotePlaying;
        const double expected = playheadNow();
        remoteTick = tick;
        remoteAt = juce::Time::getMillisecondCounter();
        remotePlaying = true;
        // Lo oigo: empezar, o volver a ponerse a la par si se ha ido más de medio pulso
        if (hear.getToggleState() && (! sounding || ! wasPlaying || std::abs (expected - tick) > kPPQ / 2))
            startSound();
        if (onLoop) onLoop ((int) v.getProperty ("a", 0), (int) v.getProperty ("b", 0));
        startTimerHz (30);
    }
    else
    {
        remotePlaying = false;
        stopSound();
        stopTimer();
    }
    canvas.repaint();
}

double WatchView::playheadNow() const
{
    if (! remotePlaying)
        return -1.0;
    if (sounding && soundPosition)
        if (const double p = soundPosition(); p >= 0.0)
            return p;
    return remoteTick + ticksPerMs * (double) (juce::Time::getMillisecondCounter() - remoteAt);
}

void WatchView::startSound()
{
    if (! any || ! onPlay)
        return;
    sounding = onPlay (project.song, remoteTick + ticksPerMs * (double) (juce::Time::getMillisecondCounter() - remoteAt));
}

void WatchView::stopSound()
{
    if (sounding && onStop)
        onStop();
    sounding = false;
}

void WatchView::follow (double tick)
{
    if (tick < 0.0)
        return;
    const double vis = canvas.visibleTicks();
    if (tick > canvas.scrollTick + vis * 0.92 || tick < canvas.scrollTick)
    {
        canvas.scrollTick = juce::jmax (0.0, tick - vis * 0.05);
        hScroll.setCurrentRange (canvas.scrollTick, vis, juce::dontSendNotification);
        canvas.repaint();
    }
}

void WatchView::timerCallback()
{
    if (! remotePlaying)
    {
        stopTimer();
        return;
    }
    follow (playheadNow());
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

void WatchView::paint (juce::Graphics& g) { style::fillSurface (g, style::windowFace(), getLocalBounds()); }

void WatchView::resized()
{
    auto r = getLocalBounds();
    auto top = r.removeFromTop (34).reduced (8, 4);
    openCopy.setBounds (top.removeFromRight (140));
    hear.setBounds (top.removeFromRight (70));
    info.setBounds (top);
    hScroll.setBounds (r.removeFromBottom (14));
    viewport.setBounds (r);
    layoutCanvas();
}

//==============================================================================
LiveBadge::LiveBadge()
{
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
    setTooltip (txt ("Estás compartiendo en directo. Pulsa para ver quién te mira o dejar de compartir."));
    startTimer (800);
}

void LiveBadge::setLive (bool on)
{
    live = on;
    setTooltip (on ? txt ("Estás emitiendo en directo. Pulsa para ver quién te mira o dejar de emitir.")
                   : txt ("En directo: pulsa para emitir desde aquí, ver dónde más estás conectado o mirar a otros."));
    repaint();
}

void LiveBadge::setWatchers (int count)
{
    if (count != watchers) { watchers = count; repaint(); }
}

void LiveBadge::drawEye (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour c)
{
    juce::Path eye;
    const float cx = r.getCentreX(), cy = r.getCentreY(), w = r.getWidth() * 0.5f, h = r.getHeight() * 0.42f;
    eye.startNewSubPath (cx - w, cy);
    eye.quadraticTo (cx, cy - h * 2.0f, cx + w, cy);
    eye.quadraticTo (cx, cy + h * 2.0f, cx - w, cy);
    eye.closeSubPath();
    g.setColour (c);
    g.strokePath (eye, juce::PathStrokeType (1.4f));
    g.fillEllipse (cx - h * 0.8f, cy - h * 0.8f, h * 1.6f, h * 1.6f);
}

void LiveBadge::paint (juce::Graphics& g)
{
    if (! live)
    {
        // Sin emitir: un ojo gris, donde estará el aviso al emitir
        // sobre el mismo fondo claro que la barra de estado, en gris oscuro
        g.fillAll (juce::Colour (ss::style::face));
        drawEye (g, getLocalBounds().toFloat().withSizeKeepingCentre (20.0f, 11.0f), juce::Colour (0xff505050));
        return;
    }
    auto r = getLocalBounds().toFloat().reduced (1.0f, 2.0f);
    const auto red = juce::Colour (0xffd81e1e);
    g.setColour (red);
    g.fillRoundedRectangle (r, 3.0f);
    auto inner = r.reduced (6.0f, 0.0f);
    g.setColour (juce::Colours::white.withAlpha (blink ? 1.0f : 0.35f));
    g.fillEllipse (inner.getX(), inner.getCentreY() - 3.5f, 7.0f, 7.0f);
    inner.removeFromLeft (11.0f);
    g.setColour (juce::Colours::white);
    g.setFont (juce::FontOptions (12.0f, juce::Font::bold));
    const auto label = txt ("EN DIRECTO");
    const float tw = juce::GlyphArrangement::getStringWidth (g.getCurrentFont(), label);
    g.drawText (label, inner.removeFromLeft (tw + 4.0f), juce::Justification::centredLeft, false);
    inner.removeFromLeft (8.0f);
    drawEye (g, inner.removeFromLeft (18.0f).withSizeKeepingCentre (18.0f, 10.0f), juce::Colours::white);
    inner.removeFromLeft (4.0f);
    g.drawText (juce::String (watchers), inner, juce::Justification::centredLeft, false);
}

void LiveBadge::mouseUp (const juce::MouseEvent& e)
{
    if (contains (e.getPosition()) && onClick)
        onClick();
}

//==============================================================================
Toast::Toast()
{
    button.onClick = [this] { setVisible (false); if (action) action(); };
    addAndMakeVisible (button);
    setAlwaysOnTop (true);
}

int Toast::buttonWidth() const
{
    return ! button.isVisible() ? 0
         : juce::jmax (84, juce::roundToInt (juce::GlyphArrangement::getStringWidth (juce::Font (juce::FontOptions (15.0f)), button.getButtonText())) + 26);
}

void Toast::show (const juce::String& t, const juce::String& buttonText, std::function<void()> a, bool stay)
{
    text = t;
    action = std::move (a);
    button.setButtonText (buttonText);
    button.setVisible (buttonText.isNotEmpty());
    resized();
    setVisible (true);
    toFront (false);
    repaint();
    if (stay) stopTimer();
    else      startTimer (9000);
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
    const bool bar = progress >= 0.0;
    g.drawFittedText (text, 32, 4, getWidth() - 46 - buttonWidth(), getHeight() - (bar ? 20 : 8), juce::Justification::centredLeft, juce::jmax (2, getHeight() / 19));
    if (bar)
    {
        const juce::Rectangle<float> track (32.0f, (float) getHeight() - 16.0f, (float) (getWidth() - 46 - buttonWidth()), 6.0f);
        g.setColour (juce::Colours::white.withAlpha (0.22f));
        g.fillRoundedRectangle (track, 3.0f);
        g.setColour (juce::Colour (0xff2fb34a));
        g.fillRoundedRectangle (track.withWidth (juce::jmax (6.0f, track.getWidth() * (float) juce::jlimit (0.0, 1.0, progress))), 3.0f);
    }
}

void Toast::resized()
{
    const int w = juce::jmax (84, buttonWidth());
    button.setBounds (getWidth() - w - 12, (getHeight() - 28) / 2, w, 28);
}

void Toast::mouseUp (const juce::MouseEvent&) { setVisible (false); }
} // namespace ss
