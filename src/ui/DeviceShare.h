// DeviceShare.h
#pragma once
#include <juce_data_structures/juce_data_structures.h>
#include "Backups.h"
#include "Library.h"
#include "../util/Seal.h"
#include "WebRequest.h"
#include <map>
#include <set>

namespace ss
{
/** Lo tuyo entre tus equipos, cifrado (ver Seal.h) en tu espacio de Social:
     - El trabajo compartido: lo que tienes abierto, con su tema. Lo último que se cambió, en el que sea, se pone en los
       demás; lo que había, a las copias de seguridad de ese equipo.
     - El registro de copias de seguridad: cada equipo apunta las que tiene. Las copias no salen de él: si otro
       pide una, se la manda (si está encendido, con el programa abierto).
    Cada cosa va en una rama suelta del repositorio, con un solo commit que se sustituye (así no crece):
    «msrs/trabajo», y «msrs/d-<equipo>» para lo que escribe cada uno. */
class DeviceShare : private juce::Timer
{
public:
    /** Una obra entera: el .session (sin su sonido grabado) y, aparte, ese sonido. */
    struct Work
    {
        juce::String name, workId, device, deviceName;
        juce::int64 edited = 0;           // cuándo se cambió por última vez (ms)
        juce::MemoryBlock song;
        juce::String soundRef;            // el sonido está en la carpeta de copias (Store::soundFile)
    };
    enum class Step { Nothing, Look, Bring, Wait, Put };
    /** Un SF2 que usa lo que hay abierto. No va con el trabajo (ocupa mucho y casi nunca cambia): se manda aparte, una vez,
        si hay otro equipo; y donde falta, se trae en segundo plano, mientras se sigue trabajando. */
    struct Sound
    {
        juce::String name;
        juce::StringArray keys;           // con qué huella puede estar allí: el entero o el recorte de la obra
        juce::File file;                  // aquí (sin él: aquí no está)
        juce::int64 size = 0;             // si falta, lo que ha dicho quien lo manda (0: no se sabe)
    };
    enum class SoundStep { Sending, Sent, TooBig, Waiting, NotThere, Bringing, Brought, Failed };
    struct Host
    {
        juce::PropertiesFile* props = nullptr;
        juce::File stateDir;
        juce::String deviceName;
        std::function<juce::String()> token;
        std::function<void (library::Client&)> configure;
        std::function<bool()> ready;              // ¿se puede poner otra obra ahora? (ni suena, ni se graba, ni hay nada a medias)
        std::function<int()> revision;            // cambia cuando puede haber cambiado algo (barato)
        std::function<bool()> settled;            // hace un momento que no se toca nada
        std::function<juce::String()> print;      // la huella de lo que hay abierto; vacía si no hay nada que compartir
        std::function<bool()> modified;           // lo abierto tiene cambios sin guardar
        std::function<bool (Work&)> capture;
        std::function<bool (const Work&, bool sameWork)> apply;
        std::function<void()> keepOpen;           // lo que hay abierto, a las copias
        std::function<void()> changed;            // el estado, para la barra
        /** Para el aviso: se está mirando si hay algo más nuevo (al abrir el programa), se trae otro trabajo, espera a
            que se pare, ya está puesto, o ya no hay nada que decir. work: de cuál se habla (en Bring, Wait y Put). */
        std::function<void (Step, const Work* work)> step;
        std::function<std::vector<Sound>()> sounds;
        std::function<bool (const Sound&, const juce::String& key, juce::MemoryBlock&)> keepSound;
        std::function<void (SoundStep, const Sound&, double part)> soundStep; // part: cuánto va, de 0 a 1
    };
    DeviceShare (Host, backups::Store);
    ~DeviceShare() override;
    void start();

    //======================================================= el trabajo compartido
    bool sharing() const;
    /** Lo que hay compartido ahora desde otro equipo (al activarlo, para poder elegir). error: no se pudo mirar;
        unreadable: hay algo, pero cifrado con otra clave. */
    struct Found { bool any = false, unreadable = false, fromHere = false; juce::String name, deviceName, error; juce::int64 edited = 0; };
    void look (std::function<void (Found)> done);
    /** mine: manda lo que hay abierto aquí; si no, se trae lo de allí. */
    void startSharing (bool mine);
    void stopSharing();
    juce::String status() const { return lastStatus; }
    bool failing() const { return trouble; }
    /** Lo abierto es, tal cual, lo que llegó de otro equipo: aquí no se ha cambiado nada. */
    bool untouched() { noticeChanges(); return ! changedHere; }
    bool changedAfterTaking() const { return changedHere; } // (lo mismo, sin mirar otra vez)
    /** «Ahora no»: ese SF2 no se trae en esta sesión. */
    void dontBring (const Sound&);
    bool connected() const { return host.token && host.token().isNotEmpty(); }
    /** Se ha abierto otra obra (o una nueva): ya no es la de antes. recovered: es la que se recupera tras un cierre. */
    void workReplaced (bool recovered = false);
    /** Al iniciar se ha vuelto a abrir sola la última obra de este equipo, guardada en «saved»: eso no es un cambio. Si lo
        compartido se cambió después, se pone; si no, se queda esta, y no se manda nada hasta que se toque. */
    void workRestored (juce::int64 saved);
    /** Al cerrar: lo que no dio tiempo a mandar queda en el disco para la próxima vez. */
    void keepForNextTime();

