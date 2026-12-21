// UpdateUI.cpp
#include "../ui/Style.h"
#include "UpdateUI.h"

namespace ss
{
namespace
{
juce::String T (const char* utf8) { return juce::String::fromUTF8 (utf8); }

juce::String stateText (const Updater::Check& r)
{
    const auto v = Updater::label (r.info);
    if (r.state == "newer") return T ("Hay una versión nueva: ") + v + ".";
    if (r.state == "same")  return T ("Tienes la última versión.");
    return T ("Tu versión es más nueva que la publicada.");
}

#if JUCE_LINUX
/** Instalado con el paquete de Debian (.deb, en /opt): se actualiza con el sistema, no solo. El paquete trae
    actualizar.sh (el mismo instalador de la página) y un temporizador de systemd que lo lanza una vez al día. */
namespace linuxpkg
{
const juce::File dir ("/opt/midi-score-recording-session");
const juce::String timer ("midi-score-recording-session-actualizar.timer");
const juce::String latestUrl ("https://enderhugin.github.io/MIDIScoreRecordingSession/dl/linux/ultima.txt");

bool installed()
{
    return dir.getChildFile ("actualizar.sh").existsAsFile()
        && juce::File::getSpecialLocation (juce::File::currentExecutableFile).isAChildOf (dir);
}
bool timerOn() { return juce::File ("/etc/systemd/system/timers.target.wants").getChildFile (timer).exists(); }
bool canAsk() { return juce::File ("/usr/bin/pkexec").existsAsFile(); }

/** La última versión publicada (en un hilo aparte: espera a la red). Vacía si no se pudo. */
juce::String latestVersion()
{
    const auto text = juce::URL (latestUrl).readEntireTextStream();
    for (auto& line : juce::StringArray::fromLines (text))
        if (line.startsWith ("version="))
            return line.fromFirstOccurrenceOf ("=", false, false).trim();
    return {};
}

/** a > b, número a número (0.87.0 > 0.86.12). */
bool newer (const juce::String& a, const juce::String& b)
{
    auto pa = juce::StringArray::fromTokens (a, ".", {}), pb = juce::StringArray::fromTokens (b, ".", {});
    for (int i = 0; i < juce::jmax (pa.size(), pb.size()); ++i)
        if (const int x = pa[i].getIntValue(), y = pb[i].getIntValue(); x != y)
            return x > y;
    return false;
}

/** Como administrador: el sistema pide la contraseña en su ventana (pkexec). Devuelve el código de salida
    (126/127: no se dio la contraseña o no hay quien la pida) y lo que escribió. */
std::pair<int, juce::String> runAsAdmin (const juce::StringArray& args)
{
    juce::StringArray cmd { "pkexec" };
    cmd.addArray (args);
    juce::ChildProcess p;
    if (! p.start (cmd, juce::ChildProcess::wantStdOut | juce::ChildProcess::wantStdErr))
        return { -1, {} };
    const auto out = p.readAllProcessOutput();
    return { (int) p.getExitCode(), out };
}
} // namespace linuxpkg
#endif

/** ¿Hay un arrastre, un menú o un diálogo abierto? Entonces no se reinicia todavía. */
bool uiBusy()
{
    for (auto& source : juce::Desktop::getInstance().getMouseSources())
        if (source.isDragging())
            return true;
    return false;
}
} // namespace

//==============================================================================
/** La ventana de Actualizaciones (la misma que en los programas en Python). */
class UpdateController::Window : public juce::DocumentWindow
{
public:
    explicit Window (UpdateController& c)
        : juce::DocumentWindow (T ("Actualizaciones - ") + c.name(), ss::style::windowFace(), juce::DocumentWindow::closeButton),
          content (c)
    {
        setUsingNativeTitleBar (true);
        setContentNonOwned (&content, true);
        setResizable (false, false);
        centreWithSize (content.getWidth(), content.getHeight());
        ss::style::floatAbove (*this); // (antes de mostrarla: en Linux, el gestor de ventanas lo mira al mostrarla)
        setVisible (true);
        enterModalState (true, nullptr, false); // lo de detrás, bloqueado mientras esté abierta
    }

