// SessionStream.cpp
#include "SessionStream.h"
#include "SongIO.h"

namespace ss::io
{
namespace
{
// La codificación de JUCE (MemoryBlock::toBase64Encoding): «N.» y 6 bits por carácter, del bit más bajo
// al más alto. La misma tabla que JUCE para leerla.
const signed char decodeTable[] = {
    63, 0, 0, 0, 0, 53, 54, 55, 56, 57, 58, 59, 60, 61, 62, 0, 0, 0, 0, 0, 0, 0,
    1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26,
    0, 0, 0, 0, 0, 0, 27, 28, 29, 30, 31, 32, 33, 34, 35, 36, 37, 38, 39, 40, 41, 42, 43, 44, 45, 46, 47, 48, 49, 50, 51, 52
};

std::unique_ptr<juce::XmlElement> parse (const std::string& s, size_t from, size_t to, const std::string& tail = {})
{
    std::string xml = s.substr (from, to - from) + tail;
    return juce::parseXML (juce::String::fromUTF8 (xml.data(), (int) xml.size()));
}
} // namespace

SessionStream::News SessionStream::add (const char* bytes, size_t size, const std::function<void (const void*, size_t)>& mp3)
{
    if (ended || broken)
        return {};
    data.append (bytes, size);
    return step (mp3);
}

bool SessionStream::looksWhole() const
{
    size_t i = 0;
    while ((i = data.find ('<', i)) != std::string::npos && i + 1 < data.size() && ! juce::CharacterFunctions::isLetter ((char) data[i + 1]))
        ++i;
    if (i == std::string::npos || i + 1 >= data.size())
        return true;
    const auto name = data.substr (i + 1, data.find_first_of (" \t\r\n/>", i + 1) - i - 1);
    const auto close = "</" + name + ">";
    const auto at = data.rfind (close);
    return at != std::string::npos && data.find_first_not_of (" \t\r\n", at + close.size()) == std::string::npos;
}

SessionStream::News SessionStream::finish (const std::function<void (const void*, size_t)>& mp3)
{
    if (ended)
        return {};
    ended = true;
    return step (mp3);
}

bool SessionStream::parseScore (size_t upTo)
{
    juce::String error;
    auto root = upTo < data.size() ? parse (data, 0, upTo, "</" + rootTag.toStdString() + ">") : parse (data, 0, data.size());
    Song s;
    if (root == nullptr || ! loadProjectXml (root.get(), s, error))
    {
        broken = true;
        return false;
    }
    s.rendered.reset(); // (la entera trae su sonido grabado: aquí va aparte, a trozos)
    song = std::move (s);
    scoreDone = true;
    return true;
}

SessionStream::News SessionStream::step (const std::function<void (const void*, size_t)>& mp3)
{
    News news;
    // La etiqueta raíz (para cerrar el principio y leerlo como una obra entera)
    if (rootTag.isEmpty())
    {
        for (size_t i = 0; i + 1 < data.size(); ++i)
            if (data[i] == '<' && std::isalpha ((unsigned char) data[i + 1]))
            {
                size_t j = i + 1;
                while (j < data.size() && (std::isalnum ((unsigned char) data[j]) || data[j] == '_'))
                    ++j;
                if (j < data.size())
                    rootTag = juce::String (data.substr (i + 1, j - i - 1));
                break;
            }
        if (rootTag.isEmpty())
            return news;
    }

    // La partitura: todo lo que hay antes de su sonido grabado (o el archivo entero, si no lo lleva)
    if (! scoreDone)
    {
        renderAt = data.find ("<Render ", scoreSearch);
        scoreSearch = data.size() > 16 ? data.size() - 16 : 0;
        if (renderAt != std::string::npos)
            news.score = parseScore (renderAt);
        else if (ended)
            news.score = parseScore (data.size());
        if (broken)
            return news;
    }

    // Los datos del sonido grabado y sus marcas de tiempo (van antes que el MP3)
    if (scoreDone && renderAt != std::string::npos && ! renderDone)
    {
        const auto ticksEnd = data.find ("</Ticks>", juce::jmax (renderAt, renderSearch));
        renderSearch = data.size() > 16 ? data.size() - 16 : 0;
        if (ticksEnd != std::string::npos)
        {
            auto xr = parse (data, renderAt, ticksEnd + 8, "</Render>");
            if (xr == nullptr)
            {
                broken = true;
                return news;
            }
            auto r = readRender (*xr, false);
            // Una grabación de fuera vale mientras no cambie la estructura (como al abrirla)
            if (r->external)
                r->signature = soundSignature (song, r->tracks, true);
            renderOk = ! r->ticks.empty() && soundSignature (song, r->tracks, r->external) == r->signature;
            renderMeta = std::move (r);
            renderDone = true;
            news.render = true;
        }
    }

    // El MP3, a medida que llega
    if (renderDone && audioAt == std::string::npos)
    {
        const auto tag = data.find ("<Audio>", renderAt);
        if (tag != std::string::npos)
        {
            const auto dot = data.find ('.', tag + 7);
            if (dot != std::string::npos)
            {
                mp3Total = juce::String (data.substr (tag + 7, dot - tag - 7)).getLargeIntValue();
                audioAt = audioPos = dot + 1;
            }
        }
    }
    if (audioAt != std::string::npos && audioPos < data.size() && audioEnd == std::string::npos)
    {
        auto end = data.find ('<', audioPos);
        if (end != std::string::npos)
            audioEnd = end;
        const auto upTo = end != std::string::npos ? end : data.size();
        std::vector<uint8_t> out;
        out.reserve ((upTo - audioPos) * 3 / 4 + 4);
        for (auto i = audioPos; i < upTo; ++i)
        {
            const int c = (unsigned char) data[i] - 43;
            if (c < 0 || c >= (int) sizeof (decodeTable))
                continue;
            bits |= (uint32_t) decodeTable[c] << numBits;
            numBits += 6;
            while (numBits >= 8 && mp3Got < mp3Total)
            {
                out.push_back ((uint8_t) (bits & 0xff));
                bits >>= 8;
                numBits -= 8;
                ++mp3Got;
            }
        }
        audioPos = upTo;
        if (! out.empty() && mp3)
            mp3 (out.data(), out.size());
    }

    // Su tema, en cuanto está entero (al principio, como se guardan desde la 0.72; las de antes, al final)
    if (! themeChecked)
    {
        const auto open = data.find ("<Theme>", themeSearch);
        const auto close = open != std::string::npos ? data.find ("</Theme>", open) : std::string::npos;
        if (close != std::string::npos)
        {
            if (auto xt = parse (data, open, close + 8))
                theme = xt->getAllSubText().trim();
            themeChecked = true;
            news.theme = theme.isNotEmpty();
            if (scoreDone && song.themeJson.isEmpty())
                song.themeJson = theme;
        }
        else
        {
            themeSearch = open != std::string::npos ? open : (data.size() > 16 ? data.size() - 16 : 0);
            if (ended)
                themeChecked = true; // no lleva
        }
    }
    if (news.score && song.themeJson.isEmpty() && theme.isNotEmpty())
        song.themeJson = theme;
    return news;
}
} // namespace ss::io
