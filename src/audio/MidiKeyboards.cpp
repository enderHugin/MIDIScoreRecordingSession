// MidiKeyboards.cpp
#include "MidiKeyboards.h"
#include "../model/Song.h"

namespace ss
{
namespace
{
bool isNumber (const juce::String& s) { return s.isNotEmpty() && s.length() < 4 && s.containsOnly ("0123456789"); }

/** El aparato físico de un identificador, y cuál de sus puertos es (1, 2...). JUCE numera con -2, -3... los que comparten el
    mismo en Windows; en Linux es «cliente-puerto». Vacío: no se sabe. */
juce::String deviceOfId (const juce::String& id, int& port)
{
    port = 1;
    const auto base = id.upToLastOccurrenceOf ("-", false, false), number = id.fromLastOccurrenceOf ("-", false, false);
    const bool numbered = base != id && isNumber (number);
    if (id.startsWith ("\\\\?\\"))
    {
        if (! numbered) return id;
        port = number.getIntValue();
        return base;
    }
   #if JUCE_LINUX
    if (numbered && base.containsOnly ("0123456789"))
    {
        port = number.getIntValue() + 1;
        return base;
    }
   #endif
    return {};
}

constexpr double sameInstantMs = 8.0; // para aprender que dos puertos son el mismo teclado
constexpr double copyMs = 40.0;       // sabiéndolo, para reconocer la copia
constexpr double settledMs = 80.0;    // pasado esto, si algo no ha llegado también por el otro, ya no llega
} // namespace

juce::String MidiKeyboards::modelOf (juce::String s)
{
    if (s.startsWith ("MIDIIN") && s.endsWithChar (')'))
        s = s.fromFirstOccurrenceOf ("(", false, false).dropLastCharacters (1);
    if (const auto n = s.upToFirstOccurrenceOf ("- ", false, false); n != s && isNumber (n))
        s = s.fromFirstOccurrenceOf ("- ", false, false);
    if (const auto n = s.fromLastOccurrenceOf ("-", false, false); n != s && isNumber (n))
        s = s.upToLastOccurrenceOf ("-", false, false);
    return s.trim();
}

juce::Array<juce::MidiDeviceInfo> MidiKeyboards::named (juce::Array<juce::MidiDeviceInfo> connected)
{
    const juce::SpinLock::ScopedLockType sl (lock);
    juce::StringArray raw, used;
    for (auto& d : connected) raw.add (d.name);
    // El nombre sin el número que se le pone a un repetido (solo si el otro está: «Teclado-2» puede llamarse así)
    auto plain = [&raw] (const juce::String& n)
    {
        const auto base = n.upToLastOccurrenceOf ("-", false, false);
        return base != n && isNumber (n.fromLastOccurrenceOf ("-", false, false)) && raw.contains (base) ? base : n;
    };
    auto fits = [] (const juce::String& name, const juce::String& base)
    {
        return name == base || (name.startsWith (base + "-") && isNumber (name.substring (base.length() + 1)));
    };
    struct Port { juce::String device; int number = 1; bool physical = false, done = false; };
    std::vector<Port> ports ((size_t) connected.size());
    for (int i = 0; i < connected.size(); ++i)
    {
        auto& p = ports[(size_t) i];
        p.device = deviceOfId (connected[i].identifier, p.number);
        p.physical = connected[i].identifier.startsWith ("\\\\?\\"); // (Windows: ese identificador es siempre el mismo aparato)
    }
    auto give = [&] (int i, const juce::String& name)
    {
        auto& d = connected.getReference (i);
        d.name = name;
        used.add (name);
        ports[(size_t) i].done = true;
        if (const auto it = names.find (d.identifier); it != names.end() && it->second == name)
            return;
        // (Ese nombre podía ser de uno que ya no está: el mismo, en otro USB. Aquel sitio se sigue recordando: si se olvidaba,
        // al volver los dos a donde estaban se les daba nombre de nuevo, según el orden, y se cruzaban)
        names[d.identifier] = name;
        changed = true;
    };
    for (int i = 0; i < connected.size(); ++i) // los ya conocidos, el suyo
        if (const auto it = names.find (connected[i].identifier); it != names.end() && ! used.contains (it->second))
        {
            const auto& p = ports[(size_t) i];
            // (los de la 0.99.9 para los demás puertos, no: el número era el del sistema, que cambia)
            if (p.physical ? p.number == 1 || ! it->second.startsWith ("MIDIIN") : fits (it->second, plain (raw[i])))
                give (i, juce::String (it->second));
        }
    for (int i = 0; i < connected.size(); ++i) // los nuevos
    {
        const auto& p = ports[(size_t) i];
        if (p.done || (p.physical && p.number > 1)) continue;
        const auto base = p.physical && raw[i].startsWith ("MIDIIN") ? modelOf (raw[i]) : plain (raw[i]);
        auto name = p.physical && raw[i].startsWith ("MIDIIN") ? base : raw[i];
        for (int n = 1; used.contains (name); ++n)
            name = n == 1 ? base : base + "-" + juce::String (n);
        give (i, name);
    }
    for (int i = 0; i < connected.size(); ++i) // y los demás puertos de un aparato, con el nombre del aparato
    {
        const auto& p = ports[(size_t) i];
        if (p.done) continue;
        const auto first = names.find (p.device);
        auto name = (first != names.end() ? first->second : modelOf (raw[i])) + " (puerto " + juce::String (p.number) + ")";
        while (used.contains (name)) name << "'";
        give (i, name);
    }
    here = used;
    hereIds.clear();
    for (auto& d : connected) hereIds[d.name] = d.identifier;
    findDevices();
    return connected;
}

void MidiKeyboards::findDevices()
{
    deviceOf.clear();
    for (const bool connected : { false, true }) // (los conectados, al final: mandan, si el nombre fue también de otro sitio)
    for (auto& [id, name] : names)
    {
        int port = 1;
        const auto now = hereIds.find (name);
        if ((now != hereIds.end() && now->second == id) != connected) continue;
        if (! id.startsWith ("\\\\?\\") && ! here.contains (name)) continue; // (en Linux el número vale mientras está enchufado)
        if (const auto device = deviceOfId (id, port); device.isNotEmpty())
            deviceOf[name] = device;
    }
}

/** (con el cerrojo) ¿Son el mismo teclado? */
bool MidiKeyboards::linked (const Pair& p) const
{
    if (same.count (p) > 0) return true;
    if (apart.count (p) > 0) return false;
    const auto a = deviceOf.find (p.first), b = deviceOf.find (p.second);
    return a != deviceOf.end() && b != deviceOf.end() && a->second == b->second;
}

bool MidiKeyboards::isConnected (const juce::String& name) const
{
    const juce::SpinLock::ScopedLockType sl (lock);
    return here.contains (name);
}

juce::String MidiKeyboards::nameOf (const juce::String& identifier, const juce::String& otherwise) const
{
    const juce::SpinLock::ScopedLockType sl (lock);
    const auto it = names.find (identifier);
    return it != names.end() ? it->second : otherwise;
}

bool MidiKeyboards::isCopy (const juce::String& port, const juce::MidiMessage& m, double ms)
{
    const int size = m.getRawDataSize();
    if (port.isEmpty() || size < 1 || size > 3 || m.getRawData()[0] >= 0xF0)
        return false;
    const auto* raw = m.getRawData();
    Recent now;
    now.port = port;
    now.note = m.isNoteOnOrOff();
    now.ms = ms;
    // (sin el canal: cada puerto puede mandar por el suyo; un final de nota, venga como venga)
    now.what = m.isNoteOff() ? (0x80 << 16) | (raw[1] << 8)
                             : ((raw[0] & 0xF0) << 16) | (size > 1 ? raw[1] << 8 : 0) | (size > 2 ? raw[2] : 0);

    const juce::SpinLock::ScopedLockType sl (lock);
    while (! recent.empty() && (ms - recent.front().ms > settledMs || recent.size() > 400))
    {
        judge (recent.front());
        recent.pop_front();
    }
    bool copy = false;
    for (auto it = recent.rbegin(); it != recent.rend() && ms - it->ms <= copyMs; ++it)
    {
        if (it->port == port || it->what != now.what || it->with.count (port) > 0 || now.with.count (it->port) > 0)
            continue;
        const auto pair = pairOf (it->port, port);
        const bool known = linked (pair);
        if (! known && ms - it->ms > sameInstantMs)
            continue;
        it->with.insert (port);
        now.with.insert (it->port);
        if (known)
        {
            copy = true;
            if (now.note) alone.erase (pair);
        }
        // Nota, final y nota, iguales y en el mismo instante, sin ninguna suelta en medio (si no son del mismo aparato, más)
        else if (now.note && ++hits[pair] >= (apart.count (pair) > 0 || modelOf (it->port) == modelOf (port) ? 3 : 6))
        {
            hits.erase (pair);
            if (apart.erase (pair) == 0) same.insert (pair);
            changed = copy = true;
        }
    }
    recent.push_back (std::move (now));
    return copy;
}

void MidiKeyboards::judge (const Recent& r)
{
    if (! r.note) return;
    // Una nota que solo ha llegado por uno: los que parecían el mismo, no; y los que lo eran, si pasa por los dos lados, tampoco
    for (auto it = hits.begin(); it != hits.end();)
    {
        const auto& p = it->first;
        const bool mine = p.first == r.port || p.second == r.port;
        it = mine && r.with.count (p.first == r.port ? p.second : p.first) == 0 ? hits.erase (it) : std::next (it);
    }
    std::set<juce::String> others;
    for (auto& [name, device] : deviceOf) others.insert (name);
    for (auto& p : same)
        if (p.first == r.port || p.second == r.port) others.insert (p.first == r.port ? p.second : p.first);
    for (auto& other : others) lonely (r, other);
}

/** Una nota que ha llegado por un puerto, y por ese otro no. */
void MidiKeyboards::lonely (const Recent& r, const juce::String& other)
{
    const auto p = pairOf (r.port, other);
    if (other == r.port || r.with.count (other) > 0 || ! linked (p)) return;
    auto& a = alone[p];
    if (++a[r.port] > 2) a[r.port] = 2;
    if (a[p.first] < 2 || a[p.second] < 2) return;
    alone.erase (p);
    if (same.erase (p) == 0) apart.insert (p);
    changed = true;
}

juce::StringArray MidiKeyboards::portsOf (const juce::String& port) const
{
    const juce::SpinLock::ScopedLockType sl (lock);
    juce::StringArray out { port };
    for (int i = 0; i < out.size(); ++i)
    {
        const auto from = out[i];
        for (auto& p : same)
            if (p.first == from || p.second == from) out.addIfNotAlreadyThere (p.first == from ? p.second : p.first);
        for (auto& [name, device] : deviceOf)
            if (name != from && linked (pairOf (from, name))) out.addIfNotAlreadyThere (name);
    }
    return out;
}

namespace
{
constexpr int maxIds = 8;

/** El modelo, para reconocerlo en otro equipo: «SMK25-2», «SMK25 MIDI 1» (Linux, Android) y «smk25» son lo mismo. */
juce::String looseModel (const juce::String& name)
{
    auto s = MidiKeyboards::modelOf (name.upToFirstOccurrenceOf (" (puerto ", false, false)).toLowerCase();
    if (const auto n = s.fromLastOccurrenceOf (" midi ", false, false); n != s && isNumber (n))
        s = s.upToLastOccurrenceOf (" midi ", false, false);
    return s.trim();
}

void noteId (juce::StringArray& ids, const juce::String& id)
{
    if (id.isEmpty()) return;
    ids.removeString (id);
    ids.insert (0, id);
    while (ids.size() > maxIds) ids.remove (ids.size() - 1);
}
} // namespace

bool MidiKeyboards::settle (Song& song, const juce::Array<juce::MidiDeviceInfo>& outputs) const
{
    struct Want { Track* track; int index; juce::String name, now; juce::StringArray ids; };
    std::vector<Want> wants;
    for (auto& t : song.tracks)
        for (int i = 0; i < t.midiInputs.size(); ++i)
        {
            const auto it = t.midiIds.find (t.midiInputs[i]);
            wants.push_back ({ &t, i, t.midiInputs[i], {}, it != t.midiIds.end() ? it->second : juce::StringArray() });
        }
    juce::StringArray taken;
    auto take = [&taken] (Want& w, const juce::String& name) { w.now = name; taken.add (name); };
    bool any = false;
    {
        const juce::SpinLock::ScopedLockType sl (lock);
        // 1: el mismo aparato (lo último que fue, antes que lo de otras veces). El modelo, porque en Linux y en la web ese
        // número puede acabar siendo de otro
        for (int rank = 0; rank < maxIds; ++rank)
            for (auto& w : wants)
                if (w.now.isEmpty() && rank < w.ids.size())
                    for (auto& [name, id] : hereIds)
                        if (id == w.ids[rank] && ! taken.contains (name) && looseModel (name) == looseModel (w.name)) { take (w, name); break; }
        // 2: uno con su nombre
        for (auto& w : wants)
            if (w.now.isEmpty() && here.contains (w.name) && ! taken.contains (w.name))
                take (w, w.name);
        // 3: de otro equipo (aquí no se ha visto nunca): uno del mismo modelo que no tenga nadie, en orden
        std::stable_sort (wants.begin(), wants.end(), [] (const Want& a, const Want& b) { return a.name.compareNatural (b.name) < 0; });
        auto sorted = here;
        sorted.sortNatural();
        for (auto& w : wants)
        {
            if (w.now.isNotEmpty() || w.name.contains (" (puerto ") || w.name.startsWith ("MIDIIN")
                || std::any_of (names.begin(), names.end(), [&w] (const auto& n) { return n.second == w.name || w.ids.contains (n.first); }))
                continue;
            for (auto& name : sorted)
                if (! taken.contains (name) && ! name.contains (" (puerto ") && looseModel (name) == looseModel (w.name)) { take (w, name); break; }
        }
        for (auto& t : song.tracks)
        {
            juce::StringArray inputs;
            std::map<juce::String, juce::StringArray> ids;
            if (const auto it = t.midiIds.find (Track::midiOutputKey); it != t.midiIds.end() && t.usesMidiOutput()) ids.insert (*it);
            for (int i = 0; i < t.midiInputs.size(); ++i)
            {
                const auto w = std::find_if (wants.begin(), wants.end(), [&] (const Want& x) { return x.track == &t && x.index == i; });
                // Otro puerto de uno que aquí se llama distinto: ya va con él (con su nombre de antes traería al otro)
                const auto base = w->name.upToFirstOccurrenceOf (" (puerto ", false, false);
                if (w->now.isEmpty() && base != w->name
                    && std::any_of (wants.begin(), wants.end(), [&] (const Want& x) { return x.track == &t && x.name == base && x.now.isNotEmpty() && x.now != base; }))
                    continue;
                const auto name = w->now.isNotEmpty() ? w->now : w->name;
                if (const auto id = hereIds.find (name); id != hereIds.end() && w->now.isNotEmpty()) noteId (w->ids, id->second);
                inputs.addIfNotAlreadyThere (name);
                if (! w->ids.isEmpty()) ids[name] = w->ids;
            }
            any = any || inputs != t.midiInputs;
            t.midiInputs = inputs;
            t.midiIds = std::move (ids);
        }
    }
    // Las salidas: igual (varias pistas pueden ir a la misma)
    for (auto& t : song.tracks)
    {
        if (! t.usesMidiOutput()) continue;
        auto& ids = t.midiIds[Track::midiOutputKey];
        if (ids.isEmpty()) ids.add (t.midiOutput);
        const juce::MidiDeviceInfo* found = nullptr;
        auto look = [&] (auto fits) { if (found == nullptr) for (auto& d : outputs) if (fits (d)) { found = &d; break; } };
        const auto model = looseModel (t.midiOutputName);
        look ([&] (const auto& d) { return d.identifier == t.midiOutput && (model.isEmpty() || looseModel (d.name) == model); });
        for (auto& id : ids) look ([&] (const auto& d) { return d.identifier == id && looseModel (d.name) == model; });
        look ([&] (const auto& d) { return d.name == t.midiOutputName; });
        if (model.isNotEmpty()) look ([&] (const auto& d) { return looseModel (d.name) == model; });
        if (found == nullptr) continue;
        any = any || found->identifier != t.midiOutput;
        t.midiOutput = found->identifier;
        t.midiOutputName = found->name;
        noteId (ids, found->identifier);
    }
    return any;
}

std::vector<std::pair<juce::String, juce::uint32>> MidiKeyboards::owners (const Song& song) const
{
    std::vector<std::pair<juce::String, juce::uint32>> out;
    for (const bool claiming : { true, false })
        for (auto& t : song.tracks)
            if (t.claimsInputs == claiming)
                for (auto& device : t.midiInputs)
                    for (auto& port : portsOf (device))
                        if (std::none_of (out.begin(), out.end(), [&] (const auto& o) { return o.first == port; }))
                            out.push_back ({ port, t.id });
    return out;
}

bool MidiKeyboards::takeChanged()
{
    const juce::SpinLock::ScopedLockType sl (lock);
    return std::exchange (changed, false);
}

juce::String MidiKeyboards::save() const
{
    const juce::SpinLock::ScopedLockType sl (lock);
    juce::StringArray lines;
    for (auto& [id, name] : names) lines.add ("nombre\t" + id + "\t" + name);
    for (auto& [a, b] : same)      lines.add ("igual\t" + a + "\t" + b);
    for (auto& [a, b] : apart)     lines.add ("aparte\t" + a + "\t" + b);
    return lines.joinIntoString ("\n");
}

void MidiKeyboards::load (const juce::String& text)
{
    const juce::SpinLock::ScopedLockType sl (lock);
    for (auto& line : juce::StringArray::fromLines (text))
    {
        const auto parts = juce::StringArray::fromTokens (line, "\t", "");
        if (parts.size() != 3 || parts[1].isEmpty() || parts[2].isEmpty()) continue;
        if (parts[0] == "nombre")     names[parts[1]] = parts[2];
        else if (parts[0] == "igual")  same.insert (pairOf (parts[1], parts[2]));
        else if (parts[0] == "aparte") apart.insert (pairOf (parts[1], parts[2]));
        // («mismo», de la 0.99.9: iba por nombres que en Windows cambiaban de puerto. Se vuelve a ver al tocar)
    }
    findDevices();
}
} // namespace ss
