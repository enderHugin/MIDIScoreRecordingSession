// Dx7Voice.h
#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace ss
{
/** Un sonido de FM de seis operadores, con los mismos datos que en un Yamaha DX7 (155 valores, en el orden de
    su mensaje «1 voice»), más cuáles de los seis operadores están encendidos. El primero de la lista es el
    operador 6. */
struct Dx7Voice
{
    static constexpr int size = 156;
    // Los de cada operador (21 seguidos)
    enum Op { R1 = 0, L1 = 4, BreakPoint = 8, LeftDepth, RightDepth, LeftCurve, RightCurve, RateScaling, AmpMod, VelSens,
              Level, Mode, Coarse, Fine, Detune, opSize };
    // Los comunes
    enum Common { PitchR1 = 126, PitchL1 = 130, Algorithm = 134, Feedback, KeySync, LfoSpeed, LfoDelay, LfoPitch, LfoAmp,
                  LfoSync, LfoWave, PitchModSens, Transpose, Name = 145, Switches = 155 };

    std::array<std::uint8_t, size> data {};

    Dx7Voice();                                  // el «INIT VOICE» del DX7: un seno
    std::string name() const;                    // sin espacios al final
    void setName (const std::string& ascii);     // diez letras
    static int maxOf (int index);                // el valor más alto de cada dato
    void clamp();
    /** Dónde está un dato de un operador (1 a 6, como los llama Yamaha). */
    static int at (int op, int what) { return (6 - op) * opSize + what; }

    /** Las voces de un archivo .syx: bancos de 32, voces sueltas (varias seguidas también) o un banco sin cabecera.
        Si no hay ninguna, error dice por qué (en UTF-8). */
    static std::vector<Dx7Voice> read (const std::uint8_t* bytes, std::size_t count, std::string& error);
    /** Una voz como mensaje del DX7. */
    std::vector<std::uint8_t> toSysex() const;
    /** Un banco de 32 (si faltan, se rellena con la voz inicial). */
    static std::vector<std::uint8_t> bankToSysex (const std::vector<Dx7Voice>&);

    /** Los sonidos que trae el programa (hechos para él). */
    static const std::vector<Dx7Voice>& builtIns();
    bool sameSound (const Dx7Voice& o) const;    // sin mirar el nombre
};
} // namespace ss
