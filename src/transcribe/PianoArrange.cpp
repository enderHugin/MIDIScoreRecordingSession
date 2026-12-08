// PianoArrange.cpp
// audio_a_midi_piano.py (a partir de "Manos"), pasado a C++ función a función. Los nombres de las
// funciones son los del script, para poder seguirlos uno al lado del otro. Donde Python redondea con
// round()/np.round (al par más cercano) aquí se usa std::nearbyint, que hace lo mismo.
#include "PianoArrange.h"
#include <algorithm>
#include <cmath>
#include <limits>
#include <map>
#include <numeric>
#include <optional>
#include <cstring>
#include <set>
#include <tuple>

namespace ss::arrange
{
namespace
{
constexpr int PPQ = 480;
constexpr int FR = 100;
const double nan = std::numeric_limits<double>::quiet_NaN();

struct Nota { double start, end; int pitch, vel; int mano = 0; };
struct Pedal { int cc; double start, end; int val; };

//==============================================================================
// Ayudas de numpy
using Vec = std::vector<double>;

int searchLeft (const Vec& a, double v) { return (int) (std::lower_bound (a.begin(), a.end(), v) - a.begin()); }
int searchRight (const Vec& a, double v) { return (int) (std::upper_bound (a.begin(), a.end(), v) - a.begin()); }
double pyRound (double x) { return std::nearbyint (x); }
int pyRoundInt (double x) { return (int) std::nearbyint (x); }

double median (Vec v)
{
    if (v.empty()) return nan;
    std::sort (v.begin(), v.end());
    const size_t n = v.size();
    return n % 2 ? v[n / 2] : 0.5 * (v[n / 2 - 1] + v[n / 2]);
}

double percentile (Vec v, double q)
{
    std::sort (v.begin(), v.end());
    const double idx = q / 100.0 * (double) (v.size() - 1);
    const size_t lo = (size_t) std::floor (idx);
    const size_t hi = std::min (lo + 1, v.size() - 1);
    return v[lo] + (v[hi] - v[lo]) * (idx - (double) lo);
}

double interp (double x, const Vec& xp, const Vec& fp)
{
    if (x <= xp.front()) return fp.front();
    if (x >= xp.back()) return fp.back();
    const int i = searchRight (xp, x) - 1;
    const double t = (x - xp[(size_t) i]) / (xp[(size_t) i + 1] - xp[(size_t) i]);
    return fp[(size_t) i] + t * (fp[(size_t) i + 1] - fp[(size_t) i]);
}

template <typename T> size_t argmaxFirst (const std::vector<T>& v)
{
    return (size_t) (std::max_element (v.begin(), v.end()) - v.begin()); // el primero de los máximos
}
template <typename T> size_t argminFirst (const std::vector<T>& v)
{
    return (size_t) (std::min_element (v.begin(), v.end()) - v.begin());
}

//==============================================================================
// Tonalidad y compás
const char* const MAYOR[12] = { "C", "Db", "D", "Eb", "E", "F", "F#", "G", "Ab", "A", "Bb", "B" };
const char* const MENOR[12] = { "Cm", "C#m", "Dm", "Ebm", "Em", "Fm", "F#m", "Gm", "G#m", "Am", "Bbm", "Bm" };

bool isValidKey (const juce::String& k)
{
    for (int i = 0; i < 12; ++i)
        if (k == MAYOR[i] || k == MENOR[i]) return true;
    for (auto* x : { "Gb", "Cb", "C#", "D#m", "A#m", "Abm" })
        if (k == x) return true;
    return false;
}

/** Armadura (sostenidos > 0, bemoles < 0) y si es menor, para el MIDI. */
std::pair<int, bool> keySignature (const juce::String& key)
{
    static const std::map<juce::String, int> may = { { "C", 0 }, { "G", 1 }, { "D", 2 }, { "A", 3 }, { "E", 4 }, { "B", 5 },
        { "F#", 6 }, { "C#", 7 }, { "F", -1 }, { "Bb", -2 }, { "Eb", -3 }, { "Ab", -4 }, { "Db", -5 }, { "Gb", -6 }, { "Cb", -7 } };
    static const std::map<juce::String, int> men = { { "Am", 0 }, { "Em", 1 }, { "Bm", 2 }, { "F#m", 3 }, { "C#m", 4 },
        { "G#m", 5 }, { "D#m", 6 }, { "A#m", 7 }, { "Dm", -1 }, { "Gm", -2 }, { "Cm", -3 }, { "Fm", -4 }, { "Bbm", -5 },
        { "Ebm", -6 }, { "Abm", -7 } };
    if (auto it = men.find (key); it != men.end()) return { it->second, true };
    if (auto it = may.find (key); it != may.end()) return { it->second, false };
    return { 0, false };
}

juce::String detectarTonalidad (const std::vector<Nota>& notas)
{
    const double may[12] = { 6.35, 2.23, 3.48, 2.33, 4.38, 4.09, 2.52, 5.19, 2.39, 3.66, 2.29, 2.88 };
    const double men[12] = { 6.33, 2.68, 3.52, 5.38, 2.60, 3.53, 2.54, 4.75, 3.98, 2.69, 3.34, 3.17 };
    double h[12] = {};
    for (auto& n : notas)
        h[n.pitch % 12] += juce::jlimit (0.05, 2.0, n.end - n.start);
    auto corr = [&] (const double* perfil, int pc)
    {
        double a[12], b[12], ma = 0, mb = 0;
        for (int i = 0; i < 12; ++i) { a[i] = h[i]; b[i] = perfil[((i - pc) % 12 + 12) % 12]; ma += a[i]; mb += b[i]; }
        ma /= 12; mb /= 12;
        double sab = 0, saa = 0, sbb = 0;
        for (int i = 0; i < 12; ++i) { sab += (a[i] - ma) * (b[i] - mb); saa += (a[i] - ma) * (a[i] - ma); sbb += (b[i] - mb) * (b[i] - mb); }
        return sab / std::sqrt (saa * sbb);
    };
    std::optional<double> mejor;
    int bestPc = 0;
    bool bestMenor = false;
    for (int pc = 0; pc < 12; ++pc)
        for (int menor = 0; menor < 2; ++menor)
        {
            const double r = corr (menor ? men : may, pc);
            if (! mejor || r > *mejor)
            {
                mejor = r;
                bestPc = pc;
                bestMenor = menor != 0;
            }
        }
    return bestMenor ? MENOR[bestPc] : MAYOR[bestPc];
}

struct Compas { int num, den, pulsos, ticksPulso; bool compuesto; };

bool parseCompas (const juce::String& text, Compas& c)
{
    const auto t = text.removeCharacters (" ");
    if (! t.containsChar ('/')) return false;
    c.num = t.upToFirstOccurrenceOf ("/", false, false).getIntValue();
    c.den = t.fromFirstOccurrenceOf ("/", false, false).getIntValue();
    if (c.num <= 0 || (c.den != 1 && c.den != 2 && c.den != 4 && c.den != 8 && c.den != 16)) return false;
    c.compuesto = c.den >= 8 && c.num % 3 == 0 && c.num > 3;
    c.pulsos = c.compuesto ? c.num / 3 : c.num;
    c.ticksPulso = c.compuesto ? (int) (PPQ * 4.0 / c.den * 3) : (int) (PPQ * 4.0 / c.den);
    return true;
}

//==============================================================================
// Manos
std::vector<std::vector<size_t>> agrupar (const std::vector<Nota>& notas, double ventana = 0.045)
{
    std::vector<size_t> ns (notas.size());
    std::iota (ns.begin(), ns.end(), 0);
    std::stable_sort (ns.begin(), ns.end(), [&] (size_t a, size_t b) { return notas[a].start < notas[b].start; });
    std::vector<std::vector<size_t>> grupos;
    std::vector<size_t> actual { ns[0] };
    for (size_t i = 1; i < ns.size(); ++i)
    {
        if (notas[ns[i]].start - notas[actual[0]].start <= ventana)
            actual.push_back (ns[i]);
        else
        {
            grupos.push_back (actual);
            actual = { ns[i] };
        }
    }
    grupos.push_back (actual);
    return grupos;
}

void separarManos (std::vector<Nota>& notas)
{
    Vec alturas;
    for (auto& n : notas) alturas.push_back (n.pitch);
    double cIzq = percentile (alturas, 15), cDer = percentile (alturas, 85);
    for (auto& grupo : agrupar (notas))
    {
        auto ps = grupo;
        std::stable_sort (ps.begin(), ps.end(), [&] (size_t a, size_t b) { return notas[a].pitch < notas[b].pitch; });
        const int m = (int) ps.size();
        std::optional<double> mejor;
        int mejorK = 0;
        for (int k = 0; k <= m; ++k)
        {
            double coste = 0;
            for (int i = 0; i < k; ++i) coste += std::abs (notas[ps[(size_t) i]].pitch - cIzq);
            for (int i = k; i < m; ++i) coste += std::abs (notas[ps[(size_t) i]].pitch - cDer);
            for (auto [a, b] : { std::pair<int, int> { 0, k }, std::pair<int, int> { k, m } })
            {
                const int len = b - a;
                if (len > 1)
                {
                    const int abertura = notas[ps[(size_t) b - 1]].pitch - notas[ps[(size_t) a]].pitch;
                    coste += 8 * std::max (0, abertura - 14);
                }
                coste += 10 * std::max (0, len - 5);
            }
            if (0 < k && k < m)
                coste += 1.5 * std::max (0, 5 - (notas[ps[(size_t) k]].pitch - notas[ps[(size_t) k - 1]].pitch));
            if (! mejor || coste < *mejor)
            {
                mejor = coste;
                mejorK = k;
            }
        }
        const int k = mejorK;
        for (int i = 0; i < m; ++i)
            notas[ps[(size_t) i]].mano = i < k ? 1 : 0;
        if (k)
        {
            double s = 0;
            for (int i = 0; i < k; ++i) s += notas[ps[(size_t) i]].pitch;
            cIzq = 0.75 * cIzq + 0.25 * (s / k);
        }
        if (k < m)
        {
            double s = 0;
            for (int i = k; i < m; ++i) s += notas[ps[(size_t) i]].pitch;
            cDer = 0.75 * cDer + 0.25 * (s / (m - k));
        }
        if (cDer - cIzq < 10)
        {
            const double medio = (cDer + cIzq) / 2;
            cIzq = medio - 5;
            cDer = medio + 5;
        }
    }
}

void extenderConPedal (std::vector<Nota>& notas, const std::vector<Pedal>& pedales)
{
    std::vector<std::pair<double, double>> sus;
    for (auto& p : pedales)
        if (p.cc == 64) sus.emplace_back (p.start, p.end);
    std::sort (sus.begin(), sus.end());
    if (sus.empty()) return;
    Vec ini;
    for (auto& s : sus) ini.push_back (s.first);
    for (int mano = 0; mano < 2; ++mano)
    {
        std::set<double> at;
        for (auto& n : notas)
            if (n.mano == mano) at.insert (n.start);
        if (at.empty()) continue;
        const Vec ataques (at.begin(), at.end());
        for (auto& n : notas)
        {
            if (n.mano != mano) continue;
            const int i = searchRight (ini, n.end) - 1;
            if (i < 0 || sus[(size_t) i].second < n.end) continue;
            const int j = searchRight (ataques, n.start + 0.045);
            const double siguiente = j < (int) ataques.size() ? ataques[(size_t) j] : sus[(size_t) i].second;
            n.end = std::max (n.end, std::min (sus[(size_t) i].second, siguiente));
        }
    }
}

//==============================================================================
// Pulso
void candidatosPulso (const std::vector<Nota>& notas, Vec& t, Vec& s)
{
    std::vector<std::pair<double, double>> ts;
    for (auto& g : agrupar (notas))
    {
        double sw = 0, swt = 0, sv = 0, mn = std::numeric_limits<double>::max();
        bool izq = false;
        for (auto i : g)
        {
            mn = std::min (mn, notas[i].start);
            if (notas[i].mano == 1)
            {
                izq = true;
                sw += notas[i].vel;
                swt += notas[i].vel * notas[i].start;
                sv += notas[i].vel / 90.0;
            }
        }
        if (izq) ts.emplace_back (swt / sw, std::min (1.5, std::sqrt (sv)));
        else ts.emplace_back (mn, 0.0);
    }
    std::stable_sort (ts.begin(), ts.end(), [] (auto& a, auto& b) { return a.first < b.first; });
    t.clear(); s.clear();
    for (auto& [a, b] : ts) { t.push_back (a); s.push_back (b); }
}

struct Periodo
{
    double glob = 0.5;
    Vec centros, suav;
    double at (double x) const { return centros.empty() ? glob : interp (x, centros, suav); }
};

Periodo periodoLocal (const Vec& t, const Vec& s, double bpm)
{
    const int T = (int) (*std::max_element (t.begin(), t.end()) * FR) + FR;
    Vec env ((size_t) T, 0.0);
    for (size_t i = 0; i < t.size(); ++i)
        env[(size_t) std::min (T - 1, pyRoundInt (t[i] * FR))] += 0.2 + s[i];
    double ker[9];
    for (int i = 0; i < 9; ++i) ker[i] = std::exp (-0.5 * std::pow ((i - 4) / 1.2, 2));
    Vec conv ((size_t) T, 0.0);
    for (int i = 0; i < T; ++i)
        for (int d = -4; d <= 4; ++d)
            if (i + d >= 0 && i + d < T) conv[(size_t) i] += env[(size_t) (i + d)] * ker[4 + d];
    env = conv;
    const int lag0 = (int) (0.25 * FR), lag1 = (int) (1.5 * FR);

    // Autocorrelación (solo de los retardos que se miran) y elección del periodo
    auto elegir = [&] (int from, int to, double centro, double sigma)
    {
        const int n = to - from;
        if (n <= lag1) return centro;
        double mean = 0;
        for (int i = from; i < to; ++i) mean += env[(size_t) i];
        mean /= n;
        std::optional<double> best;
        int bestLag = lag0;
        for (int lag = lag0; lag <= lag1; ++lag)
        {
            double a = 0;
            for (int i = from; i + lag < to; ++i)
                a += (env[(size_t) i] - mean) * (env[(size_t) (i + lag)] - mean);
            const double w = std::exp (-0.5 * std::pow (std::log ((double) lag / FR / centro) / sigma, 2));
            if (! best || a * w > *best) { best = a * w; bestLag = lag; }
        }
        return (double) bestLag / FR;
    };

    Periodo p;
    p.glob = bpm > 0 ? 60.0 / bpm : elegir (0, T, 0.5, 0.5);
    const int win = 12 * FR;
    Vec periodos;
    for (int c = 0; c < T; c += FR)
    {
        const int from = std::max (0, c - win / 2), to = std::min (T, c + win / 2);
        double sum = 0;
        for (int i = from; i < to; ++i) sum += env[(size_t) i];
        if (sum < 1e-6) continue;
        p.centros.push_back ((double) c / FR);
        periodos.push_back (elegir (from, to, p.glob, bpm > 0 ? 0.15 : 0.2));
    }
    const int k = 3;
    for (int i = 0; i < (int) periodos.size(); ++i)
        p.suav.push_back (median (Vec (periodos.begin() + std::max (0, i - k),
                                       periodos.begin() + std::min ((int) periodos.size(), i + k + 1))));
    return p;
}

Vec rastrearPulsos (const std::vector<Nota>& notas, double bpm, Vec& t, Vec& s, double& glob)
{
    candidatosPulso (notas, t, s);
    const auto P = periodoLocal (t, s, bpm);
    glob = P.glob;
    const int M = (int) t.size();
    const double lam = 1.0, muCorto = 3.0, muLargo = 0.3, beta = 0.3, alpha = 0.5, wMel = 0.1;
    const double minR = 0.45, maxR = 3.2;
    Vec premio ((size_t) M), acum ((size_t) M + 1, 0.0), Pk ((size_t) M);
    for (int k = 0; k < M; ++k)
    {
        premio[(size_t) k] = (s[(size_t) k] > 0 ? s[(size_t) k] : wMel) - beta;
        acum[(size_t) k + 1] = acum[(size_t) k] + s[(size_t) k];
        Pk[(size_t) k] = P.at (t[(size_t) k]);
    }
    struct Suc { int lo, hi; bool hueco; };
    std::vector<Suc> suc ((size_t) M);
    for (int k = 0; k < M; ++k)
    {
        const int lo = searchLeft (t, t[(size_t) k] + minR * Pk[(size_t) k]);
        const int hi = searchRight (t, t[(size_t) k] + maxR * Pk[(size_t) k]);
        if (lo < hi) suc[(size_t) k] = { lo, hi, false };
        else suc[(size_t) k] = { lo, std::min (lo + 1, M), true };   // hueco largo (silencio)
    }

    // Estados (k, j) en el orden en que se crean (los desempates de max() dependen de él)
    std::map<std::pair<int, int>, int> idx;
    std::vector<std::pair<int, int>> keys;
    Vec mejor;
    std::vector<int> atras;          // estado anterior (-1 = ninguno)
    std::vector<char> atrasHueco;
    std::vector<std::vector<int>> porK ((size_t) M);
    for (int k = 0; k < M; ++k)
    {
        idx[{ k, -1 }] = (int) keys.size();
        keys.push_back ({ k, -1 });
        mejor.push_back (premio[(size_t) k] - alpha * acum[(size_t) k]);
        atras.push_back (-1);
        atrasHueco.push_back (0);
        porK[(size_t) k].push_back (-1);
    }
    for (int k = 0; k < M; ++k)
        for (size_t jj = 0; jj < porK[(size_t) k].size(); ++jj)
        {
            const int j = porK[(size_t) k][jj];
            const int from = idx[{ k, j }];
            const double v = mejor[(size_t) from];
            const auto [lo, hi, hueco] = suc[(size_t) k];
            for (int n = lo; n < hi; ++n)
            {
                const double ibi = t[(size_t) n] - t[(size_t) k];
                std::pair<int, int> clave;
                double nv;
                if (hueco)
                {
                    clave = { n, -1 };
                    nv = v + premio[(size_t) n] - 1.0;
                }
                else
                {
                    const double r = std::log (ibi / Pk[(size_t) k]);
                    double pen = muCorto * std::pow (std::min (0.0, r), 2) + muLargo * std::pow (std::max (0.0, r), 2);
                    if (j >= 0)
                        pen += lam * std::pow (std::log (ibi / (t[(size_t) k] - t[(size_t) j])), 2);
                    nv = v + premio[(size_t) n] - pen - alpha * (acum[(size_t) n] - acum[(size_t) k + 1]);
                    clave = { n, k };
                }
                auto it = idx.find (clave);
                if (it == idx.end())
                {
                    porK[(size_t) n].push_back (clave.second);
                    idx[clave] = (int) keys.size();
                    keys.push_back (clave);
                    mejor.push_back (nv);
                    atras.push_back (from);
                    atrasHueco.push_back (hueco ? 1 : 0);
                }
                else if (nv > mejor[(size_t) it->second])
                {
                    mejor[(size_t) it->second] = nv;
                    atras[(size_t) it->second] = from;
                    atrasHueco[(size_t) it->second] = hueco ? 1 : 0;
                }
            }
        }
    int final = 0;
    double finalV = -std::numeric_limits<double>::infinity();
    for (size_t c = 0; c < keys.size(); ++c)
    {
        const double v = mejor[c] - alpha * (acum[(size_t) M] - acum[(size_t) keys[c].first + 1]);
        if (v > finalV) { finalV = v; final = (int) c; }
    }
    Vec secuencia;
    std::vector<char> huecos;
    for (int c = final; c >= 0; c = atras[(size_t) c])
    {
        secuencia.push_back (t[(size_t) keys[(size_t) c].first]);
        huecos.push_back (atrasHueco[(size_t) c]);
    }
    std::reverse (secuencia.begin(), secuencia.end());
    std::reverse (huecos.begin(), huecos.end());
    // Rellenar los huecos con pulsos equidistantes
    Vec ibi;
    for (size_t i = 1; i < secuencia.size(); ++i) ibi.push_back (secuencia[i] - secuencia[i - 1]);
    Vec salida { secuencia[0] };
    for (size_t i = 1; i < secuencia.size(); ++i)
    {
        const double tipico = ibi.empty() ? glob
            : median (Vec (ibi.begin() + (long) std::max<size_t> (0, i < 9 ? 0 : i - 9), ibi.begin() + (long) std::min (ibi.size(), i + 8)));
        if (huecos[i] && ibi[i - 1] > 1.8 * tipico)
        {
            const int k = pyRoundInt (ibi[i - 1] / tipico);
            for (int q = 1; q < k; ++q)
                salida.push_back (secuencia[i - 1] + ibi[i - 1] * q / k);
        }
        salida.push_back (secuencia[i]);
    }
    return salida;
}

//==============================================================================
// Compases
Vec detectarCompases (const Vec& pulsos, const std::vector<Nota>& notas, int nPulsos, const Vec& tCand, const Vec& sCand, int& d0)
{
    d0 = 0;
    const int K = (int) pulsos.size();
    if (K < 2 * nPulsos || nPulsos == 1) return pulsos;
    Vec diffs;
    for (int i = 1; i < K; ++i) diffs.push_back (pulsos[(size_t) i] - pulsos[(size_t) i - 1]);
    const double tol = 0.2 * median (diffs);
    std::vector<size_t> orden (notas.size());
    std::iota (orden.begin(), orden.end(), 0);
    std::stable_sort (orden.begin(), orden.end(), [&] (size_t a, size_t b) { return notas[a].start < notas[b].start; });
    Vec starts;
    for (auto i : orden) starts.push_back (notas[i].start);

    Vec L ((size_t) K, nan), peso ((size_t) K, 0.0);
    for (int i = 0; i < K; ++i)
    {
        const double b = pulsos[(size_t) i];
        const int lo = searchLeft (starts, b - tol), hi = searchRight (starts, b + tol);
        std::vector<const Nota*> izq;
        for (int k = lo; k < hi; ++k) if (notas[orden[(size_t) k]].mano == 1) izq.push_back (&notas[orden[(size_t) k]]);
        if (izq.empty()) for (int k = lo; k < hi; ++k) izq.push_back (&notas[orden[(size_t) k]]);
        if (izq.empty()) continue;
        const Nota* g = izq[0];
        for (auto* n : izq) if (n->pitch < g->pitch) g = n;
        L[(size_t) i] = g->pitch;
        peso[(size_t) i] = g->vel * std::min (1.5, g->end - g->start + 0.3);
    }
    Vec bajo ((size_t) K, 0.0);
    for (int i = 0; i < K; ++i)
    {
        Vec v;
        for (int k = std::max (0, i - nPulsos); k < std::min (K, i + nPulsos + 1); ++k)
            if (! std::isnan (L[(size_t) k])) v.push_back (L[(size_t) k]);
        bajo[(size_t) i] = std::isnan (L[(size_t) i]) || v.empty() ? -0.5 : juce::jlimit (-1.5, 1.5, (median (v) - L[(size_t) i]) / 5.0);
    }
    Vec positivos;
    for (auto p : peso) if (p > 0) positivos.push_back (p);
    const double medPeso = positivos.empty() ? 0.0 : median (positivos);
    Vec em0 ((size_t) K);
    for (int i = 0; i < K; ++i)
    {
        const double pv = positivos.empty() ? peso[(size_t) i] : peso[(size_t) i] / (medPeso + 1e-9);
        em0[(size_t) i] = bajo[(size_t) i] + 0.25 * juce::jlimit (-1.0, 1.0, pv - 1);
    }
    // Viterbi sobre la posición en el compás
    const double cambio = 4.0;
    std::vector<Vec> puntos ((size_t) K, Vec ((size_t) nPulsos, 0.0));
    std::vector<std::vector<int>> atr ((size_t) K, std::vector<int> ((size_t) nPulsos, 0));
    puntos[0][0] = em0[0];
    for (int i = 1; i < K; ++i)
        for (int q = 0; q < nPulsos; ++q)
        {
            Vec c ((size_t) nPulsos);
            for (int p = 0; p < nPulsos; ++p)
                c[(size_t) p] = puntos[(size_t) i - 1][(size_t) p] + (q == (p + 1) % nPulsos ? 0.0 : -cambio);
            const int a = (int) argmaxFirst (c);
            atr[(size_t) i][(size_t) q] = a;
            puntos[(size_t) i][(size_t) q] = c[(size_t) a] + (q == 0 ? em0[(size_t) i] : 0.0);
        }
    std::vector<int> pos ((size_t) K, 0);
    pos[(size_t) K - 1] = (int) argmaxFirst (puntos[(size_t) K - 1]);
    for (int i = K - 1; i > 0; --i)
        pos[(size_t) i - 1] = atr[(size_t) i][(size_t) pos[(size_t) i]];

    // Regularizar: cada compás entre dos primeros tiempos con nPulsos exactos
    Vec fuerza ((size_t) K, 0.0);
    for (int i = 0; i < K; ++i)
    {
        size_t j = 0;
        for (size_t k = 1; k < tCand.size(); ++k)
            if (std::abs (tCand[k] - pulsos[(size_t) i]) < std::abs (tCand[j] - pulsos[(size_t) i])) j = k;
        fuerza[(size_t) i] = std::abs (tCand[j] - pulsos[(size_t) i]) < tol ? sCand[j] + 0.05 : 0.0;
    }
    std::vector<int> primeros;
    for (int i = 0; i < K; ++i) if (pos[(size_t) i] == 0) primeros.push_back (i);
    if (primeros.empty()) return pulsos;
    Vec ibis;
    for (int i = 1; i < K; ++i) ibis.push_back (pulsos[(size_t) i] - pulsos[(size_t) i - 1]);

    // Deja el tramo a..b con 'objetivo' pulsos (quita los más débiles o parte los huecos más
    // largos) y dice cuánto cuesta: pulsos irregulares y pulsos con bajo quitados.
    auto ajustar = [&] (int a, int b, int objetivo, double& coste)
    {
        Vec seg (pulsos.begin() + a, pulsos.begin() + b), fz (fuerza.begin() + a, fuerza.begin() + b);
        double quitado = 0.0;
        while ((int) seg.size() > objetivo)
        {
            const size_t i = 1 + (size_t) (std::min_element (fz.begin() + 1, fz.end()) - (fz.begin() + 1));
            quitado += fz[i];
            seg.erase (seg.begin() + (long) i);
            fz.erase (fz.begin() + (long) i);
        }
        const double fin = pulsos[(size_t) b];
        while ((int) seg.size() < objetivo)
        {
            Vec bordes = seg;
            bordes.push_back (fin);
            Vec d;
            for (size_t k = 1; k < bordes.size(); ++k) d.push_back (bordes[k] - bordes[k - 1]);
            const size_t i = argmaxFirst (d);
            seg.insert (seg.begin() + (long) i + 1, (bordes[i] + bordes[i + 1]) / 2);
            fz.insert (fz.begin() + (long) i + 1, 0.0);
        }
        const double tipico = median (Vec (ibis.begin() + std::max (0, a - 9), ibis.begin() + std::min ((int) ibis.size(), b + 9)));
        double irregular = 0.0;
        for (size_t k = 0; k < seg.size(); ++k)
        {
            const double d = (k + 1 < seg.size() ? seg[k + 1] : fin) - seg[k];
            irregular += std::log (d / tipico) * std::log (d / tipico);
        }
        coste = irregular + quitado;
        return seg;
    };
    auto mejor = [&] (int a, int b, double& coste)
    {
        return ajustar (a, b, nPulsos * std::max (1, pyRoundInt ((double) (b - a) / nPulsos)), coste);
    };

    // Un compás con pulsos de más o de menos suele ser un pulso mal contado (un ritardando, una
    // nota de adorno) que ha hecho saltar el primer tiempo: antes de inventar o quitar pulsos se
    // prueba a juntarlo con el siguiente, y se queda lo que deja los pulsos más regulares.
    const double unir = 0.5;
    Vec nuevos (pulsos.begin(), pulsos.begin() + primeros[0]);
    size_t k = 0;
    while (k + 1 < primeros.size())
    {
        const int a = primeros[k], b = primeros[k + 1];
        double coste = 0.0;
        const Vec seg = mejor (a, b, coste);
        if ((b - a) % nPulsos != 0 && k + 2 < primeros.size())
        {
            const int c = primeros[k + 2];
            double junto = 0.0, siguiente = 0.0;
            mejor (a, c, junto);
            mejor (b, c, siguiente);
            if (junto + unir < coste + siguiente)
            {
                primeros.erase (primeros.begin() + (long) k + 1);
                continue;
            }
        }
        nuevos.insert (nuevos.end(), seg.begin(), seg.end());
        ++k;
    }
    nuevos.insert (nuevos.end(), pulsos.begin() + primeros.back(), pulsos.end());
    d0 = primeros[0];
    return nuevos;
}

//==============================================================================
// Cuantización y escritura
struct Mapas
{
    Vec pulsos, idx;
    double ibi0, ibi1;
    explicit Mapas (const Vec& p) : pulsos (p)
    {
        for (size_t i = 0; i < p.size(); ++i) idx.push_back ((double) i);
        ibi0 = p[1] - p[0];
        ibi1 = p.back() - p[p.size() - 2];
    }
    double t2b (double t) const
    {
        if (t < pulsos.front()) return (t - pulsos.front()) / ibi0;
        if (t > pulsos.back()) return idx.back() + (t - pulsos.back()) / ibi1;
        return interp (t, pulsos, idx);
    }
    double b2t (double b) const
    {
        if (b < 0) return pulsos.front() + b * ibi0;
        if (b > idx.back()) return pulsos.back() + (b - idx.back()) * ibi1;
        return interp (b, idx, pulsos);
    }
};

Vec cuantizar (const Vec& pos, const std::vector<int>& divisiones, std::map<int, int>& eleccion)
{
    const int base = divisiones[0];
    Vec qb;
    for (double p : pos) qb.push_back (pyRound (p * base) / base);
    eleccion.clear();
    if (divisiones.size() == 1) return qb;
    std::vector<int> pulso;
    for (double q : qb) pulso.push_back ((int) std::floor (q + 1e-9));
    std::set<int> unicos (pulso.begin(), pulso.end());
    for (int b : unicos)
    {
        Vec x;
        for (size_t i = 0; i < pos.size(); ++i) if (pulso[i] == b) x.push_back (pos[i]);
        double errBase = 0;
        for (double v : x) errBase += std::abs (v - pyRound (v * base) / base);
        for (size_t di = 1; di < divisiones.size(); ++di)
        {
            const int d = divisiones[di];
            double err = 0;
            int raras = 0;
            for (double v : x)
            {
                const double qd = pyRound (v * d) / d;
                err += std::abs (v - qd);
                if (std::abs (qd * base - pyRound (qd * base)) > 1e-6) ++raras;
            }
            if (raras >= 2 && err < 0.5 * errBase)
            {
                eleccion[b] = d;
                break;
            }
        }
    }
    Vec q = qb;
    for (size_t i = 0; i < pos.size(); ++i)
        if (auto it = eleccion.find (pulso[i]); it != eleccion.end())
            q[i] = pyRound (pos[i] * it->second) / it->second;
    return q;
}

struct NotaQ { int on, off, pitch, vel, mano; };
struct PedalQ { int on, off, cc, val; };

juce::MidiFile escribirMidi (const std::vector<NotaQ>& notasQ, const std::vector<PedalQ>& pedalesQ,
                             const std::vector<std::pair<int, int>>& tempos, const Compas& compas,
                             const juce::String& key, const juce::String& titulo)
{
    juce::MidiFile mid;
    mid.setTicksPerQuarterNote (PPQ);
    struct Ev { int tick, prio; juce::MidiMessage msg; };
    auto pista = [&] (std::vector<Ev> ev, const juce::String& nombre)
    {
        juce::MidiMessageSequence seq;
        if (nombre.isNotEmpty())
        {
            auto m = juce::MidiMessage::textMetaEvent (3, nombre);
            m.setTimeStamp (0);
            seq.addEvent (m);
        }
        std::stable_sort (ev.begin(), ev.end(), [] (const Ev& a, const Ev& b)
        {
            return a.tick != b.tick ? a.tick < b.tick : a.prio < b.prio;
        });
        for (auto& e : ev)
        {
            auto m = e.msg;
            m.setTimeStamp (e.tick);
            seq.addEvent (m);
        }
        seq.updateMatchedPairs();
        mid.addTrack (seq);
    };
    std::vector<Ev> dirige;
    {
        // Como mido: 24 pulsos de reloj por golpe de metrónomo y 8 fusas por negra (el de JUCE pone otros)
        int powerOfTwo = 0;
        while ((1 << powerOfTwo) < compas.den) ++powerOfTwo;
        const juce::uint8 ts[] = { 0xff, 0x58, 0x04, (juce::uint8) compas.num, (juce::uint8) powerOfTwo, 24, 8 };
        dirige.push_back ({ 0, 0, juce::MidiMessage (ts, (int) sizeof (ts)) });
    }
    const auto ks = keySignature (key);
    dirige.push_back ({ 0, 0, juce::MidiMessage::keySignatureMetaEvent (ks.first, ks.second) });
    for (auto [tick, us] : tempos)
        dirige.push_back ({ tick, 1, juce::MidiMessage::tempoMetaEvent (us) });
    pista (dirige, titulo);
    for (int mano = 0; mano < 2; ++mano)
    {
        const int canal = mano + 1; // JUCE cuenta los canales desde 1
        std::vector<Ev> ev { { 0, 0, juce::MidiMessage::programChange (canal, 0) } };
        for (auto& n : notasQ)
        {
            if (n.mano != mano) continue;
            ev.push_back ({ n.on, 2, juce::MidiMessage::noteOn (canal, n.pitch, (juce::uint8) n.vel) });
            ev.push_back ({ n.off, 0, juce::MidiMessage::noteOff (canal, n.pitch, (juce::uint8) 0) });
        }
        if (mano == 1)
            for (auto& p : pedalesQ)
            {
                ev.push_back ({ p.on, 1, juce::MidiMessage::controllerEvent (canal, p.cc, p.val) });
                ev.push_back ({ p.off, 1, juce::MidiMessage::controllerEvent (canal, p.cc, 0) });
            }
        pista (ev, mano == 0 ? juce::String::fromUTF8 ("Mano derecha") : juce::String::fromUTF8 ("Mano izquierda"));
    }
    return mid;
}

juce::MidiFile escribirCrudo (const std::vector<Nota>& notas, const std::vector<Pedal>& pedales)
{
    // Como guardar_crudo (pretty_midi, 960 por negra a 120): los tiempos en segundos, tal cual
    juce::MidiFile mid;
    mid.setTicksPerQuarterNote (960);
    const double tps = 1920.0;
    juce::MidiMessageSequence cond;
    cond.addEvent (juce::MidiMessage::tempoMetaEvent (500000), 0);
    mid.addTrack (cond);
    juce::MidiMessageSequence seq;
    auto name = juce::MidiMessage::textMetaEvent (3, "Piano");
    seq.addEvent (name, 0);
    seq.addEvent (juce::MidiMessage::programChange (1, 0), 0);
    for (auto& n : notas)
    {
        seq.addEvent (juce::MidiMessage::noteOn (1, n.pitch, (juce::uint8) n.vel), (double) pyRoundInt (n.start * tps));
        seq.addEvent (juce::MidiMessage::noteOff (1, n.pitch, (juce::uint8) 0), (double) pyRoundInt (n.end * tps));
    }
    for (auto& p : pedales)
    {
        seq.addEvent (juce::MidiMessage::controllerEvent (1, p.cc, p.val), (double) pyRoundInt (p.start * tps));
        seq.addEvent (juce::MidiMessage::controllerEvent (1, p.cc, 0), (double) pyRoundInt (p.end * tps));
    }
    seq.sort();
    seq.updateMatchedPairs();
    mid.addTrack (seq);
    return mid;
}

void construirSalidas (const std::vector<Nota>& notas, const std::vector<Pedal>& pedales, const Vec& pulsos, int d0,
                       const Compas& compas, const std::vector<int>& divisiones, const juce::String& key,
                       const juce::String& titulo, Result& r)
{
    const int nPulsos = compas.pulsos, ticksPulso = compas.ticksPulso;
    const Mapas mapas (pulsos);
    Vec posOn, posOff;
    for (auto& n : notas)
    {
        posOn.push_back (mapas.t2b (n.start) - d0);
        posOff.push_back (mapas.t2b (n.end) - d0);
    }
    std::map<int, int> eleccion, nada;
    const Vec qOn = cuantizar (posOn, divisiones, eleccion);
    Vec qOff = cuantizar (posOff, divisiones, nada);
    for (size_t i = 0; i < qOn.size(); ++i)
    {
        auto it = eleccion.find ((int) std::floor (qOn[i] + 1e-9));
        const double pasoMin = 1.0 / (it != eleccion.end() ? it->second : divisiones[0]);
        qOff[i] = std::max (qOff[i], qOn[i] + pasoMin);
    }
    const double qOnMin = *std::min_element (qOn.begin(), qOn.end());
    const int compas0 = (int) std::floor (qOnMin / nPulsos + 1e-9);
    const int origen = compas0 * nPulsos;
    auto tick = [&] (double q) { return pyRoundInt ((q - origen) * ticksPulso); };

    std::map<std::tuple<int, int, int>, std::pair<int, int>> crudo; // (mano, pitch, on) -> (vel, fin)
    for (size_t i = 0; i < notas.size(); ++i)
    {
        const auto clave = std::make_tuple (notas[i].mano, notas[i].pitch, tick (qOn[i]));
        const int fin = tick (qOff[i]);
        if (auto it = crudo.find (clave); it != crudo.end())
            it->second = { std::max (it->second.first, notas[i].vel), std::max (it->second.second, fin) };
        else
            crudo[clave] = { notas[i].vel, fin };
    }
    std::vector<NotaQ> notasQ;
    for (auto& [k, v] : crudo)
        notasQ.push_back ({ std::get<2> (k), v.second, std::get<1> (k), v.first, std::get<0> (k) });
    std::sort (notasQ.begin(), notasQ.end(), [] (const NotaQ& a, const NotaQ& b)
    {
        return std::tie (a.on, a.off, a.pitch, a.vel, a.mano) < std::tie (b.on, b.off, b.pitch, b.vel, b.mano);
    });
    // Misma tecla en la misma mano: cortar la anterior cuando vuelve a sonar
    std::map<std::pair<int, int>, size_t> ultimo;
    for (size_t i = 0; i < notasQ.size(); ++i)
    {
        const auto k = std::make_pair (notasQ[i].mano, notasQ[i].pitch);
        if (auto it = ultimo.find (k); it != ultimo.end())
        {
            auto& prev = notasQ[it->second];
            if (prev.off > notasQ[i].on)
                prev.off = std::max (prev.on + 1, notasQ[i].on);
        }
        ultimo[k] = i;
    }
    std::vector<PedalQ> pedalesQ;
    for (auto& p : pedales)
    {
        const int a = std::max (0, pyRoundInt ((mapas.t2b (p.start) - d0 - origen) * ticksPulso));
        const int b = std::max (a + 1, pyRoundInt ((mapas.t2b (p.end) - d0 - origen) * ticksPulso));
        pedalesQ.push_back ({ a, b, p.cc, p.val });
    }

    // Duraciones de partitura: lo que se escribe no es cuándo se suelta la tecla. En cada mano, un
    // hueco corto antes del siguiente ataque (o con el pedal pisado) se rellena (si no, salen silencios
    // que no están en la música), y un pequeño solape sobre el siguiente ataque (hasta un pulso) se
    // corta (si no, ligaduras y voces raras). Un staccato de verdad (mucho más corto) se queda.
    {
        std::map<int, std::vector<int>> ataques;
        for (auto& n : notasQ)
            ataques[n.mano].push_back (n.on);
        for (auto& [m, v] : ataques)
        {
            std::sort (v.begin(), v.end());
            v.erase (std::unique (v.begin(), v.end()), v.end());
        }
        auto pedalAbajo = [&] (int a, int b)
        {
            for (auto& p : pedalesQ)
                if (p.cc == 64 && p.on < b && p.off > a)
                    return true;
            return false;
        };
        for (auto& n : notasQ)
        {
            const auto& lista = ataques[n.mano];
            const auto it = std::upper_bound (lista.begin(), lista.end(), n.on);
            if (it == lista.end())
                continue;
            const int sig = *it;
            if (n.off < sig && (sig - n.off <= (sig - n.on) / 2 || pedalAbajo (n.off, sig)))
                n.off = sig;
            else if (n.off > sig && n.off - sig <= ticksPulso)
                n.off = sig;
        }
    }

    // Mapa de tempo: un valor por pulso (lo que dura ese pulso en la grabación)
    const double qMax = std::max (*std::max_element (qOff.begin(), qOff.end()), *std::max_element (qOn.begin(), qOn.end()));
    const int ultimoPulso = (int) std::ceil (qMax) + 1;
    std::vector<std::pair<int, double>> duraciones;
    for (int j = origen; j < ultimoPulso; ++j)
        duraciones.push_back ({ tick (j), mapas.b2t (d0 + j + 1) - mapas.b2t (d0 + j) });
    const double factor = 1e6 * PPQ / ticksPulso;
    // Los pulsos vacíos antes de la primera nota (la anacrusa) se estiran o encogen para que el MIDI
    // empiece a la vez que la grabación
    const int primer = (int) std::floor (qOnMin + 1e-9);
    const int vacios = primer - origen;
    if (vacios >= 1)
    {
        const double tPrimer = mapas.b2t (d0 + primer);
        if (tPrimer > 0.05)
            for (int i = 0; i < vacios && i < (int) duraciones.size(); ++i)
                duraciones[(size_t) i].second = tPrimer / vacios;
    }
    std::vector<std::pair<int, int>> variables;
    std::optional<int> previo;
    for (auto [tk, dur] : duraciones)
    {
        const int us = pyRoundInt (dur * factor);
        if (! previo || std::abs (us - *previo) > 1)
        {
            variables.push_back ({ tk, us });
            previo = us;
        }
    }
    Vec enMusica;
    for (auto [tk, d] : duraciones)
        if (tk >= tick (primer)) enMusica.push_back (d);
    const int fijoUs = pyRoundInt (median (enMusica) * factor);
    r.variable = escribirMidi (notasQ, pedalesQ, variables, compas, key, titulo);
    r.fixed = escribirMidi (notasQ, pedalesQ, { { 0, fijoUs } }, compas, key, titulo);
    r.fixedBpm = 60e6 / fijoUs * PPQ / ticksPulso;
    r.measures = ((int) pulsos.size() - d0) / nPulsos;
    r.tripletBeats = (int) eleccion.size();
}
} // namespace

//==============================================================================
juce::String parseKey (const juce::String& texto, bool& ok)
{
    ok = true;
    auto s = texto.trim().toLowerCase().replace (juce::String::fromUTF8 ("♯"), "#")
                 .replace (juce::String::fromUTF8 ("♭"), "b").removeCharacters (" ");
    if (s.isEmpty() || s == "auto")
        return {};
    bool menor = false, found = false;
    for (auto* suf : { "menor", "minor", "min" })
        if (s.endsWith (suf)) { s = s.dropLastCharacters ((int) strlen (suf)); menor = true; found = true; break; }
    if (! found)
    {
        bool f2 = false;
        for (auto* suf : { "mayor", "major", "maj" })
            if (s.endsWith (suf)) { s = s.dropLastCharacters ((int) strlen (suf)); f2 = true; break; }
        if (! f2 && s.length() > 1 && s.endsWithChar ('m')) { s = s.dropLastCharacters (1); menor = true; }
    }
    int raiz = -1;
    juce::String resto;
    const std::pair<const char*, int> es[] = { { "sol", 7 }, { "do", 0 }, { "re", 2 }, { "mi", 4 }, { "fa", 5 }, { "la", 9 }, { "si", 11 } };
    for (auto [nombre, v] : es)
        if (s.startsWith (nombre)) { raiz = v; resto = s.substring ((int) strlen (nombre)); break; }
    const std::pair<juce::juce_wchar, int> en[] = { { 'c', 0 }, { 'd', 2 }, { 'e', 4 }, { 'f', 5 }, { 'g', 7 }, { 'a', 9 }, { 'b', 11 } };
    if (raiz < 0 && s.isNotEmpty())
        for (auto [c, v] : en)
            if (s[0] == c) { raiz = v; resto = s.substring (1); break; }
    int alter = 0;
    if (resto == "" ) alter = 0;
    else if (resto == "#" || resto == "sostenido") alter = 1;
    else if (resto == "b" || resto == "bemol") alter = -1;
    else raiz = -1;
    if (raiz < 0) { ok = false; return {}; }
    const int pc = ((raiz + alter) % 12 + 12) % 12;
    const std::map<int, const char*> letras = { { 0, "C" }, { 2, "D" }, { 4, "E" }, { 5, "F" }, { 7, "G" }, { 9, "A" }, { 11, "B" } };
    const juce::String pedida = juce::String (letras.at (raiz)) + (alter == 1 ? "#" : alter == -1 ? "b" : "") + (menor ? "m" : "");
    if (isValidKey (pedida)) return pedida;
    return menor ? MENOR[pc] : MAYOR[pc];
}

juce::String keyName (const juce::String& key)
{
    const bool menor = key.endsWithChar ('m');
    const auto raiz = menor ? key.dropLastCharacters (1) : key;
    const std::map<juce::juce_wchar, const char*> letras = { { 'C', "Do" }, { 'D', "Re" }, { 'E', "Mi" }, { 'F', "Fa" },
                                                             { 'G', "Sol" }, { 'A', "La" }, { 'B', "Si" } };
    auto it = letras.find (raiz[0]);
    if (it == letras.end()) return key;
    return juce::String (it->second) + raiz.substring (1) + (menor ? " menor" : " mayor") + " (" + key + ")";
}

bool readRawMidi (const juce::File& file, std::vector<transkun::Note>& out, juce::String& error)
{
    juce::MidiFile mf;
    juce::FileInputStream in (file);
    if (! in.openedOk() || ! mf.readFrom (in))
    {
        error = juce::String::fromUTF8 ("No se pudo leer el MIDI: ") + file.getFileName();
        return false;
    }
    mf.convertTimestampTicksToSeconds();
    out.clear();
    for (int t = 0; t < mf.getNumTracks(); ++t)
    {
        juce::MidiMessageSequence seq (*mf.getTrack (t));
        seq.updateMatchedPairs();
        std::map<int, std::pair<double, int>> abiertos; // pedal -> (inicio, valor)
        for (int i = 0; i < seq.getNumEvents(); ++i)
        {
            auto* e = seq.getEventPointer (i);
            const auto& m = e->message;
            if (m.getChannel() == 10) continue;
            if (m.isNoteOn() && e->noteOffObject != nullptr)
                out.push_back ({ m.getTimeStamp(), e->noteOffObject->message.getTimeStamp(), m.getNoteNumber(), m.getVelocity() });
            else if (m.isController() && (m.getControllerNumber() == 64 || m.getControllerNumber() == 67))
            {
                const int cc = m.getControllerNumber(), v = m.getControllerValue();
                if (v >= 64 && abiertos.count (cc) == 0)
                    abiertos[cc] = { m.getTimeStamp(), v };
                else if (v < 64 && abiertos.count (cc) > 0)
                {
                    out.push_back ({ abiertos[cc].first, m.getTimeStamp(), -cc, abiertos[cc].second });
                    abiertos.erase (cc);
                }
            }
        }
    }
    return true;
}

bool arrange (const std::vector<transkun::Note>& input, const Options& o, Result& r, juce::String& error)
{
    Compas compas;
    if (! parseCompas (o.timeSig, compas))
    {
        error = juce::String::fromUTF8 ("No entiendo el compás '") + o.timeSig + "'. Ejemplos: 3/4, 4/4, 6/8.";
        return false;
    }
    bool ok = true;
    juce::String key = parseKey (o.key, ok);
    if (! ok)
    {
        error = juce::String::fromUTF8 ("No entiendo la tonalidad '") + o.key + "'. Ejemplos: Bm, 'Si menor', F#, 'Mib mayor'.";
        return false;
    }
    std::vector<int> divisiones;
    if (o.grid == "auto" || o.grid.isEmpty())
        divisiones = compas.compuesto ? std::vector<int> { 6 } : std::vector<int> { 4, 3 };
    else if (o.grid.getIntValue() > 0)
        divisiones = { o.grid.getIntValue() };
    else
    {
        error = juce::String::fromUTF8 ("La rejilla debe ser un número (2, 3, 4, 6...) o 'auto'");
        return false;
    }

    std::vector<Nota> notas;
    std::vector<Pedal> pedales;
    for (auto& n : input)
    {
        if (n.pitch > 0)
            notas.push_back ({ n.start, n.end, n.pitch, juce::jlimit (1, 127, n.velocity) });
        else
            pedales.push_back ({ -n.pitch, n.start, n.end, juce::jlimit (64, 127, n.velocity) });
    }
    r.raw = escribirCrudo (notas, pedales);
    r.notes = (int) notas.size();
    r.pedals = 0;
    for (auto& p : pedales) r.pedals += p.cc == 64 ? 1 : 0;
    if (notas.size() < 8)
    {
        error = juce::String::fromUTF8 ("Apenas se han detectado notas. ¿Seguro que es una grabación de piano?");
        return false;
    }
    if (key.isEmpty())
        key = detectarTonalidad (notas);
    r.key = key;

    separarManos (notas);
    Vec tCand, sCand;
    double glob = 0.5;
    Vec pulsos = rastrearPulsos (notas, o.bpm, tCand, sCand, glob);
    if (pulsos.size() < 4)
    {
        error = juce::String::fromUTF8 ("No he podido encontrar un pulso. Prueba a indicar el tempo aproximado.");
        return false;
    }
    int d0 = 0;
    pulsos = detectarCompases (pulsos, notas, compas.pulsos, tCand, sCand, d0);
    if (o.pedalLegato)
        extenderConPedal (notas, pedales);
    construirSalidas (notas, pedales, pulsos, d0, compas, divisiones, key, o.title, r);
    return true;
}
} // namespace ss::arrange