    void closeButtonPressed() override { content.ctl.windowClosed(); }
    bool keyPressed (const juce::KeyPress& k) override
    {
        // Esc cierra la ventana (como su botón de cerrar)
        if (k == juce::KeyPress::escapeKey) { closeButtonPressed(); return true; }
        return juce::DocumentWindow::keyPressed (k);
    }

    void startCheck() { content.startCheck(); }
    void reveal() { content.reveal(); }
    void setStatus (const juce::String& text) { content.setStatus (text); content.showLastCheck(); }
    void applyResult (const Updater::Check& r, bool ask) { content.applyResult (r, ask); }
    void installNow (const juce::var& info) { content.install (info); }

private:
    struct Content : public juce::Component
    {
        explicit Content (UpdateController& c) : ctl (c)
        {
            auto& u = ctl.updater();
            title.setText (T ("Actualizaciones"), juce::dontSendNotification);
            title.setFont (juce::FontOptions (17.0f, juce::Font::bold));
            local.setText (T ("Tu versión:  ") + u.installedVersion(), juce::dontSendNotification);
            remote.setText (T ("Publicada:  —"), juce::dontSendNotification);
            notesLabel.setText ("Novedades", juce::dontSendNotification);
            footer.setText (T ("Actualizador ") + kUpdaterVersion + T (" (como py-installer ") + kUpdaterCompat + ")",
                            juce::dontSendNotification);
            footer.setFont (juce::FontOptions (11.0f));
            footer.setColour (juce::Label::textColourId, ss::style::ink().withAlpha (0.65f));
            lastLabel.setFont (juce::FontOptions (11.0f));
            lastLabel.setColour (juce::Label::textColourId, ss::style::ink().withAlpha (0.65f));
            lastLabel.setJustificationType (juce::Justification::centredRight);
            addAndMakeVisible (lastLabel);
            status.setJustificationType (juce::Justification::topLeft);
            status.setMinimumHorizontalScale (1.0f);
            watchHelp.setText (T ("Mientras el programa está abierto mira cada rato; si hay versión nueva la instala y se "
                                  "reinicia sola cuando no estés haciendo nada. Esta casilla se ve con ")
                                   + T (UpdateController::secretKeys) + ".",
                               juce::dontSendNotification);
            watchHelp.setFont (juce::FontOptions (12.0f));
            watchHelp.setJustificationType (juce::Justification::topLeft);
            watchHelp.setColour (juce::Label::textColourId, ss::style::ink().withAlpha (0.65f));

            notes.setMultiLine (true);
            notes.setReadOnly (true);
            notes.setScrollbarsShown (true);
            notes.setCaretVisible (false);

            autoBox.setButtonText (T ("Avisarme al abrir el programa si hay una versión nueva"));
            applyBox.setButtonText (T ("Actualizar automáticamente al abrir, sin preguntar (se guarda una copia por si quieres volver)"));
            watchBox.setButtonText (T ("Vigilar sola, sin avisos: actualizar en cuanto se publique una versión nueva"));
            autoBox.setToggleState (u.prefAuto(), juce::dontSendNotification);
            applyBox.setToggleState (u.prefAutoApply(), juce::dontSendNotification);
            watchBox.setToggleState (u.prefSilentWatch(), juce::dontSendNotification);
            autoBox.onClick = [this]
            {
                ctl.updater().setAuto (autoBox.getToggleState());
                if (! autoBox.getToggleState() && applyBox.getToggleState())
                {
                    applyBox.setToggleState (false, juce::dontSendNotification);
                    ctl.updater().setAutoApply (false);
                }
            };
            applyBox.onClick = [this]
            {
                ctl.updater().setAutoApply (applyBox.getToggleState());
                autoBox.setToggleState (ctl.updater().prefAuto(), juce::dontSendNotification);
            };
            watchBox.onClick = [this]
            {
                ctl.updater().setSilentWatch (watchBox.getToggleState());
                // Marcada: mira ya (antes esperaba a la próxima vuelta, hasta 10 minutos, y parecía no hacer nada)
                if (watchBox.getToggleState())
                    ctl.watchNow();
            };

            checkButton.setButtonText ("Buscar de nuevo");
            backButton.setButtonText (T ("Volver a la versión anterior"));
            goButton.setButtonText ("Actualizar y reiniciar");
            closeButton.setButtonText ("Cerrar");
            logButton.setButtonText ("Ver registro");
            logButton.onClick = [this] { ctl.updater().logFile().startAsProcess(); };
            addAndMakeVisible (logButton);
            showLastCheck();
            checkButton.onClick = [this] { startCheck(); };
            backButton.onClick = [this] { rollback(); };
            goButton.onClick = [this] { if (pending.isObject()) install (pending); };
            closeButton.onClick = [this] { ctl.windowClosed(); };

            for (auto* comp : std::initializer_list<juce::Component*> { &title, &local, &remote, &status, &notesLabel, &notes,
                                                                         &autoBox, &applyBox, &checkButton, &backButton,
                                                                         &goButton, &closeButton, &footer })
                addAndMakeVisible (comp);
            addChildComponent (watchBox);
            addChildComponent (watchHelp);
            showWatch = u.prefSilentWatch(); // si ya está activa, se ve
            watchBox.setVisible (showWatch);
            watchHelp.setVisible (showWatch);

            goButton.setEnabled (false);
            backButton.setEnabled (u.backupAvailable());
            if (! u.enabled())
            {
                setStatus (T ("Este programa no está instalado con su instalador: no puede actualizarse solo."));
                checkButton.setEnabled (false);
                for (auto* b : { &autoBox, &applyBox, &watchBox })
                    b->setEnabled (false);
            }
           #if JUCE_LINUX
            if (linuxpkg::installed())
                setupLinuxPackage();
           #endif
            setWantsKeyboardFocus (true);
            setSize (640, 470);
        }

