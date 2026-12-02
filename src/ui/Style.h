// Style.h
#pragma once
#include <juce_gui_basics/juce_gui_basics.h>

/** Aspecto: "clásico" (plano, como Midisoft en Windows 3.1) o "con relieve" (LEDs con brillo,
    botones con degradado, sombras suaves). Se cambia en Ver > Aspecto con relieve. */
namespace ss::style
{
bool relief();
void setRelief (bool on);

/** Forma de las piezas con relieve (parte del tema). */
struct Shape
{
    float roundness = 1.0f;  // redondeo: 0 = esquinas rectas, 1 = normal, 2 = muy redondo
    float gloss = 0.5f;      // intensidad del brillo: 0 = mate, 1 = mucho
    float hardness = 0.0f;   // dureza del brillo: 0 = difuminado, 1 = borde nítido (charol)
    float shadow = 1.0f;     // sombras: 0 = ninguna, 2 = el doble
    float depth = 1.0f;      // volumen (degradado de arriba abajo): 0 = plano, 2 = el doble
    bool operator== (const Shape& o) const noexcept
    {
        return roundness == o.roundness && gloss == o.gloss && hardness == o.hardness && shadow == o.shadow && depth == o.depth;
    }
};
const Shape& shape();
void setShape (const Shape&);

/** Iconos de la barra superior (parte del tema). */
struct Icons
{
    enum Set { Classic, Lines, Round };
    int set = Classic;
    juce::Colour colour { 0xff2b3a55 };  // color de los iconos de línea y de los botones redondos
    bool labels = true;                  // texto bajo cada icono
    bool operator== (const Icons& o) const noexcept { return set == o.set && colour == o.colour && labels == o.labels; }
};
const Icons& icons();
void setIcons (const Icons&);

const juce::Colour face { 0xffd4d0c8 };

/** Marco en relieve (o hundido). Con relieve: degradado suave y bordes redondeados. */
void bevel (juce::Graphics& g, juce::Rectangle<float> r, bool sunken);
/** Fondo de un panel (franja del mezclador, barra de herramientas). */
void panel (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour base = face);
/** Un LED: apagado gris, encendido con brillo y reflejo. */
void led (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour colour, bool lit);
/** Botón cuadrado de color (Mute, Solo, Rec). */
void colourButton (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour colour, bool on, bool down);
/** Botón de herramienta (barra de transporte, paleta). fill: color de fondo; pressed: hundido. */
void toolButton (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour fill, bool over, bool pressed, bool alwaysFramed);
/** Mando giratorio. */
void knob (juce::Graphics& g, juce::Rectangle<float> r, float angle);
/** Pantalla LCD del contador. */
void lcd (juce::Graphics& g, juce::Rectangle<float> r);
/** Pieza de goma sin bordes dibujados (sombra blanda, volumen y brillo). Devuelve el cuerpo, para centrar encima. */
juce::Rectangle<float> rubberBody (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour fill, float radius, bool pressed, bool hover);
/** Rectángulo donde centrar el icono de un botón de herramienta con relieve. */
juce::Rectangle<float> toolIconArea (juce::Rectangle<float> r, bool pressed);
/** Números de display de 7 segmentos, con los segmentos apagados en sombra y resplandor (dígitos y ':'). */
void sevenSegment (juce::Graphics& g, const juce::String& text, juce::Rectangle<float> area, juce::Colour colour);
/** Sombra bajo un rectángulo (solo con relieve). */
void dropShadow (juce::Graphics& g, juce::Rectangle<float> r, float radius = 4.0f);
} // namespace ss::style
