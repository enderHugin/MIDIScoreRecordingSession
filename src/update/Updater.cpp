// Updater.cpp
#include "Updater.h"
#include "../util/Store.h"
#include <juce_cryptography/juce_cryptography.h>

namespace ss
{
namespace
{
juce::String T (const char* utf8) { return juce::String::fromUTF8 (utf8); }

constexpr int64_t kMaxJson = 262144;
constexpr int64_t kMaxFile = 64 * 1048576;
constexpr int kKeepBackups = 5;

juce::var readJson (const juce::File& f)
{
    if (! f.existsAsFile())
        return {};
    return juce::JSON::parse (f.loadFileAsString());
}

bool writeJson (const juce::File& f, const juce::var& v)
{
    f.getParentDirectory().createDirectory();
    auto tmp = f.getSiblingFile (f.getFileName() + ".tmp");
    if (! tmp.replaceWithText (juce::JSON::toString (v)))
        return false;
    return tmp.moveFileTo (f);
}

juce::DynamicObject* obj (juce::var& v)
{
    if (v.getDynamicObject() == nullptr)
        v = juce::var (new juce::DynamicObject());
    return v.getDynamicObject();
}

/** Nombre de un archivo del zip: sin rutas absolutas ni "..". */
bool safeName (const juce::String& n)
{
    if (n.isEmpty() || n.startsWithChar ('/') || n.startsWithChar ('\\') || n.containsChar (':'))
        return false;
    for (auto& part : juce::StringArray::fromTokens (n.replaceCharacter ('\\', '/'), "/", ""))
        if (part == ".." || part == ".")
            return false;
    return true;
}

juce::StringArray filesUnder (const juce::File& folder)
{
    juce::StringArray names;
    for (const auto& e : juce::RangedDirectoryIterator (folder, true, "*", juce::File::findFiles))
        names.add (e.getFile().getRelativePathFrom (folder).replaceCharacter ('\\', '/'));
    names.sort (true);
    return names;
}
} // namespace

Updater::Updater (juce::File exeFile, juce::String installedVersion)
    : exe (std::move (exeFile)), dir (exe.getParentDirectory()), version (std::move (installedVersion))
{
    const auto info = readJson (dir.getChildFile ("install_info.json"));
    base = info.getProperty ("base_url", {}).toString().trimCharactersAtEnd ("/");
    appId = info.getProperty ("id", exe.getFileNameWithoutExtension()).toString();
    const auto data = info.getProperty ("data_dir", {}).toString();
    dataDir = data.isNotEmpty() && juce::File::isAbsolutePath (data) ? juce::File (data) : dir;
   #if JUCE_LINUX
    // Con el paquete de Debian no hay install_info.json, y en /opt no se puede escribir: las preferencias
    // y el registro, en la carpeta del usuario
    if (base.isEmpty() && dir == juce::File ("/opt/midi-score-recording-session") && dir.getChildFile ("actualizar.sh").existsAsFile())
    {
        deb = true;
        base = "https://enderhugin.github.io/MIDIScoreRecordingSession";
        appId = "MIDIScoreRecordingSession";
        dataDir = juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory).getChildFile (appId);
    }
   #endif
    // Versión de la tienda: no se actualiza sola (lo hace la tienda) y en la carpeta del programa no se escribe
    if (store::packaged())
    {
        fromStore = true;
        deb = false;
        base.clear();
        appId = "MIDIScoreRecordingSession";
        dataDir = juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory).getChildFile (appId);
    }
    statePath = dataDir.getChildFile ("actualizacion.json");
    backupsDir = dataDir.getChildFile ("backups_programa");
}

juce::String Updater::whyDisabled() const
{
    return fromStore ? T ("Esta copia viene de la tienda: las versiones nuevas llegan por la tienda, sin hacer nada aquí.")
                     : T ("Este programa no está instalado con su instalador: no puede actualizarse solo.");
}

