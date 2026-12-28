// MidiKeyboards.cpp
#include "MidiKeyboards.h"
#include "../model/Song.h"

namespace ss
{
namespace
{
/** «SMK25-2» -> «SMK25»; «MIDIIN3 (SMK25)» y «2- SMK25», también: el nombre del aparato, sin el del puerto. */
juce::String modelOf (juce::String s)
{
    if (s.startsWith ("MIDIIN") && s.endsWithChar (')'))
        s = s.fromFirstOccurrenceOf ("(", false, false).dropLastCharacters (1);
    if (const auto n = s.upToFirstOccurrenceOf ("- ", false, false); n.isNotEmpty() && n != s && n.containsOnly ("0123456789"))
        s = s.fromFirstOccurrenceOf ("- ", false, false);
    if (const auto n = s.fromLastOccurrenceOf ("-", false, false); n.isNotEmpty() && n != s && n.length() < 3 && n.containsOnly ("0123456789"))
        s = s.upToLastOccurrenceOf ("-", false, false);
    return s.trim();
}

constexpr double sameInstantMs = 8.0; // para aprender que dos puertos son el mismo teclado
constexpr double copyMs = 40.0;       // sabiéndolo, para reconocer la copia
constexpr double settledMs = 80.0;    // pasado esto, si algo no ha llegado también por el otro, ya no llega
} // namespace

juce::Array<juce::MidiDeviceInfo> MidiKeyboards::named (juce::Array<juce::MidiDeviceInfo> connected)
{
    const juce::SpinLock::ScopedLockType sl (lock);
    // El nombre sin el número que se le pone a un repetido (solo si el otro está: «Teclado-2» puede llamarse así)
    juce::StringArray raw, used;
    for (auto& d : connected) raw.add (d.name);
    auto plain = [&raw] (const juce::String& n)
    {
        const auto base = n.upToLastOccurrenceOf ("-", false, false), number = n.fromLastOccurrenceOf ("-", false, false);
        return base != n && number.isNotEmpty() && number.containsOnly ("0123456789") && raw.contains (base) ? base : n;
    };
    auto fits = [] (const juce::String& name, const juce::String& base)
    {
        return name == base || (name.startsWith (base + "-") && name.substring (base.length() + 1).containsOnly ("0123456789"));
    };
    std::vector<bool> done ((size_t) connected.size(), false);
    for (int i = 0; i < connected.size(); ++i) // los ya conocidos, el suyo
        if (const auto it = names.find (connected[i].identifier);
            it != names.end() && fits (it->second, plain (raw[i])) && ! used.contains (it->second))
        {
            connected.getReference (i).name = it->second;
            used.add (it->second);
            done[(size_t) i] = true;
        }
    for (int i = 0; i < connected.size(); ++i)
    {
        if (done[(size_t) i]) continue;
        const auto base = plain (raw[i]);
        auto name = raw[i];
        for (int n = 1; used.contains (name); ++n)
            name = n == 1 ? base : base + "-" + juce::String (n);
        used.add (name);
        auto& d = connected.getReference (i);
        d.name = name;
        for (auto it = names.begin(); it != names.end();) // (ese nombre era de uno que ya no está: el mismo, en otro USB)
            it = it->second == name ? names.erase (it) : std::next (it);
        names[d.identifier] = name;
        changed = true;
    }
    here = used;
    return connected;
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
        const bool known = same.count (pair) > 0;
        if (! known && ms - it->ms > sameInstantMs)
            continue;
        it->with.insert (port);
        now.with.insert (it->port);
        if (known)
        {
            copy = true;
            if (now.note) alone.erase (pair);
        }
        // Nota, final y nota, iguales y en el mismo instante, sin ninguna suelta en medio (si no son el mismo aparato, más)
        else if (now.note && ++hits[pair] >= (modelOf (it->port) == modelOf (port) ? 3 : 6))
        {
            hits.erase (pair);
            same.insert (pair);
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
    for (auto it = same.begin(); it != same.end();)
    {
        const auto p = *it;
        const bool mine = p.first == r.port || p.second == r.port;
        if (mine && r.with.count (p.first == r.port ? p.second : p.first) == 0)
        {
            auto& a = alone[p];
            ++a[r.port];
            if (a[p.first] >= 2 && a[p.second] >= 2)
            {
                alone.erase (p);
                it = same.erase (it);
                changed = true;
                continue;
            }
        }
        ++it;
    }
}

juce::StringArray MidiKeyboards::portsOf (const juce::String& port) const
{
    const juce::SpinLock::ScopedLockType sl (lock);
    juce::StringArray out { port };
    for (int i = 0; i < out.size(); ++i)
        for (auto& p : same)
        {
            if (p.first == out[i])  out.addIfNotAlreadyThere (p.second);
            if (p.second == out[i]) out.addIfNotAlreadyThere (p.first);
        }
    return out;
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
    for (auto& [a, b] : same)      lines.add ("mismo\t" + a + "\t" + b);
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
        else if (parts[0] == "mismo") same.insert (pairOf (parts[1], parts[2]));
    }
}
} // namespace ss
