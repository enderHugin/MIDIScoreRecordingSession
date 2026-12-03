// GeneralMidi.h
#pragma once
#include <juce_core/juce_core.h>
#include <vector>

namespace ss
{
/** Nombre de los 128 instrumentos General MIDI (0-127). */
const char* gmInstrumentName (int program);

/** Juegos de batería (canal 10): número de programa y nombre (los de GS / GM2). */
struct DrumKit { int program; const char* name; };
const std::vector<DrumKit>& gmDrumKits();
const char* gmDrumKitName (int program);   // nullptr si no es un juego de batería
/** Un programa válido para el canal 10: el mismo si es un juego; si no, el estándar (0).
    (Algunos archivos ponen, p. ej., el 118 "Synth Drum" en el canal 10, y el GS de Windows calla.) */
int validDrumKit (int program);

/** Adivina el instrumento por el nombre de la pista ("Flute (Classic)" -> 73 Flute;
    "Electric Drum Kit" -> batería electrónica). Devuelve -1 si no reconoce nada. */
int guessProgramFromName (const juce::String& trackName, bool& isDrums);
} // namespace ss
