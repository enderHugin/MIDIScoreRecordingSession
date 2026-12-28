// Chromecast.cpp
#include "Chromecast.h"
#include "CastServer.h"

#if JUCE_WASM
namespace ss::cast
{
std::vector<Chromecast> findChromecasts (int) { return {}; }
void castTo (const Chromecast&, const juce::String&, const juce::String&) {}
void stopCasting (bool) {}
juce::String castingTo() { return {}; }
juce::String castStatus() { return {}; }
bool castPlaying() { return false; }
} // namespace ss::cast
#else

#include <mbedtls/ctr_drbg.h>
#include <mbedtls/entropy.h>
#include <mbedtls/net_sockets.h>
#include <mbedtls/ssl.h>
#include <psa/crypto.h>
#include <cstring>
#include <map>
#include <memory>
#include <mutex>

namespace ss::cast
{
namespace
{
juce::String u8 (const char* s) { return juce::String::fromUTF8 (s); }

//==============================================================================
// Buscar en la wifi (mDNS): «¿quién es _googlecast._tcp.local?»
void writeName (juce::MemoryOutputStream& out, const juce::String& name)
{
    for (auto& label : juce::StringArray::fromTokens (name, ".", {}))
    {
        if (label.isEmpty()) continue;
        out.writeByte ((char) label.getNumBytesAsUTF8());
        out.write (label.toRawUTF8(), label.getNumBytesAsUTF8());
    }
    out.writeByte (0);
}

juce::MemoryBlock mdnsQuery (bool unicastAnswer)
{
    juce::MemoryOutputStream out;
    const unsigned char header[12] = { 0, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0 };
    out.write (header, sizeof (header));
    writeName (out, "_googlecast._tcp.local");
    out.writeShortBigEndian (12);                                     // PTR
    out.writeShortBigEndian ((short) (unicastAnswer ? 0x8001 : 0x0001)); // IN (y «contéstame a mí»)
    return out.getMemoryBlock();
}

int be16 (const juce::uint8* d) { return (d[0] << 8) | d[1]; }

/** Un nombre (con sus saltos de compresión). pos queda detrás del nombre. */
bool readName (const juce::uint8* d, int size, int& pos, juce::String& name)
{
    juce::StringArray labels;
    int p = pos, jumps = 0;
    bool jumped = false;
    for (;;)
    {
        if (p < 0 || p >= size) return false;
        const int len = d[p];
        if (len == 0)
        {
            if (! jumped) pos = p + 1;
            break;
        }
        if ((len & 0xc0) == 0xc0)
        {
            if (p + 1 >= size || ++jumps > 32) return false;
            if (! jumped) pos = p + 2;
            jumped = true;
            p = ((len & 0x3f) << 8) | d[p + 1];
            continue;
        }
        if (p + 1 + len > size) return false;
        labels.add (juce::String::fromUTF8 ((const char*) d + p + 1, len));
        p += 1 + len;
    }
    name = labels.joinIntoString (".");
    return true;
}

struct Seen
{
    juce::String instance, name, model, id, target, sender;
    int port = 0;
};

void parseMdns (const juce::uint8* d, int size, const juce::String& sender, std::vector<Seen>& seen,
                std::map<juce::String, juce::String>& addressOf)
{
    if (size < 12 || (d[2] & 0x80) == 0) return; // solo respuestas
    const int qd = be16 (d + 4), records = be16 (d + 6) + be16 (d + 8) + be16 (d + 10);
    int pos = 12;
    for (int i = 0; i < qd; ++i)
    {
        juce::String n;
        if (! readName (d, size, pos, n)) return;
        pos += 4;
    }
    auto entry = [&seen, &sender] (const juce::String& instance) -> Seen&
    {
        for (auto& s : seen)
            if (s.instance.equalsIgnoreCase (instance)) return s;
        seen.push_back ({});
        seen.back().instance = instance;
        seen.back().sender = sender;
        return seen.back();
    };
    for (int i = 0; i < records; ++i)
    {
        juce::String owner;
        if (! readName (d, size, pos, owner) || pos + 10 > size) return;
        const int type = be16 (d + pos), length = be16 (d + pos + 8);
        pos += 10;
        if (pos + length > size) return;
        const int at = pos;
        const bool cast = owner.containsIgnoreCase ("_googlecast._tcp");
        if (type == 12 && cast)
        {
            int p = at;
            juce::String instance;
            if (readName (d, size, p, instance)) entry (instance);
        }
        else if (type == 16 && cast)
        {
            auto& s = entry (owner);
            for (int p = at; p < at + length;)
            {
                const int len = d[p];
                if (p + 1 + len > at + length) break;
                const auto kv = juce::String::fromUTF8 ((const char*) d + p + 1, len);
                const auto key = kv.upToFirstOccurrenceOf ("=", false, false);
                const auto value = kv.fromFirstOccurrenceOf ("=", false, false);
                if (key == "fn") s.name = value;
                else if (key == "md") s.model = value;
                else if (key == "id") s.id = value;
                p += 1 + len;
            }
        }
        else if (type == 33 && cast && length >= 6)
        {
            auto& s = entry (owner);
            s.port = be16 (d + at + 4);
            int p = at + 6;
            readName (d, size, p, s.target);
        }
        else if (type == 1 && length == 4)
        {
            addressOf[owner.toLowerCase()] = juce::String (d[at]) + "." + juce::String (d[at + 1]) + "."
                                           + juce::String (d[at + 2]) + "." + juce::String (d[at + 3]);
        }
        pos = at + length;
    }
}

//==============================================================================
// Los mensajes del Chromecast: protobuf (CastMessage), cada uno con su longitud delante
void varint (juce::MemoryOutputStream& out, juce::uint64 v)
{
    while (v >= 0x80)
    {
        out.writeByte ((char) ((v & 0x7f) | 0x80));
        v >>= 7;
    }
    out.writeByte ((char) v);
}

void textField (juce::MemoryOutputStream& out, int number, const juce::String& text)
{
    varint (out, (juce::uint64) ((number << 3) | 2));
    varint (out, (juce::uint64) text.getNumBytesAsUTF8());
    out.write (text.toRawUTF8(), text.getNumBytesAsUTF8());
}

juce::MemoryBlock castMessage (const juce::String& from, const juce::String& to, const juce::String& ns, const juce::String& json)
{
    juce::MemoryOutputStream body;
    varint (body, 1 << 3); varint (body, 0);      // protocol_version = CASTV2_1_0
    textField (body, 2, from);
    textField (body, 3, to);
    textField (body, 4, ns);
    varint (body, 5 << 3); varint (body, 0);      // payload_type = STRING
    textField (body, 6, json);
    juce::MemoryOutputStream framed;
    framed.writeIntBigEndian ((int) body.getDataSize());
    framed.write (body.getData(), body.getDataSize());
    return framed.getMemoryBlock();
}

struct Incoming
{
    juce::String from, to, ns, json;
};

bool readVarint (const juce::uint8* d, size_t size, size_t& pos, juce::uint64& v)
{
    v = 0;
    for (int shift = 0; shift < 64; shift += 7)
    {
        if (pos >= size) return false;
        const auto b = d[pos++];
        v |= (juce::uint64) (b & 0x7f) << shift;
        if ((b & 0x80) == 0) return true;
    }
    return false;
}

bool parseCastMessage (const juce::uint8* d, size_t size, Incoming& m)
{
    size_t pos = 0;
    while (pos < size)
    {
        juce::uint64 key = 0, v = 0;
        if (! readVarint (d, size, pos, key)) return false;
        const int number = (int) (key >> 3), wire = (int) (key & 7);
        if (wire == 0)
        {
            if (! readVarint (d, size, pos, v)) return false;
        }
        else if (wire == 2)
        {
            if (! readVarint (d, size, pos, v) || pos + v > size) return false;
            const auto text = juce::String::fromUTF8 ((const char*) d + pos, (int) v);
            if (number == 2) m.from = text;
            else if (number == 3) m.to = text;
            else if (number == 4) m.ns = text;
            else if (number == 6) m.json = text;
            pos += (size_t) v;
        }
        else
            return false;
    }
    return true;
}

const char* const nsConnection = "urn:x-cast:com.google.cast.tp.connection";
const char* const nsHeartbeat  = "urn:x-cast:com.google.cast.tp.heartbeat";
const char* const nsReceiver   = "urn:x-cast:com.google.cast.receiver";
const char* const nsMedia      = "urn:x-cast:com.google.cast.media";
const char* const defaultMediaReceiver = "CC1AD845"; // el receptor genérico de Google (no hay que darlo de alta)

//==============================================================================
/** Una conexión con un Chromecast: abre el receptor, le da el MP3 y le pregunta por dónde va. */
class Session : public juce::Thread
{
public:
    Session (Chromecast d, juce::String u, juce::String t)
        : juce::Thread ("chromecast"), device (std::move (d)), url (std::move (u)), title (std::move (t)) {}
    ~Session() override { stopThread (5000); }

