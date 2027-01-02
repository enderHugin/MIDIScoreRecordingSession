// PhoneBar.h
#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include <functional>

namespace ss
{
class Palette;

/** La columna fina de la izquierda en un móvil (versión web con pantalla táctil pequeña): sustituye al menú, a la barra de
    arriba y a la de estado, que se llevaban la mitad del alto. Ocho botones del tamaño de un dedo. Cada uno hace una cosa
    al tocarlo y, los que lo dicen, otra al mantenerlo pulsado. */
class PhoneBar : public juce::Component
{
public:
    explicit PhoneBar (const Palette& palette);
    ~PhoneBar() override;

    enum Button { Menu = 0, Play, File, Tools, Undo, Redo, Roll, Keys, count };
    std::function<void (Button, juce::Component& from)> onTap, onHold;

    struct State
    {
        bool playing = false, recording = false, tools = true, roll = false, keys = false, canUndo = false, canRedo = false;
        bool operator== (const State& o) const
        {
            return playing == o.playing && recording == o.recording && tools == o.tools && roll == o.roll && keys == o.keys
                && canUndo == o.canUndo && canRedo == o.canRedo;
        }
    };
    void setState (const State&);
    void refresh(); // (la herramienta o la figura elegida)

    static constexpr int width = 50;
    void resized() override;
    void paint (juce::Graphics&) override;

private:
    class Item;
    const Palette& palette;
    State state;
    juce::OwnedArray<Item> items;
};
} // namespace ss
