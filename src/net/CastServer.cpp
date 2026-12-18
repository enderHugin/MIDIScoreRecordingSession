// CastServer.cpp
#include "CastServer.h"
#include <juce_audio_basics/juce_audio_basics.h>
#include <atomic>
#include <deque>
#include <memory>
#include <mutex>

#if ! JUCE_WASM
extern "C"
{
#include <layer3.h>
}
#endif

namespace ss::cast
{
namespace
{
// ---------------------------------------------------------------- lo que sale por el master
/** Cola de un escritor (el hilo de audio) y un lector (el codificador): estéreo de 16 bits. */
struct Fifo
{
    static constexpr int capacity = 48000 * 3; // 3 s
    juce::AbstractFifo fifo { capacity };
    std::vector<juce::int16> data = std::vector<juce::int16> ((size_t) capacity * 2);
    int write (const juce::int16* src, int frames)
    {
        int s1, n1, s2, n2;
        fifo.prepareToWrite (frames, s1, n1, s2, n2);
        if (n1 > 0) std::copy (src, src + n1 * 2, data.begin() + s1 * 2);
        if (n2 > 0) std::copy (src + n1 * 2, src + (n1 + n2) * 2, data.begin() + s2 * 2);
        fifo.finishedWrite (n1 + n2);
        return n1 + n2;
    }
    int read (juce::int16* dest, int frames)
    {
        int s1, n1, s2, n2;
        fifo.prepareToRead (frames, s1, n1, s2, n2);
        if (dest != nullptr)
        {
            if (n1 > 0) std::copy (data.begin() + s1 * 2, data.begin() + (s1 + n1) * 2, dest);
            if (n2 > 0) std::copy (data.begin() + s2 * 2, data.begin() + (s2 + n2) * 2, dest + n1 * 2);
        }
        fifo.finishedRead (n1 + n2);
        return n1 + n2;
    }
};

Fifo fifo;
std::atomic<bool> capturing { false }, alsoHere { false };
std::atomic<int> listening { 0 };
std::atomic<int> castRate { 48000 };
std::atomic<juce::int64> capturedFrames { 0 }; // las que han entrado en la cola desde que se empezó
double capPos = 0.0;
float capLast[2] {};

inline juce::int16 toInt16 (float v) { return (juce::int16) juce::jlimit (-32767, 32767, (int) std::lround (v * 32767.0f)); }

juce::String escapeXml (const juce::String& s)
{
    return s.replace ("&", "&amp;").replace ("<", "&lt;").replace (">", "&gt;").replace ("\"", "&quot;").replace ("'", "&apos;");
}

/** Las direcciones IPv4 de este PC, la de casa primero (192.168, luego 10., 172.16-31, el resto). */
juce::StringArray localAddresses()
{
    juce::StringArray a, b, c, d;
    for (auto& ip : juce::IPAddress::getAllAddresses (false))
    {
        const auto s = ip.toString();
        if (s.startsWith ("127.") || s.startsWith ("169.254.") || s == "0.0.0.0") continue;
        // (Windows también da las de multidifusión, 224.0.0.0-239.255.255.255: no son de este PC)
        if (const int first = s.upToFirstOccurrenceOf (".", false, false).getIntValue(); first >= 224 && first <= 239) continue;
        if (s.startsWith ("192.168.")) a.add (s);
        else if (s.startsWith ("10.")) b.add (s);
        else if (s.startsWith ("172.")) c.add (s);
        else d.add (s);
    }
    a.addArray (b); a.addArray (c); a.addArray (d);
    return a;
}

/** De las de este PC, la que está en la misma red que «remote» (mismos tres primeros números). */
juce::String addressFacing (const juce::String& remote)
{
    const auto all = localAddresses();
    const auto prefix = remote.upToLastOccurrenceOf (".", true, false);
    for (auto& s : all)
        if (prefix.isNotEmpty() && s.startsWith (prefix)) return s;
    return all.isEmpty() ? juce::String ("127.0.0.1") : all[0];
}
} // namespace

void capture (const float* const* outputs, int numOutputs, int numSamples, double deviceRate)
{
    if (! capturing.load() || numOutputs <= 0 || deviceRate <= 0 || outputs[0] == nullptr) return;
    const float* l = outputs[0];
    const float* r = numOutputs > 1 && outputs[1] != nullptr ? outputs[1] : outputs[0];
    const double step = deviceRate / castRate.load();
    juce::int16 out[2 * 512];
    int n = 0;
    juce::int64 written = 0;
    while (capPos < numSamples - 1)
    {
        const int i = (int) std::floor (capPos);
        const float f = (float) (capPos - i);
        const float l0 = i < 0 ? capLast[0] : l[i], r0 = i < 0 ? capLast[1] : r[i];
        out[n * 2] = toInt16 (l0 + (l[i + 1] - l0) * f);
        out[n * 2 + 1] = toInt16 (r0 + (r[i + 1] - r0) * f);
        if (++n == 512) { fifo.write (out, n); written += n; n = 0; }
        capPos += step;
    }
    if (n > 0) { fifo.write (out, n); written += n; }
    capPos -= numSamples;
    capLast[0] = l[numSamples - 1];
    capLast[1] = r[numSamples - 1];
    capturedFrames += written;
}

bool silenceLocal()
{
    return capturing.load() && listening.load() > 0 && ! alsoHere.load();
}

void setAlsoLocal (bool on) { alsoHere = on; }
bool alsoLocal() { return alsoHere.load(); }
juce::StringArray addresses() { return localAddresses(); }

#if JUCE_WASM
bool start (juce::String& error)
{
    error = juce::String::fromUTF8 ("En la web, la tele se elige en el propio Chrome: menú ⋮ › Enviar… › Enviar pestaña.");
    return false;
}
void stop() {}
bool isRunning() { return false; }
int port() { return 0; }
juce::String pageUrl() { return {}; }
juce::String streamUrl (const juce::String&) { return {}; }
int listeners() { return 0; }
double measuredDelay() { return -1.0; }
void receiverPosition (double) {}
void setTitle (const juce::String&) {}
std::vector<Renderer> findRenderers (int) { return {}; }
bool playOn (const Renderer&, juce::String& error) { error = "No disponible en la web."; return false; }
bool stopOn (const Renderer&, juce::String&) { return false; }
#else
namespace
{
/** Quien escucha el MP3: le llegan los trozos que va sacando el codificador. */
struct Hearer
{
    std::mutex m;
    std::deque<juce::MemoryBlock> chunks;
    juce::WaitableEvent ready;
    juce::int64 startFrame = -1;   // la primera muestra que le llegó (para medir el retraso)
    juce::uint32 since = 0;        // cuándo empezó a escuchar
    std::atomic<bool> closed { false };
};

class Server;
Server* server = nullptr;
std::mutex serverLock;

juce::String page (const juce::String& title, const juce::StringArray& hosts, int port);

class Server : private juce::Thread
{
public:
    Server() : juce::Thread ("cast-servidor") {}
    ~Server() override
    {
        stopAll();
    }