       #if JUCE_LINUX
        /** Instalado con el .deb: la versión publicada, las actualizaciones automáticas del sistema (el
            temporizador) y «Actualizar ahora», con la contraseña de administrador. */
        void setupLinuxPackage()
        {
            linuxDeb = true;
            applyBox.setVisible (false);
            watchBox.setVisible (false);
            watchHelp.setVisible (false);
            showWatch = false;
            backButton.setVisible (false);
            autoBox.setButtonText (T ("Actualizar automáticamente: el sistema mira una vez al día y, si hay versión nueva, la instala"));
            autoBox.setToggleState (linuxpkg::timerOn(), juce::dontSendNotification);
            autoBox.setEnabled (true);
            autoBox.onClick = [this] { setLinuxTimer (autoBox.getToggleState()); };
            goButton.setButtonText (T ("Actualizar ahora"));
            goButton.onClick = [this] { linuxUpdate(); };
            notes.setText (T ("Instalado con el paquete de Debian (.deb). Se actualiza con el sistema: con la casilla de abajo, "
                              "una vez al día, o ahora mismo con «Actualizar ahora». Las dos cosas piden la contraseña de "
                              "administrador, como cualquier instalación.\n\nLas novedades de cada versión están en la página."), false);
            setWorking (false);
            linuxCheck();
        }

        juce::String linuxTimerText() const
        {
            return linuxpkg::timerOn() ? T ("Actualizaciones automáticas: activadas (una vez al día).")
                                       : T ("Actualizaciones automáticas: desactivadas.");
        }

