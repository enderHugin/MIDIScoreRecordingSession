// QrCode.h
#pragma once
#include <juce_gui_basics/juce_gui_basics.h>

namespace ss
{
/** Un código QR (blanco y negro, con su margen) del texto dado; cada módulo de moduleSize píxeles. */
juce::Image makeQrImage (const juce::String& text, int moduleSize = 6);

/** Ventana con un QR para llevar la cuenta de GitHub a otro dispositivo: el móvil lo lee con la
    cámara y abre la web ya conectada (el token va en la parte de la dirección que no se manda a
    ningún servidor, tras «#»). */
void showAccountQr (const juce::String& token, juce::Component* centreAround);

/** En la web, al arrancar: si la dirección trae «#cuenta=...», devuelve el token y lo quita de la
    dirección (y del historial). En el escritorio, vacío. */
juce::String takeAccountFromAddress();
/** En la web, la cuenta se guarda además aparte, en el acto (los ajustes van con todo lo demás y pueden no llegar a
    guardarse). known: si hay algo apuntado; token vacío entonces es «desconectada a propósito». En el escritorio, nada. */
struct AccountCopy { bool known = false; juce::String token, why; };
AccountCopy readAccountCopy();
void writeAccountCopy (const juce::String& token);
} // namespace ss
