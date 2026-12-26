// Shortcuts.h
#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include <array>
#include <functional>
#include <map>
#include <optional>
#include <vector>

namespace ss
{
/** Combinación de modificadores para la rueda del ratón (bits). */
namespace wheelmods
{
enum : int { None = 0, Shift = 1, Ctrl = 2, Alt = 4, Off = -1 };
}

/** El ratón como atajo: la rueda y los botones, con Ctrl / Alt / Mayús o sin nada. Van como teclas con un código
    propio, y así comparten todo con las del teclado (lista, conflictos, esquemas). */
namespace mousekeys
{
enum : int { WheelUp = 0x7a0001, WheelDown, WheelLeft, WheelRight, MiddleClick, RightClick, LeftClick, Back, Forward };
inline bool isMouse (int code) noexcept { return code >= WheelUp && code <= Forward; }
inline bool isWheel (int code) noexcept { return code >= WheelUp && code <= WheelRight; }
/** El código de lo que se ha hecho con el ratón (wheel, nullptr si es un clic), o 0. */
int codeFor (const juce::MouseEvent&, const juce::MouseWheelDetails* wheel) noexcept;
}

/** Lo primero que mira quien recibe la rueda o un clic: si es el atajo de algo, lo hace y devuelve true (y ese clic o
    esa vuelta de rueda ya no hacen lo suyo). La pone MainComponent. */
inline std::function<bool (const juce::MouseEvent&, const juce::MouseWheelDetails*)> mouseShortcut;
/** Los botones laterales (atrás y adelante), que JUCE no da: los recoge MainComponent del sistema. Mientras se elige
    un atajo, se los queda el editor. */
inline std::function<void (int code)> extraMouseButton;

/** Sobre qué actúa la rueda. */
enum class WheelTarget { None, Note, Clef, Key, MeterNum, MeterDen, Dynamic, Hairpin, Program, Anywhere, MixerStrip, Slur };

enum class WheelAction
{
    NoteAlter, NoteDuration, NoteArticulation, NoteVelocity, NoteFill, ClefOctave, ClefType, KeyFifths, MeterNum, MeterDen,
    Dynamic, Hairpin, Program, ZoomZone, ZoomWidth, ScrollSideways, TrackHue,
    HairpinLength, SlurLength,         // Ctrl: la duración, como en las notas
    DynamicEffect, HairpinEffect,       // Alt+Mayús: con efecto, o solo representa lo leído
    NoteStretch,                        // Ctrl+Mayús sobre varias elegidas: estirarlas o encogerlas en el tiempo (como el zoom a lo ancho, pero de la música)
    TrackHueReset, count                // Alt+Mayús sobre una pista del mezclador: su color, el de fábrica
};
constexpr int kNumWheelActions = (int) WheelAction::count;

struct WheelDef
{
    WheelAction action;
    const char* id;
    const char* name;  // en el editor
    const char* hint;  // en la etiqueta junto al ratón
    WheelTarget target;
    int defaultMods;
};

/** Atajos de teclado y de la rueda del ratón, personalizables (atajos.json y esquemas). */
class Shortcuts
{
public:
    struct KeyAction
    {
        juce::String id, category, name;
        juce::Array<juce::KeyPress> defaults;
        std::function<void()> run;
        int command = 0;          // orden del menú (para mostrar el atajo en el menú)
        bool fixed = false;       // solo informativo (no se puede cambiar)
        juce::String fixedText;   // texto de las teclas fijas
        juce::String opposite;    // la contraria («subir» / «bajar»): al ponerle la rueda a una, la otra se lleva el otro sentido
    };

    Shortcuts();

    // --- Teclado ---
    std::vector<KeyAction> actions;
    void setDefaults (const juce::String& id, juce::Array<juce::KeyPress> keys, bool dropOverride);
    juce::Array<juce::KeyPress> keysFor (const juce::String& id) const;
    void setKeys (const juce::String& id, juce::Array<juce::KeyPress> keys);
    bool isCustomised (const juce::String& id) const { return keyOverrides.count (id) > 0; }
    void resetKeys (const juce::String& id) { keyOverrides.erase (id); changed(); }
    const KeyAction* find (const juce::KeyPress& pressed) const;
    const KeyAction* actionFor (const juce::String& id) const;
    const KeyAction* actionForCommand (int command) const;
    juce::String textFor (const juce::String& id) const;       // los atajos, separados por comas
    juce::String textForCommand (int command) const;
    /** Qué acción (que no sea `except`) usa ya esa tecla; "" si ninguna. */
    juce::String whoUses (const juce::KeyPress& key, const juce::String& except = {}) const;
    /** Para la rueda: lo que ya hace esa combinación según lo que haya debajo del ratón («Nota: más fuerte...»). */
    juce::StringArray wheelUses (int mods) const;

    // --- Rueda ---
    static const std::array<WheelDef, kNumWheelActions>& wheelDefs();
    int wheelMods (WheelAction a) const;
    void setWheelMods (WheelAction a, int mods);
    bool isCustomised (WheelAction a) const { return wheelOverride[(size_t) a] != kDefault; }
    void resetWheel (WheelAction a) { wheelOverride[(size_t) a] = kDefault; changed(); }
    std::optional<WheelAction> wheelFor (WheelTarget target, int mods) const;
    /** Lo que hace la rueda sobre ese elemento con otros modificadores (para la etiqueta). */
    std::vector<WheelAction> wheelActionsOn (WheelTarget target) const;

    // --- Todo ---
    void resetAll();
    juce::var factory;   // los de fábrica, si no son los del programa (como toVar): a ellos vuelve resetAll
    juce::StringArray conflicts() const;
    juce::var toVar (bool onlyChanges) const;
    void fromVar (const juce::var& v);
    bool saveTo (const juce::File& f, bool onlyChanges) const;
    bool loadFrom (const juce::File& f);

    std::function<void()> onChanged;

    // --- Utilidades ---
    static bool matches (const juce::KeyPress& binding, const juce::KeyPress& pressed);
    static juce::String describe (const juce::KeyPress& k);       // en castellano: "Ctrl+Mayús+S"
    static int modsOf (const juce::ModifierKeys& m);
    static juce::String modsText (int mods);                       // "Alt + rueda"
    static juce::String storeKey (const juce::KeyPress& k);
    static juce::KeyPress loadKey (const juce::String& s);

private:
    static constexpr int kDefault = -2;
    std::map<juce::String, juce::Array<juce::KeyPress>> keyOverrides;
    std::array<int, kNumWheelActions> wheelOverride;
    void changed() { if (onChanged) onChanged(); }
};
} // namespace ss
