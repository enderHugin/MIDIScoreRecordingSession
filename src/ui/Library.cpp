// Library.cpp
#include "Library.h"
#include "../util/FastBase64.h"
#if JUCE_WASM
 #include <emscripten.h>
#endif

namespace ss::library
{
juce::StringArray extensionsOf (Category c)
{
    switch (c)
    {
        case Category::Themes:      return { ".tema" };
        case Category::Instruments: return { ".muestras", ".sonidofm", ".syx", ".aditivo", ".wav", ".aif", ".aiff", ".flac", ".xi", ".iti", ".its", ".s3i", ".iff", ".8svx" };
        case Category::Music:       break;
    }
    return { ".mid", ".midi", ".kar", ".session" };
}

Category categoryOfFile (const juce::String& path)
{
    const auto name = path.fromLastOccurrenceOf ("/", false, false).toLowerCase();
    for (auto c : { Category::Themes, Category::Instruments })
        for (auto& e : extensionsOf (c))
            if (name.endsWith (e))
                return c;
    return Category::Music;
}

juce::String rootOf (Category c)
{
    return c == Category::Themes ? "temas" : c == Category::Instruments ? "instrumentos" : "";
}

bool folderIn (Category c, const juce::String& folder)
{
    const auto first = folder.upToFirstOccurrenceOf ("/", false, false);
    if (first == limboRoot)
        return false; // lo del limbo (temas sin dueño) se ve aparte
    if (c == Category::Music)
        return first != rootOf (Category::Themes) && first != rootOf (Category::Instruments);
    return first == rootOf (c) && folder.contains ("/"); // la raíz de la clase no es una carpeta más
}

juce::String Client::encodePath (const juce::String& path)
{
    juce::StringArray parts;
    parts.addTokens (path, "/", {});
    for (auto& p : parts)
        p = juce::URL::addEscapeChars (p, false);
    return parts.joinIntoString ("/");
}

juce::StringPairArray Client::headers (bool json) const
{
    juce::StringPairArray h;
    h.set ("Accept", "application/vnd.github+json");
    h.set ("X-GitHub-Api-Version", "2022-11-28");
   #if ! JUCE_WASM
    h.set ("User-Agent", "MIDIScoreRecordingSession");
   #endif
    if (token.isNotEmpty())
        h.set ("Authorization", "Bearer " + token);
    if (json)
        h.set ("Content-Type", "application/json");
    return h;
}

juce::String Client::errorText (const web::Response& r)
{
    if (r.status == 0)
    {
       #if JUCE_LINUX
        // Sin libcurl en el sistema no hay HTTPS (y nada de internet funciona): se dice qué instalar
        if (! web::httpsAvailable())
            return juce::String::fromUTF8 ("No hay conexión con GitHub: a este Linux le falta libcurl. "
                                           "Se instala con: sudo apt install libcurl3-gnutls ca-certificates");
       #endif
        return juce::String::fromUTF8 ("No hay conexión con GitHub.");
    }
    const auto msg = r.json().getProperty ("message", {}).toString();
    if (r.status == 401)
        return juce::String::fromUTF8 ("GitHub no acepta el token (¿caducado o mal copiado?).");
    if (r.status == 403 && msg.containsIgnoreCase ("rate limit"))
        return juce::String::fromUTF8 ("GitHub limita las consultas sin cuenta (60 por hora). Conecta tu cuenta o espera un rato.");
    return "GitHub: " + juce::String (r.status) + (msg.isNotEmpty() ? " - " + msg : juce::String());
}

std::function<juce::String (const juce::String&)>& Client::knownLogin()
{
    static std::function<juce::String (const juce::String&)> f;
    return f;
}

std::function<void (const juce::String&, const juce::String&)>& Client::rememberLogin()
{
    static std::function<void (const juce::String&, const juce::String&)> f;
    return f;
}

void Client::verify (std::function<void (juce::String, juce::String)> done) { verify (std::move (done), 0); }

void Client::verify (std::function<void (juce::String, juce::String)> done, int attempt)
{
    web::request ("GET", api + "/user", headers(), {}, [this, here = alive.watch(), done, attempt, asked = token] (web::Response r)
    {
        if (here.expired()) return; // (la ventana que lo pidió ya se ha cerrado)
        const auto login = r.ok() ? r.json().getProperty ("login", {}).toString() : juce::String();
        if (login.isNotEmpty())
        {
            me = login;
            if (rememberLogin()) rememberLogin() (asked, login);
            done (me, {});
            return;
        }
        // Un fallo pasajero (un instante sin wifi al despertar, GitHub ocupado) no es un «no»: se pregunta otra
        // vez, y si sigue sin poderse, la cuenta es la que era. Un 401 tampoco se cree a la primera
        const bool rejected = r.status == 401;
        const auto known = ! rejected && knownLogin() ? knownLogin() (asked) : juce::String();
        if (known.isNotEmpty())
        {
            me = known;
            done (me, {});
            return;
        }
        if (attempt < (rejected ? 1 : 2))
        {
            juce::Timer::callAfterDelay (1500 * (attempt + 1), [this, here, done, attempt] { if (! here.expired()) verify (done, attempt + 1); });
            return;
        }
        done ({}, r.ok() ? juce::String ("GitHub no ha dicho el usuario.") : errorText (r));
    });
}

void Client::listUsers (std::function<void (juce::StringArray, juce::String)> done)
{
    web::request ("GET", api + "/search/repositories?q=topic:" + juce::String (repoName) + "&per_page=100", headers(), {},
                  [this, here = alive.watch(), done] (web::Response r)
    {
        if (here.expired()) return; // (la ventana que lo pidió ya se ha cerrado)
        juce::StringArray users;
        if (me.isNotEmpty())
            users.add (me);
        juce::String error;
        if (r.ok())
        {
            const auto json = r.json();
            const auto list = json.getProperty ("items", {});
            if (auto* items = list.getArray())
                for (auto& it : *items)
                    if (it.getProperty ("name", {}).toString() == repoName)
                        users.addIfNotAlreadyThere (it.getProperty ("owner", {}).getProperty ("login", {}).toString());
        }
        else
            error = errorText (r);
        users.removeEmptyStrings();
        done (users, error);
    });
}

void Client::listFiles (const juce::String& owner, std::function<void (std::vector<Entry>, juce::StringArray, juce::String)> done)
{
    web::request ("GET", api + "/repos/" + owner + "/" + repoName + "/git/trees/HEAD?recursive=1", headers(), {},
                  [owner, done] (web::Response r)
    {
        std::vector<Entry> files;
        juce::StringArray folders;
        if (r.status == 404 || r.status == 409) // sin biblioteca todavía, o vacía
        {
            done (files, folders, {});
            return;
        }
        if (! r.ok()) { done (files, folders, errorText (r)); return; }
        const auto json = r.json();
        const auto entries = json.getProperty ("tree", {});
        if (auto* tree = entries.getArray())
            for (auto& t : *tree)
            {
                const auto path = t.getProperty ("path", {}).toString();
                const auto type = t.getProperty ("type", {}).toString();
                if (type == "tree")
                {
                    folders.addIfNotAlreadyThere (path);
                    continue;
                }
                if (type != "blob")
                    continue;
                const auto name = path.fromLastOccurrenceOf ("/", false, false).toLowerCase();
                bool known = false;
                for (auto c : { Category::Music, Category::Themes, Category::Instruments })
                    for (auto& e : extensionsOf (c))
                        known = known || name.endsWith (e);
                if (! known)
                    continue;
                Entry e;
                e.owner = owner;
                e.path = path;
                e.sha = t.getProperty ("sha", {}).toString();
                e.size = (juce::int64) t.getProperty ("size", 0);
                files.push_back (e);
            }
        std::sort (files.begin(), files.end(), [] (const Entry& a, const Entry& b) { return a.path.compareNatural (b.path) < 0; });
        folders.sortNatural();
        done (files, folders, {});
    });
}

void Client::requestFor (const Entry& e, juce::String& url, juce::StringPairArray& h) const
{
    // Con cuenta, por la API (exacto al momento); sin ella, por raw (sin límite de consultas)
    const bool viaApi = token.isNotEmpty() && e.sha.isNotEmpty();
    url = viaApi ? api + "/repos/" + e.owner + "/" + repoName + "/git/blobs/" + e.sha : publicUrl (e);
    // Por raw, sin cabeceras: con la de la cuenta (o la de la versión de la API) el navegador pregunta
    // antes (CORS) y raw.githubusercontent.com lo rechaza: «No hay conexión con GitHub» en la web
    h = viaApi ? headers() : juce::StringPairArray();
    if (viaApi)
        h.set ("Accept", "application/vnd.github.raw+json");
}

juce::String Client::publicUrl (const Entry& e) const
{
    return raw + "/" + e.owner + "/" + repoName + "/HEAD/" + encodePath (e.path);
}

void Client::download (const Entry& e, const juce::File& dest, std::function<void (bool, juce::String)> done)
{
    juce::String url;
    juce::StringPairArray h;
    requestFor (e, url, h);
    web::request ("GET", url, h, {}, [dest, done] (web::Response r)
    {
        if (! r.ok() || r.data.getSize() == 0) { done (false, errorText (r)); return; }
        dest.getParentDirectory().createDirectory();
        done (dest.replaceWithData (r.data.getData(), r.data.getSize()), {});
    });
}

void Client::ensureRepo (std::function<void (bool, juce::String)> done)
{
    if (! canWrite()) { done (false, juce::String::fromUTF8 ("Conecta tu cuenta de GitHub para escribir.")); return; }
    web::request ("GET", api + "/repos/" + me + "/" + repoName, headers(), {}, [this, here = alive.watch(), done] (web::Response r)
    {
        if (here.expired()) return; // (la ventana que lo pidió ya se ha cerrado)
        if (r.ok()) { done (true, {}); return; }
        if (r.status != 404) { done (false, errorText (r)); return; }
        auto* o = new juce::DynamicObject();
        o->setProperty ("name", repoName);
        o->setProperty ("description", juce::String::fromUTF8 ("Biblioteca de MIDIs de MIDI Score Recording Session"));
        o->setProperty ("auto_init", true);
        o->setProperty ("has_issues", false);
        o->setProperty ("has_wiki", false);
        const auto body = juce::JSON::toString (juce::var (o), true);
        web::request ("POST", api + "/user/repos", headers (true), juce::MemoryBlock (body.toRawUTF8(), body.getNumBytesAsUTF8()),
                      [this, here = alive.watch(), done] (web::Response created)
        {
            if (here.expired()) return; // (la ventana que lo pidió ya se ha cerrado)
            if (! created.ok()) { done (false, errorText (created)); return; }
            // El tema hace que los demás la encuentren
            const juce::String topics = "{\"names\":[\"" + juce::String (repoName) + "\"]}";
            web::request ("PUT", api + "/repos/" + me + "/" + repoName + "/topics", headers (true),
                          juce::MemoryBlock (topics.toRawUTF8(), topics.getNumBytesAsUTF8()),
                          [done] (web::Response t) { done (t.ok(), t.ok() ? juce::String() : errorText (t)); });
        });
    });
}

void Client::upload (const juce::String& path, const juce::MemoryBlock& data, const juce::String& sha, const juce::String& message,
                     std::function<void (bool, juce::String, juce::String)> done, web::Progress progress)
{
    // Preparar el cuerpo (el archivo en base64, dentro de un JSON) cuesta lo suyo con varios MB: en otro hilo
    const auto url = api + "/repos/" + me + "/" + repoName + "/contents/" + encodePath (path);
    juce::Thread::launch ([url, head = headers (true), data, sha, message, done = std::move (done), progress = std::move (progress)]
    {
        auto body = std::make_shared<juce::MemoryBlock>();
        const auto start = "{\"message\":" + juce::JSON::toString (juce::var (message), true)
                           + (sha.isNotEmpty() ? ",\"sha\":" + juce::JSON::toString (juce::var (sha), true) : juce::String()) + ",\"content\":\"";
        body->append (start.toRawUTF8(), start.getNumBytesAsUTF8());
        base64::appendStandard (*body, data.getData(), data.getSize());
        body->append ("\"}", 2);
        juce::MessageManager::callAsync ([url, head, body, done, progress]
        {
            web::request ("PUT", url, head, *body, [done] (web::Response r)
            {
                if (! r.ok()) { done (false, {}, errorText (r)); return; }
                done (true, r.json().getProperty ("content", {}).getProperty ("sha", {}).toString(), {});
            }, progress);
        });
    });
}

void Client::readText (const juce::String& owner, const juce::String& path, std::function<void (bool, juce::String, juce::String)> done)
{
    if (owner == me && token.isNotEmpty())
    {
        const auto blobs = api + "/repos/" + owner + "/" + repoName + "/git/blobs/";
        web::request ("GET", api + "/repos/" + owner + "/" + repoName + "/contents/" + encodePath (path), headers(), {},
                      [done, blobs, head = headers()] (web::Response r)
        {
            if (! r.ok()) { done (false, {}, {}); return; }
            const auto v = r.json();
            if (const auto sha = v.getProperty ("sha", {}).toString(); v.getProperty ("content", {}).toString().isEmpty() && (juce::int64) v.getProperty ("size", 0) > 0)
            {
                // De más de 1 MB no da el contenido: se pide aparte
                web::request ("GET", blobs + sha, head, {}, [done, sha] (web::Response b)
                {
                    juce::MemoryOutputStream decoded;
                    juce::Base64::convertFromBase64 (decoded, b.json().getProperty ("content", {}).toString().removeCharacters ("\n"));
                    done (b.ok(), decoded.toString(), sha);
                });
                return;
            }
            juce::MemoryOutputStream decoded;
            juce::Base64::convertFromBase64 (decoded, v.getProperty ("content", {}).toString().removeCharacters ("\n"));
            done (true, decoded.toString(), v.getProperty ("sha", {}).toString());
        });
        return;
    }
    web::request ("GET", raw + "/" + owner + "/" + repoName + "/HEAD/" + encodePath (path), {}, {},
                  [done] (web::Response r) { done (r.ok(), r.ok() ? r.text() : juce::String(), {}); });
}

void Client::remove (const juce::String& path, const juce::String& sha, std::function<void (bool, juce::String)> done)
{
    auto* o = new juce::DynamicObject();
    o->setProperty ("message", "Quitar " + path);
    o->setProperty ("sha", sha);
    const auto body = juce::JSON::toString (juce::var (o), true);
    web::request ("DELETE", api + "/repos/" + me + "/" + repoName + "/contents/" + encodePath (path), headers (true),
                  juce::MemoryBlock (body.toRawUTF8(), body.getNumBytesAsUTF8()),
                  [done] (web::Response r) { done (r.ok(), r.ok() ? juce::String() : errorText (r)); });
}

void Client::rewrite (std::function<bool (juce::String&)> change, const juce::String& message, std::function<void (bool, juce::String)> done)
{
    // Con los datos de git (sin bajar ni subir el contenido de ningún archivo): la rama, su último
    // cambio y su árbol; un árbol nuevo con las rutas cambiadas; un cambio con ese árbol; y la rama, a él
    if (! canWrite()) { done (false, juce::String::fromUTF8 ("Conecta tu cuenta de GitHub para escribir.")); return; }
    const auto repo = api + "/repos/" + me + "/" + repoName;
    web::request ("GET", repo, headers(), {}, [this, here = alive.watch(), repo, change, message, done] (web::Response r)
    {
        if (here.expired()) return; // (la ventana que lo pidió ya se ha cerrado)
        if (! r.ok()) { done (false, errorText (r)); return; }
        const auto branch = r.json().getProperty ("default_branch", "main").toString();
        web::request ("GET", repo + "/git/ref/heads/" + branch, headers(), {}, [this, here = alive.watch(), repo, branch, change, message, done] (web::Response ref)
        {
            if (here.expired()) return; // (la ventana que lo pidió ya se ha cerrado)
            if (! ref.ok()) { done (false, errorText (ref)); return; }
            const auto head = ref.json().getProperty ("object", {}).getProperty ("sha", {}).toString();
            web::request ("GET", repo + "/git/trees/" + head + "?recursive=1", headers(), {},
                          [this, here = alive.watch(), repo, branch, head, change, message, done] (web::Response tree)
            {
                if (here.expired()) return; // (la ventana que lo pidió ya se ha cerrado)
                if (! tree.ok()) { done (false, errorText (tree)); return; }
                juce::Array<juce::var> entries;
                const auto json = tree.json();
                const auto all = json.getProperty ("tree", {});
                if (auto* list = all.getArray())
                    for (auto& t : *list)
                    {
                        if (t.getProperty ("type", {}).toString() == "tree")
                            continue; // las carpetas salen solas de las rutas de los archivos
                        auto path = t.getProperty ("path", {}).toString();
                        if (! change (path))
                            continue;
                        auto* o = new juce::DynamicObject();
                        o->setProperty ("path", path);
                        o->setProperty ("mode", t.getProperty ("mode", "100644"));
                        o->setProperty ("type", t.getProperty ("type", "blob"));
                        o->setProperty ("sha", t.getProperty ("sha", {}));
                        entries.add (juce::var (o));
                    }
                auto* body = new juce::DynamicObject();
                body->setProperty ("tree", entries);
                const auto treeJson = juce::JSON::toString (juce::var (body), true);
                web::request ("POST", repo + "/git/trees", headers (true), juce::MemoryBlock (treeJson.toRawUTF8(), treeJson.getNumBytesAsUTF8()),
                              [this, here = alive.watch(), repo, branch, head, message, done] (web::Response made)
                {
                    if (here.expired()) return; // (la ventana que lo pidió ya se ha cerrado)
                    if (! made.ok()) { done (false, errorText (made)); return; }
                    auto* c = new juce::DynamicObject();
                    c->setProperty ("message", message);
                    c->setProperty ("tree", made.json().getProperty ("sha", {}));
                    c->setProperty ("parents", juce::Array<juce::var> { juce::var (head) });
                    const auto commitJson = juce::JSON::toString (juce::var (c), true);
                    web::request ("POST", repo + "/git/commits", headers (true), juce::MemoryBlock (commitJson.toRawUTF8(), commitJson.getNumBytesAsUTF8()),
                                  [this, here = alive.watch(), repo, branch, done] (web::Response commit)
                    {
                        if (here.expired()) return; // (la ventana que lo pidió ya se ha cerrado)
                        if (! commit.ok()) { done (false, errorText (commit)); return; }
                        auto* u = new juce::DynamicObject();
                        u->setProperty ("sha", commit.json().getProperty ("sha", {}));
                        const auto refJson = juce::JSON::toString (juce::var (u), true);
                        web::request ("PATCH", repo + "/git/refs/heads/" + branch, headers (true),
                                      juce::MemoryBlock (refJson.toRawUTF8(), refJson.getNumBytesAsUTF8()),
                                      [done] (web::Response moved) { done (moved.ok(), moved.ok() ? juce::String() : errorText (moved)); });
                    });
                });
            });
        });
    });
}

void Client::avatar (const juce::String& login, std::function<void (juce::Image)> done)
{
    static std::map<juce::String, juce::Image> cache;
    if (auto it = cache.find (login); it != cache.end())
    {
        done (it->second);
        return;
    }
    web::request ("GET", avatars + "/" + juce::URL::addEscapeChars (login, false) + "?s=64", {}, {},
                  [login, done] (web::Response r)
    {
        juce::Image img;
        if (r.ok())
            img = juce::ImageFileFormat::loadFrom (r.data.getData(), r.data.getSize());
        cache[login] = img;
        done (img);
    });
}

void Client::ratingsOf (const juce::String& owner, std::function<void (std::map<juce::String, int>, juce::String)> done)
{
    auto parse = [] (const juce::var& v)
    {
        std::map<juce::String, int> out;
        if (auto* obj = v.getDynamicObject())
            for (auto& p : obj->getProperties())
                if (const int stars = (int) p.value; stars >= 1 && stars <= 5)
                    out[p.name.toString()] = stars;
        return out;
    };
    if (owner == me && token.isNotEmpty())
    {
        // Las propias, por la API: al día y con su sha (para poder cambiarlas)
        web::request ("GET", api + "/repos/" + owner + "/" + repoName + "/contents/" + ratingsFile, headers(), {},
                      [parse, done] (web::Response r)
        {
            if (! r.ok()) { done ({}, {}); return; }
            const auto v = r.json();
            juce::MemoryOutputStream decoded;
            juce::Base64::convertFromBase64 (decoded, v.getProperty ("content", {}).toString().removeCharacters ("\n"));
            done (parse (juce::JSON::parse (decoded.toString())), v.getProperty ("sha", {}).toString());
        });
        return;
    }
    web::request ("GET", raw + "/" + owner + "/" + repoName + "/HEAD/" + ratingsFile, {}, {}, [parse, done] (web::Response r)
    {
        done (r.ok() ? parse (r.json()) : std::map<juce::String, int>(), {});
    });
}
juce::String shareLink (const Entry& e, bool autoplay)
{
    juce::String encoded;
    for (auto part : juce::StringArray::fromTokens (e.owner + "/" + e.path, "/", {}))
        encoded << (encoded.isEmpty() ? "" : "/") << juce::URL::addEscapeChars (part, true);
    return "https://enderhugin.github.io/MIDIScoreRecordingSession/app/?obra=" + encoded + (autoplay ? "&reproducir=1" : "");
}

bool linkedWork (Entry& e, bool& autoplay)
{
   #if JUCE_WASM
    char* s = (char*) EM_ASM_PTR ({
        const p = new URLSearchParams (location.search);
        const obra = p.get ('obra') || p.get ('file') || '';
        const play = p.get ('reproducir') || p.get ('autoplay') || '';
        return stringToNewUTF8 (obra + '\n' + play);
    });
    const auto text = juce::String::fromUTF8 (s);
    free (s);
    const auto obra = text.upToFirstOccurrenceOf ("\n", false, false).trim();
    const auto play = text.fromFirstOccurrenceOf ("\n", false, false).trim();
   #else
    const auto obra = juce::SystemStats::getEnvironmentVariable ("MSRS_OBRA", {});
    const auto play = juce::SystemStats::getEnvironmentVariable ("MSRS_REPRODUCIR", {});
   #endif
    if (! obra.containsChar ('/') || obra.contains (".."))
        return false;
    e.owner = obra.upToFirstOccurrenceOf ("/", false, false);
    e.path = obra.fromFirstOccurrenceOf ("/", false, false);
    e.sha = {};
    autoplay = play.isNotEmpty() && play != "0" && play != "false" && play != "no";
    return e.owner.isNotEmpty() && e.path.isNotEmpty();
}
} // namespace ss::library
