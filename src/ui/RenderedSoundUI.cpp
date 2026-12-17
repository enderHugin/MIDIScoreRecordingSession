// RenderedSoundUI.cpp
// El sonido grabado de la obra: grabarlo al guardar (con los instrumentos de quien la hace), hacerlo
// sonar en otro equipo de la mano de la partitura, el candado del modo escucha y los avisos.
#include "MainComponent.h"
#include "../audio/RenderedPlayback.h"
#include "../util/AppLog.h"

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

juce::String MainComponent::currentSoundSignature (const std::vector<uint32_t>& tracks)
{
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
        && currentSoundSignature (r->tracks) == r->signature;
}

bool MainComponent::renderWanted (const RenderedSound& r) const
{
   #if JUCE_WASM
    juce::ignoreUnused (r);
    return true; // en la web no están los instrumentos de quien la grabó
   #else
    if (listeningMode || renderFromOthers)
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
    renderCheckedChange = changeCount;
    const auto r = project.song.rendered;
    const bool valid = r != nullptr && ! renderInstrumentTouched && currentSoundSignature (r->tracks) == r->signature;
    const bool use = valid && renderWanted (*r);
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

    // Lo que sonaba grabado ha cambiado: desde ahora, con los sonidos de aquí (deshacer lo devuelve)
    if (renderWasUsed && r != nullptr && ! valid)
    {
        if (listeningMode)
            setListeningMode (false); // se cambió algo por un camino sin candado: ya es modo edición
        renderBroken = true;
        statusNotice = txt ("Cambiaste algo de lo que sonaba grabado: ahora suena con tus sonidos (deshacer lo devuelve)");
        statusNoticeUntil = juce::Time::getMillisecondCounter() + 10000;
        updateStatus();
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
        ? txt ("Modo escucha: suena grabada, como en el equipo de quien la hizo (sus instrumentos y efectos). "
               "Puedes moverte por la partitura. Pulsa para editar.")
        : valid ? txt ("Modo edición. Lo grabado sigue sonando; las pistas que añadas suenan con tus sonidos. "
                       "Pulsa para volver al modo escucha.")
                : txt ("Modo edición. Ya no suena lo grabado: cambiaste algo de lo que sonaba (deshacer lo devuelve). "
                       "Pulsa para volver al modo escucha."));
}

void MainComponent::setListeningMode (bool on)
{
    listeningMode = on;
    canvas.readOnly = on;
    canvas.listenOnly = on;
    if (! canvas.onListenClick)
        canvas.onListenClick = [this] (int tick)
        {
            // Como un clic en la regla: la reproducción va ahí (si está sonando, salta)
            const int snapped = juce::jlimit (0, juce::jmax (0, project.song.endTick()), tick);
            if (engine.isPlaying())
            {
                engine.stop();
                playStartTick = snapped;
                engine.play (snapped);
            }
            else
                setPlayTick (snapped);
        };
    // El mezclador, igual a la vista; al tocar una pista, se ofrece abrir el candado
    if (mixerShield.getParentComponent() != &mixerContent)
        mixerContent.addChildComponent (mixerShield);
    mixerShield.setBounds (mixerContent.getLocalBounds());
    mixerShield.setVisible (on);
    if (on) mixerShield.toFront (false);
    if (on && project.tool != Tool::Select)
    {
        project.tool = Tool::Select;
        project.notifyChanged (false);
    }
    lockBadge.setState (on ? LockBadge::State::Locked : renderValidNow ? LockBadge::State::Open : LockBadge::State::OpenLocalSound);
    updateFloatingWindows();
    menuItemsChanged();
}

void MainComponent::offerUnlock (std::function<void()> then)
{
    if (! listeningMode)
    {
        if (then) then();
        return;
    }
    juce::Component::SafePointer<MainComponent> safe (this);
    auto options = juce::MessageBoxOptions()
        .withIconType (juce::MessageBoxIconType::QuestionIcon)
        .withTitle (txt ("Modo escucha"))
        .withMessage (txt ("La obra está en modo escucha (el candado de abajo a la derecha): suena grabada, como en el equipo "
                           "de quien la hizo.\n\n¿Pasar a modo edición? Puedes añadir pistas: sonarán con tus sonidos junto a lo "
                           "grabado. Si cambias algo de lo que ya suena, la obra pasará a sonar con tus sonidos (deshacer lo devuelve)."))
        .withButton (txt ("Editar"))
        .withButton (txt ("Seguir escuchando"))
        .withAssociatedComponent (this);
    juce::AlertWindow::showAsync (options, [safe, then] (int answer)
    {
        if (safe == nullptr || answer != 1) return;
        juce::Timer::callAfterDelay (60, [safe, then]
        {
            if (safe == nullptr) return;
            safe->setListeningMode (false);
            safe->refreshRenderedSound();
            if (then) then();
        });
    });
}

bool MainComponent::blockedWhileListening (int command)
{
    if (! listeningMode)
        return false;
    switch (command)
    {
        case cmdCut: case cmdPaste: case cmdDelete: case cmdPasteAsk: case cmdPasteOver: case cmdPasteNew: case cmdReviewUnsure:
        case cmdTrackInsert: case cmdTrackDelete: case cmdTrackMove: case cmdTrackCopy: case cmdTrackCombine: case cmdTrackRechannel:
        case cmdTrackSplit: case cmdTrackSettings: case cmdOpenEditor: case cmdInstrumentChooser:
        case cmdInsertMeasure: case cmdDeleteMeasure: case cmdClef: case cmdTimeSignature: case cmdKeySignature: case cmdTempo: case cmdTempoFromRecording:
        case cmdScaleVelocity: case cmdTranspose: case cmdQuantize: case cmdLyrics: case cmdFullLyrics: case cmdLyricFont:
        case cmdArticulation: case cmdSlur: case cmdGliss: case cmdAutoOctaveClefs:
            break;
        default:
            return false;
    }
    juce::Component::SafePointer<MainComponent> safe (this);
    offerUnlock ([safe, command] { if (safe != nullptr) safe->invoke (command); });
    return true;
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
    if (! project.song.keepRendered || renderUpToDate())
        return false;
    // Lo grabado de otro que aquí suena porque faltan sus instrumentos, y sigue valiendo (solo se han
    // añadido pistas): se queda el suyo (grabarlo aquí lo empeoraría); lo añadido suena aparte
    const auto& r = project.song.rendered;
    if (r != nullptr && renderWanted (*r) && ! renderInstrumentTouched && currentSoundSignature (r->tracks) == r->signature)
        return false;
    return true;
}

void MainComponent::withSoundIfNeeded (std::function<void (bool ok)> then)
{
    if (! shouldRecordSound())
    {
        if (then) then (true);
        return;
    }
    recordSoundThen (std::move (then));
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
} // namespace ss