    bool open (juce::String& error)
    {
        for (int p = 8790; p < 8800; ++p)
            if (listener.createListener (p, {}))
            {
                portNumber = p;
                break;
            }
        if (portNumber == 0)
        {
            error = juce::String::fromUTF8 ("No se pudo abrir ningún puerto (8790 a 8799) para la tele.");
            return false;
        }
        encoder = std::make_unique<Encoder> (*this);
        if (! encoder->begin (error))
        {
            listener.close();
            return false;
        }
        startThread();
        return true;
    }

    void stopAll()
    {
        signalThreadShouldExit();
        listener.close();
        stopThread (3000);
        if (encoder != nullptr) encoder->end();
        {
            const std::lock_guard<std::mutex> g (listenersLock);
            for (auto& l : active) { l->closed = true; l->ready.signal(); }
        }
        const juce::ScopedLock sl (clientsLock);
        for (auto* c : clients) c->signalThreadShouldExit();
        for (auto* c : clients) c->stopThread (3000);
        clients.clear();
    }

    int portNumber = 0;
    juce::String title { "MIDI Score Recording Session" };
    std::atomic<double> delay { -1.0 };
    std::vector<double> delays;
    std::mutex delaysLock;

    int numListeners()
    {
        const std::lock_guard<std::mutex> g (listenersLock);
        return (int) active.size();
    }

