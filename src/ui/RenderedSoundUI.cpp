// RenderedSoundUI.cpp
// El sonido grabado de la obra: grabarlo al guardar (con los instrumentos de quien la hace), hacerlo
// sonar en otro equipo de la mano de la partitura, el candado del modo escucha y los avisos.
#include "MainComponent.h"
#include "../audio/RenderedPlayback.h"
#include "../util/AppLog.h"
#include "../audio/SoundFromRecording.h"
#include "../transcribe/TempoFit.h"
#include "PianoTranscriber.h"

namespace ss
{
namespace
{
/** Graba la obra fuera de tiempo real (con una barra de progreso) y la deja en MP3, con la posición
    de la partitura al principio de cada bloque. */
class RenderSoundJob : public juce::ThreadWithProgressWindow
{
public:
    RenderSoundJob (AudioEngine& e, double r, std::function<void (std::shared_ptr<RenderedSound>, bool cancelled, juce::String error)> d)
        : juce::ThreadWithProgressWindow (txt ("Grabando el sonido de la obra..."), true, true), engine (e), rate (r), done (std::move (d))
    {
        setStatusMessage (txt ("Con tus instrumentos y efectos, para que suene igual en cualquier equipo"));
    }

    void run() override
    {
        constexpr int block = 512;
        auto result = std::make_shared<RenderedSound>();
        result->sampleRate = rate;
        result->block = block;
        std::vector<float> left, right, l (block), r (block);
        float peak = 0.0f;
        for (;;)
        {
            if (threadShouldExit())
                return;
            const double tick = engine.perfPositionTicks();
            const int n = engine.renderOfflineBlock (l.data(), r.data());
            if (n <= 0)
                break;
            result->ticks.push_back (tick);
            left.insert (left.end(), l.begin(), l.begin() + n);
            right.insert (right.end(), r.begin(), r.begin() + n);
            for (int i = 0; i < n; ++i)
                peak = juce::jmax (peak, std::abs (l[(size_t) i]), std::abs (r[(size_t) i]));
            setProgress (engine.offlineProgress() * 0.85);
        }
        if (left.empty())
        {
            error = txt ("No sonó nada que grabar.");
            return;
        }
        // Sin recortar: -1,5 dB como mucho (al codificar en MP3 los picos suben un poco); al sonar se devuelve
        constexpr float ceiling = 0.84f;
        result->gain = peak > ceiling ? ceiling / peak : 1.0f;
        if (result->gain < 1.0f)
        {
            juce::FloatVectorOperations::multiply (left.data(), result->gain, (int) left.size());
            juce::FloatVectorOperations::multiply (right.data(), result->gain, (int) right.size());
        }
        setProgress (0.9);
        setStatusMessage (txt ("Comprimiendo (MP3)..."));
        if (! rendered::encode (left.data(), right.data(), (int64_t) left.size(), rate, result->mp3, error))
            return;
        result->delay = rendered::mp3Delay();
        sound = std::move (result);
    }

