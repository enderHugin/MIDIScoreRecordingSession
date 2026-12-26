// Percussion.h
#pragma once
#include <array>
#include <bitset>
#include "Notation.h"

/** La percusión escrita como en una partitura: clave neutra, cada sonido en su sitio del pentagrama con su
    cabeza (en «x» los platos), las manos con la plica hacia arriba y los pies hacia abajo. Los sitios son
    los habituales de una batería; cada pista puede cambiar los suyos (Track::drumLooks). */
namespace ss::percussion
{
enum Head { Normal = 0, Cross, CircleCross, Diamond, TriangleUp, TriangleDown, Square, numHeads };
const char* headName (int head) noexcept;
/** El símbolo de la cabeza para esa figura (redonda, blanca, o negra y más cortas). */
juce::juce_wchar headGlyph (int head, notation::Dur d) noexcept;

/** Qué se escribe encima: «o» (charles abierto) o «+» (cerrado después de uno abierto, o apagado). */
enum class Sign { None, Open, Closed };

/** Nombre de un sonido de batería en ese juego (vacío si General MIDI no lo tiene). */
juce::String soundName (int pitch, int kit);
/** El nombre de una nota tal como se dice en su pista: «Caja» en la percusión; en lo demás, Do4. */
juce::String noteLabel (const Track&, int pitch, int fifths, int spelling);
/** Cómo se escribe de fábrica un sonido en un juego de batería (el de orquesta tiene otros sonidos). */
DrumLook factoryLook (int pitch, int kit);

/** El pentagrama de percusión de una pista: dónde y cómo va cada sonido (los de fábrica y los suyos). */
struct Staff
{
    explicit Staff (const Track&);
    int lines = 5, kit = 0;
    std::array<DrumLook, 128> looks;
    std::array<int, 128> steps;   // paso desde la línea de abajo (de cinco); con una línea, esta es el 4
    std::bitset<128> used;        // los que tocan en la pista

    /** El sonido que va en ese sitio (o en el más cercano que tenga alguno): con la cabeza del de 'like' si
        se puede, y de entre los iguales, el que ya use la pista. */
    int pitchAt (int step, int like = -1) const;
    /** El siguiente (o el anterior) de los que van en su mismo sitio: caja, aro, palmas... Con una línea, de todos. */
    int nextAt (int pitch, int direction) const;
};

/** Una nota tal como se escribe: su figura llega como mucho hasta el golpe siguiente de su voz (manos o
    pies), y la de un golpe de un MIDI, que no dice cuánto dura, llena hasta él (si está a más de un pulso, hasta
    acabar el suyo). */
struct Written
{
    Note note;                 // con la duración escrita
    notation::Glyph glyph;
    DrumLook look;
    int step = 4;
    Sign sign = Sign::None;
    bool hit = false;          // un golpe de un MIDI o del teclado: su figura se deduce
    bool split = false;        // dura lo que dice (puede cruzar la barra, con ligaduras)
};
std::vector<Written> write (const Song&, const Track&, const Staff&, int fromTick = 0, int toTick = 0x3fffffff);
/** Las mismas, juntas y sin huecos de unos ticks: entre ellas van los silencios. */
std::vector<Note> forRests (const Song&, const std::vector<Written>&);
/** La duración con la que se ve una nota (en una pista que no es de percusión, la suya). */
int writtenLength (const Song&, const Track&, const Note&);

/** Pone la pista en su pentagrama de percusión: de una línea si toca un solo sonido, si no de cinco.
    played: sus notas son golpes de un MIDI (o las que lo son, si no se dice). */
void adopt (Track&, bool played = false);
/** Las notas tocadas pasan a escribirse con la figura que les toca. */
void markHits (Track&, bool all = false);
} // namespace ss::percussion