//==============================================================================
juce::var& Updater::state()
{
    if (! loaded)
    {
        st = readJson (statePath);
        if (! st.isObject())
            st = juce::var (new juce::DynamicObject());
        // nombres antiguos (widget-arena): watch -> silent_watch, auto_install -> auto_apply
        auto* o = obj (st);
        for (auto [oldName, newName] : { std::pair { "watch", "silent_watch" }, std::pair { "auto_install", "auto_apply" } })
            if (o->hasProperty (oldName) && ! o->hasProperty (newName))
                o->setProperty (newName, (bool) o->getProperty (oldName));
        loaded = true;
    }
    return st;
}

void Updater::saveState()
{
    if (! writeJson (statePath, state()))
    {
        DBG ("actualizar: no se pudo guardar el estado");
    }
}

bool Updater::prefAuto()        { const juce::ScopedLock sl (lock); return (bool) state().getProperty ("auto", true); }
bool Updater::prefAutoApply()   { const juce::ScopedLock sl (lock); return (bool) state().getProperty ("auto_apply", false); }
bool Updater::prefSilentWatch() { const juce::ScopedLock sl (lock); return (bool) state().getProperty ("silent_watch", false); }

void Updater::setAuto (bool on)
{
    const juce::ScopedLock sl (lock);
    obj (state())->setProperty ("auto", on);
    saveState();
}

void Updater::setAutoApply (bool on)
{
    const juce::ScopedLock sl (lock);
    auto* o = obj (state());
    o->setProperty ("auto_apply", on);
    if (on && ! prefAuto())
        o->setProperty ("auto", true); // si no, nunca llegaría a mirar
    saveState();
}

void Updater::setSilentWatch (bool on)
{
    const juce::ScopedLock sl (lock);
    auto* o = obj (state());
    o->setProperty ("silent_watch", on);
    o->removeProperty ("auto_try");
    saveState();
}

bool Updater::startupCheckDue (double minIntervalSeconds)
{
    const juce::ScopedLock sl (lock);
    if (! enabled() || ! prefAuto())
        return false;
    const double last = state().getProperty ("last_check", 0.0);
    return juce::Time::currentTimeMillis() / 1000.0 - last >= minIntervalSeconds;
}

bool Updater::autoTryOk (const juce::var& info)
{
    const juce::ScopedLock sl (lock);
    const auto key = label (info);
    auto* o = obj (state());
    if (o->getProperty ("auto_try").toString() == key)
        return false; // ya se instaló (o se intentó 3 veces) esta versión
    o->setProperty ("auto_try", key);
    saveState();
    return true;
}

void Updater::autoTryFailed (const juce::var& info)
{
    const juce::ScopedLock sl (lock);
    auto* o = obj (state());
    const auto key = label (info);
    const int failures = (o->getProperty ("auto_try_failed_version").toString() == key ? (int) o->getProperty ("auto_try_failures") : 0) + 1;
    o->setProperty ("auto_try_failed_version", key);
    o->setProperty ("auto_try_failures", failures);
    if (failures < 3)
        o->removeProperty ("auto_try"); // se volverá a intentar en la próxima comprobación
    saveState();
    log ("instalar sola fallo " + juce::String (failures) + " de 3 veces para la version " + key);
}

void Updater::log (const juce::String& message) const
{
    static juce::CriticalSection logLock;
    const juce::ScopedLock sl (logLock);
    auto f = logFile();
    f.getParentDirectory().createDirectory();
    if (f.getSize() > 256 * 1024)
        f.replaceWithText ({});
    f.appendText (juce::Time::getCurrentTime().formatted ("%Y-%m-%d %H:%M:%S  ") + message + "\n", false, false, "\n");
}

juce::Time Updater::lastCheck()
{
    const juce::ScopedLock sl (lock);
    const double t = state().getProperty ("last_check", 0.0);
    return juce::Time ((juce::int64) (t * 1000.0));
}

void Updater::markAutoNotice (const juce::var& info)
{
    const juce::ScopedLock sl (lock);
    obj (state())->setProperty ("auto_notice", label (info));
    saveState();
}

