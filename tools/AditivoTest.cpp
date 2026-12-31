// AditivoTest.cpp
// Prueba del instrumento aditivo, sin abrir ventanas.
//   AditivoTest                                  sus comprobaciones («TODO BIEN» o «FALLO»)
//   AditivoTest toca banco.aditivo "Sonido" salida.wav frecuencia nota:fuerza:inicio:duracion ...
//   AditivoTest lista banco.aditivo
#include <juce_audio_formats/juce_audio_formats.h>
#include <iostream>
#include "audio/AdditiveEngine.h"

using ss::AdditivePatch;

namespace
{
struct Note { int note, velocity; double start, length; };

/** Lo que suena con esas notas: izquierda y derecha. */
std::array<std::vector<float>, 2> play (const AdditivePatch& patch, const std::vector<Note>& notes, double rate, double seconds, int voices = 24,
                                        int* voicesAtEnd = nullptr)
{
    ss::AdditiveEngine engine;
    engine.prepare (rate, voices);
    engine.setPatch (std::make_shared<const AdditivePatch> (patch), false);
    struct Event { int sample, note, velocity; };
    std::vector<Event> events;
    for (auto& n : notes)
    {
        events.push_back ({ (int) (n.start * rate), n.note, n.velocity });
        events.push_back ({ (int) ((n.start + n.length) * rate), n.note, 0 });
    }
    std::stable_sort (events.begin(), events.end(), [] (const Event& a, const Event& b) { return a.sample < b.sample; });
    const int total = (int) (seconds * rate);
    std::array<std::vector<float>, 2> out { std::vector<float> ((size_t) total, 0.0f), std::vector<float> ((size_t) total, 0.0f) };
    int pos = 0;
    size_t next = 0;
    while (pos < total)
    {
        while (next < events.size() && events[next].sample <= pos)
        {
            if (events[next].velocity > 0) engine.noteOn (events[next].note, events[next].velocity);
            else                           engine.noteOff (events[next].note);
            ++next;
        }
        const int until = juce::jmin (total, next < events.size() ? juce::jmax (pos + 1, events[next].sample) : total, pos + 512);
        engine.render (out[0].data() + pos, out[1].data() + pos, until - pos);
        pos = until;
    }
    if (voicesAtEnd != nullptr) *voicesAtEnd = engine.activeVoices();
    return out;
}

float rms (const std::vector<float>& v, int from, int to)
{
    double sum = 0.0;
    for (int i = from; i < to; ++i) sum += (double) v[(size_t) i] * v[(size_t) i];
    return (float) std::sqrt (sum / juce::jmax (1, to - from));
}

float peak (const std::vector<float>& v, int from, int to)
{
    float p = 0.0f;
    for (int i = from; i < to; ++i) p = juce::jmax (p, std::abs (v[(size_t) i]));
    return p;
}

bool allFinite (const std::vector<float>& v)
{
    for (float x : v) if (! std::isfinite (x)) return false;
    return true;
}

AdditivePatch onePartial (float db)
{
    AdditivePatch p;
    p.name = "prueba";
    p.times = { 0.0f, 0.01f };
    p.loopPoint = 1;
    p.sustained = true;
    p.velocityLevel = 0.0f;
    p.stereo = 0.0f;
    AdditivePatch::Zone z;
    z.root = 69.0f;
    z.ratios = { 1.0f };
    z.db = { db, db };
    p.zones = { z };
    p.clamp();
    return p;
}

int failures = 0;
void check (bool ok, const juce::String& what)
{
    if (! ok) ++failures;
    std::cout << (ok ? "  bien   " : "  FALLO  ") << what << std::endl;
}

int selfTest()
{
    const double rate = 48000.0;
    // 1. Un solo parcial a 0 dB: 440 Hz justos y amplitud 1
    {
        const auto out = play (onePartial (0.0f), { { 69, 127, 0.0, 1.5 } }, rate, 2.0);
        int crossings = 0;
        const int a = (int) (0.2 * rate), b = (int) (1.2 * rate);
        for (int i = a; i < b; ++i)
            if (out[0][(size_t) i - 1] < 0.0f && out[0][(size_t) i] >= 0.0f) ++crossings;
        const float amplitude = peak (out[0], a, b);
        check (std::abs (crossings - 440) <= 1, "un parcial: " + juce::String (crossings) + " ciclos en un segundo (440)");
        check (std::abs (amplitude - 1.0f) < 0.01f, "un parcial a 0 dB: amplitud " + juce::String (amplitude, 4));
        check (rms (out[0], (int) (1.9 * rate), (int) (2.0 * rate)) < 1.0e-4f, "se apaga al soltar");
        check (allFinite (out[0]) && allFinite (out[1]), "sin valores imposibles");
    }
    // 2. El ruido de cada banda sale con el nivel que se pide (como un parcial de ese nivel)
    for (int band : { 1, 6, 12, 18, 22 })
    {
        auto p = onePartial (AdditivePatch::silence);
        p.zones[0].noise.assign ((size_t) (AdditivePatch::numBands * p.numPoints()), AdditivePatch::silence);
        for (int i = 0; i < p.numPoints(); ++i)
            p.zones[0].noise[(size_t) (band * p.numPoints() + i)] = -20.0f;
        const auto out = play (p, { { 69, 127, 0.0, 4.5 } }, rate, 5.0);
        const float level = 20.0f * std::log10 (rms (out[0], (int) (0.5 * rate), (int) (4.4 * rate)) * 1.41421356f);
        check (std::abs (level + 20.0f) < 1.2f, "ruido de la banda " + juce::String (band) + " a -20 dB: sale a " + juce::String (level, 1));
    }
    // 3. Lo que se guarda es lo que se lee
    for (auto& s : AdditivePatch::starters())
    {
        std::vector<AdditivePatch> one, two;
        juce::String name;
        AdditivePatch::readAll (s.toJson(), one, name);
        const bool read = one.size() == 1;
        if (read) AdditivePatch::readAll (one[0].toJson(), two, name);
        check (read && two.size() == 1 && one[0] == two[0], juce::String::fromUTF8 ("guardar y leer «") + s.name + juce::String::fromUTF8 ("»"));
        int left = -1;
        const auto out = play (s, { { 60, 100, 0.0, 0.5 }, { 67, 100, 0.2, 0.5 } }, rate, 14.0, 24, &left);
        check (peak (out[0], 0, (int) rate) > 0.01f && peak (out[0], 0, (int) out[0].size()) < 1.0f && allFinite (out[0]),
               juce::String::fromUTF8 ("«") + s.name + juce::String::fromUTF8 ("» suena, sin pasarse"));
        check (left == 0, juce::String::fromUTF8 ("«") + s.name + juce::String::fromUTF8 ("» termina (voces al final: ") + juce::String (left) + ")");
    }
    // 4. Banco entero: guardar y leer
    {
        std::vector<AdditivePatch> back;
        juce::String name;
        const int n = AdditivePatch::readAll (AdditivePatch::bankToJson ("Banco", AdditivePatch::starters()), back, name);
        check (n == (int) AdditivePatch::starters().size() && name == "Banco", "un banco entero");
    }
    // 5. Entre dos zonas, la mezcla
    {
        auto p = onePartial (-20.0f);
        p.zones[0].root = 60.0f;
        p.zones[0].low = 0;
        p.zones[0].high = 72;
        auto second = p.zones[0];
        second.root = 72.0f;
        second.low = 60;
        second.high = 127;
        second.db = { -40.0f, -40.0f };
        p.zones.push_back (second);
        p.clamp();
        const auto out = play (p, { { 66, 127, 0.0, 1.0 } }, rate, 1.2);
        const float level = 20.0f * std::log10 (peak (out[0], (int) (0.3 * rate), (int) (0.9 * rate)));
        check (std::abs (level + 30.0f) < 0.3f, "entre dos zonas (-20 y -40 dB): " + juce::String (level, 1) + " dB");
    }
    // 6. Batería: la tecla sin golpe no suena; el golpe no atiende a la suelta
    {
        auto p = AdditivePatch::starters().back();
        p.zones[0].low = p.zones[0].high = 38;
        p.zones[0].root = 38.0f;
        const auto none = play (p, { { 40, 127, 0.0, 0.2 } }, rate, 0.5);
        const auto hit = play (p, { { 38, 127, 0.0, 0.01 } }, rate, 0.5);
        check (peak (none[0], 0, (int) none[0].size()) <= 0.0f, juce::String::fromUTF8 ("batería: tecla sin golpe, callada"));
        check (rms (hit[0], (int) (0.03 * rate), (int) (0.08 * rate)) > 0.003f, juce::String::fromUTF8 ("batería: el golpe sigue aunque se suelte la tecla"));
    }
    // 7. Más notas que voces, pedal, y momentos que se añaden y se quitan
    {
        auto p = AdditivePatch::starters().front();
        std::vector<Note> many;
        for (int i = 0; i < 60; ++i) many.push_back ({ 36 + i, 100, i * 0.01, 2.0 });
        int left = -1;
        const auto out = play (p, many, rate, 6.0, 8, &left);
        check (allFinite (out[0]) && left == 0, juce::String::fromUTF8 ("más notas que voces"));
        const int before = p.numPoints();
        const int at = p.addPoint (0.1f);
        check (at == 2 && p.numPoints() == before + 1 && (int) p.zones[0].db.size() == p.zones[0].numPartials() * p.numPoints(),
               juce::String::fromUTF8 ("añadir un momento"));
        const float between = p.dbAt (p.zones[0], 0, at);
        check (between < p.dbAt (p.zones[0], 0, 1) && between > p.dbAt (p.zones[0], 0, 3), "el momento nuevo, entre sus vecinos");
        p.removePoint (at);
        auto again = p;
        again.clamp();
        check (p.numPoints() == before && again == p, "quitar un momento");
    }
    // 8. Eco: sigue después de la nota, y acaba
    {
        auto p = AdditivePatch::starters().back();
        p.echoMs = 200.0f;
        p.echoLevel = 0.5f;
        p.echoFeedback = 0.4f;
        const auto out = play (p, { { 60, 127, 0.0, 0.05 } }, rate, 6.0);
        check (rms (out[0], (int) (0.45 * rate), (int) (0.55 * rate)) > 1.0e-4f, juce::String::fromUTF8 ("eco: la repetición"));
        check (peak (out[0], (int) (5.5 * rate), (int) (6.0 * rate)) < 1.0e-5f, "eco: acaba");
    }
    // 9. El vibrato mueve el tono lo que se pide
    {
        auto p = onePartial (-6.0f);
        p.vibratoCents = 50.0f;
        p.vibratoHz = 5.0f;
        p.vibratoRise = 0.0f;
        const auto out = play (p, { { 69, 127, 0.0, 2.0 } }, rate, 2.0);
        // el periodo más corto y el más largo entre cruces
        double shortest = 1.0e9, longest = 0.0, last = -1.0;
        for (int i = (int) (0.3 * rate); i < (int) (1.8 * rate); ++i)
            if (out[0][(size_t) i - 1] < 0.0f && out[0][(size_t) i] >= 0.0f)
            {
                const double t = (i - 1) + out[0][(size_t) i - 1] / (out[0][(size_t) i - 1] - out[0][(size_t) i]);
                if (last >= 0.0) { shortest = juce::jmin (shortest, t - last); longest = juce::jmax (longest, t - last); }
                last = t;
            }
        const double cents = 1200.0 * std::log2 (longest / shortest) / 2.0;
        check (std::abs (cents - 50.0) < 4.0, "vibrato de 50 cents: " + juce::String (cents, 1));
    }
    std::cout << (failures == 0 ? "TODO BIEN" : "FALLO") << std::endl;
    return failures == 0 ? 0 : 1;
}
} // namespace