    juce::String status()
    {
        const std::lock_guard<std::mutex> g (lock);
        return statusText;
    }
    const Chromecast device;
    std::atomic<bool> playing { false };

private:
    const juce::String url, title;
    std::mutex lock;
    juce::String statusText;
    mbedtls_net_context net;
    mbedtls_ssl_context ssl;
    mbedtls_ssl_config conf;
    mbedtls_entropy_context entropy;
    mbedtls_ctr_drbg_context drbg;
    std::vector<juce::uint8> pending;
    juce::String transportId, sessionId;
    int mediaSessionId = -1, requestId = 1;
    bool transportConnected = false, loaded = false, failed = false;

    void say (const juce::String& s)
    {
        const std::lock_guard<std::mutex> g (lock);
        statusText = s;
    }

    bool send (const juce::String& to, const char* ns, const juce::var& payload)
    {
        const auto block = castMessage ("sender-0", to, ns, juce::JSON::toString (payload, true));
        auto* p = (const unsigned char*) block.getData();
        size_t left = block.getSize();
        while (left > 0)
        {
            const int n = mbedtls_ssl_write (&ssl, p, left);
            if (n == MBEDTLS_ERR_SSL_WANT_READ || n == MBEDTLS_ERR_SSL_WANT_WRITE) continue;
            if (n <= 0) return false;
            p += n;
            left -= (size_t) n;
        }
        return true;
    }

