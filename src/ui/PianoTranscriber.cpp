// PianoTranscriber.cpp
#include "PianoTranscriber.h"

#if ! JUCE_WASM
#include <BinaryData.h>
#include "../model/Song.h"
#include <atomic>
#include <vector>

namespace ss::transcribe
{
namespace
{
const char* const depsCheck =
    "import torch, transkun, moduleconf, pretty_midi, mir_eval, scipy, numpy, mido, soundfile, soxr; print('OK')";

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

juce::File venvDir (const juce::File& stateDir) { return stateDir.getChildFile ("python-transcripcion"); }

juce::File venvPython (const juce::File& stateDir)
{
   #if JUCE_WINDOWS
    return venvDir (stateDir).getChildFile ("Scripts").getChildFile ("python.exe");
   #else
    return venvDir (stateDir).getChildFile ("bin").getChildFile ("python");
   #endif
}

//==============================================================================
/** La ventana: lo que va diciendo el script, una barra de progreso y los botones. El trabajo va en
    un hilo aparte; lo que dice llega aquí por el hilo de mensajes. */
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
        for (auto* b : { &installButton, &pythonButton, &closeButton })
            addChildComponent (b);
        closeButton.setVisible (true);
        closeButton.setButtonText (txt ("Cancelar"));
        closeButton.onClick = [this] { if (auto* w = findParentComponentOfClass<juce::DocumentWindow>()) w->closeButtonPressed(); };
        installButton.setButtonText (txt ("Instalar ahora"));
        installButton.onClick = [this]
        {
            installButton.setVisible (false);
            installing = true;
            startThread();
        };
        pythonButton.setButtonText (txt ("Descargar Python..."));
        pythonButton.onClick = [] { juce::URL ("https://www.python.org/downloads/").launchInDefaultBrowser(); };
        setSize (720, 460);
        startThread();
    }

    ~TranscribeView() override { cancel(); }

    /** Para el trabajo (y el programa de Python que esté corriendo). */
    void cancel()
    {
        signalThreadShouldExit();
        {
            const juce::ScopedLock sl (procLock);
            if (current != nullptr)
                current->kill();
        }
        stopThread (8000);
    }

    bool isWorking() const { return isThreadRunning(); }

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
        for (auto* b : { &installButton, &pythonButton })
            if (b->isVisible())
            {
                b->setBounds (buttons.removeFromRight (juce::jmax (150, b->getBestWidthForHeight (30))));
                buttons.removeFromRight (8);
            }
    }

