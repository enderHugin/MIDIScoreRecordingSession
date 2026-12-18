// CastServer.h
#pragma once
#include <juce_core/juce_core.h>
#include <vector>

namespace ss::cast
{
/** El sonido a la tele, sin dar de alta nada (como cam-ui):
    - El programa sirve en la wifi lo que sale por el master como MP3 en directo (http://<PC>:<puerto>/sonido.mp3).
    - Chromecast: una página servida por el propio programa (abierta en Chrome o Edge en este PC, por
      localhost: así el navegador deja usar el icono de Cast) le pide al receptor genérico de Google que
      reproduzca ese MP3, y va diciendo por dónde va la tele (para medir el retraso).
    - DLNA (Samsung AllShare, LG, Sony...): se busca la tele en la red y se le manda el mismo MP3.
    Mientras alguien escucha, el PC se calla (salvo que se pida que suene también). */

// ---- Hilo de audio ----
/** Copia la salida del aparato (si se está enviando). */
void capture (const float* const* outputs, int numOutputs, int numSamples, double deviceRate);
/** true: el PC no debe sonar (la tele está escuchando y no se ha pedido que suene también aquí). */
bool silenceLocal();

// ---- El servidor ----
bool start (juce::String& error);
void stop();
bool isRunning();
int port();
/** Direcciones de este PC en la red (la primera, la más probable para la wifi de casa). */
juce::StringArray addresses();
/** La página para elegir la tele (en este PC). */
juce::String pageUrl();
/** El MP3 en directo, visto desde otro aparato de la red (host: una de addresses(); vacío = la primera). */
juce::String streamUrl (const juce::String& host = {});
/** Cuántos están escuchando ahora (tele, DLNA...). */
int listeners();
/** Por dónde va la tele en el MP3 (segundos desde que empezó a escucharlo), para medir el retraso. */
void receiverPosition (double seconds);
/** Retraso medido de la tele (segundos; negativo si aún no se sabe). Solo Chromecast lo dice. */
double measuredDelay();
void setAlsoLocal (bool on);
bool alsoLocal();
/** El título que verá la tele. */
void setTitle (const juce::String& title);

// ---- DLNA ----
struct Renderer
{
    juce::String name, host, controlUrl, serviceType;
};
/** Busca las teles y altavoces DLNA de la red (bloquea timeoutMs: llamar fuera del hilo de la ventana). */
std::vector<Renderer> findRenderers (int timeoutMs);
bool playOn (const Renderer& r, juce::String& error);
bool stopOn (const Renderer& r, juce::String& error);
} // namespace ss::cast