    static juce::var object (std::initializer_list<std::pair<const char*, juce::var>> props)
    {
        auto* o = new juce::DynamicObject();
        for (auto& [k, v] : props) o->setProperty (k, v);
        return juce::var (o);
    }

    void run() override
    {
        mbedtls_net_init (&net);
        mbedtls_ssl_init (&ssl);
        mbedtls_ssl_config_init (&conf);
        mbedtls_entropy_init (&entropy);
        mbedtls_ctr_drbg_init (&drbg);
        talk();
        mbedtls_ssl_close_notify (&ssl);
        mbedtls_net_free (&net);
        mbedtls_ssl_free (&ssl);
        mbedtls_ssl_config_free (&conf);
        mbedtls_ctr_drbg_free (&drbg);
        mbedtls_entropy_free (&entropy);
        playing = false;
    }

    void talk()
    {
        const auto who = device.name.isNotEmpty() ? device.name : device.host;
        say (u8 ("Conectando con ") + who + "...");
        psa_crypto_init();
        const char* personal = "msrs-chromecast";
        if (mbedtls_ctr_drbg_seed (&drbg, mbedtls_entropy_func, &entropy, (const unsigned char*) personal, strlen (personal)) != 0
            || mbedtls_net_connect (&net, device.host.toRawUTF8(), juce::String (device.port).toRawUTF8(), MBEDTLS_NET_PROTO_TCP) != 0)
        {
            say (u8 ("No se pudo conectar con ") + who + u8 (" (¿está encendido y en la misma wifi?)."));
            return;
        }
        mbedtls_ssl_config_defaults (&conf, MBEDTLS_SSL_IS_CLIENT, MBEDTLS_SSL_TRANSPORT_STREAM, MBEDTLS_SSL_PRESET_DEFAULT);
        // Su certificado es suyo (no de una autoridad): como Chrome con los Chromecast, no se comprueba
        mbedtls_ssl_conf_authmode (&conf, MBEDTLS_SSL_VERIFY_NONE);
        mbedtls_ssl_conf_rng (&conf, mbedtls_ctr_drbg_random, &drbg);
        mbedtls_ssl_conf_max_tls_version (&conf, MBEDTLS_SSL_VERSION_TLS1_2);
        mbedtls_ssl_conf_read_timeout (&conf, 8000);
        if (mbedtls_ssl_setup (&ssl, &conf) != 0)
        {
            say (u8 ("No se pudo preparar la conexión segura."));
            return;
        }
        mbedtls_ssl_set_bio (&ssl, &net, mbedtls_net_send, nullptr, mbedtls_net_recv_timeout);
        for (;;)
        {
            const int r = mbedtls_ssl_handshake (&ssl);
            if (r == 0) break;
            if (r == MBEDTLS_ERR_SSL_WANT_READ || r == MBEDTLS_ERR_SSL_WANT_WRITE) continue;
            say (u8 ("El Chromecast no aceptó la conexión (") + juce::String (r) + ").");
            return;
        }
        mbedtls_ssl_conf_read_timeout (&conf, 250); // a partir de aquí, se mira cada poco si hay que parar

        // Conectar con él y abrir el receptor genérico
        send ("receiver-0", nsConnection, object ({ { "type", "CONNECT" } }));
        send ("receiver-0", nsReceiver, object ({ { "type", "LAUNCH" }, { "appId", defaultMediaReceiver }, { "requestId", requestId++ } }));
        say (u8 ("Abriendo el receptor en ") + who + "...");

        auto lastPing = juce::Time::getMillisecondCounter(), lastStatus = lastPing, lastHeard = lastPing;
        unsigned char buffer[4096];
        while (! threadShouldExit() && ! failed)
        {
            const int n = mbedtls_ssl_read (&ssl, buffer, sizeof (buffer));
            const auto now = juce::Time::getMillisecondCounter();
            if (n > 0)
            {
                lastHeard = now;
                pending.insert (pending.end(), buffer, buffer + n);
                while (pending.size() >= 4)
                {
                    const size_t len = ((size_t) pending[0] << 24) | ((size_t) pending[1] << 16) | ((size_t) pending[2] << 8) | pending[3];
                    if (len > 1 << 20) { failed = true; break; }
                    if (pending.size() < 4 + len) break;
                    Incoming m;
                    if (parseCastMessage (pending.data() + 4, len, m))
                        handle (m);
                    pending.erase (pending.begin(), pending.begin() + (std::ptrdiff_t) (4 + len));
                }
            }
            else if (n != MBEDTLS_ERR_SSL_TIMEOUT && n != MBEDTLS_ERR_SSL_WANT_READ && n != MBEDTLS_ERR_SSL_WANT_WRITE)
            {
                say (who + u8 (" ha cerrado la conexión."));
                return;
            }
            // Que sepa que seguimos aquí; y, sonando, por dónde va (para el retraso)
            if (now - lastPing > 5000)
            {
                lastPing = now;
                send ("receiver-0", nsHeartbeat, object ({ { "type", "PING" } }));
            }
            if (mediaSessionId >= 0 && now - lastStatus > 2000)
            {
                lastStatus = now;
                send (transportId, nsMedia, object ({ { "type", "GET_STATUS" }, { "requestId", requestId++ }, { "mediaSessionId", mediaSessionId } }));
            }
            if (now - lastHeard > 20000)
            {
                say (who + u8 (" ha dejado de contestar."));
                return;
            }
        }
        // Al parar: que la tele cierre el receptor (vuelve a su pantalla de siempre)
        if (! failed && sessionId.isNotEmpty())
            send ("receiver-0", nsReceiver, object ({ { "type", "STOP" }, { "sessionId", sessionId }, { "requestId", requestId++ } }));
        if (transportConnected)
            send (transportId, nsConnection, object ({ { "type", "CLOSE" } }));
        send ("receiver-0", nsConnection, object ({ { "type", "CLOSE" } }));
        if (! failed) say (u8 ("Parado."));
    }

