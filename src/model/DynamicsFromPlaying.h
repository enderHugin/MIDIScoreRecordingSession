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
    Result apply (Song& song, Track& track);
}
} // namespace ss