juce::String Updater::popAutoNotice()
{
    const juce::ScopedLock sl (lock);
    auto* o = obj (state());
    if (! o->hasProperty ("auto_notice"))
        return {};
    const auto n = o->getProperty ("auto_notice").toString();
    o->removeProperty ("auto_notice");
    saveState();
    return n == version ? n : juce::String();
}

int Updater::compareVersions (const juce::String& a, const juce::String& b)
{
    auto pa = juce::StringArray::fromTokens (a, ".", ""), pb = juce::StringArray::fromTokens (b, ".", "");
    for (int i = 0; i < juce::jmax (pa.size(), pb.size()); ++i)
    {
        const int x = pa[i].getIntValue(), y = pb[i].getIntValue();
        if (x != y)
            return x < y ? -1 : 1;
    }
    return 0;
}

//==============================================================================
bool Updater::download (const juce::String& url, int64_t limit, juce::MemoryBlock& out, juce::String& error)
{
    // Solo de la web del programa, y sin seguir redirecciones a otros sitios
    if (! url.startsWith (base + "/"))
    {
        error = T ("Dirección fuera de la web del programa.");
        return false;
    }
    int status = 0;
    auto stream = juce::URL (url).createInputStream (
        juce::URL::InputStreamOptions (juce::URL::ParameterHandling::inAddress)
            .withConnectionTimeoutMs (20000)
            .withNumRedirectsToFollow (0)
            .withStatusCode (&status)
            .withExtraHeaders ("Cache-Control: no-cache\r\nUser-Agent: " + appId + "/" + version));
    if (stream == nullptr)
    {
        error = "No se pudo conectar con " + base;
        return false;
    }
    if (status != 0 && status != 200)
    {
        error = T ("La web respondió ") + juce::String (status) + ".";
        return false;
    }
    out.reset();
    juce::MemoryOutputStream mo (out, false);
    const auto got = mo.writeFromInputStream (*stream, limit + 1);
    mo.flush();
    if (got > limit)
    {
        error = "El archivo descargado es demasiado grande.";
        return false;
    }
    return true;
}

Updater::Check Updater::check()
{
    Check r;
    if (! enabled())
    {
        r.error = whyDisabled();
        return r;
    }
    juce::MemoryBlock data;
    // "?t=..." para que ni Windows ni la web den una copia vieja guardada (caché)
    if (! download (base + "/dl/update.json?t=" + juce::String (juce::Time::currentTimeMillis()), kMaxJson, data, r.error))
    {
        log ("comprobar: " + r.error);
        return r;
    }

    auto info = juce::JSON::parse (data.toString());
    const auto v = info.getProperty ("version", {}).toString();
    const bool versionOk = v.isNotEmpty() && v.containsOnly ("0123456789.");
    const auto id = info.getProperty ("id", {}).toString();
    if (! info.isObject() || ! versionOk || ! info.getProperty ("files", {}).isObject() || (id.isNotEmpty() && id != appId))
    {
        r.error = T ("La información publicada no es válida.");
        return r;
    }

    {
        const juce::ScopedLock sl (lock);
        obj (state())->setProperty ("last_check", juce::Time::currentTimeMillis() / 1000.0);
        saveState();
    }

    const int c = compareVersions (v, version);
    log ("comprobar: publicada " + v + ", instalada " + version);
    r.ok = true;
    r.info = info;
    r.state = c > 0 ? "newer" : (c == 0 ? "same" : "older");
    return r;
}

//==============================================================================
juce::String Updater::diskVersion() const
{
    // La versión que hay ahora en la carpeta (la del programa en marcha si no se sabe)
    const auto v = dir.getChildFile ("VERSION").loadFileAsString().trim();
    return v.containsOnly ("0123456789.") && v.isNotEmpty() ? v : version;
}

juce::String Updater::targetName (const juce::String& entry) const
{
    // El ejecutable del zip es el programa en marcha (se llame como se llame)
    return entry.endsWithIgnoreCase (".exe") && ! entry.containsChar ('/') ? exe.getFileName() : entry;
}

