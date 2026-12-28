// Working.h
#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include <functional>

namespace ss
{
/** Algo que hay que hacer en el hilo de la ventana y puede tardar (abrir una obra grande, preguntar por los aparatos de sonido):
    lo dice, y lo dibuja ya, antes de ponerse con ello. Al acabar (al salir de su bloque), se quita.
    Lo que se pueda hacer en otro hilo, en otro hilo: esto es para lo que no. */
struct Working
{
    explicit Working (const juce::String& text, bool worthSaying = true) : said (worthSaying && show() != nullptr)
    {
        if (said) show() (text);
    }
    ~Working() { if (said && show() != nullptr) show() ({}); }
    /** Lo pone la ventana principal: enseñar ese texto (o quitarlo, vacío). */
    static std::function<void (const juce::String&)>& show()
    {
        static std::function<void (const juce::String&)> f;
        return f;
    }
private:
    const bool said;
    JUCE_DECLARE_NON_COPYABLE (Working)
};
} // namespace ss
