// SessionStream.h
#pragma once
#include "Song.h"
#include <string>

namespace ss::io
{
/** Un .session que llega a trozos (Escuchar en Explorar). Se le va dando lo que llega y, en cuanto se
    puede, tiene: la partitura (con su tema si viene antes de la grabación, como se guarda desde la
    0.72), los datos y marcas de tiempo de su sonido grabado y, a medida que llega, su MP3. */
class SessionStream
{
public:
    /** Lo nuevo que traen los últimos datos (para avisar solo de eso). */
    struct News
    {
        bool score = false;      // ya está la partitura (score())
        bool render = false;     // ya están los datos del sonido grabado (render())
        bool theme = false;      // ha llegado su tema, después (las guardadas antes de la 0.72 lo llevan al final)
    };
    /** Más datos; mp3 recibe los trozos de MP3 que salen de ellos. */
    News add (const char* data, size_t size, const std::function<void (const void*, size_t)>& mp3);
    /** Ya está todo: lo que faltara, y la obra entera (para abrirla). */
    News finish (const std::function<void (const void*, size_t)>& mp3);

    bool hasScore() const noexcept { return scoreDone; }
    /** Lleva sonido grabado y sus datos aún no han llegado. */
    bool renderComing() const noexcept { return renderAt != std::string::npos && ! renderDone && ! broken; }
    /** La partitura (sin el sonido grabado; su tema, si ya llegó). */
    const Song& score() const noexcept { return song; }
    /** Su tema, en cuanto llega (al principio, como se guarda desde la 0.72; antes, al final). */
    const juce::String& themeJson() const noexcept { return theme; }
    /** Datos del sonido grabado, sin el MP3 (nullptr si no lleva). */
    std::shared_ptr<const RenderedSound> render() const noexcept { return renderMeta; }
    /** Si su sonido grabado corresponde a su partitura (si no, suena con los instrumentos). */
    bool renderValid() const noexcept { return renderOk; }
    /** El tamaño del MP3 (lo dice antes de llegar), y cuánto ha llegado. */
    juce::int64 mp3Size() const noexcept { return mp3Total; }
    juce::int64 mp3Received() const noexcept { return mp3Got; }
    const std::string& bytes() const noexcept { return data; }
    /** Solo guardar lo que llega, sin leerlo (se va a abrir entera después). */
    void append (const char* more, size_t size) { data.append (more, size); }
    /** Acaba como empieza (no está cortada a medias). Si no parece una obra, true: que lo diga quien la abra. */
    bool looksWhole() const;
    bool failed() const noexcept { return broken; }

private:
    std::string data;
    juce::String rootTag, theme;
    bool themeChecked = false;
    Song song;
    std::shared_ptr<RenderedSound> renderMeta;
    bool scoreDone = false, renderDone = false, renderOk = false, broken = false, ended = false;
    size_t renderAt = std::string::npos;   // dónde empieza <Render
    size_t audioAt = std::string::npos;    // dónde empieza el texto del MP3 (tras «N.»)
    size_t audioEnd = std::string::npos;   // dónde acaba (</Audio>)
    size_t audioPos = 0;                   // hasta dónde se ha leído
    size_t scoreSearch = 0, renderSearch = 0, themeSearch = 0; // desde dónde seguir buscando
    juce::int64 mp3Total = 0, mp3Got = 0;
    uint32_t bits = 0;
    int numBits = 0;
    News step (const std::function<void (const void*, size_t)>& mp3);
    bool parseScore (size_t upTo);
};
} // namespace ss::io