    void reportPosition (double receiverSeconds)
    {
        // El último que empezó a escuchar es la tele de Chromecast (la que pregunta por su posición)
        std::shared_ptr<Hearer> l;
        {
            const std::lock_guard<std::mutex> g (listenersLock);
            for (auto& a : active)
                if (l == nullptr || a->since > l->since) l = a;
        }
        if (l == nullptr || l->startFrame < 0 || receiverSeconds <= 0.0) return;
        const double played = l->startFrame / (double) castRate.load() + receiverSeconds;
        const double now = capturedFrames.load() / (double) castRate.load();
        const double d = now - played;
        if (d < 0.0 || d > 30.0) return;
        const std::lock_guard<std::mutex> g (delaysLock);
        delays.push_back (d);
        if (delays.size() > 7) delays.erase (delays.begin());
        auto sorted = delays;
        std::sort (sorted.begin(), sorted.end());
        delay = sorted[sorted.size() / 2];
    }

private:
    // ------------------------------------------------ el codificador (MP3 en directo)
    class Encoder : public juce::Thread
    {
    public:
        explicit Encoder (Server& s) : juce::Thread ("cast-mp3"), owner (s) {}
        bool begin (juce::String& error)
        {
            shine_config_t config;
            shine_set_config_mpeg_defaults (&config.mpeg);
            config.wave.channels = PCM_STEREO;
            config.wave.samplerate = castRate.load();
            config.mpeg.mode = STEREO;
            config.mpeg.bitr = 160;
            if (shine_check_config (config.wave.samplerate, config.mpeg.bitr) < 0 || (shine = shine_initialise (&config)) == nullptr)
            {
                error = "No se pudo preparar el MP3 para la tele.";
                return false;
            }
            perPass = shine_samples_per_pass (shine);
            fifo.fifo.reset();
            consumed = capturedFrames.load();
            capturing = true;
            startThread();
            return true;
        }
        void end()
        {
            capturing = false;
            stopThread (2000);
            if (shine != nullptr) { shine_close (shine); shine = nullptr; }
        }
        void run() override
        {
            std::vector<juce::int16> inter ((size_t) perPass * 2), left ((size_t) perPass), right ((size_t) perPass);
            while (! threadShouldExit())
            {
                if (fifo.fifo.getNumReady() < perPass)
                {
                    wait (5);
                    continue;
                }
                fifo.read (inter.data(), perPass);
                const juce::int64 start = consumed;
                consumed += perPass;
                if (owner.numListeners() == 0)
                    continue; // nadie escucha: se tira (y la cola no se llena)
                for (int i = 0; i < perPass; ++i)
                {
                    left[(size_t) i] = inter[(size_t) i * 2];
                    right[(size_t) i] = inter[(size_t) i * 2 + 1];
                }
                int16_t* channels[2] = { left.data(), right.data() };
                int written = 0;
                auto* data = shine_encode_buffer (shine, channels, &written);
                if (written > 0)
                    owner.broadcast (juce::MemoryBlock (data, (size_t) written), start);
            }
        }
    private:
        Server& owner;
        shine_t shine = nullptr;
        int perPass = 1152;
        juce::int64 consumed = 0;
    };
    std::unique_ptr<Encoder> encoder;

    std::mutex listenersLock;
    std::vector<std::shared_ptr<Hearer>> active;

    void broadcast (const juce::MemoryBlock& chunk, juce::int64 startFrame)
    {
        const std::lock_guard<std::mutex> g (listenersLock);
        for (auto& l : active)
        {
            {
                const std::lock_guard<std::mutex> lg (l->m);
                if (l->startFrame < 0) l->startFrame = startFrame;
                l->chunks.push_back (chunk);
                while (l->chunks.size() > 400) l->chunks.pop_front(); // ~10 s: quien no lee, pierde lo viejo
            }
            l->ready.signal();
        }
    }

    std::shared_ptr<Hearer> addListener()
    {
        auto l = std::make_shared<Hearer>();
        l->since = juce::Time::getMillisecondCounter();
        const std::lock_guard<std::mutex> g (listenersLock);
        active.push_back (l);
        listening = (int) active.size();
        return l;
    }
    void removeListener (const std::shared_ptr<Hearer>& l)
    {
        const std::lock_guard<std::mutex> g (listenersLock);
        active.erase (std::remove (active.begin(), active.end(), l), active.end());
        listening = (int) active.size();
        if (active.empty())
        {
            const std::lock_guard<std::mutex> dg (delaysLock);
            delays.clear();
            delay = -1.0;
        }
    }

