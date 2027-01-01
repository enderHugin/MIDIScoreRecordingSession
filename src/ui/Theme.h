// Theme.h
#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include "Style.h"
#include <array>
#include <vector>

namespace ss
{
/** Tinte de una zona: tono, saturación, brillo y contraste. Se aplica a los fondos (ver style::Tint);
    los textos e iconos no se tiñen y, sobre un fondo oscuro, pasan a claro. */
using ZoneTint = style::Tint;

/** Fields: los campos (cuadros de texto, listas, desplegables); sin tinte, blancos como siempre. */
/** MarksEffect / MarksShown: las dinámicas y reguladores de la partitura que mandan, y los que solo
    representan lo leído (su color: el tinte sobre el de las notas, y sobre un gris; y su grosor). */
/** LockGlow: el brillo que recorre lo que cubre el audio grabado al pasar por el candado (aquí el tono, la saturación
    y el brillo son los suyos, no un tinte sobre otro color). */
enum class ThemeZone { Palettes, Mixer, Menu, Toolbar, Ruler, Windows, Fields, MarksEffect, MarksShown, LockGlow, count };
constexpr int kNumThemeZones = (int) ThemeZone::count;
constexpr int kNumLinkGroups = 3;

/** Tamaños de partida de las zonas: 100 % (sin escalar: líneas limpias). Las medidas de diseño ya tienen
    las proporciones de Midisoft Studio 4 y Recording Session 1.x (botón de la paleta 0,9 veces uno de la
    barra; columna del mezclador, unas 1,8 veces). */
struct DefaultSizes
{
    static constexpr double toolbar = 1.0, mixer = 1.0, palette = 1.0;
};

struct Theme
{
    juce::String name { juce::String::fromUTF8 ("Cl\xc3\xa1sico") };
    /** Si vino del Escaparate de otro usuario: de quién, de qué archivo y de qué versión (sha); para
        avisar cuando haya una nueva. skippedSha: una versión nueva que se probó y no se quiso. */
    juce::String originOwner, originPath, originSha, skippedSha;
    std::array<ZoneTint, kNumThemeZones> zones = defaultZones();
    static std::array<ZoneTint, kNumThemeZones> defaultZones();
    /** Grupo de enlace de cada zona: 0 = suelta; 1..kNumLinkGroups = las zonas del mismo grupo
        cambian a la vez (puede haber varios grupos, cada uno con sus colores). */
    std::array<int, kNumThemeZones> link {};
    bool linkedTogether (ThemeZone a, ThemeZone b) const noexcept
    {
        return link[(size_t) a] != 0 && link[(size_t) a] == link[(size_t) b];
    }
    juce::Colour window { 0xff808080 };   // fondo de la ventana (alrededor de las zonas)
    juce::Colour paper { 0xffffffff };    // fondo de la partitura
    /** Texturas propias, aparte de la de botones y paneles (cuál, cuánto, invertida, zoom y degradado; ver
        style::TextureLook): la del papel de la partitura, la del fondo de la ventana y la del menú. */
    enum Surface { PaperSurface, WindowSurface, MenuSurface, numSurfaces };
    std::array<style::TextureLook, numSurfaces> surfaces { { defaultSurface(), defaultSurface(), defaultSurface() } };
    style::TextureLook& surface (Surface s) { return surfaces[(size_t) s]; }
    const style::TextureLook& surface (Surface s) const { return surfaces[(size_t) s]; }
    style::TextureLook paperLook() const { return surface (PaperSurface); }
    static style::TextureLook defaultSurface() { style::TextureLook l; l.amount = 0.3f; return l; }
    juce::String textureFile;             // imagen de la textura propia (en la carpeta de imágenes)
    juce::Colour staff { 0xff505050 };    // partitura: pentagrama, barras de compás
    juce::Colour notes { 0xff000000 };    // partitura: notas, silencios, claves y demás símbolos
    juce::Colour text { 0xff000000 };     // partitura: nombres de pista y letra
    /** Los tres estados de una nota o un símbolo, en la partitura y en el piano roll, cada uno con su color:
        seleccionado (también el cursor, la guía de dónde va a quedar lo que se coloca y el recuadro), bajo el ratón
        y sonando (la nota que suena al reproducir, el «karaoke»; y su tecla en el piano roll). */
    juce::Colour selected { 0xff0a5fd0 };
    juce::Colour hover { 0xffd81e1e };
    juce::Colour sounding { 0xffd3202c };
    /** El «seleccionado» de un tema de antes de tener color propio: salía de «Lo elegido» (selection), aclarado si
        era muy oscuro para distinguirse de las notas negras (con el azul marino de siempre, el azul de siempre). */
    static juce::Colour selectedFromAccent (juce::Colour accent) noexcept;
    juce::Colour playhead { 0xffd3202c }; // partitura: la línea de la reproducción
    juce::Colour selection { 0xff000080 };  // acento: lo elegido (filas de listas, menús, pista elegida); las notas, con «selected»
    juce::Colour active { 0xff00e0e8 };     // acento: botón activo de la paleta
    float lockGlowOpacity = 0.35f;          // el brillo del candado (su color, en su zona)
    style::LockGlow lockGlow() const;
    void setLockGlowColour (juce::Colour);
    juce::String imageFile;               // imagen tras la partitura (en la carpeta de imágenes)
    float imageOpacity = 0.35f;
    enum ImageMode { Fill, Fit, Tile, Centre };
    int imageMode = Fill;
    int imageAlignX = 1, imageAlignY = 1; // 0 = izquierda / arriba, 1 = en medio, 2 = derecha / abajo
    bool relief = true;                   // aspecto con relieve (3D) o plano
    float ledHue = 134.0f;                // contador de la barra (display de LEDs): tono, en grados
    bool ledInvert = false;               // invertido: fondo encendido y cifras oscuras
    /** Disposición guardada con el tema (paleta anclada o flotante, mezclador y barra encogidos,
        y los tamaños de cada zona con el tipo de aparato en que se guardó). Vacía = no cambia nada. */
    juce::var layout;
    style::Shape shape;                   // forma de las piezas con relieve
    style::Icons icons;                   // iconos de la barra superior
    /** Pistas con color propio: el tono es de la pista; saturación, brillo y contraste, del tema.
        trackMixer: su franja del mezclador; trackScore: el velo de la pista en edición en la partitura. */
    style::TrackLook trackMixer, trackScore;

