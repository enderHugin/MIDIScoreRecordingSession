// UnsureOptions.cpp
// Duraciones posibles para las notas dudosas: funciones puras (sin audio ni UI), usadas por la revisión y por las pruebas.
#include "UnsureReview.h"
#include "../model/Notation.h"

namespace ss
{
juce::String UnsureReview::describe (const Song& song, int ticks)
{
    static const std::pair<int, const char*> figs[] = { { kPPQ * 4, "redonda" }, { kPPQ * 3, "blanca con puntillo" }, { kPPQ * 2, "blanca" },
                                                         { kPPQ * 3 / 2, "negra con puntillo" }, { kPPQ, "negra" }, { kPPQ * 3 / 4, "corchea con puntillo" },
                                                         { kPPQ / 2, "corchea" }, { kPPQ / 3, "corchea de tresillo" }, { kPPQ / 4, "semicorchea" },
                                                         { kPPQ / 8, "fusa" }, { kPPQ / 16, "semifusa" } };
    for (auto& [len, name] : figs)
        if (ticks == len)
            return txt (name);
    const int measure = song.ticksPerMeasure();
    if (ticks >= measure * 2)
    {
        const double m = (double) ticks / measure;
        return juce::String (m, std::abs (m - std::round (m)) < 0.05 ? 0 : 1) + txt (" compases");
    }
    return juce::String (ticks) + " ticks (" + juce::String ((double) ticks / kPPQ, 2) + txt (" negras)");
}

int UnsureReview::untilNextOnset (const Track& t, const Note& n)
{
    int next = -1;
    for (auto& o : t.notes)
        if (o.start > n.start && (next < 0 || o.start < next))
            next = o.start;
    return next < 0 ? n.length : juce::jmax (1, next - n.start);
}

std::vector<UnsureReview::Option> UnsureReview::optionsFor (const Song& song, const Track& t, const Note& n, int readLength)
{
    std::vector<Option> out;
    auto add = [&out] (const juce::String& name, int len)
    {
        for (auto& o : out)
            if (o.length == len) return; // sin repetir
        out.push_back ({ name, juce::jmax (1, len) });
    };
    add (txt ("Como la toca un reproductor (lo que dice el archivo): "), readLength);
    add (txt ("Hasta la siguiente nota de su pista: "), untilNextOnset (t, n));
    // Como las demás notas de su acorde (las que sí traen duración)
    std::vector<int> mates;
    for (auto& o : t.notes)
        if (o.start == n.start && o.id != n.id && ! o.unsure)
            mates.push_back (o.length);
    if (! mates.empty())
    {
        std::sort (mates.begin(), mates.end());
        add (txt ("Como las otras notas de su acorde: "), mates[mates.size() / 2]);
    }
    for (int len : { kPPQ * 4, kPPQ * 2, kPPQ, kPPQ / 2, kPPQ / 4 })
        add ({}, len);
    for (auto& o : out)
        o.name = o.name.isEmpty() ? describe (song, o.length).substring (0, 1).toUpperCase() + describe (song, o.length).substring (1)
                                  : o.name + describe (song, o.length);
    return out;
}
} // namespace ss