    // ------------------------------------------------ cada conexión
    class Client : public juce::Thread
    {
    public:
        Client (Server& s, juce::StreamingSocket* sock) : juce::Thread ("cast-cliente"), owner (s), socket (sock) {}
        ~Client() override { stopThread (2000); }
        bool finished = false;
        void run() override
        {
            handle();
            socket->close();
            finished = true;
        }
    private:
        Server& owner;
        std::unique_ptr<juce::StreamingSocket> socket;

        bool send (const juce::String& s) { return send (s.toRawUTF8(), (int) s.getNumBytesAsUTF8()); }
        bool send (const void* data, int size)
        {
            auto* p = static_cast<const char*> (data);
            while (size > 0)
            {
                if (threadShouldExit()) return false;
                const int ready = socket->waitUntilReady (false, 500);
                if (ready < 0) return false;
                if (ready == 0) continue;
                const int n = socket->write (p, size);
                if (n <= 0) return false;
                p += n;
                size -= n;
            }
            return true;
        }
        static juce::String cors()
        {
            return "Access-Control-Allow-Origin: *\r\nAccess-Control-Allow-Methods: GET, HEAD, POST, OPTIONS\r\n"
                   "Access-Control-Allow-Headers: *\r\n";
        }
        void reply (const juce::String& status, const juce::String& type, const juce::MemoryBlock& body)
        {
            juce::String h = "HTTP/1.1 " + status + "\r\n" + cors() + "Connection: close\r\nCache-Control: no-store\r\n";
            if (type.isNotEmpty()) h << "Content-Type: " << type << "\r\n";
            h << "Content-Length: " << (int) body.getSize() << "\r\n\r\n";
            if (send (h) && body.getSize() > 0) send (body.getData(), (int) body.getSize());
        }

        void handle()
        {
            // La petición (hasta la línea en blanco)
            juce::MemoryOutputStream req;
            char buf[2048];
            const auto until = juce::Time::getMillisecondCounter() + 5000;
            while (! threadShouldExit() && juce::Time::getMillisecondCounter() < until)
            {
                const int ready = socket->waitUntilReady (true, 200);
                if (ready < 0) return;
                if (ready == 0) continue;
                const int n = socket->read (buf, (int) sizeof (buf), false);
                if (n <= 0) return;
                req.write (buf, (size_t) n);
                if (req.toString().contains ("\r\n\r\n") || req.getDataSize() > 16384) break;
            }
            const auto text = req.toString();
            const auto first = text.upToFirstOccurrenceOf ("\r\n", false, false);
            const auto method = first.upToFirstOccurrenceOf (" ", false, false).toUpperCase();
            const auto target = first.fromFirstOccurrenceOf (" ", false, false).upToFirstOccurrenceOf (" ", false, false);
            const auto path = target.upToFirstOccurrenceOf ("?", false, false);
            const auto query = target.fromFirstOccurrenceOf ("?", false, false);
            auto param = [&query] (const juce::String& key)
            {
                for (auto& kv : juce::StringArray::fromTokens (query, "&", {}))
                    if (kv.upToFirstOccurrenceOf ("=", false, false) == key)
                        return juce::URL::removeEscapeChars (kv.fromFirstOccurrenceOf ("=", false, false));
                return juce::String();
            };

            if (method == "OPTIONS")
                return reply ("204 No Content", {}, {});
            if (path == "/" || path == "/index.html")
            {
                const auto html = page (owner.title, localAddresses(), owner.portNumber);
                return reply ("200 OK", "text/html; charset=utf-8", juce::MemoryBlock (html.toRawUTF8(), html.getNumBytesAsUTF8()));
            }
            if (path == "/pos")
            {
                owner.reportPosition (param ("t").getDoubleValue());
                return reply ("204 No Content", {}, {});
            }
            if (path == "/estado")
            {
                const auto json = "{\"escuchan\":" + juce::String (owner.numListeners()) + ",\"retraso\":" + juce::String (owner.delay.load(), 3) + "}";
                return reply ("200 OK", "application/json", juce::MemoryBlock (json.toRawUTF8(), json.getNumBytesAsUTF8()));
            }
            if (path == "/sonido.mp3")
            {
                juce::String h = "HTTP/1.1 200 OK\r\n" + cors() + "Content-Type: audio/mpeg\r\nCache-Control: no-cache, no-store\r\n"
                                 "Connection: close\r\nAccept-Ranges: none\r\nicy-name: " + owner.title.replace ("\r", " ").replace ("\n", " ") + "\r\n"
                                 "transferMode.dlna.org: Streaming\r\n"
                                 "contentFeatures.dlna.org: DLNA.ORG_PN=MP3;DLNA.ORG_OP=00;DLNA.ORG_CI=0;DLNA.ORG_FLAGS=01700000000000000000000000000000\r\n\r\n";
                if (! send (h) || method == "HEAD") return;
                auto me = owner.addListener();
                while (! threadShouldExit() && ! me->closed.load())
                {
                    me->ready.wait (200);
                    std::deque<juce::MemoryBlock> now;
                    {
                        const std::lock_guard<std::mutex> g (me->m);
                        now.swap (me->chunks);
                    }
                    bool ok = true;
                    for (auto& c : now)
                        if (! (ok = send (c.getData(), (int) c.getSize()))) break;
                    if (! ok) break;
                }
                owner.removeListener (me);
                return;
            }
            reply ("404 Not Found", "text/plain", juce::MemoryBlock ("No hay nada aqui", 16));
        }
    };

