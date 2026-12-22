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
#include <map>

namespace ss
{
const std::vector<SettingsSync::Group>& SettingsSync::groups()
{
    static const std::vector<Group> g {
        { "temas", "Temas (los tuyos y el que usas)", {}, { "tema.json", "temas" }, true },
        { "instrumentos", "Instrumentos (tus sonidos del sintetizador FM)", {}, { "sonidos" }, true },
        { "tamanos", "Tamaños (zoom de la partitura, los botones, el mezclador y la paleta)",
          { "scoreZoom", "toolbarZoom", "mixerZoom", "paletteZoom" }, {} },
        { "aspecto", "Aspecto (barra y mezclador encogidos, mezclador visible, tema de cada obra)",
          { "toolbarCompact", "mixerCompact", "showMixer", "useSongTheme" }, {} },
        { "reproduccion", "Reproducción y edición (desde dónde suena, metrónomo, seguir las notas, pegar...)",
          { "playFrom", "playFollowsEdit", "metronome", "metronomeOnlyRecording", "metronomeSound", "metronomeVolume", "metronomeAccent", "splitAtMiddleC", "leadIn", "followNotes", "showMeters",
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
    return g.always || host.props->getBoolValue (juce::String ("sincronizar.") + g.id, false);
}

void SettingsSync::setGroupOn (const Group& g, bool on)
{
    host.props->setValue (juce::String ("sincronizar.") + g.id, on);
    host.props->saveIfNeeded();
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

/** Los archivos (de una carpeta, todos), al objeto out (si no es nulo) y a la huella. La huella va por
    el contenido (no por la fecha: al traerlos de otro dispositivo cambia la fecha y no el contenido),
    pero solo se vuelve a leer un archivo si cambió su tamaño o su fecha. */
void addFiles (const juce::File& base, const juce::File& f, juce::DynamicObject* out, juce::String& hash)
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
    auto& c = digestCache()[f.getFullPathName()];
    const auto size = f.getSize(), time = f.getLastModificationTime().toMilliseconds();
    juce::MemoryBlock data;
    if (out != nullptr || c.size != size || c.time != time)
    {
        if (! f.loadFileAsData (data))
            return;
        c = { size, time, juce::SHA256 (data).toHexString().substring (0, 16) };
    }
    if (out != nullptr)
        out->setProperty (rel, ss::base64::encode (data));
    hash << rel << ":" << c.digest << ";";
}
} // namespace

juce::var SettingsSync::collect (juce::String& hash, bool withContent)
{
    hash.clear();
    auto* root = new juce::DynamicObject();
    auto* files = new juce::DynamicObject();
    auto* opts = new juce::DynamicObject();
    juce::StringArray groupIds;
    for (auto& g : groups())
    {
        if (! groupOn (g)) continue;
        groupIds.add (g.id);
        for (auto* k : g.keys)
            if (host.props->containsKey (k))
            {
                opts->setProperty (k, host.props->getValue (k));
                hash << k << "=" << host.props->getValue (k) << ";";
            }
        for (auto* f : g.files)
            addFiles (host.stateDir, host.stateDir.getChildFile (f), withContent ? files : nullptr, hash);
    }
    root->setProperty ("formato", 1);
    root->setProperty ("grupos", groupIds.joinIntoString (","));
    root->setProperty ("ajustes", juce::var (opts));
    root->setProperty ("archivos", juce::var (files));
    return juce::var (root);
}

juce::StringArray SettingsSync::currentFiles()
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
            out.add (f.getRelativePathFrom (host.stateDir).replaceCharacter ('\\', '/'));
    };
    for (auto& g : groups())
        if (groupOn (g))
            for (auto* f : g.files)
                walk (host.stateDir.getChildFile (f));
    return out;
}

juce::StringArray SettingsSync::lastSyncedFiles() const
{
    return juce::StringArray::fromLines (host.props->getValue ("sincronizadoArchivos"));
}

void SettingsSync::rememberSyncedFiles()
{
    host.props->setValue ("sincronizadoArchivos", currentFiles().joinIntoString ("\n"));
    host.props->saveIfNeeded();
}

void SettingsSync::applyDeletions (const juce::var& deleted)
{
    // Lo que se borró en otro aparato se borra aquí (salvo que aquí se haya cambiado después)
    if (auto* obj = deleted.getDynamicObject())
        for (auto& p : obj->getProperties())
        {
            const auto rel = p.name.toString();
            if (rel.contains ("..")) continue;
            const auto f = host.stateDir.getChildFile (rel);
            if (f.existsAsFile() && f.getLastModificationTime().toMilliseconds() < (juce::int64) (double) p.value)
                f.deleteFile();
        }
}

void SettingsSync::apply (const juce::var& v)
{
    applyDeletions (v.getProperty ("borrados", {}));
    // Solo lo de los grupos que este dispositivo también sincroniza
    const auto remoteGroups = juce::StringArray::fromTokens (v.getProperty ("grupos", {}).toString(), ",", {});
    const auto opts = v.getProperty ("ajustes", {});
    const auto files = v.getProperty ("archivos", {});
    for (auto& g : groups())
    {
        if (! groupOn (g) || ! remoteGroups.contains (g.id)) continue;
        for (auto* k : g.keys)
            if (opts.hasProperty (k))
                host.props->setValue (k, opts.getProperty (k, {}));
        if (auto* obj = files.getDynamicObject())
            for (auto& p : obj->getProperties())
            {
                const auto rel = p.name.toString();
                bool inGroup = false;
                for (auto* f : g.files)
                    inGroup |= rel == f || rel.startsWith (juce::String (f) + "/");
                if (! inGroup || rel.contains ("..")) continue;
                juce::MemoryBlock data;
                if (! ss::base64::decode (p.value.toString(), data)) continue;
                auto target = host.stateDir.getChildFile (rel);
                target.getParentDirectory().createDirectory();
                juce::MemoryBlock old;
                if (! target.loadFileAsData (old) || old != data)
                    target.replaceWithData (data.getData(), data.getSize());
            }
    }
    host.props->saveIfNeeded();
    if (host.applied) host.applied();
}

void SettingsSync::withClient (std::function<void (bool)> then)
{
    client.token = host.token ? host.token() : juce::String();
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
        const auto content = meta.getProperty ("content", {}).toString().removeCharacters ("\n");
        if (content.isNotEmpty())
        {
            juce::MemoryOutputStream decoded;
            juce::Base64::convertFromBase64 (decoded, content);
            done (juce::JSON::parse (decoded.toString()), sha, {});
            return;
        }
        // Más de 1 MB: por su blob, tal cual
        auto raw = h;
        raw.set ("Accept", "application/vnd.github.raw");
        web::request ("GET", client.api + "/repos/" + client.me + "/" + library::Client::repoName + "/git/blobs/" + sha, raw, {},
                      [sha, done] (web::Response b)
        {
            if (! b.ok()) { done ({}, sha, "HTTP " + juce::String (b.status)); return; }
            done (juce::JSON::parse (b.text()), sha, {});
        });
    });
}