        void linuxCheck()
        {
            setStatus (T ("Buscando la versión publicada…"));
            setWorking (true);
            juce::Component::SafePointer<Content> self (this);
            juce::Thread::launch ([self]
            {
                const auto latest = linuxpkg::latestVersion();
                juce::MessageManager::callAsync ([self, latest]
                {
                    if (self == nullptr)
                        return;
                    const auto mine = self->ctl.updater().installedVersion();
                    self->linuxLatest = latest;
                    self->remote.setText (T ("Publicada:  ") + (latest.isEmpty() ? juce::String (T ("—")) : latest), juce::dontSendNotification);
                    self->linuxNewer = latest.isNotEmpty() && linuxpkg::newer (latest, mine);
                    self->setStatus ((latest.isEmpty() ? T ("No se pudo consultar la versión publicada (¿hay conexión?).")
                                      : self->linuxNewer ? T ("Hay una versión nueva: ") + latest + "."
                                                         : T ("Tienes la última versión."))
                                     + "\n" + self->linuxTimerText());
                    self->setWorking (false);
                });
            });
        }

        void linuxAdmin (const juce::StringArray& args, std::function<void (int, juce::String)> done)
        {
            if (! linuxpkg::canAsk())
            {
                setStatus (T ("Este sistema no tiene pkexec para pedir la contraseña desde aquí. En una terminal: sudo ") + args.joinIntoString (" "));
                autoBox.setToggleState (linuxpkg::timerOn(), juce::dontSendNotification);
                setWorking (false);
                return;
            }
            setWorking (true);
            juce::Component::SafePointer<Content> self (this);
            juce::Thread::launch ([self, args, done]
            {
                const auto r = linuxpkg::runAsAdmin (args);
                juce::MessageManager::callAsync ([self, r, done] { if (self != nullptr) done (r.first, r.second); });
            });
        }

        static juce::String lastLines (const juce::String& text)
        {
            auto lines = juce::StringArray::fromLines (text.trim());
            lines.removeRange (0, juce::jmax (0, lines.size() - 2));
            return lines.joinIntoString ("\n");
        }

        void setLinuxTimer (bool on)
        {
            setStatus (T ("Pidiendo la contraseña de administrador…"));
            linuxAdmin ({ "systemctl", on ? "enable" : "disable", "--now", linuxpkg::timer }, [this] (int code, juce::String out)
            {
                autoBox.setToggleState (linuxpkg::timerOn(), juce::dontSendNotification);
                setStatus (code == 0 ? linuxTimerText()
                                     : (code == 126 || code == 127 ? T ("No se cambió: no se dio la contraseña (o el sistema no pudo pedirla).")
                                                                   : T ("No se pudo cambiar: ") + lastLines (out))
                                           + (code == 0 ? juce::String() : "\n" + linuxTimerText()));
                setWorking (false);
            });
        }

        void linuxUpdate()
        {
            setStatus (T ("Pidiendo la contraseña de administrador…"));
            linuxAdmin ({ linuxpkg::dir.getChildFile ("actualizar.sh").getFullPathName(), "--temporizador" }, [this] (int code, juce::String out)
            {
                if (code == 0)
                {
                    linuxNewer = false;
                    setStatus (T ("Instalada la versión ") + linuxLatest + T (". Cierra el programa y vuelve a abrirlo para usarla.")
                               + "\n" + linuxTimerText());
                }
                else
                    setStatus (code == 126 || code == 127 ? T ("No se actualizó: no se dio la contraseña (o el sistema no pudo pedirla).")
                                                          : T ("No se pudo actualizar: ") + lastLines (out));
                setWorking (false);
            });
        }
       #endif

