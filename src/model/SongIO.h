// SongIO.h
#pragma once
#include "Song.h"
#include <juce_audio_basics/juce_audio_basics.h>

/** Guardar/abrir proyectos (.session, XML; también los .sesion de antes) e importar/exportar archivos MIDI estándar. */
namespace ss::io
{
bool saveProject (const Song& song, const juce::File& file, juce::String& error);
bool loadProject (const juce::File& file, Song& song, juce::String& error);
bool exportMidi (const Song& song, const juce::File& file, juce::String& error);
bool importMidi (const juce::File& file, Song& song, juce::String& error);
Clef guessClef (const std::vector<Note>& notes);
juce::MidiMessage toMidiMessage (const MidiEvent& e, int channel);
} // namespace ss::io
