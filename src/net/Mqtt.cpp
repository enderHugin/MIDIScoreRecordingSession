// Mqtt.cpp
#include "Mqtt.h"
#include <map>
#if JUCE_WASM
 #include <emscripten.h>
#endif

namespace ss::net
{
namespace
{
void putLength (juce::MemoryOutputStream& out, size_t n)
{
    do
    {
        auto b = (juce::uint8) (n % 128);
        n /= 128;
        if (n > 0) b |= 0x80;
        out.writeByte ((char) b);
    } while (n > 0);
}

void putString (juce::MemoryOutputStream& out, const juce::String& s)
{
    const auto n = s.getNumBytesAsUTF8();
    out.writeByte ((char) ((n >> 8) & 0xff));
    out.writeByte ((char) (n & 0xff));
    out.write (s.toRawUTF8(), n);
}

void putBytes (juce::MemoryOutputStream& out, const juce::MemoryBlock& b)
{
    out.writeByte ((char) ((b.getSize() >> 8) & 0xff));
    out.writeByte ((char) (b.getSize() & 0xff));
    out.write (b.getData(), b.getSize());
}

juce::MemoryBlock packet (juce::uint8 header, const juce::MemoryBlock& rest)
{
    juce::MemoryOutputStream out;
    out.writeByte ((char) header);
    putLength (out, rest.getSize());
    out.write (rest.getData(), rest.getSize());
    return out.getMemoryBlock();
}
} // namespace

//==============================================================================
class Mqtt::Transport
{
public:
    virtual ~Transport() = default;
    virtual void send (const juce::MemoryBlock&) = 0;
};

#if JUCE_WASM
namespace
{
std::map<int, Mqtt*>& sockets()
{
    static std::map<int, Mqtt*> s;
    return s;
}
int nextSocket = 1;
} // namespace

extern "C" EMSCRIPTEN_KEEPALIVE void scoresession_mqttOpen (int id)
{
    if (auto it = sockets().find (id); it != sockets().end()) it->second->transportOpened();
}
extern "C" EMSCRIPTEN_KEEPALIVE void scoresession_mqttData (int id, const void* data, int size)
{
    if (auto it = sockets().find (id); it != sockets().end()) it->second->bytesArrived (data, (size_t) size);
}
extern "C" EMSCRIPTEN_KEEPALIVE void scoresession_mqttClosed (int id)
{
    if (auto it = sockets().find (id); it != sockets().end()) it->second->transportClosed ("cerrado");
}

class WebSocketTransport final : public Mqtt::Transport
{
public:
    WebSocketTransport (Mqtt& owner, const juce::String& url) : id (nextSocket++)
    {
        sockets()[id] = &owner;
        EM_ASM ({ Module.mqttOpen ($0, UTF8ToString ($1)); }, id, url.toRawUTF8());
    }
    ~WebSocketTransport() override
    {
        sockets().erase (id);
        EM_ASM ({ Module.mqttClose ($0); }, id);
    }
    void send (const juce::MemoryBlock& b) override
    {
        EM_ASM ({ Module.mqttSend ($0, $1, $2); }, id, b.getData(), (int) b.getSize());
    }
private:
    int id;
};
#else
/** TCP en un hilo: lee y avisa al hilo de mensajes; escribe al momento (con un candado). */
class TcpTransport final : public Mqtt::Transport, private juce::Thread
{
public:
    TcpTransport (Mqtt& o, juce::String h, int p)
        : juce::Thread ("mqtt"), owner (&o), host (std::move (h)), port (p), alive (std::make_shared<bool> (true))
    {
        startThread();
    }
    ~TcpTransport() override
    {
        *alive = false;
        signalThreadShouldExit();
        socket.close();
        stopThread (3000);
    }
    void send (const juce::MemoryBlock& b) override
    {
        const juce::ScopedLock sl (writeLock);
        if (socket.isConnected())
            socket.write (b.getData(), (int) b.getSize());
    }
private:
    void run() override
    {
        auto flag = alive;
        auto* o = owner;
        if (! socket.connect (host, port, 8000))
        {
            juce::MessageManager::callAsync ([flag, o] { if (*flag) o->transportClosed ("sin conexión"); });
            return;
        }
        juce::MessageManager::callAsync ([flag, o] { if (*flag) o->transportOpened(); });
        juce::HeapBlock<char> buf (8192);
        while (! threadShouldExit())
        {
            const int ready = socket.waitUntilReady (true, 500);
            if (ready < 0) break;
            if (ready == 0) continue;
            const int n = socket.read (buf, 8192, false);
            if (n <= 0) break;
            juce::MemoryBlock chunk (buf, (size_t) n);
            juce::MessageManager::callAsync ([flag, o, chunk] { if (*flag) o->bytesArrived (chunk.getData(), chunk.getSize()); });
        }
        juce::MessageManager::callAsync ([flag, o] { if (*flag) o->transportClosed ("cortado"); });
    }
    Mqtt* owner;
    juce::String host;
    int port;
    std::shared_ptr<bool> alive;
    juce::StreamingSocket socket;
    juce::CriticalSection writeLock;
};
#endif

//==============================================================================
Mqtt::Mqtt() = default;

Mqtt::~Mqtt()
{
    stopTimer();
    transport.reset();
}

void Mqtt::start (const Options& o)
{
    options = o;
    running = true;
    open();
    startTimer (1000);
}

void Mqtt::stop()
{
    if (connected)
        send (packet (0xE0, {}));   // DISCONNECT: el servidor no publica el último deseo
    running = false;
    connected = false;
    stopTimer();
    transport.reset();
    incoming.reset();
}

void Mqtt::open()
{
    connected = false;
    incoming.reset();
    transport.reset();
   #if JUCE_WASM
    transport = std::make_unique<WebSocketTransport> (*this, options.webSocketUrl);
   #else
    transport = std::make_unique<TcpTransport> (*this, options.host, options.port);
   #endif
}

void Mqtt::send (const juce::MemoryBlock& p)
{
    if (transport != nullptr)
    {
        transport->send (p);
        lastSent = juce::Time::getMillisecondCounter();
    }
}

void Mqtt::transportOpened()
{
    // CONNECT
    juce::MemoryOutputStream v;
    putString (v, "MQTT");
    v.writeByte (4);                                   // 3.1.1
    juce::uint8 flags = 0x02;                          // sesión limpia
    if (options.willTopic.isNotEmpty())
        flags |= 0x04 | (options.willRetain ? 0x20 : 0);
    v.writeByte ((char) flags);
    v.writeByte ((char) ((options.keepAliveSeconds >> 8) & 0xff));
    v.writeByte ((char) (options.keepAliveSeconds & 0xff));
    putString (v, options.clientId);
    if (options.willTopic.isNotEmpty())
    {
        putString (v, options.willTopic);
        putBytes (v, options.willPayload);
    }
    send (packet (0x10, v.getMemoryBlock()));
}

void Mqtt::transportClosed (const juce::String& reason)
{
    // Se vuelve a intentar al rato (desde el temporizador: aquí puede estar hablando el propio transporte)
    connected = false;
    retryAt = juce::Time::getMillisecondCounter() + 5000;
    if (onDisconnected) onDisconnected (reason);
}

void Mqtt::bytesArrived (const void* data, size_t size)
{
    incoming.append (data, size);
    for (;;)
    {
        auto* p = static_cast<const juce::uint8*> (incoming.getData());
        const size_t n = incoming.getSize();
        if (n < 2) return;
        size_t len = 0, mult = 1, i = 1;
        for (;; ++i)
        {
            if (i >= n) return;            // falta la longitud entera
            len += (p[i] & 0x7f) * mult;
            mult *= 128;
            if ((p[i] & 0x80) == 0) break;
            if (i > 4) { transportClosed ("paquete roto"); return; }
        }
        const size_t start = i + 1;
        if (n < start + len) return;       // falta el resto del paquete
        const juce::uint8 type = p[0];
        juce::MemoryBlock body (p + start, len);
        incoming.removeSection (0, start + len);
        handlePacket (type, static_cast<const juce::uint8*> (body.getData()), body.getSize());
    }
}

void Mqtt::handlePacket (juce::uint8 type, const juce::uint8* body, size_t size)
{
    switch (type >> 4)
    {
        case 2: // CONNACK
            if (size >= 2 && body[1] == 0)
            {
                connected = true;
                for (auto& s : subscriptions)
                    sendSubscribe (s, true);
                if (onConnected) onConnected();
            }
            else
                transportClosed ("rechazado");
            break;
        case 3: // PUBLISH
        {
            if (size < 2) break;
            const size_t tl = ((size_t) body[0] << 8) | body[1];
            if (size < 2 + tl) break;
            const auto topic = juce::String::fromUTF8 ((const char*) body + 2, (int) tl);
            size_t at = 2 + tl;
            const int qos = (type >> 1) & 3;
            if (qos > 0) at += 2;          // no pedimos QoS > 0, pero por si acaso
            if (at > size) break;
            juce::MemoryBlock payload (body + at, size - at);
            if (onMessage) onMessage (topic, payload);
            break;
        }
        default: break;                    // SUBACK, UNSUBACK, PINGRESP
    }
}

void Mqtt::sendSubscribe (const juce::String& filter, bool subscribe)
{
    juce::MemoryOutputStream v;
    const int id = nextPacketId++;
    if (nextPacketId > 60000) nextPacketId = 1;
    v.writeByte ((char) ((id >> 8) & 0xff));
    v.writeByte ((char) (id & 0xff));
    putString (v, filter);
    if (subscribe) v.writeByte (0);      // QoS 0
    send (packet (subscribe ? 0x82 : 0xA2, v.getMemoryBlock()));
}

void Mqtt::subscribe (const juce::String& filter)
{
    if (subscriptions.contains (filter)) return;
    subscriptions.add (filter);
    if (connected) sendSubscribe (filter, true);
}

void Mqtt::unsubscribe (const juce::String& filter)
{
    if (! subscriptions.contains (filter)) return;
    subscriptions.removeString (filter);
    if (connected) sendSubscribe (filter, false);
}

void Mqtt::publish (const juce::String& topic, const juce::MemoryBlock& payload, bool retain)
{
    if (! connected) return;
    juce::MemoryOutputStream v;
    putString (v, topic);
    v.write (payload.getData(), payload.getSize());
    send (packet ((juce::uint8) (0x30 | (retain ? 1 : 0)), v.getMemoryBlock()));
}

void Mqtt::timerCallback()
{
    if (! running) return;
    const auto now = juce::Time::getMillisecondCounter();
    if (! connected && retryAt != 0 && now >= retryAt)
    {
        retryAt = 0;
        open();
        return;
    }
    // Un ping antes de que el servidor nos dé por perdidos
    if (connected && now - lastSent > (juce::uint32) options.keepAliveSeconds * 500)
        send (packet (0xC0, {}));
}
} // namespace ss::net
