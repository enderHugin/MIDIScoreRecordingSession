// Notation.h
#pragma once
#include <functional>
#include "Song.h"

/** Utilidades de teoría musical: nombres de notas, posiciones en el pentagrama y figuras. */
namespace ss::notation
{
/** Nota "deletreada": letra (0 = Do ... 6 = Si), alteración (-1, 0, +1) y octava. */
struct Spelled
{
    int letter = 0;
    int alter = 0;
    int octave = 4;
    int step() const noexcept { return octave * 7 + letter; }
};

int floorDiv (int a, int b) noexcept;
int naturalPc (int letter) noexcept;
/** Alteración que la armadura aplica a una letra. */
int keyAlter (int fifths, int letter) noexcept;
/** Valor de Note::spelling para una alteración exacta: kExactAlterBase + alteración (-2 ... +2). */
inline constexpr int kExactAlterBase = 10;
Spelled spell (int midi, int fifths, int preference);
int midiFromStep (int step, int alter) noexcept;
int letterOfStep (int step) noexcept;
/** Paso diatónico de la línea inferior: Mi4 en clave de sol, Sol2 en clave de fa. */
int bottomLineStep (Clef clef, int staff) noexcept;

enum class Dur { Whole, Half, Quarter, Eighth, Sixteenth, ThirtySecond, SixtyFourth };
constexpr int kNumDurations = 7;
int ticksOf (Dur d) noexcept;

struct Glyph
{
    Dur dur = Dur::Quarter;
    bool dotted = false;
    bool triplet = false;
};
Glyph glyphFor (int ticks) noexcept;

/** Divide un hueco en figuras de silencio, alineadas al inicio del compás. */
void splitIntoRests (int fromTick, int toTick, int measureStart, std::vector<std::pair<int, int>>& out);

/** Trozo de una nota tal como se dibuja: las notas que cruzan la barra de compás o que no
    tienen una figura exacta se dibujan como varias figuras ligadas. */
struct Segment
{
    int start;
    int length;
    Glyph glyph;
};
/** Divide una nota en figuras dibujables (ligadas entre sí). */
void splitForDisplay (int start, int length, int ticksPerMeasure, std::vector<Segment>& out);
/** Igual, con compases de distinta longitud: measureOf (tick) devuelve {inicio, fin} del compás que lo contiene. */
void splitForDisplay (int start, int length, const std::function<std::pair<int, int> (int)>& measureOf, std::vector<Segment>& out);
/** true si la duración corresponde exactamente a una figura (con puntillo o de tresillo). */
bool isExactFigure (int ticks) noexcept;
bool isBassLike (Clef clef, int staff) noexcept;

juce::String noteName (int midi, int fifths, int preference);
juce::String durationName (int ticks);
juce::String keyName (int fifths);
} // namespace ss::notation
