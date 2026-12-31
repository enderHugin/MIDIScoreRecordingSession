// AdditiveEngine.cpp
#include "AdditiveEngine.h"
#include <algorithm>
#include <cmath>
#include <cstring>

namespace ss
{
namespace
{
constexpr int tableSize = 4096;

const float* sineTable()
{
    static float table[tableSize + 1];
    static bool made = false;
    if (! made)
    {
        for (int i = 0; i <= tableSize; ++i)
            table[i] = (float) std::sin (6.283185307179586 * i / tableSize);
        made = true;
    }
    return table;
}

/** 2 elevado a v (de -120 a 120), con un error de menos de una diezmilésima. */
inline float fastExp2 (float v) noexcept
{
    int i = (int) v;
    if ((float) i > v) --i;
    const float f = v - (float) i;
    const float p = 1.0f + f * (0.69314718f + f * (0.24022651f + f * (0.05550411f + f * (0.00961813f + f * 0.00133336f))));
    std::uint32_t bits = (std::uint32_t) (i + 127) << 23;
    float scale;
    std::memcpy (&scale, &bits, sizeof (scale));
    return p * scale;
}

inline float gainOf (float db) noexcept { return db <= -119.0f ? 0.0f : fastExp2 (db * 0.16609640f); }
inline float centsRatio (float cents) noexcept { return fastExp2 (cents * (1.0f / 1200.0f)); }

/** El giro de un oscilador que da «cycles» vueltas por muestra (menos de media). */
inline void rotation (float cycles, float& c, float& s) noexcept
{
    const float* t = sineTable();
    const float pos = cycles * (float) tableSize;
    int i = (int) pos;
    const float f = pos - (float) i;
    i &= tableSize - 1;
    s = t[i] + (t[i + 1] - t[i]) * f;
    const int j = (i + tableSize / 4) & (tableSize - 1);
    c = t[j] + (t[j + 1] - t[j]) * f;
}
} // namespace

AdditiveEngine::AdditiveEngine()
{
    sineTable();
    for (int b = 0; b < B; ++b)
    {
        seedA[b] = 0x9e3779b9u * (std::uint32_t) (b + 1) + 12345u;
        seedB[b] = 0x85ebca6bu * (std::uint32_t) (b + 7) + 54321u;
    }
}

void AdditiveEngine::prepare (double sampleRate, int count)
{
    rate = sampleRate > 0 ? sampleRate : 44100.0;
    voices.clear();
    voices.resize ((size_t) std::clamp (count, 1, maxVoices));
    blockPos = 0;
    echoL.assign ((size_t) (rate * 1.6) + 8, 0.0f);
    echoR.assign (echoL.size(), 0.0f);
    echoPos = echoTail = 0;
    echoLowL = echoLowR = 0.0f;
    std::memset (z, 0, sizeof (z));
    std::memset (bandGain, 0, sizeof (bandGain));
    std::memset (bandStep, 0, sizeof (bandStep));
    noiseRunning = false;
    designBands();
}

void AdditiveEngine::designBands()
{
    const auto& edges = AdditivePatch::bandEdges();
    for (int b = 0; b < B; ++b)
    {
        const double lo = edges[(size_t) b], hi = std::min ((double) edges[(size_t) b + 1], rate * 0.46);
        fb0[b] = fb2[b] = fa1[b] = fa2[b] = bandScale[b] = 0.0f;
        if (hi <= lo * 1.02)
            continue;                                  // (no cabe a esta frecuencia de muestreo)
        const double fc = std::sqrt (lo * hi), q = fc / (hi - lo) * 0.644; // dos etapas: cada una, algo más ancha
        const double w = 6.283185307179586 * fc / rate, alpha = std::sin (w) / (2.0 * q), a0 = 1.0 + alpha;
        const double b0 = alpha / a0, a1 = -2.0 * std::cos (w) / a0, a2 = (1.0 - alpha) / a0;
        fb0[b] = (float) b0;
        fb2[b] = (float) -b0;
        fa1[b] = (float) a1;
        fa2[b] = (float) a2;
        // Cuánto deja pasar de un ruido blanco: para que cada banda salga con el nivel que se pide
        const int steps = 16384;
        double power = 0.0;
        for (int i = 0; i < steps; ++i)
        {
            const double x = 3.141592653589793 * (i + 0.5) / steps, c1 = std::cos (x), c2 = std::cos (2.0 * x);
            const double numerator = 2.0 * b0 * b0 - 2.0 * b0 * b0 * c2;
            const double denominator = 1.0 + a1 * a1 + a2 * a2 + 2.0 * (a1 + a1 * a2) * c1 + 2.0 * a2 * c2;
            const double h = numerator / denominator;
            power += h * h;                             // (dos etapas iguales)
        }
        power = power / steps / 3.0;                    // (el ruido de entrada, entre -1 y 1: varianza 1/3)
        bandScale[b] = power > 0.0 ? (float) (0.7071067811865476 / std::sqrt (power)) : 0.0f;
    }
}

void AdditiveEngine::setPatch (std::shared_ptr<const AdditivePatch> next, bool retouched)
{
    const bool compatible = retouched && patch != nullptr && next != nullptr && patch->numPoints() == next->numPoints()
                         && patch->zones.size() == next->zones.size();
    patch = std::move (next);
    for (auto& v : voices)
    {
        if (! v.active) continue;
        if (compatible && v.patch != nullptr)
        {
            // Sigue sonando, ya con lo retocado
            const int before = v.partials;
            v.patch = patch;
            const auto& p = *patch;
            const auto& za = p.zones[(size_t) v.zoneA];
            const auto& zb = p.zones[(size_t) v.zoneB];
            const int n = std::max (za.numPartials(), zb.numPartials());
            v.partials = std::min (P, (n + 7) & ~7);
            for (int k = 0; k < v.partials; ++k)
            {
                const float ra = k < za.numPartials() ? za.ratios[(size_t) k] : (k < zb.numPartials() ? zb.ratios[(size_t) k] : 1.0f);
                const float rb = k < zb.numPartials() ? zb.ratios[(size_t) k] : ra;
                v.ratio[k] = ra + (rb - ra) * v.mix;
                v.tilt[k] = -p.velocityBright * (1.0f - v.velocity) * std::log2 (std::max (1.0f, v.ratio[k]));
                if (k >= before)
                {
                    v.x[k] = 1.0f;
                    v.y[k] = v.amp[k] = v.step[k] = v.freq[k] = v.s[k] = 0.0f;
                    v.c[k] = 1.0f;
                }
            }
            v.gain = gainOf (p.gainDb) * std::pow (std::max (0.001f, v.velocity), 2.0f * p.velocityLevel);
        }
        else
        {
            v.held = v.pedalHeld = false;
            v.released = true;
        }
    }
}

void AdditiveEngine::startVoice (Voice& v, int note, int velocity)
{
    const auto& p = *patch;
    // La zona de esa tecla; entre dos notas medidas, la mezcla de las dos
    int a = -1, b = -1, nearest = -1;
    float nearestDistance = 1.0e9f;
    for (int i = 0; i < (int) p.zones.size(); ++i)
    {
        const auto& zone = p.zones[(size_t) i];
        const bool inside = note >= zone.low && note <= zone.high;
        const float d = std::abs (zone.root - (float) note) + (inside ? 0.0f : 1000.0f);
        if (d < nearestDistance) { nearestDistance = d; nearest = i; }
        if (! inside) continue;
        if (zone.root <= (float) note && (a < 0 || zone.root > p.zones[(size_t) a].root)) a = i;
        if (zone.root > (float) note && (b < 0 || zone.root < p.zones[(size_t) b].root)) b = i;
    }
    if (nearest < 0 || (p.percussion && nearestDistance >= 1000.0f))
        return;                                         // (en una batería, una tecla sin golpe no suena)
    v.mix = 0.0f;
    if (p.blend && ! p.percussion && a >= 0 && b >= 0)
    {
        v.zoneA = a;
        v.zoneB = b;
        v.mix = ((float) note - p.zones[(size_t) a].root) / (p.zones[(size_t) b].root - p.zones[(size_t) a].root);
    }
    else
        v.zoneA = v.zoneB = nearest;
    const auto& za = p.zones[(size_t) v.zoneA];
    const auto& zb = p.zones[(size_t) v.zoneB];
    const float pitchA = za.root + ((float) note - za.root) * za.track, pitchB = zb.root + ((float) note - zb.root) * zb.track;
    v.pitch = pitchA + (pitchB - pitchA) * v.mix;
    v.patch = patch;
    v.note = note;
    v.velocity = (float) std::clamp (velocity, 1, 127) / 127.0f;
    v.gain = gainOf (p.gainDb) * std::pow (v.velocity, 2.0f * p.velocityLevel);
    v.fade = 1.0f;
    v.time = v.age = 0.0;
    v.held = true;
    v.pedalHeld = v.released = false;
    v.order = ++counter;
    const int n = std::max (za.numPartials(), zb.numPartials());
    v.partials = std::min (P, (n + 7) & ~7);
    for (int k = 0; k < v.partials; ++k)
    {
        const float ra = k < za.numPartials() ? za.ratios[(size_t) k] : (k < zb.numPartials() ? zb.ratios[(size_t) k] : 1.0f);
        const float rb = k < zb.numPartials() ? zb.ratios[(size_t) k] : ra;
        v.ratio[k] = ra + (rb - ra) * v.mix;
        v.tilt[k] = -p.velocityBright * (1.0f - v.velocity) * std::log2 (std::max (1.0f, v.ratio[k]));
        v.x[k] = 1.0f;
        v.c[k] = 1.0f;
        v.y[k] = v.s[k] = v.amp[k] = v.step[k] = v.freq[k] = 0.0f;
    }
    v.active = true;
}

void AdditiveEngine::noteOn (int note, int velocity)
{
    if (velocity <= 0) { noteOff (note); return; }
    if (patch == nullptr || voices.empty()) return;
    if (! patch->oneShot)
        for (auto& v : voices)
            if (v.active && v.note == note && ! v.released)
            {
                v.held = v.pedalHeld = false;
                v.released = true;                      // la misma tecla otra vez: la de antes se apaga
            }
    Voice* pick = nullptr;
    for (auto& v : voices)
        if (! v.active) { pick = &v; break; }
    if (pick == nullptr)
    {
        // Sin voces libres: la que ya se apagaba y menos se oye; si no, la más vieja
        for (auto& v : voices)
            if (v.released && (pick == nullptr || v.fade < pick->fade)) pick = &v;
        if (pick == nullptr)
            for (auto& v : voices)
                if (pick == nullptr || v.order < pick->order) pick = &v;
        pick->active = false;
    }
    startVoice (*pick, note, velocity);
}

void AdditiveEngine::noteOff (int note)
{
    for (auto& v : voices)
        if (v.active && v.note == note && v.held)
        {
            v.held = false;
            if (pedal) v.pedalHeld = true;
            else       v.released = true;
        }
}

void AdditiveEngine::setBend (int value14, int rangeSemitones)
{
    bendCents = (float) (value14 - 8192) / 8192.0f * (float) rangeSemitones * 100.0f;
}

void AdditiveEngine::setPedal (bool down)
{
    pedal = down;
    if (! down)
        for (auto& v : voices)
            if (v.pedalHeld)
            {
                v.pedalHeld = false;
                v.released = true;
            }
}

void AdditiveEngine::setModWheel (int value) { modWheel = (float) std::clamp (value, 0, 127) / 127.0f; }

void AdditiveEngine::silence()
{
    for (auto& v : voices)
        v.active = false;
    std::fill (echoL.begin(), echoL.end(), 0.0f);
    std::fill (echoR.begin(), echoR.end(), 0.0f);
    std::memset (bandGain, 0, sizeof (bandGain));
    std::memset (bandStep, 0, sizeof (bandStep));
    echoTail = 0;
    echoLowL = echoLowR = 0.0f;
}

void AdditiveEngine::releaseAll()
{
    for (auto& v : voices)
        if (v.active)
        {
            v.held = v.pedalHeld = false;
            v.released = true;
        }
}

int AdditiveEngine::activeVoices() const
{
    int n = 0;
    for (auto& v : voices) n += v.active ? 1 : 0;
    return n;
}

//==============================================================================
void AdditiveEngine::control()
{
    const float vibratoHz = patch != nullptr ? patch->vibratoHz : 6.0f, driftHz = patch != nullptr ? patch->driftHz : 0.6f;
    lfoPhase += 6.283185307179586 * vibratoHz * block / rate;
    if (lfoPhase > 6.283185307179586) lfoPhase -= 6.283185307179586;
    if (--driftCountdown <= 0)
    {
        seed = seed * 1664525u + 1013904223u;
        driftTarget = (float) (std::int32_t) seed * (1.0f / 2147483648.0f);
        driftCountdown = std::max (1, (int) (rate / (block * std::max (0.05f, driftHz))));
    }
    drift += (driftTarget - drift) * std::min (1.0f, (float) (block * driftHz * 6.0 / rate));

    float bandPower[B] {};
    bool any = false;
    for (auto& v : voices)
        if (v.active)
        {
            controlVoice (v, bandPower);
            any = any || v.active;
        }
    for (int b = 0; b < B; ++b)
    {
        float target = std::sqrt (bandPower[b]) * bandScale[b];
        if (target < 1.0e-7f)
        {
            target = 0.0f;
            if (std::abs (bandGain[b]) < 1.0e-7f) bandGain[b] = 0.0f;
        }
        bandStep[b] = (target - bandGain[b]) * (1.0f / block);
    }
    if (any && patch != nullptr && patch->echoLevel > 0.0f && patch->echoMs >= 1.0f)
    {
        // Lo que tarda en apagarse el eco después de la última nota
        const double repeats = 1.0 + std::log (1.0e-4) / std::log (std::clamp ((double) patch->echoFeedback, 0.05, 0.95));
        echoTail = (int) (rate * std::min (12.0, patch->echoMs / 1000.0 * repeats));
    }
}

void AdditiveEngine::controlVoice (Voice& v, float* bandPower)
{
    const auto& p = *v.patch;
    const int points = p.numPoints();
    const float* times = p.times.data();
    const bool sustained = p.sustained && ! p.oneShot;
    const double dt = block / rate;
    v.age += dt;
    double t = v.time + dt;
    if (sustained && ! v.released)
        t = std::min (t, (double) times[p.loopPoint]);
    v.time = t;
    if (v.released && ! p.oneShot)
        v.fade *= fastExp2 ((float) (-9.9657843 * dt / p.release));

    // Entre qué dos momentos está; o pasado el último, cuánto
    const float last = times[points - 1];
    int i = points - 1;
    float f = 0.0f, beyond = 0.0f;
    if (t >= last)
        beyond = (float) (t - last);
    else
    {
        i = 0;
        while (i + 2 < points && t >= times[i + 1]) ++i;
        f = (float) ((t - times[i]) / (times[i + 1] - times[i]));
    }
    const bool past = i == points - 1;
    const float lastSpan = points >= 2 ? times[points - 1] - times[points - 2] : 0.0f;
    auto level = [&] (const float* row) noexcept
    {
        if (! past)
            return row[i] + (row[i + 1] - row[i]) * f;
        float value = row[points - 1];
        if (! sustained)                                // sigue apagándose como venía (y al menos 20 dB por segundo)
            value += std::min (-20.0f, lastSpan > 0.0f ? (row[points - 1] - row[points - 2]) / lastSpan : -20.0f) * beyond;
        return std::max (value, -200.0f);
    };
    auto held = [&] (const float* row) noexcept { return past ? row[points - 1] : row[i] + (row[i + 1] - row[i]) * f; };

    const float vibratoAmount = v.age < p.vibratoDelay ? 0.0f
                              : (p.vibratoRise > 0.0f ? std::min (1.0f, (float) (v.age - p.vibratoDelay) / p.vibratoRise) : 1.0f);
    const float lfo = (float) std::sin (lfoPhase);
    const float cents = p.tuneCents + bendCents + (p.vibratoCents * vibratoAmount + modWheel * 50.0f) * lfo + p.driftCents * drift;
    const float base = (float) (440.0 * std::exp2 (((double) v.pitch - 69.0) / 12.0) / rate) * centsRatio (cents);
    const float gain = v.gain * v.fade * gainOf (-p.tremoloDb * 0.5f * (1.0f - lfo) * vibratoAmount);

    const auto& za = p.zones[(size_t) v.zoneA];
    const auto& zb = p.zones[(size_t) v.zoneB];
    const bool two = v.zoneA != v.zoneB;
    const int na = za.numPartials(), nb = zb.numPartials();
    const bool centsA = ! za.cents.empty(), centsB = two && ! zb.cents.empty();
    float peak = 0.0f;
    for (int k = 0; k < v.partials; ++k)
    {
        float db = AdditivePatch::silence, bendOfPartial = 0.0f;
        if (k < na)
        {
            db = level (za.db.data() + k * points);
            if (centsA) bendOfPartial = held (za.cents.data() + k * points);
        }
        if (two)
        {
            const float other = k < nb ? level (zb.db.data() + k * points) : AdditivePatch::silence;
            db += (other - db) * v.mix;
            const float otherBend = centsB && k < nb ? held (zb.cents.data() + k * points) : 0.0f;
            bendOfPartial += (otherBend - bendOfPartial) * v.mix;
        }
        float target = gainOf (db + v.tilt[k]) * gain;
        const float cycles = base * v.ratio[k] * (std::abs (bendOfPartial) > 0.0f ? centsRatio (bendOfPartial) : 1.0f);
        if (cycles >= 0.47f)
            target = 0.0f;
        else if (std::abs (cycles - v.freq[k]) > v.freq[k] * 1.0e-7f)
        {
            v.freq[k] = cycles;
            rotation (cycles, v.c[k], v.s[k]);
        }
        const float norm = 1.5f - 0.5f * (v.x[k] * v.x[k] + v.y[k] * v.y[k]);
        v.x[k] *= norm;
        v.y[k] *= norm;
        if (target < 1.0e-6f)
        {
            target = 0.0f;
            if (std::abs (v.amp[k]) < 1.0e-6f) v.amp[k] = 0.0f;
        }
        v.step[k] = (target - v.amp[k]) * (1.0f / block);
        peak = std::max (peak, std::max (target, std::abs (v.amp[k])));
    }

    const bool noiseA = ! za.noise.empty(), noiseB = two && ! zb.noise.empty();
    if (noiseA || noiseB)
        for (int b = 0; b < B; ++b)
        {
            float db = noiseA ? level (za.noise.data() + b * points) : AdditivePatch::silence;
            if (two)
                db += ((noiseB ? level (zb.noise.data() + b * points) : AdditivePatch::silence) - db) * v.mix;
            const float a = gainOf (db) * gain;
            bandPower[b] += a * a;
            peak = std::max (peak, a);
        }

    if ((v.released && ! p.oneShot && v.fade < 1.0e-5f) || (! sustained && past && peak < 2.0e-6f) || v.age > 120.0)
    {
        v.active = false;
        v.patch.reset();
    }
}

void AdditiveEngine::runVoice (Voice& v, float* out, int count) noexcept
{
    for (int g = 0; g < v.partials; g += 8)
    {
        bool quiet = true;
        for (int j = 0; j < 8; ++j)
            quiet = quiet && std::abs (v.amp[g + j]) <= 0.0f && std::abs (v.step[g + j]) <= 0.0f;
        if (quiet) continue;
        float x[8], y[8], c[8], s[8], a[8], d[8];
        std::memcpy (x, v.x + g, sizeof (x));
        std::memcpy (y, v.y + g, sizeof (y));
        std::memcpy (c, v.c + g, sizeof (c));
        std::memcpy (s, v.s + g, sizeof (s));
        std::memcpy (a, v.amp + g, sizeof (a));
        std::memcpy (d, v.step + g, sizeof (d));
        for (int i = 0; i < count; ++i)
        {
            float t[8];
            for (int j = 0; j < 8; ++j)
            {
                const float nx = x[j] * c[j] - y[j] * s[j];
                y[j] = x[j] * s[j] + y[j] * c[j];
                x[j] = nx;
                t[j] = a[j] * y[j];
                a[j] += d[j];
            }
            out[i] += ((t[0] + t[1]) + (t[2] + t[3])) + ((t[4] + t[5]) + (t[6] + t[7]));
        }
        std::memcpy (v.x + g, x, sizeof (x));
        std::memcpy (v.y + g, y, sizeof (y));
        std::memcpy (v.amp + g, a, sizeof (a));
    }
}

void AdditiveEngine::runNoise (float* left, float* right, int count, bool warmUp) noexcept
{
    const float angle = (patch != nullptr ? patch->stereo : 0.0f) * 1.5707963f;
    const float same = std::cos (angle), other = std::sin (angle);
    for (int i = 0; i < count; ++i)
    {
        float inL[B], inR[B], outL[B], outR[B];
        for (int b = 0; b < B; ++b)
        {
            seedA[b] = seedA[b] * 1664525u + 1013904223u;
            seedB[b] = seedB[b] * 22695477u + 1u;
            const float n1 = (float) (std::int32_t) seedA[b] * (1.0f / 2147483648.0f);
            const float n2 = (float) (std::int32_t) seedB[b] * (1.0f / 2147483648.0f);
            inL[b] = n1;
            inR[b] = n1 * same + n2 * other;
        }
        for (int ch = 0; ch < 2; ++ch)
        {
            const float* in = ch == 0 ? inL : inR;
            float* out = ch == 0 ? outL : outR;
            float* z1 = z[ch][0];
            float* z2 = z[ch][1];
            float* z3 = z[ch][2];
            float* z4 = z[ch][3];
            for (int b = 0; b < B; ++b)
            {
                const float first = fb0[b] * in[b] + z1[b];
                z1[b] = z2[b] - fa1[b] * first;
                z2[b] = fb2[b] * in[b] - fa2[b] * first;
                const float second = fb0[b] * first + z3[b];
                z3[b] = z4[b] - fa1[b] * second;
                z4[b] = fb2[b] * first - fa2[b] * second;
                out[b] = second;
            }
        }
        if (warmUp) continue;
        float sumL = 0.0f, sumR = 0.0f;
        for (int b = 0; b < B; ++b)
        {
            sumL += outL[b] * bandGain[b];
            sumR += outR[b] * bandGain[b];
            bandGain[b] += bandStep[b];
        }
        left[i] += sumL;
        right[i] += sumR;
    }
}

void AdditiveEngine::runEcho (float* left, float* right, int count) noexcept
{
    const int size = (int) echoL.size();
    const float ms = patch != nullptr ? patch->echoMs : 0.0f, level = patch != nullptr ? patch->echoLevel : 0.0f;
    const float feedback = patch != nullptr ? patch->echoFeedback : 0.0f, tone = patch != nullptr ? patch->echoTone : 0.5f;
    const int delay = std::clamp ((int) (ms * rate / 1000.0), 1, size - 1);
    const float coef = 1.0f - (float) std::exp (-6.283185307179586 * std::min (rate * 0.45, 800.0 * std::exp2 (tone * 4.5)) / rate);
    for (int i = 0; i < count; ++i)
    {
        int r = echoPos - delay;
        if (r < 0) r += size;
        const float dl = echoL[(size_t) r], dr = echoR[(size_t) r];
        echoLowL += coef * (dl - echoLowL);
        echoLowR += coef * (dr - echoLowR);
        if (std::abs (echoLowL) < 1.0e-20f) echoLowL = 0.0f;
        if (std::abs (echoLowR) < 1.0e-20f) echoLowR = 0.0f;
        echoL[(size_t) echoPos] = left[i] + echoLowL * feedback;
        echoR[(size_t) echoPos] = right[i] + echoLowR * feedback;
        left[i] += dl * level;
        right[i] += dr * level;
        if (++echoPos >= size) echoPos = 0;
    }
}

bool AdditiveEngine::render (float* left, float* right, int numSamples)
{
    bool any = false;
    int pos = 0;
    while (pos < numSamples)
    {
        if (blockPos == 0)
            control();
        const int count = std::min (block - blockPos, numSamples - pos);
        bool sounding = false;
        std::memset (mono, 0, sizeof (float) * (size_t) count);
        for (auto& v : voices)
            if (v.active)
            {
                runVoice (v, mono, count);
                sounding = true;
            }
        std::memcpy (noiseL, mono, sizeof (float) * (size_t) count);
        std::memcpy (noiseR, mono, sizeof (float) * (size_t) count);
        bool noise = false;
        for (int b = 0; b < B; ++b)
            noise = noise || std::abs (bandGain[b]) > 0.0f || std::abs (bandStep[b]) > 0.0f;
        if (noise)
        {
            if (! noiseRunning)
            {
                float unused[1];
                runNoise (unused, unused, 384, true);  // que los filtros de abajo ya estén en marcha
                noiseRunning = true;
            }
            runNoise (noiseL, noiseR, count, false);
            sounding = true;
        }
        else
            noiseRunning = false;
        const bool echo = patch != nullptr && patch->echoLevel > 0.0f && patch->echoMs >= 1.0f && (sounding || echoTail > 0);
        if (echo)
        {
            runEcho (noiseL, noiseR, count);
            if (! sounding) echoTail -= count;
        }
        if (sounding || echo)
        {
            for (int i = 0; i < count; ++i)
            {
                left[pos + i] += noiseL[i];
                right[pos + i] += noiseR[i];
            }
            any = true;
        }
        blockPos = (blockPos + count) % block;
        pos += count;
    }
    return any;
}
} // namespace ss