juce::File Updater::backupFiles (const juce::StringArray& names, const juce::String& tag)
{
    const auto stamp = juce::Time::getCurrentTime().formatted ("%Y%m%d-%H%M%S");
    auto folder = backupsDir.getChildFile (appId + "." + tag + "." + stamp);
    for (int n = 2; folder.exists(); ++n)
        folder = backupsDir.getChildFile (appId + "." + tag + "." + stamp + "-" + juce::String (n));
    folder.createDirectory();
    for (auto& name : names)
    {
        const auto current = dir.getChildFile (targetName (name));
        if (current.existsAsFile())
        {
            auto dest = folder.getChildFile (name);
            dest.getParentDirectory().createDirectory();
            current.copyFileTo (dest);
        }
    }
    return folder;
}

void Updater::prune (const juce::File& keep)
{
    juce::Array<juce::File> olds;
    for (const auto& e : juce::RangedDirectoryIterator (backupsDir, false, appId + ".*", juce::File::findDirectories))
        olds.add (e.getFile());
    std::sort (olds.begin(), olds.end(), [&] (const juce::File& a, const juce::File& b)
    {
        // la que hay que conservar cuenta como la más reciente
        const auto ta = a == keep ? juce::Time (std::numeric_limits<juce::int64>::max()) : a.getLastModificationTime();
        const auto tb = b == keep ? juce::Time (std::numeric_limits<juce::int64>::max()) : b.getLastModificationTime();
        return ta < tb;
    });
    for (int i = 0; i < olds.size() - kKeepBackups; ++i)
        olds.getReference (i).deleteRecursively();
}

bool Updater::installFrom (const juce::File& sourceDir, const juce::StringArray& names, juce::String& error)
{
    for (auto& name : names)
    {
        const auto src = sourceDir.getChildFile (name);
        if (! src.existsAsFile())
            continue;
        const auto target = dir.getChildFile (targetName (name));
        target.getParentDirectory().createDirectory();

        if (target == exe && target.existsAsFile())
        {
            // Windows no deja sobrescribir un .exe abierto, pero sí renombrarlo
            const auto old = dir.getChildFile (exe.getFileName() + ".old");
            old.deleteFile();
            if (! target.moveFileTo (old))
            {
                error = "No se pudo apartar el programa en uso.";
                return false;
            }
        }
        if (! src.copyFileTo (target))
        {
            error = "No se pudo escribir " + target.getFileName() + ".";
            return false;
        }
       #if ! JUCE_WINDOWS
        if (target == exe)
            target.setExecutePermission (true);
       #endif
    }
    return true;
}

void Updater::recordVersion (const juce::String& newVersion)
{
    auto infoFile = dir.getChildFile ("install_info.json");
    auto info = readJson (infoFile);
    if (info.isObject())
    {
        obj (info)->setProperty ("version", newVersion);
        obj (info)->setProperty ("updated_at", juce::Time::getCurrentTime().toISO8601 (true));
        writeJson (infoFile, info);
    }
   #if JUCE_WINDOWS
    // "Aplicaciones instaladas" muestra la versión nueva
    const juce::String key = "HKEY_CURRENT_USER\\Software\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\" + appId;
    if (juce::WindowsRegistry::keyExists (key))
        juce::WindowsRegistry::setValue (key + "\\DisplayVersion", newVersion);
   #endif
}

Updater::Outcome Updater::applySystemPackage (const juce::var& info)
{
    // El servicio (root) descarga el .deb de la página, comprueba su huella y lo instala. «start» espera
    // a que termine. Sin contraseña: lo permite la regla de polkit del paquete, y solo para este servicio.
    Outcome r;
    const auto wanted = label (info);
    log ("instalar " + wanted + " con el servicio del sistema");
    juce::ChildProcess p;
    if (! p.start (juce::StringArray { "systemctl", "--no-ask-password", "start", "midi-score-recording-session-actualizar.service" },
                   juce::ChildProcess::wantStdOut | juce::ChildProcess::wantStdErr))
    {
        r.error = "Este sistema no usa systemd.";
        return r;
    }
    const auto out = p.readAllProcessOutput().trim();
    p.waitForProcessToFinish (5000);
    const auto now = diskVersion();
    log ("servicio: codigo " + juce::String ((int) p.getExitCode()) + ", en el disco " + now + (out.isEmpty() ? juce::String() : ": " + out));
    // Lo que cuenta es lo que ha quedado instalado (puede ser aún más nueva que la anunciada)
    r.ok = compareVersions (now, wanted) >= 0;
    if (! r.ok)
        r.error = out.isNotEmpty() ? out : juce::String (T ("el sistema no instaló la versión nueva."));
    return r;
}

