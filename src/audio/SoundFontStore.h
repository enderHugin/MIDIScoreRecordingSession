// SoundFontStore.h
#pragma once
#include "../model/Song.h"
#include "GmMap.h"
#include <set>

/** Los SF2 de las pistas (los que no son el de Configuración): los que se importan y los que traen las obras. Cada uno se
    guarda en la carpeta del programa con su huella, y las obras lo piden por ella: en cualquier equipo donde esté, es el mismo. */
namespace ss::soundfonts
{
struct Ref
{
    juce::String id, name, part; // la huella del SF2 entero; su nombre; la del recorte que trae la obra (solo lo que usa)
    bool empty() const { return id.isEmpty(); }
    juce::String key() const { return id.isEmpty() ? juce::String() : id + "|" + part; }
};
Ref refOf (const SynthPatch&);
void putRef (SynthPatch&, const Ref&);

/** Dónde se guardan (la pone la ventana principal; sin ella, no hay ninguno). */
void setFolder (const juce::File&);
/** El archivo con el que suena: el entero, si está en este equipo; si no, el recorte de la obra. Si no hay, File(). */
juce::File fileOf (const Ref&);
/** El de Configuración, si no es el de serie, también vale para las obras que lo piden por su huella (se calcula aparte;
    al acabar, avisa por gmmap::onSoundFontChanged). File(): ninguno. */
void alsoFind (const juce::File& configured);
juce::String idOfConfigured(); // vacía: ninguno, o aún no se sabe
/** Está aquí el entero (y no solo lo que trae la obra). */
bool isWhole (const Ref&);
struct Item { Ref ref; juce::int64 size = 0; };
std::vector<Item> list(); // los enteros, por nombre
void remove (const Ref&);

/** Ya abierto; nullptr si no lo está (need lo abre en segundo plano y avisa por gmmap::onSoundFontChanged). */
std::shared_ptr<const gmmap::Font> loaded (const Ref&);
void need (const Ref&);
bool loading (const Ref&);
/** Cuando esté abierto (o ya, si lo está; o si no se puede): sigue abierto mientras dura la llamada. Hilo de mensajes. */
void whenReady (const Ref&, std::function<void()>);

/** Copia uno a la carpeta y lo abre, sin parar el programa. done, en el hilo de mensajes; el SF2 sigue abierto mientras
    dura la llamada (y después, si alguna pista se lo ha quedado). */
void import (const juce::File& file, std::function<void (juce::String error, Ref)> done);
/** Guarda los que trae una obra (los que no estén ya), comprobando que son los que dicen ser. */
bool isPrint (const juce::String&); // ¿tiene forma de huella?
void keepFrom (const std::vector<CarriedSoundFont>&);

/** La huella de un archivo (se recuerda mientras no cambie). */
juce::String idOf (const juce::File&);
juce::String idOf (const juce::MemoryBlock&);
/** Un SF2 con solo esos instrumentos (banco y número) y las muestras que tocan. */
bool cut (const juce::MemoryBlock& whole, const std::set<std::pair<int, int>>& presets, juce::MemoryBlock& out);
} // namespace ss::soundfonts
