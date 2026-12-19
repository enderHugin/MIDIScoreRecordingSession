// DynamicsFromPlaying.h
#pragma once

#include "Song.h"

namespace ss
{
/** Lectura de lo tocado: lee las dinámicas de cómo está tocada una pista (la fuerza de cada nota, como viene
    de un MIDI) y las escribe como en una partitura: las normales (las que llevaría una partitura impresa:
    una por pasaje, los reguladores largos) y las extra (todo lo demás que se nota), y acentos. En un piano
    (dos pistas seguidas: las dos manos), una sola lectura para las dos, escrita en la de arriba, que manda en
    las dos. Luego traduce la fuerza de cada nota a su matiz respecto a las marcas que mandan, de modo que
    suena como antes. Los pedales no se tocan: solo se dice cuáles son extra (cuando el patrón ya se ha visto). */
namespace dynamicsFromPlaying
{
    /** Lee (o vuelve a leer, del original guardado en cada nota) toda la obra con ese ajuste; con el nivel 0,
        quita lo leído. Solo las pistas que guardan su original. */
    void applyAll (Song& song, const PlayingRead& reading);
    /** Una pista sola (sin emparejar las manos de un piano). */
    void apply (Song& song, Track& track, const PlayingRead& reading);
    /** Quita lo leído: sin dinámicas ni reguladores, y cada nota con su fuerza original. */
    void undo (Track& track);
    /** ¿Guarda la pista la fuerza original de sus notas? (viene de un MIDI) */
    bool hasOriginal (const Track& track);
    /** Lo que suena cada nota ahora (sin los acentos del compás), y dejarlas sonando así después de
        cambiar sus marcas (cada nota guarda el matiz que haga falta). */
    std::vector<int> sounding (const Song& song, const Track& track);
    void keepSounding (const Song& song, Track& track, const std::vector<int>& target);
    /** Que esa nota suene a 'target' (1..127): guarda el matiz que haga falta respecto a su dinámica. */
    void setSounding (const Song& song, const Track& track, Note& note, int target);
    /** Cuánto se aparta lo que suena del original (las notas que lo guardan). */
    struct Loss
    {
        double meanPercent = 0.0, maxPercent = 0.0;
        int notes = 0, changed = 0, dynamics = 0, hairpins = 0, extras = 0, pedals = 0, extraPedals = 0;
    };
    Loss loss (const Song& song);
}
} // namespace ss
