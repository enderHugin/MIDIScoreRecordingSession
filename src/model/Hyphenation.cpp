// Hyphenation.cpp
#include "Hyphenation.h"
#include <map>
#include <memory>
#include <mutex>
#include <vector>

namespace ss::hyphen
{
const char* languageName (Language l)
{
    switch (l)
    {
        case Language::Spanish:    return "Espa\xc3\xb1ol";
        case Language::Catalan:    return "Catal\xc3\xa0";
        case Language::Italian:    return "Italiano";
        case Language::Portuguese: return "Portugu\xc3\xaas";
        case Language::French:     return "Fran\xc3\xa7\x61is";
        case Language::English:    return "English";
        case Language::German:     return "Deutsch";
        case Language::Latin:      return "Lat\xc3\xadn";
        case Language::None:       return "Sin separar (una palabra por nota)";
    }
    return "";
}

namespace
{
//==============================================================================
// Lenguas romances con reglas: español, catalán, italiano

bool isLetter (juce::juce_wchar c) { return juce::CharacterFunctions::isLetter (c) || c == '\'' || c == 0x2019 || c == 0xb7; }

juce::juce_wchar lower (juce::juce_wchar c) { return juce::CharacterFunctions::toLowerCase (c); }

bool isVowelChar (juce::juce_wchar c)
{
    static const juce::String v = juce::String::fromUTF8 ("aeiou\xc3\xa1\xc3\xa9\xc3\xad\xc3\xb3\xc3\xba\xc3\xa0\xc3\xa8\xc3\xac\xc3\xb2\xc3\xb9\xc3\xbc\xc3\xaf");
    return v.containsChar (lower (c));
}

/** Vocal "fuerte" (a, e, o y las acentuadas): dos fuertes juntas, o una débil acentuada, hacen hiato. */
bool isStrong (juce::juce_wchar c)
{
    static const juce::String s = juce::String::fromUTF8 ("aeo\xc3\xa1\xc3\xa9\xc3\xad\xc3\xb3\xc3\xba\xc3\xa0\xc3\xa8\xc3\xac\xc3\xb2\xc3\xb9\xc3\xaf");
    return s.containsChar (lower (c));
}

juce::StringArray romance (const juce::String& word, Language lang)
{
    const int n = word.length();
    std::vector<juce::juce_wchar> w ((size_t) n);
    for (int i = 0; i < n; ++i)
        w[(size_t) i] = lower (word[i]);

    // ¿Es vocal (núcleo)? La u muda de que/qui/gue/gui no; la y solo si no va delante de vocal
    std::vector<bool> vowel ((size_t) n, false);
    for (int i = 0; i < n; ++i)
    {
        const auto c = w[(size_t) i];
        if (c == 'y')
            vowel[(size_t) i] = i > 0 && (i + 1 >= n || ! isVowelChar (w[(size_t) i + 1]));
        else
            vowel[(size_t) i] = isVowelChar (c);
        if (c == 'u' && i > 0 && (w[(size_t) i - 1] == 'q' || w[(size_t) i - 1] == 'g') && i + 1 < n
            && (w[(size_t) i + 1] == 'e' || w[(size_t) i + 1] == 'i' || w[(size_t) i + 1] == 0xe9 || w[(size_t) i + 1] == 0xed
                || (lang == Language::Italian && w[(size_t) i - 1] == 'q')))
            vowel[(size_t) i] = false;
    }

    // Núcleos: tramos de vocales, partidos donde hay hiato
    std::vector<std::pair<int, int>> nuclei; // [inicio, fin)
    for (int i = 0; i < n;)
    {
        if (! vowel[(size_t) i]) { ++i; continue; }
        int start = i;
        int j = i + 1;
        while (j < n && vowel[(size_t) j])
        {
            const auto a = w[(size_t) j - 1], b = w[(size_t) j];
            const bool hiatus = (isStrong (a) && isStrong (b)) || juce::String::fromUTF8 ("\xc3\xad\xc3\xba\xc3\xac\xc3\xb9\xc3\xaf").containsChar (b)
                                || juce::String::fromUTF8 ("\xc3\xad\xc3\xba\xc3\xac\xc3\xb9").containsChar (a);
            if (hiatus)
            {
                nuclei.push_back ({ start, j });
                start = j;
            }
            ++j;
        }
        nuclei.push_back ({ start, j });
        i = j;
    }
    if (nuclei.size() < 2)
        return { word };

    auto inseparable = [lang] (juce::juce_wchar a, juce::juce_wchar b)
    {
        if ((b == 'l' || b == 'r') && juce::String ("pbfcgkdt").containsChar (a))
            return ! (a == 'd' && b == 'l') && ! (a == 't' && b == 'l' && lang != Language::Italian);
        if (a == 'c' && b == 'h') return true;
        if (a == 'l' && b == 'l') return lang != Language::Italian;  // ll (es, ca); en italiano, l-l
        if (a == 'r' && b == 'r') return lang == Language::Spanish;
        if (a == 'n' && b == 'y') return lang == Language::Catalan;
        if (a == 'g' && b == 'n') return lang == Language::Italian;
        if (a == 'g' && b == 'h') return lang == Language::Italian;
        return false;
    };

    juce::StringArray out;
    int from = 0;
    for (size_t k = 0; k + 1 < nuclei.size(); ++k)
    {
        const int c0 = nuclei[k].second, c1 = nuclei[k + 1].first; // consonantes entre los dos núcleos: [c0, c1)
        std::vector<int> cons;
        for (int i = c0; i < c1; ++i)
            if (w[(size_t) i] != 0xb7) // l·l catalana: el punto va con la primera
                cons.push_back (i);
        int split; // dónde empieza la sílaba siguiente
        if (cons.empty())
            split = c1;
        else if (cons.size() == 1)
            split = cons[0];
        else
        {
            const size_t m = cons.size();
            split = inseparable (w[(size_t) cons[m - 2]], w[(size_t) cons[m - 1]]) ? cons[m - 2] : cons[m - 1];
            // Italiano: la "s impura" (s + consonante) va con la sílaba siguiente (pa-sta)
            if (lang == Language::Italian)
            {
                int idx = 0;
                while (idx < (int) m && cons[(size_t) idx] != split) ++idx;
                if (idx > 0 && w[(size_t) cons[(size_t) idx - 1]] == 's' && w[(size_t) split] != 's'
                    && (idx - 1 == 0 || w[(size_t) cons[(size_t) idx - 2]] != 's'))
                    split = cons[(size_t) idx - 1];
            }
        }
        // El apóstrofo (l'amore) no empieza sílaba
        while (split > c0 && split < c1 && (w[(size_t) split] == '\'' || w[(size_t) split] == 0x2019))
            ++split;
        out.add (word.substring (from, split));
        from = split;
    }
    out.add (word.substring (from));
    out.removeEmptyStrings();
    return out;
}

//==============================================================================
// Patrones de Liang (TeX): inglés, alemán, francés, portugués, latín

struct Patterns
{
    std::map<juce::String, std::vector<int>> values;
    std::map<juce::String, std::vector<int>> exceptions; // palabra -> posiciones de corte
    int maxLength = 0;
};

const Patterns* patternsOf (const juce::String& id)
{
    static std::mutex lock;
    static std::map<juce::String, std::unique_ptr<Patterns>> cache;
    const std::lock_guard<std::mutex> guard (lock);
    if (auto it = cache.find (id); it != cache.end())
        return it->second.get();
    const auto text = patternsFor (id, false);
    if (text.isEmpty())
        return nullptr;
    auto p = std::make_unique<Patterns>();
    for (auto& pat : juce::StringArray::fromTokens (text, " ", {}))
    {
        juce::String letters;
        std::vector<int> v (1, 0);
        for (auto c : pat)
        {
            if (c >= '0' && c <= '9')
                v.back() = (int) (c - '0');
            else
            {
                letters << juce::String::charToString (c);
                v.push_back (0);
            }
        }
        p->maxLength = juce::jmax (p->maxLength, letters.length());
        p->values[letters] = v;
    }
    for (auto& ex : juce::StringArray::fromTokens (patternsFor (id, true), " ", {}))
    {
        std::vector<int> cuts;
        juce::String plain;
        for (auto c : ex)
        {
            if (c == '-') cuts.push_back (plain.length());
            else plain << juce::String::charToString (c);
        }
        p->exceptions[plain.toLowerCase()] = cuts;
    }
    return (cache[id] = std::move (p)).get();
}

juce::StringArray liang (const juce::String& word, const Patterns& p, int leftMin, int rightMin)
{
    const auto lowerWord = word.toLowerCase();
    std::vector<int> cuts;
    if (auto ex = p.exceptions.find (lowerWord); ex != p.exceptions.end())
        cuts = ex->second;
    else
    {
        const auto dotted = "." + lowerWord + ".";
        const int len = dotted.length();
        std::vector<int> points ((size_t) len + 1, 0);
        for (int i = 0; i < len; ++i)
            for (int l = 1; l <= p.maxLength && i + l <= len; ++l)
                if (auto it = p.values.find (dotted.substring (i, i + l)); it != p.values.end())
                    for (size_t k = 0; k < it->second.size(); ++k)
                        points[(size_t) i + k] = juce::jmax (points[(size_t) i + k], it->second[k]);
        const int n = word.length();
        for (int k = leftMin; k <= n - rightMin; ++k)
            if (points[(size_t) k + 1] % 2 == 1)
                cuts.push_back (k);
    }
    juce::StringArray out;
    int from = 0;
    for (int c : cuts)
        if (c > from && c < word.length())
        {
            out.add (word.substring (from, c));
            from = c;
        }
    out.add (word.substring (from));
    return out;
}
} // namespace

juce::StringArray syllables (const juce::String& word, Language language)
{
    // Puntuación delante y detrás: se queda pegada, fuera del análisis
    int a = 0, b = word.length();
    while (a < b && ! isLetter (word[a])) ++a;
    while (b > a && ! isLetter (word[b - 1])) --b;
    const auto core = word.substring (a, b);
    if (core.length() < 2 || language == Language::None)
        return { word };

    juce::StringArray parts;
    switch (language)
    {
        case Language::Spanish:
        case Language::Catalan:
        case Language::Italian:
            parts = romance (core, language);
            break;
        case Language::English:
        case Language::German:
        case Language::French:
        case Language::Portuguese:
        case Language::Latin:
        {
            const char* id = language == Language::English ? "en" : language == Language::German ? "de"
                           : language == Language::French ? "fr" : language == Language::Portuguese ? "pt" : "la";
            if (auto* p = patternsOf (id))
                parts = liang (core, *p, 1, language == Language::English || language == Language::German ? 2 : 1);
            else
                parts = { core };
            break;
        }
        case Language::None:
            parts = { core };
            break;
    }
    if (parts.isEmpty())
        parts.add (core);
    parts.set (0, word.substring (0, a) + parts[0]);
    parts.set (parts.size() - 1, parts[parts.size() - 1] + word.substring (b));
    return parts;
}

juce::String hyphenate (const juce::String& text, Language language)
{
    juce::String out, current;
    auto flush = [&]
    {
        if (current.isEmpty())
            return;
        if (current.containsAnyOf (juce::String::fromUTF8 ("-_~\xe2\x80\xbf")))
            out << current;  // ya separada a mano (o con signos de reparto): tal cual
        else
            out << syllables (current, language).joinIntoString ("-");
        current.clear();
    };
    for (auto c : text)
    {
        if (juce::CharacterFunctions::isWhitespace (c))
        {
            flush();
            out << juce::String::charToString (c);
        }
        else
            current << juce::String::charToString (c);
    }
    flush();
    return out;
}

juce::StringArray tokens (const juce::String& text)
{
    juce::StringArray out;
    const auto joiner = juce::String::fromUTF8 ("\xe2\x80\xbf"); // ‿ : dos palabras en una nota
    for (auto word : juce::StringArray::fromTokens (text, " \t\r\n", {}))
    {
        word = word.replace ("~", joiner);
        if (word == "_")
        {
            out.add ({});  // nota sin sílaba (melisma)
            continue;
        }
        auto parts = juce::StringArray::fromTokens (word, "-", {});
        parts.removeEmptyStrings();
        for (int i = 0; i < parts.size(); ++i)
            out.add (i + 1 < parts.size() ? parts[i] + "-" : parts[i]);
    }
    return out;
}
} // namespace ss::hyphen
