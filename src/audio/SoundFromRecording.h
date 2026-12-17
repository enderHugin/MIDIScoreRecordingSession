// SoundFromRecording.h
#pragma once
#include "../model/Song.h"
#include <juce_audio_formats/juce_audio_formats.h>
#include <atomic>

/** Una grabación de la obra (el MP3 que exporta MuseScore, o un intérprete) como su sonido grabado:
    dentro de la sesión, de la mano de la partitura. */
namespace ss::soundrec
{
/** Si la grabación sigue la partitura al pie de la letra (la exporta un programa de partituras), solo
    falta saber dónde empieza: se compara cuándo hay ataques en el audio con cuándo empiezan notas en
    la partitura (con su mapa de tempo). Devuelve los segundos de audio antes del tick 0 (negativo: el
    audio empieza ya dentro). confidence: 0-1 (lo claro que es). */
bool findOffset (const Song& song, const juce::File& audio, double& offset, double& confidence, double& audioSeconds,
                 juce::String& error, const std::atomic<bool>* cancel = nullptr);

/** Cómo va la grabación respecto a la partitura, por partes: aunque la exporte un programa de partituras,
    puede irse un poco (redondeos del tempo, calderones, rit. que el MIDI no trae). Compara la armonía
    (los 12 sonidos, cada 0,1 s) del audio con la de la partitura y sigue a las dos a la vez (DTW).
    map: pares (segundo de la partitura, segundo del audio), crecientes. quality: 0-1. */
bool findWarp (const Song& song, const juce::File& audio, std::vector<std::pair<double, double>>& map, double& quality,
               double& audioSeconds, juce::String& error, const std::atomic<bool>* cancel = nullptr);

/** Segundos de la interpretación (con repeticiones y la barra de velocidad) en ese tick de la partitura (la primera vez). */
double perfSecondsAt (const Song& song, int scoreTick);

/** El sonido: el MP3 tal cual (o, si es otro formato, pasado a MP3) y la posición de la partitura en
    cada bloque, sabiendo que el tick 0 suena a los offset segundos del audio. Sin pistas ni huella
    (las pone quien llama). */
std::shared_ptr<RenderedSound> build (const Song& song, const juce::File& audio, double offset, juce::String& error);
/** Igual, con la grabación colocada por partes (findWarp). */
std::shared_ptr<RenderedSound> build (const Song& song, const juce::File& audio, const std::vector<std::pair<double, double>>& map,
                                      juce::String& error);
} // namespace ss::soundrec
