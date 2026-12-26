// InstrumentPreview.h
#pragma once
#include <functional>

/** «Preescucha»: las tres notas de muestra al elegir un instrumento. Quien manda es la ventana principal
    (el botón del elegidor de instrumentos); aquí se pregunta. El botón «Probar» de cada editor suena siempre. */
namespace ss::instrumentpreview
{
inline std::function<bool()>& allowed()
{
    static std::function<bool()> f;
    return f;
}
inline bool on() { return ! allowed() || allowed()(); }
} // namespace ss::instrumentpreview
