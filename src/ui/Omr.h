// Omr.h
#pragma once
#include <juce_core/juce_core.h>
#include <functional>

namespace ss::omr
{
/** Reconocimiento de partituras (foto, escaneo o PDF) con Audiveris, si está instalado en el equipo.
    Audiveris lee la imagen y deja un MusicXML (.mxl), que luego se importa como cualquier otro. */

/** Dónde está Audiveris: el elegido a mano (si existe) o en los sitios de siempre; vacío si no está. */
juce::File findAudiveris (const juce::String& chosenPath);

/** Reconoce 'input' en segundo plano; 'done' llega en el hilo de mensajes con el .mxl o el error.
    Devuelve una función para cancelar. */
std::function<void()> recognise (const juce::File& audiveris, const juce::File& input,
                                 std::function<void (juce::File mxl, juce::String error)> done);
} // namespace ss::omr