Updater::Outcome Updater::apply (const juce::var& info)
{
    if (deb)
        return applySystemPackage (info);
    Outcome r;
    if (! enabled())
    {
        r.error = whyDisabled();
        return r;
    }
    if (! dir.hasWriteAccess())
    {
        r.error = "No hay permiso para escribir en la carpeta del programa (" + dir.getFullPathName() + ").";
        return r;
    }

    // El paquete publicado (.zip) con su tamaño y su huella
    juce::String zipName;
    juce::var meta;
    if (auto* files = info.getProperty ("files", {}).getDynamicObject())
        for (auto& p : files->getProperties())
            if (p.name.toString().endsWithIgnoreCase (".zip") && safeName (p.name.toString()))
            {
                zipName = p.name.toString();
                meta = p.value;
            }
    if (zipName.isEmpty())
    {
        r.error = T ("La información publicada no incluye el programa.");
        return r;
    }

    juce::MemoryBlock data;
    log ("instalar " + label (info) + ": descargando " + zipName);
    if (! download (base + "/dl/" + zipName + "?t=" + juce::String (juce::Time::currentTimeMillis()), kMaxFile, data, r.error))
    {
        log ("instalar: " + r.error);
        return r;
    }
    const auto expectedSize = (juce::int64) meta.getProperty ("size", -1);
    const auto expectedSha = meta.getProperty ("sha256", {}).toString().toLowerCase();
    if ((juce::int64) data.getSize() != expectedSize || juce::SHA256 (data).toHexString() != expectedSha)
    {
        r.error = T ("El archivo descargado no coincide con el publicado (tamaño o huella sha256).");
        log ("instalar: " + r.error);
        return r;
    }

    // Una sola instalación a la vez, aunque haya varias copias del programa abiertas (o la vigilancia
    // y el botón a la vez): si no, una borra la carpeta de trabajo de la otra a medias.
    juce::InterProcessLock installLock (appId + "-instalando");
    if (! installLock.enter (0))
    {
        r.error = T ("Ya se está instalando una actualización (desde otra ventana del programa, o la vigilancia). Prueba dentro de un momento.");
        log ("instalar: " + r.error);
        return r;
    }

    // Se desempaqueta aparte y se comprueba antes de tocar nada. El paquete se lee desde la memoria
    // (no desde un .zip escrito en el disco: un antivirus que lo esté revisando justo entonces lo bloquea
    // y parecía vacío: "el paquete no contiene el programa").
    const auto newVersion = label (info);
    auto stageRoot = dataDir.getChildFile ("stage");
    for (const auto& old : stageRoot.findChildFiles (juce::File::findDirectories, false, "actualizacion-*"))
        old.deleteRecursively(); // restos de intentos anteriores (si algo los tiene bloqueados, se quedan)
    auto stage = stageRoot.getNonexistentChildFile ("actualizacion-" + newVersion, {}, false);
    stage.createDirectory();
    auto unpacked = stage.getChildFile ("archivos");

    juce::StringArray names;
    {
        juce::MemoryInputStream source (data, false);
        juce::ZipFile zip (source);
        bool hasExe = false;
        for (int i = 0; i < zip.getNumEntries(); ++i)
        {
            const auto name = zip.getEntry (i)->filename;
            if (name.endsWithChar ('/'))
                continue;
            if (! safeName (name))
            {
                r.error = T ("El paquete tiene un nombre de archivo no válido: ") + name;
                stage.deleteRecursively();
                return r;
            }
            names.add (name);
            hasExe = hasExe || targetName (name) == exe.getFileName();
        }
        if (! hasExe)
        {
            r.error = zip.getNumEntries() == 0 ? T ("No se pudo leer el paquete descargado.")
                                               : T ("El paquete no contiene el programa.");
            log ("instalar: " + r.error + " (" + juce::String (zip.getNumEntries()) + " archivos: " + names.joinIntoString (", ") + ")");
            stage.deleteRecursively();
            return r;
        }
        // Al desempaquetar, un antivirus puede tener un momento bloqueado el .exe nuevo: unos reintentos
        juce::Result result = juce::Result::ok();
        for (int attempt = 0; attempt < 5; ++attempt)
        {
            result = zip.uncompressTo (unpacked);
            if (result.wasOk())
                break;
            log ("instalar: desempaquetar (intento " + juce::String (attempt + 1) + "): " + result.getErrorMessage());
            juce::Thread::sleep (1000);
        }
        if (result.failed())
        {
            r.error = T ("No se pudo desempaquetar la versión nueva: ") + result.getErrorMessage();
            stage.deleteRecursively();
            return r;
        }
    }
    if (auto vf = unpacked.getChildFile ("VERSION"); vf.existsAsFile() && vf.loadFileAsString().trim() != newVersion)
    {
        r.error = T ("El archivo publicado no es el de la versión anunciada (se cancela).");
        stage.deleteRecursively();
        return r;
    }

    // Copia de lo que va a cambiar, y cambio
    const auto backup = backupFiles (names, diskVersion());
    juce::String error;
    if (! installFrom (unpacked, names, error))
    {
        juce::String ignored;
        installFrom (backup, filesUnder (backup), ignored); // se deja como estaba
        r.error = error + " No se ha cambiado nada.";
        stage.deleteRecursively();
        return r;
    }
    recordVersion (newVersion);
    {
        const juce::ScopedLock sl (lock);
        obj (state())->setProperty ("last_backup_set", backup.getFullPathName());
        saveState();
    }
    prune (backup);
    stage.deleteRecursively();
    log ("instalada la version " + newVersion + " (copia de la anterior en " + backup.getFileName() + ")");
    r.ok = true;
    return r;
}

