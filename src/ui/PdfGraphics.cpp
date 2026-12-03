// PdfGraphics.cpp
#include "PdfGraphics.h"

namespace ss
{
namespace
{
juce::String num (double v)
{
    if (std::abs (v) < 0.0005)
        return "0";
    auto s = juce::String (v, 3);
    if (s.containsChar ('.'))
        s = s.trimCharactersAtEnd ("0").trimCharactersAtEnd (".");
    return s;
}

void writePath (juce::OutputStream& out, const juce::Path& path, const juce::AffineTransform& t)
{
    juce::Path::Iterator it (path);
    float lastX = 0, lastY = 0;
    auto pt = [&] (float x, float y)
    {
        t.transformPoint (x, y);
        return num (x) + " " + num (y);
    };
    while (it.next())
    {
        switch (it.elementType)
        {
            case juce::Path::Iterator::startNewSubPath:
                out << pt (it.x1, it.y1) << " m\n";
                lastX = it.x1; lastY = it.y1;
                break;
            case juce::Path::Iterator::lineTo:
                out << pt (it.x1, it.y1) << " l\n";
                lastX = it.x1; lastY = it.y1;
                break;
            case juce::Path::Iterator::quadraticTo:
            {
                // Cuadrática -> cúbica
                const float c1x = lastX + (it.x1 - lastX) * 2.0f / 3.0f, c1y = lastY + (it.y1 - lastY) * 2.0f / 3.0f;
                const float c2x = it.x2 + (it.x1 - it.x2) * 2.0f / 3.0f, c2y = it.y2 + (it.y1 - it.y2) * 2.0f / 3.0f;
                out << pt (c1x, c1y) << " " << pt (c2x, c2y) << " " << pt (it.x2, it.y2) << " c\n";
                lastX = it.x2; lastY = it.y2;
                break;
            }
            case juce::Path::Iterator::cubicTo:
                out << pt (it.x1, it.y1) << " " << pt (it.x2, it.y2) << " " << pt (it.x3, it.y3) << " c\n";
                lastX = it.x3; lastY = it.y3;
                break;
            case juce::Path::Iterator::closePath:
                out << "h\n";
                break;
        }
    }
}
} // namespace

//==============================================================================
class PdfDocument::Context : public juce::LowLevelGraphicsContext
{
public:
    Context (PdfDocument& d, juce::MemoryOutputStream& o) : doc (d), out (o)
    {
        states.push_back ({});
        states.back().clip = { 0.0f, 0.0f, d.pageW, d.pageH };
        // Origen arriba a la izquierda, como en JUCE
        out << "1 0 0 -1 0 " << num (d.pageH) << " cm\n";
    }

    bool isVectorDevice() const override { return true; }
    void setOrigin (juce::Point<int> p) override { st().transform = juce::AffineTransform::translation (p.toFloat()).followedBy (st().transform); }
    void addTransform (const juce::AffineTransform& t) override { st().transform = t.followedBy (st().transform); }
    float getPhysicalPixelScaleFactor() const override
    {
        const auto& t = states.back().transform;
        return juce::jmax (1.0f, std::sqrt (std::abs (t.getDeterminant()))) * 4.0f; // imágenes nítidas al imprimir
    }

    bool clipToRectangle (const juce::Rectangle<int>& r) override
    {
        juce::Path p;
        p.addRectangle (r.toFloat());
        clipToPath (p, {});
        return ! isClipEmpty();
    }
    bool clipToRectangleList (const juce::RectangleList<int>& list) override
    {
        juce::Path p;
        for (auto& r : list)
            p.addRectangle (r.toFloat());
        clipToPath (p, {});
        return ! isClipEmpty();
    }
    void excludeClipRectangle (const juce::Rectangle<int>&) override {}
    void clipToPath (const juce::Path& path, const juce::AffineTransform& t) override
    {
        const auto full = t.followedBy (st().transform);
        st().clip = st().clip.getIntersection (path.getBoundsTransformed (full));
        writePath (out, path, full);
        out << (path.isUsingNonZeroWinding() ? "W n\n" : "W* n\n");
    }
    void clipToImageAlpha (const juce::Image&, const juce::AffineTransform&) override {}
    bool clipRegionIntersects (const juce::Rectangle<int>& r) override
    {
        return r.toFloat().transformedBy (st().transform).intersects (st().clip);
    }
    juce::Rectangle<int> getClipBounds() const override
    {
        const auto& s = states.back();
        if (s.clip.isEmpty())
            return {};
        return s.clip.transformedBy (s.transform.inverted()).getSmallestIntegerContainer();
    }
    bool isClipEmpty() const override { return states.back().clip.isEmpty(); }

