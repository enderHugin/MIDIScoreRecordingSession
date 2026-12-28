// Percussion.cpp
#include "Percussion.h"
#include "GeneralMidi.h"
#include <climits>
#include <map>
#include <set>

namespace ss::percussion
{
using namespace notation;

namespace
{
constexpr int firstSound = 27, lastSound = 87;
constexpr int orchestraKit = 48;

struct Sound { const char* name; int step, head; bool feet; };

// Pasos desde la línea de abajo (0): 1 el primer espacio, 5 el tercero, 8 la línea de arriba, 9 encima
const Sound sounds[] = {
    { "High Q", 11, Square, false },                    // 27
    { "Slap", 10, Square, false },
    { "Scratch hacia delante", 9, Square, false },
    { "Scratch hacia atrás", 8, Square, false },        // 30
    { "Baquetas", 4, Cross, false },
    { "Clic cuadrado", 7, Square, false },
    { "Clic de metrónomo", 6, Square, false },
    { "Campana de metrónomo", 5, Square, false },
    { "Bombo acústico", 1, Normal, true },              // 35
    { "Bombo", 1, Normal, true },
    { "Golpe de aro", 5, Cross, false },
    { "Caja", 5, Normal, false },
    { "Palmas", 5, TriangleDown, false },
    { "Caja eléctrica", 5, Normal, false },             // 40
    { "Timbal base grave", 2, Normal, false },
    { "Charles cerrado", 9, Cross, false },
    { "Timbal base agudo", 3, Normal, false },
    { "Charles con el pie", -1, Cross, true },
    { "Timbal grave", 4, Normal, false },               // 45
    { "Charles abierto", 9, Cross, false },
    { "Timbal medio grave", 6, Normal, false },
    { "Timbal medio agudo", 7, Normal, false },
    { "Plato crash 1", 10, Cross, false },
    { "Timbal agudo", 8, Normal, false },               // 50
    { "Plato ride 1", 8, Cross, false },
    { "Plato chino", 11, CircleCross, false },
    { "Campana del ride", 8, Diamond, false },
    { "Pandereta", 6, Diamond, false },
    { "Plato splash", 12, Cross, false },               // 55
    { "Cencerro", 7, TriangleUp, false },
    { "Plato crash 2", 11, Cross, false },
    { "Vibraslap", 4, Diamond, false },
    { "Plato ride 2", 7, Cross, false },
    { "Bongó agudo", 8, TriangleDown, false },          // 60
    { "Bongó grave", 7, TriangleDown, false },
    { "Conga aguda apagada", 6, CircleCross, false },
    { "Conga aguda abierta", 6, TriangleDown, false },
    { "Conga grave", 4, TriangleDown, false },
    { "Timbal latino agudo", 8, CircleCross, false },   // 65
    { "Timbal latino grave", 7, CircleCross, false },
    { "Agogó agudo", 9, TriangleUp, false },
    { "Agogó grave", 8, TriangleUp, false },
    { "Cabasa", 9, Diamond, false },
    { "Maracas", 10, Diamond, false },                  // 70
    { "Silbato corto", 11, Diamond, false },
    { "Silbato largo", 12, Diamond, false },
    { "Güiro corto", 3, Diamond, false },
    { "Güiro largo", 2, Diamond, false },
    { "Claves", 7, Diamond, false },                    // 75
    { "Caja china aguda", 6, TriangleUp, false },
    { "Caja china grave", 5, TriangleUp, false },
    { "Cuica apagada", 3, TriangleDown, false },
    { "Cuica abierta", 3, TriangleDown, false },
    { "Triángulo apagado", 11, TriangleUp, false },     // 80
    { "Triángulo", 11, TriangleUp, false },
    { "Shaker", 5, Diamond, false },
    { "Cascabeles", 10, TriangleUp, false },
    { "Árbol de campanas", 12, TriangleUp, false },
    { "Castañuelas", 4, TriangleUp, false },            // 85
    { "Surdo apagado", 2, TriangleDown, false },
    { "Surdo", 2, TriangleDown, false } };              // 87
static_assert (std::size (sounds) == lastSound - firstSound + 1);

/** Los que cambian en el juego de orquesta (los timbales, donde se escriben en clave de fa). */
const std::map<int, Sound>& orchestraSounds()
{
    static const std::map<int, Sound> m {
        { 27, { "Charles cerrado", 9, Cross, false } },     { 28, { "Charles con el pie", -1, Cross, true } },
        { 29, { "Charles abierto", 9, Cross, false } },     { 30, { "Plato ride", 8, Cross, false } },
        { 35, { "Bombo de concierto 2", 1, Normal, true } }, { 36, { "Bombo de concierto 1", 1, Normal, true } },
        { 38, { "Caja de concierto", 5, Normal, false } },  { 39, { "Castañuelas", 4, TriangleUp, false } },
        { 40, { "Caja de concierto", 5, Normal, false } },
        { 41, { "Timbal en Fa", -1, TriangleDown, false } }, { 42, { "Timbal en Fa#", -1, TriangleDown, false } },
        { 43, { "Timbal en Sol", 0, TriangleDown, false } }, { 44, { "Timbal en Sol#", 0, TriangleDown, false } },
        { 45, { "Timbal en La", 1, TriangleDown, false } },  { 46, { "Timbal en La#", 1, TriangleDown, false } },
        { 47, { "Timbal en Si", 2, TriangleDown, false } },  { 48, { "Timbal en Do", 3, TriangleDown, false } },
        { 49, { "Timbal en Do#", 3, TriangleDown, false } }, { 50, { "Timbal en Re", 4, TriangleDown, false } },
        { 51, { "Timbal en Re#", 4, TriangleDown, false } }, { 52, { "Timbal en Mi", 5, TriangleDown, false } },
        { 53, { "Timbal en Fa agudo", 6, TriangleDown, false } },
        { 57, { "Platos de concierto 2", 11, Cross, false } }, { 59, { "Platos de concierto 1", 10, Cross, false } } };
    return m;
}

const Sound* soundOf (int pitch, int kit)
{
    if (kit == orchestraKit)
        if (auto it = orchestraSounds().find (pitch); it != orchestraSounds().end())
            return &it->second;
    return pitch >= firstSound && pitch <= lastSound ? &sounds[pitch - firstSound] : nullptr;
}

bool openHat (int pitch, int kit)   { return pitch == (kit == orchestraKit ? 29 : 46); }
bool closedHat (int pitch, int kit) { return pitch == (kit == orchestraKit ? 27 : 42); }
bool footHat (int pitch, int kit)   { return pitch == (kit == orchestraKit ? 28 : 44); }
bool muted (int pitch)              { return pitch == 78 || pitch == 80 || pitch == 86; }

/** Cuanto antes, más habitual: el que se entiende al poner una nota en ese sitio. */
int rankOf (int pitch)
{
    static const int order[] = { 36, 38, 42, 51, 49, 44, 50, 48, 47, 45, 43, 41, 46, 35, 40, 57, 55, 59, 52, 53, 37, 39, 31 };
    for (int i = 0; i < (int) std::size (order); ++i)
        if (order[i] == pitch) return i;
    return 100 + pitch;
}

constexpr int together = kPPQ / 32;     // golpes a la vez (al tocarlos nunca caen en el mismo tick)
constexpr int tiny = kPPQ / 16;         // menos que la figura más corta: no es un silencio
constexpr int loose = kPPQ / 8;         // ni esto, entre golpes tocados (o de un MIDI que no va clavado en los pulsos)

/** Lo que dura un pulso: en 6/8, 9/8 o 12/8, la negra con puntillo. */
int pulse (const TimeSig& ts)
{
    return ts.den >= 8 && ts.num > 3 && ts.num % 3 == 0 ? ts.beat() * 3 : ts.beat();
}

int ticksOfGlyph (const Glyph& g)
{
    const int d = ticksOf (g.dur);
    return g.dotted ? d + d / 2 : g.triplet ? d * 2 / 3 : d;
}
} // namespace

const char* headName (int head) noexcept
{
    static const char* names[] = { "Normal", "Aspa (platos)", "Aspa en un círculo", "Rombo", "Triángulo", "Triángulo hacia abajo", "Cuadrado" };
    return names[juce::jlimit (0, (int) numHeads - 1, head)];
}

juce::juce_wchar headGlyph (int head, Dur d) noexcept
{
    static const juce::juce_wchar glyphs[numHeads][3] = {
        { 0xE0A2, 0xE0A3, 0xE0A4 }, { 0xE0A7, 0xE0A8, 0xE0A9 }, { 0xE0B1, 0xE0B2, 0xE0B3 }, { 0xE0D8, 0xE0D9, 0xE0DB },
        { 0xE0BB, 0xE0BC, 0xE0BE }, { 0xE0C4, 0xE0C5, 0xE0C7 }, { 0xE0B8, 0xE0B8, 0xE0B9 } };
    return glyphs[juce::jlimit (0, (int) numHeads - 1, head)][d == Dur::Whole ? 0 : d == Dur::Half ? 1 : 2];
}

juce::String soundName (int pitch, int kit)
{
    const auto* s = soundOf (pitch, kit);
    return s != nullptr ? txt (s->name) : juce::String();
}

juce::String noteLabel (const Track& t, int pitch, int fifths, int spelling)
{
    if (t.percussion != 0)
        if (const auto name = soundName (pitch, validDrumKit (t.program)); name.isNotEmpty())
            return name;
    return noteName (pitch, fifths, spelling);
}

namespace
{
/** Los que son de un instrumento con más de un sonido: de cuál, y a cuál acompañan en su sitio (él mismo: tiene el suyo). */
struct Family { int pitch, piece, place; };
const Family families[] = {
    { 29, 29, 29 }, { 30, 29, 29 },                                                       // scratch
    { 33, 33, 33 }, { 34, 33, 33 },                                                       // metrónomo
    { 35, 36, 36 }, { 36, 36, 36 },                                                       // bombo
    { 37, 38, 38 }, { 38, 38, 38 }, { 40, 38, 38 },                                       // caja, y su golpe de aro
    { 41, 45, 41 }, { 43, 45, 43 }, { 45, 45, 45 }, { 47, 45, 47 }, { 48, 45, 48 }, { 50, 45, 50 }, // timbales
    { 42, 42, 42 }, { 46, 42, 42 }, { 44, 42, 44 },                                       // charles; con el pie, debajo
    { 49, 49, 49 }, { 57, 49, 57 },                                                       // crash
    { 51, 51, 51 }, { 53, 51, 51 }, { 59, 51, 59 },                                       // ride, y su campana
    { 60, 60, 60 }, { 61, 60, 61 },                                                       // bongós
    { 62, 63, 63 }, { 63, 63, 63 }, { 64, 63, 64 },                                       // congas
    { 65, 65, 65 }, { 66, 65, 66 }, { 67, 67, 67 }, { 68, 67, 68 },                       // timbales latinos, agogós
    { 71, 71, 71 }, { 72, 71, 71 }, { 73, 73, 73 }, { 74, 73, 73 },                       // silbato, güiro
    { 76, 76, 76 }, { 77, 76, 77 }, { 78, 79, 79 }, { 79, 79, 79 },                       // cajas chinas, cuica
    { 80, 81, 81 }, { 81, 81, 81 }, { 86, 87, 87 }, { 87, 87, 87 } };                     // triángulo, surdo
const Family orchestraFamilies[] = {
    { 27, 27, 27 }, { 28, 27, 28 }, { 29, 27, 27 }, { 30, 30, 30 }, { 39, 85, 85 }, { 57, 59, 57 }, { 59, 59, 59 } };

Family familyOf (int pitch, int kit)
{
    if (kit == orchestraKit)
    {
        for (auto& f : orchestraFamilies) if (f.pitch == pitch) return f;
        if (pitch >= 41 && pitch <= 53) return { pitch, 45, pitch }; // los timbales, cada uno con su nota
    }
    for (auto& f : families) if (f.pitch == pitch) return f;
    return { pitch, pitch, pitch };
}
} // namespace

int pieceOf (int pitch, int kit) { return familyOf (pitch, kit).piece; }
int placeOf (int pitch, int kit) { return familyOf (pitch, kit).place; }

juce::String pieceName (int piece, int kit)
{
    static const std::map<int, const char*> names {
        { 29, "Scratch" }, { 33, "Metrónomo" }, { 36, "Bombo" }, { 38, "Caja" }, { 42, "Charles" }, { 45, "Timbales" }, { 49, "Crash" },
        { 51, "Ride" }, { 60, "Bongós" }, { 63, "Congas" }, { 65, "Timbales latinos" }, { 67, "Agogós" }, { 71, "Silbato" }, { 73, "Güiro" },
        { 76, "Cajas chinas" }, { 79, "Cuica" }, { 81, "Triángulo" }, { 87, "Surdo" } };
    static const std::map<int, const char*> orchestra {
        { 27, "Charles" }, { 30, "Ride" }, { 36, "Bombo de concierto" }, { 38, "Caja de concierto" }, { 59, "Platos de concierto" } };
    if (kit == orchestraKit)
        if (auto it = orchestra.find (piece); it != orchestra.end()) return txt (it->second);
    if (auto it = names.find (piece); it != names.end()) return txt (it->second);
    const auto name = soundName (piece, kit);
    return name.isNotEmpty() ? name : txt ("Percusión ") + noteName (piece, 0, 0);
}

std::vector<int> piecesIn (const Track& t)
{
    const int kit = validDrumKit (t.program);
    std::map<int, int> highest; // instrumento -> el sitio más alto de los que toca
    for (auto& n : t.notes)
    {
        const auto own = t.drumLooks.find (n.pitch);
        const int step = own != t.drumLooks.end() ? own->second.step : factoryLook (n.pitch, kit).step;
        auto [it, added] = highest.try_emplace (pieceOf (n.pitch, kit), step);
        if (! added) it->second = juce::jmax (it->second, step);
    }
    std::vector<int> out;
    for (auto& [piece, step] : highest) out.push_back (piece);
    std::stable_sort (out.begin(), out.end(), [&] (int a, int b) { return highest[a] > highest[b]; });
    return out;
}

DrumLook factoryLook (int pitch, int kit)
{
    if (const auto* s = soundOf (pitch, kit))
        return { s->step, s->head, s->feet };
    // Fuera de General MIDI (los juegos de algunos plugins): por su altura, para que no se amontonen
    return { juce::jlimit (-4, 12, floorDiv (pitch - 24, 6)), Square, false };
}

Staff::Staff (const Track& t)
{
    lines = t.percussion == 1 ? 1 : 5;
    kit = validDrumKit (t.program);
    for (int p = 0; p < 128; ++p)
    {
        const auto own = t.drumLooks.find (p);
        looks[(size_t) p] = own != t.drumLooks.end() ? own->second : factoryLook (p, kit);
        steps[(size_t) p] = lines == 1 ? 4 : looks[(size_t) p].step;
    }
    for (auto& n : t.notes)
        used.set ((size_t) juce::jlimit (0, 127, n.pitch));
    if (lines == 1)
    {
        // Un sonido, sobre la línea; con varios, repartidos encima y debajo, en el orden del pentagrama entero. Las variantes
        // de un mismo golpe (el charles cerrado y el abierto, la caja y su aro) van en el mismo sitio
        std::vector<int> mine;
        for (int p = 0; p < 128; ++p)
            if (used[(size_t) p])
                if (const int place = placeOf (p, kit); std::find (mine.begin(), mine.end(), place) == mine.end())
                    mine.push_back (place);
        std::stable_sort (mine.begin(), mine.end(), [this] (int a, int b) { return looks[(size_t) a].step < looks[(size_t) b].step; });
        for (int i = 0; i < (int) mine.size(); ++i)
        {
            const auto p = (size_t) mine[(size_t) i];
            const int full = looks[p].step;
            // Si son muchos no caben todos: los graves debajo, los de en medio en la línea y los platos encima
            steps[p] = mine.size() <= 5 ? 4 + 2 * i - ((int) mine.size() - 1) : full < 3 ? 2 : full < 7 ? 4 : full < 10 ? 6 : 8;
        }
        for (int p = 0; p < 128; ++p)
            if (const int place = placeOf (p, kit); place != p && std::find (mine.begin(), mine.end(), place) != mine.end())
                steps[(size_t) p] = steps[(size_t) place];
    }
}

int Staff::pitchAt (int step, int like) const
{
    const bool fromUsed = lines == 1;
    if (fromUsed && used.none())
        return like >= 0 ? like : 38;
    const int head = like >= 0 ? looks[(size_t) juce::jlimit (0, 127, like)].head : -1;
    for (int away = 0; away < 40; ++away)
        for (int s : { step - away, step + away })
        {
            int best = -1;
            auto better = [&] (int a, int b) // a antes que b
            {
                const bool ha = looks[(size_t) a].head == head, hb = looks[(size_t) b].head == head;
                if (ha != hb) return ha;
                return rankOf (a) < rankOf (b);
            };
            for (int p = 0; p < 128; ++p)
                if (steps[(size_t) p] == s && (fromUsed ? used[(size_t) p] : (p >= firstSound && p <= lastSound) || used[(size_t) p]))
                    if (best < 0 || better (p, best))
                        best = p;
            if (best < 0)
                continue;
            // Si la pista usa otro que se escribe igual (el bombo acústico por el bombo), ese
            if (! used[(size_t) best])
                for (int p = 0; p < 128; ++p)
                    if (used[(size_t) p] && steps[(size_t) p] == s && looks[(size_t) p] == looks[(size_t) best])
                        return p;
            return best;
        }
    return like >= 0 ? like : 38;
}

int Staff::nextAt (int pitch, int direction) const
{
    std::vector<int> same;
    for (int p = firstSound; p <= lastSound; ++p)
        if (lines == 1 || steps[(size_t) p] == steps[(size_t) juce::jlimit (0, 127, pitch)])
            same.push_back (p);
    if (lines != 1)
        std::stable_sort (same.begin(), same.end(), [] (int a, int b) { return rankOf (a) < rankOf (b); });
    if (same.empty())
        return pitch;
    const auto it = std::find (same.begin(), same.end(), pitch);
    if (it == same.end())
        return same.front();
    const int count = (int) same.size();
    return same[(size_t) (((int) (it - same.begin()) + (direction > 0 ? 1 : count - 1)) % count)];
}

/** Dónde empieza cada golpe, entre todas las pistas de percusión: lo que se toca a la vez se escribe junto, también si cada
    instrumento va en su pista. */
static std::vector<int> blowsIn (const Song& song, const Track& t, int fromTick, int toTick)
{
    std::vector<int> starts;
    const auto add = [&] (const Track& o)
    {
        auto it = std::lower_bound (o.notes.begin(), o.notes.end(), fromTick - kPPQ * 4, [] (const Note& n, int tick) { return n.start < tick; });
        for (; it != o.notes.end() && it->start <= toTick; ++it)
            if (it->hit == it->length) starts.push_back (it->start);
    };
    add (t);
    for (auto& o : song.tracks)
        if (o.percussion != 0 && o.id != t.id) add (o);
    std::sort (starts.begin(), starts.end());
    std::vector<int> out;
    for (int s : starts)
        if (out.empty() || s - out.back() > together) out.push_back (s);
    return out;
}

std::vector<Written> write (const Song& song, const Track& t, const Staff& staff, int fromTick, int toTick)
{
    std::vector<Written> out;
    bool hatOpen = false;
    const auto blows = blowsIn (song, t, fromTick, toTick);
    for (auto& n : t.notes)
    {
        if (n.start > toTick)
            break;
        if (n.end() < fromTick) // (solo importa si dejó el charles abierto)
        {
            if (openHat (n.pitch, staff.kit)) hatOpen = true;
            else if (closedHat (n.pitch, staff.kit) || footHat (n.pitch, staff.kit)) hatOpen = false;
            continue;
        }
        const auto p = (size_t) juce::jlimit (0, 127, n.pitch);
        Written w;
        w.note = n;
        w.look = staff.looks[p];
        w.step = staff.steps[p];
        if (staff.lines == 1) w.look.feet = false; // en una línea, una sola voz
        if (n.hit == n.length)
            if (auto it = std::upper_bound (blows.begin(), blows.end(), n.start); it != blows.begin() && n.start - *std::prev (it) <= together)
                w.note.start = *std::prev (it);
        if (openHat (n.pitch, staff.kit))        { w.sign = Sign::Open; hatOpen = true; }
        else if (closedHat (n.pitch, staff.kit)) { w.sign = hatOpen ? Sign::Closed : Sign::None; hatOpen = false; }
        else if (footHat (n.pitch, staff.kit))   hatOpen = false;
        else if (muted (n.pitch))                w.sign = Sign::Closed;
        out.push_back (std::move (w));
    }

    // De atrás adelante: el golpe siguiente de cada voz (los de un mismo golpe no cuentan)
    int next[2] = { INT_MAX, INT_MAX }, group[2] = { INT_MAX, INT_MAX };
    for (size_t i = out.size(); i-- > 0;)
    {
        auto& w = out[i];
        auto& n = w.note;
        const int voice = w.look.feet ? 1 : 0;
        if (group[voice] != INT_MAX && group[voice] - n.start > together)
            next[voice] = group[voice];
        group[voice] = n.start;
        const int gap = next[voice] == INT_MAX ? INT_MAX : next[voice] - n.start;

        int length = n.length;
        w.hit = n.hit == n.length;
        if (w.hit)
        {
            const int m = song.measureAt (n.start);
            const int from = song.measureStart (m), beat = juce::jmax (1, pulse (song.timeSigAt (m)));
            int limit = from + ((n.start - from + together) / beat + 1) * beat;
            if (const int end = song.measureStart (m + 1); end - n.start > together)
                limit = juce::jmin (limit, end);
            length = gap <= beat + beat / 10 ? gap : limit - n.start;
        }
        else if (gap < length)
            length = gap;
        else
            w.split = true;
        w.glyph = glyphFor (length);
        n.length = w.split ? length : juce::jmax (1, ticksOfGlyph (w.glyph));
    }
    return out;
}

std::vector<Note> forRests (const Song& song, const std::vector<Written>& written)
{
    std::vector<Note> out;
    out.reserve (written.size());
    int covered = 0;
    for (auto& w : written) // (van por orden de comienzo)
    {
        // Lo que falta o sobra por no estar clavado en el tiempo no es un silencio: ni antes del golpe (desde lo
        // anterior o desde la barra), ni entre su final y la barra
        auto n = w.note;
        const int small = w.hit ? loose : tiny;
        const int bar = song.measureStart (song.measureAt (n.start));
        const int next = song.measureStart (song.measureAt (n.start) + 1);
        const int from = juce::jmax (covered, bar);
        const int end = std::abs (next - n.end()) < small ? next : n.end();
        if (n.start > from && n.start - from < small)
            n.start = from;
        n.length = juce::jmax (1, end - n.start);
        covered = juce::jmax (covered, end);
        out.push_back (n);
    }
    std::stable_sort (out.begin(), out.end(), [] (const Note& a, const Note& b) { return a.start < b.start; });
    return out;
}

int writtenLength (const Song& song, const Track& t, const Note& n)
{
    if (t.percussion == 0)
        return n.length;
    for (auto& w : write (song, t, Staff (t)))
        if (w.note.id == n.id)
            return w.note.length;
    return n.length;
}

void markHits (Track& t, bool all)
{
    for (auto& n : t.notes)
        if (all || (n.played >= 0 && n.hit < 0))
            n.hit = n.length;
}

void adopt (Track& t, bool played)
{
    t.percussion = linesFor (t);
    markHits (t, played);
}

//============================================================================== una pista por instrumento, y al revés
namespace
{
/** La velocidad guardada con la que esa nota, en esa pista, suena a 'target' (o lo más cerca que se pueda). */
void soundAt (const Song& song, const Track& t, const Song::PlayContext& c, Note& n, int target)
{
    if (song.playedVelocity (t, n, c) == target) return;
    const auto sounds = [&] (int v) { auto k = n; k.velocity = v; return song.playedVelocity (t, k, c); };
    const int top = (c.dynamics != nullptr ? c.dynamics : &t)->dynamicLevelAt (n.start) >= 0.0 ? 60000 : 127;
    int lo = 1, hi = top;
    while (lo < hi)
    {
        const int mid = lo + (hi - lo) / 2;
        if (sounds (mid) >= target) hi = mid; else lo = mid + 1;
    }
    n.velocity = lo;
}

std::vector<int> played (const Song& song, const Track& t)
{
    const auto c = song.playContext (t);
    std::vector<int> out;
    for (auto& n : t.notes) out.push_back (song.playedVelocity (t, n, c));
    return out;
}

/** De las dinámicas de la pista entera, las que lleva un instrumento: donde él toca, y sin repetir la que ya tenía. */
std::vector<Mark> marksFor (const std::vector<Mark>& all, const std::vector<Note>& mine)
{
    std::vector<Mark> out;
    const Mark* now = nullptr;    // la dinámica que rige en la pista entera
    const Mark* mineNow = nullptr; // y la última que se le ha puesto a este
    bool afterSpan = false;        // desde ella ha habido un regulador: la siguiente es adonde llega
    const auto firstIn = [&mine] (int from, int to)
    {
        for (auto& n : mine) if (n.start >= from && n.start < to) return n.start;
        return -1;
    };
    const auto same = [] (const Mark* a, const Mark& b) { return a != nullptr && a->value == b.value && a->showOnly == b.showOnly && a->extra == b.extra; };
    for (size_t i = 0; i < all.size(); ++i)
    {
        const auto& m = all[i];
        if (m.type == Mark::Type::Dynamic)
        {
            now = &m;
            int end = INT_MAX;
            for (size_t k = i + 1; k < all.size() && end == INT_MAX; ++k)
                if (all[k].type == Mark::Type::Dynamic) end = juce::jmax (all[k].tick, m.tick + 1);
            const int first = firstIn (m.tick, end);
            if (afterSpan) out.push_back (m); // (adonde llega el regulador)
            else if (first < 0 || same (mineNow, m)) continue;
            else { out.push_back (m); if (! m.showOnly) out.back().tick = first; }
            mineNow = &m;
            afterSpan = false;
        }
        else if (m.spans())
        {
            if (firstIn (m.tick, m.tick + juce::jmax (1, m.value) + 1) < 0) continue;
            if (m.type != Mark::Type::Slur)
            {
                if (now != nullptr && ! same (mineNow, *now)) { out.push_back (*now); mineNow = now; } // (de dónde sale)
                afterSpan = true;
            }
            out.push_back (m);
        }
        else if (firstIn (m.tick, INT_MAX) >= 0)
            out.push_back (m);
    }
    return out;
}
} // namespace

int linesFor (const Track& t)
{
    const int kit = validDrumKit (t.program);
    std::set<int> pieces, places;
    for (auto& n : t.notes)
    {
        pieces.insert (pieceOf (n.pitch, kit));
        places.insert (placeOf (n.pitch, kit));
    }
    return pieces.size() == 1 && places.size() <= 2 ? 1 : 5;
}

std::vector<Track> split (const Song& song, const Track& whole, const std::function<uint32_t()>& newId)
{
    const int kit = validDrumKit (whole.program);
    const auto before = played (song, whole);
    const bool followed = std::any_of (song.tracks.begin(), song.tracks.end(), [&whole] (const Track& t) { return t.dynamicsOf == whole.id && t.id != whole.id; });
    std::vector<Track> out;
    for (int piece : piecesIn (whole))
    {
        Track t = whole;
        const bool first = out.empty();
        t.name = pieceName (piece, kit);
        t.referenceVelocity = whole.typicalVelocity(); // (la de la batería entera, no la mediana de cada uno)
        t.notes.clear();
        std::vector<int> target;
        for (size_t i = 0; i < whole.notes.size(); ++i)
            if (pieceOf (whole.notes[i].pitch, kit) == piece)
            {
                t.notes.push_back (whole.notes[i]);
                target.push_back (before[i]);
            }
        if (! first)
        {
            t.id = newId();
            t.lyrics.clear();
            t.midiInputs.clear(); // (un teclado propio sigue tocando en la primera, que tiene todos los sonidos)
            t.record = false;
            for (auto& e : t.events) e.id = newId();
        }
        if (! first || ! followed) t.marks = marksFor (whole.marks, t.notes); // (si otra pista sigue sus dinámicas, la primera las conserva todas)
        if (! first) for (auto& m : t.marks) m.id = newId();
        t.sortMarks();
        t.percussion = linesFor (t);
        const auto c = song.playContext (t);
        for (size_t i = 0; i < t.notes.size(); ++i) soundAt (song, t, c, t.notes[i], target[i]);
        out.push_back (std::move (t));
    }
    return out;
}

void join (const Song& song, Track& into, const std::vector<const Track*>& others, const std::function<uint32_t()>& newId)
{
    std::map<uint32_t, int> target; // con qué fuerza suena ahora cada nota
    const auto remember = [&] (const Track& t)
    {
        const auto v = played (song, t);
        for (size_t i = 0; i < t.notes.size(); ++i) target[t.notes[i].id] = v[i];
    };
    remember (into);
    std::set<uint32_t> own;
    for (auto& m : into.marks) own.insert (m.id);
    if (into.referenceVelocity <= 0 && ! into.notes.empty()) into.referenceVelocity = into.typicalVelocity();

    const auto rules = [] (const Mark& m) { return m.type == Mark::Type::Dynamic || m.type == Mark::Type::Crescendo || m.type == Mark::Type::Decrescendo; };
    for (auto* from : others)
    {
        remember (*from);
        // Las dinámicas de la otra; en un mismo sitio, las de aquí
        if (into.dynamicsOf == 0 && from->dynamicsOf == 0)
        {
            if (into.notes.empty() && into.marks.empty()) into.referenceVelocity = from->typicalVelocity();
            for (auto& m : from->marks)
            {
                if (std::any_of (into.marks.begin(), into.marks.end(), [&] (const Mark& o) { return o.tick == m.tick && o.type == m.type; })) continue;
                into.marks.push_back (m);
                into.marks.back().id = newId();
            }
            into.sortMarks();
        }
        into.notes.insert (into.notes.end(), from->notes.begin(), from->notes.end());
        for (auto& e : from->events)
            if (std::none_of (into.events.begin(), into.events.end(), [&e] (const MidiEvent& o) { return o.tick == e.tick && o.type == e.type && o.data1 == e.data1 && o.data2 == e.data2; }))
                into.events.push_back (e);
        for (auto& [pitch, look] : from->drumLooks) into.drumLooks.try_emplace (pitch, look);
        if (into.lyrics.empty()) into.lyrics = from->lyrics;
    }
    // Las que han venido y repiten la que ya rige sobran
    const auto all = into.marks;
    into.marks.clear();
    const Mark* last = nullptr;
    for (auto& m : all)
    {
        if (m.type == Mark::Type::Dynamic && own.count (m.id) == 0 && last != nullptr && last->type == Mark::Type::Dynamic
            && last->value == m.value && last->showOnly == m.showOnly && last->extra == m.extra) continue;
        into.marks.push_back (m);
        if (rules (m)) last = &m;
    }
    into.sortNotes();
    into.sortEvents();
    if (into.percussion != 0) into.percussion = linesFor (into);
    const auto c = song.playContext (into);
    for (auto& n : into.notes)
        if (auto it = target.find (n.id); it != target.end()) soundAt (song, into, c, n, it->second);
}
} // namespace ss::percussion
