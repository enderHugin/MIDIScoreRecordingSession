// PianoTranscriber.cpp
#include "PianoTranscriber.h"
#include "Style.h"
#include "WebDownload.h"
#include "../model/Song.h"
#include "../util/Store.h"
#include "../transcribe/OnnxBackend.h"
#include "../transcribe/PianoArrange.h"
#include "../transcribe/Transkun.h"
#include <atomic>
#include <iterator>
#include <vector>

namespace ss::transcribe
{
namespace
{
struct KeyChoice { const char* code; const char* label; };
const KeyChoice keyChoices[] = {
    { "auto", "Automática (la busca sola)" },
    { "C", "Do mayor" },   { "G", "Sol mayor" },  { "D", "Re mayor" },   { "A", "La mayor" },
    { "E", "Mi mayor" },   { "B", "Si mayor" },   { "F#", "Fa# mayor" }, { "C#", "Do# mayor" },
    { "F", "Fa mayor" },   { "Bb", "Sib mayor" }, { "Eb", "Mib mayor" }, { "Ab", "Lab mayor" },
    { "Db", "Reb mayor" }, { "Gb", "Solb mayor" }, { "Cb", "Dob mayor" },
    { "Am", "La menor" },  { "Em", "Mi menor" },  { "Bm", "Si menor" },  { "F#m", "Fa# menor" },
    { "C#m", "Do# menor" }, { "G#m", "Sol# menor" }, { "D#m", "Re# menor" }, { "A#m", "La# menor" },
    { "Dm", "Re menor" },  { "Gm", "Sol menor" }, { "Cm", "Do menor" },  { "Fm", "Fa menor" },
    { "Bbm", "Sib menor" }, { "Ebm", "Mib menor" }, { "Abm", "Lab menor" },
};
const char* const timeSigChoices[] = { "2/4", "3/4", "4/4", "5/4", "6/8", "9/8", "12/8", "2/2", "3/8" };
struct GridChoice { const char* code; const char* label; };
const GridChoice gridChoices[] = {
    { "auto", "Automática (semicorcheas o tresillos, según cada pulso)" },
    { "4", "Semicorcheas" }, { "2", "Corcheas" }, { "3", "Tresillos de corchea" }, { "6", "Seisillos" },
};

/** Lo que hay que tener descargado para transcribir (está publicado en la página, en dl/transkun/). */
struct ModelFile { const char* site; const char* local; };
std::vector<ModelFile> modelFiles()
{
    std::vector<ModelFile> f = {
        { "transkun.json", "transkun.json" },
        { "transkun-frontend.bin", "transkun-frontend.bin" },
        { "transkun-backbone.onnx", "transkun-backbone.onnx" },
        { "transkun-pairs.onnx", "transkun-pairs.onnx" },
        { "transkun-heads.onnx", "transkun-heads.onnx" },
        { "LICENSE-transkun.txt", "LICENSE-transkun.txt" },
    };
   #if JUCE_WINDOWS
    f.push_back ({ "win-x64/onnxruntime.dll", "onnxruntime.dll" });
   #elif JUCE_LINUX
    f.push_back ({ "linux-x64/libonnxruntime.so", "libonnxruntime.so" });
   #endif
    return f;
}

/** El modelo que trae el propio programa, si lo trae (el paquete de Linux con la transcripción lo deja junto
    al ejecutable, en transkun/): se copia a la carpeta de cada usuario sin descargar nada (sirve sin conexión). */
juce::File bundledModelDir()
{
   #if JUCE_WASM
    return {};
   #else
    return juce::File::getSpecialLocation (juce::File::currentExecutableFile).getParentDirectory().getChildFile ("transkun");
   #endif
}

/** De dónde se carga el modelo: de la carpeta de cada usuario. En la versión de la tienda, del propio paquete:
    ahí no se copia ni se descarga nada (una de las piezas es un programa, y la tienda no deja descargarlos). */
juce::File modelDir (const juce::File& stateDir)
{
    return store::packaged() ? bundledModelDir() : stateDir.getChildFile ("transkun");
}

std::atomic<int> working { 0 }; // trabajos en marcha (transcripción o descarga del modelo)
struct Working
{
    Working() { ++working; }
    ~Working() { --working; }
};

juce::File runtimeLibrary (const juce::File& stateDir)
{
   #if JUCE_WINDOWS
    return modelDir (stateDir).getChildFile ("onnxruntime.dll");
   #else
    return modelDir (stateDir).getChildFile ("libonnxruntime.so");
   #endif
}

//==============================================================================
/** La ventana: estado, barra de progreso, lo que va pasando y los botones. Primero comprueba (y si
    hace falta, descarga, con permiso) el modelo; luego transcribe en un hilo aparte. */
class TranscribeView : public juce::Component, private juce::Thread
{
public:
    TranscribeView (Options o, juce::File state, std::function<void (const juce::File&)> open)
        : juce::Thread ("Transcribir piano"), options (std::move (o)), stateDir (std::move (state)), openMidi (std::move (open))
    {
        status.setFont (juce::FontOptions (15.0f, juce::Font::bold));
        status.setJustificationType (juce::Justification::centredLeft);
        addAndMakeVisible (status);
        addAndMakeVisible (bar);
        log.setMultiLine (true);
        log.setReadOnly (true);
        log.setScrollbarsShown (true);
        log.setFont (juce::FontOptions (juce::Font::getDefaultMonospacedFontName(), 13.0f, juce::Font::plain));
        addAndMakeVisible (log);
        addChildComponent (downloadButton);
        addAndMakeVisible (closeButton);
        closeButton.setButtonText (txt ("Cancelar"));
        closeButton.onClick = [this] { if (auto* w = findParentComponentOfClass<juce::DocumentWindow>()) w->closeButtonPressed(); };
        downloadButton.onClick = [this]
        {
            downloadButton.setVisible (false);
            downloadNext (0);
        };
        setSize (720, 420);
        if (options.audio.hasFileExtension ("mid;midi"))
            startThread(); // un _crudo.mid: no hace falta el modelo
        else
            checkModel();
    }