        void resized() override
        {
            auto r = getLocalBounds().reduced (14);
            title.setBounds (r.removeFromTop (24));
            local.setBounds (r.removeFromTop (20));
            remote.setBounds (r.removeFromTop (20));
            status.setBounds (r.removeFromTop (40));
            {
                auto f = r.removeFromBottom (18);
                logButton.setBounds (f.removeFromRight (110));
                lastLabel.setBounds (f.removeFromRight (240));
                footer.setBounds (f);
            }
            r.removeFromBottom (4);
            // Cuatro botones de la misma altura, repartidos a lo ancho, cada uno a la medida de su texto
            auto buttons = r.removeFromBottom (30);
            juce::Array<juce::TextButton*> row { &checkButton, &backButton, &goButton, &closeButton };
            if (linuxDeb)
                row.removeFirstMatchingValue (&backButton);
            juce::Array<int> widths;
            int total = 0;
            for (auto* b : row)
            {
                const int w = juce::GlyphArrangement::getStringWidthInt (juce::Font (juce::FontOptions (15.0f)), b->getButtonText()) + 30;
                widths.add (w);
                total += w;
            }
            const int gap = juce::jmax (6, (buttons.getWidth() - total) / (row.size() - 1));
            int x = buttons.getX();
            for (int i = 0; i < row.size(); ++i)
            {
                row[i]->setBounds (x, buttons.getY(), widths[i], buttons.getHeight());
                x += widths[i] + gap;
            }
            r.removeFromBottom (8);
            if (showWatch)
            {
                watchHelp.setBounds (r.removeFromBottom (34).withTrimmedLeft (24));
                watchBox.setBounds (r.removeFromBottom (22));
            }
            if (! linuxDeb)
                applyBox.setBounds (r.removeFromBottom (22));
            autoBox.setBounds (r.removeFromBottom (22));
            r.removeFromBottom (6);
            notesLabel.setBounds (r.removeFromTop (20));
            notes.setBounds (r);
        }

        void setStatus (const juce::String& text) { status.setText (text, juce::dontSendNotification); }

        void showLastCheck()
        {
            const auto t = ctl.updater().lastCheck();
            lastLabel.setText (t.toMilliseconds() <= 0 ? T ("Última comprobación: nunca")
                                                       : T ("Última comprobación: ") + t.formatted ("%d/%m/%Y %H:%M"),
                               juce::dontSendNotification);
        }

        bool keyPressed (const juce::KeyPress& k) override
        {
            const auto m = k.getModifiers();
            if (k.getKeyCode() == juce::KeyPress::F12Key && m.isCtrlDown() && m.isShiftDown() && m.isAltDown())
            {
                reveal();
                return true;
            }
            return false;
        }

        void setWorking (bool working)
        {
            const bool on = ! working && (linuxDeb || ctl.updater().enabled());
            checkButton.setEnabled (on);
            backButton.setEnabled (on && ! linuxDeb && ctl.updater().backupAvailable());
            goButton.setEnabled (on && (pending.isObject() || linuxNewer));
            if (linuxDeb)
                autoBox.setEnabled (! working);
        }

        void reveal()
        {
            showWatch = true;
            watchBox.setVisible (true);
            watchHelp.setVisible (true);
            resized();
        }

        void startCheck()
        {
           #if JUCE_LINUX
            if (linuxDeb)
            {
                linuxCheck();
                return;
            }
           #endif
            if (! ctl.updater().enabled())
                return;
            setStatus (T ("Buscando la versión publicada…"));
            setWorking (true);
            juce::Component::SafePointer<Content> self (this);
            ctl.runCheck ([self] (Updater::Check r)
            {
                if (self != nullptr)
                    self->applyResult (r, false);
            });
        }

        void applyResult (const Updater::Check& r, bool /*ask*/)
        {
            pending = juce::var();
            if (! r.ok)
            {
                setStatus (T ("No se pudo comprobar: ") + r.error + T ("\nRevisa la conexión e inténtalo de nuevo."));
                setWorking (false);
                return;
            }
            remote.setText (T ("Publicada:  ") + Updater::label (r.info), juce::dontSendNotification);
            showLastCheck();
            notes.setText (r.info.getProperty ("notes", {}).toString(), false);
            setStatus (stateText (r));
            if (r.state == "newer")
                pending = r.info;
            setWorking (false);
        }