    void threadComplete (bool userPressedCancel) override
    {
        engine.endOfflineRender();
        auto d = std::move (done);
        d (sound, userPressedCancel && sound == nullptr, error);
        delete this;
    }

private:
    AudioEngine& engine;
    double rate;
    std::function<void (std::shared_ptr<RenderedSound>, bool, juce::String)> done;
    std::shared_ptr<RenderedSound> sound;
    juce::String error;
};
} // namespace

std::vector<uint32_t> MainComponent::recordableTracks() const
{
    std::vector<uint32_t> ids;
    for (auto& t : project.song.tracks)
        if (! t.usesMidiOutput()) // lo que sale por un puerto MIDI no se puede grabar
            ids.push_back (t.id);
    return ids;
}

juce::String MainComponent::currentSoundSignature (const std::vector<uint32_t>& tracks, bool external)
{
    if (external)
        return soundSignature (project.song, tracks, true); // ni instrumentos ni mezcla: no hace falta mirarlos
    Song copy = project.song;
    engine.storeInstrumentIdentities (copy);
    keepSkippedPlugins (copy);
    return soundSignature (copy, tracks);
}

bool MainComponent::renderCovers (uint32_t trackId) const
{
    const auto& r = project.song.rendered;
    return r != nullptr && std::find (r->tracks.begin(), r->tracks.end(), trackId) != r->tracks.end();
}

bool MainComponent::renderUpToDate()
{
    const auto& r = project.song.rendered;
    return r != nullptr && ! renderInstrumentTouched && r->tracks == recordableTracks()
        && currentSoundSignature (r->tracks, r->external) == r->signature;
}

bool MainComponent::renderWanted (const RenderedSound& r) const
{
   #if JUCE_WASM
    juce::ignoreUnused (r);
    return true; // en la web no están los instrumentos de quien la grabó
   #else
    if (listeningMode || renderFromOthers || r.external) // una grabación de fuera: es su sonido, siempre
        return true;
    // Aquí falta alguno de sus instrumentos o efectos: mejor lo grabado
    for (auto id : r.tracks)
        if (skippedInstruments.count (id) > 0 || skippedInserts.count (id) > 0)
            return true;
    return skippedInserts.count (AudioEngine::masterId) > 0;
   #endif
}

void MainComponent::resetRenderedSoundState()
{
    if (renderDecodeCancel != nullptr) renderDecodeCancel->store (true);
    renderDecodeCancel.reset();
    renderDecodingFor = nullptr;
    renderDecoded.reset();
    engine.setRenderPlayback (nullptr);
    renderInEngine.reset();
    renderFromOthers = false;
    renderInstrumentTouched = false;
    renderWasUsed = false;
    renderBroken = false;
    renderValidNow = false;
    playWhenRenderReady = false;
    renderCheckedChange = -1;
    skippedInstruments.clear(); // eran de la obra anterior
    skippedInserts.clear();
    setListeningMode (false);
}

void MainComponent::refreshRenderedSound()
{
    if (engine.isRenderingOffline())
        return;
    if (guestPlaying)
        return; // suena otra obra (la que se escucha sin abrir, o la de quien miro): al parar, se mira
    renderCheckedChange = changeCount;
    const auto r = project.song.rendered;
    const bool valid = r != nullptr && (r->external || ! renderInstrumentTouched) && currentSoundSignature (r->tracks, r->external) == r->signature;
    // Lo grabado suena solo con el candado cerrado (modo escucha); abierto, cada pista con su instrumento
    const bool use = valid && listeningMode;
    const juce::ScopedValueSetter<bool> inside (insideRenderRefresh, true);
    const double rate = engine.currentSampleRate();

    std::shared_ptr<const AudioEngine::RenderPlayback> want;
    if (use)
    {
        if (renderDecoded != nullptr && renderDecoded->source == r && std::abs (renderDecoded->rate - rate) < 1.0)
            want = renderDecoded;
        else if (renderDecodingFor != r.get() || std::abs (renderDecodingRate - rate) >= 1.0)
        {
            // Prepararlo (leer el MP3 y pasarlo a la frecuencia de la tarjeta) en otro hilo
            if (renderDecodeCancel != nullptr) renderDecodeCancel->store (true);
            auto cancel = std::make_shared<std::atomic<bool>> (false);
            renderDecodeCancel = cancel;
            renderDecodingFor = r.get();
            renderDecodingRate = rate;
            applog::write ("Sonido grabado: preparando (" + juce::String (r->seconds(), 1) + " s)");
            juce::Component::SafePointer<MainComponent> safe (this);
            juce::Thread::launch ([safe, r, rate, cancel]
            {
                auto pb = rendered::decode (r, rate, cancel.get());
                juce::MessageManager::callAsync ([safe, pb, cancel]
                {
                    if (safe == nullptr || cancel->load())
                        return;
                    safe->renderDecodingFor = nullptr;
                    if (pb == nullptr)
                    {
                        applog::write ("Sonido grabado: no se pudo leer");
                        safe->statusNotice = txt ("No se pudo leer el sonido grabado de la obra: suena con tus sonidos");
                        safe->statusNoticeUntil = juce::Time::getMillisecondCounter() + 8000;
                        safe->updateStatus();
                        safe->playWhenRenderReady = false;
                        return;
                    }
                    safe->renderDecoded = pb;
                    safe->refreshRenderedSound();
                    if (safe->playWhenRenderReady)
                    {
                        safe->playWhenRenderReady = false;
                        safe->startPlayback();
                    }
                });
            });
        }
    }
    if (want != renderInEngine)
    {
        engine.setRenderPlayback (want);
        renderInEngine = want;
        applog::write (want != nullptr ? "Sonido grabado: suena lo grabado" : "Sonido grabado: suenan los instrumentos");
    }

    // Se ha cambiado algo de lo grabado: el audio ya no corresponde. Se abre el candado y se avisa (con la
    // opción de deshacerlo). La obra de justo antes del cambio se guarda: a ella vuelve «Deshacer» y, al
    // cerrar el candado, «descartar los cambios»
    if (renderValidNow && r != nullptr && ! valid)
    {
        soundValidState.reset();
        if (const auto* before = project.lastUndoState())
        {
            Song copy = *before;
            if (! r->external) { engine.storeInstrumentIdentities (copy); keepSkippedPlugins (copy); }
            if (! renderInstrumentTouched && soundSignature (copy, r->tracks, r->external) == r->signature)
                soundValidState = std::make_unique<Song> (*before);
        }
        soundBrokeLocked = listeningMode;
        if (listeningMode)
            setListeningMode (false);
        renderBroken = true;
        if (! soundBrokenAsked)
        {
            soundBrokenAsked = true;
            juce::Component::SafePointer<MainComponent> safe (this);
            juce::MessageManager::callAsync ([safe] { if (safe != nullptr) safe->askSoundBroken(); });
        }
    }
    else if (renderBroken && use)
    {
        renderBroken = false;
        statusNotice = txt ("Vuelve a sonar lo grabado");
        statusNoticeUntil = juce::Time::getMillisecondCounter() + 5000;
        updateStatus();
    }
    renderWasUsed = use;
    renderValidNow = valid;

    // El candado
    const bool show = r != nullptr;
    if (lockBadge.isVisible() != show)
    {
        lockBadge.setVisible (show);
        resized();
    }
    lockBadge.setState (listeningMode ? LockBadge::State::Locked : valid ? LockBadge::State::Open : LockBadge::State::OpenLocalSound);
    lockBadge.setTooltip (listeningMode
        ? txt ("Candado cerrado: el audio que llegó está intacto y suena él (como en el equipo de quien lo grabó). "
               "Lo que brilla es lo que cubre. Puedes añadir pistas (suenan aparte, con tus sonidos); si cambias algo "
               "de lo grabado, se abre. Pulsa para abrirlo y oír cada pista con su instrumento de este equipo.")
        : valid ? txt ("Candado abierto: cada pista suena con su instrumento de este equipo; al publicar, el sonido se graba "
                       "de nuevo aquí. Pulsa para cerrarlo (vuelve a sonar lo grabado).")
                : txt ("Candado abierto: cambiaste algo de lo grabado y ese audio ya no corresponde. Pulsa para cerrarlo "
                       "(se ofrece descartar los cambios)."));
}

void MainComponent::setListeningMode (bool on)
{
    // El candado dice si está intacto el audio que llegó (y entonces suena él): no bloquea nada. Se puede
    // añadir (pistas nuevas, que suenan aparte con los sonidos de aquí); si se cambia algo de lo grabado,
    // se avisa y se abre (askSoundBroken)
    listeningMode = on;
    if (on)
        soundBrokenAsked = false;
    lockBadge.setState (on ? LockBadge::State::Locked : renderValidNow ? LockBadge::State::Open : LockBadge::State::OpenLocalSound);
    updateFloatingWindows();
    menuItemsChanged();
    // Abierto, cada pista con su instrumento; cerrado, lo grabado: al momento (también si está sonando)
    if (! insideRenderRefresh)
        refreshRenderedSound();
}

bool MainComponent::renderMatchesNow()
{
    const auto& r = project.song.rendered;
    return r != nullptr && (r->external || ! renderInstrumentTouched) && currentSoundSignature (r->tracks, r->external) == r->signature;
}

void MainComponent::askSoundBroken()
{
    if (project.song.rendered == nullptr || renderMatchesNow())
        return; // (ya se deshizo por otro camino)
    const bool canUndo = soundValidState != nullptr;
    auto options = juce::MessageBoxOptions()
        .withIconType (juce::MessageBoxIconType::WarningIcon)
        .withTitle (txt ("Has cambiado algo de lo grabado"))
        .withMessage (txt ("El audio grabado que llegó con la obra ya no corresponde a lo que has cambiado, y no se podrá conservar: "
                           "desde ahora cada pista suena con su instrumento de este equipo y, al publicarla con su sonido, se grabará "
                           "de nuevo aquí.") + (soundBrokeLocked ? txt (" Se ha abierto el candado.") : juce::String())
                      + (canUndo ? juce::String() : txt ("\n\n(Es un cambio de instrumento o de efecto: no se puede deshacer desde aquí.)"))
                      + txt ("\n\n¿Quieres seguir?"))
        .withAssociatedComponent (this);
    if (canUndo)
        options = options.withButton (txt ("Deshacer el cambio"));
    options = options.withButton (txt ("Seguir")); // (el último: el de Esc, que no toca nada)
    juce::Component::SafePointer<MainComponent> safe (this);
    juce::AlertWindow::showAsync (options, [safe, canUndo] (int answer)
    {
        if (safe == nullptr || ! canUndo || answer != 1 || safe->soundValidState == nullptr)
            return;
        // Deshacer: la obra vuelve a como estaba cuando lo grabado correspondía, y el candado se cierra
        safe->project.restoreState (*safe->soundValidState);
        safe->refreshRenderedSound();
        if (safe->renderMatchesNow())
        {
            safe->setListeningMode (true);
            safe->soundValidState.reset();
        }
    });
}

void MainComponent::toggleListenLock()
{
    if (project.song.rendered == nullptr)
        return;
    if (listeningMode)
    {
        // Abrirlo: cada pista con su instrumento de este equipo (y al publicar, se graba aquí)
        setListeningMode (false);
        refreshRenderedSound();
        statusNotice = txt ("Candado abierto: cada pista suena con su instrumento de este equipo; al publicar con su sonido, se graba de nuevo aquí");
        statusNoticeUntil = juce::Time::getMillisecondCounter() + 8000;
        updateStatus();
        return;
    }
    if (renderMatchesNow())
    {
        setListeningMode (true);
        refreshRenderedSound();
        statusNotice = txt ("Candado cerrado: suena el audio que llegó con la obra");
        statusNoticeUntil = juce::Time::getMillisecondCounter() + 6000;
        updateStatus();
        return;
    }
    // Con cambios: cerrarlo es descartarlos (o, si no se puede, grabar el sonido de nuevo aquí)
    juce::Component::SafePointer<MainComponent> safe (this);
    if (soundValidState != nullptr)
    {
        auto options = juce::MessageBoxOptions()
            .withIconType (juce::MessageBoxIconType::QuestionIcon)
            .withTitle (txt ("Cerrar el candado"))
            .withMessage (txt ("Has cambiado cosas de lo grabado desde que se abrió. Cerrar el candado las descarta: la obra vuelve a "
                               "como estaba cuando el audio correspondía, y vuelve a sonar él (se puede deshacer).\n\n¿Descartar los cambios?"))
            .withButton (txt ("Descartar y cerrar"))
            .withButton (txt ("Cancelar"))
            .withAssociatedComponent (this);
        juce::AlertWindow::showAsync (options, [safe] (int answer)
        {
            if (safe == nullptr || answer != 1 || safe->soundValidState == nullptr) return;
            safe->project.restoreState (*safe->soundValidState);
            safe->refreshRenderedSound();
            if (safe->renderMatchesNow())
            {
                safe->setListeningMode (true);
                safe->soundValidState.reset();
            }
        });
        return;
    }
    auto options = juce::MessageBoxOptions()
        .withIconType (juce::MessageBoxIconType::QuestionIcon)
        .withTitle (txt ("Cerrar el candado"))
        .withMessage (txt ("Lo cambiado (un instrumento o un efecto) no se puede descartar desde aquí. Para cerrar el candado hay que "
                           "grabar el sonido de nuevo, con los instrumentos de este equipo.\n\n¿Grabarlo ahora?"))
        .withButton (txt ("Grabar ahora"))
        .withButton (txt ("Cancelar"))
        .withAssociatedComponent (this);
    juce::AlertWindow::showAsync (options, [safe] (int answer)
    {
        if (safe == nullptr || answer != 1) return;
        safe->recordSoundThen ([safe] (bool ok)
        {
            if (safe != nullptr && ok) { safe->setListeningMode (true); safe->refreshRenderedSound(); }
        });
    });
}

juce::StringArray MainComponent::missingForRecording()
{
    juce::StringArray out;
    for (auto& t : project.song.tracks)
        if (skippedInstruments.count (t.id) > 0 || skippedInserts.count (t.id) > 0)
            out.add (t.name.isNotEmpty() ? t.name : txt ("pista sin nombre"));
    if (skippedInserts.count (AudioEngine::masterId) > 0)
        out.add (txt ("efectos del master"));
    return out;
}

void MainComponent::offerUnlock (std::function<void()> then)
{
    // Con el candado cerrado se puede hacer todo: si lo hecho cambia algo de lo grabado, se avisa después
    // (askSoundBroken), con la opción de deshacerlo
    if (then) then();
}

void MainComponent::recordSoundThen (std::function<void (bool ok)> then)
{
    const auto ids = recordableTracks();
    if (ids.empty() || project.song.endTick() <= 0)
    {
        statusNotice = ids.empty() ? txt ("Sin sonido grabado: todas las pistas suenan por un puerto MIDI (eso no se puede grabar)")
                                   : txt ("Sin sonido grabado: la obra está vacía");
        statusNoticeUntil = juce::Time::getMillisecondCounter() + 8000;
        updateStatus();
        if (then) then (false);
        return;
    }
    stopPlayback();
    // Lo que va a sonar en la grabación: su huella, antes de empezar
    const auto signature = currentSoundSignature (ids);
    const double device = engine.currentSampleRate();
    const double rate = std::abs (device - 44100.0) < 1.0 || std::abs (device - 48000.0) < 1.0 ? device : 48000.0;
    applog::write ("Sonido grabado: grabando a " + juce::String ((int) rate) + " Hz");
    engine.updateSequence (project.song);
    engine.beginOfflineRender (rate);
    juce::Component::SafePointer<MainComponent> safe (this);
    auto* job = new RenderSoundJob (engine, rate, [safe, ids, signature, then] (std::shared_ptr<RenderedSound> sound, bool cancelled, juce::String error)
    {
        if (safe == nullptr) return;
        if (sound == nullptr)
        {
            applog::write ("Sonido grabado: " + (cancelled ? juce::String ("cancelado") : error));
            if (! cancelled)
                safe->showError ("No se pudo grabar el sonido de la obra", error);
            safe->refreshRenderedSound();
            if (then) then (false);
            return;
        }
        sound->tracks = ids;
        sound->signature = signature;
        applog::write ("Sonido grabado: " + juce::String (sound->seconds(), 1) + " s, " + juce::File::descriptionOfSizeInBytes ((juce::int64) sound->mp3.getSize()));
        safe->project.song.rendered = std::move (sound);
        safe->renderInstrumentTouched = false;
        safe->refreshRenderedSound();
        if (then) then (true);
    });
    job->launchThread();
}

bool MainComponent::shouldRecordSound()
{
    // Una grabación de fuera (MuseScore, un intérprete) es el sonido de la obra: nunca se vuelve a grabar
    // con los instrumentos de aquí (ni al publicar ni al guardar)
    if (project.song.rendered != nullptr && project.song.rendered->external)
        return false;
    if (! project.song.keepRendered || renderUpToDate())
        return false;
    // Lo grabado de otro que aquí suena porque faltan sus instrumentos, y sigue valiendo (solo se han
    // añadido pistas): se queda el suyo (grabarlo aquí lo empeoraría); lo añadido suena aparte
    const auto& r = project.song.rendered;
    if (r != nullptr && renderWanted (*r) && ! renderInstrumentTouched && currentSoundSignature (r->tracks, r->external) == r->signature)
        return false;
    return true;
}

void MainComponent::exportRenderedMp3()
{
    const auto r = project.song.rendered;
    if (r == nullptr || ! renderValidNow)
        return;
    auto start = juce::File (settings.getUserSettings()->getValue ("lastFolder"))
                     .getChildFile ((project.file.existsAsFile() ? project.file.getFileNameWithoutExtension() : juce::String ("obra")) + ".mp3");
    chooser = std::make_unique<juce::FileChooser> (txt ("Su sonido grabado (MP3)"), start, "*.mp3");
    chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::warnAboutOverwriting,
                          [this, r] (const juce::FileChooser& fc)
                          {
                              auto file = fc.getResult();
                              if (file == juce::File()) return;
                              file = file.withFileExtension (".mp3");
                              if (! file.replaceWithData (r->mp3.getData(), r->mp3.getSize()))
                                  showError ("No se pudo guardar", file.getFullPathName());
                          });
}
namespace
{
/** Cómo va la grabación sobre la partitura (en otro hilo, con su barra): por partes (armonía, DTW) y,
    si va a la par todo el rato, su comienzo exacto (por los ataques, al centésimo). */
struct Placement
{
    bool ok = false, constant = true;
    double offset = 0, quality = 0, seconds = 0, spread = 0;
    std::vector<std::pair<double, double>> map;
    juce::String error;
};

class FindOffsetJob : public juce::ThreadWithProgressWindow
{
public:
    FindOffsetJob (Song s, juce::File a, std::function<void (const Placement&)> d)
        : juce::ThreadWithProgressWindow (txt ("Colocando la grabación sobre la partitura..."), true, true),
          song (std::move (s)), audio (std::move (a)), done (std::move (d)) {}
    void run() override
    {
        setProgress (-1.0);
        auto& p = result;
        if (! soundrec::findWarp (song, audio, p.map, p.quality, p.seconds, p.error, &cancel))
            return;
        std::vector<double> lead;
        for (auto& [sSec, aSec] : p.map) lead.push_back (aSec - sSec);
        std::sort (lead.begin(), lead.end());
        const double median = lead[lead.size() / 2];
        p.spread = lead[lead.size() * 9 / 10] - lead[lead.size() / 10];
        double onset = median, conf = 0, secs = 0;
        juce::String e;
        const bool haveOnset = soundrec::findOffset (song, audio, onset, conf, secs, e, &cancel) && std::abs (onset - median) <= 0.25;
        p.constant = p.spread <= 0.25;
        if (p.constant)
            p.offset = haveOnset ? onset : median; // a la par: un comienzo, al centésimo
        else if (haveOnset)
            for (auto& m : p.map) m.second += onset - median; // por partes, afinado con los ataques
        p.ok = true;
    }
    void threadComplete (bool userPressedCancel) override
    {
        if (! userPressedCancel) done (result);
        delete this;
    }
private:
    Song song;
    juce::File audio;
    std::function<void (const Placement&)> done;
    std::atomic<bool> cancel { false };
    Placement result;
};
} // namespace

