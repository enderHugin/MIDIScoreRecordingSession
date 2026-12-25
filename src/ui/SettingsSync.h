// SettingsSync.h
#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include <juce_data_structures/juce_data_structures.h>
#include "Library.h"

namespace ss
{
/** Ajustes iguales en todos tus dispositivos (escritorio, web, móvil), guardados en tu Escaparate
    (el repositorio msrs-biblioteca de tu cuenta de GitHub), en un archivo: ajustes-sincronizados.json.
    Siempre: tus sonidos del sintetizador FM. Y lo que elijas en cada dispositivo de los grupos (tu lista de temas, el
    tema por defecto, el último usado, tamaños, aspecto, reproducción y edición). Gana lo último que se cambió, en
    cualquiera. Lo que aquí no se sincroniza y otros sí, se respeta al subir. */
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
        bool usual = false;              // si no se ha dicho nada, sí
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
    static std::unique_ptr<juce::Component> createPanel (SettingsSync&);
    /** Se acaba de conectar la cuenta aquí: lo que en los demás se tiene elegido (el tema en uso, los atajos...), si aquí
        no se ha dicho nada, también; y se trae lo de allí. Los tamaños y el aspecto no: son de cada pantalla. */
    void accountConnected();

private:
    Host host;
    library::Client client;
    juce::String lastStatus, lastPushedHash, lastSeenHash;
    bool busy = false, checking = false;
    int ticks = 0;

    void timerCallback() override;
    juce::String deviceId();
    /** Qué se recoge (se prepara en el hilo de la ventana; lo demás, en otro). */
    struct Plan
    {
        struct Part { juce::String id, keysHash; juce::StringArray files; };
        juce::File stateDir;
        std::vector<Part> groups;
        juce::String groupIds, options; // (options, en JSON)
    };
    Plan plan() const;
    // Sin tocar nada del objeto: se llaman desde otro hilo
    static juce::String collect (const Plan&, juce::MemoryOutputStream* files); // la huella, para ver si cambió (y los archivos, en JSON)
    static void applyFiles (const Plan&, const juce::var& v);
    static void applyDeletions (const Plan&, const juce::var& deleted);
    static bool inPlan (const Plan&, const juce::String& relativePath); // si es de algo que aquí se sincroniza
    static juce::StringArray currentFiles (const Plan&);
    void applyOptions (const juce::var& v);
    /** Los grupos recién elegidos aquí: lo que hay en la cuenta manda (si no, se subiría lo de aquí encima). */
    void takeNewlyChosen (const juce::var& remote, std::function<void()> then);
    void compare (const juce::var& remote, const juce::String& sha, std::function<void (juce::String)> finish);
    void rememberRemote (const juce::String& sha, const juce::String& deleted); // lo que hay allí ahora, para no volver a bajarlo
    void withClient (std::function<void (bool ok)> then);
    void fetch (std::function<void (juce::var remote, juce::String sha, juce::String error)> done);
    void push (const juce::String& sha, const juce::var& remote, std::function<void (bool, juce::String)> done);
    // Lo borrado también se sincroniza: los archivos que había en la última sincronización y ya
    // no están se anotan como borrados (con su hora), y en los demás aparatos se borran
    juce::StringArray lastSyncedFiles() const;
    void rememberSyncedFiles (const juce::StringArray& files);
    std::shared_ptr<bool> alive = std::make_shared<bool> (true);
};
} // namespace ss