    ~TranscribeView() override
    {
        cancelled = true;
        stopThread (20000);
    }

    void resized() override
    {
        auto r = getLocalBounds().reduced (12);
        status.setBounds (r.removeFromTop (26));
        r.removeFromTop (4);
        bar.setBounds (r.removeFromTop (20));
        r.removeFromTop (8);
        auto buttons = r.removeFromBottom (30);
        r.removeFromBottom (8);
        log.setBounds (r);
        closeButton.setBounds (buttons.removeFromRight (110));
        buttons.removeFromRight (8);
        if (downloadButton.isVisible())
            downloadButton.setBounds (buttons.removeFromRight (juce::jmax (180, downloadButton.getBestWidthForHeight (30))));
    }

private:
    Options options;
    juce::File stateDir;
    std::function<void (const juce::File&)> openMidi;
    juce::Label status;
    double progress = -1.0;
    juce::ProgressBar bar { progress };
    juce::TextEditor log;
    juce::TextButton downloadButton, closeButton;
    std::vector<ModelFile> toDownload;
    juce::var manifest;
    std::atomic<bool> cancelled { false };

    void setStatus (const juce::String& s, double p)
    {
        status.setText (s, juce::dontSendNotification);
        progress = p;
    }
    void addLine (const juce::String& line)
    {
        log.moveCaretToEnd();
        log.insertTextAtCaret (line + "\n");
    }
    void finished()
    {
        closeButton.setButtonText (txt ("Cerrar"));
    }

