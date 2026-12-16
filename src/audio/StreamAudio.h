// StreamAudio.h
#pragma once
#include <juce_audio_basics/juce_audio_basics.h>

namespace ss::streamaudio
{
/** El sonido del directo (pantalla compartida).
    - Quien comparte: lo que sale por los altavoces se copia (si alguien lo pide) y otro hilo lo
      lee ya pasado a 24 kHz, para mandarlo.
    - Quien mira: lo que llega se mete aquí y el hilo de audio lo suma a la salida.
    Sin cerrojos en el hilo de audio (colas de un escritor y un lector). */
constexpr int rate = 24000;   // lo que viaja: 24 kHz, estéreo, 16 bits

// Hilo de audio
void capture (const float* const* outputs, int numOutputs, int numSamples, double deviceRate);
void mixInto (float* const* outputs, int numOutputs, int numSamples, double deviceRate);

// Quien comparte: empezar / dejar de copiar, y leer lo copiado (a 24 kHz, intercalado L R L R...)
void setCapturing (bool on);
int readCaptured (juce::int16* dest, int maxFrames);

// Quien mira: lo recibido (24 kHz, intercalado), y empezar / dejar de sonar
void setPlaying (bool on);
void pushReceived (const juce::int16* samples, int frames);
} // namespace ss::streamaudio
