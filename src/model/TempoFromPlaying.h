// TempoFromPlaying.h
#pragma once

#include "Song.h"
#include "Agogics.h"

namespace ss
{
/** Lectura del tempo de lo tocado, con el mismo sistema que las dinámicas: del mapa de tempo de una
    interpretación (un cambio por pulso) se leen los símbolos de una partitura (el ♩= de cada sección, rit.,
    accel., a tempo, calderones), los normales (los que llevaría una partitura impresa) y los extra (los
    pasajeros). Los símbolos que mandan dan el tempo; cada pulso guarda cuánto se aparta de él (su rubato), de
    modo que suena como el original. Si se cambia un símbolo que manda, todo lo que abarca se mueve con él
    conservando el rubato. El original se guarda siempre (Song::playedTempo). */
namespace tempoFromPlaying
{
    /** Lee (o vuelve a leer, del original) con ese ajuste; con el nivel 0, quita lo leído. Sin un tempo
        tocado (solo tempos escritos), no hace nada. */
    void apply (Song& song, const PlayingRead& reading);
    /** El tempo que dan los símbolos que mandan en ese tick (sin el rubato). */
    double symbolTempo (const Song& song, int tick);
    /** Rehace el mapa de tempo que suena: símbolos que mandan × rubato de cada pulso. */
    void rebuild (Song& song);
    /** Que un símbolo mande o solo represente, sin que nada suene distinto (el rubato absorbe la diferencia). */
    void setEffect (Song& song, uint32_t markId, bool effect);
    /** Lo que se dibuja (sin los extra, si no se ven). */
    std::vector<agogics::Mark> shown (const Song& song);
    /** Cuánto se aparta lo que suena del original: la mayor diferencia de tempo, en %, y la de duración total. */
    struct Loss { double maxPercent = 0.0, secondsOriginal = 0.0, secondsNow = 0.0; int marks = 0, extras = 0; bool has = false; };
    Loss loss (const Song& song);
}
} // namespace ss