    //======================================================= el registro de copias
    bool registry() const;
    void setRegistry (bool on);
    struct RemoteBackup { juce::String device, deviceName, file, work; juce::Time when; juce::int64 size = 0; };
    std::vector<RemoteBackup> remoteBackups() const;
    /** La pide al equipo que la tiene; llega como un archivo en la carpeta de copias de aquí. */
    void request (const RemoteBackup&, std::function<void (juce::File, juce::String error)> done);
    void cancelRequest();
    void pollSoon() { nextPoll = 0; }

private:
    Host host;
    backups::Store store;
    library::Client client;
    juce::String lastStatus;
    Step shown = Step::Nothing;
    void tell (Step, const Work* = nullptr);
    bool trouble = false, busy = false, started = false, everPolled = false;
    juce::uint32 nextPoll = 0, busySince = 0;

    // Lo abierto aquí
    juce::String workId, lastPrint, haveSha;     // haveSha: la versión de allí que es lo que hay abierto
    juce::String waitingSha, refusedSha;          // refusedSha: no se pudo leer (otra clave)
    juce::String olderSha;                        // lo de allí es más viejo que lo que se abrió solo aquí: no se trae
    juce::int64 restoredAt = 0;                   // lo abierto es la última obra de aquí, sin tocar: cuándo se guardó (0: no)
    int lastRevision = -1;
    bool pending = false;                         // cambios de aquí sin mandar
    juce::int64 edited = 0;
    juce::uint32 lastPush = 0, lastKept = 0;
    bool changedHere = true;                      // desde que se puso lo de otro, ¿se ha cambiado algo aquí?
    std::map<juce::String, juce::String> soundBlobs; // sonido ya subido: su referencia -> su blob

    // Los SF2, aparte
    std::map<juce::String, juce::int64> announced;   // los que manda quien compartió el trabajo: huella -> bytes
    std::set<juce::String> notBringing, told;        // notBringing: «Ahora no»; told: ya se ha avisado de que falta
    std::map<juce::String, int> soundFailures;
    bool movingSound = false;
    std::shared_ptr<web::Download> soundDownload;

    // El registro
    struct Request { juce::String id, to, file; };
    struct Index { juce::String sha, name; juce::int64 when = 0; std::vector<RemoteBackup> backups; std::vector<Request> requests; juce::StringArray delivered; std::map<juce::String, juce::String> failed; };
    std::map<juce::String, Index> others;
    juce::String indexPrint;
    juce::uint32 nextIndexCheck = 0;
    struct Delivery { juce::String id, error; std::map<juce::String, juce::String> blobs; };
    std::map<juce::String, Delivery> deliveries;   // lo que se manda a quien lo pidió
    std::unique_ptr<Request> asking;
    RemoteBackup askingFor;
    std::function<void (juce::File, juce::String)> askingDone;
    juce::uint32 askingUntil = 0;

    using Refs = std::map<juce::String, juce::String>;
    struct Part { juce::String name; juce::MemoryBlock closed; juce::String blob; }; // o los bytes, o un blob que ya está
    void timerCallback() override;
    juce::String deviceId() const;
    void say (const juce::String&, bool bad = false);
    void setPending (bool);
    void noticeChanges();
    void poll();
    void finish();
    void workStep (const Refs&, std::function<void()> then);
    void take (const juce::String& commit, std::map<juce::String, juce::String> blobs, Work head, std::function<void()> then);
    void push (std::function<void()> then);
    void indexStep (const Refs&, std::function<void()> then);
    void soundsStep (const Refs&);
    void sendSound (const Sound&);
    void bringSound (const Sound&, const juce::String& key, const juce::String& commit);
    void forgetOldSounds (const Refs&);
    void answerRequests (std::function<void()> then);
    void pushIndexIfNeeded (std::function<void()> then);
    void receive (const juce::String& device, const juce::String& commit);
    void endRequest (juce::File, const juce::String& error);

    void withClient (std::function<void (bool)> then);
    seal::Key key() const { return seal::keyFrom (client.token); }
    void api (const juce::String& method, const juce::String& path, const juce::var& body, std::function<void (int status, juce::var)> done);
    void send (const juce::String& method, const juce::String& path, const juce::MemoryBlock& body, std::function<void (int status, juce::var)> done,
               std::function<void (juce::int64 sent, juce::int64 total)> progress = {});
    void refs (std::function<void (bool ok, Refs)> done);
    void readTree (const juce::String& commit, std::function<void (bool ok, std::map<juce::String, juce::String> blobs)> done);
    void readBlob (const juce::String& blob, const juce::String& label, std::function<void (int result, juce::MemoryBlock)> done); // 1 bien, 0 sin conexión, -1 otra clave
    void write (const juce::String& branch, std::vector<Part>, std::function<bool (const Refs&)> stillFine,
                std::function<void (bool ok, juce::String commit, std::map<juce::String, juce::String> blobs)> done,
                std::function<void (juce::int64 sent, juce::int64 total)> progress = {});
    static juce::MemoryBlock text (const juce::var&);
    std::shared_ptr<bool> alive = std::make_shared<bool> (true);
};
} // namespace ss