private:
    Options options;
    juce::File stateDir;
    std::function<void (const juce::File&)> openMidi;
    juce::Label status;
    double progress = -1.0;
    juce::ProgressBar bar { progress };
    juce::TextEditor log;
    juce::TextButton installButton, pythonButton, closeButton;
    bool installing = false;
    juce::StringArray systemPython; // el que se usa para crear el entorno aparte

    juce::CriticalSection procLock;
    juce::ChildProcess* current = nullptr;

    //==========================================================================
    // Desde el hilo de trabajo
    void post (std::function<void (TranscribeView&)> f)
    {
        juce::MessageManager::callAsync ([safe = juce::Component::SafePointer<TranscribeView> (this), f = std::move (f)]
        {
            if (safe != nullptr)
                f (*safe);
        });
    }
    void setStatus (const juce::String& s, double p)
    {
        post ([s, p] (TranscribeView& v) { v.status.setText (s, juce::dontSendNotification); v.progress = p; });
    }
    void addLine (const juce::String& line)
    {
        post ([line] (TranscribeView& v)
        {
            v.log.moveCaretToEnd();
            v.log.insertTextAtCaret (line + "\n");
        });
    }

    /** Ejecuta un programa y va pasando lo que escribe. Devuelve su código de salida (-1 si no se pudo
        arrancar o se canceló). onLine recibe cada línea; out (si no es nulo) se queda con todo. */
    int run (const juce::StringArray& args, bool echo, juce::String* out = nullptr,
             std::function<void (const juce::String&)> onLine = {})
    {
        juce::ChildProcess proc;
        if (! proc.start (args, juce::ChildProcess::wantStdOut | juce::ChildProcess::wantStdErr))
            return -1;
        {
            const juce::ScopedLock sl (procLock);
            current = &proc;
        }
        std::string pending;
        auto flush = [&] (bool all)
        {
            for (;;)
            {
                const auto cut = pending.find_first_of ("\r\n");
                if (cut == std::string::npos)
                {
                    if (! all || pending.empty())
                        return;
                    pending += '\n';
                    continue;
                }
                const auto line = juce::String::fromUTF8 (pending.data(), (int) cut).trimEnd();
                pending.erase (0, cut + 1);
                if (line.isEmpty())
                    continue;
                if (out != nullptr) *out << line << "\n";
                if (echo) addLine (line);
                if (onLine) onLine (line);
            }
        };
        char buffer[1024];
        for (;;)
        {
            const int n = proc.readProcessOutput (buffer, (int) sizeof (buffer));
            if (n > 0)
            {
                pending.append (buffer, (size_t) n);
                flush (false);
                continue;
            }
            if (threadShouldExit() || ! proc.isRunning())
                break;
            wait (40);
        }
        flush (true);
        {
            const juce::ScopedLock sl (procLock);
            current = nullptr;
        }
        if (threadShouldExit())
        {
            proc.kill();
            return -1;
        }
        return (int) proc.getExitCode();
    }

    /** Python 3.9 o más nuevo (lo que pide PyTorch), o nada. */
    bool isUsablePython (const juce::StringArray& cmd)
    {
        auto args = cmd;
        args.add ("--version");
        juce::String out;
        if (run (args, false, &out) != 0)
            return false;
        const auto v = out.fromFirstOccurrenceOf ("Python 3.", false, false);
        return v.isNotEmpty() && v.getIntValue() >= 9;
    }

    bool hasLibraries (const juce::StringArray& cmd)
    {
        auto args = cmd;
        args.addArray ({ "-c", depsCheck });
        juce::String out;
        return run (args, false, &out) == 0 && out.contains ("OK");
    }

    std::vector<juce::StringArray> systemCandidates() const
    {
       #if JUCE_WINDOWS
        return { juce::StringArray { "py", "-3" }, juce::StringArray { "python" }, juce::StringArray { "python3" } };
       #else
        return { juce::StringArray { "python3" }, juce::StringArray { "python" } };
       #endif
    }

    void run() override
    {
        juce::StringArray python;
        if (installing)
        {
            if (! install())
                return finish (false);
            python = { venvPython (stateDir).getFullPathName() };
        }
        else
        {
            setStatus (txt ("Buscando Python y las librerías de transcripción..."), -1.0);
            if (venvPython (stateDir).existsAsFile() && hasLibraries ({ venvPython (stateDir).getFullPathName() }))
                python = { venvPython (stateDir).getFullPathName() };
            for (auto& c : systemCandidates())
            {
                if (! python.isEmpty() || threadShouldExit())
                    break;
                if (! isUsablePython (c))
                    continue;
                if (systemPython.isEmpty())
                    systemPython = c;
                if (hasLibraries (c))
                    python = c;
            }
            if (threadShouldExit())
                return;
            if (python.isEmpty())
            {
                post ([] (TranscribeView& v) { v.askForSetup(); });
                return;
            }
        }
        transcribe (python);
    }

    /** Un entorno de Python aparte (no toca el Python del sistema) con lo que necesita el script. */
    bool install()
    {
        const auto dir = venvDir (stateDir);
        const auto py = venvPython (stateDir).getFullPathName();
        struct Step { const char* label; juce::StringArray args; };
        const std::vector<Step> steps = {
            { "Creando un entorno de Python aparte para el programa...", { "-m", "venv", dir.getFullPathName() } },
            { "Instalando PyTorch (lo más grande: unos 200 MB)...",
              { "-m", "pip", "install", "torch", "torchaudio", "--index-url", "https://download.pytorch.org/whl/cpu" } },
            { "Instalando Transkun (el modelo que reconoce el piano)...", { "-m", "pip", "install", "transkun", "--no-deps" } },
            { "Instalando el resto de librerías...",
              { "-m", "pip", "install", "moduleconf", "pretty_midi", "mir_eval", "scipy", "numpy", "mido", "soundfile", "soxr" } },
        };
        for (size_t i = 0; i < steps.size(); ++i)
        {
            if (threadShouldExit())
                return false;
            setStatus (juce::String ((int) i + 1) + "/" + juce::String ((int) steps.size()) + "  " + txt (steps[i].label),
                       i == 1 ? -1.0 : (double) i / (double) steps.size());
            juce::StringArray args = i == 0 ? systemPython : juce::StringArray { py };
            if (i > 0)
                args.addArray ({ "-m", "pip", "--disable-pip-version-check" }), args.addArray (steps[i].args, 2);
            else
                args.addArray (steps[i].args);
            addLine ("> " + args.joinIntoString (" "));
            if (run (args, true) != 0)
            {
                if (! threadShouldExit())
                {
                    setStatus (txt ("No se pudo instalar (mira los mensajes de abajo)"), 0.0);
                   #if JUCE_LINUX
                    if (i == 0)
                        addLine (txt ("En Debian/Ubuntu falta el paquete python3-venv: sudo apt install python3-venv"));
                   #endif
                }
                return false;
            }
        }
        setStatus (txt ("Comprobando la instalación..."), -1.0);
        if (! hasLibraries ({ py }))
        {
            setStatus (txt ("La instalación terminó, pero las librerías no cargan (mira los mensajes de abajo)"), 0.0);
            auto args = juce::StringArray { py };
            args.addArray ({ "-c", depsCheck });
            run (args, true);
            return false;
        }
        addLine (txt ("Instalado. La próxima vez no hará falta."));
        return true;
    }

    void transcribe (const juce::StringArray& python)
    {
        const auto script = writeScript (stateDir);
        if (! script.existsAsFile())
        {
            setStatus (txt ("No se pudo escribir el script en ") + stateDir.getFullPathName(), 0.0);
            return finish (false);
        }
        // Los MIDI se quedan junto al audio (para poder repetir el ajuste con el _crudo.mid); si esa
        // carpeta no deja escribir, en la del programa
        auto name = options.audio.getFileNameWithoutExtension();
        if (options.audio.hasFileExtension ("mid;midi") && name.endsWith ("_crudo"))
            name = name.dropLastCharacters (6);
        auto dir = options.audio.getParentDirectory();
        if (! dir.hasWriteAccess())
        {
            dir = stateDir.getChildFile ("transcripciones");
            dir.createDirectory();
        }
        const auto base = dir.getChildFile (name).getFullPathName();

        auto args = python;
        args.addArray ({ "-u", "-X", "utf8", script.getFullPathName(), options.audio.getFullPathName(),
                         "-t", options.key, "-c", options.timeSig, "-o", base, "--rejilla", options.grid });
        if (options.bpm > 0.0)
            args.addArray ({ "--bpm", juce::String (options.bpm, 1) });
        if (! options.pedalLegato)
            args.add ("--sin-pedal-legato");

        setStatus (txt ("Preparando..."), -1.0);
        addLine (txt ("Transcribiendo ") + options.audio.getFileName());
        const int code = run (args, true, nullptr, [this] (const juce::String& line)
        {
            const auto t = line.trim();
            if (t.startsWith ("1/4"))      setStatus (txt ("1/4  Transcribiendo el audio (en CPU, medio segundo por cada segundo de grabación)..."), -1.0);
            else if (t.startsWith ("2/4")) setStatus (txt ("2/4  Separando las manos y buscando el pulso..."), 0.6);
            else if (t.startsWith ("3/4")) setStatus (txt ("3/4  Colocando los compases..."), 0.75);
            else if (t.startsWith ("4/4")) setStatus (txt ("4/4  Cuantizando y escribiendo el MIDI..."), 0.9);
        });
        if (threadShouldExit())
            return;
        const juce::File midi (base + "_partitura.mid");
        if (code != 0 || ! midi.existsAsFile())
        {
            setStatus (code < 0 ? txt ("No se pudo arrancar Python") : txt ("La transcripción no salió (mira los mensajes de abajo)"), 0.0);
            return finish (false);
        }
        setStatus (txt ("Listo: se abre la partitura"), 1.0);
        addLine ("");
        addLine (txt ("Abierto: ") + midi.getFullPathName());
        addLine (txt ("Con el tempo de la grabación (para escucharla tal cual): ") + base + ".mid");
        post ([midi] (TranscribeView& v) { if (v.openMidi) v.openMidi (midi); });
        finish (true);
    }

    void finish (bool)
    {
        post ([] (TranscribeView& v) { v.closeButton.setButtonText (txt ("Cerrar")); });
    }

    //==========================================================================
    void askForSetup()
    {
        closeButton.setButtonText (txt ("Cerrar"));
        progress = 0.0;
        if (systemPython.isEmpty())
        {
            status.setText (txt ("Hace falta Python 3 (3.9 o más nuevo)"), juce::dontSendNotification);
            log.moveCaretToEnd();
           #if JUCE_WINDOWS
            log.insertTextAtCaret (txt ("La transcripción la hace un modelo de inteligencia artificial que funciona con Python.\n\n"
                                        "Instala Python desde python.org (al instalar, marca «Add python.exe to PATH»), "
                                        "y luego vuelve a Archivo > Transcribir grabación de piano. "
                                        "El programa instalará solo lo demás.\n"));
           #else
            log.insertTextAtCaret (txt ("La transcripción la hace un modelo de inteligencia artificial que funciona con Python 3. "
                                        "Instálalo (en Linux suele venir; si no, desde el gestor de paquetes) "
                                        "y vuelve a Archivo > Transcribir grabación de piano.\n"));
           #endif
            pythonButton.setVisible (true);
        }
        else
        {
            status.setText (txt ("Faltan las librerías de transcripción"), juce::dontSendNotification);
            log.moveCaretToEnd();
            log.insertTextAtCaret (txt ("Hay Python (") + systemPython.joinIntoString (" ")
                                   + txt ("), pero le faltan las librerías que reconocen el piano: PyTorch y Transkun.\n\n"
                                          "Se instalan una sola vez, en una carpeta aparte del programa (no tocan tu Python):\n  ")
                                   + venvDir (stateDir).getFullPathName()
                                   + txt ("\n\nSon unos 300 MB de descarga y algo más de 1 GB en disco. "
                                          "Tarda unos minutos, según la conexión.\n"));
            installButton.setVisible (true);
        }
        resized();
    }
};

