// SettingsSync.h
#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include <juce_data_structures/juce_data_structures.h>
#include "Library.h"

namespace ss
{
/** Ajustes iguales en todos tus dispositivos (escritorio, web, móvil), guardados en tu Escaparate
    (el repositorio msrs-biblioteca de tu cuenta de GitHub), en un archivo: ajustes-sincronizados.json.
    Siempre: tus temas (y el que usas) y tus sonidos del sintetizador FM. Y lo que elijas de los
    grupos (tamaños, aspecto, reproducción y edición). Gana lo último que se cambió, en cualquiera. */
class SettingsSync : private juce::Timer
{
public:
    struct Group
    {
        const char* id;      // "sincronizar.<id>" en los ajustes
        const char* name;    // para la ventana
        std::vector<const char*> keys;   // ajustes
        std::vector<const char*> files;  // archivos o carpetas (en la carpeta de ajustes)
        bool always = false;             // siempre (no se puede quitar)
    };
    static const std::vector<Group>& groups();
    static constexpr const char* fileName = "ajustes-sincronizados.json";

    struct Host
    {
        juce::PropertiesFile* props = nullptr;
        juce::File stateDir;                       // tema.json, temas/, sonidos/
        std::function<juce::String()> token;
        std::function<void()> applied;             // después de traer ajustes de otro dispositivo
        std::function<void (library::Client&)> configure; // servidor de prueba
    };
    explicit SettingsSync (Host);
    ~SettingsSync() override;

    void start();                                  // al arrancar: trae lo de otro dispositivo, si es más nuevo
    void syncNow (std::function<void (juce::String status)> done = {});
    juce::String status() const { return lastStatus; }
    juce::String account() const { return client.me; }   // la cuenta (cuando se ha comprobado)
    static juce::String deviceName();                     // este aparato, para los demás
    bool groupOn (const Group& g) const;
    void setGroupOn (const Group& g, bool on);
    static void showWindow (SettingsSync&, juce::Component* centreAround);

private:
    Host host;
    library::Client client;
    juce::String lastStatus, lastPushedHash;
    bool busy = false;
    int ticks = 0;

    void timerCallback() override;
    juce::String deviceId();
    juce::var collect (juce::String& hashOut, bool withContent = false); // lo que se sube (con withContent), y una huella para ver si cambió
    void apply (const juce::var& v);
    void withClient (std::function<void (bool ok)> then);
    void fetch (std::function<void (juce::var remote, juce::String sha, juce::String error)> done);
    void push (const juce::String& sha, const juce::var& remoteDeleted, std::function<void (bool, juce::String)> done);
    // Lo borrado también se sincroniza: los archivos que había en la última sincronización y ya
    // no están se anotan como borrados (con su hora), y en los demás aparatos se borran
    juce::StringArray currentFiles();
    juce::StringArray lastSyncedFiles() const;
    void rememberSyncedFiles();
    void applyDeletions (const juce::var& deleted);
};
} // namespace ss
