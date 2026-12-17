// TempoFit.h
#pragma once
#include "Transkun.h"
#include "../model/Song.h"
#include <map>

/** El tempo de una grabación sobre una partitura que ya está bien escrita: empareja las notas de la
    grabación (transcritas, en segundos) con las de la partitura (en ticks) y saca de ahí el mapa de
    tempo, un cambio en cada nota o acorde emparejado. La partitura no se toca; al tocarla, cada nota
    cae donde la tocó el intérprete: el rubato (la agógica) de la grabación. */
namespace ss::tempofit
{
struct Result
{
    double startBpm = 0;              // antes del primer emparejado
    std::map<int, double> changes;    // tick -> negras por minuto (desde ahí)
    int scoreEvents = 0, recordingEvents = 0, anchors = 0;
    double fixedError = 0;            // con un tempo fijo, cuánto se desviaría (mediana, en s): para decir lo que se gana
    double seconds = 0;               // lo que dura lo emparejado en la grabación
    int firstTick = 0;                // el primer emparejado: su tick en la partitura...
    double firstSeconds = 0;          // ...y cuándo suena en la grabación (para colocar la grabación)
};

/** false + error si casi nada empareja (¿otra obra?, ¿otra tonalidad?). */
bool fit (const Song& song, const std::vector<transkun::Note>& recording, Result& result, juce::String& error);

/** Lo pone en la obra: el tempo del principio, los cambios (los de la interpretación, que no se ven en
    la partitura) y la barra al 100 %. */
void apply (Song& song, const Result& result);
} // namespace ss::tempofit