    //==========================================================================
    // Modelo: comprobar y descargar (en el hilo de mensajes)
    void checkModel()
    {
        // Versión de la tienda: el modelo va dentro del paquete. Ni se comprueba en la página ni se descarga.
        if (store::packaged())
        {
            for (auto& f : modelFiles())
                if (const auto file = modelDir (stateDir).getChildFile (f.local); ! file.existsAsFile() || file.getSize() <= 0)
                {
                    setStatus (txt ("Falta el modelo de transcripción"), 0.0);
                    addLine (txt ("En esta copia falta una pieza del modelo que reconoce el piano (") + f.local
                             + txt ("). Vuelve a instalar el programa desde la tienda."));
                    finished();
                    return;
                }
            startThread();
            return;
        }
        setStatus (txt ("Comprobando el modelo de transcripción..."), -1.0);
        const auto file = modelDir (stateDir).getChildFile ("manifest-nuevo.json");
        web::download ("dl/transkun/manifest.json", file, {}, [safe = juce::Component::SafePointer<TranscribeView> (this), file] (bool ok)
        {
            if (safe == nullptr) return;
            auto& v = *safe;
            v.manifest = ok ? juce::JSON::parse (file.loadFileAsString()) : juce::var();
            file.deleteFile();
            // Lo que falta o no cuadra con lo publicado (sin conexión: si ya está todo, vale lo que hay)
            v.toDownload.clear();
            juce::int64 bytes = 0;
            for (auto& f : modelFiles())
            {
                const auto local = modelDir (v.stateDir).getChildFile (f.local);
                const auto size = (juce::int64) v.manifest.getProperty (f.site, juce::var()).getProperty ("size", -1);
                bool have = local.existsAsFile() && local.getSize() > 0 && (size < 0 || local.getSize() == size);
                // El que viene con el programa (si es el mismo que el publicado, o no se sabe: sin conexión)
                const auto bundled = bundledModelDir().getChildFile (f.local);
                if (! have && bundled.existsAsFile() && bundled.getSize() > 0 && (size < 0 || bundled.getSize() == size))
                    have = local.getParentDirectory().createDirectory() && bundled.copyFileTo (local);
                if (! have)
                {
                    v.toDownload.push_back (f);
                    bytes += size > 0 ? size : 0;
                }
            }
           #if JUCE_WASM
            // En la web, además, onnxruntime-web (lo carga el navegador la primera vez)
            for (auto* w : { "web/ort.wasm.min.js", "web/ort-wasm-simd-threaded.wasm", "web/ort-wasm-simd-threaded.mjs" })
                if (! v.toDownload.empty())
                    bytes += juce::jmax ((juce::int64) 0, (juce::int64) v.manifest.getProperty (w, juce::var()).getProperty ("size", 0));
           #endif
            if (v.toDownload.empty())
            {
                v.startThread();
                return;
            }
            if (! ok)
            {
                v.setStatus (txt ("No se pudo descargar el modelo de transcripción"), 0.0);
                v.addLine (txt ("Hace falta conexión a internet la primera vez (para descargar el modelo)."));
                v.finished();
                return;
            }
            const auto mb = juce::String (juce::roundToInt (bytes / (1024.0 * 1024.0)));
            v.setStatus (txt ("Hace falta descargar el modelo de transcripción"), 0.0);
            v.addLine (txt ("Para reconocer el piano se usa Transkun (Yujia Yan, licencia MIT), un modelo de inteligencia "
                            "artificial entrenado con grabaciones de piano. Funciona en tu equipo: el audio no sale de él.\n\n"
                            "Se descarga una sola vez de la página del programa (")
                       + mb + txt (" MB) y se guarda en:\n  ") + modelDir (v.stateDir).getFullPathName() + "\n");
            v.downloadButton.setButtonText (txt ("Descargar (") + mb + " MB)");
            v.downloadButton.setVisible (true);
            v.finished();
            v.resized();
        });
    }

    std::unique_ptr<Working> downloading;

    void downloadNext (size_t i)
    {
        closeButton.setButtonText (txt ("Cancelar"));
        if (downloading == nullptr)
            downloading = std::make_unique<Working>();
        if (i >= toDownload.size())
        {
            downloading.reset();
            modelDir (stateDir).getChildFile ("manifest.json").replaceWithText (juce::JSON::toString (manifest));
            startThread();
            return;
        }
        const auto f = toDownload[i];
        const auto n = (double) toDownload.size();
        setStatus (txt ("Descargando el modelo (") + juce::String ((int) i + 1) + "/" + juce::String ((int) n) + "): " + f.local, (double) i / n);
        web::download (juce::String ("dl/transkun/") + f.site, modelDir (stateDir).getChildFile (f.local),
            [safe = juce::Component::SafePointer<TranscribeView> (this), i, n] (double p)
            {
                if (safe != nullptr) safe->progress = ((double) i + p) / n;
            },
            [safe = juce::Component::SafePointer<TranscribeView> (this), i, f] (bool ok)
            {
                if (safe == nullptr) return;
                if (! ok)
                {
                    safe->downloading.reset();
                    safe->setStatus (txt ("No se pudo descargar ") + f.local, 0.0);
                    safe->addLine (txt ("Comprueba la conexión y vuelve a probar."));
                    safe->finished();
                    return;
                }
                safe->downloadNext (i + 1);
            });
    }