int main (int argc, char** argv)
{
    juce::StringArray args;
    for (int i = 1; i < argc; ++i)
        args.add (juce::String::fromUTF8 (argv[i]));
    if (args.isEmpty())
        return selfTest();
    if (args[0] == "partida" && args.size() == 2)   // los sonidos de partida, a un archivo
        return juce::File::getCurrentWorkingDirectory().getChildFile (args[1]).replaceWithText (AdditivePatch::bankToJson ("De partida", AdditivePatch::starters())) ? 0 : 3;
    if (args[0] == "tiempo")                        // cuánto cuesta: 16 notas de 64 parciales, con vibrato y ruido, diez segundos
    {
        auto p = AdditivePatch::starters().front();
        auto& z = p.zones[0];
        while (z.numPartials() < 64) p.addPartial (z, (float) (z.numPartials() + 1), -40.0f);
        p.ensureNoise (z);
        for (auto& d : z.noise) d = -50.0f;
        p.vibratoCents = 20.0f;
        std::vector<Note> notes;
        for (int i = 0; i < 16; ++i) notes.push_back ({ 30 + i, 100, 0.0, 10.0 });
        const auto start = juce::Time::getMillisecondCounterHiRes();
        const auto out = play (p, notes, 48000.0, 10.0);
        const auto ms = juce::Time::getMillisecondCounterHiRes() - start;
        std::cout << "16 voces de 64 parciales, 10 s: " << ms << " ms (" << ms / 100.0 << " % de un nucleo); pico " << peak (out[0], 0, (int) out[0].size()) << std::endl;
        return 0;
    }
    std::vector<AdditivePatch> bank;
    juce::String bankName;
    if (args.size() < 2 || AdditivePatch::readAll (juce::File::getCurrentWorkingDirectory().getChildFile (args[1]).loadFileAsString(), bank, bankName) == 0)
    {
        std::cout << "No se pudo leer el banco" << std::endl;
        return 2;
    }
    if (args[0] == "lista")
    {
        for (auto& p : bank)
            std::cout << p.name << " | zonas " << p.zones.size() << " | momentos " << p.numPoints() << std::endl;
        return 0;
    }
    if (args[0] != "toca" || args.size() < 6)
        return 2;
    const AdditivePatch* patch = nullptr;
    for (auto& p : bank)
        if (p.name == args[2]) patch = &p;
    if (patch == nullptr)
    {
        std::cout << "No hay un sonido con ese nombre" << std::endl;
        return 2;
    }
    const double rate = args[4].getDoubleValue();
    std::vector<Note> notes;
    double end = 0.0;
    for (int i = 5; i < args.size(); ++i)
    {
        const auto parts = juce::StringArray::fromTokens (args[i], ":", {});
        if (parts.size() != 4) return 2;
        notes.push_back ({ parts[0].getIntValue(), parts[1].getIntValue(), parts[2].getDoubleValue(), parts[3].getDoubleValue() });
        end = juce::jmax (end, notes.back().start + notes.back().length);
    }
    const auto out = play (*patch, notes, rate, end + 3.0);
    juce::AudioBuffer<float> buffer (2, (int) out[0].size());
    buffer.copyFrom (0, 0, out[0].data(), (int) out[0].size());
    buffer.copyFrom (1, 0, out[1].data(), (int) out[1].size());
    const auto file = juce::File::getCurrentWorkingDirectory().getChildFile (args[3]);
    file.deleteFile();
    juce::WavAudioFormat wav;
    std::unique_ptr<juce::AudioFormatWriter> writer (wav.createWriterFor (new juce::FileOutputStream (file), rate, 2, 32, {}, 0));
    if (writer == nullptr || ! writer->writeFromAudioSampleBuffer (buffer, 0, buffer.getNumSamples()))
        return 3;
    return 0;
}
