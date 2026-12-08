// Mqtt.h
#pragma once
#include <juce_events/juce_events.h>
#include <functional>
#include <memory>

namespace ss::net
{
/** Cliente MQTT 3.1.1 mínimo (QoS 0, mensajes retenidos, último deseo), para hablar con un servidor
    público de mensajes. En el escritorio, por TCP en un hilo aparte; en la web, por WebSocket del
    navegador. Todo lo que se llama y todo lo que avisa va en el hilo de mensajes. Se reconecta solo. */
class Mqtt : private juce::Timer
{
public:
    struct Options
    {
        juce::String host = "broker.hivemq.com";
        int port = 1883;                                       // escritorio (TCP)
        juce::String webSocketUrl = "wss://broker.hivemq.com:8884/mqtt";  // web
        juce::String clientId;
        juce::String willTopic;                                // al cortarse sin despedirse
        juce::MemoryBlock willPayload;
        bool willRetain = true;
        int keepAliveSeconds = 30;
    };

    std::function<void()> onConnected;
    std::function<void (const juce::String& reason)> onDisconnected;
    std::function<void (const juce::String& topic, const juce::MemoryBlock& payload)> onMessage;

    Mqtt();
    ~Mqtt() override;

    void start (const Options&);
    void stop();                       // se despide (sin último deseo)
    bool isConnected() const noexcept { return connected; }
    bool isRunning() const noexcept { return running; }

    void subscribe (const juce::String& filter);
    void unsubscribe (const juce::String& filter);
    void publish (const juce::String& topic, const juce::MemoryBlock& payload, bool retain);

    // Para el puente con el navegador y el hilo de red
    void bytesArrived (const void* data, size_t size);
    void transportOpened();
    void transportClosed (const juce::String& reason);

    class Transport;

private:
    Options options;
    std::unique_ptr<Transport> transport;
    juce::MemoryBlock incoming;
    juce::StringArray subscriptions;
    bool connected = false, running = false;
    int nextPacketId = 1;
    juce::uint32 lastSent = 0, retryAt = 0;

    void open();
    void send (const juce::MemoryBlock& packet);
    void handlePacket (juce::uint8 type, const juce::uint8* body, size_t size);
    void sendSubscribe (const juce::String& filter, bool subscribe);
    void timerCallback() override;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Mqtt)
};
} // namespace ss::net