    //==========================================================================
    // Transcripción (hilo aparte)
    void post (std::function<void (TranscribeView&)> f)
    {
        juce::MessageManager::callAsync ([safe = juce::Component::SafePointer<TranscribeView> (this), f = std::move (f)]
        {
            if (safe != nullptr)
                f (*safe);
        });
    }
    void postStatus (const juce::String& s, double p) { post ([s, p] (TranscribeView& v) { v.setStatus (s, p); }); }
    void postLine (const juce::String& s) { post ([s] (TranscribeView& v) { v.addLine (s); }); }
    void fail (const juce::String& message)
    {
        if (cancelled || threadShouldExit()) return;
        post ([message] (TranscribeView& v)
        {
            v.setStatus (txt ("No se pudo transcribir"), 0.0);
            v.addLine (message);
            v.finished();
        });
    }

    void run() override
    {
        const Working busy;
        std::vector<transkun::Note> notes;
        juce::String error;
        const auto t0 = juce::Time::getMillisecondCounterHiRes();
        const bool fromRaw = options.audio.hasFileExtension ("mid;midi");
        if (fromRaw)
        {
            // Un _crudo.mid: se repite el ajuste sin volver a transcribir
            postStatus (txt ("Leyendo la transcripción ya hecha..."), -1.0);
            if (! arrange::readRawMidi (options.audio, notes, error))
                return fail (error);
        }
        else
        {
            postStatus (txt ("Leyendo el audio..."), -1.0);
            juce::AudioBuffer<float> audio;
            if (! transkun::loadAudio (options.audio, audio, error))
                return fail (error);
            postLine (options.audio.getFileName() + ": " + juce::String (audio.getNumSamples() / 44100.0, 1) + " s");

            postStatus (txt ("Preparando el modelo..."), -1.0);
            transkun::Info info;
            juce::MemoryBlock frontend;
            const auto dir = modelDir (stateDir);
            dir.getChildFile ("transkun-frontend.bin").loadFileAsData (frontend);
            if (! info.load (dir.getChildFile ("transkun.json").loadFileAsString(), frontend, error))
                return fail (error);
            auto backend = transkun::openBackend (dir, runtimeLibrary (stateDir), "ort/", error);
            if (backend == nullptr)
                return fail (error);
            if (threadShouldExit()) return;

            transkun::Engine engine (info, *backend);
            const auto tStart = juce::Time::getMillisecondCounterHiRes();
            const bool ok = engine.transcribe (audio, notes, error, [this, tStart] (double p)
            {
                juce::String s = txt ("Reconociendo las notas y el pedal... ") + juce::String (juce::roundToInt (p * 100)) + " %";
                if (p > 0.05 && p < 1.0)
                {
                    const double elapsed = (juce::Time::getMillisecondCounterHiRes() - tStart) / 1000.0;
                    const int left = juce::roundToInt (elapsed / p * (1.0 - p));
                    s << txt (" (faltan unos ") << (left >= 90 ? juce::String (juce::roundToInt (left / 60.0)) + " min" : juce::String (left) + " s") << ")";
                }
                postStatus (s, p * 0.9);
                return ! threadShouldExit();
            });
            if (! ok)
                return fail (error);
            int nNotes = 0, nPedal = 0;
            for (auto& n : notes) (n.pitch > 0 ? nNotes : nPedal)++;
            postLine (juce::String (nNotes) + txt (" notas y ") + juce::String (nPedal) + txt (" pedalizaciones (")
                      + juce::String (juce::roundToInt ((juce::Time::getMillisecondCounterHiRes() - tStart) / 1000.0)) + " s)");
        }
        if (threadShouldExit()) return;

        if (options.forTempo)
        {
            // Solo el tempo: las notas, a quien lo pidió (que las empareja con la partitura)
            post ([notes] (TranscribeView& v)
            {
                v.setStatus (txt ("Emparejando la grabación con la partitura..."), 0.97);
                const auto summary = v.options.forTempo ? v.options.forTempo (notes) : juce::String();
                v.setStatus (txt ("Listo"), 1.0);
                v.addLine (summary);
                v.finished();
            });
            return;
        }

        postStatus (txt ("Separando las manos, buscando el pulso y colocando los compases..."), 0.93);
        arrange::Options ao;
        ao.key = options.key;
        ao.timeSig = options.timeSig;
        ao.bpm = options.bpm;
        ao.grid = options.grid;
        ao.pedalLegato = options.pedalLegato;
        auto name = options.audio.getFileNameWithoutExtension();
        if (fromRaw && name.endsWith ("_crudo"))
            name = name.dropLastCharacters (6);
        ao.title = name.replaceCharacter ('_', ' ');
        const auto base = outputBase (name);
        arrange::Result res;
        if (! arrange::arrange (notes, ao, res, error))
        {
            // Aun así se guarda lo transcrito (sirve para repetir el ajuste con otras opciones)
            if (! fromRaw)
                writeMidi (res.raw, base + "_crudo.mid");
            return fail (error);
        }

        // Los MIDI, junto al audio (o en la carpeta del programa si ahí no se puede escribir)
        const juce::File fixed (base + "_partitura.mid");
        bool written = writeMidi (res.variable, base + ".mid") && writeMidi (res.fixed, fixed.getFullPathName());
        if (! fromRaw)
            written = written && writeMidi (res.raw, base + "_crudo.mid");
        if (! written)
            return fail (txt ("No se pudieron guardar los MIDI en ") + juce::File (base).getParentDirectory().getFullPathName());

        const juce::String summary = juce::String (res.measures) + txt (" compases de ") + options.timeSig + ", "
                                   + arrange::keyName (res.key)
                                   + (res.tripletBeats > 0 ? ", " + juce::String (res.tripletBeats) + txt (" pulsos en tresillos") : juce::String())
                                   + ", " + juce::String (juce::roundToInt (res.fixedBpm)) + txt (" pulsos/min");
        const auto total = (juce::Time::getMillisecondCounterHiRes() - t0) / 1000.0;
        // Se abre el del tempo de la grabación: las mismas notas que el de tempo fijo, pero cada pulso a
        // su hora (el programa ya entiende los cambios de tempo): suena con el rubato del intérprete
        const juce::File variable (base + ".mid");
        post ([fixed, variable, base, summary, total] (TranscribeView& v)
        {
            v.setStatus (txt ("Listo: ") + summary, 1.0);
            v.addLine ("");
            v.addLine (txt ("Abierto: ") + variable.getFullPathName() + txt (" (con el tempo de la grabación: suena con su rubato)"));
            v.addLine (txt ("Con tempo fijo: ") + fixed.getFullPathName());
            v.addLine (txt ("Sin cuantizar: ") + base + txt ("_crudo.mid (elígelo en este mismo menú para repetir el ajuste con otro compás o tonalidad, en segundos)"));
            v.addLine (txt ("Tiempo total: ") + juce::String (juce::roundToInt (total)) + " s");
            v.finished();
            if (v.openMidi) v.openMidi (variable);
        });
    }

