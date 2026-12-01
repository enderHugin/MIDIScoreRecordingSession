// SongIO.h
#pragma once
#include "Song.h"

/** Guardar/abrir proyectos (.sesion, XML) e importar/exportar archivos MIDI estándar. */
namespace ss::io
{
bool saveProject (const Song& song, const juce::File& file, juce::String& error);
bool loadProject (const juce::File& file, Song& song, juce::String& error);
bool exportMidi (const Song& song, const juce::File& file, juce::String& error);
bool importMidi (const juce::File& file, Song& song, juce::String& error);
Clef guessClef (const std::vector<Note>& notes);
} // namespace ss::io
