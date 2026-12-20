// Agogics.h
#pragma once
#include "Song.h"
#include <vector>

namespace ss::agogics
{
/** Una indicación de la interpretación sacada del mapa de tempo (los cambios ocultos, el rubato):
    rit., accel., a tempo, un calderón, o el tempo de una sección («♩≈ 96»). */
struct Mark
{
    enum Kind { Tempo, Rit, Accel, ATempo, Fermata };
    int tick = 0;
    Kind kind = Tempo;
    double bpm = 0.0;     // con Tempo: el de la sección
    juce::String text;    // «rit.», «poco rit.», «molto rit.», «accel.», «a tempo» (vacío con Tempo y Fermata)
    // Los leídos y guardados en la obra (Song::tempoMarks): cuál es, y si es extra o solo representa
    uint32_t id = 0;
    bool extra = false, showOnly = false;
};

/** Las indicaciones que se leen en el tempo de la interpretación. Solo si hay cambios ocultos (los
    escritos ya se ven como «♩ = N»); si no, ninguna. */
std::vector<Mark> fromTempoMap (const Song& song);

/** Una huella del mapa de tempo (para no recalcular si no ha cambiado). */
juce::int64 signature (const Song& song);
} // namespace ss::agogics
