// GmMap.h
#pragma once
#include "SynthPatch.h"
#include <juce_audio_basics/juce_audio_basics.h>
#include <functional>
#include <memory>

struct tsf;

namespace ss::gmmap
{
/** Un golpe de batería General MIDI hecho con un tono que baja (bombo, timbales) y ruido filtrado
    (caja, platos). Las notas 35-81 del canal 10. */
struct DrumRecipe
{
    float f0 = 0, f1 = 0, sweep = 0.05f, toneDecay = 0.2f, tone = 0;   // tono: de f0 a f1 Hz
    float noiseDecay = 0.1f, noise = 0, highpass = 0.5f;                  // ruido
    bool metallic = false;                                                // platos, cencerro, triángulo
};

/** El sonido de un instrumento General MIDI: el del mapa (si se cambió) o el de fábrica. */
SynthPatch patchFor (int program);
bool isCustom (int program);
void setPatch (int program, const SynthPatch& patch);   // en el mapa (sustituye al de fábrica)
void resetPatch (int program);
/** Un golpe de batería (nota 35-81 del canal 10) en un juego (0 Standard, 8 Room, 16 Power...). */
DrumRecipe drumRecipe (int note, int kit);

/** SoundFont (.sf2) para el modo General MIDI: si hay uno, los instrumentos GM y la batería suenan con él. */
bool loadSoundFont (const juce::File& file, juce::String& error);
void clearSoundFont();
juce::File soundFontFile();
/** Sonidos realistas: el SoundFont GeneralUser GS que acompaña al programa (en la web, el que se
    descargó). Si están activados y no hay otro SoundFont elegido, los instrumentos GM suenan con él. */
juce::File bundledSoundFontFile();
bool realisticSounds();
void setRealisticSounds (bool on);
/** Al arrancar: si toca, cargar el SoundFont incluido. */
void applyRealisticDefault();

/** Una copia propia del SoundFont para un sintetizador (comparte las muestras); nullptr si no hay. */
tsf* newSoundFontInstance();
void closeSoundFontInstance (tsf*);
/** Cambia cada vez que cambia el mapa o el SoundFont. */
int version();

/** El mapa completo, para exportarlo e importarlo (instrumentos, batería y nombre del SoundFont). */
juce::var toVar (bool withLocalPaths);
bool fromVar (const juce::var& v, juce::String& error);
bool exportTo (const juce::File& file);
bool importFrom (const juce::File& file, juce::String& error);
void resetAll();

/** Lo avisa la ventana principal (vuelve a preparar los sintetizadores y guarda el mapa). */
std::function<void()>& onChanged();
void changed();
} // namespace ss::gmmap
