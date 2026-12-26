// Shortcuts.cpp
#include "Shortcuts.h"
#include "../model/Song.h"

namespace ss
{
using namespace wheelmods;

Shortcuts::Shortcuts()
{
    wheelOverride.fill (kDefault);
}

const std::array<WheelDef, kNumWheelActions>& Shortcuts::wheelDefs()
{
    static const std::array<WheelDef, kNumWheelActions> defs { {
        { WheelAction::NoteAlter,      "rueda.nota.alteracion", "Nota: alteraci\xc3\xb3n (doble bemol ... doble sostenido)",
          "alteraci\xc3\xb3n: bb \xc2\xb7 b \xc2\xb7 becuadro \xc2\xb7 # \xc2\xb7 x", WheelTarget::Note, Alt },
        { WheelAction::NoteDuration,   "rueda.nota.figura", "Nota: m\xc3\xa1s larga / m\xc3\xa1s corta",
          "figura m\xc3\xa1s larga / m\xc3\xa1s corta", WheelTarget::Note, Ctrl },
        { WheelAction::NoteArticulation, "rueda.nota.articulacion", "Nota: articulaci\xc3\xb3n (staccato, portato, tenuto, acento, marcato...)",
          "articulaci\xc3\xb3n: \xc2\xb7 / \xc2\xb7\xe2\x80\x93 / \xe2\x80\x93 / > / ^", WheelTarget::Note, Ctrl | Alt },
        { WheelAction::NoteVelocity,   "rueda.nota.fuerza", "Nota: m\xc3\xa1s fuerte / m\xc3\xa1s suave (velocidad)",
          "fuerza (velocidad) +5 / -5", WheelTarget::Note, Shift },
        { WheelAction::NoteFill,       "rueda.nota.duracion_suena", "Nota: cu\xc3\xa1nto suena (staccato ... legato)",
          "cu\xc3\xa1nto suena: +5% / -5%", WheelTarget::Note, Ctrl | Alt | Shift },
        { WheelAction::ClefOctave,     "rueda.clave.octava", "Clave: con o sin 8va",
          "con o sin 8va", WheelTarget::Clef, Alt },
        { WheelAction::ClefType,       "rueda.clave.tipo", "Clave: sol, do en 3.\xc2\xaa, do en 4.\xc2\xaa, fa",
          "sol / do 3.\xc2\xaa / do 4.\xc2\xaa / fa", WheelTarget::Clef, Ctrl },
        { WheelAction::KeyFifths,      "rueda.armadura", "Armadura: un sostenido m\xc3\xa1s / un bemol m\xc3\xa1s",
          "un # m\xc3\xa1s / un b m\xc3\xa1s", WheelTarget::Key, Alt },
        { WheelAction::MeterNum,       "rueda.compas.arriba", "Comp\xc3\xa1s: cifra de arriba (de una en una)",
          "cifra de arriba: +1 / -1", WheelTarget::MeterNum, Alt },
        { WheelAction::MeterDen,       "rueda.compas.abajo", "Comp\xc3\xa1s: cifra de abajo (2, 4, 8, 16...)",
          "cifra de abajo: x2 / :2", WheelTarget::MeterDen, Alt },
        { WheelAction::Dynamic,        "rueda.dinamica", "Din\xc3\xa1mica: m\xc3\xa1s fuerte / m\xc3\xa1s suave",
          "m\xc3\xa1s fuerte / m\xc3\xa1s suave", WheelTarget::Dynamic, Alt },
        { WheelAction::Hairpin,        "rueda.regulador", "Regulador: < o >",
          "crescendo < / diminuendo >", WheelTarget::Hairpin, Alt },
        { WheelAction::Program,        "rueda.instrumento", "Cambio de instrumento: el siguiente / el anterior",
          "instrumento siguiente / anterior", WheelTarget::Program, Alt },
        { WheelAction::ZoomZone,       "rueda.zoom", "Tama\xc3\xb1o de la zona (partitura, mezclador o barra superior)",
          "tama\xc3\xb1o de la zona", WheelTarget::Anywhere, Ctrl },
        { WheelAction::ZoomWidth,      "rueda.zoom.ancho", "Zoom solo a lo ancho (partitura)",
          "zoom a lo ancho", WheelTarget::Anywhere, Ctrl | Shift },
        { WheelAction::ScrollSideways, "rueda.desplazar", "Desplazar la partitura a los lados",
          "desplazar a los lados", WheelTarget::Anywhere, Shift },
        { WheelAction::TrackHue,       "rueda.pista.tono", "Mezclador: tono del color de la pista (sobre el fondo de su franja)",
          "tono del color de la pista", WheelTarget::MixerStrip, Alt },
        // Ctrl: la duración, en todo lo que dura (como la figura de las notas)
        { WheelAction::HairpinLength,  "rueda.regulador.longitud", "Regulador: m\xc3\xa1s largo / m\xc3\xa1s corto (de pulso en pulso)",
          "m\xc3\xa1s largo / m\xc3\xa1s corto (un pulso)", WheelTarget::Hairpin, Ctrl },
        { WheelAction::SlurLength,     "rueda.ligadura.longitud", "Ligadura de expresi\xc3\xb3n: hasta la nota siguiente / la anterior",
          "hasta la nota siguiente / la anterior", WheelTarget::Slur, Ctrl },
        // Alt+Mayús: si el símbolo manda o solo representa lo leído
        { WheelAction::DynamicEffect,  "rueda.dinamica.efecto", "Din\xc3\xa1mica: con efecto / solo representa lo le\xc3\xad" "do",
          "con efecto / solo representa", WheelTarget::Dynamic, Alt | Shift },
        { WheelAction::HairpinEffect,  "rueda.regulador.efecto", "Regulador: con efecto / solo representa lo le\xc3\xad" "do",
          "con efecto / solo representa", WheelTarget::Hairpin, Alt | Shift },
        // (en el mismo orden que WheelAction) Ctrl+Mayús sobre varias notas elegidas: el doble o la mitad, ellas y lo que hay entre ellas
        { WheelAction::NoteStretch,    "rueda.notas.estirar", "Notas elegidas: estirar / encoger en el tiempo (duraci\xc3\xb3n y distancia entre ellas)",
          "estirar / encoger (duraci\xc3\xb3n y distancia)", WheelTarget::Note, Ctrl | Shift },
        { WheelAction::TrackHueReset,  "rueda.pista.sin_color", "Mezclador: quitar el color de la pista (el de f\xc3\xa1" "brica)",
          "quitar el color (el de f\xc3\xa1" "brica)", WheelTarget::MixerStrip, Alt | Shift },
    } };
    return defs;
}

//==============================================================================
void Shortcuts::setDefaults (const juce::String& id, juce::Array<juce::KeyPress> keys, bool dropOverride)
{
    for (auto& a : actions)
        if (a.id == id)
            a.defaults = std::move (keys);
    if (dropOverride)
        keyOverrides.erase (id);
}

juce::Array<juce::KeyPress> Shortcuts::keysFor (const juce::String& id) const
{
    if (auto it = keyOverrides.find (id); it != keyOverrides.end())
        return it->second;
    if (auto* a = actionFor (id))
        return a->defaults;
    return {};
}

void Shortcuts::setKeys (const juce::String& id, juce::Array<juce::KeyPress> keys)
{
    const auto* a = actionFor (id);
    if (a == nullptr || a->fixed)
        return;
    bool same = keys.size() == a->defaults.size();
    for (int i = 0; same && i < keys.size(); ++i)
        same = keys[i] == a->defaults[i];
    if (same) keyOverrides.erase (id);
    else      keyOverrides[id] = std::move (keys);
    changed();
}

const Shortcuts::KeyAction* Shortcuts::actionFor (const juce::String& id) const
{
    for (auto& a : actions)
        if (a.id == id)
            return &a;
    return nullptr;
}

const Shortcuts::KeyAction* Shortcuts::actionForCommand (int command) const
{
    if (command == 0)
        return nullptr;
    for (auto& a : actions)
        if (a.command == command)
            return &a;
    return nullptr;
}

namespace
{
bool isCharBinding (const juce::KeyPress& b)
{
    const int c = b.getKeyCode();
    return c > 32 && c < 127 && ! juce::CharacterFunctions::isLetterOrDigit ((juce::juce_wchar) c)
           && ! b.getModifiers().isCtrlDown() && ! b.getModifiers().isAltDown();
}

int flags (const juce::ModifierKeys& m)
{
    return (m.isShiftDown() ? Shift : 0) | (m.isCommandDown() ? Ctrl : 0) | (m.isAltDown() ? Alt : 0);
}
} // namespace

bool Shortcuts::matches (const juce::KeyPress& b, const juce::KeyPress& k)
{
    if (! b.isValid())
        return false;
    if (isCharBinding (b))
    {
        // Signos (# + - = .): por el carácter, que cambia de sitio según el teclado (con AltGr vale)
        const auto m = k.getModifiers();
        if (m.isCommandDown() && ! m.isAltDown())
            return false;
        return k.getTextCharacter() == (juce::juce_wchar) b.getKeyCode();
    }
    if (flags (b.getModifiers()) != flags (k.getModifiers()))
        return false;
    const int bc = b.getKeyCode(), kc = k.getKeyCode();
    if (bc < 256 && kc < 256)
        return juce::CharacterFunctions::toUpperCase ((juce::juce_wchar) bc) == juce::CharacterFunctions::toUpperCase ((juce::juce_wchar) kc);
    return bc == kc;
}

int mousekeys::codeFor (const juce::MouseEvent& e, const juce::MouseWheelDetails* wheel) noexcept
{
    if (wheel != nullptr)
    {
        if (std::abs (wheel->deltaX) > std::abs (wheel->deltaY)) return wheel->deltaX > 0.0f ? WheelLeft : WheelRight;
        return wheel->deltaY > 0.0f ? WheelUp : wheel->deltaY < 0.0f ? WheelDown : 0;
    }
    return e.mods.isMiddleButtonDown() ? MiddleClick : e.mods.isRightButtonDown() ? RightClick : e.mods.isLeftButtonDown() ? LeftClick : 0;
}

juce::StringArray Shortcuts::wheelUses (int mods) const
{
    juce::StringArray out;
    for (auto& d : wheelDefs())
        if (wheelMods (d.action) == mods)
            out.add (txt (d.name));
    return out;
}

const Shortcuts::KeyAction* Shortcuts::find (const juce::KeyPress& pressed) const
{
    // Primero los signos (así Mayús+3 en un teclado inglés es # y no la figura de Mayús+3)
    for (int pass = 0; pass < 2; ++pass)
        for (auto& a : actions)
            if (! a.fixed && a.run)
                for (auto& b : keysFor (a.id))
                    if (isCharBinding (b) == (pass == 0) && matches (b, pressed))
                        return &a;
    return nullptr;
}

juce::String Shortcuts::whoUses (const juce::KeyPress& key, const juce::String& except) const
{
    for (auto& a : actions)
        if (a.id != except && ! a.fixed)
            for (auto& b : keysFor (a.id))
                if (matches (b, key) || matches (key, b))
                    return a.id;
    return {};
}

juce::String Shortcuts::textFor (const juce::String& id) const
{
    if (auto* a = actionFor (id); a != nullptr && a->fixed)
        return a->fixedText;
    juce::StringArray parts;
    for (auto& k : keysFor (id))
        parts.add (describe (k));
    return parts.joinIntoString (", ");
}

juce::String Shortcuts::textForCommand (int command) const
{
    auto* a = actionForCommand (command);
    if (a == nullptr)
        return {};
    const auto keys = keysFor (a->id);
    return keys.isEmpty() ? juce::String() : describe (keys[0]);
}

//==============================================================================
int Shortcuts::wheelMods (WheelAction a) const
{
    const int o = wheelOverride[(size_t) a];
    return o != kDefault ? o : wheelDefs()[(size_t) a].defaultMods;
}

void Shortcuts::setWheelMods (WheelAction a, int mods)
{
    wheelOverride[(size_t) a] = mods == wheelDefs()[(size_t) a].defaultMods ? kDefault : mods;
    changed();
}

std::optional<WheelAction> Shortcuts::wheelFor (WheelTarget target, int mods) const
{
    for (auto& d : wheelDefs())
        if (d.target == target && wheelMods (d.action) == mods)
            return d.action;
    return std::nullopt;
}

std::vector<WheelAction> Shortcuts::wheelActionsOn (WheelTarget target) const
{
    std::vector<WheelAction> r;
    for (auto& d : wheelDefs())
        if (d.target == target && wheelMods (d.action) != Off)
            r.push_back (d.action);
    return r;
}

//==============================================================================
void Shortcuts::resetAll()
{
    if (factory.isObject()) { fromVar (factory); return; }
    keyOverrides.clear();
    wheelOverride.fill (kDefault);
    changed();
}

juce::StringArray Shortcuts::conflicts() const
{
    juce::StringArray out;
    // Teclado: la misma tecla en dos funciones
    for (size_t i = 0; i < actions.size(); ++i)
    {
        if (actions[i].fixed) continue;
        for (auto& ki : keysFor (actions[i].id))
            for (size_t j = i + 1; j < actions.size(); ++j)
                if (! actions[j].fixed)
                    for (auto& kj : keysFor (actions[j].id))
                        if (matches (ki, kj) || matches (kj, ki))
                            out.addIfNotAlreadyThere (describe (ki) + ": " + actions[i].name + txt (" \xc2\xb7 ") + actions[j].name);
    }
    // Rueda: dos acciones sobre lo mismo con los mismos modificadores
    const auto& defs = wheelDefs();
    for (size_t i = 0; i < defs.size(); ++i)
        for (size_t j = i + 1; j < defs.size(); ++j)
            if (defs[i].target == defs[j].target && wheelMods (defs[i].action) != Off
                && wheelMods (defs[i].action) == wheelMods (defs[j].action))
                out.add (modsText (wheelMods (defs[i].action)) + ": " + txt (defs[i].name) + txt (" \xc2\xb7 ") + txt (defs[j].name));
    return out;
}

juce::var Shortcuts::toVar (bool onlyChanges) const
{
    auto* root = new juce::DynamicObject();
    root->setProperty ("version", 1);
    auto* keys = new juce::DynamicObject();
    for (auto& a : actions)
    {
        if (a.fixed || (onlyChanges && ! isCustomised (a.id)))
            continue;
        juce::Array<juce::var> list;
        for (auto& k : keysFor (a.id))
            list.add (storeKey (k));
        keys->setProperty (a.id, list);
    }
    root->setProperty ("teclas", juce::var (keys));
    auto* wheel = new juce::DynamicObject();
    for (auto& d : wheelDefs())
        if (! onlyChanges || isCustomised (d.action))
            wheel->setProperty (d.id, wheelMods (d.action));
    root->setProperty ("rueda", juce::var (wheel));
    return juce::var (root);
}

void Shortcuts::fromVar (const juce::var& v)
{
    keyOverrides.clear();
    wheelOverride.fill (kDefault);
    if (auto* keys = v["teclas"].getDynamicObject())
        for (auto& p : keys->getProperties())
        {
            const auto* a = actionFor (p.name.toString());
            if (a == nullptr || a->fixed || ! p.value.isArray())
                continue;
            juce::Array<juce::KeyPress> list;
            for (auto& s : *p.value.getArray())
                if (auto k = loadKey (s.toString()); k.isValid())
                    list.add (k);
            bool same = list.size() == a->defaults.size();
            for (int i = 0; same && i < list.size(); ++i)
                same = list[i] == a->defaults[i];
            if (! same)
                keyOverrides[a->id] = list;
        }
    if (auto* wheel = v["rueda"].getDynamicObject())
        for (auto& d : wheelDefs())
            if (wheel->hasProperty (d.id))
            {
                const int m = (int) wheel->getProperty (d.id);
                if (m >= Off && m <= (Shift | Ctrl | Alt) && m != d.defaultMods)
                    wheelOverride[(size_t) d.action] = m;
            }
    changed();
}

bool Shortcuts::saveTo (const juce::File& f, bool onlyChanges) const
{
    return f.replaceWithText (juce::JSON::toString (toVar (onlyChanges)));
}

bool Shortcuts::loadFrom (const juce::File& f)
{
    const auto v = juce::JSON::parse (f.loadFileAsString());
    if (! v.isObject())
        return false;
    fromVar (v);
    return true;
}

//==============================================================================
int Shortcuts::modsOf (const juce::ModifierKeys& m)
{
    return flags (m);
}

juce::String Shortcuts::modsText (int mods)
{
    if (mods == Off)
        return txt ("desactivado");
    juce::String s;
    if (mods & Ctrl)  s << "Ctrl + ";
    if (mods & Alt)   s << "Alt + ";
    if (mods & Shift) s << txt ("May\xc3\xbas + ");
    return s + "rueda";
}

juce::String Shortcuts::storeKey (const juce::KeyPress& k)
{
    return k.getTextDescription();
}

juce::KeyPress Shortcuts::loadKey (const juce::String& s)
{
    return juce::KeyPress::createFromDescription (s);
}

juce::String Shortcuts::describe (const juce::KeyPress& k)
{
    if (! k.isValid())
        return {};
    juce::String s;
    const auto m = k.getModifiers();
    if (! isCharBinding (k))
    {
        if (m.isCommandDown()) s << "Ctrl+";
        if (m.isAltDown())     s << "Alt+";
        if (m.isShiftDown())   s << txt ("May\xc3\xbas+");
    }
    const int c = k.getKeyCode();
    struct N { int code; const char* name; };
    static const N names[] = {
        { juce::KeyPress::spaceKey, "Espacio" }, { juce::KeyPress::escapeKey, "Esc" },
        { juce::KeyPress::returnKey, "Intro" }, { juce::KeyPress::tabKey, "Tab" },
        { juce::KeyPress::deleteKey, "Supr" }, { juce::KeyPress::backspaceKey, "Retroceso" },
        { juce::KeyPress::insertKey, "Insert" }, { juce::KeyPress::upKey, "\xe2\x86\x91" },
        { juce::KeyPress::downKey, "\xe2\x86\x93" }, { juce::KeyPress::leftKey, "\xe2\x86\x90" },
        { juce::KeyPress::rightKey, "\xe2\x86\x92" }, { juce::KeyPress::pageUpKey, "Re P\xc3\xa1g" },
        { juce::KeyPress::pageDownKey, "Av P\xc3\xa1g" }, { juce::KeyPress::homeKey, "Inicio" },
        { juce::KeyPress::endKey, "Fin" },
        { mousekeys::WheelUp, "Rueda arriba" }, { mousekeys::WheelDown, "Rueda abajo" },
        { mousekeys::WheelLeft, "Rueda a la izquierda" }, { mousekeys::WheelRight, "Rueda a la derecha" },
        { mousekeys::MiddleClick, "Clic central" }, { mousekeys::RightClick, "Clic derecho" }, { mousekeys::LeftClick, "Clic" },
        { mousekeys::Back, "Botón atrás" }, { mousekeys::Forward, "Botón adelante" },
        { juce::KeyPress::numberPad0, "0 (num.)" }, { juce::KeyPress::numberPad1, "1 (num.)" },
        { juce::KeyPress::numberPad2, "2 (num.)" }, { juce::KeyPress::numberPad3, "3 (num.)" },
        { juce::KeyPress::numberPad4, "4 (num.)" }, { juce::KeyPress::numberPad5, "5 (num.)" },
        { juce::KeyPress::numberPad6, "6 (num.)" }, { juce::KeyPress::numberPad7, "7 (num.)" },
        { juce::KeyPress::numberPad8, "8 (num.)" }, { juce::KeyPress::numberPad9, "9 (num.)" },
        { juce::KeyPress::numberPadAdd, "+ (num.)" }, { juce::KeyPress::numberPadSubtract, "- (num.)" },
        { juce::KeyPress::numberPadMultiply, "* (num.)" }, { juce::KeyPress::numberPadDivide, "/ (num.)" },
        { juce::KeyPress::numberPadDecimalPoint, ". (num.)" }, { juce::KeyPress::numberPadEquals, "= (num.)" },
    };
    for (auto& n : names)
        if (n.code == c)
            return s + txt (n.name);
    for (int f = 1; f <= 16; ++f)
        if (c == juce::KeyPress::F1Key + f - 1)
            return s + "F" + juce::String (f);
    if (c > 32 && c < 127)
        return s + juce::String::charToString (juce::CharacterFunctions::toUpperCase ((juce::juce_wchar) c));
    return s + k.getTextDescription();
}
} // namespace ss
