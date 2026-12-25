// Dx7Voice.cpp
#include "Dx7Voice.h"
#include <algorithm>
#include <cstring>

namespace ss
{
Dx7Voice::Dx7Voice()
{
    for (int op = 1; op <= 6; ++op)
    {
        for (int i = 0; i < 4; ++i)
        {
            data[(size_t) at (op, R1 + i)] = 99;
            data[(size_t) at (op, L1 + i)] = i < 3 ? 99 : 0;
        }
        data[(size_t) at (op, BreakPoint)] = 39;
        data[(size_t) at (op, Level)] = op == 1 ? 99 : 0;
        data[(size_t) at (op, Coarse)] = 1;
        data[(size_t) at (op, Detune)] = 7;
    }
    for (int i = 0; i < 4; ++i)
    {
        data[(size_t) (PitchR1 + i)] = 99;
        data[(size_t) (PitchL1 + i)] = 50;
    }
    data[KeySync] = 1;
    data[LfoSpeed] = 35;
    data[LfoSync] = 1;
    data[PitchModSens] = 3;
    data[Transpose] = 24;
    data[Switches] = 0x3f;
    setName ("INICIAL");
}

int Dx7Voice::maxOf (int i)
{
    static const std::uint8_t op[opSize] = { 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 3, 3, 7, 3, 7, 99, 1, 31, 99, 14 };
    static const std::uint8_t common[] = { 99, 99, 99, 99, 99, 99, 99, 99, 31, 7, 1, 99, 99, 99, 99, 1, 5, 7, 48 };
    if (i < PitchR1) return op[i % opSize];
    if (i < Name) return common[i - PitchR1];
    return i == Switches ? 0x3f : 127;
}

void Dx7Voice::clamp()
{
    for (int i = 0; i < size; ++i)
        data[(size_t) i] = (std::uint8_t) std::min<int> (data[(size_t) i], maxOf (i));
}

std::string Dx7Voice::name() const
{
    std::string s;
    for (int i = 0; i < 10; ++i)
    {
        const char c = (char) data[(size_t) (Name + i)];
        s += c >= 32 && c < 127 ? c : ' ';
    }
    while (! s.empty() && s.back() == ' ') s.pop_back();
    return s;
}

void Dx7Voice::setName (const std::string& n)
{
    for (int i = 0; i < 10; ++i)
    {
        const char c = i < (int) n.size() ? n[(size_t) i] : ' ';
        data[(size_t) (Name + i)] = (std::uint8_t) (c >= 32 && c < 127 ? c : ' ');
    }
}

bool Dx7Voice::sameSound (const Dx7Voice& o) const
{
    return std::equal (data.begin(), data.begin() + Name, o.data.begin()) && data[Switches] == o.data[Switches];
}

namespace
{
/** De los 128 bytes con que va cada voz en un banco a los 155 sueltos. */
Dx7Voice unpack (const std::uint8_t* p)
{
    Dx7Voice v;
    auto& d = v.data;
    for (int op = 0; op < 6; ++op)
    {
        const auto* s = p + op * 17;
        auto* o = d.data() + op * Dx7Voice::opSize;
        std::copy (s, s + 11, o);
        o[Dx7Voice::LeftCurve]   = s[11] & 3;
        o[Dx7Voice::RightCurve]  = (s[11] >> 2) & 3;
        o[Dx7Voice::RateScaling] = s[12] & 7;
        o[Dx7Voice::Detune]      = (s[12] >> 3) & 15;
        o[Dx7Voice::AmpMod]      = s[13] & 3;
        o[Dx7Voice::VelSens]     = (s[13] >> 2) & 7;
        o[Dx7Voice::Level]       = s[14];
        o[Dx7Voice::Mode]        = s[15] & 1;
        o[Dx7Voice::Coarse]      = (s[15] >> 1) & 31;
        o[Dx7Voice::Fine]        = s[16];
    }
    std::copy (p + 102, p + 110, d.begin() + Dx7Voice::PitchR1);
    d[Dx7Voice::Algorithm] = p[110] & 31;
    d[Dx7Voice::Feedback]  = p[111] & 7;
    d[Dx7Voice::KeySync]   = (p[111] >> 3) & 1;
    std::copy (p + 112, p + 116, d.begin() + Dx7Voice::LfoSpeed);
    d[Dx7Voice::LfoSync]      = p[116] & 1;
    d[Dx7Voice::LfoWave]      = (p[116] >> 1) & 7;
    d[Dx7Voice::PitchModSens] = (p[116] >> 4) & 7;
    d[Dx7Voice::Transpose]    = p[117];
    std::copy (p + 118, p + 128, d.begin() + Dx7Voice::Name);
    v.clamp();
    return v;
}

void pack (const Dx7Voice& v, std::uint8_t* p)
{
    const auto& d = v.data;
    for (int op = 0; op < 6; ++op)
    {
        const auto* o = d.data() + op * Dx7Voice::opSize;
        auto* s = p + op * 17;
        std::copy (o, o + 11, s);
        s[11] = (std::uint8_t) (o[Dx7Voice::LeftCurve] | o[Dx7Voice::RightCurve] << 2);
        s[12] = (std::uint8_t) (o[Dx7Voice::RateScaling] | o[Dx7Voice::Detune] << 3);
        s[13] = (std::uint8_t) (o[Dx7Voice::AmpMod] | o[Dx7Voice::VelSens] << 2);
        s[14] = o[Dx7Voice::Level];
        s[15] = (std::uint8_t) (o[Dx7Voice::Mode] | o[Dx7Voice::Coarse] << 1);
        s[16] = o[Dx7Voice::Fine];
    }
    std::copy (d.begin() + Dx7Voice::PitchR1, d.begin() + Dx7Voice::Algorithm, p + 102);
    p[110] = d[Dx7Voice::Algorithm];
    p[111] = (std::uint8_t) (d[Dx7Voice::Feedback] | d[Dx7Voice::KeySync] << 3);
    std::copy (d.begin() + Dx7Voice::LfoSpeed, d.begin() + Dx7Voice::LfoSync, p + 112);
    p[116] = (std::uint8_t) (d[Dx7Voice::LfoSync] | d[Dx7Voice::LfoWave] << 1 | d[Dx7Voice::PitchModSens] << 4);
    p[117] = d[Dx7Voice::Transpose];
    std::copy (d.begin() + Dx7Voice::Name, d.begin() + Dx7Voice::Switches, p + 118);
}

std::uint8_t checksum (const std::uint8_t* p, int n)
{
    int sum = 0;
    for (int i = 0; i < n; ++i) sum += p[i];
    return (std::uint8_t) (-sum & 127);
}

/** Un operador apagado (no va en el .syx): con nivel cero suena igual. */
Dx7Voice forExport (Dx7Voice v)
{
    for (int i = 0; i < 6; ++i)
        if ((v.data[Dx7Voice::Switches] & (1 << i)) == 0)
            v.data[(size_t) (i * Dx7Voice::opSize + Dx7Voice::Level)] = 0;
    return v;
}
} // namespace

std::vector<Dx7Voice> Dx7Voice::read (const std::uint8_t* b, std::size_t n, std::string& error)
{
    std::vector<Dx7Voice> out;
    bool fourOps = false, otherSysex = false;
    std::size_t i = 0;
    while (i < n)
    {
        if (b[i] != 0xf0) { ++i; continue; }
        if (n - i >= 6 && b[i + 1] == 0x43 && (b[i + 2] & 0x70) == 0)
        {
            const int format = b[i + 3];
            // (la suma de control no se exige: hay muchos bancos en la red con ella mal y los datos bien)
            if (format == 9 && n - i >= 6 + 4096)
            {
                for (int k = 0; k < 32; ++k) out.push_back (unpack (b + i + 6 + k * 128));
                i += 6 + 4096;
                continue;
            }
            if (format == 0 && n - i >= 6 + 155)
            {
                Dx7Voice v;
                std::copy (b + i + 6, b + i + 6 + 155, v.data.begin());
                v.data[Switches] = 0x3f;
                v.clamp();
                out.push_back (v);
                i += 6 + 155;
                continue;
            }
            if (format == 3 || format == 4) fourOps = true;
        }
        otherSysex = true;
        ++i;
    }
    // Un banco sin cabecera (algunos archivos llevan solo los 4096 bytes)
    if (out.empty() && ! otherSysex && n >= 4096 && n <= 4104 && std::all_of (b, b + 4096, [] (std::uint8_t x) { return x < 128; }))
        for (int k = 0; k < 32; ++k) out.push_back (unpack (b + k * 128));
    if (out.empty())
        error = fourOps    ? "Es de un sintetizador FM de cuatro operadores (TX81Z, DX11, DX21...). Aquí solo se abren los de seis: DX7, TX7, TX802, Volca FM, Dexed..."
              : otherSysex ? "Es un archivo .syx, pero no de sonidos del DX7: estos archivos los usan muchos aparatos distintos."
                           : "No es un archivo de sonidos del DX7 (.syx).";
    return out;
}

std::vector<std::uint8_t> Dx7Voice::toSysex() const
{
    const auto v = forExport (*this);
    std::vector<std::uint8_t> s { 0xf0, 0x43, 0, 0, 1, 0x1b };
    s.insert (s.end(), v.data.begin(), v.data.begin() + 155);
    s.push_back (checksum (v.data.data(), 155));
    s.push_back (0xf7);
    return s;
}

std::vector<std::uint8_t> Dx7Voice::bankToSysex (const std::vector<Dx7Voice>& voices)
{
    std::vector<std::uint8_t> body (4096), s { 0xf0, 0x43, 0, 9, 0x20, 0 };
    for (int k = 0; k < 32; ++k)
        pack (k < (int) voices.size() ? forExport (voices[(size_t) k]) : Dx7Voice(), body.data() + k * 128);
    s.insert (s.end(), body.begin(), body.end());
    s.push_back (checksum (body.data(), 4096));
    s.push_back (0xf7);
    return s;
}

//==============================================================================
namespace
{
/** Un operador, escrito corto: razón (gruesa y fina), nivel, fuerza, ritmos y niveles de su envolvente. */
struct O { int coarse, fine, level, vel; int r[4], l[4]; int detune = 7, rateScale = 0, leftDepth = 0, rightDepth = 0; };

Dx7Voice make (const char* name, int algorithm, int feedback, const O (&ops)[6], // (ops[0] es el operador 1)
               int lfoSpeed = 35, int lfoDelay = 0, int lfoPitch = 0, int pitchSens = 3, int transpose = 24)
{
    Dx7Voice v;
    for (int k = 1; k <= 6; ++k)
    {
        const auto& o = ops[k - 1];
        auto set = [&] (int what, int value) { v.data[(size_t) Dx7Voice::at (k, what)] = (std::uint8_t) value; };
        for (int i = 0; i < 4; ++i) { set (Dx7Voice::R1 + i, o.r[i]); set (Dx7Voice::L1 + i, o.l[i]); }
        set (Dx7Voice::Coarse, o.coarse); set (Dx7Voice::Fine, o.fine); set (Dx7Voice::Level, o.level);
        set (Dx7Voice::VelSens, o.vel); set (Dx7Voice::Detune, o.detune); set (Dx7Voice::RateScaling, o.rateScale);
        set (Dx7Voice::LeftDepth, o.leftDepth); set (Dx7Voice::RightDepth, o.rightDepth);
    }
    v.data[Dx7Voice::Algorithm] = (std::uint8_t) (algorithm - 1);
    v.data[Dx7Voice::Feedback] = (std::uint8_t) feedback;
    v.data[Dx7Voice::LfoSpeed] = (std::uint8_t) lfoSpeed;
    v.data[Dx7Voice::LfoDelay] = (std::uint8_t) lfoDelay;
    v.data[Dx7Voice::LfoPitch] = (std::uint8_t) lfoPitch;
    v.data[Dx7Voice::PitchModSens] = (std::uint8_t) pitchSens;
    v.data[Dx7Voice::Transpose] = (std::uint8_t) transpose;
    v.setName (name);
    v.clamp();
    return v;
}
} // namespace

const std::vector<Dx7Voice>& Dx7Voice::builtIns()
{
    // En el algoritmo 5 hay tres parejas (el 2 modula al 1, el 4 al 3 y el 6 al 5); en el 32, seis senos
    static const std::vector<Dx7Voice> list {
        make ("PIANO ELEC", 5, 5, { { 1, 0, 97, 2, { 96, 28, 24, 60 }, { 99, 78, 0, 0 }, 7, 3 },
                                    { 1, 0, 78, 6, { 95, 40, 24, 60 }, { 99, 72, 0, 0 }, 7, 3, 0, 10 },
                                    { 1, 0, 93, 2, { 95, 26, 22, 60 }, { 99, 76, 0, 0 }, 9, 3 },
                                    { 14, 0, 70, 7, { 96, 52, 34, 70 }, { 99, 60, 0, 0 }, 7, 3, 0, 30 },
                                    { 1, 0, 88, 2, { 95, 29, 24, 60 }, { 99, 74, 0, 0 }, 5, 3 },
                                    { 1, 0, 76, 6, { 95, 34, 24, 60 }, { 99, 70, 0, 0 }, 6, 3, 0, 14 } }),
        make ("CAMPANAS", 5, 3, { { 1, 0, 94, 2, { 97, 30, 20, 30 }, { 99, 82, 0, 0 } },
                                  { 3, 50, 78, 4, { 99, 26, 18, 28 }, { 99, 76, 0, 0 } },
                                  { 2, 1, 84, 2, { 97, 32, 24, 32 }, { 99, 76, 0, 0 }, 10 },
                                  { 7, 0, 70, 5, { 99, 34, 26, 32 }, { 99, 68, 0, 0 } },
                                  { 1, 0, 80, 2, { 97, 26, 18, 28 }, { 99, 80, 0, 0 }, 3 },
                                  { 5, 38, 64, 5, { 99, 40, 28, 32 }, { 99, 62, 0, 0 } } }),
        make ("BAJO", 5, 6, { { 0, 0, 99, 2, { 97, 40, 26, 74 }, { 99, 88, 0, 0 } },
                              { 0, 0, 85, 5, { 98, 48, 28, 70 }, { 99, 74, 0, 0 }, 7, 2 },
                              { 1, 0, 88, 2, { 97, 46, 30, 74 }, { 99, 80, 0, 0 }, 8 },
                              { 1, 0, 83, 6, { 98, 58, 36, 70 }, { 99, 64, 0, 0 }, 7, 2 },
                              { 0, 0, 84, 1, { 97, 44, 28, 74 }, { 99, 84, 0, 0 }, 5 },
                              { 3, 0, 74, 7, { 99, 70, 44, 70 }, { 99, 40, 0, 0 } } }),
        make ("METALES", 5, 6, { { 1, 0, 97, 2, { 70, 60, 40, 62 }, { 99, 94, 92, 0 } },
                                 { 1, 0, 89, 5, { 56, 50, 36, 56 }, { 96, 86, 82, 0 } },
                                 { 1, 0, 94, 2, { 68, 60, 40, 62 }, { 99, 94, 92, 0 }, 10 },
                                 { 1, 0, 88, 5, { 54, 48, 36, 56 }, { 96, 84, 80, 0 }, 8 },
                                 { 2, 0, 82, 3, { 66, 58, 40, 62 }, { 99, 90, 88, 0 }, 5 },
                                 { 2, 0, 84, 6, { 58, 46, 36, 56 }, { 94, 80, 74, 0 } } }, 34, 46, 6),
        make ("ORGANO", 32, 3, { { 0, 0, 92, 0, { 90, 60, 50, 80 }, { 99, 99, 99, 0 } },
                                 { 1, 0, 94, 0, { 90, 60, 50, 80 }, { 99, 99, 99, 0 } },
                                 { 1, 50, 82, 0, { 90, 60, 50, 80 }, { 99, 99, 99, 0 } },
                                 { 2, 0, 88, 0, { 90, 60, 50, 80 }, { 99, 99, 99, 0 }, 8 },
                                 { 4, 0, 78, 0, { 90, 60, 50, 80 }, { 99, 99, 99, 0 }, 6 },
                                 { 3, 0, 76, 3, { 99, 66, 60, 90 }, { 99, 70, 0, 0 } } }, 44, 20, 5),
        make ("CUERDAS", 5, 7, { { 1, 0, 95, 1, { 46, 50, 40, 44 }, { 99, 95, 94, 0 }, 4 },
                                 { 1, 0, 83, 3, { 44, 40, 36, 44 }, { 94, 90, 88, 0 }, 5, 0, 0, 20 },
                                 { 1, 0, 95, 1, { 44, 50, 40, 42 }, { 99, 95, 94, 0 }, 11 },
                                 { 2, 0, 80, 3, { 44, 40, 36, 44 }, { 94, 88, 84, 0 }, 9, 0, 0, 24 },
                                 { 1, 0, 92, 1, { 42, 50, 40, 40 }, { 99, 95, 94, 0 }, 7 },
                                 { 1, 0, 84, 3, { 42, 40, 36, 44 }, { 94, 90, 88, 0 }, 8, 0, 0, 24 } }, 33, 40, 8),
        make ("MARIMBA", 5, 0, { { 1, 0, 99, 2, { 99, 50, 40, 60 }, { 99, 60, 0, 0 }, 7, 4 },
                                 { 4, 0, 72, 6, { 99, 72, 60, 70 }, { 99, 20, 0, 0 }, 7, 4 },
                                 { 4, 0, 86, 4, { 99, 70, 56, 70 }, { 99, 30, 0, 0 }, 7, 4 },
                                 { 10, 0, 52, 7, { 99, 80, 70, 80 }, { 99, 0, 0, 0 } },
                                 { 1, 0, 95, 2, { 99, 56, 44, 60 }, { 99, 50, 0, 0 }, 9, 4 },
                                 { 1, 0, 40, 5, { 99, 70, 50, 70 }, { 99, 20, 0, 0 } } }),
        make ("FLAUTA", 5, 7, { { 1, 0, 98, 2, { 62, 56, 40, 64 }, { 99, 94, 93, 0 } },
                                { 1, 0, 60, 5, { 66, 56, 40, 60 }, { 99, 80, 76, 0 } },
                                { 2, 0, 74, 3, { 60, 54, 40, 64 }, { 99, 84, 80, 0 } },
                                { 1, 0, 36, 4, { 70, 60, 40, 60 }, { 99, 70, 60, 0 } },
                                { 1, 0, 52, 4, { 76, 60, 50, 70 }, { 99, 70, 62, 0 } },
                                { 9, 37, 88, 3, { 80, 66, 50, 70 }, { 99, 86, 82, 0 } } }, 36, 52, 9),
        make ("CLAVECIN", 5, 5, { { 1, 0, 96, 1, { 99, 38, 28, 72 }, { 99, 82, 0, 0 }, 7, 2 },
                                  { 4, 0, 82, 3, { 99, 34, 26, 70 }, { 99, 84, 0, 0 }, 7, 2, 0, 20 },
                                  { 2, 0, 92, 1, { 99, 40, 28, 72 }, { 99, 80, 0, 0 }, 8, 2 },
                                  { 3, 0, 80, 3, { 99, 36, 26, 70 }, { 99, 82, 0, 0 }, 7, 2, 0, 24 },
                                  { 1, 0, 84, 1, { 99, 42, 30, 72 }, { 99, 76, 0, 0 }, 6, 2 },
                                  { 9, 0, 70, 4, { 99, 52, 34, 70 }, { 99, 66, 0, 0 }, 7, 2, 0, 30 } }),
        make ("SOLISTA", 5, 7, { { 1, 0, 98, 1, { 92, 60, 50, 66 }, { 99, 96, 95, 0 } },
                                 { 1, 0, 82, 3, { 90, 50, 40, 60 }, { 99, 90, 86, 0 } },
                                 { 1, 0, 94, 1, { 92, 60, 50, 66 }, { 99, 96, 95, 0 }, 11 },
                                 { 3, 0, 74, 4, { 90, 46, 36, 60 }, { 99, 86, 80, 0 } },
                                 { 2, 0, 84, 1, { 92, 60, 50, 66 }, { 99, 94, 92, 0 }, 4 },
                                 { 1, 0, 80, 3, { 92, 44, 36, 60 }, { 99, 86, 80, 0 } } }, 37, 38, 12),
    };
    return list;
}
} // namespace ss
