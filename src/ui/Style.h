// Style.h
#pragma once
#include <juce_gui_basics/juce_gui_basics.h>

/** Aspecto: "clásico" (plano, como Midisoft en Windows 3.1) o "con relieve" (LEDs con brillo,
    botones con degradado, sombras suaves). Es parte del tema (Ver > Temas). */
namespace ss::style
{
bool relief();
void setRelief (bool on);
/** El contador de la barra (display de LEDs): color de lo encendido e invertido (fondo encendido). */
void setLed (juce::Colour lit, bool inverted);
juce::Colour ledColour();
bool ledInverted();

/** Forma de las piezas con relieve (parte del tema). */
struct Shape
{
    float roundness = 1.0f;  // redondeo: 0 = esquinas rectas, 1 = normal, 2 = muy redondo
    float gloss = 0.5f;      // intensidad del brillo: 0 = mate, 1 = mucho
    float hardness = 0.0f;   // dureza del brillo: 0 = difuminado, 1 = borde nítido (charol)
    float shadow = 1.0f;     // sombras: 0 = ninguna, 2 = el doble
    float depth = 1.0f;      // volumen (degradado de arriba abajo): 0 = plano, 2 = el doble
    /** Cómo se hace el volumen: 0 = degradado de arriba abajo, 1 = cojín (abombado, centro claro),
        2 = cóncavo (claro abajo), 3 = bisel (plano con borde de luz y de sombra). */
    int volumeStyle = 0;
    /** Cómo es el brillo: 0 = franja arriba, 1 = reflejo en diagonal, 2 = punto de luz en la esquina,
        3 = línea de luz en el borde de arriba, 4 = nieve acumulada encima («brillo» es cuánta; «dureza», lo
        definido de su borde), 5 = cristal (la mitad de arriba clara, con el borde de abajo curvo), 6 = satinado (una
        banda ancha y suave a media altura, como un cilindro de metal), 7 = doble (franja arriba y la luz que rebota
        en el borde de abajo), 8 = destellos (dos rayas de luz en diagonal). */
    int glossStyle = 0;
    static constexpr int numGlossStyles = 9;
    /** Tratamiento del borde de las piezas, además del volumen: 0 = ninguno, 1 = canto de luz (una línea clara por
        dentro de todo el borde), 2 = contorno (una línea fina del color «edgeColour»), 3 = chaflán (clara arriba y a la izquierda,
        oscura abajo y a la derecha), 4 = hundido (sombra por dentro de todo el borde). Su grosor, su opacidad y su
        degradado son los del bisel (bevelWidth, bevelOpacity, bevelFade). */
    int edgeStyle = 0;
    static constexpr int numEdgeStyles = 5;
    /** El color de la luz del brillo (de todos los tipos de brillo; blanco = como siempre) y el de la línea del
        contorno (tratamiento del borde 2; negro = como siempre). Cada uno por su lado. */
    juce::Colour glossColour { 0xffffffff }, edgeColour { 0xff000000 };
    /** El punto de luz (tipo de brillo 2): tamaño (1 = normal), anclaje (0..8: arriba izquierda,
        arriba centro, arriba derecha, centro izquierda... abajo derecha) y desplazamiento (-1..1, en
        fracciones de la mitad del ancho o del alto). */
    float spotSize = 1.0f;
    int spotAnchor = 0;
    float spotX = 0.0f, spotY = 0.0f;
    /** Las líneas del bisel (tipo de volumen 3): grosor en píxeles, opacidad (0..1) y degradado a lo
        ancho de la línea (0 = igual de fuerte en todo su grosor; 1 = fuerte en el borde, nada por dentro). */
    float bevelWidth = 1.5f, bevelOpacity = 0.55f, bevelFade = 0.0f;
    /** Textura de la superficie de las piezas: 0 ninguna, 1.. las del programa (ver textureId), la última la propia. */
    int texture = 0;
    float textureAmount = 0.5f;
    bool textureInvert = false; // lo claro oscurece y lo oscuro aclara
    float textureScale = 1.0f;  // zoom de la textura (1 = a su tamaño; 0,25..4)
    /** Lo que deja ver la textura donde aclara: un degradado (de un color a otro; blanco y blanco = como siempre)
        y su dirección: 0 de arriba abajo, 1 de izquierda a derecha, 2 en diagonal ↘, 3 en diagonal ↗, 4 del centro afuera. */
    juce::Colour textureFrom { 0xffffffff }, textureTo { 0xffffffff };
    int textureGradient = 0;
    bool operator== (const Shape& o) const noexcept
    {
        return roundness == o.roundness && gloss == o.gloss && hardness == o.hardness && shadow == o.shadow && depth == o.depth
            && volumeStyle == o.volumeStyle && glossStyle == o.glossStyle && edgeStyle == o.edgeStyle
            && glossColour == o.glossColour && edgeColour == o.edgeColour
            && spotSize == o.spotSize && spotAnchor == o.spotAnchor && spotX == o.spotX && spotY == o.spotY
            && bevelWidth == o.bevelWidth && bevelOpacity == o.bevelOpacity && bevelFade == o.bevelFade
            && texture == o.texture && textureAmount == o.textureAmount && textureInvert == o.textureInvert
            && textureScale == o.textureScale && textureFrom == o.textureFrom && textureTo == o.textureTo
            && textureGradient == o.textureGradient;
    }
    static constexpr int numTextures = 42;
    static constexpr int customTexture = 41; // la última: la propia (en los temas se guarda por nombre)
    static constexpr int firstSnow = 38, lastSnow = 40; // las de copos de nieve (de imágenes, no hechas aquí)
};
/** Los nombres de las texturas: el que se guarda en los temas, y el que se ve (con «txt»). */
const char* textureId (int kind);
const char* textureLabel (int kind);
/** La familia de cada textura (para agruparlas en la lista): 0 varias, 1 papel, 2 grano, 3 metal, 4 madera, 5 nieve. */
int textureFamily (int kind);
const Shape& shape();
void setShape (const Shape&);

/** Iconos de la barra superior (parte del tema). */
struct Icons
{
    enum Set { Classic, Lines, Round, Solid, Bold, Flat, Pixel, numSets };
    int set = Classic;
    juce::Colour colour { 0xff2b3a55 };  // color de los iconos de línea y de los botones redondos
    bool labels = true;                  // texto bajo cada icono
    bool operator== (const Icons& o) const noexcept { return set == o.set && colour == o.colour && labels == o.labels; }
};
const Icons& icons();
void setIcons (const Icons&);
/** La paleta usa el color de los iconos de arriba (zonas "Botones superiores" y "Paletas" enlazadas). */
bool paletteUsesIcons();
void setPaletteUsesIcons (bool);

const juce::Colour face { 0xffd4d0c8 };

/** Tinte de una zona del tema. Se aplica al dibujar los FONDOS (paneles, botones, marcos, mandos),
    no al contenido (textos, iconos, notas), que se dibuja con sus colores y se mantiene legible:
    sobre un fondo oscuro, el texto pasa a claro (ink).
    tono 0-360; saturación 0-1 (cuánto color toman los grises); brillo -1..1;
    contraste -1..1 (cuánto se separan luces y sombras del relieve y los bordes respecto al fondo). */
/** Modos de fusión de un color sobre otro (como en los programas de dibujo). */
enum class Blend { Normal = 0, Multiply, Screen, Overlay, SoftLight, Add, Subtract, Difference, Darken, Lighten, Colour, Hue, Luminosity, Count };
const char* blendName (Blend b);
/** Funde 'top' sobre 'base' con el modo dado; amount 0-1 es la opacidad de la capa. */
juce::Colour blend (juce::Colour base, juce::Colour top, Blend mode, float amount) noexcept;

/** Cómo se ve el color propio de una pista (su tono lo pone la pista; esto, el tema):
    saturación (multiplica, 1 = la del color), brillo (-1 negro ... +1 blanco) y contraste
    (en el mezclador, luces y sombras de la franja; en la partitura, cuánto se marca la franja). */
struct TrackLook
{
    float sat = 1.0f, bri = 0.0f, con = 0.0f;
    /** Conservar el brillo / el contraste del tema (entonces bri o con no cuentan). */
    bool keepBri = false, keepCon = false;
    /** themeLuminance: la luminosidad del fondo de la zona, para keepBri (el color de la pista,
        aclarado u oscurecido hasta verse tan claro como el tema). */
    juce::Colour adjust (juce::Colour c, float themeLuminance) const noexcept;
    juce::Colour adjust (juce::Colour c) const noexcept
    {
        float h, s, v;
        c.getHSB (h, s, v);
        auto out = juce::Colour::fromHSV (h, juce::jlimit (0.0f, 1.0f, s * sat), v, c.getFloatAlpha());
        if (bri > 0.0f) out = out.interpolatedWith (juce::Colours::white, juce::jmin (1.0f, bri));
        if (bri < 0.0f) out = out.interpolatedWith (juce::Colours::black, juce::jmin (1.0f, -bri));
        return out;
    }
    bool operator== (const TrackLook& o) const noexcept { return sat == o.sat && bri == o.bri && con == o.con && keepBri == o.keepBri && keepCon == o.keepCon; }
};
void setMixerTrackLook (const TrackLook&);
const TrackLook& mixerTrackLook();

struct Tint
{
    float hue = 0.0f, sat = 0.0f, bri = 0.0f, con = 0.0f;
    // Capa de color encima del tinte (color propio de una pista en el mezclador)
    juce::Colour over;
    Blend overMode = Blend::Normal;
    float overAmount = 0.0f;

