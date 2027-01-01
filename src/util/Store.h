// Store.h
#pragma once
#include <juce_core/juce_core.h>

namespace ss
{
/** La versión de la tienda (Microsoft Store). El programa es el mismo: cuando Windows lo arranca desde un
    paquete de tienda (MSIX) le da una «identidad de paquete», y entonces:
    - no se actualiza solo (las versiones nuevas las reparte la tienda);
    - no descarga programas (lo que hace falta va dentro del paquete);
    - no apunta nada en el registro de Windows ni en su carpeta (los tipos de archivo los declara el paquete).
    Lo sabe por esa identidad o por el archivo «store.txt» que el paquete lleva junto al programa.
    Para probar ese comportamiento fuera de un paquete: variable de entorno MSRS_TIENDA=1. */
namespace store
{
bool packaged();
/** Nombre completo del paquete (vacío si no hay paquete, o si se ha forzado con MSRS_TIENDA). */
juce::String packageName();
} // namespace store
} // namespace ss