        void install (const juce::var& info)
        {
            setStatus (T ("Descargando y comprobando…"));
            setWorking (true);
            juce::Component::SafePointer<Content> self (this);
            auto& c = ctl;
            ctl.runApply (info, [self, &c] (Updater::Outcome res)
            {
                if (self == nullptr)
                {
                    if (res.ok) c.restartWhenIdle();
                    return;
                }
                if (! res.ok)
                {
                    self->setStatus (T ("No se pudo completar: ") + res.error + T ("\nNo se ha cambiado nada."));
                    self->setWorking (false);
                    return;
                }
                self->pending = juce::var();
                if (c.isBusy())
                    self->setStatus (T ("Instalado. ") + c.name() + T (" se reiniciará en cuanto termine lo que está haciendo."));
                else
                    self->setStatus (T ("Listo. El programa se reinicia en unos segundos…"));
                c.restartWhenIdle();
            });
        }

        void rollback()
        {
            juce::Component::SafePointer<Content> self (this);
            auto options = juce::MessageBoxOptions()
                               .withIconType (juce::MessageBoxIconType::QuestionIcon)
                               .withTitle (T ("Actualizaciones"))
                               .withMessage (T ("¿Volver a la versión anterior y reiniciar ") + ctl.name() + "?")
                               .withButton (T ("Volver atrás"))
                               .withButton ("Cancelar")
                               .withAssociatedComponent (this);
            juce::AlertWindow::showAsync (options, [self] (int result)
            {
                if (self == nullptr || result != 1)
                    return;
                self->setWorking (true);
                auto& c = self->ctl;
                c.runRollback ([self, &c] (Updater::Outcome res)
                {
                    if (self != nullptr && ! res.ok)
                    {
                        self->setStatus (T ("No se pudo volver atrás: ") + res.error);
                        self->setWorking (false);
                        return;
                    }
                    if (self != nullptr)
                        self->setStatus (T ("Hecho. El programa se reinicia en unos segundos…"));
                    if (res.ok)
                        c.restartWhenIdle();
                });
            });
        }

        UpdateController& ctl;
        juce::Label title, local, remote, status, notesLabel, watchHelp, footer, lastLabel;
        juce::TextButton logButton;
        juce::TextEditor notes;
        juce::ToggleButton autoBox, applyBox, watchBox;
        juce::TextButton checkButton, backButton, goButton, closeButton;
        juce::var pending;
        bool showWatch = false;
        bool linuxDeb = false, linuxNewer = false; // instalado con el .deb (Linux): ver setupLinuxPackage
        juce::String linuxLatest;
    };