    juce::String outputBase (const juce::String& name) const
    {
        auto dir = options.audio.getParentDirectory();
       #if JUCE_WASM
        dir = stateDir.getChildFile ("transcripciones"); // en la web el audio llega como copia temporal
       #endif
        if (! dir.isDirectory() || ! dir.hasWriteAccess())
            dir = stateDir.getChildFile ("transcripciones");
        dir.createDirectory();
        return dir.getChildFile (juce::File::createLegalFileName (name)).getFullPathName();
    }

    static bool writeMidi (const juce::MidiFile& mf, const juce::String& path)
    {
        if (mf.getNumTracks() == 0) return false;
        juce::File f (path);
        f.deleteFile();
        juce::FileOutputStream out (f);
        return out.openedOk() && mf.writeTo (out);
    }
};

class TranscribeWindow : public style::RoundedWindow<juce::DocumentWindow>
{
public:
    TranscribeWindow (Options o, const juce::File& stateDir, std::function<void (const juce::File&)> open)
        : RoundedWindow (o.forTempo ? txt ("Tempo de una grabación (rubato)") : txt ("Transcribir grabación de piano"),
                         style::windowBackground(), juce::DocumentWindow::closeButton)
    {
        setUsingNativeTitleBar (false); // barra propia, con el tema
        setContentOwned (new TranscribeView (std::move (o), stateDir, std::move (open)), true);
        setResizable (true, false);
        centreWithSize (getWidth(), getHeight());
        setVisible (true);
        enterModalState (true, nullptr, false); // lo de detrás, bloqueado mientras esté abierta
    }
    void closeButtonPressed() override;
    bool keyPressed (const juce::KeyPress& k) override
    {
        // Esc cierra la ventana (como su botón de cerrar)
        if (k == juce::KeyPress::escapeKey) { closeButtonPressed(); return true; }
        return juce::DocumentWindow::keyPressed (k);
    }

};

std::unique_ptr<TranscribeWindow> window;
std::unique_ptr<juce::FileChooser> chooser;

void TranscribeWindow::closeButtonPressed()
{
    // Se cierra al momento (el hilo se para al destruirse la vista)
    juce::MessageManager::callAsync ([] { window.reset(); });
}

void askOptions (juce::Component* parent, juce::ApplicationProperties& settings, const juce::File& stateDir,
                 const juce::File& audio, const juce::String& defaultTimeSig, std::function<void (const juce::File&)> openMidi)
{
    auto* props = settings.getUserSettings();
    const bool raw = audio.hasFileExtension ("mid;midi");
    auto* box = new juce::AlertWindow (txt ("Transcribir grabación de piano"),
                                       audio.getFileName() + "\n\n"
                                       + (raw ? txt ("Transcripción ya hecha: se repite solo el ajuste a compases, con estas opciones.")
                                              : txt ("Un modelo entrenado con piano solo (Transkun) reconoce las notas y el pedal; luego se "
                                                     "separan las manos, se busca el pulso y se ajusta a compases. Con otros instrumentos "
                                                     "o con mucho ruido sale bastante peor.")),
                                       juce::MessageBoxIconType::NoIcon, parent);
    juce::StringArray keys;
    int keyIndex = 0;
    for (int i = 0; i < (int) std::size (keyChoices); ++i)
    {
        keys.add (txt (keyChoices[i].label) + (i > 0 ? juce::String (" (") + keyChoices[i].code + ")" : juce::String()));
        if (props->getValue ("transcribeKey", "auto") == keyChoices[i].code)
            keyIndex = i;
    }
    box->addComboBox ("key", keys, txt ("Tonalidad"));
    box->getComboBoxComponent ("key")->setSelectedItemIndex (keyIndex);

    juce::StringArray sigs;
    for (auto* s : timeSigChoices) sigs.add (s);
    box->addComboBox ("sig", sigs, txt ("Compás"));
    auto* sig = box->getComboBoxComponent ("sig");
    sig->setEditableText (true);
    sig->setText (props->getValue ("transcribeTimeSig", defaultTimeSig), juce::dontSendNotification);

    box->addTextEditor ("bpm", props->getValue ("transcribeBpm", ""), txt ("Tempo aproximado (pulsos por minuto; vacío = lo busca solo)"));
    box->getTextEditor ("bpm")->setInputRestrictions (5, "0123456789.,");

    juce::StringArray grids;
    int gridIndex = 0;
    for (int i = 0; i < (int) std::size (gridChoices); ++i)
    {
        grids.add (txt (gridChoices[i].label));
        if (props->getValue ("transcribeGrid", "auto") == gridChoices[i].code)
            gridIndex = i;
    }
    box->addComboBox ("grid", grids, txt ("Notas más cortas"));
    box->getComboBoxComponent ("grid")->setSelectedItemIndex (gridIndex);
    box->addComboBox ("pedal", { txt ("Alargar las notas que sostiene el pedal (menos silencios)"), txt ("Dejar las notas como se tocaron") },
                      txt ("Pedal"));
    box->getComboBoxComponent ("pedal")->setSelectedItemIndex (props->getBoolValue ("transcribePedalLegato", true) ? 0 : 1);

    box->addButton (txt ("Transcribir"), 1, juce::KeyPress (juce::KeyPress::returnKey));
    box->addButton (txt ("Cancelar"), 0, juce::KeyPress (juce::KeyPress::escapeKey));
    box->enterModalState (true, juce::ModalCallbackFunction::create (
        [box, props, stateDir, audio, openMidi = std::move (openMidi)] (int result)
        {
            if (result != 1)
                return;
            Options o;
            o.audio = audio;
            o.key = keyChoices[juce::jlimit (0, (int) std::size (keyChoices) - 1, box->getComboBoxComponent ("key")->getSelectedItemIndex())].code;
            o.timeSig = box->getComboBoxComponent ("sig")->getText().removeCharacters (" ");
            if (! o.timeSig.matchesWildcard ("*/*", true) || o.timeSig.getIntValue() <= 0)
                o.timeSig = "4/4";
            o.bpm = box->getTextEditor ("bpm")->getText().replaceCharacter (',', '.').getDoubleValue();
            o.grid = gridChoices[juce::jlimit (0, (int) std::size (gridChoices) - 1, box->getComboBoxComponent ("grid")->getSelectedItemIndex())].code;
            o.pedalLegato = box->getComboBoxComponent ("pedal")->getSelectedItemIndex() == 0;
            props->setValue ("transcribeKey", o.key);
            props->setValue ("transcribeTimeSig", o.timeSig);
            props->setValue ("transcribeBpm", o.bpm > 0.0 ? juce::String (o.bpm) : juce::String());
            props->setValue ("transcribeGrid", o.grid);
            props->setValue ("transcribePedalLegato", o.pedalLegato);
           #if ! JUCE_WASM
            props->setValue ("transcribeFolder", audio.getParentDirectory().getFullPathName());
           #endif
            window = std::make_unique<TranscribeWindow> (o, stateDir, openMidi);
        }), true);
}
} // namespace

bool isWorking() { return working.load() > 0; }

void shutdown()
{
    window.reset();
    chooser.reset();
}

void start (juce::Component* parent, juce::ApplicationProperties& settings, const juce::File& stateDir,
            const juce::String& defaultTimeSig, std::function<void (const juce::File&)> openMidi)
{
    if (window != nullptr)
    {
        window->toFront (true); // ya hay una en marcha (o terminada y sin cerrar)
        return;
    }
   #if JUCE_MAC
    juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::InfoIcon, txt ("Transcribir grabación de piano"),
                                            txt ("En Mac todavía no está: llegará en una próxima versión."));
    return;
   #endif
    auto* props = settings.getUserSettings();
    chooser = std::make_unique<juce::FileChooser> (txt ("Grabación de piano"),
        juce::File (props->getValue ("transcribeFolder", props->getValue ("lastFolder"))),
        "*.mp3;*.wav;*.flac;*.ogg;*.oga;*.aif;*.aiff;*_crudo.mid");
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
        [parent = juce::Component::SafePointer<juce::Component> (parent), &settings, stateDir, defaultTimeSig,
         openMidi = std::move (openMidi)] (const juce::FileChooser& fc)
        {
            const auto file = fc.getResult();
            if (file.existsAsFile())
                // después de que se cierre el selector de archivos
                juce::MessageManager::callAsync ([parent, &settings, stateDir, file, defaultTimeSig, openMidi]
                {
                    askOptions (parent.getComponent(), settings, stateDir, file, defaultTimeSig, openMidi);
                });
        });
}
void startForTempo (juce::Component* parent, juce::ApplicationProperties& settings, const juce::File& stateDir,
                    std::function<juce::String (const std::vector<transkun::Note>&, const juce::File& audio)> done)
{
    if (window != nullptr)
    {
        window->toFront (true);
        return;
    }
   #if JUCE_MAC
    juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::InfoIcon, txt ("Tempo de una grabación"),
                                            txt ("En Mac todavía no está: llegará en una próxima versión."));
    return;
   #endif
    juce::ignoreUnused (parent);
    auto* props = settings.getUserSettings();
    chooser = std::make_unique<juce::FileChooser> (txt ("Grabación de esta obra (el tempo con que se toca)"),
        juce::File (props->getValue ("transcribeFolder", props->getValue ("lastFolder"))),
        "*.mp3;*.wav;*.flac;*.ogg;*.oga;*.aif;*.aiff;*_crudo.mid");
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
        [props, stateDir, done = std::move (done)] (const juce::FileChooser& fc)
        {
            const auto file = fc.getResult();
            if (! file.existsAsFile()) return;
           #if ! JUCE_WASM
            props->setValue ("transcribeFolder", file.getParentDirectory().getFullPathName());
           #endif
            juce::MessageManager::callAsync ([stateDir, file, done]
            {
                Options o;
                o.audio = file;
                o.forTempo = [done, file] (const std::vector<transkun::Note>& notes) { return done (notes, file); };
                window = std::make_unique<TranscribeWindow> (o, stateDir, nullptr);
            });
        });
}
juce::File bundledModel() { return bundledModelDir(); }

juce::String missingBundledFile()
{
    for (auto& f : modelFiles())
        if (const auto file = bundledModelDir().getChildFile (f.local); ! file.existsAsFile() || file.getSize() <= 0)
            return f.local;
    return {};
}
} // namespace ss::transcribe
