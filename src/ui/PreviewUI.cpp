// PreviewUI.cpp
// Escuchar una obra de Explorar sin abrirla, a trozos: precarga, empezar en cuanto se pueda, esperar si
// la descarga no llega, y su partitura con su tema en el sitio de la tuya mientras suena.
#include "MainComponent.h"
#include "../util/AppLog.h"

namespace ss
{
namespace
{
bool sameEntry (const library::Entry& a, const library::Entry& b)
{
    return a.owner == b.owner && a.path == b.path && a.sha == b.sha;
}

juce::String clock (double seconds)
{
    const int s = (int) std::floor (juce::jmax (0.0, seconds));
    return juce::String (s / 60) + ":" + juce::String (s % 60).paddedLeft ('0', 2);
}
} // namespace

void MainComponent::previewPrepareEntry (const library::Entry& e, const juce::String& url, const juce::StringPairArray& headers,
                                         const juce::String& tailUrl)
{
    if (previewLoad != nullptr && sameEntry (previewLoad->entry, e) && ! previewLoad->failed())
        return; // ya se está bajando (o ya está)
    if (previewPhase != PreviewPhase::off)
        endPreview();
    const auto dest = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("msrs-biblioteca")
                          .getChildFile (e.owner).getChildFile (e.name());
    const double rate = engine.currentSampleRate() > 0.0 ? engine.currentSampleRate() : 48000.0;
    previewStored = false;
    if (const auto cached = cachedWork (e); cached.existsAsFile())
    {
        // Ya se bajó otra vez: se lee de este equipo (al momento)
        previewStored = true;
        previewLoad = std::make_unique<PreviewStream> (e, juce::URL (cached).toString (false), juce::StringPairArray(), juce::String(), rate, dest, guestTrackFlag);
        applog::write ("Explorar: " + e.owner + "/" + e.path + " ya estaba bajada");
        return;
    }
    previewLoad = std::make_unique<PreviewStream> (e, url, headers, tailUrl, rate, dest, guestTrackFlag); // como guestSong
    applog::write ("Explorar: precargando " + e.owner + "/" + e.path);
}

bool MainComponent::previewListenEntry (const library::Entry& e, juce::String& state)
{
    if ((engine.isPlaying() && ! guestPlaying) || recording)
    {
        state = txt ("Ahora suena (o se graba) tu obra: párala primero.");
        return false;
    }
    if (previewSounding)
        endPreview();
    if (previewLoad == nullptr || ! sameEntry (previewLoad->entry, e))
    {
        state = txt ("No se puede escuchar.");
        return false;
    }
    if (previewLoad->failed())
    {
        state = previewLoad->error();
        return false;
    }
    previewPhase = PreviewPhase::waiting;
    previewSounding = true;
    previewResumeTick = previewResumePerf = 0.0;
    previewThemeShown = {};
    previewScoreShown = false;
    previewView = std::make_unique<PreviewView> (music);
    previewView->playhead = [this]
    {
        if (previewPhase == PreviewPhase::buffering) return previewResumeTick;
        return guestPlaying && engine.isPlaying() ? engine.positionTicks() : -1.0;
    };
    previewView->onTick = [this] { previewTick(); };
    styleCanvas (previewView->scoreCanvas());
    addAndMakeVisible (*previewView);
    previewView->setBounds (previewArea);
    applog::write ("Escuchar sin abrir (a trozos): " + e.owner + "/" + e.path);
    previewTick();
    state = previewStateText();
    return true;
}

void MainComponent::previewShowTheme (const juce::String& json)
{
    const auto v = juce::JSON::parse (json);
    if (! v.isObject())
        return;
    if (previewSavedTheme == nullptr)
        previewSavedTheme = std::make_unique<Theme> (theme);
    theme = Theme::fromVar (v, themeImagesFolder());
    applyTheme();
}

void MainComponent::previewShowLayout (const juce::String& json)
{
    // Se ve como se guardó (paletas, mezclador y botones, con sus tamaños), mientras suena. Al parar, la tuya
    const auto v = juce::JSON::parse (json);
    if (! v.isObject() || ! usesSongLayout())
        return;
    if (previewSavedLayout.isVoid())
        previewSavedLayout = captureLayout();
    applyLayout (v, true);
    if (const auto z = v["tamanos"]; z.isObject() && z.hasProperty ("partitura"))
        previewView->scoreCanvas().setScoreZoom ((double) z["partitura"]);
    if (libraryWindow != nullptr)
        libraryWindow->toFront (true); // (la paleta suelta, recién puesta, queda detrás)
}

void MainComponent::previewTick()
{
    if (previewPhase == PreviewPhase::off || previewLoad == nullptr || previewView == nullptr)
        return;
    auto& load = *previewLoad;
    if (load.failed())
        return; // (el diálogo lo ve y la para)

    // Su tema en cuanto llega (antes que la partitura, si se pudo), y su partitura
    if (const auto json = load.themeJson(); json.isNotEmpty() && json != previewThemeShown)
    {
        previewThemeShown = json;
        previewShowTheme (json);
    }
    if (load.scoreReady() && ! previewScoreShown)
    {
        previewScoreShown = true;
        previewShowLayout (load.song().layoutJson);
        previewView->setSong (load.song());
    }

    auto pb = load.playback();
    if (previewPhase == PreviewPhase::waiting || previewPhase == PreviewPhase::buffering)
    {
        const bool resuming = previewPhase == PreviewPhase::buffering;
        const double from = pb != nullptr ? juce::jmax (0.0, pb->frameAt (resuming ? previewResumePerf : 0.0) / pb->rate) : 0.0;
        if (load.canPlayFrom (from))
        {
            if (! resuming)
            {
                previewEndTick = 0.0;
                for (auto& t : load.song().tracks)
                    for (auto& n : t.notes)
                        previewEndTick = juce::jmax (previewEndTick, (double) (n.start + n.length));
                previewEndTick += kPPQ / 2;
                previewEndPerf = 1.0e18;
                if (pb != nullptr)
                {
                    previewEndTick = 1.0e18;
                    previewEndPerf = pb->source->ticks.back();
                }
                if (! startGuestPlayback (load.song(), 0.0, pb))
                {
                    previewProblem = txt ("Ahora suena (o se graba) tu obra: párala primero.");
                    previewPhase = PreviewPhase::off;
                    return;
                }
                applog::write (pb != nullptr ? "Escuchar sin abrir: suena lo grabado (a trozos)" : "Escuchar sin abrir: con los instrumentos");
            }
            else
                engine.playFromPerf (previewResumePerf);
            previewPhase = PreviewPhase::playing;
            transport.refresh (transportState());
        }
    }
    else if (previewPhase == PreviewPhase::playing && pb != nullptr && ! load.recordingComplete() && engine.isPlaying())
    {
        // Lo que suena alcanza a lo que ha llegado: se espera (sin cortes a medias) y se sigue desde ahí
        const double frame = pb->frameAt (engine.perfPositionTicks());
        if (frame + 0.3 * pb->rate >= (double) pb->framesReady())
        {
            previewResumeTick = engine.positionTicks();
            previewResumePerf = engine.perfPositionTicks();
            engine.stop();
            previewPhase = PreviewPhase::buffering;
            applog::write ("Escuchar sin abrir: esperando a que llegue más");
        }
    }
    previewView->setCaption (txt ("«") + load.entry.name() + txt ("» de ") + load.entry.owner, previewStateText());
}

bool MainComponent::previewStillSounding()
{
    if (previewPhase != PreviewPhase::off)
    {
        if (previewLoad == nullptr || previewLoad->failed())
            return false;
        if (previewPhase == PreviewPhase::playing)
        {
            // Su grabación ya entera y acabada (aunque sus marcas sigan un poco): terminó
            if (auto pb = previewLoad->playback(); pb != nullptr && previewLoad->recordingComplete()
                && pb->frameAt (engine.perfPositionTicks()) >= (double) pb->framesReady())
                return false;
            return guestPlaying && engine.isPlaying() && engine.positionTicks() < previewEndTick && engine.perfPositionTicks() < previewEndPerf;
        }
        return true; // esperando datos
    }
    return previewSounding && (previewPreparing || (guestPlaying && engine.isPlaying() && engine.positionTicks() < previewEndTick
                                                     && engine.perfPositionTicks() < previewEndPerf));
}

juce::String MainComponent::previewStateText()
{
    if (previewLoad == nullptr)
        return previewProblem;
    auto& load = *previewLoad;
    if (load.failed())
        return load.error();
    const auto pct = juce::String (juce::roundToInt (load.loadedFraction() * 100.0)) + " %";
    switch (previewPhase)
    {
        case PreviewPhase::off:
            return load.complete() ? txt ("Lista para escuchar") : txt ("Precargando... ") + pct;
        case PreviewPhase::buffering:
            return txt ("Esperando a que llegue más... (bajado ") + pct + ")";
        case PreviewPhase::waiting:
            if (! load.scoreReady()) return txt ("Llegando la partitura... ") + pct;
            if (load.recordingPending()) return txt ("Llegando su sonido grabado... ") + pct;
            return txt ("Preparando su sonido grabado... ") + pct;
        case PreviewPhase::playing:
            break;
    }
    juce::String text;
    if (auto pb = load.playback())
        text = clock (pb->frameAt (engine.perfPositionTicks()) / pb->rate) + " / " + clock (load.totalSeconds()) + txt (" · su sonido grabado");
    else
        text = load.recordingStale() ? txt ("Con tus instrumentos: su sonido grabado ya no corresponde a la partitura")
                                     : txt ("Con tus instrumentos: esta versión no lleva su sonido grabado");
    if (! load.complete())
        text << txt (" · bajado ") << pct;
    return text;
}

LibraryDialog::PreviewInfo MainComponent::previewInfo()
{
    // Bajada entera: se guarda en este equipo para la próxima vez
    if (previewLoad != nullptr && ! previewStored && previewLoad->complete())
    {
        previewStored = true;
        storeCachedWork (previewLoad->entry, previewLoad->file());
    }
    LibraryDialog::PreviewInfo info;
    if (previewLoad == nullptr)
        return info;
    auto& load = *previewLoad;
    info.active = true;
    info.loaded = load.loadedFraction();
    info.text = previewStateText();
    if (previewPhase != PreviewPhase::playing) // (de cuál: puede no ser la que acaba de sonar)
        info.text = txt ("«") + load.entry.name() + txt ("»: ") + info.text;
    if (load.failed())
        return info;
    const double total = load.totalSeconds();
    auto pb = load.playback();
    if (pb != nullptr && total > 0.0)
    {
        info.buffered = juce::jlimit (0.0, 1.0, load.readySeconds() / total);
        if (previewPhase == PreviewPhase::playing || previewPhase == PreviewPhase::buffering)
        {
            const double perf = previewPhase == PreviewPhase::buffering ? previewResumePerf : engine.perfPositionTicks();
            info.played = juce::jlimit (0.0, 1.0, pb->frameAt (perf) / pb->rate / total);
        }
    }
    else
    {
        info.buffered = info.loaded;
        if (previewPhase == PreviewPhase::playing && previewEndTick > 0.0 && previewEndTick < 1.0e17)
            info.played = juce::jlimit (0.0, 1.0, engine.positionTicks() / previewEndTick);
    }
    return info;
}
} // namespace ss
