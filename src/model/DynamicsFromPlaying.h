// DynamicsFromPlaying.h
#pragma once

#include "Song.h"

namespace ss
{
/** Lee las dinámicas de cómo está tocada una pista (la fuerza de cada nota, como viene de un MIDI) y las
    escribe en la partitura: dinámicas (ppp ... fff) en cada cambio que se note, reguladores donde la fuerza
    sube o baja seguida, y acentos en las notas claramente más fuertes que las de alrededor. Luego traduce la
    fuerza de cada nota a su matiz respecto a esas marcas, de modo que suena exactamente igual que antes:
    los símbolos mandan (si se cambia una dinámica, sube o baja todo lo que abarca) y reproducen los valores
    originales. Quita las dinámicas y reguladores que hubiera en la pista. */
namespace dynamicsFromPlaying
{
    struct Result
    {
        int dynamics = 0, hairpins = 0, accents = 0;
        int inexact = 0; // notas que no han quedado exactas (no debería haber ninguna)
    };
    /** Lee (o vuelve a leer, del original guardado en cada nota) con ese ajuste. */
    Result apply (Song& song, Track& track, const PlayingRead& reading);
    /** Quita lo leído: sin dinámicas ni reguladores, y cada nota con su fuerza original. */
    void undo (Track& track);
    /** ¿Guarda la pista la fuerza original de sus notas? (viene de un MIDI) */
    bool hasOriginal (const Track& track);
    /** Lo que suena cada nota ahora (sin los acentos del compás), y dejarlas sonando así después de
        cambiar sus marcas (cada nota guarda el matiz que haga falta). */
    std::vector<int> sounding (const Song& song, const Track& track);
    void keepSounding (const Song& song, Track& track, const std::vector<int>& target);
    /** Cuánto se aparta lo que suena del original (las notas que lo guardan). */
    struct Loss
    {
        double meanPercent = 0.0, maxPercent = 0.0;
        int notes = 0, changed = 0, dynamics = 0, hairpins = 0;
    };
    Loss loss (const Song& song);
}
} // namespace ss
