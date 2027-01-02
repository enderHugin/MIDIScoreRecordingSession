// DeviceShare.cpp
#include "DeviceShare.h"
#include "WebRequest.h"
#include "../model/Song.h" // txt
#include "../util/AppLog.h"
#include <cstring>

namespace ss
{
namespace
{
constexpr const char* kWork = "msrs/trabajo";
constexpr const char* kDevice = "msrs/d-";
constexpr const char* kSound = "msrs/sf2-";
constexpr juce::int64 kMostSound = 70 * 1024 * 1024; // GitHub no admite archivos de más de 100 MB, y viajan en base64 (un tercio más)
constexpr int kKeptSounds = 3;                       // de los mandados desde aquí, cuántos se dejan allí
constexpr const char* kArriving = "trabajo-llegando.session"; // (el nombre lo mira Store::trim)

template <typename Result>
void inBackground (std::weak_ptr<bool> alive, std::function<Result()> work, std::function<void (Result)> done)
{
    juce::Thread::launch ([alive, work = std::move (work), done = std::move (done)]
    {
        auto result = std::make_shared<Result> (work());
        juce::MessageManager::callAsync ([alive, result, done] { if (! alive.expired()) done (std::move (*result)); });
    });
}

juce::uint32 ticks() { return juce::Time::getMillisecondCounter(); }
bool passed (juce::uint32 when) { return (int) (ticks() - when) >= 0; }
juce::String at (juce::int64 ms) { return juce::Time (ms).formatted ("%H:%M"); }
/** El nombre de una copia que viene de otro equipo: con el suyo, una sola vez. */
juce::String from (const juce::String& work, const juce::String& device)
{
    const auto tail = " (" + device + ")";
    return work.endsWith (tail) ? work : work + tail;
}
} // namespace

DeviceShare::DeviceShare (Host h, backups::Store s) : host (std::move (h)), store (std::move (s)) {}
DeviceShare::~DeviceShare()
{
    stopTimer();
    if (soundDownload != nullptr) soundDownload->cancel();
}

bool DeviceShare::sharing() const { return host.props->getBoolValue ("compartirTrabajo", false); }
bool DeviceShare::registry() const { return host.props->getBoolValue ("registroDeCopias", true); }
void DeviceShare::setRegistry (bool on)
{
    host.props->setValue ("registroDeCopias", on);
    host.props->saveIfNeeded();
    if (! on) others.clear();
    indexPrint.clear(); // (al quitarlo, la lista de aquí se vacía también allí)
    nextIndexCheck = 0;
    pollSoon();
}

juce::String DeviceShare::deviceId() const
{
    auto id = host.props->getValue ("dispositivoId");
    if (id.isEmpty())
    {
        id = juce::Uuid().toString().substring (0, 12);
        host.props->setValue ("dispositivoId", id);
    }
    return id;
}

void DeviceShare::say (const juce::String& s, bool bad)
{
    if (s == lastStatus && bad == trouble) return;
    if (bad) applog::write ("Entre equipos: " + s);
    lastStatus = s;
    trouble = bad;
    if (host.changed) host.changed();
}

void DeviceShare::tell (Step s, const Work* w)
{
    if (s == Step::Nothing && shown == Step::Nothing) return;
    shown = s;
    if (host.step) host.step (s, w);
}

void DeviceShare::setPending (bool on)
{
    pending = on;
    if (on) edited = juce::Time::currentTimeMillis();
    host.props->setValue ("trabajoPendiente", on);
    host.props->setValue ("trabajoEditado", juce::String (edited));
}

void DeviceShare::start()
{
    if (started) return;
    started = true;
    edited = host.props->getValue ("trabajoEditado").getLargeIntValue();
    const auto left = host.stateDir.getChildFile ("trabajo-pendiente.session");
    if (sharing() && host.print().isEmpty() && left.existsAsFile() && host.props->getBoolValue ("trabajoPendiente", false))
    {
        // Al cerrar quedó algo sin mandar: es lo que hay abierto hasta que se vea si en otro hay algo más nuevo
        Work w;
        w.name = host.props->getValue ("trabajoNombre");
        w.workId = host.props->getValue ("trabajoId");
        w.soundRef = host.props->getValue ("trabajoSonido");
        left.loadFileAsData (w.song);
        if (host.apply (w, false))
        {
            workId = w.workId;
            lastRevision = host.revision();
            lastPrint = host.print();
            pending = true;
        }
    }
    left.deleteFile();
    host.stateDir.getChildFile (kArriving).deleteFile();
    firstLook = sharing() && connected();
    startTimer (1000);
}

void DeviceShare::keepForNextTime()
{
    if (! started || ! sharing()) return;
    noticeChanges();
    Work w;
    if (! pending || ! host.capture (w) || w.song.isEmpty()) return;
    host.stateDir.getChildFile ("trabajo-pendiente.session").replaceWithData (w.song.getData(), w.song.getSize());
    host.props->setValue ("trabajoNombre", w.name);
    host.props->setValue ("trabajoId", workId);
    host.props->setValue ("trabajoSonido", w.soundRef);
    host.props->saveIfNeeded();
}

void DeviceShare::workOpened (const juce::File& file, bool byHand, juce::int64 saved)
{
    workReplaced();
    const auto known = knownWork (file);
    if (known.isNotEmpty()) workId = known; // un archivo de aquí que ya se compartía: es la misma obra
    if (! byHand || known.isNotEmpty())
    {
        restoredAt = juce::jmax ((juce::int64) 1, saved);
        restoredByHand = byHand;
    }
}

/** Los archivos de este equipo que se han compartido, cada uno con su obra: así, al volver a abrirlos, siguen siéndolo. */
juce::String DeviceShare::knownWork (const juce::File& file) const
{
    if (file == juce::File()) return {};
    for (auto& line : juce::StringArray::fromLines (host.props->getValue ("trabajosDeAqui")))
        if (line.fromFirstOccurrenceOf ("\t", false, false) == file.getFullPathName())
            return line.upToFirstOccurrenceOf ("\t", false, false);
    return {};
}

void DeviceShare::rememberFile()
{
    const auto path = host.file ? host.file() : juce::String();
    if (path.isEmpty() || workId.isEmpty()) return;
    auto lines = juce::StringArray::fromLines (host.props->getValue ("trabajosDeAqui"));
    lines.removeEmptyStrings();
    for (int i = lines.size(); --i >= 0;)
        if (lines[i].fromFirstOccurrenceOf ("\t", false, false) == path)
            lines.remove (i);
    lines.insert (0, workId + "\t" + path);
    while (lines.size() > 40) lines.remove (lines.size() - 1);
    const auto joined = lines.joinIntoString ("\n");
    if (joined != host.props->getValue ("trabajosDeAqui")) host.props->setValue ("trabajosDeAqui", joined);
}

bool DeviceShare::wantNext() const { return openUntil != 0 && ! passed (openUntil); }

void DeviceShare::clearOffer()
{
    if (offeredSha.isEmpty()) return;
    offered = {};
    offeredSha.clear();
    if (shown == Step::Offer) tell (Step::Nothing);
    if (host.changed) host.changed();
}

void DeviceShare::workReplaced (bool recovered)
{
    workId = recovered && host.props->getValue ("trabajoId").isNotEmpty() ? host.props->getValue ("trabajoId") : juce::Uuid().toString().substring (0, 16);
    if (haveSha.isNotEmpty()) notifiedSha = haveSha; // (lo que se deja: si sigue allí, se ofrece sin aviso; ya se sabe)
    clearOffer();
    openSha.clear();
    openUntil = 0;
    haveSha.clear();
    olderSha.clear();
    restoredAt = 0;
    restoredByHand = false;
    lastPrint.clear();
    lastRevision = -1;
    fresh = true;
    changedHere = true;
    pending = false;
    if (recovered && sharing())
    {
        // Lo recuperado cuenta con la hora en que se cambió de verdad, no con la de ahora
        fresh = false;
        lastRevision = host.revision();
        lastPrint = host.print();
        pending = host.props->getBoolValue ("trabajoPendiente", false);
        edited = host.props->getValue ("trabajoEditado").getLargeIntValue();
    }
}

void DeviceShare::noticeChanges()
{
    if (! sharing()) return;
    // Al abrir el programa, hasta ver qué hay en los demás: lo que se toque en ese momento no cuenta como lo más nuevo
    if (firstLook) return;
    const int now = host.revision();
    if (now == lastRevision && ! fresh) return;
    lastRevision = now;
    fresh = false;
    const auto print = host.print();
    if (print == lastPrint) return;
    lastPrint = print;
    if (restoredAt != 0)
    {
        // Un archivo de aquí, tal como se guardó. Si se abrió solo, mientras no se toque no hay nada que mandar. Si lo abrió
        // quien usa el programa, se manda; pero frente a su misma obra sigue contando con la fecha del archivo (ver take)
        if (host.modified != nullptr && host.modified()) restoredAt = 0;
        else if (! restoredByHand) return;
    }
    if (print.isEmpty()) { pending = false; return; } // en blanco: nada que compartir
    if (workId.isEmpty()) workId = juce::Uuid().toString().substring (0, 16);
    host.props->setValue ("trabajoId", workId);
    rememberFile();
    changedHere = true;
    setPending (true);
    say (txt ("Compartiendo este trabajo: hay cambios por mandar"));
}

void DeviceShare::timerCallback()
{
    if (! connected())
    {
        if (sharing()) say (txt ("Compartir entre equipos: falta conectar tu cuenta (Social › Cuenta...)"), true);
        return;
    }
    if (host.settled()) noticeChanges();
    if (asking != nullptr && passed (askingUntil))
    {
        const auto name = askingFor.deviceName;
        endRequest ({}, txt ("Esta versión se guardó en «") + name + txt ("». No tienes acceso a ella hasta que lo enciendas y abras allí el programa."));
    }
    if (busy)
    {
        if (ticks() - busySince > 180000) busy = false; // (una petición que no contestó nunca)
        return;
    }
    const bool send = sharing() && pending && host.settled() && ticks() - lastPush > 8000 && everPolled;
    const bool open = sharing() && openSha.isNotEmpty() && host.ready(); // se pidió abrir lo ofrecido, y ya se puede
    if (send || open || passed (nextPoll))
        poll();
}

void DeviceShare::finish()
{
    busy = false;
    nextPoll = ticks() + (asking != nullptr ? 3000 : sharing() ? 12000 : 30000);
    firstLook = false;
    if (shown == Step::Bring) tell (Step::Nothing); // no se ha podido
    if (host.changed) host.changed();
}

void DeviceShare::poll()
{
    if (! sharing() && ! registry() && indexPrint == "apagado")
    {
        nextPoll = ticks() + 30000;
        return;
    }
    busy = true;
    busySince = ticks();
    withClient ([this] (bool ok)
    {
        if (! ok) { finish(); nextPoll = ticks() + 60000; return; }
        refs ([this] (bool got, Refs all)
        {
            if (! got)
            {
                if (sharing()) say (txt ("Compartiendo este trabajo: sin conexión (se mandará al volver)"), true);
                finish();
                return;
            }
            everPolled = true;
            workStep (all, [this, all] { indexStep (all, [this, all] { soundsStep (all); finish(); }); });
        });
    });
}

//============================================================================== el trabajo compartido
void DeviceShare::look (std::function<void (Found)> done)
{
    withClient ([this, done] (bool ok)
    {
        Found f;
        if (! ok) { f.error = lastStatus; done (f); return; }
        refs ([this, done] (bool got, Refs all)
        {
            Found none;
            if (! got) { none.error = txt ("No hay conexión con GitHub."); done (none); return; }
            const auto it = all.find (kWork);
            if (it == all.end()) { done (none); return; }
            const auto sha = it->second;
            readTree (sha, [this, done, sha] (bool ok2, std::map<juce::String, juce::String> blobs)
            {
                if (! ok2) { Found e; e.error = txt ("No hay conexión con GitHub."); done (e); return; }
                readBlob (blobs["ficha"], "ficha", [this, done, sha] (int result, juce::MemoryBlock data)
                {
                    Found f2;
                    f2.sha = sha;
                    if (result == 0) { f2.error = txt ("No hay conexión con GitHub."); done (f2); return; }
                    f2.any = true;
                    f2.unreadable = result < 0;
                    const auto v = juce::JSON::parse (data.toString());
                    f2.name = v["nombre"].toString();
                    f2.deviceName = v["nombreDispositivo"].toString();
                    f2.edited = v["editado"].toString().getLargeIntValue();
                    f2.fromHere = v["dispositivo"].toString() == deviceId();
                    f2.workId = v["obra"].toString();
                    done (f2);
                });
            });
        });
    });
}

void DeviceShare::startSharing (bool mine, const juce::String& seen)
{
    host.props->setValue ("compartirTrabajo", true);
    refusedSha.clear();
    olderSha.clear();
    restoredAt = 0; // (ya se ha dicho cuál: lo de aquí, o abrir lo de allí)
    restoredByHand = false;
    clearOffer();
    openSha.clear();
    openUntil = mine ? 0 : juce::jmax ((juce::uint32) 1, ticks() + 30000); // «Abrir»: lo que hay allí se pone aquí
    notifiedSha = seen;
    firstLook = false;
    fresh = false;
    haveSha.clear();
    lastRevision = host.revision();
    lastPrint = host.print();
    changedHere = true;
    pending = false;
    if (workId.isEmpty()) workId = juce::Uuid().toString().substring (0, 16);
    host.props->setValue ("trabajoId", workId);
    if (mine && lastPrint.isNotEmpty())
        setPending (true); // de ahora: lo de aquí es lo más nuevo
    host.props->saveIfNeeded();
    lastPush = ticks() - 60000;
    say (txt ("Compartiendo este trabajo..."));
    pollSoon();
}

void DeviceShare::stopSharing()
{
    host.props->setValue ("compartirTrabajo", false);
    host.props->saveIfNeeded();
    pending = false;
    clearOffer();
    openSha.clear();
    openUntil = 0;
    if (soundDownload != nullptr) { soundDownload->cancel(); soundDownload.reset(); movingSound = false; }
    announced.clear();
    told.clear();
    say ({});
    tell (Step::Nothing);
    if (host.changed) host.changed();
}

void DeviceShare::workStep (const Refs& all, std::function<void()> then)
{
    if (! sharing()) { then(); return; }
    const auto it = all.find (kWork);
    const auto sha = it != all.end() ? it->second : juce::String();
    if (sha.isEmpty() || sha == haveSha)
    {
        clearOffer(); // (lo que se ofrecía ya no está allí)
        if (pending && host.settled()) push (then);
        else then();
        return;
    }
    const bool asked = openSha == sha || wantNext();
    if (sha == refusedSha || (sha == olderSha && ! pending)
        || (sha == offeredSha && offered.song.getSize() > 0 && ! pending && ! asked)) // (ya está bajado y ofrecido)
    {
        then();
        return;
    }
    // Allí hay otra versión: de quién y de cuándo
    readTree (sha, [this, sha, then] (bool ok, std::map<juce::String, juce::String> blobs)
    {
        if (! ok) { then(); return; }
        readBlob (blobs["ficha"], "ficha", [this, sha, blobs, then] (int result, juce::MemoryBlock data)
        {
            if (result < 0)
            {
                refusedSha = sha;
                say (txt ("El trabajo compartido está cifrado con otra clave. Conecta este equipo con el QR del otro (Social › Cuenta...)."), true);
            }
            if (result <= 0) { then(); return; }
            const auto v = juce::JSON::parse (data.toString());
            Work w;
            w.name = v["nombre"].toString();
            w.workId = v["obra"].toString();
            w.device = v["dispositivo"].toString();
            w.deviceName = v["nombreDispositivo"].toString();
            w.edited = v["editado"].toString().getLargeIntValue();
            w.soundRef = v["sonido"].toString();
            announced.clear();
            if (const auto* list = v["sf2"].getArray())
                for (auto& s : *list) announced[s["huella"].toString()] = s["bytes"].toString().getLargeIntValue();
            if (w.device == deviceId() && w.workId == workId && w.edited == edited)
            {
                haveSha = sha; // es lo que hay abierto aquí (se mandó, y no llegó la respuesta)
                setPending (false);
                then();
                return;
            }
            take (sha, blobs, w, then);
        });
    });
}

/** Lo pone aquí: es la obra que ya hay abierta (sus novedades), u otra que ha pedido abrir quien usa el programa. */
bool DeviceShare::put (const Work& w, const juce::String& commit, bool same)
{
    // Lo que había, a las copias de este equipo. Si solo se van viendo los cambios que se hacen en otro, una cada 5 minutos.
    // (Un archivo de aquí, abierto y sin tocar, no: está en su sitio tal cual)
    const bool untouchedFile = restoredAt != 0 && (host.modified == nullptr || ! host.modified());
    if (! untouchedFile && (lastPrint.isNotEmpty() || host.print().isNotEmpty()) && (! same || changedHere || ticks() - lastKept > 5 * 60 * 1000))
    {
        host.keepOpen();
        lastKept = ticks();
    }
    openSha.clear();
    openUntil = 0;
    if (! host.apply (w, same))
    {
        refusedSha = commit;
        clearOffer();
        say (txt ("No se pudo abrir la versión de ") + w.deviceName, true);
        return false;
    }
    workId = w.workId;
    haveSha = commit;
    olderSha.clear();
    restoredAt = 0;
    restoredByHand = false;
    offered = {};
    offeredSha.clear();
    host.props->setValue ("trabajoId", workId);
    setPending (false);
    edited = w.edited;
    changedHere = false;
    host.stateDir.getChildFile (kArriving).deleteFile();
    lastRevision = host.revision();
    lastPrint = host.print();
    fresh = false;
    rememberFile();
    say (txt ("Compartiendo «") + w.name + txt ("»: puesta la versión de ") + w.deviceName + " (" + at (w.edited) + ")");
    if (! same) tell (Step::Put, &w);
    else if (shown == Step::Offer || shown == Step::Bring) tell (Step::Nothing);
    nextIndexCheck = 0;
    if (host.changed) host.changed();
    return true;
}

void DeviceShare::openOffered()
{
    if (offeredSha.isEmpty() || ! sharing()) return;
    if (offered.song.getSize() > 0 && host.ready())
    {
        const auto w = offered; // (put lo vacía)
        const auto commit = offeredSha;
        put (w, commit, false);
        return;
    }
    // Se está tocando o sonando algo (o aún no ha acabado de bajar): en cuanto se pueda
    openSha = offeredSha;
    say (txt ("«") + offered.name + txt ("», de ") + offered.deviceName + txt (": se abrirá en cuanto pares"));
    tell (Step::Bring, &offered);
}

void DeviceShare::take (const juce::String& commit, std::map<juce::String, juce::String> blobs, Work head, std::function<void()> then)
{
    if (offeredSha != commit) clearOffer(); // (lo que se ofrecía ya no es lo que hay allí)
    const bool same = head.workId == workId;
    // Lo de aquí se cambió después: manda lo de aquí, y lo de allí queda en las copias de este equipo.
    // (Un archivo de aquí recién abierto y sin tocar, frente a su misma obra, cuenta con la fecha en que se guardó)
    const auto mineStamp = same && restoredAt != 0 ? restoredAt : edited;
    const bool mineIsNewer = pending && mineStamp > head.edited;
    if (! mineIsNewer && restoredAt != 0 && restoredAt >= head.edited && (same || ! restoredByHand))
    {
        // Lo abierto es un archivo de este equipo guardado después que eso (su misma obra, o la última de aquí, que se abrió
        // sola): se queda, y eso ni se pone ni se ofrece. (Si lo abrió quien usa el programa, se mandará: ver noticeChanges)
        olderSha = commit;
        say (txt ("Compartir entre equipos: sigues con lo último de este equipo (lo compartido es anterior)"));
        then();
        return;
    }
    // Aquí solo se pone si es la obra que ya hay abierta (sus novedades) o si se ha pedido abrirla. Si no, se baja y se ofrece
    const bool asked = openSha == commit || wantNext();
    if (! mineIsNewer && ! same && ! asked && fresh && ! firstLook)
    {
        // Aquí se acaba de abrir otra cosa y aún no se ha mirado si hay que mandarla: primero eso (si se manda, esto sobra).
        // A la próxima vuelta
        then();
        return;
    }
    const bool open = ! mineIsNewer && (same || asked);
    if (open && ! host.ready())
    {
        say (txt ("Hay una versión más nueva, de ") + head.deviceName + " (" + at (head.edited) + txt ("): se pondrá en cuanto pares"));
        if (asked) openSha = commit; // (se recuerda)
        then();
        return;
    }
    if (open)
    {
        say (txt ("Trayendo «") + head.name + txt ("», de ") + head.deviceName + "...");
        if (! same) tell (Step::Bring, &head);
    }
    auto withSong = [this, commit, head, mineIsNewer, same, asked, then] (juce::MemoryBlock song)
    {
        if (! sharing()) { then(); return; } // (se ha dejado de compartir mientras llegaba: lo de aquí se queda como está)
        auto w = head;
        w.song = std::move (song);
        if (mineIsNewer)
        {
            // (la de otro momento, con su hora y de dónde es)
            if (store.folder().createDirectory())
                store.freshFile (from (w.name, w.deviceName), juce::Time (w.edited)).replaceWithData (w.song.getData(), w.song.getSize());
            haveSha = commit;
            offered = {};
            offeredSha.clear();
            if (shown == Step::Offer) tell (Step::Nothing);
            push (then);
            return;
        }
        if (! same && ! asked)
        {
            // Otro proyecto: no se pone. Queda bajado, para abrirlo al momento si se pide; y se avisa, una vez
            offered = w;
            offeredSha = commit;
            say (txt ("En ") + w.deviceName + txt (" hay otro proyecto: «") + w.name + "» (" + at (w.edited) + ")");
            if (notifiedSha != commit)
            {
                notifiedSha = commit;
                tell (Step::Offer, &offered);
            }
            if (host.changed) host.changed();
            then();
            return;
        }
        if (! host.ready()) // (mientras bajaba, se ha empezado algo: la próxima vez)
        {
            if (asked) openSha = commit;
            then();
            return;
        }
        put (w, commit, same);
        then();
    };
    if (offeredSha == commit && offered.song.getSize() > 0) // (ya estaba bajado)
    {
        withSong (offered.song);
        return;
    }
    readBlob (blobs["obra"], "obra", [this, blobs, head, withSong, then] (int result, juce::MemoryBlock song)
    {
        if (result <= 0) { then(); return; }
        const auto soundFile = store.soundFile (head.soundRef);
        // Mientras llega: así la limpieza de las copias ve que su sonido se usa (al guardar lo que había, se borraba recién bajado)
        if (head.soundRef.isNotEmpty())
            host.stateDir.getChildFile (kArriving).replaceWithData (song.getData(), song.getSize());
        const auto sound = blobs.find ("sonido");
        if (sound != blobs.end() && head.soundRef.isNotEmpty())
            soundBlobs[head.soundRef] = sound->second;
        if (head.soundRef.isEmpty() || soundFile.existsAsFile() || sound == blobs.end())
        {
            withSong (std::move (song));
            return;
        }
        // Su sonido grabado: solo la primera vez
        auto kept = std::make_shared<juce::MemoryBlock> (std::move (song));
        readBlob (sound->second, "sonido", [kept, soundFile, withSong, then] (int result2, juce::MemoryBlock data)
        {
            if (result2 <= 0) { then(); return; }
            soundFile.getParentDirectory().createDirectory();
            soundFile.replaceWithData (data.getData(), data.getSize());
            withSong (std::move (*kept));
        });
    });
}

void DeviceShare::push (std::function<void()> then)
{
    Work w;
    if (! host.capture (w)) { then(); return; }
    lastPrint = host.print(); // (al guardar los plugins puede variar lo suyo: no es un cambio)
    lastRevision = host.revision();
    // Lo que cambie desde aquí ya es otra versión
    const auto stamp = edited;
    lastPush = ticks();
    juce::File soundFile;
    juce::String soundBlob;
    if (w.soundRef.isNotEmpty())
    {
        soundFile = store.soundFile (w.soundRef);
        if (auto it = soundBlobs.find (w.soundRef); it != soundBlobs.end()) soundBlob = it->second;
        if (! soundFile.existsAsFile() && soundBlob.isEmpty()) w.soundRef.clear();
    }
    auto* o = new juce::DynamicObject();
    o->setProperty ("nombre", w.name);
    o->setProperty ("obra", workId);
    o->setProperty ("dispositivo", deviceId());
    o->setProperty ("nombreDispositivo", host.deviceName);
    o->setProperty ("editado", juce::String (stamp));
    o->setProperty ("sonido", w.soundRef);
    // Los SF2 que irán aparte, para que el otro sepa que vienen
    juce::Array<juce::var> fonts;
    if (host.sounds)
        for (auto& s : host.sounds())
            if (s.file != juce::File() && s.size <= kMostSound && ! s.keys.isEmpty())
            {
                auto* one = new juce::DynamicObject();
                one->setProperty ("huella", s.keys[0]);
                one->setProperty ("nombre", s.name);
                one->setProperty ("bytes", juce::String (s.size));
                fonts.add (juce::var (one));
            }
    if (! fonts.isEmpty()) o->setProperty ("sf2", fonts);
    say (txt ("Compartiendo «") + w.name + txt ("»: mandando los cambios..."));
    inBackground<std::vector<Part>> (alive, [k = key(), head = text (juce::var (o)), w, soundFile, soundBlob]
    {
        std::vector<Part> parts;
        parts.push_back ({ "ficha", seal::close (k, "ficha", head), {} });
        parts.push_back ({ "obra", seal::close (k, "obra", w.song), {} });
        if (w.soundRef.isNotEmpty())
        {
            juce::MemoryBlock data;
            if (soundBlob.isEmpty()) soundFile.loadFileAsData (data);
            parts.push_back ({ "sonido", soundBlob.isEmpty() ? seal::close (k, "sonido", data) : juce::MemoryBlock(), soundBlob });
        }
        return parts;
    },
    [this, w, stamp, then] (std::vector<Part> parts)
    {
        // Si mientras tanto otro ha mandado la suya, no se tapa: se mira en la próxima vuelta
        auto stillFine = [this, before = haveSha] (const Refs& now)
        {
            const auto it = now.find (kWork);
            return it == now.end() || it->second == before || it->second == refusedSha || before.isEmpty();
        };
        write (kWork, std::move (parts), stillFine, [this, w, stamp, then] (bool ok, juce::String commit, std::map<juce::String, juce::String> blobs)
        {
            if (ok)
            {
                haveSha = commit;
                clearOffer(); // (lo de aquí ha ocupado el sitio: lo otro ya no está allí)
                rememberFile();
                if (w.soundRef.isNotEmpty()) soundBlobs[w.soundRef] = blobs["sonido"];
                if (edited == stamp) setPending (false);
                changedHere = false;
                say (txt ("Compartiendo «") + w.name + txt ("»: al día en tus equipos (") + at (juce::Time::currentTimeMillis()) + ")");
            }
            else
            {
                if (w.soundRef.isNotEmpty()) soundBlobs.erase (w.soundRef); // (por si ya no está allí)
                say (txt ("Compartiendo «") + w.name + txt ("»: no se pudo mandar; se vuelve a intentar"), true);
            }
            then();
        });
    });
}

//============================================================================== los SF2, aparte
void DeviceShare::dontBring (const Sound& s)
{
    for (auto& k : s.keys) notBringing.insert (k);
    if (soundDownload != nullptr) { soundDownload->cancel(); soundDownload.reset(); movingSound = false; }
}

void DeviceShare::soundsStep (const Refs& all)
{
    if (! sharing() || movingSound || ! host.sounds || ! host.soundStep || haveSha.isEmpty()) return;
    bool company = false; // ¿hay algún otro equipo?
    for (auto& [branch, sha] : all) company = company || (branch.startsWith (kDevice) && branch != kDevice + deviceId());
    for (auto& s : host.sounds())
    {
        if (s.keys.isEmpty()) continue;
        juce::String there;
        for (auto& k : s.keys) if (there.isEmpty() && all.count (kSound + k) > 0) there = k;
        const auto& first = s.keys[0];
        if (s.file != juce::File())
        {
            // Aquí está: se manda, si allí no está y hay a quién
            if (all.count (kSound + first) > 0 || ! company || soundFailures[first] > 2) continue;
            if (s.size > kMostSound)
            {
                if (told.insert (first).second) host.soundStep (SoundStep::TooBig, s, 0.0);
                continue;
            }
            sendSound (s);
            return;
        }
        if (notBringing.count (first) > 0) continue;
        if (there.isNotEmpty() && soundFailures[there] <= 2)
        {
            auto known = s;
            if (auto it = announced.find (there); it != announced.end()) known.size = it->second;
            bringSound (known, there, all.at (kSound + there));
            return;
        }
        // Aquí falta, y allí no está (todavía)
        if (told.insert (first).second)
        {
            bool coming = false;
            for (auto& k : s.keys) coming = coming || announced.count (k) > 0;
            host.soundStep (coming ? SoundStep::Waiting : SoundStep::NotThere, s, 0.0);
        }
    }
    forgetOldSounds (all);
}

void DeviceShare::sendSound (const Sound& s)
{
    movingSound = true;
    const auto key = s.keys[0];
    applog::write ("Entre equipos: se manda " + s.name + " (" + juce::File::descriptionOfSizeInBytes (s.size) + ")");
    host.soundStep (SoundStep::Sending, s, 0.0);
    inBackground<std::vector<Part>> (alive, [k = this->key(), key, file = s.file]
    {
        juce::MemoryBlock data;
        std::vector<Part> parts;
        if (file.loadFileAsData (data)) parts.push_back ({ "sf2", seal::close (k, "sf2-" + key, data), {} });
        return parts;
    },
    [this, s, key] (std::vector<Part> parts)
    {
        auto done = [this, s, key] (bool ok)
        {
            movingSound = false;
            if (ok)
            {
                auto sent = juce::StringArray::fromTokens (host.props->getValue ("sf2Mandados"), ",", "");
                sent.removeString (key);
                sent.add (key);
                host.props->setValue ("sf2Mandados", sent.joinIntoString (","));
            }
            else
                ++soundFailures[key];
            host.soundStep (ok ? SoundStep::Sent : SoundStep::Failed, s, 1.0);
        };
        if (parts.empty()) { done (false); return; }
        write (kSound + key, std::move (parts), {}, [done] (bool ok, juce::String, std::map<juce::String, juce::String>) { done (ok); },
               [this, s] (juce::int64 sent, juce::int64 total) { if (movingSound && total > 0) host.soundStep (SoundStep::Sending, s, (double) sent / (double) total); });
    });
}

void DeviceShare::bringSound (const Sound& s, const juce::String& key, const juce::String& commit)
{
    movingSound = true;
    auto failed = [this, s, key] { movingSound = false; soundDownload.reset(); ++soundFailures[key]; host.soundStep (SoundStep::Failed, s, 0.0); };
    host.soundStep (SoundStep::Bringing, s, 0.0);
    readTree (commit, [this, s, key, failed] (bool ok, std::map<juce::String, juce::String> blobs)
    {
        if (! movingSound) return; // («Ahora no»)
        if (! ok || blobs["sf2"].isEmpty()) { failed(); return; }
        juce::StringPairArray h;
        h.set ("Accept", "application/vnd.github.raw");
        h.set ("Authorization", "Bearer " + client.token);
       #if ! JUCE_WASM
        h.set ("User-Agent", "MIDIScoreRecordingSession");
       #endif
        auto got = std::make_shared<juce::MemoryBlock>();
        soundDownload = web::download (client.api + "/repos/" + client.me + "/" + library::Client::repoName + "/git/blobs/" + blobs["sf2"], h);
        soundDownload->onData = [this, here = std::weak_ptr<bool> (alive), got, s, last = ticks()] (const char* data, size_t size, juce::int64 total) mutable
        {
            if (here.expired()) return;
            got->append (data, size);
            const auto all = total > 0 ? total : s.size;
            if (all > 0 && passed (last + 300))
            {
                last = ticks();
                host.soundStep (SoundStep::Bringing, s, juce::jlimit (0.0, 1.0, (double) got->getSize() / (double) all));
            }
        };
        soundDownload->onEnd = [this, here = std::weak_ptr<bool> (alive), got, s, key, failed] (int status)
        {
            if (here.expired()) return;
            if (status < 200 || status >= 300) { failed(); return; }
            struct Opened { bool ok = false; juce::MemoryBlock data; };
            inBackground<Opened> (alive, [k = this->key(), key, got]
            {
                Opened o;
                o.ok = seal::open (k, "sf2-" + key, *got, o.data) && juce::SHA256 (o.data).toHexString().substring (0, 24) == key;
                return o;
            },
            [this, s, key, failed] (Opened o)
            {
                if (! o.ok || ! host.keepSound || ! host.keepSound (s, key, o.data)) { failed(); return; }
                movingSound = false;
                soundDownload.reset();
                host.soundStep (SoundStep::Brought, s, 1.0);
                pollSoon(); // (por si falta otro)
            });
        };
    });
}

/** Los mandados desde aquí que ya no usa lo que hay abierto: se dejan los últimos, por si se vuelve a esa obra. */
void DeviceShare::forgetOldSounds (const Refs& all)
{
    auto sent = juce::StringArray::fromTokens (host.props->getValue ("sf2Mandados"), ",", "");
    if (sent.size() <= kKeptSounds) return;
    juce::StringArray inUse;
    for (auto& s : host.sounds()) inUse.addArray (s.keys);
    for (auto& k : sent)
        if (! inUse.contains (k))
        {
            if (all.count (kSound + k) > 0)
                api ("DELETE", "/git/refs/heads/" + juce::String (kSound) + k, {}, [] (int, juce::var) {});
            sent.removeString (k);
            host.props->setValue ("sf2Mandados", sent.joinIntoString (","));
            return; // (los demás, en otra vuelta)
        }
}

//============================================================================== el registro de copias
std::vector<DeviceShare::RemoteBackup> DeviceShare::remoteBackups() const
{
    std::vector<RemoteBackup> all;
    for (auto& [id, index] : others)
        all.insert (all.end(), index.backups.begin(), index.backups.end());
    return all;
}

void DeviceShare::indexStep (const Refs& all, std::function<void()> then)
{
    if (! registry() && asking == nullptr) { pushIndexIfNeeded (then); return; }
    // Los de los demás que hayan cambiado, uno detrás de otro
    for (auto it = others.begin(); it != others.end();)
        it = all.count (juce::String (kDevice) + it->first) == 0 ? others.erase (it) : std::next (it);
    for (auto& [branch, sha] : all)
    {
        if (! branch.startsWith (kDevice)) continue;
        const auto id = branch.substring (juce::String (kDevice).length());
        if (id == deviceId() || others[id].sha == sha) continue;
        const auto commit = sha;
        readTree (commit, [this, id, commit, all, then] (bool ok, std::map<juce::String, juce::String> blobs)
        {
            if (! ok) { then(); return; }
            readBlob (blobs["indice"], "indice", [this, id, commit, all, then] (int result, juce::MemoryBlock data)
            {
                if (result == 0) { then(); return; }
                Index x;
                x.sha = commit; // (con otra clave: se da por visto, sin nada dentro)
                const auto v = juce::JSON::parse (data.toString());
                x.name = v["nombre"].toString();
                x.when = v["cuando"].toString().getLargeIntValue();
                if (const auto* list = v["copias"].getArray())
                    for (auto& b : *list)
                        x.backups.push_back ({ id, x.name, b["archivo"].toString(), b["obra"].toString(), juce::Time (b["cuando"].toString().getLargeIntValue()), (juce::int64) b["bytes"].toString().getLargeIntValue() });
                if (const auto* list = v["peticiones"].getArray())
                    for (auto& r : *list)
                        x.requests.push_back ({ r["id"].toString(), r["a"].toString(), r["archivo"].toString() });
                if (const auto* list = v["entregas"].getArray())
                    for (auto& d : *list)
                    {
                        if (const auto error = d["error"].toString(); error.isNotEmpty()) x.failed[d["id"].toString()] = error;
                        else x.delivered.add (d["id"].toString());
                    }
                others[id] = std::move (x);
                indexStep (all, then);
            });
        });
        return;
    }
    // ¿Ha llegado lo que se pidió?
    if (asking != nullptr)
        if (const auto it = others.find (asking->to); it != others.end())
        {
            if (const auto bad = it->second.failed.find (asking->id); bad != it->second.failed.end())
                endRequest ({}, bad->second);
            else if (it->second.delivered.contains (asking->id))
                receive (asking->to, it->second.sha);
        }
    answerRequests ([this, then] { pushIndexIfNeeded (then); });
}

void DeviceShare::answerRequests (std::function<void()> then)
{
    // Lo que ya no pide nadie, fuera
    juce::StringArray wanted;
    std::vector<Request> todo;
    for (auto& [id, index] : others)
        for (auto& r : index.requests)
            if (r.to == deviceId())
            {
                wanted.add (r.id);
                if (deliveries.count (r.id) == 0) todo.push_back (r);
            }
    for (auto it = deliveries.begin(); it != deliveries.end();)
        it = wanted.contains (it->first) ? std::next (it) : deliveries.erase (it);
    for (auto& r : todo)
    {
        Delivery d;
        d.id = r.id;
        // Solo de la lista de copias, por su nombre
        juce::File file;
        for (auto& e : store.list())
            if (e.file.getFileName() == r.file) file = e.file;
        if (! file.existsAsFile())
            d.error = txt ("Esa copia ya no está en «") + host.deviceName + txt ("»: se borró para hacer sitio.");
        deliveries[r.id] = d;
        applog::write ("Entre equipos: piden la copia " + r.file + (d.error.isEmpty() ? juce::String() : " (ya no está)"));
    }
    then();
}

void DeviceShare::pushIndexIfNeeded (std::function<void()> then)
{
    juce::Array<juce::var> list, wants, gives;
    if (registry())
    {
        int n = 0;
        for (auto& e : store.list())
        {
            if (++n > 300) break;
            auto* b = new juce::DynamicObject();
            b->setProperty ("archivo", e.file.getFileName());
            b->setProperty ("obra", e.work);
            b->setProperty ("cuando", juce::String (e.when.toMilliseconds()));
            b->setProperty ("bytes", juce::String (e.size));
            list.add (juce::var (b));
        }
    }
    if (asking != nullptr)
    {
        auto* r = new juce::DynamicObject();
        r->setProperty ("id", asking->id);
        r->setProperty ("a", asking->to);
        r->setProperty ("archivo", asking->file);
        wants.add (juce::var (r));
    }
    for (auto& [id, d] : deliveries)
    {
        auto* g = new juce::DynamicObject();
        g->setProperty ("id", id);
        if (d.error.isNotEmpty()) g->setProperty ("error", d.error);
        gives.add (juce::var (g));
    }
    auto* o = new juce::DynamicObject();
    o->setProperty ("nombre", host.deviceName);
    o->setProperty ("copias", list);
    o->setProperty ("peticiones", wants);
    o->setProperty ("entregas", gives);
    juce::var root (o);
    const auto print = ! registry() && wants.isEmpty() && gives.isEmpty() ? juce::String ("apagado")
                                                                          : juce::String::toHexString (juce::JSON::toString (root, true).hashCode64());
    const auto known = host.props->getValue ("registroHuella");
    if (print == indexPrint || (indexPrint.isEmpty() && print == known && wants.isEmpty() && gives.isEmpty()) || (print == "apagado" && known.isEmpty()))
    {
        indexPrint = print;
        then();
        return;
    }
    o->setProperty ("cuando", juce::String (juce::Time::currentTimeMillis()));
    // Las copias que se piden: cifradas, junto a la lista, hasta que quien las pidió las tenga
    struct Give { juce::String id; juce::File song; std::map<juce::String, juce::String> blobs; };
    std::vector<Give> give;
    for (auto& [id, d] : deliveries)
        if (d.error.isEmpty())
            for (auto& [ownerId, index] : others)
                for (auto& r : index.requests)
                    if (r.id == id) give.push_back ({ id, store.folder().getChildFile (juce::File::createLegalFileName (r.file)), d.blobs });
    inBackground<std::vector<Part>> (alive, [k = key(), head = text (root), give, store = store]
    {
        std::vector<Part> parts;
        parts.push_back ({ "indice", seal::close (k, "indice", head), {} });
        for (auto& g : give)
        {
            if (! g.blobs.empty())
            {
                for (auto& [name, blob] : g.blobs) parts.push_back ({ name, {}, blob }); // ya subida
                continue;
            }
            juce::MemoryBlock song, sound;
            g.song.loadFileAsData (song);
            parts.push_back ({ "copia-" + g.id, seal::close (k, "copia-" + g.id, song), {} });
            const auto ref = backups::Store::soundRefOf (g.song);
            if (ref.isNotEmpty() && store.soundFile (ref).loadFileAsData (sound))
                parts.push_back ({ "sonido-" + g.id, seal::close (k, "sonido-" + g.id, sound), {} });
        }
        return parts;
    },
    [this, print, then] (std::vector<Part> parts)
    {
        write (juce::String (kDevice) + deviceId(), std::move (parts), {}, [this, print, then] (bool ok, juce::String, std::map<juce::String, juce::String> blobs)
        {
            if (ok)
            {
                indexPrint = print;
                host.props->setValue ("registroHuella", asking == nullptr && deliveries.empty() ? print : juce::String ("-"));
                for (auto& [id, d] : deliveries)
                    for (auto* what : { "copia-", "sonido-" })
                        if (const auto it = blobs.find (what + id); it != blobs.end()) d.blobs[it->first] = it->second;
            }
            then();
        });
    });
}

void DeviceShare::request (const RemoteBackup& b, std::function<void (juce::File, juce::String)> done)
{
    askingDone = std::move (done);
    askingFor = b;
    asking = std::make_unique<Request> (Request { juce::Uuid().toString().substring (0, 12), b.device, b.file });
    askingUntil = ticks() + 75000; // el otro mira cada medio minuto
    pollSoon();
}

void DeviceShare::cancelRequest()
{
    askingDone = nullptr;
    asking.reset();
    pollSoon();
}

void DeviceShare::endRequest (juce::File file, const juce::String& error)
{
    asking.reset();
    if (auto done = std::exchange (askingDone, nullptr)) done (file, error);
    pollSoon();
}

void DeviceShare::receive (const juce::String& device, const juce::String& commit)
{
    juce::ignoreUnused (device);
    const auto id = asking->id;
    askingUntil = ticks() + 180000; // ya está allí: solo falta bajarla
    readTree (commit, [this, id] (bool ok, std::map<juce::String, juce::String> blobs)
    {
        if (! ok || asking == nullptr || asking->id != id) return;
        readBlob (blobs["copia-" + id], "copia-" + id, [this, id, blobs] (int result, juce::MemoryBlock song)
        {
            if (result <= 0 || asking == nullptr || asking->id != id) return;
            store.folder().createDirectory();
            // Se queda también aquí, con su hora y de dónde es
            const auto file = store.freshFile (from (askingFor.work, askingFor.deviceName), askingFor.when);
            file.replaceWithData (song.getData(), song.getSize());
            const auto ref = backups::Store::soundRefOf (file);
            const auto sound = blobs.find ("sonido-" + id);
            if (ref.isEmpty() || sound == blobs.end() || store.soundFile (ref).existsAsFile()) { endRequest (file, {}); return; }
            readBlob (sound->second, "sonido-" + id, [this, id, file, ref] (int result2, juce::MemoryBlock data)
            {
                if (asking == nullptr || asking->id != id) return;
                if (result2 > 0)
                {
                    store.soundFile (ref).getParentDirectory().createDirectory();
                    store.soundFile (ref).replaceWithData (data.getData(), data.getSize());
                }
                endRequest (file, {});
            });
        });
    });
}

//============================================================================== GitHub
void DeviceShare::withClient (std::function<void (bool)> then)
{
    const auto token = host.token ? host.token() : juce::String();
    if (token != client.token) { client.token = token; client.me.clear(); others.clear(); soundBlobs.clear(); }
    if (token.isEmpty()) { say (txt ("Falta conectar tu cuenta (Social › Cuenta...)"), sharing()); then (false); return; }
    if (host.configure) host.configure (client);
    if (client.me.isNotEmpty()) { then (true); return; }
    client.verify ([this, then] (juce::String login, juce::String error)
    {
        if (login.isEmpty())
        {
            if (sharing()) say (txt ("No se pudo comprobar la cuenta: ") + error, true);
            then (false);
            return;
        }
        client.ensureRepo ([this, then] (bool ok, juce::String error2)
        {
            if (! ok) { client.me.clear(); if (sharing()) say (error2, true); }
            then (ok);
        });
    });
}

juce::MemoryBlock DeviceShare::text (const juce::var& v)
{
    const auto s = juce::JSON::toString (v, true);
    return { s.toRawUTF8(), s.getNumBytesAsUTF8() };
}

void DeviceShare::api (const juce::String& method, const juce::String& path, const juce::var& body, std::function<void (int, juce::var)> done)
{
    send (method, path, body.isVoid() ? juce::MemoryBlock() : text (body), std::move (done));
}

void DeviceShare::send (const juce::String& method, const juce::String& path, const juce::MemoryBlock& body, std::function<void (int, juce::var)> done,
                        std::function<void (juce::int64, juce::int64)> progress)
{
    juce::StringPairArray h;
    h.set ("Accept", "application/vnd.github+json");
    h.set ("Authorization", "Bearer " + client.token);
   #if ! JUCE_WASM
    h.set ("User-Agent", "MIDIScoreRecordingSession");
   #endif
    if (method != "GET") h.set ("Content-Type", "application/json");
    web::request (method, client.api + "/repos/" + client.me + "/" + library::Client::repoName + path, h, body,
                  [here = std::weak_ptr<bool> (alive), done] (web::Response r) { if (! here.expired()) done (r.status, r.json()); }, std::move (progress));
}

void DeviceShare::refs (std::function<void (bool, Refs)> done)
{
    // (la hora, para que ningún caché conteste con lo de antes)
    api ("GET", "/git/matching-refs/heads/msrs/?t=" + juce::String (juce::Time::currentTimeMillis()), {}, [done] (int status, juce::var v)
    {
        Refs all;
        if (const auto* list = v.getArray())
            for (auto& r : *list)
                all[r["ref"].toString().fromFirstOccurrenceOf ("refs/heads/", false, false)] = r["object"]["sha"].toString();
        done (status == 200 && v.isArray(), std::move (all));
    });
}

void DeviceShare::readTree (const juce::String& commit, std::function<void (bool, std::map<juce::String, juce::String>)> done)
{
    api ("GET", "/git/trees/" + commit, {}, [done] (int status, juce::var v)
    {
        std::map<juce::String, juce::String> blobs;
        if (const auto* list = v["tree"].getArray())
            for (auto& e : *list) blobs[e["path"].toString()] = e["sha"].toString();
        done (status == 200, std::move (blobs));
    });
}

void DeviceShare::readBlob (const juce::String& blob, const juce::String& label, std::function<void (int, juce::MemoryBlock)> done)
{
    if (blob.isEmpty()) { done (-1, {}); return; }
    juce::StringPairArray h;
    h.set ("Accept", "application/vnd.github.raw");
    h.set ("Authorization", "Bearer " + client.token);
   #if ! JUCE_WASM
    h.set ("User-Agent", "MIDIScoreRecordingSession");
   #endif
    web::request ("GET", client.api + "/repos/" + client.me + "/" + library::Client::repoName + "/git/blobs/" + blob, h, {},
                  [this, here = std::weak_ptr<bool> (alive), label, done] (web::Response r)
    {
        if (here.expired()) return;
        if (! r.ok()) { done (0, {}); return; }
        struct Opened { bool ok = false; juce::MemoryBlock data; };
        auto body = std::make_shared<juce::MemoryBlock> (std::move (r.data));
        inBackground<Opened> (alive, [k = key(), label, body]
        {
            Opened o;
            o.ok = seal::open (k, label, *body, o.data);
            return o;
        }, [done] (Opened o) { done (o.ok ? 1 : -1, std::move (o.data)); });
    });
}

void DeviceShare::write (const juce::String& branch, std::vector<Part> parts, std::function<bool (const Refs&)> stillFine,
                         std::function<void (bool, juce::String, std::map<juce::String, juce::String>)> done,
                         std::function<void (juce::int64, juce::int64)> progress)
{
    // Los archivos, uno a uno; el árbol; el commit (sin padre); y la rama, que pasa a ser él
    struct Job { std::vector<Part> parts; size_t next = 0; std::map<juce::String, juce::String> blobs; std::function<void()> step; };
    auto job = std::make_shared<Job>();
    job->parts = std::move (parts);
    auto fail = [job, done] { auto keep = job; job->step = nullptr; done (false, {}, {}); };
    job->step = [this, weak = std::weak_ptr<Job> (job), branch, stillFine, done, fail, progress]
    {
        auto j = weak.lock();
        if (j == nullptr) return;
        while (j->next < j->parts.size() && j->parts[j->next].blob.isNotEmpty())
        {
            j->blobs[j->parts[j->next].name] = j->parts[j->next].blob;
            ++j->next;
        }
        if (j->next < j->parts.size())
        {
            auto part = std::make_shared<Part> (std::move (j->parts[j->next]));
            ++j->next;
            // (el JSON, a mano: con 60 MB dentro, pasarlo por juce::var son varias copias)
            inBackground<juce::MemoryBlock> (alive, [part]
            {
                juce::MemoryBlock body;
                const auto add = [&body] (const char* text) { body.append (text, std::strlen (text)); };
                add ("{\"encoding\":\"base64\",\"content\":\"");
                const auto encoded = juce::Base64::toBase64 (part->closed.getData(), part->closed.getSize()); // (el corriente: el de FastBase64 es el de JUCE)
                part->closed.reset();
                body.append (encoded.toRawUTF8(), encoded.getNumBytesAsUTF8());
                add ("\"}");
                return body;
            },
            [this, j, part, fail, progress] (juce::MemoryBlock body)
            {
                send ("POST", "/git/blobs", body, [j, part, fail] (int status, juce::var v)
                {
                    if (status != 201) { fail(); return; }
                    j->blobs[part->name] = v["sha"].toString();
                    if (auto step = j->step) step();
                }, progress);
            });
            return;
        }
        juce::Array<juce::var> entries;
        for (auto& [name, blob] : j->blobs)
        {
            auto* e = new juce::DynamicObject();
            e->setProperty ("path", name);
            e->setProperty ("mode", "100644");
            e->setProperty ("type", "blob");
            e->setProperty ("sha", blob);
            entries.add (juce::var (e));
        }
        auto* t = new juce::DynamicObject();
        t->setProperty ("tree", entries);
        api ("POST", "/git/trees", juce::var (t), [this, j, branch, stillFine, done, fail] (int status, juce::var tree)
        {
            if (status != 201) { fail(); return; }
            auto* c = new juce::DynamicObject();
            c->setProperty ("message", "MIDI Score Recording Session: entre mis equipos (cifrado)");
            c->setProperty ("tree", tree["sha"]);
            c->setProperty ("parents", juce::Array<juce::var>());
            api ("POST", "/git/commits", juce::var (c), [this, j, branch, stillFine, done, fail] (int status2, juce::var commit)
            {
                if (status2 != 201) { fail(); return; }
                const auto sha = commit["sha"].toString();
                refs ([this, j, branch, stillFine, done, fail, sha] (bool ok, Refs now)
                {
                    if (! ok || (stillFine && ! stillFine (now))) { fail(); return; }
                    const bool exists = now.count (branch) > 0;
                    auto* r = new juce::DynamicObject();
                    r->setProperty ("sha", sha);
                    if (exists) r->setProperty ("force", true);
                    else        r->setProperty ("ref", "refs/heads/" + branch);
                    api (exists ? "PATCH" : "POST", exists ? "/git/refs/heads/" + branch : juce::String ("/git/refs"), juce::var (r), [j, done, fail, sha] (int status3, juce::var)
                    {
                        if (status3 != 200 && status3 != 201) { fail(); return; }
                        j->step = nullptr;
                        done (true, sha, j->blobs);
                    });
                });
            });
        });
    };
    // (cada petición lleva consigo el trabajo: vive hasta que acaba)
    auto first = job->step;
    first();
}
} // namespace ss
