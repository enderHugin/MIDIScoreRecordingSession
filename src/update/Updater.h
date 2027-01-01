// Updater.h
#pragma once
#include <juce_core/juce_core.h>

namespace ss
{
/** Versión del actualizador. Hace lo mismo que el de los programas en Python (py-installer 1.3.0):
    las mismas preferencias (actualizacion.json), las mismas comprobaciones, copias y ventana. */
inline constexpr const char* kUpdaterVersion = "1.1.0";
inline constexpr const char* kUpdaterCompat = "1.3.0"; // versión de py-installer a la que imita

/** Motor de actualización, sin ventanas (check, apply y rollback se llaman desde un hilo aparte).
    - Lee install_info.json junto al programa: de ahí saca la web (base_url) y la carpeta de datos.
    - Descarga solo de esa web, sin seguir redirecciones, y comprueba tamaño y huella sha256.
    - Antes de cambiar nada guarda una copia de lo que cambia (se conservan las 5 últimas).
    - Sustituye el .exe aunque esté abierto (Windows deja renombrarlo) y deja el viejo como .old. */
class Updater
{
public:
    /** exe: el programa en marcha. Las pruebas pueden pasar otro. */
    explicit Updater (juce::File exe = juce::File::getSpecialLocation (juce::File::currentExecutableFile),
                      juce::String installedVersion = JUCE_APPLICATION_VERSION_STRING);

    struct Check
    {
        bool ok = false;
        juce::String error;
        juce::String state; // "newer", "same", "older"
        juce::var info;     // update.json
    };
    struct Outcome
    {
        bool ok = false;
        juce::String error;
    };

    bool enabled() const { return base.isNotEmpty(); }
    /** Instalado desde la tienda (paquete MSIX): las versiones nuevas las reparte la tienda, no este actualizador. */
    bool inStore() const { return fromStore; }
    /** Por qué no puede actualizarse solo (tienda, o copia sin instalador). */
    juce::String whyDisabled() const;
    /** Linux, instalado con el .deb (en /opt): la instalación la hace un servicio del sistema que el
        paquete deja arrancar sin contraseña (ver tools/make_deb.sh). No hay vuelta atrás desde aquí. */
    bool systemPackage() const { return deb; }
    juce::String installedVersion() const { return version; }
    juce::String baseUrl() const { return base; }
    juce::File programDir() const { return dir; }
    static juce::String label (const juce::var& info) { return info.getProperty ("version", "?").toString(); }

    // Preferencias (actualizacion.json), con los mismos nombres que en Python
    bool prefAuto();         // avisar al abrir (de serie, sí)
    bool prefAutoApply();    // actualizar al abrir sin preguntar
    bool prefSilentWatch();  // vigilar sola, sin avisos
    void setAuto (bool on);
    void setAutoApply (bool on);  // activarlo reactiva también el aviso
    void setSilentWatch (bool on);
    bool startupCheckDue (double minIntervalSeconds = 3600.0);
    /** Instalar sola se intenta una vez por versión publicada (evita bucles de reinicios). */
    bool autoTryOk (const juce::var& info);
    void markAutoNotice (const juce::var& info);
    /** Tras instalarse sola: la versión a la que se actualizó (una sola vez), o vacío. */
    juce::String popAutoNotice();

    Check check();
    Outcome apply (const juce::var& info);
    Outcome rollback();
    bool backupAvailable();
    /** Borra el .exe viejo que deja una actualización (se llama al arrancar). */
    void cleanupOldExe();
    /** Arranca de nuevo el programa con estos argumentos (no cierra este). */
    bool spawnRestart (const juce::StringArray& args);

    static int compareVersions (const juce::String& a, const juce::String& b);

    /** Registro de lo que hace el actualizador (actualizacion.log, junto a las preferencias). */
    juce::File logFile() const { return dataDir.getChildFile ("actualizacion.log"); }
    void log (const juce::String& message) const;
    /** Cuándo se miró por última vez (0 si nunca). */
    juce::Time lastCheck();
    /** Si instalar sola falla, se reintenta (hasta 3 veces por versión). */
    void autoTryFailed (const juce::var& info);

private:
    juce::var& state();
    void saveState();
    bool download (const juce::String& url, int64_t limit, juce::MemoryBlock& out, juce::String& error);
    juce::File backupFiles (const juce::StringArray& names, const juce::String& tag);
    void prune (const juce::File& keep);
    bool installFrom (const juce::File& sourceDir, const juce::StringArray& names, juce::String& error);
    void recordVersion (const juce::String& newVersion);
    juce::String targetName (const juce::String& entry) const;
    juce::String diskVersion() const;

    juce::File exe, dir, dataDir, statePath, backupsDir;
    Outcome applySystemPackage (const juce::var& info);

    juce::String base, version, appId;
    bool deb = false, fromStore = false;
    juce::var st;
    bool loaded = false;
    juce::CriticalSection lock; // las preferencias se usan desde la ventana y desde el hilo de descarga
};
} // namespace ss
