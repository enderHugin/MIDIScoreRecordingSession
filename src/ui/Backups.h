// Backups.h
#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include <functional>
#include <set>
#include "../model/Song.h"

namespace ss::backups
{
/** Copias de seguridad de lo que se está haciendo: una carpeta con un archivo por copia, con la obra, la fecha y la
    hora en el nombre («Vals 2026-12-23 15.13.42.session»). Ninguna se escribe encima de otra. */
class Store
{
public:
    explicit Store (juce::File folderToUse) : dir (std::move (folderToUse)) {}
    const juce::File& folder() const { return dir; }

    /** Un nombre libre para una copia de esa obra, hecha a esa hora. */
    juce::File freshFile (const juce::String& work, juce::Time when) const;
    /** Guarda aquí una copia de ese archivo (con la hora que se diga). Si ya está, no la repite. */
    bool keep (const juce::File& source, const juce::String& work, juce::Time when) const;
    /** Si la carpeta pasa de lo que puede ocupar, se quitan las más viejas (nunca las últimas). */
    void trim() const;

    /** El sonido grabado de una obra, aparte y una sola vez (las copias lo nombran: Song::soundRef). */
    static juce::String soundName (const RenderedSound&);
    juce::File soundFile (const juce::String& ref) const;
    /** A qué sonido se refiere una copia (vacío: a ninguno). */
    static juce::String soundRefOf (const juce::File& copy);
    /** Lo guarda si no está ya. */
    void keepSound (const Song& withSound, const juce::String& ref) const;
    /** Le devuelve a una copia su sonido grabado, si está aquí. */
    void restoreSound (Song&) const;

    struct Entry { juce::File file; juce::String work; juce::Time when; juce::int64 size = 0;
                   juce::String device, deviceName, remoteFile; }; // (estos, si está en otro dispositivo; file, entonces, vacío)
    /** Las que hay, la más reciente primero. */
    std::vector<Entry> list() const;

private:
    juce::File dir;
};

/** Las copias que están en tus otros dispositivos (ver DeviceShare). */
struct Elsewhere
{
    juce::String thisDevice;
    std::function<std::vector<Store::Entry>()> list;     // puede ir llegando con la ventana abierta
    std::function<void (const Store::Entry&, std::function<void (juce::File, juce::String error)>)> bring;
    std::function<void()> cancel;
};

/** La ventana «Copias de seguridad»: elegir una y abrirla (como obra sin guardar: no toca ningún archivo). */
void showWindow (const Store&, std::unique_ptr<Elsewhere>, std::function<void (const Store::Entry&)> onOpen);
} // namespace ss::backups