    void saveState() override
    {
        states.push_back (states.back());
        out << "q\n";
    }
    void restoreState() override
    {
        if (states.size() > 1)
        {
            states.pop_back();
            out << "Q\n";
        }
    }
    void beginTransparencyLayer (float opacity) override
    {
        saveState();
        st().opacity *= opacity;
    }
    void endTransparencyLayer() override { restoreState(); }

    void setFill (const juce::FillType& f) override { st().fill = f; }
    void setOpacity (float o) override { st().opacity = o; }
    void setInterpolationQuality (juce::Graphics::ResamplingQuality) override {}

    void fillRect (const juce::Rectangle<int>& r, bool) override { fillRect (r.toFloat()); }
    void fillRect (const juce::Rectangle<float>& r) override
    {
        juce::Path p;
        p.addRectangle (r);
        fillPath (p, {});
    }
    void fillRectList (const juce::RectangleList<float>& list) override
    {
        juce::Path p;
        for (auto& r : list)
            p.addRectangle (r);
        fillPath (p, {});
    }
    void fillPath (const juce::Path& path, const juce::AffineTransform& t) override
    {
        if (path.isEmpty())
            return;
        const auto full = t.followedBy (st().transform);
        if (! path.getBoundsTransformed (full).intersects (st().clip))
            return;
        if (! setColour())
            return;
        writePath (out, path, full);
        out << (path.isUsingNonZeroWinding() ? "f\n" : "f*\n");
    }

    void drawImage (const juce::Image& image, const juce::AffineTransform& t) override
    {
        if (! image.isValid())
            return;
        const auto m = t.followedBy (st().transform);
        const float w = (float) image.getWidth(), h = (float) image.getHeight();
        const int index = doc.imageIndex (image);
        out << "q\n" << doc.alphaState (st().opacity) << " gs\n";
        out << num (m.mat00 * w) << " " << num (m.mat10 * w) << " " << num (-m.mat01 * h) << " " << num (-m.mat11 * h) << " "
            << num (m.mat01 * h + m.mat02) << " " << num (m.mat11 * h + m.mat12) << " cm\n";
        out << "/Im" << index << " Do\nQ\n";
    }

    void drawLine (const juce::Line<float>& line) override
    {
        juce::Path p;
        p.addLineSegment (line, 1.0f);
        fillPath (p, {});
    }

    void setFont (const juce::Font& f) override { st().font = f; }
    const juce::Font& getFont() override { return st().font; }

    void drawGlyphs (juce::Span<const uint16_t> glyphs, juce::Span<const juce::Point<float>> positions,
                     const juce::AffineTransform& t) override
    {
        const auto& font = st().font;
        auto typeface = font.getTypefacePtr();
        if (typeface == nullptr)
            return;
        const float h = font.getHeight();
        const auto scale = juce::AffineTransform::scale (h * font.getHorizontalScale(), h);
        for (size_t i = 0; i < glyphs.size(); ++i)
        {
            juce::Path outline;
            typeface->getOutlineForGlyph (font.getMetricsKind(), glyphs[i], outline);
            if (outline.isEmpty())
                continue;
            fillPath (outline, scale.followedBy (juce::AffineTransform::translation (positions[i])).followedBy (t));
        }
    }

