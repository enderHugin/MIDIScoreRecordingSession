// AdditivePatch.cpp
#include "AdditivePatch.h"
#include <cmath>

namespace ss
{
namespace
{
juce::var numbers (const float* v, int n, int decimals)
{
    juce::Array<juce::var> a;
    a.ensureStorageAllocated (n);
    const double k = std::pow (10.0, decimals);
    for (int i = 0; i < n; ++i)
        a.add (std::round ((double) v[i] * k) / k);
    return a;
}

void readNumbers (const juce::var& v, std::vector<float>& out, int limit)
{
    out.clear();
    if (auto* a = v.getArray())
        for (int i = 0; i < juce::jmin (limit, a->size()); ++i)
            out.push_back ((float) (double) a->getReference (i));
}

float num (const juce::var& o, const char* key, float fallback)
{
    const auto& v = o[juce::Identifier (key)];
    return v.isVoid() ? fallback : (float) (double) v;
}

bool flag (const juce::var& o, const char* key, bool fallback)
{
    const auto& v = o[juce::Identifier (key)];
    return v.isVoid() ? fallback : (bool) v;
}

float finite (float v, float lo, float hi, float fallback)
{
    return std::isfinite (v) ? juce::jlimit (lo, hi, v) : fallback;
}
} // namespace

const std::array<float, AdditivePatch::numBands + 1>& AdditivePatch::bandEdges()
{
    // Repartidas como oye el oído (más finas abajo): de 60 Hz a 16 kHz
    static const auto edges = []
    {
        std::array<float, numBands + 1> e {};
        auto toErb = [] (double f) { return 21.4 * std::log10 (1.0 + 0.00437 * f); };
        auto toHz = [] (double b) { return (std::pow (10.0, b / 21.4) - 1.0) / 0.00437; };
        const double lo = toErb (60.0), hi = toErb (16000.0);
        for (int i = 0; i <= numBands; ++i)
            e[(size_t) i] = (float) toHz (lo + (hi - lo) * i / numBands);
        return e;
    }();
    return edges;
}

void AdditivePatch::clamp()
{
    gainDb = finite (gainDb, -60.0f, 24.0f, 0.0f);
    tuneCents = finite (tuneCents, -1200.0f, 1200.0f, 0.0f);
    release = finite (release, 0.005f, 20.0f, 0.12f);
    vibratoCents = finite (vibratoCents, 0.0f, 200.0f, 0.0f);
    vibratoHz = finite (vibratoHz, 0.1f, 20.0f, 6.0f);
    vibratoDelay = finite (vibratoDelay, 0.0f, 5.0f, 0.0f);
    vibratoRise = finite (vibratoRise, 0.0f, 5.0f, 0.15f);
    tremoloDb = finite (tremoloDb, 0.0f, 24.0f, 0.0f);
    driftCents = finite (driftCents, 0.0f, 100.0f, 0.0f);
    driftHz = finite (driftHz, 0.05f, 10.0f, 0.6f);
    velocityLevel = finite (velocityLevel, 0.0f, 1.0f, 0.6f);
    velocityBright = finite (velocityBright, 0.0f, 24.0f, 0.0f);
    stereo = finite (stereo, 0.0f, 1.0f, 0.2f);
    echoMs = finite (echoMs, 0.0f, 1500.0f, 0.0f);
    echoFeedback = finite (echoFeedback, 0.0f, 0.9f, 0.35f);
    echoLevel = finite (echoLevel, 0.0f, 1.0f, 0.0f);
    echoTone = finite (echoTone, 0.0f, 1.0f, 0.5f);

    if (times.empty())
        times = { 0.0f };
    if ((int) times.size() > maxPoints)
        times.resize ((size_t) maxPoints);
    for (size_t i = 0; i < times.size(); ++i)
    {
        times[i] = finite (times[i], 0.0f, 60.0f, 0.0f);
        if (i > 0 && times[i] < times[i - 1] + 0.0005f)
            times[i] = times[i - 1] + 0.0005f;
    }
    const int points = numPoints();
    loopPoint = juce::jlimit (0, points - 1, loopPoint);
    if (zones.empty())
        zones.emplace_back();
    if ((int) zones.size() > maxZones)
        zones.resize ((size_t) maxZones);
    for (auto& z : zones)
    {
        z.root = finite (z.root, 0.0f, 127.0f, 60.0f);
        z.low = juce::jlimit (0, 127, z.low);
        z.high = juce::jlimit (z.low, 127, z.high);
        z.track = finite (z.track, 0.0f, 1.0f, 1.0f);
        if ((int) z.ratios.size() > maxPartials)
            z.ratios.resize ((size_t) maxPartials);
        for (auto& r : z.ratios)
            r = finite (r, 0.01f, 400.0f, 1.0f);
        const size_t n = z.ratios.size() * (size_t) points;
        z.db.resize (n, silence);
        for (auto& d : z.db)
            d = finite (d, silence, 12.0f, silence);
        if (! z.cents.empty())
        {
            z.cents.resize (n, 0.0f);
            for (auto& c : z.cents)
                c = finite (c, -4800.0f, 4800.0f, 0.0f);
        }
        if (! z.noise.empty())
        {
            z.noise.resize ((size_t) (numBands * points), silence);
            for (auto& d : z.noise)
                d = finite (d, silence, 12.0f, silence);
        }
    }
}

bool AdditivePatch::operator== (const AdditivePatch& o) const
{
    return name == o.name && category == o.category && sameSound (o);
}

bool AdditivePatch::sameSound (const AdditivePatch& o) const
{
    const float mine[] = { gainDb, tuneCents, release, vibratoCents, vibratoHz, vibratoDelay, vibratoRise, tremoloDb, driftCents, driftHz,
                           velocityLevel, velocityBright, stereo, echoMs, echoFeedback, echoLevel, echoTone };
    const float theirs[] = { o.gainDb, o.tuneCents, o.release, o.vibratoCents, o.vibratoHz, o.vibratoDelay, o.vibratoRise, o.tremoloDb,
                             o.driftCents, o.driftHz, o.velocityLevel, o.velocityBright, o.stereo, o.echoMs, o.echoFeedback, o.echoLevel, o.echoTone };
    return std::equal (std::begin (mine), std::end (mine), std::begin (theirs)) && sustained == o.sustained && oneShot == o.oneShot
        && blend == o.blend && percussion == o.percussion && loopPoint == o.loopPoint && times == o.times && zones == o.zones;
}

juce::var AdditivePatch::toVar() const
{
    auto* o = new juce::DynamicObject();
    o->setProperty ("formato", "msrs-aditivo");
    o->setProperty ("version", 1);
    o->setProperty ("nombre", name);
    if (category.isNotEmpty()) o->setProperty ("categoria", category);
    o->setProperty ("nivel", gainDb);
    o->setProperty ("afinacion", tuneCents);
    o->setProperty ("sostenido", sustained);
    o->setProperty ("sosten", loopPoint);
    o->setProperty ("suelta", release);
    o->setProperty ("noAtiendeSuelta", oneShot);
    o->setProperty ("fundirZonas", blend);
    o->setProperty ("percusion", percussion);
    {
        auto* v = new juce::DynamicObject();
        v->setProperty ("cents", vibratoCents);
        v->setProperty ("hz", vibratoHz);
        v->setProperty ("retardo", vibratoDelay);
        v->setProperty ("subida", vibratoRise);
        v->setProperty ("tremolo", tremoloDb);
        o->setProperty ("vibrato", juce::var (v));
    }
    {
        auto* v = new juce::DynamicObject();
        v->setProperty ("cents", driftCents);
        v->setProperty ("hz", driftHz);
        o->setProperty ("deriva", juce::var (v));
    }
    {
        auto* v = new juce::DynamicObject();
        v->setProperty ("nivel", velocityLevel);
        v->setProperty ("brillo", velocityBright);
        o->setProperty ("fuerza", juce::var (v));
    }
    o->setProperty ("estereo", stereo);
    {
        auto* v = new juce::DynamicObject();
        v->setProperty ("ms", echoMs);
        v->setProperty ("realimentacion", echoFeedback);
        v->setProperty ("nivel", echoLevel);
        v->setProperty ("tono", echoTone);
        o->setProperty ("eco", juce::var (v));
    }
    o->setProperty ("momentos", numbers (times.data(), (int) times.size(), 4));
    juce::Array<juce::var> zs;
    const int points = numPoints();
    for (auto& z : zones)
    {
        auto* zo = new juce::DynamicObject();
        if (z.name.isNotEmpty()) zo->setProperty ("nombre", z.name);
        zo->setProperty ("nota", z.root);
        zo->setProperty ("desde", z.low);
        zo->setProperty ("hasta", z.high);
        zo->setProperty ("sigue", z.track);
        juce::Array<juce::var> ps;
        for (int p = 0; p < z.numPartials(); ++p)
        {
            auto* po = new juce::DynamicObject();
            po->setProperty ("veces", std::round ((double) z.ratios[(size_t) p] * 10000.0) / 10000.0);
            po->setProperty ("db", numbers (z.db.data() + p * points, points, 1));
            if (! z.cents.empty())
            {
                const float* c = z.cents.data() + p * points;
                if (std::any_of (c, c + points, [] (float v) { return std::abs (v) > 0.0f; }))
                    po->setProperty ("cents", numbers (c, points, 1));
            }
            ps.add (juce::var (po));
        }
        zo->setProperty ("parciales", ps);
        if (! z.noise.empty())
        {
            juce::Array<juce::var> bands;
            for (int b = 0; b < numBands; ++b)
                bands.add (numbers (z.noise.data() + b * points, points, 1));
            zo->setProperty ("ruido", bands);
        }
        zs.add (juce::var (zo));
    }
    o->setProperty ("zonas", zs);
    return juce::var (o);
}

bool AdditivePatch::fromVar (const juce::var& v, AdditivePatch& p)
{
    if (! v.isObject() || v["formato"].toString() != "msrs-aditivo" || ! v["zonas"].isArray())
        return false;
    p = AdditivePatch();
    p.name = v["nombre"].toString();
    p.category = v["categoria"].toString();
    p.gainDb = num (v, "nivel", 0.0f);
    p.tuneCents = num (v, "afinacion", 0.0f);
    p.sustained = flag (v, "sostenido", true);
    p.loopPoint = (int) num (v, "sosten", 0.0f);
    p.release = num (v, "suelta", 0.12f);
    p.oneShot = flag (v, "noAtiendeSuelta", false);
    p.blend = flag (v, "fundirZonas", true);
    p.percussion = flag (v, "percusion", false);
    const auto vib = v["vibrato"], drift = v["deriva"], vel = v["fuerza"], echo = v["eco"];
    p.vibratoCents = num (vib, "cents", 0.0f);
    p.vibratoHz = num (vib, "hz", 6.0f);
    p.vibratoDelay = num (vib, "retardo", 0.0f);
    p.vibratoRise = num (vib, "subida", 0.15f);
    p.tremoloDb = num (vib, "tremolo", 0.0f);
    p.driftCents = num (drift, "cents", 0.0f);
    p.driftHz = num (drift, "hz", 0.6f);
    p.velocityLevel = num (vel, "nivel", 0.6f);
    p.velocityBright = num (vel, "brillo", 0.0f);
    p.stereo = num (v, "estereo", 0.2f);
    p.echoMs = num (echo, "ms", 0.0f);
    p.echoFeedback = num (echo, "realimentacion", 0.35f);
    p.echoLevel = num (echo, "nivel", 0.0f);
    p.echoTone = num (echo, "tono", 0.5f);
    readNumbers (v["momentos"], p.times, maxPoints);
    if (p.times.empty())
        p.times = { 0.0f };
    const int points = p.numPoints();
    p.zones.clear();
    for (auto& zv : *v["zonas"].getArray())
    {
        if ((int) p.zones.size() >= maxZones) break;
        Zone z;
        z.name = zv["nombre"].toString();
        z.root = num (zv, "nota", 60.0f);
        z.low = (int) num (zv, "desde", 0.0f);
        z.high = (int) num (zv, "hasta", 127.0f);
        z.track = num (zv, "sigue", 1.0f);
        bool anyCents = false;
        std::vector<std::vector<float>> centsRows;
        if (auto* ps = zv["parciales"].getArray())
            for (auto& pv : *ps)
            {
                if (z.numPartials() >= maxPartials) break;
                z.ratios.push_back (num (pv, "veces", 1.0f));
                std::vector<float> row;
                readNumbers (pv["db"], row, points);
                row.resize ((size_t) points, row.empty() ? silence : row.back());
                z.db.insert (z.db.end(), row.begin(), row.end());
                readNumbers (pv["cents"], row, points);
                anyCents = anyCents || ! row.empty();
                row.resize ((size_t) points, row.empty() ? 0.0f : row.back());
                centsRows.push_back (row);
            }
        if (anyCents)
            for (auto& row : centsRows)
                z.cents.insert (z.cents.end(), row.begin(), row.end());
        if (auto* bands = zv["ruido"].getArray())
        {
            for (int b = 0; b < numBands; ++b)
            {
                std::vector<float> row;
                if (b < bands->size())
                    readNumbers (bands->getReference (b), row, points);
                row.resize ((size_t) points, row.empty() ? silence : row.back());
                z.noise.insert (z.noise.end(), row.begin(), row.end());
            }
        }
        p.zones.push_back (std::move (z));
    }
    p.clamp();
    return true;
}

juce::String AdditivePatch::toJson() const
{
    return juce::JSON::toString (toVar(), true);
}

int AdditivePatch::readAll (const juce::String& json, std::vector<AdditivePatch>& out, juce::String& bankName)
{
    const auto v = juce::JSON::parse (json);
    int count = 0;
    AdditivePatch p;
    if (auto* list = v["sonidos"].getArray())
    {
        bankName = v["nombre"].toString();
        for (auto& s : *list)
            if (fromVar (s, p))
            {
                out.push_back (p);
                ++count;
            }
    }
    else if (fromVar (v, p))
    {
        out.push_back (p);
        ++count;
    }
    return count;
}

juce::String AdditivePatch::bankToJson (const juce::String& bankName, const std::vector<AdditivePatch>& list)
{
    auto* o = new juce::DynamicObject();
    o->setProperty ("formato", "msrs-aditivo-banco");
    o->setProperty ("version", 1);
    o->setProperty ("nombre", bankName);
    juce::Array<juce::var> a;
    for (auto& p : list)
        a.add (p.toVar());
    o->setProperty ("sonidos", a);
    return juce::JSON::toString (juce::var (o), true);
}

//==============================================================================
void AdditivePatch::addPartial (Zone& z, float ratio, float level) const
{
    if (z.numPartials() >= maxPartials) return;
    const size_t points = (size_t) numPoints();
    // En su sitio, por orden de frecuencia
    size_t at = 0;
    while (at < z.ratios.size() && z.ratios[at] <= ratio) ++at;
    z.ratios.insert (z.ratios.begin() + (std::ptrdiff_t) at, ratio);
    z.db.insert (z.db.begin() + (std::ptrdiff_t) (at * points), points, level);
    if (! z.cents.empty())
        z.cents.insert (z.cents.begin() + (std::ptrdiff_t) (at * points), points, 0.0f);
}

void AdditivePatch::removePartial (Zone& z, int partial) const
{
    if (partial < 0 || partial >= z.numPartials()) return;
    const auto points = (std::ptrdiff_t) numPoints();
    z.ratios.erase (z.ratios.begin() + partial);
    z.db.erase (z.db.begin() + partial * points, z.db.begin() + (partial + 1) * points);
    if (! z.cents.empty())
        z.cents.erase (z.cents.begin() + partial * points, z.cents.begin() + (partial + 1) * points);
}

int AdditivePatch::addPoint (float seconds)
{
    const int points = numPoints();
    if (points >= maxPoints) return -1;
    int at = 0;
    while (at < points && times[(size_t) at] <= seconds) ++at;
    // Lo que valdría ahí cada dato, entre sus vecinos
    const int a = juce::jmax (0, at - 1), b = juce::jmin (points - 1, at);
    const float span = times[(size_t) b] - times[(size_t) a];
    const float f = span > 0.0f ? juce::jlimit (0.0f, 1.0f, (seconds - times[(size_t) a]) / span) : 0.0f;
    auto widen = [&] (std::vector<float>& table, int rows)
    {
        if (table.empty()) return;
        std::vector<float> next;
        next.reserve (table.size() + (size_t) rows);
        for (int r = 0; r < rows; ++r)
        {
            const float* row = table.data() + r * points;
            next.insert (next.end(), row, row + at);
            next.push_back (row[a] + (row[b] - row[a]) * f);
            next.insert (next.end(), row + at, row + points);
        }
        table = std::move (next);
    };
    for (auto& z : zones)
    {
        widen (z.db, z.numPartials());
        widen (z.cents, z.numPartials());
        widen (z.noise, numBands);
    }
    times.insert (times.begin() + at, seconds);
    if (loopPoint >= at) ++loopPoint;
    return at;
}

void AdditivePatch::removePoint (int point)
{
    const int points = numPoints();
    if (points <= 1 || point < 0 || point >= points) return;
    auto narrow = [&] (std::vector<float>& table, int rows)
    {
        if (table.empty()) return;
        std::vector<float> next;
        next.reserve (table.size());
        for (int r = 0; r < rows; ++r)
            for (int i = 0; i < points; ++i)
                if (i != point) next.push_back (table[(size_t) (r * points + i)]);
        table = std::move (next);
    };
    for (auto& z : zones)
    {
        narrow (z.db, z.numPartials());
        narrow (z.cents, z.numPartials());
        narrow (z.noise, numBands);
    }
    times.erase (times.begin() + point);
    if (loopPoint > point || loopPoint >= numPoints()) loopPoint = juce::jmax (0, loopPoint - 1);
}

void AdditivePatch::ensureNoise (Zone& z) const
{
    if (z.noise.empty())
        z.noise.assign ((size_t) (numBands * numPoints()), silence);
}

void AdditivePatch::ensureCents (Zone& z) const
{
    if (z.cents.empty())
        z.cents.assign (z.ratios.size() * (size_t) numPoints(), 0.0f);
}

//==============================================================================
std::vector<AdditivePatch> AdditivePatch::starters()
{
    std::vector<AdditivePatch> list;
    {
        // Sierra suave: cada armónico, 6 dB por octava menos, y los altos algo más
        AdditivePatch p;
        p.name = juce::String::fromUTF8 ("Sierra suave");
        p.times = { 0.0f, 0.02f, 0.3f };
        p.loopPoint = 2;
        p.sustained = true;
        p.release = 0.15f;
        Zone z;
        for (int k = 1; k <= 32; ++k)
        {
            const float level = -14.0f - 20.0f * std::log10 ((float) k) - 0.15f * (float) k;
            z.ratios.push_back ((float) k);
            z.db.insert (z.db.end(), { level - 30.0f, level + 1.0f, level });
        }
        p.zones.push_back (z);
        p.clamp();
        list.push_back (p);
    }
    {
        // Campana: parciales que no son múltiplos, cada uno con su manera de apagarse
        AdditivePatch p;
        p.name = "Campana";
        p.sustained = false;
        p.oneShot = true;
        p.release = 0.6f;
        p.times = { 0.0f, 0.004f, 0.08f, 0.5f, 2.0f, 5.0f };
        const float ratios[] = { 0.5f, 1.0f, 1.19f, 1.5f, 2.0f, 2.51f, 2.66f, 3.01f, 4.1f, 5.43f, 6.8f };
        const float levels[] = { -22, -14, -20, -24, -16, -24, -28, -22, -26, -30, -34 };
        Zone z;
        z.root = 72.0f;
        for (int k = 0; k < 11; ++k)
        {
            const float decay = 6.0f + 5.0f * ratios[k];   // dB por segundo: los altos, antes
            z.ratios.push_back (ratios[k]);
            for (float t : p.times)
                z.db.push_back (t <= 0.0f ? levels[k] - 12.0f : juce::jmax (silence, levels[k] - decay * t));
        }
        p.zones.push_back (z);
        p.clamp();
        list.push_back (p);
    }
    {
        // Un golpe de ruido: solo bandas
        AdditivePatch p;
        p.name = "Golpe de ruido";
        p.sustained = false;
        p.oneShot = true;
        p.percussion = true;
        p.velocityLevel = 0.8f;
        p.times = { 0.0f, 0.002f, 0.03f, 0.1f, 0.25f };
        Zone z;
        z.track = 0.0f;
        z.noise.assign ((size_t) (numBands * p.numPoints()), silence);
        for (int b = 8; b < numBands; ++b)
        {
            const float top = -26.0f + (float) (b - 8) * 0.3f;
            const float fall[] = { -6.0f, 0.0f, -8.0f, -24.0f, -60.0f };
            for (int i = 0; i < 5; ++i)
                z.noise[(size_t) (b * p.numPoints() + i)] = top + fall[i];
        }
        p.zones.push_back (z);
        p.clamp();
        list.push_back (p);
    }
    return list;
}
} // namespace ss