bool Updater::backupAvailable()
{
    const juce::ScopedLock sl (lock);
    const juce::File bs (state().getProperty ("last_backup_set", {}).toString());
    return bs != juce::File() && bs.isDirectory() && bs.getParentDirectory() == backupsDir;
}

Updater::Outcome Updater::rollback()
{
    Outcome r;
    if (fromStore)
    {
        r.error = whyDisabled();
        return r;
    }
    if (! backupAvailable())
    {
        r.error = "No hay una copia anterior a la que volver.";
        return r;
    }
    juce::File bs;
    {
        const juce::ScopedLock sl (lock);
        bs = juce::File (state().getProperty ("last_backup_set", {}).toString());
    }
    const auto names = filesUnder (bs);

    // La versión actual también se guarda, por si se quiere volver a ella
    const auto current = backupFiles (names, diskVersion());
    juce::String error;
    if (! installFrom (bs, names, error))
    {
        juce::String ignored;
        installFrom (current, filesUnder (current), ignored);
        r.error = error;
        return r;
    }
    const auto vf = bs.getChildFile ("VERSION");
    if (vf.existsAsFile())
        recordVersion (vf.loadFileAsString().trim());
    {
        const juce::ScopedLock sl (lock);
        obj (state())->setProperty ("last_backup_set", current.getFullPathName());
        obj (state())->removeProperty ("auto_try");
        saveState();
    }
    prune (current);
    log ("vuelto a la version anterior");
    r.ok = true;
    return r;
}

void Updater::cleanupOldExe()
{
    if (! fromStore)
        dir.getChildFile (exe.getFileName() + ".old").deleteFile();
}

bool Updater::spawnRestart (const juce::StringArray& args)
{
    juce::StringArray quoted;
    for (auto& a : args)
        quoted.add (a.quoted());
    return exe.startAsProcess (quoted.joinIntoString (" "));
}
} // namespace ss