    /** Grosor de las dinámicas y reguladores con efecto [0] y de los que solo representan [1]: 1 = normal. */
    std::array<float, 2> markWeight { { 1.0f, 1.0f } };
    /** Su color sobre este papel y con estas notas. */
    juce::Colour markColour (bool showOnly) const
    {
        const auto base = showOnly ? notes.interpolatedWith (paper, 0.55f) : notes;
        const auto& z = zone (showOnly ? ThemeZone::MarksShown : ThemeZone::MarksEffect);
        return z.isNeutral() ? base : z.apply (base);
    }

    ZoneTint& zone (ThemeZone z) { return zones[(size_t) z]; }
    const ZoneTint& zone (ThemeZone z) const { return zones[(size_t) z]; }

    /** embedImage: con la imagen dentro (para exportar). imagesDir: dónde están / dónde dejarlas al importar. */
    juce::var toVar (bool embedImage, const juce::File& imagesDir) const;
    static Theme fromVar (const juce::var& v, const juce::File& imagesDir);
    bool saveTo (const juce::File& f, bool embedImage, const juce::File& imagesDir) const;
    static bool loadFrom (const juce::File& f, const juce::File& imagesDir, Theme& out);

    static const std::vector<Theme>& builtIns();
    /** Otros temas de fábrica (los que haya puesto su dueño: ver FactoryThemes.h). */
    static void setBuiltIns (std::vector<Theme>);
    static std::vector<Theme>& factoryList(); // (la de las dos anteriores)
    /** El tema con el que arranca una instalación nueva (el primero de los de fábrica). */
    static const Theme& defaultTheme();
    static const char* zoneName (ThemeZone z);
    static const char* zoneId (ThemeZone z);
    /** Cómo se llama en el archivo del tema cada textura propia (y sus datos: «...Cantidad», «...Zoom»...). */
    static const char* surfaceKey (int surface);
};

} // namespace ss
