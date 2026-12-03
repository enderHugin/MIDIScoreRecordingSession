// PdfGraphics.h
#pragma once
#include <juce_graphics/juce_graphics.h>
#include <map>
#include <memory>
#include <vector>

namespace ss
{
/** Documento PDF vectorial hecho a mano: cada página se dibuja con un juce::Graphics normal
    (el mismo código que pinta la pantalla) y sale como trazos, sin rasterizar. Los textos se
    convierten en contornos (no hace falta incrustar fuentes). Unidades: puntos (1/72").
    Límites: los degradados salen de un color (el del medio) y no hay recortes con imágenes. */
class PdfDocument
{
public:
    PdfDocument (float pageWidthPoints, float pageHeightPoints);
    ~PdfDocument();

    /** Empieza una página y devuelve con qué dibujarla (válido hasta la siguiente o hasta write). */
    juce::Graphics& newPage();
    int numPages() const noexcept { return (int) pages.size(); }

    juce::String title, author;
    bool write (const juce::File& file, juce::String& error);

    float width() const noexcept { return pageW; }
    float height() const noexcept { return pageH; }

    // Uso interno del contexto de dibujo
    int imageIndex (const juce::Image& image);
    juce::String alphaState (float alpha);

private:
    class Context;
    struct Page
    {
        juce::MemoryOutputStream content;
    };
    void finishPage();

    float pageW, pageH;
    std::vector<std::unique_ptr<Page>> pages;
    std::unique_ptr<Context> context;
    std::unique_ptr<juce::Graphics> graphics;
    std::vector<juce::Image> images;
    std::map<int, juce::String> alphas; // opacidad (x1000) -> nombre del estado gráfico
};
} // namespace ss
