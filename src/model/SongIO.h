// SongIO.h
#pragma once
#include <string_view>
#include "Song.h"
#include <juce_audio_basics/juce_audio_basics.h>

/** Guardar/abrir proyectos (.session, XML; también los .sesion de antes) e importar/exportar archivos MIDI estándar. */
namespace ss::io
{
/** carried: los SF2 que van dentro (los prepara MainComponent::packSounds). */
bool saveProject (const Song& song, const juce::File& file, juce::String& error, const std::vector<CarriedSoundFont>* carried = nullptr);
bool loadProject (const juce::File& file, Song& song, juce::String& error);
/** Lo mismo, de un XML ya leído (p. ej., el principio de un .session que aún se está bajando). */
/** audio: el sonido grabado en base64, si se apartó del XML antes de leerlo. */
bool loadProjectXml (const juce::XmlElement* root, Song& song, juce::String& error, std::string_view audio = {}, const std::vector<std::string_view>* fonts = nullptr);
/** El elemento <Render> (sonido grabado): sus datos y marcas de tiempo, y su MP3 si withAudio. */
std::shared_ptr<RenderedSound> readRender (const juce::XmlElement& render, bool withAudio);
bool exportMidi (const Song& song, const juce::File& file, juce::String& error);
bool importMidi (const juce::File& file, Song& song, juce::String& error);
/** Lectura de lo tocado al abrir un MIDI: los valores de partida de este usuario (la obra se queda los suyos). */
PlayingRead& readingDefaults() noexcept;
/** Al abrir un MIDI, la batería (canal 10) entra separada: una pista por instrumento. */
bool& drumsApart() noexcept;

/** Glissando: el margen del pitch bend (RPN 0) que usan los glissandos, en semitonos. */
constexpr int kGlissBendRange = 24;
bool hasGliss (const Track& t);
/** Mensajes para fijar el margen del pitch bend en ese canal (al empezar). */
std::vector<juce::MidiMessage> glissSetup (int channel);
/** El deslizamiento de una nota con glissando: pitch bend desde la mitad de la nota hasta llegar
    a la siguiente, y vuelta al centro al acabar. add (tick, mensaje). */
void glissEvents (const Track& t, const Note& n, int channel, const std::function<void (double tick, const juce::MidiMessage&)>& add);
Clef guessClef (const std::vector<Note>& notes);
/** Pone claves 8va / 8vb en los pasajes muy agudos o muy graves de la pista (cada pentagrama por su
    lado), para que no queden tantas notas lejos del pentagrama. Rehace los cambios de octava. */
void chooseOctaveClefs (const Song& song, Track& t);
juce::MidiMessage toMidiMessage (const MidiEvent& e, int channel);
} // namespace ss::io
