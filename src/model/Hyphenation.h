// Hyphenation.h
#pragma once
#include <juce_core/juce_core.h>

namespace ss::hyphen
{
/** Idiomas para separar la letra en sílabas. */
enum class Language { Spanish = 0, Catalan, Italian, Portuguese, French, English, German, Latin, None };
inline constexpr int kNumLanguages = 9;
const char* languageName (Language);

/** Sílabas de una palabra (con su puntuación pegada a la primera o a la última). */
juce::StringArray syllables (const juce::String& word, Language language);

/** El texto con las palabras separadas en sílabas con '-' ("canción" -> "can-ción").
    Las palabras que ya llevan '-' se dejan como están. */
juce::String hyphenate (const juce::String& text, Language language);

/** Letra lista para repartir, una entrada por nota: "Can-", "ción", "" (nota sin sílaba: '_'),
    "de‿a" (dos palabras en la misma nota: '~' o '‿' entre ellas). */
juce::StringArray tokens (const juce::String& hyphenatedText);

/** Patrones de TeX de un idioma ("en", "de", "fr", "pt", "la"), o vacío si no los hay. */
juce::String patternsFor (const juce::String& language, bool exceptions);
} // namespace ss::hyphen