void SettingsSync::push (const juce::String& sha, const juce::var& remoteDeleted, std::function<void (bool, juce::String)> done)
{
    // Lo borrado en otro aparato, también aquí, antes de subir (si no, se volvería a subir)
    applyDeletions (remoteDeleted);
    juce::String hash;
    auto v = collect (hash, true);
    const auto now = juce::Time::currentTimeMillis();
    // Los borrados: los de antes (hasta 90 días) y lo que había en la última sincronización y ya no está
    auto* deleted = new juce::DynamicObject();
    const auto present = currentFiles();
    if (auto* obj = remoteDeleted.getDynamicObject())
        for (auto& p : obj->getProperties())
            if (! present.contains (p.name.toString()) && now - (juce::int64) (double) p.value < (juce::int64) 90 * 24 * 3600 * 1000)
                deleted->setProperty (p.name, p.value);
    for (auto& rel : lastSyncedFiles())
        if (rel.isNotEmpty() && ! present.contains (rel))
            deleted->setProperty (rel, (double) now);
    if (auto* o = v.getDynamicObject())
    {
        o->setProperty ("borrados", juce::var (deleted));
        o->setProperty ("cuando", now);
        o->setProperty ("dispositivo", deviceId());
        o->setProperty ("nombreDispositivo", deviceName());
    }
    const auto json = juce::JSON::toString (v, true);
    client.ensureRepo ([this, sha, json, hash, now, done] (bool ok, juce::String error)
    {
        if (! ok) { done (false, error); return; }
        client.upload (fileName, juce::MemoryBlock (json.toRawUTF8(), json.getNumBytesAsUTF8()), sha,
                       "Ajustes sincronizados desde " + deviceName(),
                       [this, hash, now, done] (bool ok2, juce::String, juce::String error2)
        {
            if (ok2)
            {
                rememberSyncedFiles();
                lastPushedHash = hash;
                host.props->setValue ("sincronizadoHuella", hash);
                host.props->setValue ("sincronizadoEn", (double) now);
                host.props->saveIfNeeded();
            }
            done (ok2, error2);
        });
    });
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
            const double mine = host.props->getDoubleValue ("sincronizadoEn", 0.0);
            const double theirs = remote.isObject() ? (double) remote.getProperty ("cuando", 0.0) : 0.0;
            const bool fromOther = remote.isObject() && remote.getProperty ("dispositivo", {}).toString() != deviceId();
            juce::String hash;
            collect (hash);
            const bool localChanged = hash != lastPushedHash; // desde la última vez que se subió o se trajo
            if (fromOther && theirs > mine && (! localChanged || mine <= 0.0))
            {
                // Lo de otro dispositivo es más nuevo (y aquí no se ha cambiado nada desde entonces): se trae
                apply (remote);
                rememberSyncedFiles();
                collect (lastPushedHash); // lo que hay ahora es lo de allí
                host.props->setValue ("sincronizadoHuella", lastPushedHash);
                host.props->setValue ("sincronizadoEn", theirs);
                host.props->saveIfNeeded();
                finish (txt ("Al día: traído desde ") + remote.getProperty ("nombreDispositivo", "?").toString()
                        + " (" + juce::Time ((juce::int64) theirs).formatted ("%d/%m %H:%M") + ")");
                return;
            }
            if (remote.isObject() && ! localChanged)
            {
                finish (txt ("Al día"));
                return;
            }
            push (sha, remote.getProperty ("borrados", {}), [finish] (bool ok2, juce::String error2)
            {
                finish (ok2 ? txt ("Al día: subido ahora (") + juce::Time::getCurrentTime().formatted ("%H:%M") + ")"
                            : txt ("No se pudo subir: ") + error2);
            });
        });
    });
}