    uint64_t getFrameId() const override { return 0; }

private:
    struct State
    {
        juce::AffineTransform transform;
        juce::Rectangle<float> clip;
        juce::FillType fill { juce::Colours::black };
        float opacity = 1.0f;
        juce::Font font { juce::FontOptions (12.0f) };
    };
    State& st() { return states.back(); }

    /** Pone el color de relleno; false si no se ve (transparente). */
    bool setColour()
    {
        const auto& s = st();
        juce::Colour c;
        if (s.fill.isColour())
            c = s.fill.colour;
        else if (s.fill.isGradient())
            c = s.fill.gradient->getColourAtPosition (0.5);
        else
            c = juce::Colours::grey;
        const float alpha = c.getFloatAlpha() * s.fill.getOpacity() * s.opacity;
        if (alpha <= 0.002f)
            return false;
        out << num (c.getFloatRed()) << " " << num (c.getFloatGreen()) << " " << num (c.getFloatBlue()) << " rg\n";
        out << doc.alphaState (alpha) << " gs\n";
        return true;
    }

    PdfDocument& doc;
    juce::MemoryOutputStream& out;
    std::vector<State> states;
};

//==============================================================================
PdfDocument::PdfDocument (float w, float h) : pageW (w), pageH (h) {}
PdfDocument::~PdfDocument() { finishPage(); }

void PdfDocument::finishPage()
{
    graphics.reset();
    context.reset();
}

juce::Graphics& PdfDocument::newPage()
{
    finishPage();
    pages.push_back (std::make_unique<Page>());
    context = std::make_unique<Context> (*this, pages.back()->content);
    graphics = std::make_unique<juce::Graphics> (*context);
    return *graphics;
}

int PdfDocument::imageIndex (const juce::Image& image)
{
    for (size_t i = 0; i < images.size(); ++i)
        if (images[i] == image)
            return (int) i;
    images.push_back (image);
    return (int) images.size() - 1;
}

juce::String PdfDocument::alphaState (float alpha)
{
    const int key = juce::jlimit (0, 1000, juce::roundToInt (alpha * 1000.0f));
    auto it = alphas.find (key);
    if (it == alphas.end())
        it = alphas.emplace (key, "/A" + juce::String (key)).first;
    return it->second;
}

bool PdfDocument::write (const juce::File& file, juce::String& error)
{
    finishPage();
    if (pages.empty())
        newPage(), finishPage();

    juce::MemoryOutputStream pdf;
    std::vector<juce::int64> offsets (1, 0);
    auto begin = [&] (int objectNumber)
    {
        if ((int) offsets.size() <= objectNumber)
            offsets.resize ((size_t) objectNumber + 1, 0);
        offsets[(size_t) objectNumber] = pdf.getPosition();
        pdf << objectNumber << " 0 obj\n";
    };
    auto stream = [&] (const juce::MemoryBlock& data, const juce::String& dict)
    {
        juce::MemoryOutputStream packed;
        {
            juce::GZIPCompressorOutputStream z (packed, 6); // zlib: lo que espera /FlateDecode
            z.write (data.getData(), data.getSize());
        }
        pdf << "<< " << dict << " /Filter /FlateDecode /Length " << (int) packed.getDataSize() << " >>\nstream\n";
        pdf.write (packed.getData(), packed.getDataSize());
        pdf << "\nendstream\nendobj\n";
    };

    pdf << "%PDF-1.4\n%\xe2\xe3\xcf\xd3\n";
    const int numPagesTotal = (int) pages.size();
    // Números de objeto: 1 catálogo, 2 páginas, 3 recursos, 4 info; luego imágenes (2 cada una) y páginas (2 cada una)
    const int firstImage = 5;
    const int firstPage = firstImage + 2 * (int) images.size();

    begin (1);
    pdf << "<< /Type /Catalog /Pages 2 0 R >>\nendobj\n";
    begin (2);
    pdf << "<< /Type /Pages /Count " << numPagesTotal << " /Kids [";
    for (int i = 0; i < numPagesTotal; ++i)
        pdf << " " << (firstPage + i * 2) << " 0 R";
    pdf << " ] >>\nendobj\n";

    begin (3);
    pdf << "<< /ExtGState <<";
    for (auto& [key, name] : alphas)
        pdf << " " << name << " << /ca " << num (key / 1000.0) << " /CA " << num (key / 1000.0) << " >>";
    pdf << " >> /XObject <<";
    for (size_t i = 0; i < images.size(); ++i)
        pdf << " /Im" << (int) i << " " << (firstImage + 2 * (int) i) << " 0 R";
    pdf << " >> >>\nendobj\n";

    auto pdfText = [] (const juce::String& s)
    {
        // Texto en UTF-16BE (con BOM), en hexadecimal: acentos y eñes sin problemas
        juce::String hex ("<FEFF");
        for (auto c : s)
        {
            const auto u = (uint32_t) c;
            if (u < 0x10000) hex << juce::String::toHexString ((int) u).paddedLeft ('0', 4).toUpperCase();
        }
        return hex + ">";
    };
    begin (4);
    pdf << "<< /Title " << pdfText (title) << " /Author " << pdfText (author)
        << " /Producer " << pdfText ("MIDI Score Recording Session") << " >>\nendobj\n";

    for (size_t i = 0; i < images.size(); ++i)
    {
        const auto image = images[i].convertedToFormat (juce::Image::ARGB);
        const int w = image.getWidth(), h = image.getHeight();
        juce::MemoryBlock rgb ((size_t) (w * h * 3)), alpha ((size_t) (w * h));
        auto* p = static_cast<juce::uint8*> (rgb.getData());
        auto* a = static_cast<juce::uint8*> (alpha.getData());
        const juce::Image::BitmapData data (image, juce::Image::BitmapData::readOnly);
        for (int y = 0; y < h; ++y)
            for (int x = 0; x < w; ++x)
            {
                const auto c = data.getPixelColour (x, y);
                *p++ = c.getRed(); *p++ = c.getGreen(); *p++ = c.getBlue();
                *a++ = c.getAlpha();
            }
        const int obj = firstImage + 2 * (int) i;
        begin (obj);
        stream (rgb, "/Type /XObject /Subtype /Image /Width " + juce::String (w) + " /Height " + juce::String (h)
                     + " /ColorSpace /DeviceRGB /BitsPerComponent 8 /SMask " + juce::String (obj + 1) + " 0 R");
        begin (obj + 1);
        stream (alpha, "/Type /XObject /Subtype /Image /Width " + juce::String (w) + " /Height " + juce::String (h)
                       + " /ColorSpace /DeviceGray /BitsPerComponent 8");
    }

    for (int i = 0; i < numPagesTotal; ++i)
    {
        const int obj = firstPage + i * 2;
        begin (obj);
        pdf << "<< /Type /Page /Parent 2 0 R /MediaBox [0 0 " << num (pageW) << " " << num (pageH) << "] /Resources 3 0 R /Contents "
            << (obj + 1) << " 0 R >>\nendobj\n";
        begin (obj + 1);
        stream (pages[(size_t) i]->content.getMemoryBlock(), {});
    }

    const auto xref = pdf.getPosition();
    const int count = (int) offsets.size();
    pdf << "xref\n0 " << count << "\n0000000000 65535 f \n";
    for (int i = 1; i < count; ++i)
        pdf << juce::String (offsets[(size_t) i]).paddedLeft ('0', 10) << " 00000 n \n";
    pdf << "trailer\n<< /Size " << count << " /Root 1 0 R /Info 4 0 R >>\nstartxref\n" << (juce::int64) xref << "\n%%EOF\n";

    file.deleteFile();
    if (! file.replaceWithData (pdf.getData(), pdf.getDataSize()))
    {
        error = "No se pudo escribir " + file.getFullPathName();
        return false;
    }
    return true;
}
} // namespace ss