void MainComponent::soundFromRecording()
{
    auto* props = settings.getUserSettings();
    chooser = std::make_unique<juce::FileChooser> (txt ("Una grabación de esta obra (su sonido)"),
        juce::File (props->getValue ("transcribeFolder", props->getValue ("lastFolder"))), "*.mp3;*.wav;*.flac;*.ogg;*.oga;*.aif;*.aiff");
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
        [safe = juce::Component::SafePointer<MainComponent> (this)] (const juce::FileChooser& fc)
        {
            const auto audio = fc.getResult();
            if (safe == nullptr || ! audio.existsAsFile()) return;
            juce::MessageManager::callAsync ([safe, audio]
            {
                if (safe == nullptr) return;
                auto options = juce::MessageBoxOptions()
                    .withIconType (juce::MessageBoxIconType::QuestionIcon)
                    .withTitle (txt ("¿Cómo es la grabación?"))
                    .withMessage (txt ("«") + audio.getFileName() + txt ("»\n\n"
                                  "• Sigue la partitura al pie de la letra: la exportó un programa de partituras (MuseScore, "
                                  "Sibelius, Finale...) con el mismo tempo. Solo hay que ver dónde empieza. Cualquier instrumentación.\n\n"
                                  "• Es una interpretación (alguien tocando, con su rubato): primero se saca su tempo, nota a "
                                  "nota (solo piano). Tarda lo que una transcripción."))
                    .withButton (txt ("Sigue la partitura"))
                    .withButton (txt ("Es una interpretación"))
                    .withButton (txt ("Cancelar"))
                    .withAssociatedComponent (safe.getComponent());
                juce::AlertWindow::showAsync (options, [safe, audio] (int answer)
                {
                    if (safe == nullptr || answer == 0) return;
                    auto& self = *safe;
                    // Al 100 %: la grabación va a su tempo
                    self.project.song.playbackScale = 1.0;
                    self.engine.setTempoScale (1.0);
                    self.transport.setTempoScale (1.0);
                    if (answer == 1)
                    {
                        auto* job = new FindOffsetJob (self.project.song, audio, [safe, audio] (const Placement& p)
                        {
                            if (safe == nullptr) return;
                            if (! p.ok) { safe->showError ("No se pudo colocar la grabación", p.error); return; }
                            const double scoreSeconds = soundrec::perfSecondsAt (safe->project.song, safe->project.song.endTick());
                            juce::String how = p.constant ? txt ("va a la par de la partitura; empieza a los ") + juce::String (p.offset, 2) + " s"
                                                          : txt ("se separa de la partitura hasta ") + juce::String (p.spread, 1)
                                                                + txt (" s en algunos sitios: colocada por partes");
                            if (p.quality < 0.1)
                                how << txt (" (no se parecen mucho: ¿es la misma obra?)");
                            if (p.constant && std::abs (p.seconds - (p.offset + scoreSeconds)) > juce::jmax (8.0, 0.05 * scoreSeconds))
                                how << txt ("; dura ") << juce::String (juce::roundToInt (p.seconds)) << txt (" s y la partitura ")
                                    << juce::String (juce::roundToInt (scoreSeconds)) << " s";
                            safe->useRecordingAsSound (audio, p.constant ? p.offset : 0.0, how, p.constant ? nullptr : &p.map);
                        });
                        job->launchThread();
                    }
                    else
                    {
                        transcribe::startForTempo (safe.getComponent(), self.settings, self.stateFile ("x").getParentDirectory(),
                            [safe] (const std::vector<transkun::Note>& notes, const juce::File& file) -> juce::String
                            {
                                if (safe == nullptr) return {};
                                tempofit::Result r;
                                juce::String error;
                                if (! tempofit::fit (safe->project.song, notes, r, error))
                                    return txt ("No se pudo: ") + error;
                                safe->project.checkpoint();
                                tempofit::apply (safe->project.song, r);
                                safe->project.notifyChanged();
                                const double offset = r.firstSeconds - soundrec::perfSecondsAt (safe->project.song, r.firstTick);
                                safe->useRecordingAsSound (file, offset, txt ("con su tempo, nota a nota (") + juce::String (r.anchors)
                                                                            + txt (" de ") + juce::String (r.scoreEvents) + txt (" acordes emparejados)"));
                                return txt ("Su tempo: ") + juce::String ((int) r.changes.size()) + txt (" cambios. Y la grabación, ya es su sonido.");
                            });
                    }
                });
            });
        });
}