    Content content;
};

//==============================================================================
UpdateController::UpdateController (const juce::String& n, Hooks h, int startupDelayMs, int watchMs, double minIntervalSeconds)
    : appName (n), hooks (std::move (h)), watchEveryMs (watchMs), minInterval (minIntervalSeconds),
      engine (std::make_shared<Updater>())
{
    engine->cleanupOldExe();
    if (engine->enabled())
    {
        later (startupDelayMs, [this] { startup(); });
        later (startupDelayMs + 3000, [this] { watchTick(); });
    }
}

UpdateController::~UpdateController()
{
    *alive = false;
    window = nullptr;
}

void UpdateController::later (int ms, std::function<void()> fn)
{
    auto flag = alive;
    juce::Timer::callAfterDelay (ms, [flag, fn] { if (*flag) fn(); });
}

void UpdateController::runCheck (std::function<void (Updater::Check)> done)
{
    auto e = engine;
    auto flag = alive;
    juce::Thread::launch ([e, flag, done]
    {
        auto r = e->check();
        juce::MessageManager::callAsync ([flag, done, r] { if (*flag) done (r); });
    });
}

void UpdateController::runApply (const juce::var& info, std::function<void (Updater::Outcome)> done)
{
    auto e = engine;
    auto flag = alive;
    juce::Thread::launch ([e, flag, done, info]
    {
        auto r = e->apply (info);
        juce::MessageManager::callAsync ([flag, done, r] { if (*flag) done (r); });
    });
}

void UpdateController::runRollback (std::function<void (Updater::Outcome)> done)
{
    auto e = engine;
    auto flag = alive;
    juce::Thread::launch ([e, flag, done]
    {
        auto r = e->rollback();
        juce::MessageManager::callAsync ([flag, done, r] { if (*flag) done (r); });
    });
}

//==============================================================================
void UpdateController::show (bool check)
{
    if (window != nullptr)
        window->toFront (true);
    else
        window = std::make_unique<Window> (*this);
    if (check)
        static_cast<Window*> (window.get())->startCheck();
}

void UpdateController::secret()
{
    // También mira (antes se abría sin comprobar nada)
    show (true);
    static_cast<Window*> (window.get())->reveal();
}

void UpdateController::watchNow()
{
    tell (T ("Vigilando: mirando ya si hay versión nueva…"));
    probe (false);
}

void UpdateController::tell (const juce::String& text)
{
    if (hooks.notify)
        hooks.notify (text);
    if (window != nullptr)
        static_cast<Window*> (window.get())->setStatus (text);
}

void UpdateController::windowClosed()
{
    auto flag = alive;
    juce::MessageManager::callAsync ([this, flag] { if (*flag) window = nullptr; });
}

//==============================================================================
void UpdateController::startup()
{
    const auto n = engine->popAutoNotice();
    if (n.isNotEmpty() && hooks.notify)
        hooks.notify (appName + T (" se ha actualizado solo a ") + n);
    if ((engine->startupCheckDue (minInterval) || engine->prefSilentWatch()) && ! isBusy())
        probe (true);
}

void UpdateController::watchTick()
{
    if (engine->prefSilentWatch() && ! isBusy())
        probe (false);
    later (watchEveryMs, [this] { watchTick(); });
}

void UpdateController::probe (bool atStartup)
{
    // (si una comprobación lleva más de 2 minutos sin volver, se da por perdida y se mira de nuevo)
    if (restarting || (probing && juce::Time::getMillisecondCounter() - probingSince < 120000))
        return;
    probing = true;
    probingSince = juce::Time::getMillisecondCounter();
    runCheck ([this, atStartup] (Updater::Check r) { probed (r, atStartup); });
}

void UpdateController::probed (const Updater::Check& r, bool atStartup)
{
    probing = false;
    if (window != nullptr && r.ok)
        static_cast<Window*> (window.get())->applyResult (r, false);
    if (! r.ok || r.state != "newer" || restarting)
    {
        if (! atStartup && engine->prefSilentWatch() && window != nullptr && r.ok)
            tell (T ("Vigilando: tienes la última versión (") + engine->installedVersion() + T ("). Se mira cada ") + juce::String (juce::jmax (1, watchEveryMs / 60000)) + T (" minutos."));
        return;
    }
    if (engine->prefSilentWatch() || (atStartup && engine->prefAutoApply()))
        autoInstall (r.info);
    else if (atStartup && engine->prefAuto())
        askToUpdate (r);
}

void UpdateController::askToUpdate (const Updater::Check& r)
{
    /** Pregunta al abrir, con la casilla «No preguntar más» (la casilla es suya). */
    struct AskBox : public juce::AlertWindow
    {
        AskBox (const juce::String& boxTitle, const juce::String& message)
            : juce::AlertWindow (boxTitle, message, juce::MessageBoxIconType::QuestionIcon)
        {
            dont.setButtonText (T ("No preguntar más al abrir (prefiero actualizar a mano)"));
            dont.setSize (420, 24);
            addCustomComponent (&dont);
            addButton ("Actualizar", 1, juce::KeyPress (juce::KeyPress::returnKey));
            addButton ("Ver novedades", 2);
            addButton ("Ahora no", 0, juce::KeyPress (juce::KeyPress::escapeKey));
        }
        ~AskBox() override { removeCustomComponent (0); }
        juce::ToggleButton dont;
    };

    auto* box = new AskBox (appName,
        T ("Hay una versión nueva de ") + appName + " (" + Updater::label (r.info) + ").\n\n"
            + T ("¿Descargarla e instalarla ahora? Se guarda una copia de la versión actual y el programa se "
                 "reinicia; tus datos no se tocan."));

    auto flag = alive;
    box->enterModalState (true, juce::ModalCallbackFunction::create ([this, flag, box, r] (int result)
    {
        if (! *flag)
            return;
        if (box->dont.getToggleState())
            engine->setAuto (false);
        if (result == 1)
        {
            show (false);
            auto* w = static_cast<Window*> (window.get());
            w->applyResult (r, false);
            w->installNow (r.info);
        }
        else if (result == 2)
        {
            show (false);
            static_cast<Window*> (window.get())->applyResult (r, true);
        }
    }), true);
}

void UpdateController::autoInstall (const juce::var& info)
{
    if (! engine->autoTryOk (info))
    {
        engine->log ("instalar sola: la version " + Updater::label (info) + " ya se intento");
        return;
    }
    tell (T ("Instalando la versión nueva de ") + appName + " (" + Updater::label (info) + T (")…"));
    runApply (info, [this, info] (Updater::Outcome res)
    {
        if (! res.ok)
        {
            engine->autoTryFailed (info);
            tell (T ("No se pudo actualizar solo: ") + res.error);
            return;
        }
        engine->markAutoNotice (info);
        restartWhenIdle();
    });
}

void UpdateController::restartWhenIdle (int tries)
{
    restarting = true;
    // Ocupado de verdad (suena, se graba, se exporta, se transcribe) o con un diálogo abierto (guardar,
    // un aviso...): se espera lo que haga falta. Un arrastre o un menú, como mucho 2 minutos.
    // La propia ventana de Actualizaciones no cuenta (también bloquea lo de detrás, y es desde donde se pide)
    auto* modal = juce::ModalComponentManager::getInstance();
    bool otherDialog = false;
    for (int i = 0; i < modal->getNumModalComponents(); ++i)
        otherDialog = otherDialog || modal->getModalComponent (i) != window.get();
    if (isBusy() || otherDialog)
    {
        // Que se sepa por qué no se reinicia aún (una vez)
        if (! toldWaiting)
        {
            toldWaiting = true;
            engine->log (isBusy() ? "instalada: espera a que termine lo que esta haciendo" : "instalada: espera a que se cierre una ventana");
            tell (isBusy() ? T ("Versión nueva instalada: se reinicia al parar la reproducción o la grabación.")
                           : T ("Versión nueva instalada: se reinicia en cuanto cierres la ventana que tienes abierta."));
        }
        later (10000, [this, tries] { restartWhenIdle (tries); });
        return;
    }
    if (uiBusy() && tries < 24)
    {
        later (5000, [this, tries] { restartWhenIdle (tries + 1); });
        return;
    }
    restart();
}

void UpdateController::restart()
{
    engine->log ("reiniciando el programa");
    const auto args = hooks.prepareRestart ? hooks.prepareRestart() : juce::StringArray();
    if (! engine->spawnRestart (args))
    {
        engine->log ("no se pudo reiniciar solo");
        restarting = false;
        juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, appName,
            T ("La actualización está instalada, pero no se pudo reiniciar sola.\nCierra y abre de nuevo ") + appName + ".");
        return;
    }
    if (hooks.quit)
        hooks.quit();
}
} // namespace ss
