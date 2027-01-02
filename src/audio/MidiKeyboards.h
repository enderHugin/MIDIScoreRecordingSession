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
     - cada uno conserva su nombre. Dos iguales se llaman igual, y el sistema numera los aparatos y sus puertos según el
       orden en que los encuentra (SMK25, SMK25-2, MIDIIN3, MIDIIN4): de un día para otro cambiaban, y las pistas se
       cruzaban. Aquí manda el identificador: en Windows, el del aparato físico;
     - los puertos de un mismo aparato son un solo teclado, mientras no se vea que por cada uno llega algo distinto. Y
       también los de aparatos distintos si lo mismo llega por los dos en el mismo instante. Las copias se quitan
       (sonaba dos veces), y todos sus puertos van a la misma pista. */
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
    /** «SMK25-2» y «MIDIIN3 (SMK25)» -> «SMK25». */
    static juce::String modelOf (juce::String name);
    /** Los puertos de ese teclado (al menos, él). */
    juce::StringArray portsOf (const juce::String& port) const;

    /** Qué pista toca cada puerto (la primera, si dos lo piden; la que se está cambiando ahora, antes que ninguna). */
    std::vector<std::pair<juce::String, juce::uint32>> owners (const Song&) const;

    /** Los aparatos de las pistas de una obra, con los que hay en este equipo: al abrirla, al conectar alguno y al guardarla.
        Cada uno se busca por lo que es (su identificador), luego por su nombre y, si la obra viene de otro equipo, por su
        modelo; y se apunta cuál es aquí. Lo que no está conectado se queda como estaba. true si alguna pista cambia. */
    bool settle (Song&, const juce::Array<juce::MidiDeviceInfo>& outputs) const;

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
    void lonely (const Recent&, const juce::String& other);
    bool linked (const Pair&) const;
    void findDevices();

    mutable juce::SpinLock lock;
    std::map<juce::String, juce::String> names;          // identificador -> nombre
    juce::StringArray here;                              // los conectados
    std::map<juce::String, juce::String> hereIds;        // ... nombre -> identificador
    std::map<juce::String, juce::String> deviceOf;       // nombre -> el aparato físico (si se sabe)
    std::set<Pair> same;                                 // puertos de aparatos distintos que son el mismo teclado
    std::set<Pair> apart;                                // puertos del mismo aparato que no lo son (cada uno manda lo suyo)
    std::map<Pair, int> hits;                            // coincidencias seguidas de dos que aún no lo son
    std::map<Pair, std::map<juce::String, int>> alone;   // de dos que lo son: notas que solo ha mandado uno
    std::deque<Recent> recent;
    bool changed = false;
};
} // namespace ss
