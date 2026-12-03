// ScorePrint.h
#pragma once
#include "../model/Song.h"
#include "MusicFont.h"
#include <memory>
#include <vector>

namespace ss
{
/** Cómo se imprime la partitura (y se guarda en PDF). */
struct PrintOptions
{
    enum Paper { A4 = 0, Letter, A3 };
    int paper = A4;
    bool landscape = false;
    float staffSpace = 5.0f;        // espacio entre líneas del pentagrama, en puntos (5 = mediano)
    int measuresPerSystem = 0;      // 0 = automático (según lo apretadas que estén las notas)
    juce::String title, subtitle, composer;
    std::vector<int> tracks;        // pistas que se imprimen (vacío = todas)
    bool themeColours = false;      // false: todo en negro sobre blanco
    juce::Colour staff { 0xff505050 }, notes { 0xff000000 }, text { 0xff000000 };
    bool measureNumbers = true;
    bool pageNumbers = true;

    float pageWidth() const noexcept;   // en puntos
    float pageHeight() const noexcept;
};

/** La partitura en un PDF vectorial, por páginas: título arriba, sistemas de varios compases
    (con clave y armadura al principio de cada uno) y número de página. Se puede hacer de una vez
    (exportScorePdf) o página a página (para mostrar el progreso sin bloquear la ventana). */
class ScorePdfWriter
{
public:
    ScorePdfWriter (const Song& song, const MusicFont& music, const PrintOptions& options);
    ~ScorePdfWriter();
    bool ok() const noexcept { return error.isEmpty(); }
    juce::String error;
    int numPages() const noexcept;
    void renderPage (int page);
    bool write (const juce::File& file, juce::String& errorOut);

private:
    struct Impl;
    std::unique_ptr<Impl> impl;
};

bool exportScorePdf (const Song& song, const MusicFont& music, const PrintOptions& options,
                     const juce::File& file, juce::String& error, int* numPages = nullptr);
} // namespace ss
