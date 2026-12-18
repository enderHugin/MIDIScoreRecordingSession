// Live.cpp
#include "Live.h"

namespace ss::net
{
Live::Live()
{
    mqtt.onMessage = [this] (const juce::String& t, const juce::MemoryBlock& p) { message (t, p); };
    mqtt.onConnected = [this]
    {
        if (sharing)
        {
            publishPresence();
            scoreDirty = ! lastScore.isEmpty() || ! pendingScore.isEmpty();
            if (pendingScore.isEmpty()) pendingScore = lastScore;
        }
        heartbeat();
        if (onConnection) onConnection (true);
    };
    mqtt.onDisconnected = [this] (const juce::String&) { if (onConnection) onConnection (false); };
}

Live::~Live()
{
    stopTimer();
    if (sharing && mqtt.isConnected())
    {
        mqtt.publish (prefix + juce::String ("conectados/") + me, {}, true);
        mqtt.publish (prefix + juce::String ("obra/") + me, {}, true);
        mqtt.publish (prefix + juce::String ("reproduccion/") + me, {}, true);
    }
    if (mqtt.isConnected())
        for (auto& id : watching)
            mqtt.publish (prefix + juce::String ("mirando/") + id + "/" + me, {}, false);
    mqtt.stop();
}

void Live::setServer (const juce::String& hostPort, const juce::String& webSocketUrl)
{
    if (hostPort.isNotEmpty())
    {
        options.host = hostPort.upToLastOccurrenceOf (":", false, false);
        options.port = hostPort.fromLastOccurrenceOf (":", false, false).getIntValue();
    }
    if (webSocketUrl.isNotEmpty())
        options.webSocketUrl = webSocketUrl;
}

void Live::setIdentity (const juce::String& id, const juce::String& name)
{
    me = id;
    const bool changed = name != myName;
    myName = name;
    if (changed && sharing && mqtt.isConnected())
        publishPresence();
}

void Live::connectIfNeeded()
{
    const bool needed = sharing || listening || ! watching.isEmpty();
    if (needed && ! mqtt.isRunning())
    {
        options.clientId = "msrs-" + me + "-" + juce::String::toHexString (juce::Random::getSystemRandom().nextInt()).substring (0, 4);
        options.willTopic = prefix + juce::String ("conectados/") + me;
        options.willPayload.reset();
        options.willRetain = true;
        mqtt.start (options);
        mqtt.subscribe (prefix + juce::String ("senal/") + me + "/+"); // para conectar directamente
        startTimer (50);
    }
    else if (! needed && mqtt.isRunning())
    {
        stopTimer();
        mqtt.stop();
        everyone.clear();
        if (onPeopleChanged) onPeopleChanged();
    }
}

void Live::setSharing (bool on)
{
    if (on == sharing) return;
    if (! on && mqtt.isConnected())
    {
        // Despedirse: fuera de la lista, sin obra y sin sonar
        mqtt.publish (prefix + juce::String ("conectados/") + me, {}, true);
        mqtt.publish (prefix + juce::String ("obra/") + me, {}, true);
        mqtt.publish (prefix + juce::String ("reproduccion/") + me, {}, true);
    }
    // Quién me mira
    const auto watchersFilter = prefix + juce::String ("mirando/") + me + "/+";
    if (on) mqtt.subscribe (watchersFilter);
    else
    {
        mqtt.unsubscribe (watchersFilter);
        watchingMe.clear();
        if (onWatchersChanged) onWatchersChanged();
    }
    sharing = on;
    sharingSince = on ? juce::Time::currentTimeMillis() : 0;
    if (on)
    {
        scoreDirty = true;
        if (mqtt.isConnected()) publishPresence();
    }
    connectIfNeeded();
}

void Live::setListening (bool on)
{
    if (on == listening) return;
    listening = on;
    const auto filter = prefix + juce::String ("conectados/+");
    if (on)
    {
        listenSince = juce::Time::getMillisecondCounter();
        mqtt.subscribe (filter);
    }
    else
    {
        mqtt.unsubscribe (filter);
        everyone.clear();
        if (onPeopleChanged) onPeopleChanged();
    }
    connectIfNeeded();
}

void Live::watch (const juce::String& id)
{
    if (watching.contains (id)) return;
    watching.add (id);
    connectIfNeeded();
    mqtt.subscribe (prefix + juce::String ("conectados/") + id); // si se va y vuelve (para seguir viéndolo solo)
    lastHeartbeat = 0; // decirlo en seguida
}

void Live::unwatch (const juce::String& id)
{
    watching.removeString (id);
    mqtt.unsubscribe (prefix + juce::String ("conectados/") + id);
    if (mqtt.isConnected())
        mqtt.publish (prefix + juce::String ("mirando/") + id + "/" + me, {}, false); // ya no miro
    connectIfNeeded();
}

void Live::sendSignal (const juce::String& to, const juce::var& message)
{
    if (! mqtt.isConnected() || to.isEmpty()) return;
    const auto json = juce::JSON::toString (message, true);
    mqtt.publish (prefix + juce::String ("senal/") + to + "/" + me, juce::MemoryBlock (json.toRawUTF8(), json.getNumBytesAsUTF8()), false);
}

void Live::setTitle (const juce::String& title)
{
    if (title == myTitle) return;
    myTitle = title;
    if (sharing && mqtt.isConnected()) publishPresence();
}

void Live::updateScore (const juce::MemoryBlock& gz, const juce::String& title)
{
    if (title != myTitle)
    {
        myTitle = title;
        if (sharing && mqtt.isConnected()) publishPresence();
    }
    if (gz == lastScore) return;
    pendingScore = gz;
    scoreDirty = true;
}

void Live::updateGesture (const juce::String& json)
{
    if (sharing)
        pendingGesture = json;
}

void Live::updatePlayback (const juce::String& json)
{
    juce::ignoreUnused (json); // ya no se manda: se oye el sonido de la pantalla
}

void Live::heartbeat()
{
    if (! mqtt.isConnected() || watching.isEmpty())
        return;
    auto* o = new juce::DynamicObject();
    o->setProperty ("nombre", myName);
    const auto json = juce::JSON::toString (juce::var (o), true);
    for (auto& id : watching)
        mqtt.publish (prefix + juce::String ("mirando/") + id + "/" + me, juce::MemoryBlock (json.toRawUTF8(), json.getNumBytesAsUTF8()), false);
    lastHeartbeat = juce::Time::getMillisecondCounter();
}

void Live::publishPresence()
{
    auto* o = new juce::DynamicObject();
    o->setProperty ("nombre", myName);
    o->setProperty ("obra", myTitle);
    o->setProperty ("desde", sharingSince);
    o->setProperty ("hora", juce::Time::currentTimeMillis());
    if (myAccount.isNotEmpty()) o->setProperty ("cuenta", myAccount);
    if (myDevice.isNotEmpty()) o->setProperty ("dispositivo", myDevice);
    if (myActive > 0) o->setProperty ("activo", myActive);
    const auto json = juce::JSON::toString (juce::var (o), true);
    mqtt.publish (prefix + juce::String ("conectados/") + me, juce::MemoryBlock (json.toRawUTF8(), json.getNumBytesAsUTF8()), true);
    lastPresence = juce::Time::getMillisecondCounter();
}

void Live::markActive()
{
    myActive = juce::Time::currentTimeMillis();
    if (! sharing || ! mqtt.isConnected())
        return;
    const auto now = juce::Time::getMillisecondCounter();
    if (now - lastActiveSent > 2500)
    {
        lastActiveSent = now;
        publishPresence();
    }
}

std::vector<Live::Person> Live::sessionsOf (const juce::String& account, const juce::String& name) const
{
    std::vector<Person> out;
    for (auto& [other, p] : everyone)
    {
        if (! p.sharing || other == me) continue;
        const bool same = account.isNotEmpty() ? p.account == account
                                               : (p.account.isEmpty() && name.isNotEmpty() && p.name == name);
        if (same) out.push_back (p);
    }
    std::stable_sort (out.begin(), out.end(), [] (const Person& a, const Person& b)
    {
        return juce::jmax (a.active, a.since) > juce::jmax (b.active, b.since);
    });
    return out;
}

void Live::timerCallback()
{
    if (! mqtt.isConnected()) return;
    const auto now = juce::Time::getMillisecondCounter();
    if (sharing)
    {
        if (false && scoreDirty && ! pendingScore.isEmpty() && now - lastScoreSent > 2000) // ya no se manda la obra
        {
            mqtt.publish (prefix + juce::String ("obra/") + me, pendingScore, true);
            lastScore = pendingScore;
            scoreDirty = false;
            lastScoreSent = now;
        }
        // Seguir apareciendo (quien se va sin despedirse deja de verse a los 3 minutos)
        if (now - lastPresence > 60000)
            publishPresence();
        // El puntero, si ha cambiado (como mucho 20 veces por segundo)
        if (false && pendingGesture.isNotEmpty() && pendingGesture != lastGesture && now - lastGestureSent >= 50)
        {
            mqtt.publish (prefix + juce::String ("gesto/") + me,
                          juce::MemoryBlock (pendingGesture.toRawUTF8(), pendingGesture.getNumBytesAsUTF8()), false);
            lastGesture = pendingGesture;
            lastGestureSent = now;
        }
    }
    if (! watching.isEmpty() && (lastHeartbeat == 0 || now - lastHeartbeat > 20000))
        heartbeat();
    {
        // Quien me miraba y lleva 50 s sin decirlo, ya no mira
        const auto wallNow = juce::Time::currentTimeMillis();
        bool gone = false;
        for (auto it = watchingMe.begin(); it != watchingMe.end();)
            if (wallNow - it->second.seen > 50000) { it = watchingMe.erase (it); gone = true; }
            else ++it;
        if (gone && onWatchersChanged) onWatchersChanged();
    }
    // Los que llevan mucho sin dar señales, fuera
    const auto wall = juce::Time::currentTimeMillis();
    bool removed = false;
    for (auto it = everyone.begin(); it != everyone.end();)
        if (wall - it->second.seen > 180000) { it = everyone.erase (it); removed = true; }
        else ++it;
    if (removed && onPeopleChanged) onPeopleChanged();
}

void Live::message (const juce::String& topic, const juce::MemoryBlock& payload)
{
    const auto rest = topic.fromFirstOccurrenceOf (prefix, false, false);
    if (rest.startsWith ("conectados/"))
    {
        const auto id = rest.fromFirstOccurrenceOf ("/", false, false);
        if (id.isEmpty()) return;
        if (payload.isEmpty())
        {
            if (everyone.erase (id) > 0 && onPeopleChanged) onPeopleChanged();
            return;
        }
        const auto v = juce::JSON::parse (payload.toString());
        if (! v.isObject()) return;
        const bool known = everyone.count (id) > 0;
        auto& p = everyone[id];
        p.id = id;
        p.name = v.getProperty ("nombre", {}).toString().substring (0, 60);
        p.title = v.getProperty ("obra", {}).toString().substring (0, 120);
        p.account = v.getProperty ("cuenta", {}).toString().substring (0, 60);
        p.device = v.getProperty ("dispositivo", {}).toString().substring (0, 60);
        p.since = (juce::int64) v.getProperty ("desde", 0);
        p.active = (juce::int64) v.getProperty ("activo", 0);
        const auto hora = (juce::int64) v.getProperty ("hora", 0);
        p.seen = hora > 0 ? juce::jmin (hora, juce::Time::currentTimeMillis()) : juce::Time::currentTimeMillis();
        p.sharing = true;
        if (juce::Time::currentTimeMillis() - p.seen > 180000)
        {
            everyone.erase (id);   // un resto viejo (se fue sin despedirse)
            return;
        }
        if (onPeopleChanged) onPeopleChanged();
        // Aviso solo de quien llega ahora (no de los que ya estaban al empezar a escuchar)
        if (! known && id != me && onArrived && juce::Time::getMillisecondCounter() - listenSince > 4000)
            onArrived (everyone[id]);
        return;
    }
    if (rest.startsWith ("senal/"))
    {
        // senal/<yo>/<de>
        const auto path = rest.fromFirstOccurrenceOf ("/", false, false);
        if (path.upToFirstOccurrenceOf ("/", false, false) != me) return;
        const auto from = path.fromFirstOccurrenceOf ("/", false, false);
        const auto v = juce::JSON::parse (payload.toString());
        if (from.isNotEmpty() && v.isObject() && onSignal) onSignal (from, v);
        return;
    }
    if (rest.startsWith ("obra/"))
    {
        const auto id = rest.fromFirstOccurrenceOf ("/", false, false);
        if (onScore) onScore (id, payload);
        return;
    }
    if (rest.startsWith ("gesto/"))
    {
        const auto id = rest.fromFirstOccurrenceOf ("/", false, false);
        if (onGesture) onGesture (id, juce::JSON::parse (payload.toString()));
        return;
    }
    if (rest.startsWith ("reproduccion/"))
    {
        const auto id = rest.fromFirstOccurrenceOf ("/", false, false);
        if (onPlayback) onPlayback (id, payload.isEmpty() ? juce::var() : juce::JSON::parse (payload.toString()));
        return;
    }
    if (rest.startsWith ("mirando/"))
    {
        // mirando/<yo>/<quien>
        const auto path = rest.fromFirstOccurrenceOf ("/", false, false);
        if (path.upToFirstOccurrenceOf ("/", false, false) != me) return;
        const auto who = path.fromFirstOccurrenceOf ("/", false, false);
        if (who.isEmpty() || who == me) return;
        bool changed = false;
        if (payload.isEmpty())
            changed = watchingMe.erase (who) > 0;
        else
        {
            const auto v = juce::JSON::parse (payload.toString());
            auto& p = watchingMe[who];
            const auto name = v.getProperty ("nombre", {}).toString().substring (0, 60);
            changed = p.id.isEmpty() || p.name != name;
            p.id = who;
            p.name = name.isNotEmpty() ? name : who.substring (0, 4).toUpperCase();
            p.seen = juce::Time::currentTimeMillis();
        }
        if (changed && onWatchersChanged) onWatchersChanged();
    }
}
} // namespace ss::net
