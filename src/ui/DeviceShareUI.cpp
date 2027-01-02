// DeviceShareUI.cpp
// Lo de la ventana principal para compartir el trabajo y las copias entre tus equipos (ver DeviceShare.h)
#include "MainComponent.h"
#include "ThemeEditor.h"
#include "../model/SongIO.h"
#include "../util/AppLog.h"

namespace ss
{
void MainComponent::createDeviceShare (std::function<void (library::Client&)> configure)
{
    DeviceShare::Host h;
    h.props = settings.getUserSettings();
    h.stateDir = stateFile ("tema.json").getParentDirectory();
    h.deviceName = SettingsSync::deviceName();
    h.token = [this] { return settings.getUserSettings()->getValue ("bibliotecaToken"); };
    h.configure = std::move (configure);
    h.ready = [this]
    {
        // Nada a medias: ni suena, ni se graba, ni hay una ventana preguntando, ni se está arrastrando o escribiendo
        return ! recoveryPending && ! ephemeralSession && ! engine.isPlaying() && ! recording && ! guestPlaying && ! engine.isRenderingOffline()
               && themeEditor == nullptr && trackWindow == nullptr && reviewWindow == nullptr && juce::Component::getCurrentlyModalComponent() == nullptr
               && ! juce::Desktop::getInstance().getMainMouseSource().isDragging()
               && juce::Time::getMillisecondCounter() - lastChangeTime > 1500;
    };
    h.settled = [this]
    {
        // (sonando no se pregunta nada a los plugins: si se ha abierto alguno, al parar)
        return ! recoveryPending && (openedPlugins.empty() || ! engine.isPlaying()) && ! recording && ! juce::Desktop::getInstance().getMainMouseSource().isDragging()
               && juce::Time::getMillisecondCounter() - lastChangeTime > 2000;
    };
    h.revision = [this]
    {
        // Mover algo en la ventana de un plugin no avisa: con alguna abierta se mira cada 10 segundos, y al cerrarla
        const auto windows = (juce::uint32) (editorWindows.size() + insertWindows.size());
        const auto look = windows > 0 && ! openedPlugins.empty() ? juce::Time::getMillisecondCounter() / 10000u * 64u + windows : windows;
        return (int) ((juce::uint32) changeCount * 31u + (juce::uint32) themeSignature().hashCode() + look * 1000003u);
    };
    h.modified = [this] { return project.dirty; };
    h.file = [this] { return project.file.getFullPathName(); };
    h.print = [this]() -> juce::String
    {
        // De cero y sin tocar (ni una nota, ni un símbolo, ni un archivo, ni un cambio): nada que compartir
        if (workUntouched() || ephemeralSession) return {};
        Song copy = project.song;
        songForAutosave (copy, false);
        copy.themeJson = themeSignature();
        copy.layoutJson.clear();
        // De los plugins, cuáles hay: lo que guardan por dentro puede salir distinto cada vez sin que nadie lo toque,
        // y en un equipo donde faltan (la web) no hay nada que leer
        const auto pluginList = pluginsPrint (copy);
        for (auto& t : copy.tracks)
        {
            if (t.pluginXml.isNotEmpty()) t.synthPatch.clear(); // (el que suena mientras tanto, o en su lugar)
            t.pluginXml.clear();
            t.pluginState.reset();
            t.inserts.clear();
            t.midiIds.clear(); // (cuál es cada aparato en este equipo: no es un cambio de la obra)
        }
        copy.masterInserts.clear();
        juce::String error;
        const auto f = stateFile ("trabajo-huella.tmp");
        if (! io::saveProject (copy, f, error)) return {};
        juce::MemoryBlock data;
        f.loadFileAsData (data);
        f.deleteFile();
        data.append (pluginList.toRawUTF8(), pluginList.getNumBytesAsUTF8());
        return juce::SHA256 (data).toHexString();
    };
    h.capture = [this] (DeviceShare::Work& w)
    {
        Song copy = project.song;
        songForAutosave (copy, ! engine.isPlaying());
        pinConfiguredSoundFont (copy);
        keepSoundForBackups (true);
        copy.themeJson = juce::JSON::toString (theme.toVar (true, themeImagesFolder()), true);
        copy.layoutJson.clear(); // (el tamaño de los paneles es de cada pantalla)
        juce::String error;
        const auto f = stateFile ("trabajo-mandar.tmp");
        const bool ok = io::saveProject (copy, f, error);
        if (ok) f.loadFileAsData (w.song);
        else    applog::write ("Entre equipos: no se pudo preparar la obra: " + error);
        f.deleteFile();
        w.name = backupName();
        w.soundRef = copy.soundRef;
        return ok;
    };
    h.apply = [this] (const DeviceShare::Work& w, bool same) { return applySharedWork (w, same); };
    h.keepOpen = [this] { backupNow (true); }; // (también si está guardada: la de aquí, tal como estaba)
    h.changed = [this] { refreshShareBadge(); };
    h.step = [this] (DeviceShare::Step s, const DeviceShare::Work* w) { showShareNotice (s, w); };
    h.sounds = [this] { return sharedSounds(); };
    h.keepSound = [] (const DeviceShare::Sound& s, const juce::String& key, juce::MemoryBlock& data)
    {
        // keys: la del entero y, si la obra traía un recorte, la suya
        std::vector<CarriedSoundFont> one (1);
        one[0].id = s.keys[0];
        one[0].name = s.name;
        if (key != s.keys[0]) one[0].part = key;
        one[0].data = std::move (data);
        soundfonts::keepFrom (one);
        if (soundfonts::fileOf ({ one[0].id, one[0].name, one[0].part }) == juce::File()) return false;
        if (gmmap::onSoundFontChanged()) gmmap::onSoundFontChanged()(); // (las pistas que lo esperaban lo abren)
        return true;
    };
    h.soundStep = [this] (DeviceShare::SoundStep s, const DeviceShare::Sound& f, double part) { showSoundStep (s, f, part); };
    deviceShare = std::make_unique<DeviceShare> (std::move (h), backupStore());
    shareBadge.onClick = [this] { toggleWorkSharing(); };
    addAndMakeVisible (shareBadge);
    refreshShareBadge();
}

juce::String MainComponent::pluginStatePrint (uint32_t trackId, int slot)
{
    auto* p = slot < 0 ? engine.getProcessor (trackId) : engine.getInsert (trackId, slot);
    if (p == nullptr) return {};
    juce::MemoryBlock state;
    p->getStateInformation (state);
    return juce::SHA256 (state).toHexString();
}

void MainComponent::notePluginOpened (uint32_t trackId, int slot)
{
    if (deviceShare != nullptr && deviceShare->sharing() && openedPlugins.count ({ trackId, slot }) == 0)
        openedPlugins[{ trackId, slot }] = pluginStatePrint (trackId, slot);
}

/** Qué plugins lleva la obra y, de los que se han abierto aquí, si se les ha cambiado algo. */
juce::String MainComponent::pluginsPrint (const Song& song)
{
    Song now = song;
    engine.storeInstrumentIdentities (now);
    keepSkippedPlugins (now);
    juce::StringArray out;
    auto add = [&] (uint32_t id, int slot, const juce::String& xml, bool bypass)
    {
        juce::PluginDescription d;
        if (auto x = juce::parseXML (xml); x == nullptr || ! d.loadFromXml (*x)) return;
        juce::String line;
        line << (int) id << " " << slot << " " << d.name << " " << d.uniqueId << (bypass ? " anulado" : "");
        if (auto it = openedPlugins.find ({ id, slot }); it != openedPlugins.end())
            if (const auto state = pluginStatePrint (id, slot); state != it->second)
                line << " " << state;
        out.add (line);
    };
    for (auto& t : now.tracks)
    {
        add (t.id, -1, t.pluginXml, false);
        auto fx = t.inserts;
        std::sort (fx.begin(), fx.end(), [] (const auto& a, const auto& b) { return a.slot < b.slot; });
        for (auto& f : fx) add (t.id, f.slot, f.pluginXml, f.bypass);
    }
    // Los del master: los que hay puestos, y los que faltan o se están cargando
    now.masterInserts.clear();
    keepSkippedPlugins (now);
    for (int slot = 0; slot < Track::numInserts; ++slot)
    {
        juce::String line;
        if (engine.getInsert (AudioEngine::masterId, slot) != nullptr)
        {
            line = engine.insertName (AudioEngine::masterId, slot) + (engine.insertBypassed (AudioEngine::masterId, slot) ? " anulado" : "");
            if (auto it = openedPlugins.find ({ AudioEngine::masterId, slot }); it != openedPlugins.end())
                if (const auto state = pluginStatePrint (AudioEngine::masterId, slot); state != it->second)
                    line << " " << state;
        }
        else
            for (auto& f : now.masterInserts)
            {
                juce::PluginDescription d;
                if (auto x = juce::parseXML (f.pluginXml); f.slot == slot && x != nullptr && d.loadFromXml (*x))
                    line = d.name + (f.bypass ? " anulado" : "");
            }
        if (line.isNotEmpty()) out.add ("master " + juce::String (slot) + " " + line);
    }
    return out.joinIntoString ("\n");
}

void MainComponent::refreshShareBadge()
{
    if (deviceShare == nullptr) return;
    const bool on = deviceShare->sharing(), other = on && deviceShare->offering();
    shareBadge.setState (! on ? ShareBadge::State::Off : deviceShare->failing() ? ShareBadge::State::Trouble : ShareBadge::State::On);
    shareBadge.setMark (other);
    shareBadge.setTooltip (other ? offeredWorkText() + txt ("\n(Clic: abrirlo aquí, o dejar de sincronizar)")
                           : on  ? (deviceShare->status().isNotEmpty() ? deviceShare->status() : txt ("Sincronizando este trabajo entre tus equipos")) + txt ("\n(Clic: dejar de sincronizar)")
                                 : txt ("Sincronizar este trabajo entre mis equipos (con su tema)"));
}

bool MainComponent::applySharedWork (const DeviceShare::Work& w, bool sameWork)
{
    const auto file = stateFile ("trabajo-compartido.session");
    {
        Song test;
        juce::String error;
        if (! file.replaceWithData (w.song.getData(), w.song.getSize()) || ! io::loadProject (file, test, error))
        {
            applog::write ("Entre equipos: la obra que llega no se puede abrir: " + error);
            file.deleteFile();
            return false;
        }
    }
    // La misma obra: se sigue mirando el mismo sitio, y Guardar sigue siendo en el mismo archivo
    const auto scroll = canvas.scrollTick;
    const int cursor = project.cursorTick, track = project.currentTrack;
    const auto own = project.file;
    const auto cloud = cloudWork;
    const bool wasListening = listeningMode, hadSound = project.song.rendered != nullptr;
    const auto folder = settings.getUserSettings()->getValue ("lastFolder");
    if (! sameWork)
        sharedOverBlank = workUntouched();
    if (themeFromShared.isEmpty() || themeSignature() != themeFromShared) themeBeforeShared = theme;
    applyingShared = true;
    openFile (file);
    applyingShared = false;
    themeFromShared = themeSignature();
    settings.getUserSettings()->setValue ("lastFolder", folder);
    file.deleteFile();
    project.file = sameWork ? own : juce::File();
    workName = w.name;
    if (sameWork)
    {
        cloudWork = cloud;
        project.setCurrentTrack (juce::jlimit (0, juce::jmax (0, (int) project.song.tracks.size() - 1), track));
        project.setCursor (juce::jlimit (0, juce::jmax (0, project.song.endTick()), cursor));
        canvas.scrollTick = scroll;
        if (hadSound && ! wasListening) setListeningMode (false);
    }
    project.dirty = true; // (en este equipo no está en ningún archivo tuyo)
    workSince = w.edited;
    project.notifyChanged (false);
    updateTitle();
    writeSessionMarker();
    statusNotice = w.deviceName.isNotEmpty() ? txt ("Puesta la versión de ") + w.deviceName + ": " + w.name : txt ("Sigues con ") + w.name;
    statusNoticeUntil = juce::Time::getMillisecondCounter() + 8000;
    updateStatus();
    return true;
}

/** De qué obra y de qué equipo se habla: «Sonata», de Sobremesa. */
static juce::String sharedWorkName (const DeviceShare::Work& w)
{
    return txt ("«") + (w.name.isNotEmpty() ? w.name : txt ("Sin título")) + txt ("»") + (w.deviceName.isNotEmpty() ? txt (", de ") + w.deviceName : juce::String());
}

/** El otro proyecto que hay en tus equipos, para el aviso y para el botón: «En Sobremesa está «Sonata» (1/1 19:20).» */
juce::String MainComponent::offeredWorkText() const
{
    if (deviceShare == nullptr || ! deviceShare->offering()) return {};
    const auto& w = deviceShare->offeredWork();
    const auto name = txt ("«") + (w.name.isNotEmpty() ? w.name : txt ("Sin título")) + txt ("»");
    const auto when = " (" + juce::Time (w.edited).formatted ("%d/%m %H:%M") + ").";
    return deviceShare->offeredFromHere() ? txt ("Lo último que se compartió desde este equipo: ") + name + when
                                          : txt ("En ") + (w.deviceName.isNotEmpty() ? w.deviceName : txt ("otro equipo")) + txt (" está ") + name + when;
}

/** Abre aquí el otro proyecto que hay en tus equipos: lo ha pedido quien usa el programa. */
void MainComponent::openOfferedWork()
{
    if (deviceShare == nullptr || ! deviceShare->offering()) return;
    applog::doing (txt ("Entre equipos: abrir aquí ") + sharedWorkName (deviceShare->offeredWork()));
    stopPlayback(); // (como al abrir cualquier otra obra)
    deviceShare->openOffered();
}

/** Los avisos del trabajo compartido. En otro equipo hay otro proyecto: se ofrece (no se pone solo), con el botón para
    abrirlo; si se pasa, queda en el botón de la barra de estado. Se está trayendo lo que se ha pedido abrir. Y ya está
    puesto, con el botón para dejar de sincronizar (sigue ahí hasta que se cierra, se cambia algo o se toca). */
void MainComponent::showShareNotice (DeviceShare::Step step, const DeviceShare::Work* w)
{
    using Step = DeviceShare::Step;
    refreshShareBadge();
    if (step == Step::Nothing || w == nullptr) { shareNotice.hide(); return; }
    shareNoticeIsPut = step == Step::Put;
    if (step == Step::Offer)
    {
        shareNotice.show (offeredWorkText() + txt (" Aquí no se ha cambiado nada."), txt ("Abrir"), [this] { openOfferedWork(); }, false);
        return;
    }
    const auto what = sharedWorkName (*w);
    if (step == Step::Bring)
        shareNotice.show (txt ("Un momento: trayendo ") + what + ".", {}, {}, true);
    else
        shareNotice.show (txt ("Puesto ") + what + txt (", con su tema. Desde ahora es el mismo proyecto en los dos, y se va actualizando."),
                          txt ("Dejar de sincronizar"), [this] { leaveSharedWork(); }, true);
}

void MainComponent::restoreOwnTheme()
{
    if (themeFromShared.isEmpty() || themeSignature() != themeFromShared) return;
    themeFromShared.clear();
    theme = themeBeforeShared;
    applyTheme();
    if (! ephemeralSession) theme.saveTo (stateFile ("tema.json"), false, themeImagesFolder());
    if (themeEditor != nullptr) themeEditor->repaint();
}

void MainComponent::leaveSharedWork()
{
    if (deviceShare == nullptr || ! deviceShare->sharing()) return;
    // Si lo que ha llegado se puso donde no había nada, y no se ha tocado: se vuelve a empezar de cero. Si no, se queda
    const bool blankAgain = shareNoticeIsPut && sharedOverBlank && deviceShare->untouched();
    deviceShare->stopSharing();
    if (blankAgain)
    {
        project.dirty = false; // (está, tal cual, en el otro equipo)
        newProject();
    }
    toast.show (txt ("Este equipo ha dejado de sincronizar el trabajo con tus otros equipos."), txt ("Volver a sincronizar"), [this] { toggleWorkSharing(); });
}

void MainComponent::accountConnected()
{
    // La cuenta, recién conectada en este equipo: los ajustes que en los demás están puestos, aquí también, sin esperar.
    // El trabajo no: si en los demás se comparte, se dice, y se abre aquí si se pide
    if (settingsSync != nullptr) settingsSync->accountConnected();
    if (deviceShare == nullptr || deviceShare->sharing() || ephemeralSession
        || settings.getUserSettings()->containsKey ("compartirTrabajo")) // (aquí ya se dijo que no)
        return;
    offerSharedWork (true);
}

void MainComponent::toggleWorkSharing()
{
    if (deviceShare == nullptr) return;
    if (deviceShare->sharing())
    {
        if (! deviceShare->offering()) { deviceShare->stopSharing(); return; }
        // En otro equipo hay otro proyecto esperando: se elige
        juce::PopupMenu m;
        m.addItem (1, txt ("Abrir ") + sharedWorkName (deviceShare->offeredWork())
                          + " (" + juce::Time (deviceShare->offeredWork().edited).formatted ("%d/%m %H:%M") + ")");
        m.addSeparator();
        m.addItem (2, txt ("Dejar de sincronizar"));
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&shareBadge),
                         [safe = juce::Component::SafePointer<MainComponent> (this)] (int r)
        {
            if (safe == nullptr || safe->deviceShare == nullptr) return;
            if (r == 1) safe->openOfferedWork();
            if (r == 2) safe->deviceShare->stopSharing();
        });
        return;
    }
    auto inform = [this] (const juce::String& text)
    {
        juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::InfoIcon, txt ("Sincronizar entre mis equipos"), text, {}, this);
    };
    if (ephemeralSession) { inform (txt ("Esta ventana es la de un enlace. Compártelo desde el programa abierto como siempre.")); return; }
    if (! deviceShare->connected())
    {
        offerPlace (txt ("Sincronizar entre mis equipos"),
                    txt ("Hace falta tu cuenta, en cada equipo. Al segundo y los demás, pásala con el QR: así tienen todos la misma clave, "
                         "que es la que descifra el trabajo."),
                    txt ("Mi cuenta..."), [safe = juce::Component::SafePointer<MainComponent> (this)] { if (safe != nullptr) safe->invoke (cmdCloudAccount); });
        return;
    }
    offerSharedWork (false);
}