void MainComponent::useRecordingAsSound (const juce::File& audio, double offset, const juce::String& how,
                                         const std::vector<std::pair<double, double>>* map)
{
    juce::String error;
    auto sound = map != nullptr ? soundrec::build (project.song, audio, *map, error) : soundrec::build (project.song, audio, offset, error);
    if (sound == nullptr)
    {
        showError ("No se pudo usar la grabación", error);
        return;
    }
    sound->tracks = recordableTracks();
    sound->signature = currentSoundSignature (sound->tracks, sound->external);
    project.checkpoint();
    project.song.rendered = std::move (sound);
    project.song.keepRendered = false; // es una grabación: no se vuelve a grabar con los instrumentos de aquí
    renderInstrumentTouched = false;
    project.dirty = true;
    project.notifyChanged (false);
    setListeningMode (true); // quien trae el audio cierra el candado
    refreshRenderedSound();
    applog::write ("Su sonido: " + audio.getFileName() + ", " + how);
    statusNotice = txt ("Su sonido: «") + audio.getFileNameWithoutExtension() + txt ("», ") + how
                 + txt (". Al reproducir suena la grabación; al guardar o publicar va dentro");
    statusNoticeUntil = juce::Time::getMillisecondCounter() + 15000;
    updateStatus();
}
} // namespace ss
