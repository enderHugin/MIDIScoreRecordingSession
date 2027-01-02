// SettingsSync.cpp
#include "SettingsSync.h"
#include "../util/FastBase64.h"
#if JUCE_WASM
 #include <emscripten.h>
#endif
#include "Style.h"
#include "WebRequest.h"
#include "../model/Song.h" // txt
#include <juce_cryptography/juce_cryptography.h>
#include "../util/ReadFile.h"
#include <map>
#include <mutex>

namespace ss
{
const std::vector<SettingsSync::Group>& SettingsSync::groups()
{
    static const std::vector<Group> g {
        { "temas", "Tu lista de temas (los que has guardado)", {}, { "temas" }, false, true },
        { "tema-por-defecto", "El tema por defecto (con el que se empieza de cero)", { "temaPorDefecto" }, {} },
        { "tema-en-uso", "El último tema usado: al cambiarlo en uno, cambia en los demás", {}, { "tema.json", "temas/imagenes" } },
        { "instrumentos", "Instrumentos (tus sonidos del sintetizador FM)", {}, { "sonidos" }, true },
        { "tamanos", "Tamaños (zoom de la partitura, los botones, el mezclador y la paleta)",
          { "scoreZoom", "toolbarZoom", "mixerZoom", "paletteZoom" }, {} },
        { "aspecto", "Aspecto (barra y mezclador encogidos, mezclador visible, tema de cada obra)",
          { "toolbarCompact", "mixerCompact", "showMixer", "useSongTheme", "useSongLayout" }, {} },
        { "reproduccion", "Reproducción y edición (desde dónde suena, metrónomo, seguir las notas, pegar...)",
          { "playFrom", "playFollowsEdit", "metronome", "metronomeOnlyRecording", "metronomeSound", "metronomeVolume", "metronomeAccent", "splitAtMiddleC", "leadIn", "cuantizarAlGrabar", "cuantizarFinales", "followNotes", "ruedaArribaAvanza", "reglaZoomInvertido", "showMeters",
            "modernClipboardKeys", "pegarSobreNotas", "pistaSinAplicar", "sonarAlApuntar", "ownInstrumentOnChannel1", "autoRewind",
            "readLevel", "readShow", "readKeep", "readNotice", "metricAccents", "metricStrong", "metricSemi", "metricWeak", "metricOffbeat" }, {} },
        { "atajos", "Atajos de teclado y rueda del ratón", {}, { "atajos.json" } },
    };
    return g;
}

SettingsSync::SettingsSync (Host h) : host (std::move (h)) {}
SettingsSync::~SettingsSync() { stopTimer(); }

bool SettingsSync::groupOn (const Group& g) const
{
    return g.always || host.props->getBoolValue (juce::String ("sincronizar.") + g.id, g.usual);
}

void SettingsSync::setGroupOn (const Group& g, bool on)
{
    host.props->setValue (juce::String ("sincronizar.") + g.id, on);
    // Al elegirlo, manda lo que ya haya en la cuenta (hay que tenerlo delante: se vuelve a bajar entero)
    auto fresh = juce::StringArray::fromTokens (host.props->getValue ("sincronizarTraer"), ",", {});
    fresh.removeString (g.id);
    if (on) fresh.add (g.id);
    fresh.removeEmptyStrings();
    host.props->setValue ("sincronizarTraer", fresh.joinIntoString (","));
    if (on) host.props->setValue ("sincronizadoSha", juce::String());
    host.props->saveIfNeeded();
}

void SettingsSync::accountConnected()
{
    host.props->setValue ("sincronizarTraer", "*");
    host.props->setValue ("sincronizadoSha", juce::String());
    host.props->saveIfNeeded();
    syncNow();
}

juce::String SettingsSync::deviceId()
{
    auto id = host.props->getValue ("dispositivoId");
    if (id.isEmpty())
    {
        id = juce::Uuid().toString().substring (0, 12);
        host.props->setValue ("dispositivoId", id);
    }
    return id;
}

juce::String SettingsSync::deviceName()
{
   #if JUCE_WASM
    // En la web: qué aparato y qué navegador («iPad, en la web (Safari)»)
    static const juce::String name = []
    {
        char* s = (char*) EM_ASM_PTR ({
            const ua = navigator.userAgent || '';
            const touchMac = /Macintosh/.test (ua) && navigator.maxTouchPoints > 1;
            const what = /iPad/.test (ua) || touchMac ? 'iPad' : /iPhone/.test (ua) ? 'iPhone'
                       : /Android/.test (ua) ? (/Mobile/.test (ua) ? 'Android (móvil)' : 'Android (tableta)')
                       : /CrOS/.test (ua) ? 'Chromebook' : /Windows/.test (ua) ? 'Windows'
                       : /Macintosh/.test (ua) ? 'Mac' : /Linux/.test (ua) ? 'Linux' : 'navegador';
            const has = (t) => ua.indexOf (t) >= 0; /* (sin barras dobles: el preprocesador las tomaría por un comentario) */
            const browser = has ("Edg/") ? "Edge" : has ("OPR/") ? "Opera" : has ("Firefox/") ? "Firefox"
                          : has ("CriOS") || has ("Chrome/") ? "Chrome" : has ("Safari/") ? "Safari" : "";
            return stringToNewUTF8 (what + ', en la web' + (browser ? ' (' + browser + ')' : ''));
        });
        const auto text = juce::String::fromUTF8 (s);
        free (s);
        return text;
    }();
    return name;
   #elif JUCE_WINDOWS
    return juce::SystemStats::getComputerName() + " (Windows)";
   #elif JUCE_MAC
    return juce::SystemStats::getComputerName() + " (Mac)";
   #else
    return juce::SystemStats::getComputerName() + " (Linux)";
   #endif
}

namespace
{
struct Cached { juce::int64 size = -1, time = 0; juce::String digest; };
std::map<juce::String, Cached>& digestCache() { static std::map<juce::String, Cached> c; return c; }
std::mutex digestLock; // (se recoge en otro hilo)

/** El trabajo pesado (leer los temas con sus fotos, sus huellas, el JSON) en otro hilo, y luego done en el de la
    ventana, si alive sigue vivo. Antes se hacía todo en el de la ventana, y cada cambio de tema dejaba el
    programa parado unos segundos (en un iPad, hasta medio minuto). */
template <typename Result>
void inBackground (std::weak_ptr<bool> alive, std::function<Result()> work, std::function<void (Result)> done)
{
    juce::Thread::launch ([alive, work = std::move (work), done = std::move (done)]
    {
        auto result = std::make_shared<Result> (work());
        juce::MessageManager::callAsync ([alive, result, done] { if (! alive.expired()) done (std::move (*result)); });
    });
}

juce::String quoted (const juce::String& text) { return juce::JSON::toString (juce::var (text), true); }

/** Los archivos (de una carpeta, todos), a out (si no es nulo; en JSON: "nombre": "contenido", ...) y a la huella. La huella va por
    el contenido (no por la fecha: al traerlos de otro equipo cambia la fecha y no el contenido),
    pero solo se vuelve a leer un archivo si cambió su tamaño o su fecha. */
void addFiles (const juce::File& base, const juce::File& f, juce::MemoryOutputStream* out, juce::String& hash)
{
    if (f.isDirectory())
    {
        auto children = f.findChildFiles (juce::File::findFilesAndDirectories, false);
        children.sort();
        for (auto& c : children)
            addFiles (base, c, out, hash);
        return;
    }
    if (! f.existsAsFile() || f.getSize() > 8 * 1024 * 1024) // lo enorme no (una imagen de 8 MB...)
        return;
    const auto rel = f.getRelativePathFrom (base).replaceCharacter ('\\', '/');
    Cached c;
    {
        const std::lock_guard<std::mutex> l (digestLock);
        c = digestCache()[f.getFullPathName()];
    }
    const auto size = f.getSize(), time = f.getLastModificationTime().toMilliseconds();
    juce::MemoryBlock data;
    const bool changed = c.size != size || c.time != time;
    if (out != nullptr || changed)
    {
        if (! readWholeFile (f, data) && size > 0)
            return;
        if (changed)
        {
            c = { size, time, juce::SHA256 (data).toHexString().substring (0, 16) };
            const std::lock_guard<std::mutex> l (digestLock);
            digestCache()[f.getFullPathName()] = c;
        }
    }
    if (out != nullptr)
    {
        // (a mano: el base64 no lleva nada que escapar, y el JSON de JUCE va letra a letra)
        const auto text = ss::base64::encode (data);
        if (out->getDataSize() > 0) *out << ",";
        *out << quoted (rel) << ":\"";
        out->write (text.toRawUTF8(), text.getNumBytesAsUTF8());
        *out << "\"";
    }
    hash << rel << ":" << c.digest << ";";
}
} // namespace

SettingsSync::Plan SettingsSync::plan() const
{
    Plan p;
    p.stateDir = host.stateDir;
    auto* opts = new juce::DynamicObject();
    juce::StringArray groupIds;
    for (auto& g : groups())
    {
        if (! groupOn (g)) continue;
        groupIds.add (g.id);
        juce::String keys;
        for (auto* k : g.keys)
            if (host.props->containsKey (k))
            {
                opts->setProperty (k, host.props->getValue (k));
                keys << k << "=" << host.props->getValue (k) << ";";
            }
        juce::StringArray files;
        for (auto* f : g.files)
            if (juce::String (f) != "temas/imagenes" || ! groupIds.contains ("temas")) // (van ya con la lista: no dos veces)
                files.add (f);
        p.groups.push_back ({ g.id, keys, files });
    }
    p.groupIds = groupIds.joinIntoString (",");
    p.options = juce::JSON::toString (juce::var (opts), true);
    return p;
}

juce::String SettingsSync::collect (const Plan& p, juce::MemoryOutputStream* files)
{
    juce::String hash;
    for (auto& g : p.groups)
    {
        hash << g.keysHash;
        for (auto& f : g.files)
            addFiles (p.stateDir, p.stateDir.getChildFile (f), files, hash);
    }
    return hash;
}

juce::StringArray SettingsSync::currentFiles (const Plan& p)
{
    juce::StringArray out;
    std::function<void (const juce::File&)> walk = [&] (const juce::File& f)
    {
        if (f.isDirectory())
        {
            for (auto& c : f.findChildFiles (juce::File::findFilesAndDirectories, false))
                walk (c);
            return;
        }
        if (f.existsAsFile() && f.getSize() <= 8 * 1024 * 1024)
            out.add (f.getRelativePathFrom (p.stateDir).replaceCharacter ('\\', '/'));
    };
    for (auto& g : p.groups)
        for (auto& f : g.files)
            walk (p.stateDir.getChildFile (f));
    return out;
}

juce::StringArray SettingsSync::lastSyncedFiles() const
{
    return juce::StringArray::fromLines (host.props->getValue ("sincronizadoArchivos"));
}

void SettingsSync::rememberSyncedFiles (const juce::StringArray& files)
{
    host.props->setValue ("sincronizadoArchivos", files.joinIntoString ("\n"));
    host.props->saveIfNeeded();
}

bool SettingsSync::inPlan (const Plan& p, const juce::String& rel)
{
    for (auto& g : p.groups)
        for (auto& f : g.files)
            if (rel == f || rel.startsWith (f + "/"))
                return true;
    return false;
}

void SettingsSync::applyDeletions (const Plan& p, const juce::var& deleted)
{
    // Lo que se borró en otro aparato se borra aquí (salvo que aquí se haya cambiado después)
    if (auto* obj = deleted.getDynamicObject())
        for (auto& d : obj->getProperties())
        {
            const auto rel = d.name.toString();
            // (y solo de lo que este equipo sincroniza; el tema puesto nunca se borra, solo se cambia)
            if (rel.contains ("..") || rel == "tema.json" || ! inPlan (p, rel)) continue;
            const auto f = p.stateDir.getChildFile (rel);
            if (f.existsAsFile() && f.getLastModificationTime().toMilliseconds() < (juce::int64) (double) d.value)
                f.deleteFile();
        }
}

void SettingsSync::applyFiles (const Plan& p, const juce::var& v)
{
    applyDeletions (p, v.getProperty ("borrados", {}));
    // Solo lo de los grupos que este equipo también sincroniza
    const auto remoteGroups = juce::StringArray::fromTokens (v.getProperty ("grupos", {}).toString(), ",", {});
    const auto files = v.getProperty ("archivos", {});
    auto* obj = files.getDynamicObject();
    if (obj == nullptr)
        return;
    for (auto& g : p.groups)
    {
        if (! remoteGroups.contains (g.id)) continue;
        for (auto& f : obj->getProperties())
        {
            const auto rel = f.name.toString();
            bool inGroup = false;
            for (auto& mine : g.files)
                inGroup |= rel == mine || rel.startsWith (mine + "/");
            if (! inGroup || rel.contains ("..")) continue;
            juce::MemoryBlock data;
            if (! ss::base64::decode (f.value.toString(), data)) continue;
            auto target = p.stateDir.getChildFile (rel);
            target.getParentDirectory().createDirectory();
            juce::MemoryBlock old;
            if (! target.existsAsFile() || ! readWholeFile (target, old) || old != data)
                target.replaceWithData (data.getData(), data.getSize());
        }
    }
}

void SettingsSync::applyOptions (const juce::var& v)
{
    const auto remoteGroups = juce::StringArray::fromTokens (v.getProperty ("grupos", {}).toString(), ",", {});
    const auto opts = v.getProperty ("ajustes", {});
    for (auto& g : groups())
        if (groupOn (g) && remoteGroups.contains (g.id))
            for (auto* k : g.keys)
                if (opts.hasProperty (k))
                    host.props->setValue (k, opts.getProperty (k, {}));
    host.props->saveIfNeeded();
}

void SettingsSync::withClient (std::function<void (bool)> then)
{
    const auto token = host.token ? host.token() : juce::String();
    if (token != client.token) { client.token = token; client.me.clear(); } // (otra cuenta: se vuelve a comprobar)
    if (client.token.isEmpty())
    {
        lastStatus = txt ("Sin cuenta: conéctala en Social (Cuenta...).");
        then (false);
        return;
    }
    if (host.configure) host.configure (client);
    if (client.me.isNotEmpty()) { then (true); return; }
    client.verify ([this, then] (juce::String login, juce::String error)
    {
        if (login.isEmpty()) { lastStatus = txt ("No se pudo comprobar la cuenta: ") + error; then (false); return; }
        then (true);
    });
}

void SettingsSync::fetch (std::function<void (juce::var, juce::String, juce::String)> done)
{
    const auto url = client.api + "/repos/" + client.me + "/" + library::Client::repoName + "/contents/" + fileName;
    juce::StringPairArray h;
    h.set ("Accept", "application/vnd.github+json");
    h.set ("Authorization", "Bearer " + client.token);
   #if ! JUCE_WASM
    h.set ("User-Agent", "MIDIScoreRecordingSession");
   #endif
    web::request ("GET", url, h, {}, [this, h, done] (web::Response r)
    {
        if (r.status == 404) { done ({}, {}, {}); return; }   // todavía no hay
        if (! r.ok()) { done ({}, {}, "HTTP " + juce::String (r.status)); return; }
        const auto meta = r.json();
        const auto sha = meta.getProperty ("sha", {}).toString();
        if (sha.isNotEmpty() && sha == host.props->getValue ("sincronizadoSha"))
        {
            // Lo que hay allí es lo de la última sincronización: no hace falta bajarlo (con fotos, muchos MB)
            auto* o = new juce::DynamicObject();
            o->setProperty ("yaVisto", true);
            o->setProperty ("borrados", juce::JSON::parse (host.props->getValue ("sincronizadoBorrados")));
            done (juce::var (o), sha, {});
            return;
        }
        const auto content = meta.getProperty ("content", {}).toString();
        if (content.isNotEmpty())
        {
            inBackground<juce::var> (alive, [content]
            {
                juce::MemoryOutputStream decoded;
                juce::Base64::convertFromBase64 (decoded, content.removeCharacters ("\n"));
                return juce::JSON::parse (decoded.toString());
            }, [done, sha] (juce::var v) { done (v, sha, {}); });
            return;
        }
        // Más de 1 MB: por su blob, tal cual
        auto raw = h;
        raw.set ("Accept", "application/vnd.github.raw");
        web::request ("GET", client.api + "/repos/" + client.me + "/" + library::Client::repoName + "/git/blobs/" + sha, raw, {},
                      [this, sha, done] (web::Response b)
        {
            if (! b.ok()) { done ({}, sha, "HTTP " + juce::String (b.status)); return; }
            auto body = std::make_shared<web::Response> (std::move (b));
            inBackground<juce::var> (alive, [body] { return juce::JSON::parse (body->text()); },
                                     [done, sha] (juce::var v) { done (v, sha, {}); });
        });
    });
}

void SettingsSync::push (const juce::String& sha, const juce::var& remote, std::function<void (bool, juce::String)> done)
{
    struct Ready
    {
        std::shared_ptr<juce::MemoryBlock> json;
        juce::String hash, deleted;
        juce::StringArray files;
    };
    const auto now = juce::Time::currentTimeMillis();
    inBackground<Ready> (alive, [p = plan(), remote, now, last = lastSyncedFiles(), id = deviceId(), name = deviceName()]
    {
        // Lo borrado en otro aparato, también aquí, antes de subir (si no, se volvería a subir)
        const auto remoteDeleted = remote.getProperty ("borrados", {});
        applyDeletions (p, remoteDeleted);
        Ready r;
        juce::MemoryOutputStream files;
        r.hash = collect (p, &files);
        r.files = currentFiles (p);
        // Los borrados: los de antes (hasta 90 días) y lo que había en la última sincronización y ya no está
        juce::DynamicObject::Ptr deleted = new juce::DynamicObject();
        if (auto* obj = remoteDeleted.getDynamicObject())
            for (auto& d : obj->getProperties())
                if (! r.files.contains (d.name.toString()) && now - (juce::int64) (double) d.value < (juce::int64) 90 * 24 * 3600 * 1000)
                    deleted->setProperty (d.name, d.value);
        for (auto& rel : last)
            if (rel.isNotEmpty() && ! r.files.contains (rel) && inPlan (p, rel) && rel != "tema.json")
                deleted->setProperty (rel, (double) now);
        r.deleted = juce::JSON::toString (juce::var (deleted.get()), true);
        // Lo que otros equipos sincronizan y este no: se deja como estaba (si no, al subir aquí se perdería para ellos)
        auto groupIds = juce::StringArray::fromTokens (p.groupIds, ",", {});
        auto options = juce::JSON::parse (p.options);
        const auto theirs = juce::StringArray::fromTokens (remote.getProperty ("grupos", {}).toString(), ",", {});
        juce::StringArray foreign;
        for (auto& id2 : theirs)
            if (id2.isNotEmpty() && ! groupIds.contains (id2)) foreign.add (id2);
        if (! foreign.isEmpty())
        {
            if (auto* obj = remote.getProperty ("archivos", {}).getDynamicObject())
                for (auto& f : obj->getProperties())
                    if (! inPlan (p, f.name.toString()) && ! deleted->hasProperty (f.name))
                        files << (files.getDataSize() > 0 ? "," : "") << quoted (f.name.toString()) << ":" << quoted (f.value.toString());
            if (auto* mine = options.getDynamicObject())
                if (auto* obj = remote.getProperty ("ajustes", {}).getDynamicObject())
                    for (auto& o : obj->getProperties())
                        if (! mine->hasProperty (o.name))
                            for (auto& g : groups())
                                if (foreign.contains (g.id) && std::any_of (g.keys.begin(), g.keys.end(), [&] (const char* k) { return o.name.toString() == k; }))
                                    mine->setProperty (o.name, o.value);
            groupIds.addArray (foreign);
        }
        juce::MemoryOutputStream out;
        out << "{\"formato\":1,\"grupos\":" << quoted (groupIds.joinIntoString (",")) << ",\"ajustes\":" << juce::JSON::toString (options, true) << ",\"archivos\":{";
        out.write (files.getData(), files.getDataSize());
        out << "},\"borrados\":" << r.deleted << ",\"cuando\":" << juce::String (now) << ",\"dispositivo\":" << quoted (id)
            << ",\"nombreDispositivo\":" << quoted (name) << "}";
        r.json = std::make_shared<juce::MemoryBlock> (out.getMemoryBlock());
        return r;
    },
    [this, sha, now, done] (Ready r)
    {
        client.ensureRepo ([this, sha, r, now, done] (bool ok, juce::String error)
        {
            if (! ok) { done (false, error); return; }
            client.upload (fileName, *r.json, sha, "Ajustes sincronizados desde " + deviceName(),
                           [this, hash = r.hash, files = r.files, deleted = r.deleted, now, done] (bool ok2, juce::String newSha, juce::String error2)
            {
                if (ok2)
                {
                    rememberSyncedFiles (files);
                    lastPushedHash = hash;
                    host.props->setValue ("sincronizadoHuella", hash);
                    host.props->setValue ("sincronizadoEn", (double) now);
                    rememberRemote (newSha, deleted);
                }
                done (ok2, error2);
            });
        });
    });
}

void SettingsSync::rememberRemote (const juce::String& sha, const juce::String& deleted)
{
    host.props->setValue ("sincronizadoSha", sha);
    host.props->setValue ("sincronizadoBorrados", deleted);
    host.props->saveIfNeeded();
}

void SettingsSync::syncNow (std::function<void (juce::String)> done)
{
    if (busy) { if (done) done (lastStatus); return; }
    busy = true;
    withClient ([this, done] (bool ok)
    {
        if (! ok) { busy = false; if (done) done (lastStatus); return; }
        fetch ([this, done] (juce::var remote, juce::String sha, juce::String error)
        {
            auto finish = [this, done] (juce::String s) { lastStatus = s; busy = false; if (done) done (s); };
            if (error.isNotEmpty()) { finish (txt ("No se pudo leer: ") + error); return; }
            takeNewlyChosen (remote, [this, remote, sha, finish] { compare (remote, sha, finish); });
        });
    });
}

void SettingsSync::takeNewlyChosen (const juce::var& remote, std::function<void()> then)
{
    const auto wanted = juce::StringArray::fromTokens (host.props->getValue ("sincronizarTraer"), ",", {});
    if (wanted.joinIntoString ({}).isEmpty()) { then(); return; }
    host.props->setValue ("sincronizarTraer", juce::String());
    const auto theirs = juce::StringArray::fromTokens (remote.getProperty ("grupos", {}).toString(), ",", {});
    const auto opts = remote.getProperty ("ajustes", {});
    Plan p;
    p.stateDir = host.stateDir;
    for (auto& g : groups())
    {
        if (! theirs.contains (g.id)) continue;
        const juce::String key = juce::String ("sincronizar.") + g.id, id (g.id);
        const bool perScreen = id == "tamanos" || id == "aspecto";
        const bool adopt = wanted.contains ("*") && ! g.always && ! g.usual && ! perScreen && ! host.props->containsKey (key);
        if (adopt) host.props->setValue (key, true);
        if (! adopt && ! wanted.contains (g.id)) continue;
        for (auto* k : g.keys)
            if (opts.hasProperty (k)) host.props->setValue (k, opts.getProperty (k, {}));
        Plan::Part part { g.id, {}, {} };
        for (auto* f : g.files) part.files.add (f);
        p.groups.push_back (part);
    }
    host.props->saveIfNeeded();
    if (p.groups.empty()) { then(); return; }
    inBackground<bool> (alive, [p, remote] { applyFiles (p, remote); return true; }, [this, then] (bool)
    {
        if (host.applied) host.applied();
        then();
    });
}

void SettingsSync::compare (const juce::var& remote, const juce::String& sha, std::function<void (juce::String)> finish)
{
    const bool seen = (bool) remote.getProperty ("yaVisto", false);
    const double mine = host.props->getDoubleValue ("sincronizadoEn", 0.0);
    const double theirs = remote.isObject() ? (double) remote.getProperty ("cuando", 0.0) : 0.0;
    if (remote.isObject() && ! seen)
    {
        bool foreign = false;
        for (auto& id : juce::StringArray::fromTokens (remote.getProperty ("grupos", {}).toString(), ",", {}))
            for (auto& g : groups())
                foreign = foreign || (id == g.id && ! groupOn (g));
        host.props->setValue ("sincronizadoAjenos", foreign);
    }
    const bool fromOther = remote.isObject() && ! seen && remote.getProperty ("dispositivo", {}).toString() != deviceId();
    const auto remoteDeleted = juce::JSON::toString (remote.getProperty ("borrados", {}), true);
    inBackground<juce::String> (alive, [p = plan()] { return collect (p, nullptr); },
                                [this, remote, sha, mine, theirs, fromOther, seen, remoteDeleted, finish] (juce::String hash)
    {
        const bool localChanged = hash != lastPushedHash; // desde la última vez que se subió o se trajo
        if (fromOther && theirs > mine && (! localChanged || mine <= 0.0))
        {
            // Lo de otro equipo es más nuevo (y aquí no se ha cambiado nada desde entonces): se trae
            applyOptions (remote);
            struct Now { juce::String hash; juce::StringArray files; };
            inBackground<Now> (alive, [p = plan(), remote]
            {
                applyFiles (p, remote);
                return Now { collect (p, nullptr), currentFiles (p) }; // lo que hay ahora es lo de allí
            },
            [this, remote, sha, theirs, remoteDeleted, finish] (Now now)
            {
                lastPushedHash = now.hash;
                host.props->setValue ("sincronizadoHuella", now.hash);
                host.props->setValue ("sincronizadoEn", theirs);
                rememberSyncedFiles (now.files);
                rememberRemote (sha, remoteDeleted);
                if (host.applied) host.applied();
                finish (txt ("Al día: traído desde ") + remote.getProperty ("nombreDispositivo", "?").toString()
                        + " (" + juce::Time ((juce::int64) theirs).formatted ("%d/%m %H:%M") + ")");
            });
            return;
        }
        if (remote.isObject() && ! localChanged)
        {
            rememberRemote (sha, remoteDeleted);
            finish (txt ("Al día"));
            return;
        }
        auto pushed = [finish] (bool ok2, juce::String error2)
        {
            finish (ok2 ? txt ("Al día: subido ahora (") + juce::Time::getCurrentTime().formatted ("%H:%M") + ")"
                        : txt ("No se pudo subir: ") + error2);
        };
        if (seen && host.props->getBoolValue ("sincronizadoAjenos", false))
        {
            // Allí hay cosas de otros que aquí no se sincronizan: hace falta tenerlas delante para no perderlas
            host.props->setValue ("sincronizadoSha", juce::String());
            fetch ([this, pushed] (juce::var full, juce::String fullSha, juce::String error3)
            {
                if (error3.isNotEmpty()) { pushed (false, error3); return; }
                push (fullSha, full, pushed);
            });
            return;
        }
        push (sha, remote, pushed);
    });
}

void SettingsSync::start()
{
    // Al arrancar se trae (si hay algo más nuevo) o se sube; luego, cada 20 s se mira si algo cambió
    // aquí (se sube) y cada 5 minutos si cambió allí (se trae)
    lastPushedHash = host.props->getValue ("sincronizadoHuella");
    if (! host.props->containsKey ("sincronizadoArchivos"))
        rememberSyncedFiles (currentFiles (plan())); // desde aquí, lo que se borre se anota para borrarlo en los demás
    syncNow();
    startTimer (20000);
}

void SettingsSync::timerCallback()
{
    if (busy || checking) return;
    ++ticks;
    checking = true;
    inBackground<juce::String> (alive, [p = plan()] { return collect (p, nullptr); }, [this] (juce::String hash)
    {
        checking = false;
        // Mientras se está cambiando algo (un tema, deslizador a deslizador), se espera a que se quede quieto
        const bool settled = hash == lastSeenHash;
        lastSeenHash = hash;
        if ((hash != lastPushedHash && settled) || ticks % 15 == 0 || host.props->getValue ("sincronizarTraer").isNotEmpty())
            syncNow();
    });
}

//==============================================================================
namespace
{
struct SyncPanel : juce::Component, private juce::Timer
{
    SettingsSync& sync;
    juce::Label intro, status;
    juce::OwnedArray<juce::ToggleButton> boxes;
    juce::TextButton now { txt ("Sincronizar ahora") };
    explicit SyncPanel (SettingsSync& s) : sync (s)
    {
        intro.setJustificationType (juce::Justification::topLeft);
        intro.setText (txt ("Lo que elijas queda igual en los equipos (este programa, la web, el móvil) donde también esté elegido, con la misma cuenta "
                            "de Social. Se guarda en tu espacio en Social (el repositorio público msrs-biblioteca), en "
                            "«ajustes-sincronizados.json»: cualquiera podría verlo. Gana lo último que se cambió."),
                       juce::dontSendNotification);
        addAndMakeVisible (intro);
        for (auto& g : SettingsSync::groups())
        {
            auto* b = boxes.add (new juce::ToggleButton (txt (g.name) + (g.always ? txt (" (siempre)") : juce::String())));
            b->setToggleState (sync.groupOn (g), juce::dontSendNotification);
            b->setEnabled (! g.always);
            b->onClick = [this, b, &g]
            {
                sync.setGroupOn (g, b->getToggleState());
                if (b->getToggleState()) now.onClick(); // (ya: lo de los demás se ve en cuanto llega)
            };
            b->setTooltip (txt ("Solo para este equipo: en cada uno se elige lo suyo"));
            addAndMakeVisible (b);
        }
        status.setText (sync.status(), juce::dontSendNotification);
        addAndMakeVisible (status);
        now.onClick = [this]
        {
            status.setText (txt ("Sincronizando..."), juce::dontSendNotification);
            juce::Component::SafePointer<SyncPanel> safe (this);
            sync.syncNow ([safe] (juce::String s) { if (safe != nullptr) safe->status.setText (s, juce::dontSendNotification); });
        };
        addAndMakeVisible (now);
        setSize (560, 120 + 28 * (int) boxes.size() + 80);
        startTimer (1000);
    }
    void timerCallback() override { if (! sync.status().isEmpty() && status.getText() != txt ("Sincronizando...")) status.setText (sync.status(), juce::dontSendNotification); }
    void paint (juce::Graphics& g) override { style::fillSurface (g, style::windowFace(), getLocalBounds()); }
    void resized() override
    {
        auto r = getLocalBounds().reduced (14);
        intro.setBounds (r.removeFromTop (80));
        r.removeFromTop (6);
        for (auto* b : boxes)
            b->setBounds (r.removeFromTop (28));
        r.removeFromTop (10);
        auto line = r.removeFromTop (30);
        now.setBounds (line.removeFromRight (170));
        status.setBounds (line);
    }
};
} // namespace

std::unique_ptr<juce::Component> SettingsSync::createPanel (SettingsSync& s) { return std::make_unique<SyncPanel> (s); }
} // namespace ss
