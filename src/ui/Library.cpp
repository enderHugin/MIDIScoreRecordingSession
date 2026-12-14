// Library.cpp
#include "Library.h"

namespace ss::library
{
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
        return juce::String::fromUTF8 ("No hay conexión con GitHub.");
    const auto msg = r.json().getProperty ("message", {}).toString();
    if (r.status == 401)
        return juce::String::fromUTF8 ("GitHub no acepta el token (¿caducado o mal copiado?).");
    if (r.status == 403 && msg.containsIgnoreCase ("rate limit"))
        return juce::String::fromUTF8 ("GitHub limita las consultas sin cuenta (60 por hora). Conecta tu cuenta o espera un rato.");
    return "GitHub: " + juce::String (r.status) + (msg.isNotEmpty() ? " - " + msg : juce::String());
}

void Client::verify (std::function<void (juce::String, juce::String)> done)
{
    web::request ("GET", api + "/user", headers(), {}, [this, done] (web::Response r)
    {
        if (! r.ok()) { done ({}, errorText (r)); return; }
        me = r.json().getProperty ("login", {}).toString();
        done (me, me.isEmpty() ? juce::String ("GitHub no ha dicho el usuario.") : juce::String());
    });
}

void Client::listUsers (std::function<void (juce::StringArray, juce::String)> done)
{
    web::request ("GET", api + "/search/repositories?q=topic:" + juce::String (repoName) + "&per_page=100", headers(), {},
                  [this, done] (web::Response r)
    {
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
                if (! (name.endsWith (".mid") || name.endsWith (".midi") || name.endsWith (".kar") || name.endsWith (".session") || name.endsWith (".tema")))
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

void Client::download (const Entry& e, const juce::File& dest, std::function<void (bool, juce::String)> done)
{
    // Con cuenta, por la API (exacto al momento); sin ella, por raw (sin límite de consultas)
    const bool viaApi = token.isNotEmpty() && e.sha.isNotEmpty();
    const auto url = viaApi ? api + "/repos/" + e.owner + "/" + repoName + "/git/blobs/" + e.sha
                            : raw + "/" + e.owner + "/" + repoName + "/HEAD/" + encodePath (e.path);
    auto h = headers();
    if (viaApi)
        h.set ("Accept", "application/vnd.github.raw+json");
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
    web::request ("GET", api + "/repos/" + me + "/" + repoName, headers(), {}, [this, done] (web::Response r)
    {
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
                      [this, done] (web::Response created)
        {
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
                     std::function<void (bool, juce::String, juce::String)> done)
{
    auto* o = new juce::DynamicObject();
    o->setProperty ("message", message);
    o->setProperty ("content", juce::Base64::toBase64 (data.getData(), data.getSize()));
    if (sha.isNotEmpty())
        o->setProperty ("sha", sha);
    const auto body = juce::JSON::toString (juce::var (o), true);
    web::request ("PUT", api + "/repos/" + me + "/" + repoName + "/contents/" + encodePath (path), headers (true),
                  juce::MemoryBlock (body.toRawUTF8(), body.getNumBytesAsUTF8()), [done] (web::Response r)
    {
        if (! r.ok()) { done (false, {}, errorText (r)); return; }
        done (true, r.json().getProperty ("content", {}).getProperty ("sha", {}).toString(), {});
    });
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
} // namespace ss::library
