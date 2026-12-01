// Style.h
#pragma once
#include <juce_gui_basics/juce_gui_basics.h>

/** Aspecto: "clásico" (plano, como Midisoft en Windows 3.1) o "con relieve" (LEDs con brillo,
    botones con degradado, sombras suaves). Se cambia en Ver > Aspecto con relieve. */
namespace ss::style
{
bool relief();
void setRelief (bool on);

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
/** Sombra bajo un rectángulo (solo con relieve). */
void dropShadow (juce::Graphics& g, juce::Rectangle<float> r, float radius = 4.0f);
} // namespace ss::style
