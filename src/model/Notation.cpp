// Notation.cpp
#include "Notation.h"
#include <cmath>

namespace ss::notation
{
int floorDiv (int a, int b) noexcept
{
    int q = a / b;
    if ((a % b != 0) && ((a < 0) != (b < 0)))
        --q;
    return q;
}

int naturalPc (int letter) noexcept
{
    static const int pcs[7] = { 0, 2, 4, 5, 7, 9, 11 };
    return pcs[((letter % 7) + 7) % 7];
}

int keyAlter (int fifths, int letter) noexcept
{
    static const int sharpOrder[7] = { 3, 0, 4, 1, 5, 2, 6 }; // Fa Do Sol Re La Mi Si
    static const int flatOrder[7]  = { 6, 2, 5, 1, 4, 0, 3 }; // Si Mi La Re Sol Do Fa

    for (int i = 0; i < std::abs (fifths) && i < 7; ++i)
        if ((fifths > 0 ? sharpOrder[i] : flatOrder[i]) == letter)
            return fifths > 0 ? 1 : -1;
    return 0;
}

Spelled spell (int midi, int fifths, int preference)
{
    const int pc = ((midi % 12) + 12) % 12;

    Spelled candidates[3];
    int count = 0;

    for (int letter = 0; letter < 7; ++letter)
        for (int alter = -1; alter <= 1; ++alter)
            if (((naturalPc (letter) + alter) % 12 + 12) % 12 == pc && count < 3)
            {
                Spelled s;
                s.letter = letter;
                s.alter = alter;
                s.octave = floorDiv (midi - alter - naturalPc (letter), 12) - 1;
                candidates[count++] = s;
            }

    auto find = [&] (auto predicate) -> const Spelled*
    {
        for (int i = 0; i < count; ++i)
            if (predicate (candidates[i]))
                return &candidates[i];
        return nullptr;
    };

    if (preference > 0)
        if (auto* s = find ([] (const Spelled& c) { return c.alter > 0; }))
            return *s;
    if (preference < 0)
        if (auto* s = find ([] (const Spelled& c) { return c.alter < 0; }))
            return *s;

    if (auto* s = find ([&] (const Spelled& c) { return c.alter == keyAlter (fifths, c.letter); }))
        return *s;
    if (auto* s = find ([] (const Spelled& c) { return c.alter == 0; }))
        return *s;
    if (auto* s = find ([&] (const Spelled& c) { return fifths >= 0 ? c.alter > 0 : c.alter < 0; }))
        return *s;
    return candidates[0];
}

int letterOfStep (int step) noexcept
{
    return ((step % 7) + 7) % 7;
}

int midiFromStep (int step, int alter) noexcept
{
    const int octave = floorDiv (step, 7);
    return (octave + 1) * 12 + naturalPc (letterOfStep (step)) + alter;
}

int bottomLineStep (Clef clef, int staff) noexcept
{
    if (clef == Clef::Bass || (clef == Clef::Grand && staff == 1))
        return 2 * 7 + 4; // Sol2
    return 4 * 7 + 2;     // Mi4
}

int ticksOf (Dur d) noexcept
{
    switch (d)
    {
        case Dur::Whole:        return kPPQ * 4;
        case Dur::Half:         return kPPQ * 2;
        case Dur::Quarter:      return kPPQ;
        case Dur::Eighth:       return kPPQ / 2;
        case Dur::Sixteenth:    return kPPQ / 4;
        case Dur::ThirtySecond: return kPPQ / 8;
    }
    return kPPQ;
}

Glyph glyphFor (int ticks) noexcept
{
    Glyph best;
    double bestError = 1.0e9;

    for (int i = 0; i < kNumDurations; ++i)
        for (int variant = 0; variant < 3; ++variant) // 0 normal, 1 con puntillo, 2 tresillo
        {
            const auto d = (Dur) i;
            const double factor = variant == 1 ? 1.5 : (variant == 2 ? 2.0 / 3.0 : 1.0);
            const double value = ticksOf (d) * factor;
            const double error = std::abs (std::log ((double) juce::jmax (1, ticks) / value));
            if (error < bestError - 1.0e-9)
            {
                bestError = error;
                best = { d, variant == 1, variant == 2 };
            }
        }
    return best;
}

void splitIntoRests (int fromTick, int toTick, int measureStart, std::vector<std::pair<int, int>>& out)
{
    int t = fromTick;
    while (toTick - t >= ticksOf (Dur::ThirtySecond))
    {
        int chosen = 0;
        for (int i = 0; i < kNumDurations; ++i)
        {
            const int d = ticksOf ((Dur) i);
            if (d <= toTick - t && (t - measureStart) % d == 0)
            {
                chosen = d;
                break;
            }
        }
        if (chosen == 0)
        {
            // Hueco desalineado (p. ej. tras un tresillo): se salta hasta la siguiente fusa sin dibujar nada.
            const int step = ticksOf (Dur::ThirtySecond);
            t = measureStart + ((t - measureStart) / step + 1) * step;
            continue;
        }
        out.emplace_back (t, chosen);
        t += chosen;
    }
}

juce::String noteName (int midi, int fifths, int preference)
{
    static const char* names[7] = { "Do", "Re", "Mi", "Fa", "Sol", "La", "Si" };
    const auto s = spell (midi, fifths, preference);
    juce::String text (names[s.letter]);
    if (s.alter > 0) text << "#";
    if (s.alter < 0) text << "b";
    return text + juce::String (s.octave);
}

juce::String durationName (int ticks)
{
    static const char* names[kNumDurations] = { "redonda", "blanca", "negra", "corchea", "semicorchea", "fusa" };
    const auto g = glyphFor (ticks);
    juce::String text (names[(int) g.dur]);
    if (g.dotted)
        text << " con puntillo";
    if (g.triplet)
        text << " de tresillo";
    return text;
}

juce::String keyName (int fifths)
{
    static const char* major[15] = { "Dob", "Solb", "Reb", "Lab", "Mib", "Sib", "Fa", "Do",
                                     "Sol", "Re", "La", "Mi", "Si", "Fa#", "Do#" };
    static const char* minor[15] = { "Lab", "Mib", "Sib", "Fa", "Do", "Sol", "Re", "La",
                                     "Mi", "Si", "Fa#", "Do#", "Sol#", "Re#", "La#" };
    const int i = juce::jlimit (-7, 7, fifths) + 7;
    return juce::String (major[i]) + " M / " + minor[i] + " m";
}
} // namespace ss::notation
