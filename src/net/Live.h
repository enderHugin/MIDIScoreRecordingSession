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
    Solo se emite si el usuario lo activa; mirar y recibir avisos no publica nada. */
class Live : private juce::Timer
{
public:
    struct Person
    {
        juce::String id, name, title;
        juce::int64 since = 0, seen = 0;   // ms
        bool sharing = false;
    };

    std::function<void()> onPeopleChanged;
    std::function<void (const Person&)> onArrived;                     // avisos (no los que ya estaban)
    std::function<void (const juce::String& id, const juce::MemoryBlock& gz)> onScore;
    std::function<void (bool connected)> onConnection;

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

    void watch (const juce::String& id);
    void unwatch (const juce::String& id);

    const std::map<juce::String, Person>& people() const noexcept { return everyone; }
    const juce::String& myId() const noexcept { return me; }

    static constexpr const char* prefix = "msrs/v1/";

private:
    Mqtt mqtt;
    Mqtt::Options options;
    juce::String me, myName, myTitle;
    bool sharing = false, listening = false;
    std::map<juce::String, Person> everyone;
    juce::StringArray watching;
    juce::MemoryBlock pendingScore, lastScore;
    bool scoreDirty = false;
    juce::uint32 lastScoreSent = 0, lastPresence = 0, listenSince = 0;
    juce::int64 sharingSince = 0;

    void connectIfNeeded();
    void publishPresence();
    void timerCallback() override;
    void message (const juce::String& topic, const juce::MemoryBlock& payload);
};
} // namespace ss::net
