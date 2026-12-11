// IconSets.h
#pragma once
#include <juce_gui_basics/juce_gui_basics.h>

namespace ss
{
/** Juegos de iconos para el programa y sus archivos (.mid y .session). Se elige uno en Ver;
    "Los de siempre" (id vacío) es el icono con que se instaló. Los dibujos salen de
    tools/iconos/generar.py, que escribe IconSetsData.cpp. */
namespace iconsets
{
struct SetData
{
    const char* id;
    const char* name;
    bool forSmallSizes; // pensado para verse bien a 16 y 32 px
    const char* app;
    const char* mid;
    const char* session;
};
const std::vector<SetData>& builtInData();
const char* classicIconPngBase64();

enum class Kind { App, Mid, Session };

/** El juego elegido ("" = el de siempre). */
juce::String current();
/** El icono dibujado al tamaño pedido (cuadrado). */
juce::Image render (const juce::String& setId, Kind kind, int size);
/** Para mostrarlo en un menú. */
std::unique_ptr<juce::Drawable> preview (const juce::String& setId);

/** Lo aplica: ventanas del programa, y en Windows los accesos directos y los iconos de los archivos;
    en la web, el icono de la pestaña. Lo guarda en los ajustes. */
void choose (juce::PropertiesFile& settings, const juce::String& setId);
/** Al arrancar: vuelve a poner el elegido (una reinstalación pone los de siempre). */
void restore (juce::PropertiesFile& settings);
/** Para una ventana nueva. */
void applyToWindow (juce::Component& window);
/** Dónde está el icono de un tipo de archivo, para el registro de Windows ("programa.exe,0" si es el de siempre). */
juce::String fileIconLocation (Kind kind);
} // namespace iconsets
} // namespace ss