    juce::StreamingSocket listener;
    juce::CriticalSection clientsLock;
    juce::OwnedArray<Client> clients;

    void run() override
    {
        while (! threadShouldExit())
        {
            std::unique_ptr<juce::StreamingSocket> s (listener.waitForNextConnection());
            if (s == nullptr)
            {
                if (threadShouldExit()) break;
                wait (50);
                continue;
            }
            const juce::ScopedLock sl (clientsLock);
            for (int i = clients.size(); --i >= 0;)
                if (clients[i]->finished) clients.remove (i);
            auto* c = clients.add (new Client (*this, s.release()));
            c->startThread();
        }
    }
};

// ------------------------------------------------ la página para el Chromecast
juce::String page (const juce::String& title, const juce::StringArray& hosts, int port)
{
    juce::String options;
    for (auto& h : hosts)
        options << "<option value=\"http://" << h << ":" << port << "/sonido.mp3\">" << h << "</option>";
    if (options.isEmpty())
        options = "<option value=\"\">(sin red)</option>";
    const auto html = juce::String::fromUTF8 (R"HTML(<!DOCTYPE html>
<html lang="es"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<title>A la tele - MIDI Score Recording Session</title>
<style>
body{font-family:system-ui,Segoe UI,sans-serif;background:#1f1716;color:#f3ece6;margin:0;padding:32px;line-height:1.5}
h1{font-size:22px;margin:0 0 6px}p{max-width:640px}
.cast{display:flex;align-items:center;gap:14px;margin:22px 0}
google-cast-launcher{width:44px;height:44px;cursor:pointer;--connected-color:#4fc3ff;--disconnected-color:#f3ece6}
#elegir{display:none;font-size:15px;padding:8px 16px;border-radius:6px;border:1px solid #8a7a72;background:#3a2e2b;color:#f3ece6;cursor:pointer}
#elegir:hover{background:#4a3c38}
#estado{font-size:15px;color:#d8c9bd}#error{display:none;background:#4a1f24;border:1px solid #8a3038;border-radius:8px;padding:10px 14px;max-width:620px;color:#ffd9dc}
#ayuda{display:none;background:#2d2422;border:1px solid #5a4743;border-radius:8px;padding:10px 14px;max-width:620px}
select{font-size:14px;padding:3px 6px}small{color:#a99}
</style></head><body>
<h1>El sonido, a la tele</h1>
<p>Pulsa el icono de Chromecast y elige la tele. Suena lo que suena en el programa (lo que sale por el master);
mientras la tele escucha, el PC se calla. Puedes cerrar esta página cuando la tele ya suene.</p>
<div class="cast"><google-cast-launcher id="lanzador" style="display:none"></google-cast-launcher><button id="elegir">Elegir la tele</button><span id="estado">Cargando el icono de Chromecast&hellip;</span></div>
<div id="ayuda">No aparece el icono de Chromecast: abre esta misma dirección con <b>Chrome</b> o <b>Edge</b>, en este PC
(hace falta internet para cargarlo). Firefox y Safari no lo traen.</div>
<div id="error"></div>
<p><small>La tele lo pide a esta dirección de tu PC: <select id="dir">__OPCIONES__</select><br>
Si la tele no suena, prueba otra (la de la wifi de casa suele empezar por 192.168). Si Windows preguntó por el firewall
al empezar, tiene que estar permitido en <b>redes privadas</b>.</small></p>
<script>
var titulo = __TITULO__;
var estado = document.getElementById("estado"), errorBox = document.getElementById("error");
function fallo(t){ errorBox.textContent = t; errorBox.style.display = "block"; }
setTimeout(function(){ if (typeof cast === "undefined") { document.getElementById("ayuda").style.display = "block"; estado.textContent = ""; } }, 6000);
var informando = null;
function informar(session){
  if (informando) clearInterval(informando);
  informando = setInterval(function(){
    var media = session.getMediaSession();
    if (!media) return;
    var t = media.getEstimatedTime ? media.getEstimatedTime() : media.currentTime;
    if (media.playerState === chrome.cast.media.PlayerState.PLAYING && t > 0)
      fetch("/pos?t=" + t.toFixed(3)).catch(function(){});
  }, 1000);
}
window["__onGCastApiAvailable"] = function(ok){
  if (!ok || typeof cast === "undefined") { document.getElementById("ayuda").style.display = "block"; estado.textContent = ""; return; }
  var ctx = cast.framework.CastContext.getInstance();
  ctx.setOptions({ receiverApplicationId: chrome.cast.media.DEFAULT_MEDIA_RECEIVER_APP_ID,
                   autoJoinPolicy: chrome.cast.AutoJoinPolicy.ORIGIN_SCOPED });
  var lanzador = document.getElementById("lanzador"), elegir = document.getElementById("elegir");
  // El botón propio abre la misma lista de Chrome (por si el icono no se ve: el script de Google lo
  // esconde mientras busca y, en algunos Chrome, no lo vuelve a enseñar aunque ya haya encontrado la tele)
  elegir.onclick = function(){ ctx.requestSession().catch(function(e){ if (e !== "cancel") fallo("No se pudo conectar con la tele (" + e + ")."); }); };
  var verEstado = function(cs){
    var hay = cs !== cast.framework.CastState.NO_DEVICES_AVAILABLE;
    lanzador.style.display = hay ? "inline-block" : "none";
    elegir.style.display = hay ? "inline-block" : "none";
    if (!hay)
      estado.innerHTML = "Chrome no encuentra ning\u00fan Chromecast en tu red (todav\u00eda: espera unos segundos). "
        + "Si la tele no es Chromecast ni Google TV (Samsung, LG...), no lo usa: cierra esta p\u00e1gina y elige la tele en la lista de DLNA del programa. "
        + "Si s\u00ed lo es, tiene que estar encendida y en la misma wifi que este PC.";
    else if (cs === cast.framework.CastState.NOT_CONNECTED)
      estado.textContent = "Pulsa el icono (o \u00abElegir la tele\u00bb) y elige el Chromecast.";
  };
  verEstado(ctx.getCastState());
  ctx.addEventListener(cast.framework.CastContextEventType.CAST_STATE_CHANGED, function(ev){ verEstado(ev.castState); });
  setInterval(function(){ verEstado(ctx.getCastState()); }, 1500); // (y si el script de Google lo vuelve a esconder)
  ctx.addEventListener(cast.framework.CastContextEventType.SESSION_STATE_CHANGED, function(ev){
    var st = ev.sessionState;
    if (st === cast.framework.SessionState.SESSION_ENDED) { estado.textContent = "La tele ya no escucha."; if (informando) clearInterval(informando); return; }
    if (st !== cast.framework.SessionState.SESSION_STARTED && st !== cast.framework.SessionState.SESSION_RESUMED) return;
    var session = ctx.getCurrentSession();
    if (!session) return;
    if (st === cast.framework.SessionState.SESSION_RESUMED && session.getMediaSession()) { informar(session); return; }
    var info = new chrome.cast.media.MediaInfo(document.getElementById("dir").value, "audio/mpeg");
    info.streamType = chrome.cast.media.StreamType.LIVE;
    info.metadata = new chrome.cast.media.GenericMediaMetadata();
    info.metadata.title = titulo;
    info.metadata.subtitle = "MIDI Score Recording Session";
    estado.textContent = "Mandándolo a " + session.getCastDevice().friendlyName + "\u2026";
    session.loadMedia(new chrome.cast.media.LoadRequest(info)).then(function(){
      estado.textContent = "Suena en " + session.getCastDevice().friendlyName + ". Ya puedes cerrar esta página.";
      informar(session);
      var media = session.getMediaSession();
      if (media) media.addUpdateListener(function(vivo){
        if (vivo && media.playerState === chrome.cast.media.PlayerState.IDLE && media.idleReason === chrome.cast.media.IdleReason.ERROR)
          fallo("La tele no pudo reproducirlo. Prueba otra dirección de abajo, o mira el firewall de Windows.");
      });
    }).catch(function(e){ fallo("La tele no aceptó el sonido (" + e + "). Prueba otra dirección de abajo."); });
  });
};
</script>
<script async src="https://www.gstatic.com/cv/js/sender/v1/cast_sender.js?loadCastFramework=1"></script>
</body></html>
)HTML");
    return html.replace ("__OPCIONES__", options).replace ("__TITULO__", juce::JSON::toString (juce::var (title)));
}
} // namespace

bool start (juce::String& error)
{
    const std::lock_guard<std::mutex> g (serverLock);
    if (server != nullptr) return true;
    auto s = std::make_unique<Server>();
    if (! s->open (error)) return false;
    server = s.release();
    return true;
}

void stop()
{
    std::unique_ptr<Server> s;
    {
        const std::lock_guard<std::mutex> g (serverLock);
        s.reset (server);
        server = nullptr;
    }
    s.reset();
    listening = 0;
}

bool isRunning() { return server != nullptr; }
int port() { return server != nullptr ? server->portNumber : 0; }
juce::String pageUrl() { return server != nullptr ? "http://localhost:" + juce::String (server->portNumber) + "/" : juce::String(); }
juce::String streamUrl (const juce::String& host)
{
    if (server == nullptr) return {};
    const auto all = localAddresses();
    const auto h = host.isNotEmpty() ? host : (all.isEmpty() ? juce::String ("127.0.0.1") : all[0]);
    return "http://" + h + ":" + juce::String (server->portNumber) + "/sonido.mp3";
}
int listeners() { return listening.load(); }
double measuredDelay() { return server != nullptr ? server->delay.load() : -1.0; }
void receiverPosition (double seconds)
{
    const std::lock_guard<std::mutex> g (serverLock);
    if (server != nullptr) server->reportPosition (seconds);
}
void setTitle (const juce::String& t)
{
    if (server != nullptr && t.isNotEmpty()) server->title = t;
}

// ------------------------------------------------ DLNA (UPnP AVTransport)
std::vector<Renderer> findRenderers (int timeoutMs)
{
    std::vector<Renderer> out;
    juce::DatagramSocket sock (true);
    if (! sock.bindToPort (0)) return out;
    const juce::String msg = "M-SEARCH * HTTP/1.1\r\nHOST: 239.255.255.250:1900\r\nMAN: \"ssdp:discover\"\r\nMX: 2\r\n"
                             "ST: urn:schemas-upnp-org:device:MediaRenderer:1\r\n\r\n";
    for (int i = 0; i < 2; ++i)
        sock.write ("239.255.255.250", 1900, msg.toRawUTF8(), (int) msg.getNumBytesAsUTF8());
    juce::StringArray locations;
    const auto until = juce::Time::getMillisecondCounter() + (juce::uint32) timeoutMs;
    char buf[2048];
    while (juce::Time::getMillisecondCounter() < until)
    {
        if (sock.waitUntilReady (true, 200) != 1) continue;
        juce::String from;
        int fromPort = 0;
        const int n = sock.read (buf, (int) sizeof (buf) - 1, false, from, fromPort);
        if (n <= 0) continue;
        const auto text = juce::String::fromUTF8 (buf, n);
        for (auto& line : juce::StringArray::fromLines (text))
            if (line.startsWithIgnoreCase ("LOCATION:"))
                locations.addIfNotAlreadyThere (line.fromFirstOccurrenceOf (":", false, false).trim());
    }
    for (auto& loc : locations)
    {
        int status = 0;
        auto in = juce::URL (loc).createInputStream (juce::URL::InputStreamOptions (juce::URL::ParameterHandling::inAddress)
                                                         .withConnectionTimeoutMs (2500).withStatusCode (&status));
        if (in == nullptr) continue;
        const auto xml = juce::XmlDocument::parse (in->readEntireStreamAsString());
        if (xml == nullptr) continue;
        juce::String base = loc.upToFirstOccurrenceOf ("://", true, false) + loc.fromFirstOccurrenceOf ("://", false, false).upToFirstOccurrenceOf ("/", false, false);
        if (auto* ub = xml->getChildByName ("URLBase"))
            base = ub->getAllSubText().trim().trimCharactersAtEnd ("/");
        Renderer r;
        r.host = juce::URL (loc).getDomain();
        // El primer friendlyName y el servicio AVTransport (en cualquier dispositivo de dentro)
        std::function<void (const juce::XmlElement&)> walk = [&] (const juce::XmlElement& e)
        {
            for (auto* c : e.getChildIterator())
            {
                if (c->hasTagName ("friendlyName") && r.name.isEmpty()) r.name = c->getAllSubText().trim();
                if (c->hasTagName ("service"))
                {
                    const auto type = c->getChildElementAllSubText ("serviceType", {}).trim();
                    if (type.contains ("AVTransport") && r.controlUrl.isEmpty())
                    {
                        auto url = c->getChildElementAllSubText ("controlURL", {}).trim();
                        if (! url.startsWithIgnoreCase ("http"))
                            url = base + (url.startsWith ("/") ? url : "/" + url);
                        r.controlUrl = url;
                        r.serviceType = type;
                    }
                }
                walk (*c);
            }
        };
        walk (*xml);
        if (r.controlUrl.isNotEmpty())
        {
            if (r.name.isEmpty()) r.name = r.host;
            out.push_back (r);
        }
    }
    return out;
}

namespace
{
bool soap (const Renderer& r, const juce::String& action, const juce::String& args, juce::String& error)
{
    const auto type = r.serviceType.isNotEmpty() ? r.serviceType : juce::String ("urn:schemas-upnp-org:service:AVTransport:1");
    const auto body = "<?xml version=\"1.0\" encoding=\"utf-8\"?><s:Envelope xmlns:s=\"http://schemas.xmlsoap.org/soap/envelope/\" "
                      "s:encodingStyle=\"http://schemas.xmlsoap.org/soap/encoding/\"><s:Body><u:" + action + " xmlns:u=\"" + type + "\">"
                      "<InstanceID>0</InstanceID>" + args + "</u:" + action + "></s:Body></s:Envelope>";
    int status = 0;
    auto in = juce::URL (r.controlUrl).withPOSTData (body).createInputStream (
        juce::URL::InputStreamOptions (juce::URL::ParameterHandling::inPostData)
            .withExtraHeaders ("Content-Type: text/xml; charset=\"utf-8\"\r\nSOAPACTION: \"" + type + "#" + action + "\"")
            .withConnectionTimeoutMs (4000)
            .withStatusCode (&status));
    if (in == nullptr)
    {
        error = juce::String::fromUTF8 ("La tele no contesta (") + r.name + ").";
        return false;
    }
    const auto response = in->readEntireStreamAsString();
    if (status != 200)
    {
        error = juce::String::fromUTF8 ("La tele dijo que no (") + juce::String (status) + "): "
              + response.fromFirstOccurrenceOf ("<errorDescription>", false, false).upToFirstOccurrenceOf ("<", false, false);
        return false;
    }
    return true;
}
} // namespace

bool playOn (const Renderer& r, juce::String& error)
{
    if (server == nullptr) { error = "No se está enviando."; return false; }
    const auto url = streamUrl (addressFacing (r.host));
    const auto didl = "<DIDL-Lite xmlns=\"urn:schemas-upnp-org:metadata-1-0/DIDL-Lite/\" xmlns:dc=\"http://purl.org/dc/elements/1.1/\" "
                      "xmlns:upnp=\"urn:schemas-upnp-org:metadata-1-0/upnp/\"><item id=\"0\" parentID=\"-1\" restricted=\"1\"><dc:title>"
                      + escapeXml (server->title) + "</dc:title><upnp:class>object.item.audioItem.musicTrack</upnp:class>"
                      "<res protocolInfo=\"http-get:*:audio/mpeg:DLNA.ORG_PN=MP3;DLNA.ORG_OP=00;DLNA.ORG_FLAGS=01700000000000000000000000000000\">"
                      + escapeXml (url) + "</res></item></DIDL-Lite>";
    return soap (r, "SetAVTransportURI", "<CurrentURI>" + escapeXml (url) + "</CurrentURI><CurrentURIMetaData>" + escapeXml (didl) + "</CurrentURIMetaData>", error)
        && soap (r, "Play", "<Speed>1</Speed>", error);
}

bool stopOn (const Renderer& r, juce::String& error)
{
    return soap (r, "Stop", {}, error);
}
#endif
} // namespace ss::cast