void SettingsSync::start()
{
    // Al arrancar se trae (si hay algo más nuevo) o se sube; luego, cada 20 s se mira si algo cambió
    // aquí (se sube) y cada 5 minutos si cambió allí (se trae)
    lastPushedHash = host.props->getValue ("sincronizadoHuella");
    if (! host.props->containsKey ("sincronizadoArchivos"))
        rememberSyncedFiles(); // desde aquí, lo que se borre se anota para borrarlo en los demás
    syncNow();
    startTimer (20000);
}

void SettingsSync::timerCallback()
{
    if (busy) return;
    ++ticks;
    juce::String hash;
    collect (hash);
    if (hash != lastPushedHash || ticks % 15 == 0)
        syncNow();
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
        intro.setText (txt ("Lo que elijas queda igual en todos tus dispositivos (este programa, la web, el móvil) con la misma cuenta "
                            "de Social. Se guarda en tu espacio en Social (el repositorio público msrs-biblioteca), en "
                            "«ajustes-sincronizados.json»: cualquiera podría verlo. Gana lo último que se cambió."),
                       juce::dontSendNotification);
        addAndMakeVisible (intro);
        for (auto& g : SettingsSync::groups())
        {
            auto* b = boxes.add (new juce::ToggleButton (txt (g.name) + (g.always ? txt (" (siempre)") : juce::String())));
            b->setToggleState (sync.groupOn (g), juce::dontSendNotification);
            b->setEnabled (! g.always);
            b->onClick = [this, b, &g] { sync.setGroupOn (g, b->getToggleState()); };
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

void SettingsSync::showWindow (SettingsSync& s, juce::Component* centreAround)
{
    juce::DialogWindow::LaunchOptions o;
    o.content.setOwned (new SyncPanel (s));
    o.dialogTitle = txt ("Ajustes iguales en todos tus dispositivos");
    o.dialogBackgroundColour = style::windowBackground();
    o.escapeKeyTriggersCloseButton = true;
    o.useNativeTitleBar = false;
    o.resizable = false;
    o.componentToCentreAround = centreAround;
    style::launchDialog (o);
}
} // namespace ss
