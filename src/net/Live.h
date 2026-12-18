// Live.h
#pragma once
#include "Mqtt.h"
#include <map>

namespace ss::net
{
/** «En directo»: quién está conectado y qué compone, por un servidor público de mensajes (MQTT).
    - msrs/v1/conectados/<id>: retenido, JSON con nombre, obra y hora; vacío = se ha ido (también
      el «último deseo» si se corta la conexión).
    - msrs/v1/obra/<id>: retenido, la obra entera comprimida (se manda al cambiar, cada pocos segundos).
    - msrs/v1/gesto/<id>: el puntero (pista, tick, altura), si hay botón pulsado y la nota bajo el
      ratón, unas 20 veces por segundo como mucho (no retenido).
    - msrs/v1/reproduccion/<id>: retenido, si está sonando y desde dónde (para oírlo y ver el cursor).
    - msrs/v1/mirando/<id>/<quien>: quien mira a <id> lo dice cada 20 s (vacío = deja de mirar).
    - msrs/v1/senal/<para>/<de>: los mensajes para conectar directamente dos aparatos (WebRTC), por
      donde viajan la pantalla y el sonido de quien comparte (ver ScreenShare).
    (La obra, el puntero y la reproducción ya no viajan por aquí: se ve y se oye la pantalla.)
    Solo se emite si el usuario lo activa; mirar y recibir avisos no publica nada. */
class Live : private juce::Timer
{
public:
    struct Person
    {
        juce::String id, name, title;
        juce::String account, device;      // su cuenta de Social (GitHub) y en qué aparato está
        juce::int64 since = 0, seen = 0;   // ms
        juce::int64 active = 0;            // la última vez que hizo algo ahí (ms; 0 = no lo dice)
        bool sharing = false;
    };

    std::function<void()> onPeopleChanged;
    std::function<void (const Person&)> onArrived;                     // avisos (no los que ya estaban)
    std::function<void (const juce::String& id, const juce::MemoryBlock& gz)> onScore;
    std::function<void (bool connected)> onConnection;
    std::function<void (const juce::String& id, const juce::var& gesture)> onGesture;
    std::function<void (const juce::String& id, const juce::var& playback)> onPlayback;
    std::function<void()> onWatchersChanged;                           // quién me está mirando
    std::function<void (const juce::String& from, const juce::var& message)> onSignal; // para conectar (WebRTC)

    Live();
    ~Live() override;

    /** Servidor (para pruebas): «host:puerto» en el escritorio, dirección ws(s):// en la web. */
    void setServer (const juce::String& hostPort, const juce::String& webSocketUrl);
    void setIdentity (const juce::String& id, const juce::String& name);

    void setSharing (bool);            // salir en la lista y emitir la obra
    bool isSharing() const noexcept { return sharing; }
    void setListening (bool);          // ver la lista (y recibir avisos)
    bool isListening() const noexcept { return listening; }
    bool isConnected() const { return mqtt.isConnected(); }

    /** La obra actual (comprimida) y su título: se manda si ha cambiado, como mucho cada 2 s. */
    void updateScore (const juce::MemoryBlock& gz, const juce::String& title);

    /** El puntero (JSON corto): se manda si ha cambiado, como mucho cada 50 ms. */
    void updateGesture (const juce::String& json);
    /** Reproducción (JSON): se manda en seguida (retenido). */
    void updatePlayback (const juce::String& json);
    /** Quién me está mirando ahora (id → nombre). */
    const std::map<juce::String, Person>& watchers() const noexcept { return watchingMe; }

    /** Un mensaje para conectar directamente con otro (WebRTC: oferta, respuesta...). */
    void sendSignal (const juce::String& to, const juce::var& message);
    /** El título de lo que se está componiendo (sale en la lista). */
    void setTitle (const juce::String& title);

    void watch (const juce::String& id);
    void unwatch (const juce::String& id);

    /** Quien comparte acaba de hacer algo (ratón, teclado, una orden, tocar el teclado MIDI): se dice
        enseguida (como mucho cada 2,5 s), para que quien le mira pueda saltar a esta sesión si tiene
        varias abiertas (la misma cuenta en el PC y en el iPad, p. ej.). */
    void markActive();
    /** Las sesiones que comparte una persona (por su cuenta; o por su nombre, si no la dice), de la
        más reciente a la más antigua por lo último que hizo en cada una. */
    std::vector<Person> sessionsOf (const juce::String& account, const juce::String& name) const;

    const std::map<juce::String, Person>& people() const noexcept { return everyone; }
    const juce::String& myId() const noexcept { return me; }

    static constexpr const char* prefix = "msrs/v1/";

private:
    Mqtt mqtt;
    Mqtt::Options options;
    juce::String me, myName, myTitle;
public:
    juce::String myAccount, myDevice;     // la cuenta de Social de quien usa el programa, y este aparato
    void setAccount (const juce::String& account, const juce::String& device)
    {
        if (account == myAccount && device == myDevice) return;
        myAccount = account;
        myDevice = device;
        if (sharing && mqtt.isConnected()) publishPresence();
    }
private:
    bool sharing = false, listening = false;
    std::map<juce::String, Person> everyone;
    juce::StringArray watching;
    juce::MemoryBlock pendingScore, lastScore;
    bool scoreDirty = false;
    juce::uint32 lastScoreSent = 0, lastPresence = 0, listenSince = 0;
    juce::int64 sharingSince = 0, myActive = 0;
    juce::uint32 lastActiveSent = 0;
    juce::String pendingGesture, lastGesture;
    juce::uint32 lastGestureSent = 0, lastHeartbeat = 0;
    std::map<juce::String, Person> watchingMe;

    void heartbeat();                  // «te estoy mirando», a cada uno que miro

    void connectIfNeeded();
    void publishPresence();
    void timerCallback() override;
    void message (const juce::String& topic, const juce::MemoryBlock& payload);
};
} // namespace ss::net