    bool hasOver() const noexcept { return overAmount > 0.001f && ! over.isTransparent(); }
    bool isNeutral() const noexcept { return sat < 0.005f && std::abs (bri) < 0.005f && std::abs (con) < 0.005f && ! hasOver(); }
    /** Color de fondo teñido (con el contraste aplicado alrededor del color de fondo base). */
    juce::Colour apply (juce::Colour c) const noexcept;
    /** Solo tono, saturación y brillo (sin contraste). */
    juce::Colour applyHsb (juce::Colour c) const noexcept;
    /** Factor para la opacidad de luces y sombras dibujadas encima (1 = sin cambio). */
    float contrastFactor() const noexcept { return juce::jlimit (0.0f, 2.0f, 1.0f + con); }
    /** El fondo de la zona es oscuro: el texto va en claro. */
    bool darkBackground() const noexcept;
    /** Color de texto legible sobre el fondo de la zona: el normal si el fondo es claro;
        si es oscuro, el mismo con el brillo invertido (negro -> casi blanco). */
    juce::Colour ink (juce::Colour normal = juce::Colours::black) const noexcept;
    bool operator== (const Tint& o) const noexcept { return hue == o.hue && sat == o.sat && bri == o.bri && con == o.con
                                                            && over == o.over && overMode == o.overMode && overAmount == o.overAmount; }
};

/** Colores de acento del tema: lo elegido (filas, menús) y el botón activo de la paleta. */
void setAccents (juce::Colour selection, juce::Colour active);
juce::Colour selectionColour();
/** El color del brillo que señala lo que cubre el audio grabado (el candado), y ese brillo: un reflejo de
    vidrio que cruza area en diagonal; progress 0..1 (fuera de él, no se ve). */
struct LockGlow
{
    juce::Colour colour { 0xffffb300 };
    float opacity = 0.35f;   // la del haz (el filo de arriba, en proporción)
    float contrast = 0.0f;   // más: con los bordes marcados (uno claro y otro oscuro); menos: más apagado
};
void setLockGlow (const LockGlow&);
void drawLockSheen (juce::Graphics& g, juce::Rectangle<float> area, float progress);
void drawLockSheen (juce::Graphics& g, juce::Rectangle<float> area, float progress, const LockGlow&);
/** Lo que ocupa el haz con ese progress (vacío si no se ve): para repintar solo eso. */
juce::Rectangle<float> lockSheenBounds (juce::Rectangle<float> area, float progress);
/** Cuánto ha avanzado el reflejo a los ms de empezar a pasar el ratón (-1 entre pasada y pasada). */
float lockSheenProgress (juce::uint32 msSinceHover);
juce::Colour activeColour();
/** La marca de mandos y deslizadores: azul de siempre, o el acento del tema. */
juce::Colour markColour();

/** Un color de texto que se lea sobre ese fondo: el mismo si ya contrasta lo bastante; si no, negro
    o blanco (el que más contraste), con la misma transparencia. */
juce::Colour readable (juce::Colour text, juce::Colour background);

/** Tinte de las ventanas y diálogos (el de la zona de las paletas): fondo, barra de título y controles. */
void setWindowTint (const Tint&);
const Tint& windowTint();
/** Tinte de los campos: cuadros de texto, listas, desplegables y casillas de número (blancos sin tinte). */
void setFieldTint (const Tint&);
const Tint& fieldTint();
/** Fondo de un campo, teñido. */
juce::Colour field();
/** Un color pensado para ir sobre el blanco de un campo (filas alternas, cabeceras), teñido como él. */
juce::Colour onField (juce::Colour colourOnWhite);
/** Texto de un campo: el normal si el campo es claro; si es oscuro, en claro. */
juce::Colour fieldInk (juce::Colour normal = juce::Colours::black);
/** ¿Va sobre un campo (dentro de una lista, o de algo marcado con markField)? Su letra y sus marcas son las del
    campo, no las de la ventana: con un tema de ventanas oscuras y campos blancos no se veían. */
bool overField (const juce::Component& c);
void markField (juce::Component& c);
/** Fondo de las ventanas y diálogos, teñido. */
juce::Colour windowFace();
/** Color de la barra de título de una ventana (activa o no), teñido. */
juce::Colour windowTitle (bool active);
/** Fondo para el constructor de una ventana: con relieve, casi opaco (la ventana queda transparente
    por fuera de las esquinas redondeadas). */
juce::Colour windowBackground();
/** Redondeo de esquinas según la forma del tema (0 = rectas, el doble = muy redondas). */
float rounded (float radius);
/** Radio de las esquinas de las ventanas sueltas, según el redondeo del tema (0 = rectas). */
float windowRadius();
/** La ventana se dibuja con esquinas redondeadas (relieve y ventana transparente por fuera). */
/** Ventanas del programa por encima de la principal, sin taparse sobre otras aplicaciones:
    en Windows, la principal es su "dueña"; en Linux y macOS, "siempre encima" (como antes). */
/** Un fondo (de ventana, de paleta...) de un color, con la textura del tema encima si la hay. */
void fillSurface (juce::Graphics& g, juce::Colour colour, juce::Rectangle<int> area = {});

/** Una textura y cómo se ve: cuál, cuánto, invertida, su zoom y el degradado que deja ver donde aclara. */
struct TextureLook
{
    int kind = 0;
    float amount = 0.0f;
    bool invert = false;
    float scale = 1.0f;
    juce::Colour from { 0xffffffff }, to { 0xffffffff };
    int gradient = 0;
    uint32_t seed = 0; // solo la nieve: por dónde empieza (cada pieza, por un sitio distinto)
    bool operator== (const TextureLook& o) const noexcept
    {
        return kind == o.kind && amount == o.amount && invert == o.invert && scale == o.scale && from == o.from && to == o.to
            && gradient == o.gradient;
    }
};
/** La de los botones y paneles (la del tema). */
TextureLook shapeTexture();
/** Las propias del fondo de la ventana (alrededor de las zonas) y del menú (la barra y los menús que se
    despliegan), aparte de la de botones y paneles. */
void setSurfaceTextures (const TextureLook& window, const TextureLook& menu);
const TextureLook& windowTexture();
const TextureLook& menuTexture();
/** Pinta esa textura sobre area si tiene alguna (y con cantidad). */
void drawSurfaceTexture (juce::Graphics& g, juce::Rectangle<float> area, const TextureLook& look);
/** Pinta la textura sobre area (con su degradado a lo largo de area), dentro del recorte actual;
    factor: más o menos fuerte que su cantidad. */
void drawTexture (juce::Graphics& g, juce::Rectangle<float> area, const TextureLook& look, float factor = 1.0f);

/** «Social»: todo lo que es relacionarse con los demás (abrir y publicar obras, temas e instrumentos
    de otros usuarios; componer en directo y ver a otros). Un mismo color y un mismo signo: tres
    personas unidas. */
constexpr juce::uint32 socialColour = 0xff7a4fe0;
void drawSocialIcon (juce::Graphics& g, juce::Rectangle<float> area, juce::Colour colour = juce::Colour (socialColour));
juce::Image socialIconImage (int size = 32);   // para los menús

/** Un botón de Social: con su signo a la izquierda y un borde de su color. */
class SocialButton : public juce::TextButton
{
public:
    using juce::TextButton::TextButton;
    void paintButton (juce::Graphics& g, bool over, bool down) override;
};
/** Textura n.º kind (1..5 las del programa, 6 la propia; 0 = ninguna), que se repite sin costura;
    invert: con lo claro y lo oscuro cambiados. */
const juce::Image& textureImage (int kind, bool invert = false);
/** La textura propia (n.º 6): de una imagen cualquiera, por su luz (lo claro aclara, lo oscuro oscurece). */
void setCustomTexture (const juce::Image& source);
void setMainWindow (juce::Component* window);
void floatAbove (juce::Component& window);
/** La ventana, entera dentro de la pantalla en la que está (sin cambiar su tamaño, salvo que no quepa). */
void keepOnScreen (juce::Component& window);
/** Windows: con la principal delante, las demás ventanas del programa encima de ella; si se
    minimiza, se esconden con ella (como harían con dueño, sin descolocarse). */
void keepAboveMainWindow();
bool roundedWindow (const juce::Component& window);

/** Ventana con esquinas redondeadas cuando el tema tiene relieve: un poco más de borde para
    que el contenido no asome por las esquinas, y la ventana transparente por fuera de ellas. */
template <class Base>
class RoundedWindow : public Base
{
public:
    template <typename... Args>
    explicit RoundedWindow (Args&&... args) : Base (std::forward<Args> (args)...)
    {
        this->getProperties().set ("ventanaConTema", true); // el tema la repinta (y la rehace al cambiar el relieve)
        this->setBackgroundColour (windowBackground());
        if (this->isOnDesktop())
            this->addToDesktop (this->getDesktopWindowStyleFlags()); // rehacer la ventana transparente
    }
   #if JUCE_MAJOR_VERSION >= 6
    juce::BorderSize<int> getBorderThickness() const override
   #else
    juce::BorderSize<int> getBorderThickness() override // JUCE de la web: sin const
   #endif
    {
        auto b = Base::getBorderThickness();
        if (roundedWindow (*this) && ! this->isFullScreen())
        {
            // Lo justo para que las esquinas cuadradas del contenido no asomen por la curva ni pisen su raya
            const float radius = windowRadius();
            const int d = (int) std::ceil (radius - juce::jmax (0.0f, radius - 1.0f) * 0.7071f);
            return { juce::jmax (d, b.getTop()), juce::jmax (d, b.getLeft()), juce::jmax (d, b.getBottom()), juce::jmax (d, b.getRight()) };
        }
        return b;
    }
};

/** Abre un diálogo como DialogWindow::LaunchOptions::launchAsync, con la barra y las esquinas del tema. */
juce::DialogWindow* launchDialog (juce::DialogWindow::LaunchOptions&);

/** Lo que puede decidir el contenido de un diálogo de launchDialog (si es también uno de estos). */
struct DialogContent
{
    virtual ~DialogContent() = default;
    /** Al cerrarlo con la X o con Esc. false: no se cierra (aún): p. ej., para preguntar antes qué
        hacer con lo que no se ha aplicado. */
    virtual bool tryToClose() { return true; }
    /** Si Esc cierra la ventana ahora mismo (no, donde Esc puede ser una tecla que se está eligiendo). */
    virtual bool escapeCloses() { return true; }
    /** Una ventana (de primer nivel) que se puede usar aunque el diálogo no deje tocar las demás: las
        que se abren desde él (la del sonido, la de un plugin...). */
    virtual bool allowsWindow (const juce::Component& topLevel) { juce::ignoreUnused (topLevel); return false; }
};

/** Un LookAndFeel que lleva el tinte de su zona (el de las zonas lo es; los hijos lo heredan). */
struct TintedLook
{
    Tint tint;
    virtual ~TintedLook() = default;
};

/** Mientras existe, las funciones de dibujo de abajo tiñen los fondos con el tinte de la zona
    de ese componente (el de su LookAndFeel, si es un TintedLook). Ponerlo al principio de paint(). */
class TintScope
{
public:
    explicit TintScope (const juce::Component& c);
    explicit TintScope (const Tint& t);
    ~TintScope();
private:
    const Tint* previous;
    Tint local;
    uint32_t previousSnow; // la nieve (tipo de brillo 4) cae distinta en cada componente, y siempre igual en el mismo
    JUCE_DECLARE_NON_COPYABLE (TintScope)
};
const Tint& currentTint();
/** Fondo teñido con el tinte actual. */
inline juce::Colour bg (juce::Colour c) { return currentTint().apply (c); }
/** Texto legible sobre el fondo actual. */
inline juce::Colour ink (juce::Colour normal = juce::Colours::black) { return currentTint().ink (normal); }

/** Marco en relieve (o hundido). Con relieve: degradado suave y bordes redondeados. */
void bevel (juce::Graphics& g, juce::Rectangle<float> r, bool sunken);
/** Un hueco relleno de un color: el fondo, con las mismas esquinas que su bisel (si no, asoman por detrás). */
void well (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour fill);
/** Texto grabado en una superficie (hundido): por dentro, el color de la superficie un poco más oscuro
    (no gris) y casi transparente; por fuera, la sombra arriba a la izquierda y la luz abajo a la
    derecha, como un hueco del tema: con relieve, las de bevel (sunken) o, con volumen «bisel», las de
    su borde (grosor y opacidad del tema); sin relieve, las líneas de siempre. `area` está en las
    coordenadas de g; si g está girado, `angle` es ese giro (para que la luz venga siempre de arriba a la
    izquierda de la pantalla). Con g.getCurrentFont(); corta con «...» si no cabe. */
void engravedText (juce::Graphics& g, const juce::String& text, juce::Rectangle<float> area, juce::Justification justification,
                   juce::Colour surface, float angle = 0.0f);
/** Fondo de un panel (franja del mezclador, barra de herramientas). */
void panel (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour base = face, bool textured = true);
/** Un LED: apagado gris, encendido con brillo y reflejo. */
void led (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour colour, bool lit);
/** Botón cuadrado de color (Mute, Solo, Rec). */
void colourButton (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour colour, bool on, bool down);
/** Botón de herramienta (barra de transporte, paleta). fill: color de fondo; pressed: hundido. */
void toolButton (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour fill, bool over, bool pressed, bool alwaysFramed);
/** Botón pegado a sus vecinos (botonera de arriba): sin hueco a los lados, solo su borde. */
void joinedButton (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour fill, bool over, bool pressed);
/** Mando giratorio. */
void knob (juce::Graphics& g, juce::Rectangle<float> r, float angle);
/** Pantalla LCD del contador. */
void lcd (juce::Graphics& g, juce::Rectangle<float> r);
/** Pieza de goma sin bordes dibujados (sombra blanda, volumen y brillo). Devuelve el cuerpo, para centrar encima. */
juce::Rectangle<float> rubberBody (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour fill, float radius, bool pressed, bool hover);
/** Una pieza de goma con la forma dada (sin sombra fuera): la pestaña elegida y su página, juntas. */
void rubberPiece (juce::Graphics& g, const juce::Path& shape, juce::Colour fill, float radius,
                  juce::Rectangle<float> reflection = {}, juce::Rectangle<float> tail = {});
/** Rectángulo donde centrar el icono de un botón de herramienta con relieve. */
juce::Rectangle<float> toolIconArea (juce::Rectangle<float> r, bool pressed);
/** Números de display de 7 segmentos, con los segmentos apagados en sombra y resplandor (dígitos y ':'). */
void sevenSegment (juce::Graphics& g, const juce::String& text, juce::Rectangle<float> area, juce::Colour colour);
/** Sombra bajo un rectángulo (solo con relieve). */
void dropShadow (juce::Graphics& g, juce::Rectangle<float> r, float radius = 4.0f);
} // namespace ss::style
