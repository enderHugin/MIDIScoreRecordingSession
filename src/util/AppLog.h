// AppLog.h
#pragma once
#include <juce_core/juce_core.h>

namespace ss::applog
{
/** El registro del programa (registro.log, junto a los ajustes), para encontrar fallos:
    qué se hacía, qué falló, y si la ventana deja de responder, desde cuándo y dónde estaba
    (en Windows, la pila del hilo de la ventana). Cada línea con la hora y el hilo. */
void init (const juce::File& folder);
void write (const juce::String& text);
/** Lo que se está haciendo ahora en el hilo de la ventana (si se queda colgada, se dice qué era). */
void doing (const juce::String& what);
juce::File file();

/** Lo llama un temporizador del hilo de la ventana: «sigo vivo». */
void alive();
/** Un cierre inesperado: la pila de donde pasó. */
void crashed();
void shutdown();
} // namespace ss::applog