    void handle (const Incoming& m)
    {
        const auto json = juce::JSON::parse (m.json);
        const auto type = json.getProperty ("type", {}).toString();
        const auto who = device.name.isNotEmpty() ? device.name : device.host;
        if (type == "PING")
        {
            send (m.from, nsHeartbeat, object ({ { "type", "PONG" } }));
            return;
        }
        if (type == "RECEIVER_STATUS")
        {
            const auto* apps = json.getProperty ("status", {}).getProperty ("applications", {}).getArray();
            juce::var app;
            if (apps != nullptr)
                for (auto& a : *apps)
                    if (a.getProperty ("appId", {}).toString() == defaultMediaReceiver)
                        app = a;
            if (app.isVoid())
            {
                // Ya sonaba y la tele ha pasado a otra cosa (otro la ha usado, o se apagó el receptor)
                if (loaded)
                {
                    say (who + u8 (" ha dejado de reproducir lo nuestro."));
                    failed = true;
                }
                return;
            }
            transportId = app.getProperty ("transportId", {}).toString();
            sessionId = app.getProperty ("sessionId", {}).toString();
            if (! transportConnected && transportId.isNotEmpty())
            {
                transportConnected = true;
                send (transportId, nsConnection, object ({ { "type", "CONNECT" } }));
                auto metadata = object ({ { "metadataType", 3 }, { "title", title }, { "artist", "MIDI Score Recording Session" } });
                auto media = object ({ { "contentId", url }, { "contentType", "audio/mpeg" }, { "streamType", "LIVE" }, { "metadata", metadata } });
                send (transportId, nsMedia, object ({ { "type", "LOAD" }, { "requestId", requestId++ }, { "sessionId", sessionId },
                                                      { "media", media }, { "autoplay", true }, { "currentTime", 0 } }));
                loaded = true;
                say (u8 ("Mandando el sonido a ") + who + "...");
            }
            return;
        }
        if (type == "MEDIA_STATUS")
        {
            const auto* list = json.getProperty ("status", {}).getArray();
            if (list == nullptr || list->isEmpty()) return;
            const auto& st = list->getReference (0);
            if (st.hasProperty ("mediaSessionId")) mediaSessionId = (int) st.getProperty ("mediaSessionId", -1);
            const auto state = st.getProperty ("playerState", {}).toString();
            if (state == "PLAYING")
            {
                if (! playing) say (u8 ("Sonando en ") + who + ".");
                playing = true;
                const double t = (double) st.getProperty ("currentTime", 0.0);
                if (t > 0.0) receiverPosition (t);
            }
            else if (state == "BUFFERING")
                say (who + u8 (": cargando el sonido..."));
            else if (state == "IDLE" && st.getProperty ("idleReason", {}).toString() == "ERROR")
            {
                say (who + u8 (" no pudo reproducir el sonido (¿el cortafuegos de Windows no le deja entrar? Permítelo en redes privadas)."));
                playing = false;
            }
            return;
        }
        if (type == "LOAD_FAILED" || type == "LAUNCH_ERROR" || type == "INVALID_REQUEST" || type == "LOAD_CANCELLED")
        {
            say (who + u8 (" no aceptó el sonido (") + type + json.getProperty ("reason", {}).toString().quoted() + ").");
            failed = true;
            return;
        }
        if (type == "CLOSE" && m.from == transportId)
        {
            say (who + u8 (" ha cerrado el receptor."));
            failed = true;
        }
    }
};

std::mutex sessionLock;
std::unique_ptr<Session> session;
} // namespace

//==============================================================================
std::vector<Chromecast> findChromecasts (int timeoutMs)
{
    std::vector<Seen> seen;
    std::map<juce::String, juce::String> addressOf;
    // Dos oídos: un puerto cualquiera (contestan directamente a quien pregunta desde él) y el 5353 del
    // grupo (por si contestan a todos)
    juce::DatagramSocket direct (false);
    direct.bindToPort (0);
    juce::DatagramSocket group (false);
    group.setEnablePortReuse (true);
    const bool inGroup = group.bindToPort (5353) && group.joinMulticast ("224.0.0.251");
    const auto unicastQuery = mdnsQuery (true), groupQuery = mdnsQuery (false);
    const auto until = juce::Time::getMillisecondCounter() + (juce::uint32) juce::jmax (500, timeoutMs);
    juce::uint32 nextAsk = 0;
    int asked = 0;
    juce::HeapBlock<char> buffer (9000);
    while (juce::Time::getMillisecondCounter() < until)
    {
        if (asked < 3 && juce::Time::getMillisecondCounter() >= nextAsk)
        {
            direct.write ("224.0.0.251", 5353, unicastQuery.getData(), (int) unicastQuery.getSize());
            if (inGroup) group.write ("224.0.0.251", 5353, groupQuery.getData(), (int) groupQuery.getSize());
            ++asked;
            nextAsk = juce::Time::getMillisecondCounter() + 800;
        }
        for (auto* s : { &direct, &group })
        {
            if (s == &group && ! inGroup) continue;
            if (s->waitUntilReady (true, 60) != 1) continue;
            juce::String from;
            int fromPort = 0;
            const int n = s->read (buffer, 9000, false, from, fromPort);
            if (n > 0) parseMdns ((const juce::uint8*) buffer.get(), n, from, seen, addressOf);
        }
    }
    std::vector<Chromecast> out;
    for (auto& s : seen)
    {
        Chromecast c;
        c.name = s.name.isNotEmpty() ? s.name : s.instance.upToFirstOccurrenceOf (".", false, false);
        c.model = s.model;
        c.host = addressOf.count (s.target.toLowerCase()) > 0 ? addressOf[s.target.toLowerCase()] : s.sender;
        c.port = s.port > 0 ? s.port : 8009;
        if (c.host.isEmpty()) continue;
        bool dup = false;
        for (auto& o : out)
            dup = dup || (o.host == c.host && o.port == c.port);
        if (! dup) out.push_back (c);
    }
    return out;
}

void castTo (const Chromecast& device, const juce::String& url, const juce::String& title)
{
    const std::lock_guard<std::mutex> g (sessionLock);
    // el de antes, si había, se para (y su tele cierra el receptor)
    if (session != nullptr) juce::Thread::launch ([old = std::shared_ptr<Session> (std::move (session))]() mutable { old.reset(); });
    session = std::make_unique<Session> (device, url, title);
    session->startThread();
}

void stopCasting (bool wait)
{
    const std::lock_guard<std::mutex> g (sessionLock);
    if (session == nullptr) return;
    if (wait) session->stopThread (5000);
    else      session->signalThreadShouldExit(); // (cierra el receptor y acaba, a su ritmo)
}

juce::String castingTo()
{
    const std::lock_guard<std::mutex> g (sessionLock);
    return session != nullptr && session->isThreadRunning() ? session->device.name : juce::String();
}

juce::String castStatus()
{
    const std::lock_guard<std::mutex> g (sessionLock);
    return session != nullptr ? session->status() : juce::String();
}

bool castPlaying()
{
    const std::lock_guard<std::mutex> g (sessionLock);
    return session != nullptr && session->isThreadRunning() && session->playing.load();
}
} // namespace ss::cast
#endif
