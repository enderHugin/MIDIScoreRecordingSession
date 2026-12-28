// Chromecast.h
#pragma once
#include <juce_core/juce_core.h>
#include <vector>

namespace ss::cast
{
/** El sonido a un Chromecast sin navegador: el programa habla con él directamente (como hace Chrome).
    Lo busca en la wifi (mDNS), se conecta (TLS, puerto 8009), abre el receptor genérico de Google
    (gratis: no hace falta dar de alta nada) y le da el MP3 en directo que sirve CastServer. Mientras
    suena, le pregunta por dónde va, para medir el retraso. */
struct Chromecast
{
    juce::String name;    // el que se le puso al configurarlo («Salón»)
    juce::String model;   // «Chromecast», «Google Home»...
    juce::String host;    // su dirección en la red
    int port = 8009;
};

/** Busca los Chromecast de la red (bloquea timeoutMs: llamar fuera del hilo de la ventana). */
std::vector<Chromecast> findChromecasts (int timeoutMs);

/** Empieza a sonar en ese Chromecast (lo de antes, si había otro, se para). Vuelve enseguida: la
    conexión sigue en otro hilo; castStatus() dice cómo va. */
void castTo (const Chromecast& device, const juce::String& url, const juce::String& title);
/** Para la tele y suelta la conexión. wait: hasta que haya terminado (al cerrar el programa). */
void stopCasting (bool wait = false);
/** El Chromecast al que se está mandando (vacío: a ninguno). */
juce::String castingTo();
/** Cómo va, para enseñarlo («Conectando con Salón...», «Sonando en Salón.», el error...). */
juce::String castStatus();
/** true mientras suena (la tele ha empezado a reproducir). */
bool castPlaying();
} // namespace ss::cast
