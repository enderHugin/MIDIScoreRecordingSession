// TrackPanels.h
#pragma once
#include <tuple>
#include "../model/Project.h"
#include <juce_gui_basics/juce_gui_basics.h>
#include "Style.h"
#include <functional>

namespace ss
{
/** Acciones de pista que la ventana principal resuelve (ajustes, ventanas de plugin...). */
struct TrackActions
{
    std::function<void (int trackIndex)> select;
    std::function<void (int trackIndex)> trackSettings;
    std::function<void (int trackIndex)> showInScore;   // doble clic en el fondo de su columna del mezclador
    std::function<void (int trackIndex)> openEditor;
    /** Clic derecho en la franja: menú de la pista (duplicar, color, ajustes). */
    std::function<void (int trackIndex)> trackMenu;
    /** Rueda sobre el fondo de la franja: ¿con estas teclas cambia el tono del color de la pista? */
    std::function<bool (const juce::ModifierKeys&)> isHueWheel;
    std::function<void (int trackIndex, int steps)> shiftHue;
    /** La rueda con la combinación de quitar el color: la pista vuelve al de fábrica. */
    std::function<bool (const juce::ModifierKeys&)> isHueResetWheel;
    std::function<void (int trackIndex)> resetHue;
    std::function<juce::String (int trackIndex)> instrumentName;
    /** Qué tipo de instrumento es: se ve con su marca y su color en el mezclador. */
    enum class InstrumentKind { SoundFont, Fm, Plugin, MidiPort, Samples, Fm6, Opl, Additive }; // SoundFont y Opl: General MIDI, con cada set
    /** Su marca (SF2, FM, SMP, VST, MIDI) y su color, los mismos en el mezclador y en los menús. */
    static juce::String kindTag (InstrumentKind);
    static juce::Colour kindColour (InstrumentKind);
    std::function<InstrumentKind (int trackIndex)> instrumentKind;
    /** Clic en el instrumento: opciones; clic derecho (selector = true): elegir otro instrumento. */
    std::function<void (int trackIndex, bool selector)> instrumentMenu;
    /** Clic en FX: opciones de los efectos; clic derecho (selector = true): añadir un efecto. */
    std::function<void (int trackIndex, bool selector)> insertMenu;
    std::function<void (int trackIndex)> openInserts;      // doble clic en FX: abrir sus ventanas
    std::function<juce::String (int trackIndex)> insertSummary;
    std::function<float (int trackIndex)> level;
    std::function<bool()> showMeters;
};

/** Mando giratorio pequeño con su etiqueta (Chor, Revb, Pan), al estilo Midisoft. */
/** Un mando que deja pasar la rueda si, con esas teclas, es el atajo de otra cosa. */
class WheelSlider : public juce::Slider
{
public:
    using juce::Slider::Slider;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
};

class Knob : public WheelSlider
{
public:
    explicit Knob (const juce::String& label);
    void paint (juce::Graphics&) override;
    /** La etiqueta en letra monoespaciada (las de tres letras de la tira de cada pista: en columna). */
    bool monoLabel = false;
private:
    juce::String label;
};

/** Columna del mezclador: medidor, Chorus, Reverb, Pan, Mute / Solo / Rec, volumen,
    instrumento y nombre de la pista. Doble clic abajo = ajustes de la pista. */
class MixerStrip : public juce::Component,
                   public juce::SettableTooltipClient,
                   private juce::Timer
{
public:
    MixerStrip (Project& project, TrackActions& actions, int index);
    ~MixerStrip() override;
    /** El reflejo del candado (su pista está en el audio grabado y se pasa el ratón por él): por dónde va; -2, nada. */
    float lockSheen = -2.0f;
    void paintOverChildren (juce::Graphics& g) override { if (lockSheen > -1.5f) style::drawLockSheen (g, getLocalBounds().toFloat(), lockSheen); }
    void refresh();
    void refreshLevels(); // como refresh, pero solo si sus niveles no son los que se ven
    std::tuple<float, float, int, int> shownLevels { -1.0f, 0.0f, 0, 0 };
    void updateMeter();
    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;

    static constexpr int width = 80; // 2,1 veces el botón de la paleta (38): la media entre Recording Session 1 (1,8) y Studio 4 (2,4)
    /** Mezclador encogido: nombre, Mute / Solo / Rec y el volumen en horizontal (pantallas pequeñas). */
    static inline bool compact = false;
    static constexpr int compactHeight = 62;
    /** Lo más baja que puede ser entera sin que el volumen en números pise los botones (resized: 4 de borde, 40 del
        instrumento y los efectos, tres ruedas, medio hueco y tres botones de 18, 4 de aire, 13 del número y 9 del pie). */
    static constexpr int fullHeight = 4 + 40 + 18 * 6 + 9 + 4 + 13 + 9;
    /** Dentro de la ventana de la pista: siempre entera (aunque el mezclador esté encogido) y sin elegir varias pistas. */
    bool embedded = false;

private:
    class SquareButton;
    Track* track();
    bool small() const noexcept { return compact && ! embedded; }

    Project& project;
    TrackActions& actions;
    const int index;
    Knob chorus { "Chr" }, reverb { "Rvb" }, pan { "Pan" };
    std::unique_ptr<SquareButton> mute, solo, rec;
    WheelSlider volume;
    float meter = 0.0f;
    juce::Rectangle<int> meterArea, fxArea, instrumentArea, nameArea, volumeArea;
    bool instrumentVertical = false; // el instrumento, en una banda vertical a la izquierda (ahora arriba, en horizontal)

    // Un clic espera un momento por si es doble clic (el doble clic abre la ventana del plugin)
    enum class Pending { None, Instrument, Fx } pending = Pending::None;
    void timerCallback() override;
};

/** Sección general: Reverb y Chorus generales, volumen Master y medidor. */
class MasterStrip : public juce::Component, private juce::Timer
{
public:
    MasterStrip();
    std::function<void (float)> onVolume;
    std::function<void (float reverb, float chorus)> onEffects;
    std::function<float()> level;
    // Efectos de inserción del master (como los de las pistas: clic, opciones; clic derecho, añadir;
    // doble clic, sus ventanas)
    std::function<juce::String()> fxSummary;
    std::function<void (bool selector)> onFxMenu;
    std::function<void()> onOpenFx;
    /** Los mandos (para los atajos): 0 el volumen, 1 la reverb, 2 el chorus. */
    juce::Slider& control (int which) { return which == 1 ? static_cast<juce::Slider&> (reverb) : which == 2 ? static_cast<juce::Slider&> (chorus) : volume; }
    void updateMeter();
    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;

    static constexpr int width = 150;
    static constexpr int compactWidth = 110;

private:
    Knob reverb { "Reverb" }, chorus { "Chorus" };
    WheelSlider volume;
    juce::Rectangle<float> meterBounds() const;
    juce::Rectangle<int> content() const;   // todo menos la fila de FX
    juce::Rectangle<int> fxArea;
    float meter = 0.0f;
    void timerCallback() override;
};
} // namespace ss
