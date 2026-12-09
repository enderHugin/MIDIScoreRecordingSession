// MusicXml.h
#pragma once
#include "Song.h"

namespace ss::io
{
/** Importa MusicXML (.musicxml, .xml o comprimido .mxl): partes como pistas (dos pentagramas =
    gran pentagrama), notas con sus alturas y duraciones (ligaduras de unión juntas), acordes y voces,
    compases y cambios de compás, armadura, tempo, dinámicas, reguladores, pedal, articulaciones,
    letra, repeticiones e instrumento MIDI. */
bool importMusicXml (const juce::File& file, Song& song, juce::String& error);
bool isMusicXmlFile (const juce::File& file);
} // namespace ss::io
