// AdditivePatch.h
#pragma once
#include <array>
#include <vector>
#include <juce_core/juce_core.h>

namespace ss
{
/** Un sonido «aditivo»: se dice, parcial a parcial, cuánto suena en cada momento, y lo mismo el ruido, por bandas.
    Es lo que sale de medir una grabación (cada armónico y cómo se apaga), así que sirve para calcar un instrumento
    que ya suena en algún sitio. Los momentos («times») son los mismos para todo el sonido; entre uno y otro se
    pasa poco a poco. Cada zona es una nota medida: entre dos zonas vecinas se funde una con otra. */
struct AdditivePatch
{
    static constexpr int maxPartials = 64, numBands = 24, maxPoints = 32, maxZones = 64;
    static constexpr float silence = -120.0f;

    struct Zone
    {
        juce::String name;                // (en una batería: «Bombo», «Caja»...)
        float root = 60.0f;               // la nota a la que se midió
        int low = 0, high = 127;          // las teclas en las que vale
        float track = 1.0f;               // 1: el tono sigue a la tecla; 0: siempre el de «root» (percusión)
        std::vector<float> ratios;        // cada parcial: cuántas veces la frecuencia de la nota
        std::vector<float> db;            // [parcial * momentos + momento]
        std::vector<float> cents;         // lo mismo, el tono de cada parcial a lo largo del tiempo; o vacío
        std::vector<float> noise;         // [banda * momentos + momento]; o vacío

        int numPartials() const { return (int) ratios.size(); }
        bool operator== (const Zone& o) const
        {
            return name == o.name && juce::exactlyEqual (root, o.root) && low == o.low && high == o.high && juce::exactlyEqual (track, o.track)
                && ratios == o.ratios && db == o.db && cents == o.cents && noise == o.noise;
        }
    };

    juce::String name { "Aditivo" }, category;
    float gainDb = 0.0f;                  // el nivel de todo el sonido
    float tuneCents = 0.0f;
    bool sustained = true;                // se queda en el momento «loopPoint» mientras la tecla está pulsada
    bool oneShot = false;                 // no atiende a que se suelte la tecla (percusión, campanas)
    bool blend = true;                    // entre dos zonas, la mezcla de las dos
    bool percussion = false;              // una batería: cada tecla, un golpe
    int loopPoint = 0;
    float release = 0.12f;                // segundos en apagarse (60 dB) al soltar
    float vibratoCents = 0.0f, vibratoHz = 6.0f, vibratoDelay = 0.0f, vibratoRise = 0.15f;
    float tremoloDb = 0.0f;               // con el vibrato, cuánto sube y baja el nivel
    float driftCents = 0.0f, driftHz = 0.6f; // el tono que se va y vuelve, despacio y sin orden
    float velocityLevel = 0.6f;           // 0: siempre igual de fuerte; 1: mucho más flojo al tocar suave
    float velocityBright = 0.0f;          // dB por octava que pierden los parciales altos al tocar suave
    float stereo = 0.2f;                  // cuánto se abre el ruido a los lados
    float echoMs = 0.0f, echoFeedback = 0.35f, echoLevel = 0.0f, echoTone = 0.5f;
    std::vector<float> times;             // los momentos, en segundos desde que empieza la nota
    std::vector<Zone> zones;

    int numPoints() const { return (int) times.size(); }
    /** Deja cada dato dentro de lo que el motor admite, y las tablas de cada zona con su tamaño. */
    void clamp();
    bool operator== (const AdditivePatch&) const;
    /** El mismo sonido aunque se llame de otra manera. */
    bool sameSound (const AdditivePatch&) const;

    juce::var toVar() const;
    static bool fromVar (const juce::var&, AdditivePatch&);
    juce::String toJson() const;
    /** Un sonido suelto o un banco entero («sonidos»). Devuelve cuántos ha leído; bankName, el nombre del banco. */
    static int readAll (const juce::String& json, std::vector<AdditivePatch>& out, juce::String& bankName);
    static juce::String bankToJson (const juce::String& bankName, const std::vector<AdditivePatch>&);

    /** Los bordes de las bandas de ruido, en Hz (numBands + 1). */
    static const std::array<float, numBands + 1>& bandEdges();

    // Para la ventana: tocar las tablas sin descuadrarlas
    float& dbAt (Zone& z, int partial, int point) const { return z.db[(size_t) (partial * numPoints() + point)]; }
    float dbAt (const Zone& z, int partial, int point) const { return z.db[(size_t) (partial * numPoints() + point)]; }
    void addPartial (Zone&, float ratio, float level) const;
    void removePartial (Zone&, int partial) const;
    /** Otro momento, en su sitio por el tiempo: cada dato, el que le toca entre los de sus vecinos. Devuelve cuál es. */
    int addPoint (float seconds);
    void removePoint (int point);
    void ensureNoise (Zone&) const;
    void ensureCents (Zone&) const;

    /** De partida, para hacer uno nuevo: una onda de sierra suave, una campana y un golpe de ruido. */
    static std::vector<AdditivePatch> starters();
};
} // namespace ss
