// MidiKeyboards.h
#pragma once
#include <juce_audio_devices/juce_audio_devices.h>
#include <deque>
#include <map>
#include <set>
#include <vector>

namespace ss
{
struct Song;

/** Los teclados MIDI, vistos como los ve quien los toca:
     - cada uno conserva su nombre. Dos iguales se llaman igual, y el sistema los numera según el orden en que los
       encuentra: al enchufar uno, el otro pasaba a llamarse como él, y las pistas se cruzaban;
     - uno que entra por dos puertos a la vez es un solo teclado. Se sabe porque lo mismo llega por los dos en el mismo
       instante: esas copias se quitan (sonaba dos veces), y los dos puertos van a la misma pista. */
class MidiKeyboards
{
public:
    /** Los conectados, con el nombre de cada uno. Hilo de mensajes. */
    juce::Array<juce::MidiDeviceInfo> named (juce::Array<juce::MidiDeviceInfo> connected);
    bool isConnected (const juce::String& name) const;
    juce::String nameOf (const juce::String& identifier, const juce::String& otherwise) const;

    /** ¿Es lo mismo que acaba de llegar por otro puerto de ese teclado? De paso, aprende cuáles son el mismo.
        Cualquier hilo. */
    bool isCopy (const juce::String& port, const juce::MidiMessage&, double ms);
    /** Los puertos de ese teclado (al menos, él). */
    juce::StringArray portsOf (const juce::String& port) const;

    /** Qué pista toca cada puerto (la primera, si dos lo piden; la que se está cambiando ahora, antes que ninguna). */
    std::vector<std::pair<juce::String, juce::uint32>> owners (const Song&) const;

    /** Ha cambiado algo desde la última vez que se preguntó. */
    bool takeChanged();
    juce::String save() const;
    void load (const juce::String&);

private:
    using Pair = std::pair<juce::String, juce::String>;
    static Pair pairOf (const juce::String& a, const juce::String& b) { return a < b ? Pair { a, b } : Pair { b, a }; }
    struct Recent
    {
        juce::String port;
        int what = 0;
        bool note = false;
        double ms = 0.0;
        std::set<juce::String> with; // por qué otros puertos ha llegado también
    };
    void judge (const Recent&);

    mutable juce::SpinLock lock;
    std::map<juce::String, juce::String> names;          // identificador -> nombre
    juce::StringArray here;                              // los conectados
    std::set<Pair> same;                                 // puertos que son el mismo teclado
    std::map<Pair, int> hits;                            // coincidencias seguidas de dos que aún no lo son
    std::map<Pair, std::map<juce::String, int>> alone;   // de dos que lo son: notas que solo ha mandado uno
    std::deque<Recent> recent;
    bool changed = false;
};
} // namespace ss
