// UpdateUI.h
#pragma once
#include "Updater.h"
#include <juce_gui_basics/juce_gui_basics.h>
#include <functional>
#include <memory>

namespace ss
{
/** Actualizaciones dentro del programa, con el mismo comportamiento que los programas en Python:
    - al abrir mira si hay versión nueva y pregunta (o la instala sola si se marcó «sin preguntar»);
    - con «vigilar sola» mira cada rato, instala y reinicia sin decir nada;
    - instalar sola se intenta una vez por versión publicada y al volver a abrir avisa de a cuál se actualizó;
    - no reinicia mientras el programa está ocupado (reproduciendo, grabando), ni en mitad de un arrastre
      o con un menú o un diálogo abierto;
    - el atajo secreto Ctrl+Mayús+Alt+F12 abre Actualizaciones con la casilla «Vigilar sola, sin avisos». */
class UpdateController
{
public:
    struct Hooks
    {
        std::function<bool()> busy;                               // reproduciendo o grabando
        std::function<void (const juce::String&)> notify;          // aviso en la barra de estado
        std::function<juce::StringArray()> prepareRestart;         // guarda el trabajo; argumentos del reinicio
        std::function<void()> quit;                                // cerrar sin preguntar
    };

    UpdateController (const juce::String& appName, Hooks hooks,
                      int startupDelayMs = 12000, int watchEveryMs = 10 * 60 * 1000, double minIntervalSeconds = 3600.0);
    ~UpdateController();

    void show (bool check = true);
    /** El atajo secreto: abre Actualizaciones con la casilla oculta a la vista. */
    void secret();

    static constexpr const char* secretKeys = "Ctrl+Mayús+Alt+F12";

    // Para la ventana
    class Window;
    Updater& updater() { return *engine; }
    const juce::String& name() const { return appName; }
    void runCheck (std::function<void (Updater::Check)> done);
    void runApply (const juce::var& info, std::function<void (Updater::Outcome)> done);
    void runRollback (std::function<void (Updater::Outcome)> done);
    void restartWhenIdle (int tries = 0);
    bool isBusy() const { return hooks.busy && hooks.busy(); }
    void windowClosed();
    /** Se acaba de marcar «Vigilar sola»: mirar ya (y, si hay versión nueva, instalarla), sin esperar a
        la próxima vuelta. */
    void watchNow();

private:
    void startup();
    void watchTick();
    void probe (bool atStartup);
    void probed (const Updater::Check& r, bool atStartup);
    void autoInstall (const juce::var& info);
    void askToUpdate (const Updater::Check& r);
    void restart();
    void later (int ms, std::function<void()> fn);

    juce::String appName;
    Hooks hooks;
    int watchEveryMs;
    double minInterval;
    std::shared_ptr<Updater> engine;
    std::shared_ptr<bool> alive = std::make_shared<bool> (true);
    std::unique_ptr<juce::DocumentWindow> window;
    bool probing = false, restarting = false;
    juce::uint32 probingSince = 0;   // (una comprobación que no vuelve no bloquea las siguientes)
    bool toldWaiting = false;        // ya se ha dicho por qué no se reinicia aún
    /** Lo que pasa, también en la ventana si está abierta (no solo en la barra de estado). */
    void tell (const juce::String& text);
};
} // namespace ss