/** Al activar (o al conectar la cuenta): se mira qué hay compartido en los demás. Nada se pone solo. Si no hay nada, o es
    el mismo proyecto que hay abierto, se activa sin más. Si hay otro, un menú pequeño en el botón deja elegir: abrirlo
    aquí, o sincronizar lo que hay aquí (que lo sustituye allí en cuanto tenga algo; el otro queda en las copias). */
void MainComponent::offerSharedWork (bool justConnected)
{
    auto inform = [this] (const juce::String& text)
    {
        juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::InfoIcon, txt ("Sincronizar entre mis equipos"), text, {}, this);
    };
    deviceShare->look ([safe = juce::Component::SafePointer<MainComponent> (this), inform, justConnected] (DeviceShare::Found f)
    {
        if (safe == nullptr) return;
        auto& me = *safe;
        if (justConnected && (f.error.isNotEmpty() || ! f.any || me.deviceShare->sharing())) return; // (nadie comparte nada: no se dice nada)
        if (f.error.isNotEmpty()) { inform (txt ("No se ha podido activar: ") + f.error); return; }
        DeviceShare::Work there;
        there.name = f.name;
        there.deviceName = f.deviceName;
        const auto what = sharedWorkName (there) + " (" + juce::Time (f.edited).formatted ("%d/%m %H:%M") + ")";
        if (f.unreadable)
        {
            // Lo de allí no se puede leer (otra clave): se dice, y solo cabe compartir lo de aquí
            const auto text = justConnected
                ? txt ("Otro de tus equipos comparte su trabajo, pero está cifrado con otra clave: la clave sale del token, y aquí has puesto uno "
                       "distinto. Para verlo, conecta este con el QR del otro (Mi cuenta).\n\nSi compartes el de aquí, ocupa su sitio.")
                : txt ("Ya hay un trabajo compartido, pero cifrado con otra clave: este equipo no lo puede abrir. Para verlo, conéctalo con el QR del otro "
                       "(Social › Cuenta...).\n\nSi compartes el de aquí, ocupa su sitio.");
            auto* box = new juce::AlertWindow (txt ("Sincronizar entre mis equipos"), text, juce::MessageBoxIconType::QuestionIcon, safe);
            box->addButton (txt ("Compartir el de aquí"), 2);
            box->addButton (txt ("Cancelar"), 0, juce::KeyPress (juce::KeyPress::escapeKey));
            box->enterModalState (true, juce::ModalCallbackFunction::create ([safe] (int r)
            {
                if (safe != nullptr && r != 0) safe->deviceShare->startSharing (true);
            }), true);
            return;
        }
        if (justConnected)
        {
            // No se ha pedido nada: solo se dice, con el botón para abrirlo (que activa la sincronización en este equipo)
            me.toast.show (txt ("Tus otros equipos sincronizan su trabajo: ") + what + txt (". Aquí no se ha cambiado nada."),
                           txt ("Abrir aquí"), [safe] { if (safe != nullptr && ! safe->deviceShare->sharing()) { safe->stopPlayback(); safe->deviceShare->startSharing (false); } });
            return;
        }
        if (! f.any) { me.deviceShare->startSharing (true); return; }
        if (f.workId == me.deviceShare->currentWork() && ! me.workUntouched())
        {
            // Es el proyecto que hay abierto (se dejó de sincronizar y se vuelve): sigue, con lo último que se cambió
            me.deviceShare->startSharing (me.workStamp() > f.edited);
            return;
        }
        // Hay otro proyecto: se elige. Sin elegir (Esc, o un clic fuera), no se activa
        juce::PopupMenu m;
        m.addItem (1, txt ("Abrir ") + what);
        m.addItem (2, txt ("Sincronizar lo que tengo aquí"));
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&me.shareBadge), [safe, sha = f.sha] (int r)
        {
            if (safe == nullptr || safe->deviceShare == nullptr || safe->deviceShare->sharing()) return;
            if (r == 1)
            {
                safe->stopPlayback(); // (como al abrir cualquier otra obra)
                safe->deviceShare->startSharing (false);
            }
            if (r == 2)
            {
                // Lo de aquí: lo otro no se pone (queda ofrecido en el botón, sin aviso: ya se ha visto)
                applog::write ("Entre equipos, al activar: se sincroniza lo de aqui");
                safe->deviceShare->startSharing (true, sha);
            }
        });
    });
}
} // namespace ss
