// MidiWatch.h
#pragma once
#include <juce_events/juce_events.h>

namespace ss
{
/** Los aparatos MIDI que se enchufan y desenchufan en marcha.
    En Windows, uno que se desenchufa con su entrada abierta sigue en la lista del sistema (midiInGetNumDevs) hasta que se
    cierra: ni se nota que se ha ido ni, al volver a enchufarlo, que ha vuelto, y la conexión se queda muerta. Aquí se sabe
    por el propio aparato (Plug and Play), en el momento. En los demás sistemas no hace falta: no hace nada. */
class MidiWatch
{
public:
    /** onChange, en el hilo de mensajes: al irse o llegar un aparato, y varias veces durante los segundos siguientes
        (uno recién enchufado puede tardar en estar listo). */
    explicit MidiWatch (std::function<void()> onChange);
    ~MidiWatch();

    /** Si el aparato de ese identificador sigue enchufado (ante la duda, sí). */
    static bool isPresent (const juce::String& identifier);
    /** Los que se han ido desde la última vez que se preguntó, aunque ya hayan vuelto: su conexión de antes no sirve. */
    bool hasGone (const juce::String& identifier) const;
    void forgetGone();

private:
    struct Pimpl;
    std::unique_ptr<Pimpl> pimpl;
    JUCE_DECLARE_NON_COPYABLE (MidiWatch)
};
} // namespace ss
