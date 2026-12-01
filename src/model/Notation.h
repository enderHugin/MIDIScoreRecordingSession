// Notation.h
#pragma once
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
Spelled spell (int midi, int fifths, int preference);
int midiFromStep (int step, int alter) noexcept;
int letterOfStep (int step) noexcept;
/** Paso diatónico de la línea inferior: Mi4 en clave de sol, Sol2 en clave de fa. */
int bottomLineStep (Clef clef, int staff) noexcept;

enum class Dur { Whole, Half, Quarter, Eighth, Sixteenth, ThirtySecond };
constexpr int kNumDurations = 6;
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

juce::String noteName (int midi, int fifths, int preference);
juce::String durationName (int ticks);
juce::String keyName (int fifths);
} // namespace ss::notation