class TranscribeWindow : public juce::DocumentWindow
{
public:
    TranscribeWindow (Options o, const juce::File& stateDir, std::function<void (const juce::File&)> open)
        : juce::DocumentWindow (txt ("Transcribir grabación de piano"), juce::Colour (0xffd4d0c8), juce::DocumentWindow::closeButton)
    {
        setUsingNativeTitleBar (true);
        setContentOwned (view = new TranscribeView (std::move (o), stateDir, std::move (open)), true);
        setResizable (true, false);
        centreWithSize (getWidth(), getHeight());
        setVisible (true);
    }
    void closeButtonPressed() override;
    TranscribeView* view = nullptr;
};

std::unique_ptr<TranscribeWindow> window;
std::unique_ptr<juce::FileChooser> chooser;

void TranscribeWindow::closeButtonPressed()
{
    // Se cierra al momento; el hilo se para (y el Python que esté corriendo, también)
    juce::MessageManager::callAsync ([] { window.reset(); });
}

void askOptions (juce::Component* parent, juce::ApplicationProperties& settings, const juce::File& stateDir,
                 const juce::File& audio, const juce::String& defaultTimeSig, std::function<void (const juce::File&)> openMidi)
{
    auto* props = settings.getUserSettings();
    auto* box = new juce::AlertWindow (txt ("Transcribir grabación de piano"),
                                       audio.getFileName() + "\n\n"
                                       + txt ("Un modelo entrenado con piano solo (Transkun) reconoce las notas y el pedal; luego se "
                                              "separan las manos, se busca el pulso y se ajusta a compases. Con otros instrumentos "
                                              "o con mucho ruido sale bastante peor."),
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
            props->setValue ("transcribeFolder", audio.getParentDirectory().getFullPathName());
            window = std::make_unique<TranscribeWindow> (o, stateDir, openMidi);
        }), true);
}
} // namespace

juce::File writeScript (const juce::File& stateDir)
{
    auto f = stateDir.getChildFile ("transcripcion").getChildFile ("audio_a_midi_piano.py");
    f.getParentDirectory().createDirectory();
    const juce::MemoryBlock data (BinaryData::audio_a_midi_piano_py, (size_t) BinaryData::audio_a_midi_piano_pySize);
    juce::MemoryBlock old;
    if (! (f.loadFileAsData (old) && old == data))
        f.replaceWithData (data.getData(), data.getSize());
    return f;
}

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
    auto* props = settings.getUserSettings();
    chooser = std::make_unique<juce::FileChooser> (txt ("Grabación de piano"),
        juce::File (props->getValue ("transcribeFolder", props->getValue ("lastFolder"))),
        "*.mp3;*.wav;*.flac;*.ogg;*.oga;*.opus;*.aif;*.aiff;*.m4a;*_crudo.mid");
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
} // namespace ss::transcribe

#endif
