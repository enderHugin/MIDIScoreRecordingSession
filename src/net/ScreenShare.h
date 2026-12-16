// ScreenShare.h
#pragma once
#include "Live.h"
#include <juce_gui_basics/juce_gui_basics.h>
#include <memory>

namespace ss::net
{
/** El directo como pantalla compartida: quien compone emite su ventana (la imagen, por trozos que
    cambian, y el ratón) y lo que suena; quien mira lo ve y lo oye tal cual, sin tener que tener los
    mismos instrumentos ni ponerse de acuerdo en la reproducción.

    Viaja directamente de un aparato a otro (WebRTC, canales de datos); el servidor del directo solo
    sirve para presentarse (Live::sendSignal). Si la red no deja conectar directamente, se dice.

    Mensajes (binarios, little endian):
      canal «imagen» (fiable, en orden):
        'T' u16 ancho u16 alto u16 n  y n veces: u16 x u16 y u16 an u16 al u32 bytes  JPEG
        'F'  fin de una imagen (ya se puede enseñar)
      canal «vivo» (sin reenvíos: lo que llega tarde no sirve):
        'C' u16 x u16 y u8 botones          el ratón, en píxeles de la imagen
        'A' u32 número u16 frecuencia u8 canales  muestras de 16 bits intercaladas (20 ms)

    En la web, mirar y emitir lo hace el navegador (juce-web.js) con el mismo formato. */
class ScreenSender
{
public:
    /** 'window': la ventana principal (la que se emite). */
    ScreenSender (Live& live, juce::Component& window);
    ~ScreenSender();

    void setActive (bool sharing);              // emitir (si alguien mira) o no
    void signal (const juce::String& from, const juce::var& message);
    int viewers() const;                         // cuántos lo están viendo ahora

    struct Impl;
private:
    std::shared_ptr<Impl> impl;
};

class ScreenReceiver
{
public:
    ScreenReceiver (Live& live, const juce::String& sharerId);
    ~ScreenReceiver();

    void signal (const juce::var& message);

    /** Lo último que se ha visto (copia) y el ratón; 'onFrame' y 'onStatus' llegan en el hilo de mensajes. */
    juce::Image frame() const;
    juce::Point<int> cursor() const;
    bool cursorDown() const;
    std::function<void()> onFrame;
    std::function<void (const juce::String& status, bool problem)> onStatus;

    struct Impl;
private:
    std::shared_ptr<Impl> impl;
};
} // namespace ss::net
