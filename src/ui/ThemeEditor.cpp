// ThemeEditor.cpp
#include "ThemeEditor.h"
#include <BinaryData.h>
#include "Style.h"
#include "../model/Song.h"
#include <juce_gui_extra/juce_gui_extra.h>

namespace ss
{
namespace
{
const juce::Colour faceColour { 0xffd4d0c8 };

/** Pista del deslizador de tono pintada con el arco iris. */
class HueLook : public juce::LookAndFeel_V4
{
public:
    HueLook()
    {
        setColourScheme (getLightColourScheme());
        setColour (juce::Slider::textBoxTextColourId, juce::Colours::black);
        setColour (juce::Slider::textBoxBackgroundColourId, juce::Colours::white);
        setColour (juce::Slider::textBoxOutlineColourId, juce::Colour (0xff808080));
    }

    void drawLinearSlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float, float,
                           juce::Slider::SliderStyle, juce::Slider&) override
    {
        auto track = juce::Rectangle<float> ((float) x, (float) y + (float) h * 0.5f - 4.0f, (float) w, 8.0f);
        juce::ColourGradient grad (juce::Colours::red, track.getX(), 0.0f, juce::Colours::red, track.getRight(), 0.0f, false);
        for (int i = 1; i < 6; ++i)
            grad.addColour (i / 6.0, juce::Colour::fromHSV ((float) i / 6.0f, 0.75f, 0.95f, 1.0f));
        g.setGradientFill (grad);
        g.fillRoundedRectangle (track, 4.0f);
        g.setColour (juce::Colours::white);
        g.fillEllipse (pos - 6.0f, track.getCentreY() - 6.0f, 12.0f, 12.0f);
        g.setColour (juce::Colour (0xff404040));
        g.drawEllipse (pos - 6.0f, track.getCentreY() - 6.0f, 12.0f, 12.0f, 1.5f);
    }
};
HueLook& hueLook()
{
    static HueLook l;
    return l;
}
} // namespace

//==============================================================================
/** Cuadro de color: clic para elegir con el selector de colores. */
class ThemeEditor::Swatch : public juce::Component, public juce::SettableTooltipClient, private juce::ChangeListener
{
public:
    Swatch (std::function<juce::Colour()> getter, std::function<void (juce::Colour)> setter)
        : get (std::move (getter)), set (std::move (setter))
    {
        setMouseCursor (juce::MouseCursor::PointingHandCursor);
        setTooltip (txt ("Clic: elegir color"));
    }
    void paint (juce::Graphics& g) override
    {
        auto r = getLocalBounds().toFloat().reduced (1.0f);
        const float alpha = isEnabled() ? 1.0f : 0.35f; // apagado (lo que es del relieve, con el aspecto plano)
        g.setColour (get().withMultipliedAlpha (alpha));
        g.fillRoundedRectangle (r, 4.0f);
        g.setColour (juce::Colour (0xff606060).withMultipliedAlpha (alpha));
        g.drawRoundedRectangle (r, 4.0f, 1.2f);
    }
    void enablementChanged() override { repaint(); }
    void mouseUp (const juce::MouseEvent&) override
    {
        if (! isEnabled())
            return;
        auto selector = std::make_unique<juce::ColourSelector> (juce::ColourSelector::showColourAtTop | juce::ColourSelector::showSliders
                                                                | juce::ColourSelector::showColourspace | juce::ColourSelector::editableColour);
        selector->setName (txt ("Color"));
        selector->setCurrentColour (get(), juce::dontSendNotification);
        selector->addChangeListener (this);
        selector->setSize (300, 380);
        juce::CallOutBox::launchAsynchronously (std::move (selector), getScreenBounds(), nullptr);
    }

private:
    void changeListenerCallback (juce::ChangeBroadcaster* source) override
    {
        if (auto* cs = dynamic_cast<juce::ColourSelector*> (source))
        {
            set (cs->getCurrentColour().withAlpha (1.0f));
            repaint();
        }
    }
    std::function<juce::Colour()> get;
    std::function<void (juce::Colour)> set;
};

//==============================================================================
/** Eslabón de cadena: abierto y gris = zona suelta; cerrado, con su color y su letra = en el grupo A, B o C.
    Cada clic pasa al grupo siguiente (suelta, A, B, C, suelta...). */
class ThemeEditor::LinkButton : public juce::Button
{
public:
    LinkButton() : juce::Button ("enlazar") {}
    int group = 0;
    static juce::Colour groupColour (int g)
    {
        static const juce::uint32 c[] = { 0xff8a8a8a, 0xff1a73e8, 0xffe07a10, 0xff1e9e4a };
        return juce::Colour (c[juce::jlimit (0, kNumLinkGroups, g)]);
    }
    static juce::String groupName (int g) { return juce::String::charToString ((juce::juce_wchar) ('A' + g - 1)); }
    void paintButton (juce::Graphics& g, bool over, bool) override
    {
        const bool on = group != 0;
        auto r = getLocalBounds().toFloat().reduced (3.0f);
        if (over)
        {
            g.setColour (juce::Colours::black.withAlpha (0.08f));
            g.fillRoundedRectangle (r, 4.0f);
        }
        const auto c = r.getCentre();
        const float w = juce::jmin (r.getWidth(), r.getHeight() * 1.6f) * 0.42f, h = w * 0.62f;
        const float gap = on ? -w * 0.18f : w * 0.12f; // juntos (solapados) o separados
        const float shift = on ? -6.0f : 0.0f; // con grupo, la cadena a la izquierda y la letra a la derecha
        g.setColour (groupColour (group));
        g.drawRoundedRectangle (juce::Rectangle<float> (w, h).withCentre ({ c.x + shift - w * 0.5f - gap * 0.5f, c.y }), h * 0.5f, 2.0f);
        g.drawRoundedRectangle (juce::Rectangle<float> (w, h).withCentre ({ c.x + shift + w * 0.5f + gap * 0.5f, c.y }), h * 0.5f, 2.0f);
        if (on)
        {
            g.setFont (juce::FontOptions (12.0f, juce::Font::bold));
            g.drawText (groupName (group), juce::Rectangle<float> (r.getRight() - 11.0f, r.getY(), 11.0f, r.getHeight()),
                        juce::Justification::centred);
        }
    }
};

//==============================================================================
class ThemeEditor::Tabs : public juce::TabbedButtonBar
{
public:
    // Con relieve, la pestaña elegida y su página son una sola pieza: la dibuja el editor (debajo),
    // y la pestaña solo pone su nombre
    explicit Tabs (ThemeEditor& e) : juce::TabbedButtonBar (TabsAtTop), editor (e) { getProperties().set ("piezaUnida", true); }
    void currentTabChanged (int index, const juce::String&) override { editor.showPage (index); }
private:
    ThemeEditor& editor;
};

//==============================================================================
/** Zoom de una textura y el degradado que deja ver donde aclara (dos colores y la dirección). */
class ThemeEditor::TextureExtras : public juce::Component
{
public:
    TextureExtras (float& s, juce::Colour& f, juce::Colour& t, int& d, std::function<void()> onChange)
        : scale (&s), from (&f), to (&t), direction (&d), changed (std::move (onChange)),
          fromSwatch ([this] { return *from; }, [this] (juce::Colour c) { *from = c; changed(); }),
          toSwatch ([this] { return *to; }, [this] (juce::Colour c) { *to = c; changed(); })
    {
        zoomLabel.setText (txt ("Zoom"), juce::dontSendNotification);
        zoom.setSliderStyle (juce::Slider::LinearHorizontal);
        zoom.setTextBoxStyle (juce::Slider::TextBoxRight, false, 52, 20);
        zoom.setRange (25.0, 400.0, 1.0);
        zoom.setSkewFactorFromMidPoint (100.0);
        zoom.setTextValueSuffix ("%");
        zoom.setDoubleClickReturnValue (true, 100.0);
        zoom.setTooltip (txt ("El tamaño de la textura: 100% = a su tamaño (doble clic: 100%)"));
        zoom.onValueChange = [this] { if (! quiet) { *scale = (float) zoom.getValue() / 100.0f; changed(); } };
        lightLabel.setText (txt ("Deja ver"), juce::dontSendNotification);
        lightLabel.setTooltip (txt ("El color de lo que aclara la textura: un degradado de un color a otro (blanco y blanco: como siempre)"));
        arrow.setText (juce::String::fromUTF8 ("\xe2\x86\x92"), juce::dontSendNotification);
        arrow.setJustificationType (juce::Justification::centred);
        arrow.setFont (juce::FontOptions (18.0f));
        fromSwatch.setTooltip (txt ("Clic: el color con que empieza el degradado"));
        toSwatch.setTooltip (txt ("Clic: el color con que acaba el degradado"));
        way.addItemList ({ txt ("De arriba abajo"), txt ("De izquierda a derecha"), txt ("En diagonal, hacia abajo"),
                           txt ("En diagonal, hacia arriba"), txt ("Del centro afuera") }, 1);
        way.setTooltip (txt ("Hacia dónde va el degradado (en cada botón o panel; en el papel, a lo largo de lo que se ve)"));
        way.onChange = [this] { if (! quiet) { *direction = way.getSelectedItemIndex(); changed(); } };
        for (auto* c : std::initializer_list<juce::Component*> { &zoomLabel, &zoom, &lightLabel, &fromSwatch, &arrow, &toSwatch, &way })
            addAndMakeVisible (c);
        refresh();
    }
    void refresh()
    {
        const juce::ScopedValueSetter<bool> svs (quiet, true);
        zoom.setValue (*scale * 100.0, juce::dontSendNotification);
        way.setSelectedItemIndex (juce::jlimit (0, 4, *direction), juce::dontSendNotification);
        way.setEnabled (*from != *to);
        fromSwatch.repaint();
        toSwatch.repaint();
    }
    /** Otra textura (la del papel, la del fondo o la del menú: se edita una cada vez). */
    void bind (style::TextureLook& l)
    {
        scale = &l.scale; from = &l.from; to = &l.to; direction = &l.gradient;
        refresh();
    }
    /** labelWidth: lo que ocupan las etiquetas de la izquierda en esa página (para que se alinee). */
    void layout (int labelWidth) { labelW = labelWidth; resized(); }
    void resized() override
    {
        auto r = getLocalBounds();
        zoomLabel.setBounds (r.removeFromLeft (labelW));
        zoom.setBounds (r.removeFromLeft (juce::jmin (200, r.getWidth() / 3)).reduced (0, 5));
        r.removeFromLeft (16);
        lightLabel.setBounds (r.removeFromLeft (70));
        fromSwatch.setBounds (r.removeFromLeft (40).reduced (2, 4));
        arrow.setBounds (r.removeFromLeft (20));
        toSwatch.setBounds (r.removeFromLeft (40).reduced (2, 4));
        r.removeFromLeft (8);
        way.setBounds (r.removeFromLeft (juce::jmin (190, r.getWidth())).reduced (0, 3));
    }

private:
    float* scale;
    juce::Colour* from;
    juce::Colour* to;
    int* direction;
    std::function<void()> changed;
    bool quiet = false;
    int labelW = 130;
    juce::Label zoomLabel, lightLabel, arrow;
    juce::Slider zoom;
    Swatch fromSwatch, toSwatch;
    juce::ComboBox way;
};

void ThemeEditor::fillTextureList (juce::ComboBox& box)
{
    // Por familias (el número de cada una no cambia: es el que guardan los temas)
    static const char* families[] = { "Varias", "Papel", "Grano", "Metal", "Madera", "Nieve" };
    box.addItem (txt (style::textureLabel (0)), 1);
    for (int family : { 1, 4, 3, 2, 5, 0 })
    {
        box.addSectionHeading (txt (families[family]));
        for (int i = 1; i < style::Shape::numTextures; ++i)
            if (style::textureFamily (i) == family && i != style::Shape::customTexture)
                box.addItem (txt (style::textureLabel (i)), i + 1);
    }
    box.addSeparator();
    box.addItem (txt (style::textureLabel (style::Shape::customTexture)), style::Shape::customTexture + 1);
}

ThemeEditor::ThemeEditor (Theme& t, juce::File themesFolder, juce::File imagesFolder, std::function<void()> change,
                          std::function<void()> preview)
    : theme (t), folder (std::move (themesFolder)), images (std::move (imagesFolder)), onChange (std::move (change)),
      onPreview (std::move (preview))
{
    auto title = [this] (juce::Label& l, const juce::String& text)
    {
        l.setText (text, juce::dontSendNotification);
        l.setFont (juce::FontOptions (15.0f, juce::Font::bold));
        addAndMakeVisible (l);
    };
    auto plain = [this] (juce::Label& l, const juce::String& text)
    {
        l.setText (text, juce::dontSendNotification);
        l.setFont (juce::FontOptions (14.0f));
        addAndMakeVisible (l);
    };
    title (listTitle, txt ("Temas"));
    title (zonesTitle, txt ("Color de cada zona"));
    title (backTitle, txt ("Fondo y partitura"));
    plain (hueHead, "Tono");
    plain (linkHead, "Enlazar");
    linkHead.setJustificationType (juce::Justification::centred);
    linkHead.setFont (juce::FontOptions (12.0f));
    plain (satHead, txt ("Saturación"));
    plain (briHead, "Brillo");
    plain (conHead, "Contraste");
    plain (zoomHead, txt ("Tamaño"));
    zoomHead.setTooltip (txt ("Lo grande que se ve cada zona (también con Ctrl+rueda sobre ella). Se guarda con el tema"));
    plain (scoreZoomLabel, txt ("Partitura"));
    auto zoomSlider = [this] (juce::Slider& s, const juce::String& key, double lo, double hi)
    {
        s.setSliderStyle (juce::Slider::LinearBar); // un número que se arrastra (o se escribe)
        s.setTextBoxStyle (juce::Slider::TextBoxLeft, false, 64, 22);
        s.setColour (juce::Slider::trackColourId, juce::Colour (0x553a7bd5)); // la barra, suave: el número se lee
        s.setRange (lo, hi, 5.0);
        s.setTextValueSuffix (" %");
        s.setTooltip (txt ("Tamaño de la zona (Ctrl+rueda sobre ella hace lo mismo). Se guarda con el tema"));
        s.onValueChange = [this, &s, key] { if (! updating && setZoom) { setZoom (key, s.getValue() / 100.0); modified = true; showKeepState(); } };
        addAndMakeVisible (s);
    };
    zoomSlider (scoreZoom, "partitura", 30.0, 300.0);
    for (auto* l : { &hueHead, &satHead, &briHead, &conHead, &zoomHead })
        l->setJustificationType (juce::Justification::centred);
    plain (windowLabel, txt ("Fondo de la ventana"));
    plain (paperLabel, txt ("Papel de la partitura"));
    plain (scoreLabel, txt ("Partitura"));
    plain (staffLabel, txt ("Pentagrama"));
    plain (notesLabel, txt ("Notas y símbolos"));
    plain (textLabel, txt ("Texto y letra"));
    plain (imageLabel, txt ("Imagen tras la partitura"));
    plain (imageName, {});
    imageName.setAlpha (0.72f); // (más suave que el texto normal, con el color del tema)
    plain (opacityLabel, txt ("Opacidad de la imagen"));
    plain (modeLabel, txt ("Cómo se coloca"));
    plain (alignLabel, txt ("Alineada"));
    plain (hint, txt ("Tono: qué color. Saturación: cuánto color toman los grises (0 = ninguno). "
                      "Brillo: más claro o más oscuro. Contraste: luces, sombras y bordes más (o menos) marcados. "
                      "Solo cambian los fondos: textos e iconos se quedan como son (en claro sobre fondo oscuro). "
                      "Un clic en un tema lo prueba; doble clic (o Aceptar) se queda con él. "
                      "Los cambios se ven al momento; con Aceptar o al cerrar se guardan como tema nuevo (o se descartan)."));
    hint.setFont (juce::FontOptions (13.0f));
    hint.setAlpha (0.72f);
    hint.setJustificationType (juce::Justification::topLeft);
    hint.setMinimumHorizontalScale (1.0f);

    list.setModel (this);
    list.setRowHeight (24);
    list.setOutlineThickness (1); // (su color, el de los campos: lo pone el aspecto del programa, en un solo sitio)
    addAndMakeVisible (list);

    auto button = [this] (juce::TextButton& b, const juce::String& text, std::function<void()> fn, const juce::String& tip = {})
    {
        b.setButtonText (text);
        b.onClick = std::move (fn);
        if (tip.isNotEmpty()) b.setTooltip (tip);
        addAndMakeVisible (b);
    };
    button (use, txt ("Aceptar"), [this] { useSelected(); },
            txt ("Quedarse con el tema (el elegido, o el que has cambiado: entonces se guarda con un nombre) y cerrar"));
    // Tus temas (la lista)
    button (saveAsButton, txt ("Guardar como..."), [this] { saveAs(); }, txt ("Guardar el tema actual en tu lista, con un nombre nuevo"));
    button (updateButton, txt ("Actualizar"), [this] { updateSelected(); },
            txt ("Guardar los cambios en el tema elegido de tu lista (el mismo nombre). Si lo compartes, pregunta si publicar la versión nueva"));
    button (remove, "Eliminar", [this] { deleteSelected(); }, txt ("Quitar de tu lista el tema elegido (los de fábrica no se pueden quitar)"));
    // Archivos .tema (para llevarlos a otro equipo, mandarlos...)
    button (import, txt ("Importar..."), [this] { importTheme(); }, txt ("Añadir a tu lista un tema desde un archivo"));
    button (exportButton, txt ("Exportar..."), [this] { exportTheme(); }, txt ("Guardar el tema actual en un archivo (con sus imágenes dentro)"));
    // El escaparate (lo compartido)
    button (fromLibraryButton, txt ("Explorar"), [this] { if (onLibrary) onLibrary (false); },
            txt ("Ver los temas de Social (los tuyos y los de otros): al elegir uno, se prueba"));
    button (shareButton, txt ("Publicar..."), [this] { if (onLibrary) onLibrary (true); },
            txt ("Poner el tema actual en Social, para que otros lo usen"));
    plain (fileLabel, txt ("Local"));
    plain (shareHeader, txt ("Compartir"));
    shareHeader.setJustificationType (juce::Justification::centredRight);
    shareHeader.setTooltip (txt ("Marca un tema tuyo para exponerlo en Social: los demás lo podrán agregar a su lista"));
    plain (showcaseLabel, txt ("Social"));
    button (chooseImageButton, txt ("Elegir..."), [this] { chooseImage(); });
    button (clearImage, "Quitar", [this] { theme.imageFile = {}; changed(); });
    button (classic, txt ("Resetear"), [this]
    {
        // Vuelta a lo más sencillo: el Clásico, plano (sin relieve), como el MIDISOFT Recording Session de siempre
        theme = Theme();
        theme.relief = false;
        theme.shape.texture = 0;
        changed (false);
    }, txt ("Volver a un tema plano, como el MIDISOFT Recording Session clásico"));
    // Que no se confunda con los demás: letra roja oscura, en cursiva no (JUCE no deja), con borde propio
    classic.setColour (juce::TextButton::textColourOffId, juce::Colour (0xffb02a2a));
    classic.setColour (juce::TextButton::buttonColourId, juce::Colour (0xfff3e6e6));

    for (int i = 0; i < kNumThemeZones; ++i)
    {
        auto& row = rows[(size_t) i];
        row.zoomKey = i == (int) ThemeZone::Palettes ? "paleta" : i == (int) ThemeZone::Mixer ? "mezclador"
                    : i == (int) ThemeZone::Toolbar ? "barra" : "";
        if (row.zoomKey.isNotEmpty())
        {
            zoomSlider (row.zoom, row.zoomKey, row.zoomKey == "barra" ? 70.0 : 60.0, 200.0);
            // Doble clic: su tamaño de partida (el de las proporciones de Midisoft)
            row.zoom.setDoubleClickReturnValue (true, 100.0 * (row.zoomKey == "barra" ? DefaultSizes::toolbar
                                                              : row.zoomKey == "mezclador" ? DefaultSizes::mixer : DefaultSizes::palette));
        }
        if (i == (int) ThemeZone::LockGlow)
        {
            auto& s = row.zoom;
            s.setSliderStyle (juce::Slider::LinearBar);
            s.setTextBoxStyle (juce::Slider::TextBoxLeft, false, 64, 22);
            s.setColour (juce::Slider::trackColourId, juce::Colour (0x553a7bd5));
            s.setRange (5.0, 100.0, 1.0);
            s.setTextValueSuffix (" %");
            s.setDoubleClickReturnValue (true, 35.0);
            s.setTooltip (txt ("Opacidad del brillo (doble clic: 35 %)"));
            s.onValueChange = [this, &row] { if (! updating) { theme.lockGlowOpacity = (float) row.zoom.getValue() / 100.0f; changed(); showGlow (nullptr); } };
            addAndMakeVisible (s);
        }
        else if (i >= (int) ThemeZone::MarksEffect)
        {
            row.weightIndex = i - (int) ThemeZone::MarksEffect;
            auto& s = row.zoom;
            s.setSliderStyle (juce::Slider::LinearBar);
            s.setTextBoxStyle (juce::Slider::TextBoxLeft, false, 64, 22);
            s.setColour (juce::Slider::trackColourId, juce::Colour (0x553a7bd5));
            s.setRange (50.0, 400.0, 5.0);
            s.setTextValueSuffix (" %");
            s.setDoubleClickReturnValue (true, 100.0);
            s.setTooltip (txt ("Grosor de estos símbolos en la partitura (100 % = normal; doble clic)"));
            s.onValueChange = [this, &row] { if (! updating) { theme.markWeight[(size_t) row.weightIndex] = (float) row.zoom.getValue() / 100.0f; changed(); } };
            addAndMakeVisible (s);
        }
        plain (row.label, txt (Theme::zoneName ((ThemeZone) i)));
        // El nombre (y su muestra de color) se arrastra a otra zona para copiarle los ajustes;
        // con clic derecho, copiar y pegar
        row.label.setInterceptsMouseClicks (false, false);
        row.label.setTooltip (txt ("Arrastra el nombre a otra zona para copiarle estos ajustes. Clic derecho: copiar y pegar"));
        auto setup = [this] (juce::Slider& s, double lo, double hi, const juce::String& suffix)
        {
            s.setSliderStyle (juce::Slider::LinearHorizontal);
            s.setTextBoxStyle (juce::Slider::TextBoxRight, false, 46, 20);
            s.setRange (lo, hi, 1.0);
            s.setTextValueSuffix (suffix);
            addAndMakeVisible (s);
        };
        setup (row.hue, 0, 360, txt ("°"));
        setup (row.sat, 0, 100, "%");
        setup (row.bri, -100, 100, "");
        setup (row.con, -100, 100, "");
        row.hue.setLookAndFeel (&hueLook());
        // Las zonas enlazadas comparten solo lo que se toca: al mover un parámetro, ese (y solo ese) pasa a
        // valer lo mismo en las demás de su grupo; los otros se quedan como estén en cada una
        auto onValue = [this, i] (int which)
        {
            if (updating) return;
            auto& z = theme.zones[(size_t) i];
            z.hue = (float) rows[(size_t) i].hue.getValue();
            z.sat = (float) rows[(size_t) i].sat.getValue() / 100.0f;
            z.bri = (float) rows[(size_t) i].bri.getValue() / 100.0f;
            z.con = (float) rows[(size_t) i].con.getValue() / 100.0f;
            if (const int grp = theme.link[(size_t) i]; grp != 0)
            {
                for (int j = 0; j < kNumThemeZones; ++j)
                    if (j != i && theme.link[(size_t) j] == grp)
                    {
                        auto& o = theme.zones[(size_t) j];
                        if (which == 0) o.hue = z.hue;
                        else if (which == 1) o.sat = z.sat;
                        else if (which == 2) o.bri = z.bri;
                        else o.con = z.con;
                    }
            }
            changed(); // (refresca también las enlazadas)
            if (i == (int) ThemeZone::LockGlow) showGlow (nullptr);
        };
        row.link = std::make_unique<LinkButton>();
        row.link->setTooltip (txt ("Enlazar: cada clic pasa al grupo siguiente (suelta, A, B, C). "
                                   "Al enlazar no cambia nada; al mover un parámetro (tono, saturación, brillo o contraste), ese, y solo ese, "
                                   "pasa a valer lo mismo en las demás zonas del grupo"));
        row.link->onClick = [this, i]
        {
            if (updating) return;
            auto& button = static_cast<LinkButton&> (*rows[(size_t) i].link);
            const int grp = (button.group + 1) % (kNumLinkGroups + 1);
            button.group = grp;
            // (al entrar en un grupo no cambia nada: se igualan solo en lo que luego se toque)
            theme.link[(size_t) i] = grp;
            changed();
        };
        addAndMakeVisible (*row.link);
        row.hue.onValueChange = [onValue] { onValue (0); };
        row.sat.onValueChange = [onValue] { onValue (1); };
        row.bri.onValueChange = [onValue] { onValue (2); };
        row.con.onValueChange = [onValue] { onValue (3); };
    }

    // Pistas con color propio (el tono lo pone cada pista)
    title (trackTitle, txt ("Pistas con color propio: el tono es el de cada pista; el resto, del tema"));
    plain (trackSatHead, txt ("Saturación"));
    plain (trackBriHead, "Brillo");
    plain (trackConHead, "Contraste");
    for (auto* l : { &trackSatHead, &trackBriHead, &trackConHead })
        l->setJustificationType (juce::Justification::centred);
    static const char* trackRowNames[] = { "Mezclador (su franja)", "Partitura (pista en edición)" };
    static const char* trackRowTips[] = {
        "La franja del mezclador de una pista con color: el tono es el suyo; esto decide saturación, brillo y contraste "
        "(luces y sombras de la franja). Cómo se funde con el tema, en el menú de la pista",
        "El velo de la pista en edición en la partitura, si la pista tiene color: con su tono; esto decide saturación, "
        "brillo y contraste (cuánto se marca el velo). En el piano roll, ese velo es el fondo, y las barras de la pista "
        "llevan su tono con esta saturación y este brillo" };
    for (int k = 0; k < 2; ++k)
    {
        auto& tr = trackRows[(size_t) k];
        plain (tr.label, txt (trackRowNames[k]));
        tr.label.setTooltip (txt (trackRowTips[k]));
        plain (tr.hueNote, txt ("el de la pista"));
        tr.hueNote.setAlpha (0.65f);
        tr.hueNote.setJustificationType (juce::Justification::centred);
        auto setupT = [this] (juce::Slider& sl, double lo, double hi, const juce::String& suffix)
        {
            sl.setSliderStyle (juce::Slider::LinearHorizontal);
            sl.setTextBoxStyle (juce::Slider::TextBoxRight, false, 46, 20);
            sl.setRange (lo, hi, 1.0);
            sl.setTextValueSuffix (suffix);
            addAndMakeVisible (sl);
        };
        setupT (tr.sat, 0, 200, "%");
        setupT (tr.bri, -100, 100, "");
        setupT (tr.con, -100, 100, "");
        tr.sat.setTooltip (txt ("Saturación del color de la pista (100% = la suya; 0 = gris; 200% = más viva)"));
        tr.bri.setTooltip (txt ("Brillo del color de la pista (-100 negro ... +100 blanco)"));
        tr.con.setTooltip (k == 0 ? txt ("Contraste de la franja: luces, sombras y bordes más o menos marcados")
                                  : txt ("Cuánto se marca el velo de la pista en edición (0 = como el azul de siempre)"));
        auto onValue = [this, k]
        {
            if (updating) return;
            auto& tr2 = trackRows[(size_t) k];
            auto& l = k == 0 ? theme.trackMixer : theme.trackScore;
            l.sat = (float) tr2.sat.getValue() / 100.0f;
            l.bri = (float) tr2.bri.getValue() / 100.0f;
            l.con = (float) tr2.con.getValue() / 100.0f;
            changed();
        };
        tr.sat.onValueChange = onValue;
        tr.bri.onValueChange = onValue;
        tr.con.onValueChange = onValue;
    }
    keepBri.setButtonText (txt ("El del tema"));
    keepCon.setButtonText (txt ("El del tema"));
    keepBri.setTooltip (txt ("Cada franja, con su color pero tan clara (u oscura) como el fondo del mezclador en el tema; "
                             "el deslizador de brillo deja de contar"));
    keepCon.setTooltip (txt ("Las luces, sombras y bordes de las franjas, como los del tema; el deslizador de contraste deja de contar"));
    for (auto* b : { &keepBri, &keepCon })
    {
        b->onClick = [this]
        {
            if (updating) return;
            theme.trackMixer.keepBri = keepBri.getToggleState();
            theme.trackMixer.keepCon = keepCon.getToggleState();
            showKeepState();
            changed();
        };
        addAndMakeVisible (*b);
    }

    // Relieve y forma
    title (shapeTitle, txt ("Forma de las piezas"));
    reliefToggle.setButtonText (txt ("Con relieve (3D): botones, mandos y paneles con volumen, brillo y sombra"));
    reliefToggle.setTooltip (txt ("Sin marcar: aspecto plano, con su redondeo y su textura; el volumen, el brillo y la sombra son del relieve. Es parte del tema"));
    reliefToggle.onClick = [this] { if (! updating) { theme.relief = reliefToggle.getToggleState(); showSpotControls(); changed(); } };
    addAndMakeVisible (reliefToggle);
    static const char* shapeNames[] = { "Redondeo", "Brillo", "Dureza del brillo", "Sombra", "Volumen" };
    static const char* shapeTips[] = { "0 = esquinas rectas; 100 = normal; 300 = muy redondo",
                                       "Cuánto brillo tienen botones, LEDs y mandos (0 = mate)",
                                       "0 = brillo difuminado; 100 = borde nítido, como charol",
                                       "Sombras bajo las piezas (0 = ninguna; 200 = el doble)",
                                       "Cuánto volumen tienen las piezas (0 = plano; 200 = el doble); cómo es, en «Tipo de volumen»" };
    static const double maxima[] = { 300, 100, 100, 200, 200 };
    for (size_t i = 0; i < shapeSliders.size(); ++i)
    {
        plain (shapeLabels[i], txt (shapeNames[i]));
        auto& s = shapeSliders[i];
        s.setSliderStyle (juce::Slider::LinearHorizontal);
        s.setTextBoxStyle (juce::Slider::TextBoxRight, false, 46, 20);
        s.setRange (0, maxima[i], 1);
        s.setTooltip (txt (shapeTips[i]));
        s.onValueChange = [this]
        {
            if (updating) return;
            theme.shape.roundness = (float) shapeSliders[0].getValue() / 100.0f;
            theme.shape.gloss = (float) shapeSliders[1].getValue() / 100.0f;
            theme.shape.hardness = (float) shapeSliders[2].getValue() / 100.0f;
            theme.shape.shadow = (float) shapeSliders[3].getValue() / 100.0f;
            theme.shape.depth = (float) shapeSliders[4].getValue() / 100.0f;
            changed();
        };
        addAndMakeVisible (s);
    }

    // Otras formas de hacer el volumen y el brillo
    plain (volumeStyleLabel, txt ("Tipo de volumen"));
    plain (glossStyleLabel, txt ("Tipo de brillo"));
    volumeStyleBox.addItemList ({ txt ("Degradado (claro arriba)"), txt ("Cojín (abombado)"), txt ("Cóncavo (claro abajo)"),
                                  txt ("Bisel (plano con bordes)") }, 1);
    glossStyleBox.addItemList ({ txt ("Franja arriba"), txt ("Reflejo en diagonal"), txt ("Punto de luz"),
                                 txt ("Línea de luz arriba"), txt ("Nieve acumulada"), txt ("Cristal (media luna)"),
                                 txt ("Satinado (banda de metal)"), txt ("Doble (arriba y rebote abajo)"), txt ("Destellos en diagonal") }, 1);
    plain (edgeStyleLabel, txt ("Borde"));
    edgeStyleBox.addItemList ({ txt ("Sin más"), txt ("Canto de luz"), txt ("Contorno"), txt ("Chaflán"), txt ("Hundido") }, 1);
    edgeStyleBox.setTooltip (txt ("Cómo se remata el borde de botones, mandos y piezas, además del volumen; su grosor, su opacidad y su degradado, en «Grosor del borde» y los de al lado. Con «Contorno», su color se elige en el cuadro de la derecha"));
    edgeStyleBox.onChange = [this]
    {
        if (updating) return;
        theme.shape.edgeStyle = juce::jmax (0, edgeStyleBox.getSelectedItemIndex());
        // Un borde que no se ve no es lo que se ha elegido: los temas que no usan el bisel tienen la opacidad del
        // borde a cero (el de fábrica, por ejemplo), y al elegir un borde no pasaba nada. Se pone la normal
        if (theme.shape.edgeStyle != 0 && theme.shape.volumeStyle != 3 && theme.shape.bevelOpacity < 0.05f)
            theme.shape.bevelOpacity = 0.55f;
        changed();
    };
    addAndMakeVisible (edgeStyleBox);
    // El color del brillo y el del contorno: cada uno el suyo, sin que uno arrastre al otro
    glossSwatch = std::make_unique<Swatch> ([this] { return theme.shape.glossColour; }, [this] (juce::Colour c) { theme.shape.glossColour = c; changed(); });
    glossSwatch->setTooltip (txt ("Clic: el color del brillo (blanco: como siempre). Vale para todos los tipos de brillo; cuánto se ve, en «Brillo»"));
    addAndMakeVisible (*glossSwatch);
    edgeSwatch = std::make_unique<Swatch> ([this] { return theme.shape.edgeColour; }, [this] (juce::Colour c) { theme.shape.edgeColour = c; changed(); });
    edgeSwatch->setTooltip (txt ("Clic: el color del contorno (negro: como siempre); cuánto se ve, en «Opacidad del borde»; su grosor, en «Grosor del borde»"));
    addChildComponent (*edgeSwatch);
    volumeStyleBox.setTooltip (txt ("Cómo se ve el volumen de botones y piezas; «Volumen» dice cuánto"));
    glossStyleBox.setTooltip (txt ("Cómo es el brillo de botones y piezas; «Brillo» y «Dureza del brillo» dicen cuánto y lo nítido (con nieve: cuánta hay y si su borde es de polvo o definido). Su color, en el cuadro de la derecha"));
    for (auto* box : { &volumeStyleBox, &glossStyleBox })
    {
        box->onChange = [this]
        {
            if (updating) return;
            theme.shape.volumeStyle = juce::jmax (0, volumeStyleBox.getSelectedItemIndex());
            theme.shape.glossStyle = juce::jmax (0, glossStyleBox.getSelectedItemIndex());
            changed();
        };
        addAndMakeVisible (*box);
    }

    // Punto de luz
    plain (spotSizeLabel, txt ("Tamaño del punto"));
    plain (spotAnchorLabel, txt ("Anclaje"));
    plain (spotXLabel, txt ("Desplaz. horizontal"));
    plain (spotYLabel, txt ("Desplaz. vertical"));
    spotAnchor.addItemList ({ txt ("Arriba a la izquierda"), txt ("Arriba en el centro"), txt ("Arriba a la derecha"),
                              txt ("En el centro a la izquierda"), txt ("En el centro"), txt ("En el centro a la derecha"),
                              txt ("Abajo a la izquierda"), txt ("Abajo en el centro"), txt ("Abajo a la derecha") }, 1);
    spotSize.setRange (20.0, 300.0, 1.0);
    spotX.setRange (-100.0, 100.0, 1.0);
    spotY.setRange (-100.0, 100.0, 1.0);
    spotSize.setTooltip (txt ("Tamaño del punto de luz (100 = normal)"));
    spotX.setTooltip (txt ("Mueve el punto de luz a la izquierda (-) o a la derecha (+) desde su anclaje"));
    spotY.setTooltip (txt ("Mueve el punto de luz hacia arriba (-) o hacia abajo (+) desde su anclaje"));
    for (auto* sl : { &spotSize, &spotX, &spotY })
    {
        sl->setSliderStyle (juce::Slider::LinearHorizontal);
        sl->setTextBoxStyle (juce::Slider::TextBoxRight, false, 46, 20);
        sl->onValueChange = [this]
        {
            if (updating) return;
            theme.shape.spotSize = (float) spotSize.getValue() / 100.0f;
            theme.shape.spotX = (float) spotX.getValue() / 100.0f;
            theme.shape.spotY = (float) spotY.getValue() / 100.0f;
            changed();
        };
        addChildComponent (*sl);
    }
    spotAnchor.onChange = [this]
    {
        if (updating) return;
        theme.shape.spotAnchor = juce::jmax (0, spotAnchor.getSelectedItemIndex());
        changed();
    };
    addChildComponent (spotAnchor);
    for (auto* l : { &spotSizeLabel, &spotAnchorLabel, &spotXLabel, &spotYLabel })
        addChildComponent (*l);

    // Líneas del bisel (con el tipo de volumen «Bisel») y textura de la superficie
    plain (bevelWidthLabel, txt ("Grosor del borde"));
    plain (bevelOpacityLabel, txt ("Opacidad del borde"));
    plain (bevelFadeLabel, txt ("Degradado del borde"));
    plain (textureLabel, txt ("Textura"));
    plain (textureAmountLabel, txt ("Cantidad de textura"));
    bevelWidth.setRange (0.5, 6.0, 0.1);
    bevelOpacity.setRange (0.0, 100.0, 1.0);
    bevelFade.setRange (0.0, 100.0, 1.0);
    textureAmount.setRange (0.0, 100.0, 1.0);
    bevelWidth.setTooltip (txt ("Grosor de las líneas de luz y de sombra del bisel, en píxeles"));
    bevelOpacity.setTooltip (txt ("Lo que se ven las líneas del bisel: 0 = nada (transparentes), 100 = del todo"));
    bevelFade.setTooltip (txt ("0 = la línea es igual de fuerte en todo su grosor; 100 = fuerte en el borde y se desvanece hacia dentro"));
    textureAmount.setTooltip (txt ("Cuánto se nota la textura sobre botones y paneles"));
    for (auto* sl : { &bevelWidth, &bevelOpacity, &bevelFade, &textureAmount })
    {
        sl->setSliderStyle (juce::Slider::LinearHorizontal);
        sl->setTextBoxStyle (juce::Slider::TextBoxRight, false, 46, 20);
        sl->onValueChange = [this]
        {
            if (updating) return;
            theme.shape.bevelWidth = (float) bevelWidth.getValue();
            theme.shape.bevelOpacity = (float) bevelOpacity.getValue() / 100.0f;
            theme.shape.bevelFade = (float) bevelFade.getValue() / 100.0f;
            theme.shape.textureAmount = (float) textureAmount.getValue() / 100.0f;
            changed();
        };
    }
    for (auto* sl : { &bevelWidth, &bevelOpacity, &bevelFade })
        addChildComponent (*sl);
    for (auto* l : { &bevelWidthLabel, &bevelOpacityLabel, &bevelFadeLabel })
        addChildComponent (*l);
    fillTextureList (textureBox);
    textureBox.setTooltip (txt ("Una textura sobre la superficie de botones, mandos y paneles"));
    textureBox.onChange = [this]
    {
        if (updating) return;
        const int kind = juce::jmax (0, textureBox.getSelectedId() - 1);
        if (kind == style::Shape::customTexture && theme.textureFile.isEmpty())
        {
            // La propia, sin imagen todavía: se elige (si no, se queda la de antes)
            chooseTextureImage ([this] (bool chosen)
            {
                if (chosen) theme.shape.texture = style::Shape::customTexture;
                changed();
            });
            return;
        }
        theme.shape.texture = kind;
        changed();
    };
    textureInvert.setButtonText (txt ("Invertida"));
    textureInvert.setTooltip (txt ("Lo que aclaraba, oscurece; y lo que oscurecía, aclara"));
    textureInvert.onClick = [this] { if (! updating) { theme.shape.textureInvert = textureInvert.getToggleState(); changed(); } };
    textureImageButton.setButtonText (txt ("Imagen..."));
    textureImageButton.setTooltip (txt ("La imagen de la textura propia (cuenta su luz: lo claro aclara, lo oscuro oscurece; se repite como un mosaico)"));
    textureImageButton.onClick = [this] { chooseTextureImage ([this] (bool chosen) { if (chosen) { theme.shape.texture = style::Shape::customTexture; } changed(); }); };
    paperTextureInvert.setButtonText (txt ("Invertida"));
    paperTextureInvert.setTooltip (txt ("Lo que aclaraba, oscurece; y lo que oscurecía, aclara"));
    paperTextureInvert.onClick = [this] { if (! updating) { editedSurface().invert = paperTextureInvert.getToggleState(); changed(); } };
    paperTextureImageButton.setButtonText (txt ("Imagen..."));
    paperTextureImageButton.setTooltip (txt ("La imagen de la textura propia (la misma para botones, papel, fondo y menú)"));
    paperTextureImageButton.onClick = [this] { chooseTextureImage ([this] (bool chosen) { if (chosen) { editedSurface().kind = style::Shape::customTexture; } changed(); }); };
    shapeExtras = std::make_unique<TextureExtras> (theme.shape.textureScale, theme.shape.textureFrom, theme.shape.textureTo,
                                                   theme.shape.textureGradient, [this] { changed(); shapeExtras->refresh(); });
    {
        auto& l = editedSurface();
        paperExtras = std::make_unique<TextureExtras> (l.scale, l.from, l.to, l.gradient, [this] { changed(); paperExtras->refresh(); });
    }
    addChildComponent (*shapeExtras);
    addChildComponent (*paperExtras);
    // El contador de la barra (display de LEDs): su tono, e invertido
    ledLabel.setText (txt ("Contador (LEDs):"), juce::dontSendNotification);
    ledHue.setSliderStyle (juce::Slider::LinearHorizontal);
    ledHue.setTextBoxStyle (juce::Slider::TextBoxRight, false, 46, 20);
    ledHue.setRange (0.0, 360.0, 1.0);
    ledHue.setTextValueSuffix (txt ("°"));
    ledHue.setLookAndFeel (&hueLook());
    ledHue.setTooltip (txt ("El color de las cifras del contador (Compás : Tiempo : Tick)"));
    ledHue.onValueChange = [this] { if (! updating) { theme.ledHue = (float) ledHue.getValue(); changed(); } };
    ledInvert.setButtonText (txt ("Invertido"));
    ledInvert.setTooltip (txt ("Fondo encendido con ese color y cifras oscuras"));
    ledInvert.onClick = [this] { if (! updating) { theme.ledInvert = ledInvert.getToggleState(); changed(); } };
    for (auto* c : std::initializer_list<juce::Component*> { &textureInvert, &textureImageButton, &paperTextureInvert, &paperTextureImageButton,
                                                             &ledLabel, &ledHue, &ledInvert })
        addAndMakeVisible (*c);
    addAndMakeVisible (textureBox);
    addAndMakeVisible (textureAmount);
    addAndMakeVisible (textureLabel);
    addAndMakeVisible (textureAmountLabel);

    // Iconos de la barra superior
    plain (iconsLabel, txt ("Iconos de arriba"));
    iconSet.addItemList ({ txt ("Clásicos"), txt ("De línea"), txt ("Botones redondos"), txt ("Rellenos (un color)"),
                           txt ("De línea gruesa"), txt ("Planos de colores"), txt ("Píxel (de los 90)") }, 1);
    iconSet.onChange = [this]
    {
        if (updating) return;
        theme.icons.set = iconSet.getSelectedItemIndex();
        iconSwatch->setEnabled (theme.icons.set != style::Icons::Classic && theme.icons.set != style::Icons::Flat && theme.icons.set != style::Icons::Pixel);
        changed();
    };
    addAndMakeVisible (iconSet);
    iconSwatch = std::make_unique<Swatch> ([this] { return theme.icons.colour; }, [this] (juce::Colour c) { theme.icons.colour = c; changed(); });
    addAndMakeVisible (*iconSwatch);
    iconLabels.setButtonText (txt ("Con texto debajo"));
    iconLabels.onClick = [this] { if (! updating) { theme.icons.labels = iconLabels.getToggleState(); changed(); } };
    addAndMakeVisible (iconLabels);

    windowSwatch = std::make_unique<Swatch> ([this] { return theme.window; }, [this] (juce::Colour c) { theme.window = c; changed(); });
    paperSwatch = std::make_unique<Swatch> ([this] { return theme.paper; }, [this] (juce::Colour c) { theme.paper = c; changed(); });
    addAndMakeVisible (*windowSwatch);
    addAndMakeVisible (*paperSwatch);
    // Las texturas propias (aparte de la de botones y paneles): la del papel de la partitura, la del fondo
    // de la ventana y la del menú; se elige cuál se edita
    surfaceBox.addItemList ({ txt ("Textura del papel"), txt ("Textura del fondo"), txt ("Textura del menú") }, 1);
    surfaceBox.setSelectedItemIndex (0, juce::dontSendNotification);
    surfaceBox.setTooltip (txt ("Qué textura se cambia aquí: la del papel de la partitura, la del fondo de la ventana "
                                "(alrededor de las zonas) o la del menú (la barra y los menús que se despliegan)"));
    surfaceBox.onChange = [this]
    {
        surfaceEditing = juce::jlimit (0, (int) Theme::numSurfaces - 1, surfaceBox.getSelectedItemIndex());
        paperExtras->bind (editedSurface());
        refreshControls();
    };
    addAndMakeVisible (surfaceBox);
    plain (paperTextureAmountLabel, txt ("Cantidad"));
    fillTextureList (paperTextureBox);
    paperTextureBox.setTooltip (txt ("Una textura propia, aparte de la de botones y paneles (la de arriba a la izquierda dice de qué)"));
    paperTextureBox.onChange = [this]
    {
        if (updating) return;
        const int kind = juce::jmax (0, paperTextureBox.getSelectedId() - 1);
        if (kind == style::Shape::customTexture && theme.textureFile.isEmpty())
        {
            chooseTextureImage ([this] (bool chosen)
            {
                if (chosen) editedSurface().kind = style::Shape::customTexture;
                changed();
            });
            return;
        }
        editedSurface().kind = kind;
        changed();
    };
    paperTextureAmount.setSliderStyle (juce::Slider::LinearHorizontal);
    paperTextureAmount.setTextBoxStyle (juce::Slider::TextBoxRight, false, 46, 20);
    paperTextureAmount.setRange (0.0, 100.0, 1.0);
    paperTextureAmount.onValueChange = [this] { if (! updating) { editedSurface().amount = (float) paperTextureAmount.getValue() / 100.0f; changed(); } };
    addAndMakeVisible (paperTextureBox);
    addAndMakeVisible (paperTextureAmount);
    staffSwatch = std::make_unique<Swatch> ([this] { return theme.staff; }, [this] (juce::Colour c) { theme.staff = c; changed(); });
    notesSwatch = std::make_unique<Swatch> ([this] { return theme.notes; }, [this] (juce::Colour c) { theme.notes = c; changed(); });
    textSwatch = std::make_unique<Swatch> ([this] { return theme.text; }, [this] (juce::Colour c) { theme.text = c; changed(); });
    addAndMakeVisible (*staffSwatch);
    addAndMakeVisible (*notesSwatch);
    addAndMakeVisible (*textSwatch);
    // Los tres estados de una nota o un símbolo, cada uno con su color: seleccionado, bajo el ratón y sonando
    selectedSwatch = std::make_unique<Swatch> ([this] { return theme.selected; }, [this] (juce::Colour c) { theme.selected = c; changed(); });
    hoverSwatch = std::make_unique<Swatch> ([this] { return theme.hover; }, [this] (juce::Colour c) { theme.hover = c; changed(); });
    soundingSwatch = std::make_unique<Swatch> ([this] { return theme.sounding; }, [this] (juce::Colour c) { theme.sounding = c; changed(); });
    playheadSwatch = std::make_unique<Swatch> ([this] { return theme.playhead; }, [this] (juce::Colour c) { theme.playhead = c; changed(); });
    addAndMakeVisible (*selectedSwatch);
    addAndMakeVisible (*hoverSwatch);
    addAndMakeVisible (*soundingSwatch);
    addAndMakeVisible (*playheadSwatch);
    plain (stateLabel, txt ("Estados"));
    plain (selectedLabel, txt ("Seleccionado"));
    plain (hoverLabel, txt ("Bajo el ratón"));
    plain (soundingLabel, txt ("Sonando"));
    stateLabel.setTooltip (txt ("El color de una nota o un símbolo según su estado, en la partitura y en el piano roll"));
    selectedLabel.setTooltip (txt ("Las notas y los símbolos seleccionados; también el cursor, la guía de dónde va a quedar lo que se coloca y el recuadro de selección"));
    hoverLabel.setTooltip (txt ("La nota o el símbolo que hay bajo el ratón (y, viendo la sesión de otra persona, lo que señala su ratón)"));
    soundingLabel.setTooltip (txt ("La nota que suena al reproducir, y su tecla en el piano roll"));
    plain (playingLabel, txt ("Reproducción"));
    plain (playheadLabel, txt ("Línea"));
    playheadLabel.setTooltip (txt ("La línea que recorre la partitura y el piano roll al reproducir"));
    selectionSwatch = std::make_unique<Swatch> ([this] { return theme.selection; }, [this] (juce::Colour c) { theme.selection = c; changed(); });
    activeSwatch = std::make_unique<Swatch> ([this] { return theme.active; }, [this] (juce::Colour c) { theme.active = c; changed(); });
    addAndMakeVisible (*selectionSwatch);
    addAndMakeVisible (*activeSwatch);
    plain (accentLabel, txt ("Acentos"));
    plain (selectionLabel, txt ("Lo elegido"));
    plain (activeLabel, txt ("Botón activo"));
    selectionLabel.setTooltip (txt ("Filas elegidas de las listas, opción señalada de los menús, pista elegida (las notas seleccionadas, en «Estados»)"));
    activeLabel.setTooltip (txt ("La herramienta y la figura elegidas en la paleta"));

    opacity.setSliderStyle (juce::Slider::LinearHorizontal);
    opacity.setTextBoxStyle (juce::Slider::TextBoxRight, false, 46, 20);
    opacity.setRange (0, 100, 1);
    opacity.setTextValueSuffix ("%");
    opacity.onValueChange = [this] { if (! updating) { theme.imageOpacity = (float) opacity.getValue() / 100.0f; changed(); } };
    addAndMakeVisible (opacity);
    mode.addItemList ({ txt ("Rellenar (recorta)"), txt ("Ajustar (entera)"), txt ("Mosaico"), txt ("A su tamaño (sin escalar)") }, 1);
    mode.onChange = [this] { if (! updating) { theme.imageMode = mode.getSelectedItemIndex(); changed(); } };
    addAndMakeVisible (mode);
    alignY.addItemList ({ txt ("Arriba"), txt ("En medio"), txt ("Abajo") }, 1);
    alignX.addItemList ({ txt ("A la izquierda"), txt ("Al centro"), txt ("A la derecha") }, 1);
    alignY.setTooltip (txt ("Qué parte se ve si no cabe a lo alto (o dónde se pega, si sobra sitio)"));
    alignX.setTooltip (txt ("Qué parte se ve si no cabe a lo ancho (o dónde se pega, si sobra sitio)"));
    alignY.onChange = [this] { if (! updating) { theme.imageAlignY = alignY.getSelectedItemIndex(); changed(); } };
    alignX.onChange = [this] { if (! updating) { theme.imageAlignX = alignX.getSelectedItemIndex(); changed(); } };
    addAndMakeVisible (alignY);
    addAndMakeVisible (alignX);

    // Las pestañas y qué hay en cada una
    tabs = std::make_unique<Tabs> (*this);
    const auto tabColour = juce::Colour (0xffe4e1da);
    tabs->addTab (txt ("Colores de las zonas"), tabColour, -1);
    tabs->addTab (txt ("Relieve y forma"), tabColour, -1);
    tabs->addTab (txt ("Partitura y fondo"), tabColour, -1);
    tabs->addTab (txt ("Pistas con color"), tabColour, -1);
    addAndMakeVisible (*tabs);
    {
        auto& p0 = pages[0];
        for (auto* c : std::initializer_list<juce::Component*> { &zonesTitle, &linkHead, &hueHead, &satHead, &briHead, &conHead,
                                                                 &iconsLabel, &iconSet, iconSwatch.get(), &iconLabels, &zoomHead, &scoreZoomLabel, &scoreZoom })
            p0.push_back (c);
        for (auto& row : rows)
        {
            for (auto* c : std::initializer_list<juce::Component*> { &row.label, &row.hue, &row.sat, &row.bri, &row.con, row.link.get() })
                p0.push_back (c);
            if (row.zoomKey.isNotEmpty() || row.weightIndex >= 0 || &row == &rows[(size_t) ThemeZone::LockGlow]) p0.push_back (&row.zoom);
        }
        auto& p1 = pages[1];
        for (auto* c : std::initializer_list<juce::Component*> { &reliefToggle, &shapeTitle, &volumeStyleLabel, &volumeStyleBox,
                                                                 &glossStyleLabel, &glossStyleBox, glossSwatch.get(), &edgeStyleLabel, &edgeStyleBox, &textureLabel, &textureBox,
                                                                 &textureAmountLabel, &textureAmount, &textureInvert, &textureImageButton,
                                                                 &ledLabel, &ledHue, &ledInvert, shapeExtras.get() })
            p1.push_back (c);
        for (size_t i = 0; i < shapeSliders.size(); ++i) { p1.push_back (&shapeLabels[i]); p1.push_back (&shapeSliders[i]); }
        auto& p2 = pages[2];
        for (auto* c : std::initializer_list<juce::Component*> { &backTitle, &windowLabel, windowSwatch.get(), &paperLabel, paperSwatch.get(),
                                                                 &surfaceBox, &paperTextureBox, &paperTextureAmountLabel, &paperTextureAmount, &paperTextureInvert, &paperTextureImageButton,
                                                                 paperExtras.get(),
                                                                 &scoreLabel, &staffLabel, staffSwatch.get(), &notesLabel, notesSwatch.get(),
                                                                 &textLabel, textSwatch.get(), &accentLabel, &selectionLabel, selectionSwatch.get(),
                                                                 &stateLabel, &selectedLabel, selectedSwatch.get(), &hoverLabel, hoverSwatch.get(),
                                                                 &soundingLabel, soundingSwatch.get(), &playingLabel, &playheadLabel, playheadSwatch.get(),
                                                                 &activeLabel, activeSwatch.get(), &imageLabel, &chooseImageButton, &clearImage,
                                                                 &imageName, &opacityLabel, &opacity, &modeLabel, &mode, &alignLabel, &alignX, &alignY })
            p2.push_back (c);
        auto& p3 = pages[3];
        for (auto* c : std::initializer_list<juce::Component*> { &trackTitle, &trackSatHead, &trackBriHead, &trackConHead })
            p3.push_back (c);
        for (auto& tr : trackRows)
            for (auto* c : std::initializer_list<juce::Component*> { &tr.label, &tr.hueNote, &tr.sat, &tr.bri, &tr.con })
                p3.push_back (c);
        p3.push_back (&keepBri);
        p3.push_back (&keepCon);
    }

    fillList();
    // El tema que se está usando, ya elegido en la lista (si es uno tuyo o de fábrica): así, al cambiarlo,
    // «Actualizar» lo guarda (antes no había ninguno elegido y había que pulsarlo primero en la lista)
    {
        int row = -1;
        for (int i = 0; i < saved.size() && row < 0; ++i)
            if (saved[i].getFileNameWithoutExtension() == theme.name)
                row = rowOfSaved (i);
        for (int i = 0; i < (int) Theme::builtIns().size() && row < 0; ++i)
            if (Theme::builtIns()[(size_t) i].name == theme.name)
                row = rowOfBuiltIn (i);
        if (row >= 0)
        {
            selectQuietly (row);
            previewedRow = row;
            remove.setEnabled (savedIndexOf (row) >= 0);
        }
    }
    refreshControls();
    entryTheme = theme;
    showPage (0);
}

void ThemeEditor::showPage (int p)
{
    page = juce::jlimit (0, (int) pages.size() - 1, p);
    for (int i = 0; i < (int) pages.size(); ++i)
        for (auto* c : pages[(size_t) i])
            c->setVisible (i == page);
    showSpotControls();
    static const char* hints[] = {
        "Tono: qué color. Saturación: cuánto color toman los grises (0 = ninguno). Brillo: más claro o más oscuro. "
        "Contraste: luces, sombras y bordes más (o menos) marcados. Solo cambian los fondos: textos e iconos se quedan "
        "como son (en claro sobre fondo oscuro). Las zonas enlazadas (A, B, C) cambian a la vez.",
        "Con relieve, las piezas tienen volumen, brillo y sombra; sin él, el aspecto es plano. «Volumen» y «Brillo» dicen "
        "cuánto; los tipos, cómo es. El punto de luz se ajusta al elegirlo como tipo de brillo. El cuadro de color a la derecha de "
        "«Tipo de brillo» es el color del brillo; con el borde «Contorno», el de su derecha es el color de la línea (clic para cambiarlo).",
        "Los colores del papel, del pentagrama, de las notas y del texto, y una imagen tras la partitura; en «Estados», el de "
        "una nota o un símbolo seleccionado, bajo el ratón o sonando. El piano roll se pinta con estos mismos colores.",
        "Una pista con color propio (menú de la pista, o Alt + rueda en su franja del mezclador) usa su tono; aquí se decide "
        "la saturación (100% = la del color), el brillo y el contraste. En el mezclador, el contraste son las luces y "
        "sombras de la franja; en la partitura, cuánto se marca el velo de la pista en edición." };
    hint.setText (txt (hints[page]) + "\n" + txt ("Un clic en un tema lo prueba; doble clic (o Aceptar) se queda con él. "
                  "Los cambios se ven al momento; con Aceptar o al cerrar se guardan como tema nuevo (o se descartan)."),
                  juce::dontSendNotification);
    repaint();
}

ThemeEditor::~ThemeEditor()
{
    for (auto& row : rows)
        row.hue.setLookAndFeel (nullptr);
    ledHue.setLookAndFeel (nullptr);
    list.setModel (nullptr);
}

void ThemeEditor::paint (juce::Graphics& g)
{
    // Los campos y la lista cambian con el tema (al momento, mientras se cambia)
    if (hueLook().findColour (juce::Slider::textBoxBackgroundColourId) != style::field())
    {
        // (las casillas del tono tienen su propio aspecto: también con el color de los campos)
        hueLook().setColour (juce::Slider::textBoxBackgroundColourId, style::field());
        hueLook().setColour (juce::Slider::textBoxTextColourId, style::fieldInk());
        for (auto& row : rows)
            row.hue.sendLookAndFeelChange();
    }
    style::fillSurface (g, style::windowFace(), getLocalBounds());
    paintTabPage (g);
    // Muestra del color de cada zona, sobre el gris de siempre
    if (page == 3)
        paintTrackPreview (g);
    for (int i = 0; i < kNumThemeZones && page == 0; ++i)
    {
        const auto& row = rows[(size_t) i];
        const auto r = juce::Rectangle<float> ((float) row.label.getRight() + 4.0f, (float) row.label.getY() + 3.0f, 22.0f, (float) row.label.getHeight() - 6.0f);
        g.setColour (i == (int) ThemeZone::LockGlow ? theme.lockGlow().colour : i >= (int) ThemeZone::MarksEffect ? theme.markColour (i == (int) ThemeZone::MarksShown)
                     : theme.zones[(size_t) i].apply (i == (int) ThemeZone::Fields ? juce::Colours::white : faceColour));
        g.fillRoundedRectangle (r, 3.0f);
        g.setColour (juce::Colour (0xff707070));
        g.drawRoundedRectangle (r, 3.0f, 1.0f);
    }
}

void ThemeEditor::paintTabPage (juce::Graphics& g)
{
    // Con relieve: la pestaña elegida y su página (hasta la explicación de abajo), una sola pieza,
    // con el volumen, el bisel, la textura y el brillo de los botones repartidos por toda ella (el
    // reflejo baja de la pestaña a la página, en vez de acabarse en la pestaña)
    if (! style::relief() || tabs == nullptr)
        return;
    auto* front = tabs->getTabButton (tabs->getCurrentTabIndex());
    if (front == nullptr)
        return;
    // Del color de las ventanas (no del de los botones: la pieza es parte de la ventana)
    const style::TintScope scope (style::windowTint());
    const auto tab = front->getActiveArea().toFloat() + (front->getPosition() + tabs->getPosition()).toFloat();
    const float L = (float) tabs->getX() + 0.5f, R = (float) tabs->getRight() - 0.5f;
    const float T = (float) tabs->getBottom() - 0.5f, B = (float) hint.getBottom() + 4.0f;
    const float tl = juce::jmax (L, tab.getX() + 0.5f), tr = juce::jmin (R, tab.getRight() - 0.5f), tt = tab.getY() + 1.5f;
    const float r = juce::jmin (style::rounded (5.0f), (tr - tl) * 0.5f, (T - tt) * 0.9f);
    // El contorno de las dos juntas, de una vez (una sola forma: el borde no cruza por dentro)
    juce::Path piece;
    piece.startNewSubPath (L, B - r);
    if (tl - L < r)
        piece.lineTo (L, tt + r);                     // la pestaña está en el borde: sube recto
    else
    {
        piece.lineTo (L, T + r);
        piece.quadraticTo (L, T, L + r, T);
        piece.lineTo (tl, T);
        piece.lineTo (tl, tt + r);
    }
    const float x0 = tl - L < r ? L : tl;
    piece.quadraticTo (x0, tt, x0 + r, tt);
    const float x1 = R - tr < r ? R : tr;
    piece.lineTo (x1 - r, tt);
    piece.quadraticTo (x1, tt, x1, tt + r);
    if (R - tr >= r)
    {
        piece.lineTo (tr, T);
        piece.lineTo (R - r, T);
        piece.quadraticTo (R, T, R, T + r);
    }
    piece.lineTo (R, B - r);
    piece.quadraticTo (R, B, R - r, B);
    piece.lineTo (L + r, B);
    piece.quadraticTo (L, B, L, B - r);
    piece.closeSubPath();
    // El reflejo, como el de la pestaña cuando iba suelta (su tamaño: la pestaña y lo que se escondía
    // debajo); por debajo de ella sigue lo mismo otra vez, desvaneciéndose en la página
    const float extra = style::rounded (5.0f) + 8.0f;
    const juce::Rectangle<float> reflection (tl, tt, tr - tl, T - tt + extra);
    const juce::Rectangle<float> tail (tl, T, tr - tl, reflection.getHeight());
    style::rubberPiece (g, piece, style::face, 5.0f, reflection, tail);
    g.setColour (style::windowFace().darker (0.45f));
    g.strokePath (piece, juce::PathStrokeType (1.2f));
}

juce::Rectangle<int> ThemeEditor::glowRow() const
{
    const auto& row = rows[(size_t) ThemeZone::LockGlow];
    return page == 0 ? row.label.getBounds().getUnion (row.zoom.getBounds()).expanded (2, 1) : juce::Rectangle<int>();
}

void ThemeEditor::showGlow (const juce::MouseEvent* over)
{
    const auto now = juce::Time::getMillisecondCounter();
    if (over != nullptr && ! glowRow().contains (over->getEventRelativeTo (this).getPosition()))
        return;
    glowUntil = now + 4000; // una vuelta entera
    if (glowFrames != nullptr)
        return;
    glowSince = now;
    glowFrames = std::make_unique<juce::VBlankAttachment> (this, [this]
    {
        const auto t = juce::Time::getMillisecondCounter();
        const float before = glowProgress;
        glowProgress = t < glowUntil && page == 0 ? style::lockSheenProgress (t - glowSince) : -1.0f;
        if ((before < 0.0f) != (glowProgress < 0.0f))
            repaint (glowRow()); // aparece o se va también el filo de arriba
        for (const float p : { before, glowProgress })
            if (const auto b = style::lockSheenBounds (glowRow().toFloat(), p); ! b.isEmpty())
                repaint (b.getSmallestIntegerContainer().expanded (1, 0).getIntersection (glowRow()));
        if (t >= glowUntil)
            juce::MessageManager::callAsync ([safe = juce::Component::SafePointer<ThemeEditor> (this)] { if (safe != nullptr) safe->glowFrames.reset(); });
    });
}

void ThemeEditor::mouseMove (const juce::MouseEvent& e) { showGlow (&e); }

int ThemeEditor::zoneAt (juce::Point<int> p) const
{
    if (page != 0)
        return -1;
    for (int i = 0; i < kNumThemeZones; ++i)
    {
        const auto& l = rows[(size_t) i].label;
        // El nombre y la muestra de color de al lado
        if (l.isVisible() && l.getBounds().withRight (l.getRight() + 30).contains (p))
            return i;
    }
    return -1;
}

void ThemeEditor::copyZone (int from, int to)
{
    if (from < 0 || to < 0 || from == to)
        return;
    auto z = theme.zones[(size_t) from];
    theme.zones[(size_t) to] = z;
    // Si la de destino está en un grupo, el grupo entero (cambian a la vez)
    if (const int grp = theme.link[(size_t) to]; grp != 0)
        for (int j = 0; j < kNumThemeZones; ++j)
            if (theme.link[(size_t) j] == grp)
                theme.zones[(size_t) j] = z;
    refreshControls();
    changed();
}

void ThemeEditor::zoneMenu (int zone)
{
    const auto name = txt (Theme::zoneName ((ThemeZone) zone));
    juce::PopupMenu m;
    m.addSectionHeader (name);
    m.addItem (1, txt ("Copiar sus ajustes (tono, saturación, brillo, contraste)"));
    m.addItem (2, txt ("Pegar aquí"), zoneClipboard.has_value());
    m.addItem (3, txt ("Pegar en todas las zonas"), zoneClipboard.has_value());
    juce::PopupMenu to;
    for (int i = 0; i < kNumThemeZones; ++i)
        if (i != zone)
            to.addItem (100 + i, txt (Theme::zoneName ((ThemeZone) i)));
    m.addSubMenu (txt ("Copiar sus ajustes a"), to);
    juce::Component::SafePointer<ThemeEditor> safe (this);
    m.showMenuAsync (juce::PopupMenu::Options().withMousePosition(), [safe, zone] (int r)
    {
        if (safe == nullptr || r == 0) return;
        if (r == 1) safe->zoneClipboard = safe->theme.zones[(size_t) zone];
        else if (r >= 100) safe->copyZone (zone, r - 100);
        else if (safe->zoneClipboard)
        {
            const auto z = *safe->zoneClipboard;
            for (int i = 0; i < kNumThemeZones; ++i)
                if ((r == 3 && i != (int) ThemeZone::LockGlow) || i == zone) // (en todas: menos el brillo del candado, que no es un fondo)
                {
                    safe->theme.zones[(size_t) i] = z;
                    if (const int grp = safe->theme.link[(size_t) i]; grp != 0)
                        for (int j = 0; j < kNumThemeZones; ++j)
                            if (safe->theme.link[(size_t) j] == grp)
                                safe->theme.zones[(size_t) j] = z;
                }
            safe->refreshControls();
            safe->changed();
        }
    });
}

void ThemeEditor::mouseDown (const juce::MouseEvent& e)
{
    const int z = zoneAt (e.getPosition());
    if (z < 0) return;
    if (e.mods.isPopupMenu())
    {
        zoneMenu (z);
        return;
    }
    dragZone = z;
    dropZone = -1;
    dragPos = e.getPosition();
}

void ThemeEditor::mouseDrag (const juce::MouseEvent& e)
{
    if (dragZone < 0 || e.getDistanceFromDragStart() < 4) return;
    dragPos = e.getPosition();
    const int z = zoneAt (dragPos);
    dropZone = z != dragZone ? z : -1;
    setMouseCursor (juce::MouseCursor::DraggingHandCursor);
    repaint();
}

void ThemeEditor::mouseUp (const juce::MouseEvent&)
{
    if (dragZone >= 0 && dropZone >= 0)
        copyZone (dragZone, dropZone);
    dragZone = dropZone = -1;
    setMouseCursor (juce::MouseCursor::NormalCursor);
    repaint();
}

void ThemeEditor::paintOverChildren (juce::Graphics& g)
{
    if (glowProgress >= 0.0f && page == 0)
        style::drawLockSheen (g, glowRow().toFloat(), glowProgress, theme.lockGlow());
    if (dragZone < 0 || page != 0)
        return;
    // La fila de destino, marcada; y la muestra de color que se lleva, bajo el ratón
    if (dropZone >= 0)
    {
        const auto& l = rows[(size_t) dropZone].label;
        g.setColour (style::selectionColour().withAlpha (0.25f));
        g.fillRoundedRectangle (l.getBounds().withRight (getWidth() - 12).toFloat().expanded (2.0f, 1.0f), 4.0f);
    }
    const auto swatch = juce::Rectangle<float> (26.0f, 18.0f).withCentre (dragPos.toFloat() + juce::Point<float> (16.0f, 12.0f));
    g.setColour (theme.zones[(size_t) dragZone].apply (faceColour));
    g.fillRoundedRectangle (swatch, 3.0f);
    g.setColour (juce::Colours::black.withAlpha (0.6f));
    g.drawRoundedRectangle (swatch, 3.0f, 1.0f);
}

void ThemeEditor::resized()
{
    auto r = getLocalBounds().reduced (12);
    auto left = r.removeFromLeft (220);
    r.removeFromLeft (16);

    listTitle.setBounds (left.removeFromTop (24));
    shareHeader.setBounds (listTitle.getBounds().withTrimmedRight (2)); // sobre la columna de las casillas
    auto buttons = left.removeFromBottom (28 + 4 + 28 + 8 + 20 + 28 + 8 + 20 + 28);
    list.setBounds (left.withTrimmedBottom (6));
    auto pair = [] (juce::Rectangle<int> line, juce::Component& a, juce::Component& b)
    {
        a.setBounds (line.removeFromLeft ((line.getWidth() - 4) / 2));
        line.removeFromLeft (4);
        b.setBounds (line);
    };
    pair (buttons.removeFromTop (28), updateButton, saveAsButton);  // tu lista
    buttons.removeFromTop (4);
    remove.setBounds (buttons.removeFromTop (28).withWidth ((buttons.getWidth() - 4) / 2));
    buttons.removeFromTop (8);
    fileLabel.setBounds (buttons.removeFromTop (20));
    pair (buttons.removeFromTop (28), import, exportButton);      // archivos
    buttons.removeFromTop (8);
    showcaseLabel.setBounds (buttons.removeFromTop (20));
    fromLibraryButton.setBounds (buttons.removeFromTop (28)); // el escaparate (compartir: la casilla de cada tema)
    shareButton.setVisible (false);

    // Pestañas arriba; abajo, la explicación de la pestaña y «Volver al Clásico»
    if (tabs != nullptr)
        tabs->setBounds (r.removeFromTop (30));
    r.removeFromTop (10);
    auto bottom = r.removeFromBottom (30);
    use.setBounds (bottom.removeFromRight (130));
    bottom.removeFromRight (8);
    classic.setBounds (bottom.removeFromLeft (150));
    r.removeFromBottom (6);
    hint.setBounds (r.removeFromBottom (72));
    r.removeFromBottom (6);
    pageArea = r;

    const int labelW = 190, swatchW = 30, zoomW = 74, colW = (r.getWidth() - labelW - swatchW - zoomW) / 4;

    // 0: colores de las zonas
    {
        auto p = r;
        zonesTitle.setBounds (p.removeFromTop (24));
        auto head = p.removeFromTop (20);
        linkHead.setBounds (head.getX() + labelW - 58, head.getY(), 54, head.getHeight());
        head.removeFromLeft (labelW + swatchW);
        hueHead.setBounds (head.removeFromLeft (colW));
        satHead.setBounds (head.removeFromLeft (colW));
        briHead.setBounds (head.removeFromLeft (colW));
        zoomHead.setBounds (head.removeFromRight (zoomW));
        conHead.setBounds (head);
        for (auto& row : rows)
        {
            auto line = p.removeFromTop (34);
            if (row.zoomKey.isNotEmpty() || row.weightIndex >= 0 || &row == &rows[(size_t) ThemeZone::LockGlow])
                row.zoom.setBounds (line.removeFromRight (zoomW).reduced (4, 5));
            else
                line.removeFromRight (zoomW);
            row.label.setBounds (line.removeFromLeft (labelW));
            row.link->setBounds (row.label.getRight() - 50, row.label.getY() + 3, 40, row.label.getHeight() - 6);
            line.removeFromLeft (swatchW);
            row.hue.setBounds (line.removeFromLeft (colW).reduced (4, 6));
            row.sat.setBounds (line.removeFromLeft (colW).reduced (4, 6));
            row.bri.setBounds (line.removeFromLeft (colW).reduced (4, 6));
            row.con.setBounds (line.reduced (4, 6));
            if (&row == &rows[(size_t) ThemeZone::Toolbar])
            {
                // Los iconos, justo debajo de su zona (y de la paleta, si están enlazadas)
                auto icons = p.removeFromTop (32).withTrimmedLeft (24);
                iconsLabel.setBounds (icons.removeFromLeft (labelW + swatchW - 24));
                iconSet.setBounds (icons.removeFromLeft (190).reduced (0, 3));
                icons.removeFromLeft (10);
                iconSwatch->setBounds (icons.removeFromLeft (50).reduced (2, 4));
                icons.removeFromLeft (14);
                iconLabels.setBounds (icons.removeFromLeft (180));
            }
        }
        // La partitura no es una zona de color, pero su tamaño va con los demás
        auto line = p.removeFromTop (34);
        scoreZoom.setBounds (line.removeFromRight (zoomW).reduced (4, 5));
        scoreZoomLabel.setBounds (line.removeFromRight (120).withTrimmedRight (6));
        scoreZoomLabel.setJustificationType (juce::Justification::centredRight);
    }

    // 1: relieve y forma
    {
        auto p = r;
        reliefToggle.setBounds (p.removeFromTop (28));
        p.removeFromTop (8);
        shapeTitle.setBounds (p.removeFromTop (24));
        for (size_t i = 0; i < shapeSliders.size(); i += 2)
        {
            auto line = p.removeFromTop (30);
            auto half = line.removeFromLeft (line.getWidth() / 2);
            shapeLabels[i].setBounds (half.removeFromLeft (130));
            shapeSliders[i].setBounds (half.reduced (4, 4).withTrimmedRight (14));
            if (i + 1 < shapeSliders.size())
            {
                shapeLabels[i + 1].setBounds (line.removeFromLeft (130));
                shapeSliders[i + 1].setBounds (line.reduced (4, 4));
            }
        }
        auto line = p.removeFromTop (30);
        auto half = line.removeFromLeft (line.getWidth() / 2);
        volumeStyleLabel.setBounds (half.removeFromLeft (130));
        volumeStyleBox.setBounds (half.reduced (4, 3).withTrimmedRight (14));
        glossStyleLabel.setBounds (line.removeFromLeft (130));
        glossSwatch->setBounds (line.removeFromRight (44).reduced (2, 4)); // su color, al lado
        glossStyleBox.setBounds (line.reduced (4, 3));
        // Punto de luz: dos filas (tamaño y anclaje; desplazamientos)
        line = p.removeFromTop (30);
        half = line.removeFromLeft (line.getWidth() / 2);
        spotSizeLabel.setBounds (half.removeFromLeft (130));
        spotSize.setBounds (half.reduced (4, 4).withTrimmedRight (14));
        spotAnchorLabel.setBounds (line.removeFromLeft (130));
        spotAnchor.setBounds (line.reduced (4, 3));
        line = p.removeFromTop (30);
        half = line.removeFromLeft (line.getWidth() / 2);
        spotXLabel.setBounds (half.removeFromLeft (130));
        spotX.setBounds (half.reduced (4, 4).withTrimmedRight (14));
        spotYLabel.setBounds (line.removeFromLeft (130));
        spotY.setBounds (line.reduced (4, 4));
        // Bisel: grosor y opacidad; degradado y textura
        line = p.removeFromTop (30);
        half = line.removeFromLeft (line.getWidth() / 2);
        bevelWidthLabel.setBounds (half.removeFromLeft (130));
        bevelWidth.setBounds (half.reduced (4, 4).withTrimmedRight (14));
        bevelOpacityLabel.setBounds (line.removeFromLeft (130));
        bevelOpacity.setBounds (line.reduced (4, 4));
        line = p.removeFromTop (30);
        half = line.removeFromLeft (line.getWidth() / 2);
        bevelFadeLabel.setBounds (half.removeFromLeft (130));
        bevelFade.setBounds (half.reduced (4, 4).withTrimmedRight (14));
        edgeStyleLabel.setBounds (line.removeFromLeft (130));
        edgeSwatch->setBounds (line.removeFromRight (44).reduced (2, 4)); // (su sitio se queda reservado: la lista no cambia de ancho)
        edgeStyleBox.setBounds (line.reduced (4, 3));
        line = p.removeFromTop (30);
        half = line.removeFromLeft (line.getWidth() / 2);
        textureLabel.setBounds (half.removeFromLeft (130));
        textureBox.setBounds (half.reduced (4, 3).withTrimmedRight (14));
        textureAmountLabel.setBounds (line.removeFromLeft (130));
        textureAmount.setBounds (line.reduced (4, 4));
        line = p.removeFromTop (30);
        line.removeFromLeft (134);
        textureInvert.setBounds (line.removeFromLeft (110));
        textureImageButton.setBounds (line.removeFromLeft (100).reduced (0, 3));
        shapeExtras->setBounds (p.removeFromTop (30));
        shapeExtras->layout (130);
        p.removeFromTop (6);
        line = p.removeFromTop (30);
        half = line.removeFromLeft (line.getWidth() / 2);
        ledLabel.setBounds (half.removeFromLeft (130));
        ledHue.setBounds (half.reduced (4, 4).withTrimmedRight (14));
        ledInvert.setBounds (line.removeFromLeft (130).withTrimmedLeft (4));
    }

    // 2: partitura y fondo
    {
        auto p = r;
        backTitle.setBounds (p.removeFromTop (24));
        auto colourLine = p.removeFromTop (32);
        windowLabel.setBounds (colourLine.removeFromLeft (150));
        windowSwatch->setBounds (colourLine.removeFromLeft (60).reduced (2, 4));
        colourLine.removeFromLeft (30);
        paperLabel.setBounds (colourLine.removeFromLeft (160));
        paperSwatch->setBounds (colourLine.removeFromLeft (60).reduced (2, 4));
        auto paperLine = p.removeFromTop (32);
        surfaceBox.setBounds (paperLine.removeFromLeft (170).reduced (0, 3).withTrimmedRight (8));
        paperTextureBox.setBounds (paperLine.removeFromLeft (200).reduced (0, 3));
        paperLine.removeFromLeft (30);
        paperTextureAmountLabel.setBounds (paperLine.removeFromLeft (80));
        paperTextureAmount.setBounds (paperLine.removeFromLeft (juce::jmin (240, paperLine.getWidth())).reduced (0, 5));
        // Debajo, como en «Relieve y forma»: invertida e imagen propia
        auto paperLine2 = p.removeFromTop (30);
        paperLine2.removeFromLeft (170);
        paperTextureInvert.setBounds (paperLine2.removeFromLeft (110));
        paperTextureImageButton.setBounds (paperLine2.removeFromLeft (100).reduced (0, 3));
        paperExtras->setBounds (p.removeFromTop (30));
        paperExtras->layout (170);
        // Cuatro filas con las mismas columnas: el nombre de la fila y hasta tres colores, cada uno con su rótulo
        auto colourRow = [&p] (juce::Label& title, std::initializer_list<std::pair<juce::Label*, Swatch*>> items)
        {
            static constexpr int labelWidths[] = { 100, 125, 110 };
            auto line = p.removeFromTop (32);
            title.setBounds (line.removeFromLeft (100));
            int column = 0;
            for (auto& [label, swatch] : items)
            {
                if (column > 0)
                    line.removeFromLeft (20);
                label->setBounds (line.removeFromLeft (labelWidths[column++]));
                swatch->setBounds (line.removeFromLeft (50).reduced (2, 4));
            }
        };
        colourRow (scoreLabel, { { &staffLabel, staffSwatch.get() }, { &notesLabel, notesSwatch.get() }, { &textLabel, textSwatch.get() } });
        colourRow (stateLabel, { { &selectedLabel, selectedSwatch.get() }, { &hoverLabel, hoverSwatch.get() }, { &soundingLabel, soundingSwatch.get() } });
        colourRow (playingLabel, { { &playheadLabel, playheadSwatch.get() } });
        colourRow (accentLabel, { { &selectionLabel, selectionSwatch.get() }, { &activeLabel, activeSwatch.get() } });
        p.removeFromTop (8);
        auto imageLine = p.removeFromTop (32);
        imageLabel.setBounds (imageLine.removeFromLeft (170));
        chooseImageButton.setBounds (imageLine.removeFromLeft (90).reduced (0, 2));
        imageLine.removeFromLeft (6);
        clearImage.setBounds (imageLine.removeFromLeft (70).reduced (0, 2));
        imageLine.removeFromLeft (8);
        imageName.setBounds (imageLine);
        auto opacityLine = p.removeFromTop (32);
        opacityLabel.setBounds (opacityLine.removeFromLeft (170));
        opacity.setBounds (opacityLine.removeFromLeft (180).reduced (0, 5));
        opacityLine.removeFromLeft (14);
        modeLabel.setBounds (opacityLine.removeFromLeft (104));
        mode.setBounds (opacityLine.reduced (0, 3));
        auto alignLine = p.removeFromTop (32);
        alignLabel.setBounds (alignLine.removeFromLeft (170));
        alignY.setBounds (alignLine.removeFromLeft (160).reduced (0, 3));
        alignLine.removeFromLeft (10);
        alignX.setBounds (alignLine.removeFromLeft (160).reduced (0, 3));
    }

    // 3: pistas con color
    {
        auto p = r;
        trackTitle.setBounds (p.removeFromTop (24));
        auto head = p.removeFromTop (20);
        head.removeFromLeft (labelW + swatchW + colW);
        trackSatHead.setBounds (head.removeFromLeft (colW));
        trackBriHead.setBounds (head.removeFromLeft (colW));
        trackConHead.setBounds (head);
        for (size_t k = 0; k < trackRows.size(); ++k)
        {
            auto& tr = trackRows[k];
            auto line = p.removeFromTop (34);
            tr.label.setBounds (line.removeFromLeft (labelW));
            line.removeFromLeft (swatchW);
            tr.hueNote.setBounds (line.removeFromLeft (colW));
            tr.sat.setBounds (line.removeFromLeft (colW).reduced (4, 6));
            tr.bri.setBounds (line.removeFromLeft (colW).reduced (4, 6));
            tr.con.setBounds (line.reduced (4, 6));
            if (k == 0)
            {
                // Bajo el brillo y el contraste del mezclador: conservar los del tema
                auto keep = p.removeFromTop (24);
                keep.removeFromLeft (labelW + swatchW + 2 * colW);
                keepBri.setBounds (keep.removeFromLeft (colW).reduced (4, 0));
                keepCon.setBounds (keep.withWidth (colW).reduced (4, 0));
            }
        }
        p.removeFromTop (12);
        trackPreview = p.withHeight (juce::jmin (p.getHeight(), 120));
    }
}

void ThemeEditor::paintTrackPreview (juce::Graphics& g)
{
    // Ejemplo al momento: franjas del mezclador y la pista en edición, con cuatro colores de pista
    auto r = trackPreview.toFloat();
    if (r.isEmpty()) return;
    const juce::Colour samples[] = { juce::Colour (0xffd8473a), juce::Colour (0xff3a9d5a), juce::Colour (0xff3b5fc9), juce::Colour (0xffc94f9e) };
    g.setColour (juce::Colour (0xff505050));
    g.setFont (juce::FontOptions (13.0f));
    g.drawText (juce::String::fromUTF8 ("Así se ve (mezclador y pista en edición):"), r.removeFromTop (18), juce::Justification::centredLeft);
    auto strips = r.removeFromLeft (juce::jmin (r.getWidth() * 0.5f, 260.0f));
    const float w = strips.getWidth() / 4.0f;
    for (int i = 0; i < 4; ++i)
    {
        auto cell = strips.removeFromLeft (w).reduced (3.0f, 2.0f);
        style::Tint t = theme.zone (ThemeZone::Mixer);
        const auto base = t.applyHsb (style::face);
        t.over = theme.trackMixer.adjust (samples[i], 0.299f * base.getFloatRed() + 0.587f * base.getFloatGreen() + 0.114f * base.getFloatBlue());
        t.overMode = style::Blend::Normal;
        t.overAmount = 0.6f;
        if (! theme.trackMixer.keepCon)
            t.con = juce::jlimit (-1.0f, 1.0f, t.con + theme.trackMixer.con);
        const style::TintScope scope (t);
        style::panel (g, cell);
        style::knob (g, juce::Rectangle<float> (22.0f, 22.0f).withCentre ({ cell.getCentreX(), cell.getY() + 22.0f }), -0.6f);
        g.setColour (samples[i]);
        g.fillRect (cell.withTop (cell.getBottom() - 14.0f).withWidth (4.0f));
    }
    r.removeFromLeft (12.0f);
    // El velo de la pista en edición, sobre el papel
    const float rowH = r.getHeight() / 4.0f;
    for (int i = 0; i < 4; ++i)
    {
        auto row = r.removeFromTop (rowH).reduced (0.0f, 2.0f);
        const float strength = std::pow (4.0f, theme.trackScore.con);
        g.setColour (theme.paper.interpolatedWith (theme.trackScore.adjust (samples[i]), juce::jlimit (0.0f, 1.0f, 0.045f * strength)));
        g.fillRect (row);
        g.setColour (theme.staff.withAlpha (0.7f));
        for (int l = 0; l < 3; ++l)
            g.drawHorizontalLine ((int) (row.getY() + 5.0f + (float) l * 5.0f), row.getX(), row.getRight());
        g.setColour (samples[i]);
        g.fillRect (row.withWidth (4.0f));
    }
}

void ThemeEditor::showKeepState()
{
    updateListButtons(); // «Actualizar», solo con cambios
    trackRows[0].bri.setEnabled (! theme.trackMixer.keepBri);
    trackRows[0].con.setEnabled (! theme.trackMixer.keepCon);
}

void ThemeEditor::refreshControls (bool redraw)
{
    refreshZooms();
    const juce::ScopedValueSetter<bool> svs (updating, true);
    reliefToggle.setToggleState (theme.relief, juce::dontSendNotification);
    for (int k = 0; k < 2; ++k)
    {
        const auto& l = k == 0 ? theme.trackMixer : theme.trackScore;
        trackRows[(size_t) k].sat.setValue (l.sat * 100.0, juce::dontSendNotification);
        trackRows[(size_t) k].bri.setValue (l.bri * 100.0, juce::dontSendNotification);
        trackRows[(size_t) k].con.setValue (l.con * 100.0, juce::dontSendNotification);
    }
    keepBri.setToggleState (theme.trackMixer.keepBri, juce::dontSendNotification);
    keepCon.setToggleState (theme.trackMixer.keepCon, juce::dontSendNotification);
    showKeepState();
    for (int i = 0; i < kNumThemeZones; ++i)
    {
        const auto& z = theme.zones[(size_t) i];
        rows[(size_t) i].hue.setValue (z.hue, juce::dontSendNotification);
        rows[(size_t) i].sat.setValue (z.sat * 100.0, juce::dontSendNotification);
        rows[(size_t) i].bri.setValue (z.bri * 100.0, juce::dontSendNotification);
        rows[(size_t) i].con.setValue (z.con * 100.0, juce::dontSendNotification);
        if (i == (int) ThemeZone::LockGlow)
            rows[(size_t) i].zoom.setValue (theme.lockGlowOpacity * 100.0, juce::dontSendNotification);
        if (rows[(size_t) i].weightIndex >= 0)
            rows[(size_t) i].zoom.setValue (theme.markWeight[(size_t) rows[(size_t) i].weightIndex] * 100.0, juce::dontSendNotification);
        if (auto& group = static_cast<LinkButton&> (*rows[(size_t) i].link).group; group != theme.link[(size_t) i])
        {
            group = theme.link[(size_t) i];
            rows[(size_t) i].link->repaint();
        }
    }
    const float shapeValues[] = { theme.shape.roundness, theme.shape.gloss, theme.shape.hardness, theme.shape.shadow, theme.shape.depth };
    for (size_t i = 0; i < shapeSliders.size(); ++i)
        shapeSliders[i].setValue (shapeValues[i] * 100.0, juce::dontSendNotification);
    volumeStyleBox.setSelectedItemIndex (juce::jlimit (0, 3, theme.shape.volumeStyle), juce::dontSendNotification);
    glossStyleBox.setSelectedItemIndex (juce::jlimit (0, style::Shape::numGlossStyles - 1, theme.shape.glossStyle), juce::dontSendNotification);
    edgeStyleBox.setSelectedItemIndex (juce::jlimit (0, style::Shape::numEdgeStyles - 1, theme.shape.edgeStyle), juce::dontSendNotification);
    spotSize.setValue (theme.shape.spotSize * 100.0, juce::dontSendNotification);
    spotX.setValue (theme.shape.spotX * 100.0, juce::dontSendNotification);
    spotY.setValue (theme.shape.spotY * 100.0, juce::dontSendNotification);
    spotAnchor.setSelectedItemIndex (juce::jlimit (0, 8, theme.shape.spotAnchor), juce::dontSendNotification);
    bevelWidth.setValue (theme.shape.bevelWidth, juce::dontSendNotification);
    bevelOpacity.setValue (theme.shape.bevelOpacity * 100.0, juce::dontSendNotification);
    bevelFade.setValue (theme.shape.bevelFade * 100.0, juce::dontSendNotification);
    textureBox.setSelectedId (juce::jlimit (0, style::Shape::numTextures - 1, theme.shape.texture) + 1, juce::dontSendNotification);
    textureAmount.setValue (theme.shape.textureAmount * 100.0, juce::dontSendNotification);
    textureInvert.setToggleState (theme.shape.textureInvert, juce::dontSendNotification);
    ledHue.setValue (theme.ledHue, juce::dontSendNotification);
    ledInvert.setToggleState (theme.ledInvert, juce::dontSendNotification);
    paperTextureInvert.setToggleState (editedSurface().invert, juce::dontSendNotification);
    if (shapeExtras) shapeExtras->refresh();
    if (glossSwatch) glossSwatch->repaint();
    if (edgeSwatch) edgeSwatch->repaint();
    if (paperExtras) paperExtras->bind (editedSurface()); // (el tema puede ser otro: se vuelve a enlazar)
    showSpotControls();
    iconSet.setSelectedItemIndex (theme.icons.set, juce::dontSendNotification);
    iconLabels.setToggleState (theme.icons.labels, juce::dontSendNotification);
    iconSwatch->setEnabled (theme.icons.set != style::Icons::Classic && theme.icons.set != style::Icons::Flat && theme.icons.set != style::Icons::Pixel);
    const bool withPalette = theme.linkedTogether (ThemeZone::Toolbar, ThemeZone::Palettes);
    iconsLabel.setText (withPalette ? txt ("Iconos (y los de la paleta)") : txt ("Iconos de los botones"), juce::dontSendNotification);
    iconsLabel.setTooltip (withPalette ? txt ("«Botones superiores» está enlazado con «Paletas»: el color de los iconos vale también para los símbolos de la paleta")
                                       : txt ("Solo los botones de arriba. Enlaza «Botones superiores» con «Paletas» para que la paleta use el mismo color"));
    opacity.setValue (theme.imageOpacity * 100.0, juce::dontSendNotification);
    paperTextureBox.setSelectedId (juce::jlimit (0, style::Shape::numTextures - 1, editedSurface().kind) + 1, juce::dontSendNotification);
    paperTextureAmount.setValue (editedSurface().amount * 100.0, juce::dontSendNotification);
    mode.setSelectedItemIndex (theme.imageMode, juce::dontSendNotification);
    alignX.setSelectedItemIndex (theme.imageAlignX, juce::dontSendNotification);
    alignY.setSelectedItemIndex (theme.imageAlignY, juce::dontSendNotification);
    const bool hasImage = theme.imageFile.isNotEmpty();
    imageName.setText (hasImage ? theme.imageFile : txt ("(ninguna)"), juce::dontSendNotification);
    clearImage.setEnabled (hasImage);
    opacity.setEnabled (hasImage);
    mode.setEnabled (hasImage);
    alignX.setEnabled (hasImage);
    alignY.setEnabled (hasImage);
    if (redraw)
        repaint();
}

void ThemeEditor::changed (bool edit)
{
    // (sin repaint: al aplicar el tema se redibuja todo, esta ventana también)
    modified = edit;
    updateListButtons();
    committed.reset(); // al tocar algo, el tema que se probaba pasa a ser el elegido
    refreshControls (false);
    if (onChange)
        onChange();
}

//==============================================================================
void ThemeEditor::fillList()
{
    saved = folder.findChildFiles (juce::File::findFiles, false, "*.json");
    saved.sort();
    origins.clear();
    for (auto& f : saved)
        if (const auto v = juce::JSON::parse (f.loadFileAsString()); v["origen"].isObject())
        {
            const auto o = v["origen"];
            origins[f.getFileNameWithoutExtension()] = { f.getFileNameWithoutExtension(), o.getProperty ("usuario", {}).toString(),
                                                         o.getProperty ("ruta", {}).toString(), o.getProperty ("sha", {}).toString(),
                                                         o.getProperty ("descartada", {}).toString() };
        }
    buildItems();
}

void ThemeEditor::buildItems()
{
    // Plegados: se recuerda (en la carpeta de los temas)
    if (! foldedLoaded)
    {
        foldedLoaded = true;
        for (auto& t : juce::StringArray::fromTokens (folder.getChildFile ("plegados.txt").loadFileAsString(), ",", {}))
            if (t.trim().isNotEmpty()) folded.insert (t.getIntValue());
    }
    items.clear();
    for (int gIndex = 0; gIndex < 3; ++gIndex)
    {
        std::vector<ListItem> members;
        if (gIndex == 2)
            for (int i = 0; i < (int) Theme::builtIns().size(); ++i) members.push_back ({ 2, -1, i, -1 });
        else
            for (int i = 0; i < saved.size(); ++i)
                if ((origins.count (saved[i].getFileNameWithoutExtension()) > 0) == (gIndex == 1))
                    members.push_back ({ gIndex, -1, -1, i });
        if (members.empty()) continue;
        items.push_back ({ gIndex, gIndex, -1, -1 });
        if (folded.count (gIndex) == 0)
            items.insert (items.end(), members.begin(), members.end());
    }
    list.updateContent();
    list.repaint();
}

void ThemeEditor::toggleGroup (int gIndex)
{
    // Lo elegido se mantiene (si sigue a la vista)
    const int selSaved = savedIndexOf (list.getSelectedRow()), selBuilt = builtInIndexOf (list.getSelectedRow());
    const int prevSaved = savedIndexOf (previewedRow), prevBuilt = builtInIndexOf (previewedRow);
    if (folded.count (gIndex) > 0) folded.erase (gIndex); else folded.insert (gIndex);
    juce::StringArray ids;
    for (int f : folded) ids.add (juce::String (f));
    folder.createDirectory();
    folder.getChildFile ("plegados.txt").replaceWithText (ids.joinIntoString (","));
    buildItems();
    auto find = [this] (int s, int b) { for (int r = 0; r < (int) items.size(); ++r) if ((s >= 0 && items[(size_t) r].savedIndex == s) || (b >= 0 && items[(size_t) r].builtIn == b)) return r; return -1; };
    previewedRow = find (prevSaved, prevBuilt);
    selectQuietly (find (selSaved, selBuilt));
}

int ThemeEditor::rowOfSaved (int i)
{
    for (int r = 0; r < (int) items.size(); ++r)
        if (items[(size_t) r].savedIndex == i) return r;
    // En un grupo plegado: se despliega
    const int gIndex = i >= 0 && i < saved.size() && origins.count (saved[i].getFileNameWithoutExtension()) > 0 ? 1 : 0;
    if (folded.count (gIndex) > 0) { folded.erase (gIndex); buildItems(); return rowOfSaved (i); }
    return -1;
}

int ThemeEditor::rowOfBuiltIn (int i)
{
    for (int r = 0; r < (int) items.size(); ++r)
        if (items[(size_t) r].builtIn == i) return r;
    return -1;
}

int ThemeEditor::getNumRows()
{
    return (int) items.size();
}

void ThemeEditor::paintListBoxItem (int row, juce::Graphics& g, int width, int height, bool selected)
{
    if (isHeader (row))
    {
        // Cabecera de grupo: ▾/▸ y cuántos tiene (clic: plegar o desplegar)
        const int gIndex = items[(size_t) row].header;
        int count = 0;
        for (int i = 0; i < saved.size(); ++i)
            count += (gIndex == 0 && origins.count (saved[i].getFileNameWithoutExtension()) == 0)
                   || (gIndex == 1 && origins.count (saved[i].getFileNameWithoutExtension()) > 0) ? 1 : 0;
        if (gIndex == 2) count = (int) Theme::builtIns().size();
        g.fillAll (style::onField (juce::Colour (0xffeceff3)));
        g.setColour (style::fieldInk (juce::Colour (0xff505860)));
        g.setFont (juce::FontOptions (12.5f, juce::Font::bold));
        const juce::String names[] = { txt ("Tuyos"), txt ("De otros"), txt ("De fábrica") };
        g.drawText (juce::String::fromUTF8 (folded.count (gIndex) > 0 ? "\xe2\x96\xb8 " : "\xe2\x96\xbe ") + names[gIndex]
                        + "  (" + juce::String (count) + ")", 6, 0, width - 6, height, juce::Justification::centredLeft);
        return;
    }
    if (selected)
        g.fillAll (style::selectionColour());
    juce::String name;
    if (isBuiltIn (row))
        name = Theme::builtIns()[(size_t) builtInIndexOf (row)].name;
    else if (savedIndexOf (row) >= 0 && savedIndexOf (row) < saved.size())
        name = saved[savedIndexOf (row)].getFileNameWithoutExtension();
    if (renamer != nullptr && savedIndexOf (row) >= 0 && saved[savedIndexOf (row)].getFullPathName() == renamer->getComponentID())
        name = {}; // se está escribiendo su nombre encima
    g.setColour (selected ? juce::Colours::white : style::fieldInk());
    // Los tuyos en negrita; los de otros en cursiva; los de fábrica, normales
    g.setFont (juce::FontOptions (14.0f, isBuiltIn (row) ? juce::Font::plain
                                         : origins.count (name) > 0 ? juce::Font::italic : juce::Font::bold));
    // El tema por defecto: una estrella delante
    int nameX = 8;
    if (defaultThemeKey && name.isNotEmpty() && defaultThemeKey() == keyForRow (row))
    {
        juce::Path star;
        star.addStar ({ 13.0f, (float) height * 0.5f }, 5, 2.6f, 6.0f, 0.0f);
        g.fillPath (star);
        nameX = 22;
    }
    g.drawText (name, nameX, 0, width - nameX - (origins.count (name) > 0 ? 92 : 28), height, juce::Justification::centredLeft, true);
    if (! isBuiltIn (row) && origins.count (name) > 0)
    {
        // De otro usuario: de quién es, o que tiene versión nueva (clic: probarla), o que ya no tiene dueño
        const bool update = updates.count (name) > 0;
        g.setFont (juce::FontOptions (12.0f, update ? juce::Font::bold : juce::Font::plain));
        g.setColour (update ? (selected ? juce::Colours::yellow : juce::Colour (0xffc05000))
                            : (selected ? juce::Colours::white.withAlpha (0.7f) : style::fieldInk (juce::Colour (0xff808080))));
        const auto owner = origins[name].owner;
        const auto label = update ? txt ("nueva versión") : orphans.count (name) > 0 ? txt ("sin dueño") : owner;
        const int textW = juce::jmin (78, juce::roundToInt (juce::GlyphArrangement::getStringWidth (g.getCurrentFont(), label)) + 2);
        g.drawText (label, width - 6 - textW, 0, textW, height, juce::Justification::centredRight, true);
        if (! update && orphans.count (name) == 0)
        {
            // Su foto (redonda), a la izquierda de su nombre
            const juce::Rectangle<float> pic ((float) (width - 6 - textW - 22), ((float) height - 18.0f) * 0.5f, 18.0f, 18.0f);
            auto it = avatars.find (owner);
            if (it == avatars.end())
            {
                avatars[owner] = {};
                if (loadAvatar)
                {
                    juce::Component::SafePointer<ThemeEditor> safe (this);
                    loadAvatar (owner, [safe, owner] (juce::Image img)
                    {
                        if (safe == nullptr) return;
                        safe->avatars[owner] = img;
                        safe->list.repaint();
                    });
                }
            }
            if (auto& img = avatars[owner]; img.isValid())
            {
                juce::Graphics::ScopedSaveState save (g);
                juce::Path circle;
                circle.addEllipse (pic);
                g.reduceClipRegion (circle);
                g.drawImage (img, pic, juce::RectanglePlacement::fillDestination);
            }
            else
            {
                g.setColour (juce::Colour::fromHSV ((float) (owner.hashCode() & 255) / 255.0f, 0.45f, 0.75f, 1.0f));
                g.fillEllipse (pic);
                g.setColour (juce::Colours::white);
                g.setFont (juce::FontOptions (11.0f, juce::Font::bold));
                g.drawText (owner.substring (0, 1).toUpperCase(), pic, juce::Justification::centred);
            }
        }
    }
    else if (! isBuiltIn (row) && name.isNotEmpty())
    {
        // La casilla de compartir (en el Escaparate, para que otros lo añadan a su lista)
        const bool on = sharedThemes.count (name) > 0;
        auto box = juce::Rectangle<float> ((float) width - 26.0f, (float) height * 0.5f - 8.0f, 16.0f, 16.0f);
        g.setColour (juce::Colours::white.withAlpha (sharingConnected ? 1.0f : 0.5f));
        g.fillRoundedRectangle (box, 3.0f);
        g.setColour (juce::Colour (0xff606060).withAlpha (sharingConnected ? 1.0f : 0.4f));
        g.drawRoundedRectangle (box, 3.0f, 1.2f);
        if (on)
        {
            juce::Path tick;
            tick.startNewSubPath (box.getX() + 3.5f, box.getCentreY());
            tick.lineTo (box.getX() + 6.8f, box.getBottom() - 3.5f);
            tick.lineTo (box.getRight() - 3.0f, box.getY() + 3.5f);
            g.setColour (juce::Colour (0xff1f8f3a));
            g.strokePath (tick, juce::PathStrokeType (2.2f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }
    }
}

void ThemeEditor::listBoxItemDoubleClicked (int row, const juce::MouseEvent&) { ++renameToken; if (! isHeader (row)) useSelected(); }

void ThemeEditor::selectedRowsChanged (int row)
{
    if (isHeader (row) && ! quietSelection)
    {
        // Una cabecera no se elige: con las flechas se salta a la siguiente fila de tema
        const int dir = row >= previewedRow ? 1 : -1;
        int next = row + dir;
        while (next >= 0 && next < (int) items.size() && isHeader (next)) next += dir;
        if (next < 0 || next >= (int) items.size()) next = previewedRow;
        list.selectRow (next);
        return;
    }
    selectionChangedAt = juce::Time::getMillisecondCounter();
    updateListButtons();
    // Con las flechas (o cualquier cambio de la fila elegida): igual que un clic, se prueba
    if (! quietSelection && row >= 0 && row != previewedRow)
        previewRow (row);
}

bool ThemeEditor::loadRow (int row, Theme& out)
{
    if (isBuiltIn (row))
    {
        out = Theme::builtIns()[(size_t) builtInIndexOf (row)];
        return true;
    }
    const int i = savedIndexOf (row);
    return i >= 0 && i < saved.size() && Theme::loadFrom (saved[i], images, out);
}

juce::String ThemeEditor::keyForRow (int row) const
{
    if (isBuiltIn (row))
        return "fabrica:" + Theme::builtIns()[(size_t) builtInIndexOf (row)].name;
    if (savedIndexOf (row) >= 0 && savedIndexOf (row) < saved.size())
        return "tuyo:" + saved[savedIndexOf (row)].getFileNameWithoutExtension();
    return {};
}

void ThemeEditor::listBoxItemClicked (int row, const juce::MouseEvent& e)
{
    if (isHeader (row))
    {
        toggleGroup (items[(size_t) row].header);
        return;
    }
    if (e.mods.isPopupMenu() && setDefaultThemeKey && keyForRow (row).isNotEmpty())
    {
        // Clic derecho: tema por defecto
        const auto key = keyForRow (row);
        const bool isDefault = defaultThemeKey && defaultThemeKey() == key;
        juce::PopupMenu m;
        m.addItem (1, txt ("Tema por defecto (al empezar de cero o importar un MIDI)"), true, isDefault);
        const bool factory = isBuiltIn (row);
        const int at = builtInIndexOf (row), last = (int) Theme::builtIns().size() - 1;
        const auto name = factory ? Theme::builtIns()[(size_t) at].name : juce::String();
        if (ownsFactory())
        {
            m.addSeparator();
            if (factory)
            {
                m.addSectionHeader (txt ("De fábrica, para todos"));
                m.addItem (3, txt ("Guardar en él los cambios"), modified && row == list.getSelectedRow());
                m.addItem (4, txt ("Renombrar..."));
                m.addItem (5, txt ("Subirlo en la lista"), at > 0);
                m.addItem (6, txt ("Bajarlo en la lista"), at < last);
                m.addItem (7, txt ("Quitarlo de los de fábrica..."), last > 0);
            }
            else
                m.addItem (2, txt ("Añadir a los temas de fábrica (para todos)..."));
        }
        juce::Component::SafePointer<ThemeEditor> safe (this);
        m.showMenuAsync (juce::PopupMenu::Options().withMousePosition(), [safe, key, isDefault, row, name] (int r)
        {
            if (safe == nullptr || r == 0) return;
            if (r == 1)
            {
                safe->setDefaultThemeKey (isDefault ? juce::String() : key);
                safe->list.repaint();
            }
            else if (r == 2) safe->addToFactory (row);
            else if (r == 3) safe->updateFactory();
            else if (r == 4) safe->renameFactory (name);
            else if (r == 5 || r == 6)
                safe->changeFactory ([name, up = r == 5] (std::vector<Theme>& all)
                {
                    for (int i = 0; i < (int) all.size(); ++i)
                        if (all[(size_t) i].name == name)
                        {
                            const int to = i + (up ? -1 : 1);
                            if (to >= 0 && to < (int) all.size()) std::swap (all[(size_t) i], all[(size_t) to]);
                            return;
                        }
                }, txt ("Temas de fábrica: otro orden"), name);
            else if (r == 7) safe->deleteSelected();
        });
        return;
    }
    if (! isBuiltIn (row))
    {
        const int i = savedIndexOf (row);
        const auto name = i >= 0 && i < saved.size() ? saved[i].getFileNameWithoutExtension() : juce::String();
        if (origins.count (name) > 0)
        {
            if (updates.count (name) > 0 && e.x >= list.getVisibleRowWidth() - 100) { tryUpdate (row); return; } // «nueva versión»
        }
        else if (e.x >= list.getVisibleRowWidth() - 32) { toggleShared (row); return; } // la casilla de compartir
        // Clic en el tema que ya estaba elegido (y no es un doble clic): escribir su nombre
        // (el clic que acaba de elegirlo no cuenta: primero se elige, luego otro clic)
        if (row == previewedRow && row == list.getSelectedRow() && e.getNumberOfClicks() == 1 && ! asking
            && juce::Time::getMillisecondCounter() - selectionChangedAt > 350)
        {
            const int token = ++renameToken;
            juce::Component::SafePointer<ThemeEditor> safe (this);
            juce::Timer::callAfterDelay (450, [safe, token, row]
            {
                if (safe != nullptr && token == safe->renameToken && safe->list.getSelectedRow() == row)
                    safe->startRename (row);
            });
            return;
        }
    }
    // Al cambiar de fila ya lo ha hecho selectedRowsChanged; esto es para un clic en la fila elegida
    // cuando lo que se ve es otro tema
    if (row != previewedRow && row == list.getSelectedRow() && ! asking)
        previewRow (row);
}

void ThemeEditor::refreshZooms()
{
    if (! getZoom) return;
    const juce::ScopedValueSetter<bool> svs (updating, true);
    for (auto& row : rows)
        if (row.zoomKey.isNotEmpty())
            row.zoom.setValue (juce::roundToInt (getZoom (row.zoomKey) * 100.0), juce::dontSendNotification);
    scoreZoom.setValue (juce::roundToInt (getZoom ("partitura") * 100.0), juce::dontSendNotification);
}

void ThemeEditor::refreshShared()
{
    if (! loadShared) return;
    juce::Component::SafePointer<ThemeEditor> safe (this);
    loadShared ([safe] (bool connected, std::map<juce::String, juce::String> shared)
    {
        if (safe == nullptr) return;
        safe->sharingConnected = connected;
        safe->updateListButtons(); // (ya se sabe de quién es la cuenta)
        safe->sharedThemes = std::move (shared);
        safe->list.repaint();
        // Los tuyos compartidos que aquí no están (los compartiste desde otro aparato): se traen y
        // salen en «Tuyos» como los demás
        if (! safe->fetchShared) return;
        auto pending = std::make_shared<int> (0);
        for (auto& [name, shaAndPath] : safe->sharedThemes)
        {
            const auto dest = safe->folder.getChildFile (juce::File::createLegalFileName (name) + ".json");
            if (dest.existsAsFile()) continue;
            ++*pending;
            safe->fetchShared (shaAndPath, dest, [safe, pending] (bool)
            {
                if (--*pending > 0 || safe == nullptr) return;
                // La lista de nuevo, con lo elegido y lo que se probaba en su sitio
                const int sel = safe->savedIndexOf (safe->list.getSelectedRow()), prev = safe->savedIndexOf (safe->previewedRow);
                const int selB = safe->builtInIndexOf (safe->list.getSelectedRow()), prevB = safe->builtInIndexOf (safe->previewedRow);
                const auto selFile = sel >= 0 ? safe->saved[sel] : juce::File(), prevFile = prev >= 0 ? safe->saved[prev] : juce::File();
                safe->fillList();
                const int s2 = safe->saved.indexOf (selFile), p2 = safe->saved.indexOf (prevFile);
                safe->previewedRow = p2 >= 0 ? safe->rowOfSaved (p2) : (prevB >= 0 ? safe->rowOfBuiltIn (prevB) : -1);
                safe->selectQuietly (s2 >= 0 ? safe->rowOfSaved (s2) : (selB >= 0 ? safe->rowOfBuiltIn (selB) : -1));
            });
        }
    });
    if (checkOrigins && ! origins.empty())
    {
        std::vector<Origin> list;
        for (auto& [n, o] : origins) list.push_back (o);
        checkOrigins (list, [safe] (std::map<juce::String, library::Entry> found, std::set<juce::String> gone)
        {
            if (safe == nullptr) return;
            safe->updates = std::move (found);
            safe->orphans = std::move (gone);
            safe->list.repaint();
        });
    }
}

void ThemeEditor::tryUpdate (int row)
{
    const int i = savedIndexOf (row);
    if (i < 0 || i >= saved.size() || ! fetchEntry) return;
    const auto file = saved[i];
    const auto name = file.getFileNameWithoutExtension();
    if (updates.count (name) == 0) return;
    const auto entry = updates[name];
    juce::Component::SafePointer<ThemeEditor> safe (this);
    fetchEntry (entry, [safe, file, name, entry] (bool ok, juce::File got)
    {
        if (safe == nullptr) return;
        Theme fresh;
        if (! ok || ! Theme::loadFrom (got, safe->images, fresh))
        {
            juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, txt ("Nueva versión"), txt ("No se pudo descargar."));
            return;
        }
        // Se ve ya (como al probar un tema); y se pregunta
        const auto before = safe->theme;
        safe->theme = fresh;
        if (safe->onPreview) safe->onPreview();
        juce::AlertWindow::showYesNoCancelBox (juce::MessageBoxIconType::QuestionIcon, txt ("Nueva versión de «") + name + txt ("»"),
            txt ("Así es la versión nueva que ha publicado ") + entry.owner + txt (" (la estás viendo ahora).\n\n¿Actualizar tu tema con ella?"),
            txt ("Actualizar"), txt ("Quedarme con la mía"), txt ("Decidir luego"), nullptr,
            juce::ModalCallbackFunction::create ([safe, file, name, entry, fresh, before] (int r) mutable
        {
            if (safe == nullptr) return;
            Theme mine;
            Theme::loadFrom (file, safe->images, mine);
            if (r == 1)
            {
                fresh.name = name;
                fresh.originOwner = mine.originOwner;
                fresh.originPath = mine.originPath;
                fresh.originSha = entry.sha;
                fresh.skippedSha = {};
                fresh.saveTo (file, false, safe->images);
                safe->theme = fresh;
                safe->entryTheme = fresh;
                safe->updates.erase (name);
                safe->modified = false; safe->updateButton.setEnabled (false);
                if (safe->onChange) safe->onChange(); // se queda puesto
            }
            else
            {
                if (r == 2) // esa versión no: no se vuelve a avisar de ella (sí de la siguiente)
                {
                    mine.skippedSha = entry.sha;
                    mine.saveTo (file, false, safe->images);
                    safe->updates.erase (name);
                }
                safe->theme = before;
                if (safe->onPreview) safe->onPreview();
            }
            safe->fillList();
            safe->refreshControls();
        }));
    });
}

void ThemeEditor::publishVersion (const juce::String& name)
{
    // Un tema tuyo expuesto que guardas con cambios: ¿la versión nueva, también en el Escaparate?
    if (sharedThemes.count (name) == 0 || ! setShared) return;
    const auto file = folder.getChildFile (name + ".json");
    juce::Component::SafePointer<ThemeEditor> safe (this);
    juce::AlertWindow::showOkCancelBox (juce::MessageBoxIconType::QuestionIcon, txt ("«") + name + txt ("» está expuesto"),
        txt ("¿Publicar esta versión? Quienes lo tienen verán «nueva versión» en su lista y podrán probarla antes de actualizar."),
        txt ("Publicar"), txt ("Ahora no"), nullptr,
        juce::ModalCallbackFunction::create ([safe, file, name] (int r)
    {
        if (safe == nullptr || r != 1) return;
        safe->setShared (file, true, safe->sharedThemes[name], [safe, name] (bool ok, juce::String newSha, juce::String error)
        {
            if (safe == nullptr) return;
            if (ok) safe->sharedThemes[name] = newSha;
            else juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, txt ("Publicar"), txt ("No se pudo: ") + error);
        });
    }));
}

void ThemeEditor::startRename (int row)
{
    const int i = savedIndexOf (row);
    if (i < 0 || i >= saved.size()) return;
    finishRename (false);
    renamer = std::make_unique<juce::TextEditor>();
    renamer->setText (saved[i].getFileNameWithoutExtension(), false);
    renamer->selectAll();
    renamer->onReturnKey = [this] { finishRename (true); };
    renamer->onEscapeKey = [this] { finishRename (false); };
    renamer->onFocusLost = [this] { finishRename (true); };
    list.addAndMakeVisible (*renamer);
    auto r = list.getRowPosition (row, true);
    renamer->setBounds (r.withTrimmedRight (origins.count (saved[i].getFileNameWithoutExtension()) > 0 ? 100 : 34).reduced (2, 1));
    renamer->setComponentID (saved[i].getFullPathName());
    renamer->grabKeyboardFocus();
}

void ThemeEditor::finishRename (bool commit)
{
    if (renamer == nullptr) return;
    auto ed = std::move (renamer); // antes de nada (onFocusLost llega otra vez al quitarlo)
    ed->onFocusLost = nullptr;
    const juce::File file (ed->getComponentID());
    const auto oldName = file.getFileNameWithoutExtension();
    const auto newName = juce::File::createLegalFileName (ed->getText().trim());
    juce::MessageManager::callAsync ([e = ed.release()] { delete e; });
    if (! commit || newName.isEmpty() || newName == oldName || ! file.existsAsFile())
        return;
    auto target = folder.getChildFile (newName + ".json");
    if (target.existsAsFile())
    {
        juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::InfoIcon, txt ("Renombrar"), txt ("Ya hay un tema con ese nombre."));
        return;
    }
    Theme t;
    if (! Theme::loadFrom (file, images, t)) return;
    t.name = newName;
    t.saveTo (target, false, images);
    file.deleteFile();
    if (theme.name == oldName) { theme.name = newName; entryTheme.name = newName; }
    // Si estaba expuesto, también allí (mismo contenido, nombre nuevo)
    if (sharedThemes.count (oldName) > 0 && renameShared)
    {
        const auto shaAndPath = sharedThemes[oldName];
        sharedThemes.erase (oldName);
        juce::Component::SafePointer<ThemeEditor> safe (this);
        renameShared (shaAndPath, newName, [safe, newName] (bool ok, juce::String newShaAndPath)
        {
            if (safe != nullptr && ok) { safe->sharedThemes[newName] = newShaAndPath; safe->list.repaint(); }
        });
    }
    fillList();
    for (int k = 0; k < saved.size(); ++k)
        if (saved[k] == target)
        {
            selectQuietly (rowOfSaved (k));
            previewedRow = rowOfSaved (k);
        }
}

void ThemeEditor::toggleShared (int row)
{
    const int i = savedIndexOf (row);
    if (i < 0 || i >= saved.size() || sharingBusy) return;
    if (! sharingConnected)
    {
        juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::InfoIcon, txt ("Compartir"),
                                                txt ("Para compartir tus temas, conecta tu cuenta de Social: «Explorar...» › «Conectar...»."));
        return;
    }
    const auto file = saved[i];
    const auto name = file.getFileNameWithoutExtension();
    const bool share = sharedThemes.count (name) == 0;
    const auto question = share ? txt ("¿Exponer este tema para que los demás usuarios lo puedan agregar a su lista?")
                                : txt ("¿Dejar de exponer este tema para que los demás usuarios lo puedan agregar a su lista?");
    juce::Component::SafePointer<ThemeEditor> safe (this);
    juce::AlertWindow::showOkCancelBox (juce::MessageBoxIconType::QuestionIcon, txt ("«") + name + txt ("»"), question,
                                        share ? txt ("Exponer") : txt ("Dejar de exponer"), txt ("Cancelar"), nullptr,
                                        juce::ModalCallbackFunction::create ([safe, file, name, share] (int r)
    {
        if (safe == nullptr || r != 1 || ! safe->setShared) return;
        safe->sharingBusy = true;
        const auto sha = share ? juce::String() : safe->sharedThemes[name];
        safe->setShared (file, share, sha, [safe, name, share] (bool ok, juce::String newSha, juce::String error)
        {
            if (safe == nullptr) return;
            safe->sharingBusy = false;
            if (! ok)
            {
                juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, txt ("Compartir"),
                                                        (share ? txt ("No se pudo exponer: ") : txt ("No se pudo dejar de exponer: ")) + error);
                return;
            }
            if (share) safe->sharedThemes[name] = newSha;
            else safe->sharedThemes.erase (name);
            safe->list.repaint();
        });
    }));
}

void ThemeEditor::selectQuietly (int row)
{
    const juce::ScopedValueSetter<bool> svs (quietSelection, true);
    if (row >= 0) list.selectRow (row);
    else list.deselectAllRows();
}

void ThemeEditor::previewRow (int row)
{
    // Con cambios sin guardar, antes de pasar a otro tema: guardarlos, descartarlos o seguir
    if (asking)
        return;
    if (modified)
    {
        asking = true;
        const int back = previewedRow;
        selectQuietly (back);
        juce::String target;
        if (isBuiltIn (row)) target = Theme::builtIns()[(size_t) builtInIndexOf (row)].name;
        else if (savedIndexOf (row) >= 0) target = saved[savedIndexOf (row)].getFileNameWithoutExtension();
        auto* w = new juce::AlertWindow (txt ("Cambios sin guardar"),
                                         txt ("Has cambiado este tema. ¿Guardar los cambios antes de pasar a «") + target + txt ("»?"),
                                         juce::MessageBoxIconType::QuestionIcon);
        w->addButton (txt ("Guardar..."), 1, juce::KeyPress (juce::KeyPress::returnKey));
        w->addButton (txt ("No guardar"), 2);
        w->addButton (txt ("Cancelar"), 0, juce::KeyPress (juce::KeyPress::escapeKey));
        juce::Component::SafePointer<ThemeEditor> safe (this);
        w->enterModalState (true, juce::ModalCallbackFunction::create ([safe, row, target] (int r)
        {
            if (safe == nullptr)
                return;
            safe->asking = false;
            if (r == 0)
                return;
            auto go = [safe, row, target]
            {
                if (safe == nullptr) return;
                safe->modified = false; safe->updateButton.setEnabled (false);
                // La fila puede haber cambiado al guardar (un tema nuevo en la lista): se busca por nombre
                int at = row;
                for (int i = 0; i < safe->getNumRows(); ++i)
                {
                    const auto name = safe->isHeader (i) ? juce::String() : safe->isBuiltIn (i) ? Theme::builtIns()[(size_t) safe->builtInIndexOf (i)].name
                                                          : safe->saved[safe->savedIndexOf (i)].getFileNameWithoutExtension();
                    if (name == target) { at = i; break; }
                }
                safe->selectQuietly (at);
                safe->previewRow (at);
            };
            if (r == 1)
                safe->saveDialog (safe->autoName(), [go] (bool ok) { if (ok) go(); });
            else
                go();
        }), true);
        w->toFront (true);
        return;
    }
    // Probar el tema (se ve en todo el programa, pero no se guarda). Al cerrar sin elegirlo, vuelve el que había.
    Theme t;
    if (! loadRow (row, t))
        return;
    if (! committed)
        committed = theme;
    theme = t;
    previewedRow = row;
    refreshControls();
    if (onPreview) onPreview();
    else if (onChange) onChange();
}

void ThemeEditor::revertPreview()
{
    if (! committed)
        return;
    theme = *committed;
    committed.reset();
    refreshControls();
    if (onPreview) onPreview();
}

void ThemeEditor::useSelected()
{
    if (modified)
    {
        // Con cambios sin guardar, «Usar» se queda con ellos: como tema nuevo, con nombre
        // y, guardado, se cierra la ventana
        revertPreview();
        saveDialog (autoName(), [this] (bool saved) { if (saved && onClose) onClose(); });
        return;
    }
    const int row = list.getSelectedRow();
    Theme t;
    if (loadRow (row, t))
    {
        theme = t;
        changed (false);
        if (applyLayout && theme.layout.isObject()) applyLayout (theme.layout);
        if (onClose) onClose();
    }
    else if (row >= 0)
        juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, "Tema", txt ("No se pudo leer ese tema."));
}

void ThemeEditor::updateListButtons()
{
    // Con uno tuyo; o con uno de fábrica, si son tuyos los de fábrica
    const int row = list.getSelectedRow();
    const bool mine = savedIndexOf (row) >= 0 || (isBuiltIn (row) && ownsFactory());
    remove.setEnabled (mine);
    updateButton.setEnabled (mine && modified); // solo con cambios que guardar
    saveAsButton.setButtonText (ownsFactory() ? txt ("Guardar como ▾") : txt ("Guardar como..."));
}

void ThemeEditor::factoryChanged()
{
    const int sel = list.getSelectedRow(), selSaved = savedIndexOf (sel), prevSaved = savedIndexOf (previewedRow);
    const auto selFile = selSaved >= 0 ? saved[selSaved] : juce::File(), prevFile = prevSaved >= 0 ? saved[prevSaved] : juce::File();
    const bool builtIn = isBuiltIn (sel);
    fillList();
    const int s = saved.indexOf (selFile), p = saved.indexOf (prevFile);
    int factoryRow = -1; // el de fábrica, por su nombre (puede haber cambiado de sitio)
    for (int i = 0; i < (int) Theme::builtIns().size(); ++i)
        if (Theme::builtIns()[(size_t) i].name == theme.name)
            factoryRow = rowOfBuiltIn (i);
    previewedRow = p >= 0 ? rowOfSaved (p) : builtIn ? factoryRow : -1;
    selectQuietly (s >= 0 ? rowOfSaved (s) : builtIn ? factoryRow : -1);
    updateListButtons();
}

void ThemeEditor::changeFactory (std::function<void (std::vector<Theme>&)> change, const juce::String& message, const juce::String& selectAfter)
{
    if (! editFactory) return;
    updateButton.setEnabled (false);
    remove.setEnabled (false);
    juce::Component::SafePointer<ThemeEditor> safe (this);
    editFactory (std::move (change), message, [safe, selectAfter] (bool ok, juce::String error)
    {
        if (safe == nullptr) return;
        if (! ok)
        {
            safe->updateListButtons();
            juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, txt ("Temas de fábrica"), txt ("No se pudo guardar: ") + error);
            return;
        }
        safe->fillList();
        safe->previewedRow = -1;
        for (int i = 0; i < (int) Theme::builtIns().size(); ++i)
            if (Theme::builtIns()[(size_t) i].name == selectAfter)
                safe->previewedRow = safe->rowOfBuiltIn (i);
        safe->selectQuietly (safe->previewedRow);
        safe->updateListButtons();
    });
}

void ThemeEditor::updateFactory()
{
    const auto name = Theme::builtIns()[(size_t) builtInIndexOf (list.getSelectedRow())].name;
    juce::Component::SafePointer<ThemeEditor> safe (this);
    juce::AlertWindow::showOkCancelBox (juce::MessageBoxIconType::QuestionIcon, txt ("Tema de fábrica"),
        txt ("«") + name + txt ("» cambia para todos los que usan el programa (lo ven la próxima vez que lo abren).\n\n¿Guardarlo?"),
        txt ("Guardar para todos"), txt ("Cancelar"), nullptr, juce::ModalCallbackFunction::create ([safe, name] (int r)
    {
        if (safe == nullptr || r != 1) return;
        auto& ed = *safe;
        ed.theme.name = name;
        if (ed.captureLayout) ed.theme.layout = ed.captureLayout();
        const Theme now = ed.theme;
        ed.entryTheme = now;
        ed.changed (false);
        ed.changeFactory ([now, name] (std::vector<Theme>& all)
        {
            for (auto& t : all)
                if (t.name == name) { t = now; return; }
            all.push_back (now);
        }, txt ("Tema de fábrica cambiado: ") + name, name);
    }));
}

void ThemeEditor::renameFactory (const juce::String& name)
{
    auto* w = new juce::AlertWindow (txt ("Renombrar el tema de fábrica"), txt ("Nombre nuevo, para todos:"), juce::MessageBoxIconType::NoIcon);
    w->addTextEditor ("name", name);
    w->addButton (txt ("Renombrar"), 1, juce::KeyPress (juce::KeyPress::returnKey));
    w->addButton ("Cancelar", 0, juce::KeyPress (juce::KeyPress::escapeKey));
    juce::Component::SafePointer<ThemeEditor> safe (this);
    w->enterModalState (true, juce::ModalCallbackFunction::create ([safe, w, name] (int r)
    {
        const auto next = w->getTextEditorContents ("name").trim();
        if (safe == nullptr || r != 1 || next.isEmpty() || next == name) return;
        if (safe->theme.name == name) safe->theme.name = next;
        safe->changeFactory ([name, next] (std::vector<Theme>& all)
        {
            for (auto& t : all)
                if (t.name == name) t.name = next;
        }, txt ("Tema de fábrica renombrado: ") + name + " -> " + next, next);
    }), true);
}

void ThemeEditor::addToFactory (int row)
{
    Theme t;
    if (! loadRow (row, t)) return;
    if (savedIndexOf (row) >= 0) t.name = saved[savedIndexOf (row)].getFileNameWithoutExtension();
    const bool replaces = std::any_of (Theme::builtIns().begin(), Theme::builtIns().end(), [&] (const Theme& b) { return b.name == t.name; });
    juce::Component::SafePointer<ThemeEditor> safe (this);
    juce::AlertWindow::showOkCancelBox (juce::MessageBoxIconType::QuestionIcon, txt ("Añadir a los de fábrica"),
        txt ("«") + t.name + (replaces ? txt ("» ya existe entre los de fábrica: se cambia por este, para todos los que usan el programa.\n\n¿Cambiarlo?")
                                       : txt ("» saldrá entre los de fábrica de todos los que usan el programa. El tuyo sigue en tu lista.\n\n¿Añadirlo?")),
        replaces ? txt ("Cambiarlo para todos") : txt ("Añadir para todos"), txt ("Cancelar"), nullptr,
        juce::ModalCallbackFunction::create ([safe, t] (int r)
    {
        if (safe == nullptr || r != 1) return;
        safe->changeFactory ([t] (std::vector<Theme>& all)
        {
            for (auto& b : all)
                if (b.name == t.name) { b = t; return; }
            all.push_back (t);
        }, txt ("Tema de fábrica: ") + t.name, t.name);
    }));
}

void ThemeEditor::updateSelected()
{
    if (isBuiltIn (list.getSelectedRow()) && ownsFactory())
    {
        updateFactory();
        return;
    }
    // Los cambios, en el tema elegido de tu lista (sin preguntar el nombre)
    const int i = savedIndexOf (list.getSelectedRow());
    if (i < 0 || i >= saved.size())
    {
        juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::InfoIcon, txt ("Actualizar"),
                                                txt ("Elige en la lista uno de tus temas (los de fábrica no se cambian: usa «Guardar como...»)."));
        return;
    }
    const auto file = saved[i];
    Theme old;
    Theme::loadFrom (file, images, old);
    theme.name = file.getFileNameWithoutExtension();
    theme.originOwner = old.originOwner; // si vino de otro, sigue sabiendo de dónde (para sus versiones)
    theme.originPath = old.originPath;
    theme.originSha = old.originSha;
    theme.skippedSha = old.skippedSha;
    if (captureLayout) theme.layout = captureLayout();
    theme.saveTo (file, false, images);
    entryTheme = theme;
    changed (false);
    modified = false;
    updateButton.setEnabled (false);
    showKeepState();
    publishVersion (file.getFileNameWithoutExtension());
}

void ThemeEditor::saveAs()
{
    if (! ownsFactory())
    {
        saveDialog (theme.name, {});
        return;
    }
    // El dueño de los de fábrica elige dónde (como en los sonidos FM)
    juce::PopupMenu m;
    m.addItem (1, txt ("En tus temas..."));
    m.addItem (2, txt ("De fábrica, para todos..."));
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (saveAsButton), [safe = juce::Component::SafePointer<ThemeEditor> (this)] (int r)
    {
        if (safe == nullptr) return;
        if (r == 1)      safe->saveDialog (safe->theme.name, {});
        else if (r == 2) safe->saveAsFactory();
    });
}

void ThemeEditor::saveAsFactory()
{
    auto* w = new juce::AlertWindow (txt ("Guardar entre los de fábrica"),
                                     txt ("Lo verán todos los que usan el programa, la próxima vez que lo abran.\nCon el nombre de uno que ya hay, lo cambia.\n\nNombre del tema:"),
                                     juce::MessageBoxIconType::QuestionIcon);
    w->addTextEditor ("name", theme.name);
    w->addButton (txt ("Guardar para todos"), 1, juce::KeyPress (juce::KeyPress::returnKey));
    w->addButton ("Cancelar", 0, juce::KeyPress (juce::KeyPress::escapeKey));
    w->enterModalState (true, juce::ModalCallbackFunction::create ([safe = juce::Component::SafePointer<ThemeEditor> (this), w] (int r)
    {
        const auto name = w->getTextEditorContents ("name").trim();
        if (safe == nullptr || r != 1 || name.isEmpty()) return;
        auto& self = *safe;
        self.theme.name = name;
        if (self.captureLayout) self.theme.layout = self.captureLayout();
        const Theme now = self.theme;
        self.entryTheme = now;
        self.changed (false);
        self.changeFactory ([now] (std::vector<Theme>& all)
        {
            for (auto& t : all)
                if (t.name == now.name) { t = now; return; }
            all.push_back (now);
        }, txt ("Tema de fábrica: ") + name, name);
    }), true);
    if (auto* ed = w->getTextEditor ("name")) { ed->grabKeyboardFocus(); ed->selectAll(); }
}

juce::String ThemeEditor::autoName() const
{
    // Sin el número del final, si ya era una variante («Bosque 2» -> «Bosque»)
    auto base = theme.name.trim();
    const auto last = base.fromLastOccurrenceOf (" ", false, false);
    if (last.isNotEmpty() && last.containsOnly ("0123456789") && base.contains (" "))
        base = base.upToLastOccurrenceOf (" ", false, false).trim();
    if (base.isEmpty())
        base = txt ("Tema");
    auto taken = [this] (const juce::String& name)
    {
        for (auto& b : Theme::builtIns())
            if (b.name.equalsIgnoreCase (name))
                return true;
        return folder.getChildFile (juce::File::createLegalFileName (name) + ".json").existsAsFile();
    };
    for (int n = 2;; ++n)
        if (const auto name = base + " " + juce::String (n); ! taken (name))
            return name;
}

void ThemeEditor::saveDialog (const juce::String& suggested, std::function<void (bool)> done)
{
    auto* w = new juce::AlertWindow (txt ("Guardar tema"), txt ("Nombre del tema:"), juce::MessageBoxIconType::NoIcon);
    w->addTextEditor ("name", suggested);
    w->addButton ("Guardar", 1, juce::KeyPress (juce::KeyPress::returnKey));
    w->addButton ("Cancelar", 0, juce::KeyPress (juce::KeyPress::escapeKey));
    w->enterModalState (true, juce::ModalCallbackFunction::create ([this, w, done] (int r)
    {
        const auto name = w->getTextEditorContents ("name").trim();
        const auto fileName = juce::File::createLegalFileName (name);
        if (r != 1 || fileName.isEmpty())
        {
            if (done) done (false);
            return;
        }
        folder.createDirectory();
        theme.name = name;
        if (captureLayout) theme.layout = captureLayout();
        theme.saveTo (folder.getChildFile (fileName + ".json"), false, images);
        fillList();
        for (int i = 0; i < saved.size(); ++i)
            if (saved[i].getFileNameWithoutExtension() == fileName)
            {
                selectQuietly (rowOfSaved (i));
                previewedRow = rowOfSaved (i);
            }
        changed (false);
        publishVersion (fileName); // si es uno tuyo expuesto: ¿también la versión nueva allí?
        if (done) done (true);
    }), true);    if (auto* ed = w->getTextEditor ("name")) ed->grabKeyboardFocus();
}

void ThemeEditor::requestClose (std::function<void()> close)
{
    revertPreview(); // si se estaba probando otro tema, vuelve el elegido (con sus cambios)
    if (! modified)
    {
        close();
        return;
    }
    const auto name = autoName();
    auto* w = new juce::AlertWindow (txt ("Salir sin guardar"),
                                     txt ("Has cambiado el tema. Se guardará un tema nuevo con el nombre «") + name
                                         + txt ("».\n\n¿Editar?\n\nSí: elegir el nombre y guardar.\n"
                                                "No: descartar los cambios y volver al tema que tenías al abrir el editor."),
                                     juce::MessageBoxIconType::QuestionIcon);
    w->addButton (txt ("Sí"), 1, juce::KeyPress (juce::KeyPress::returnKey));
    w->addButton ("No", 2);
    w->addButton (txt ("Seguir editando"), 0, juce::KeyPress (juce::KeyPress::escapeKey));
    w->enterModalState (true, juce::ModalCallbackFunction::create ([this, name, close] (int r)
    {
        if (r == 1)
        {
            saveDialog (name, [close] (bool saved) { if (saved) close(); });
        }
        else if (r == 2)
        {
            theme = entryTheme;
            modified = false;
            updateButton.setEnabled (false);
            refreshControls();
            if (onChange) onChange();
            close();
        }
    }), true);
}

void ThemeEditor::deleteSelected()
{
    if (const int row = list.getSelectedRow(); isBuiltIn (row) && ownsFactory())
    {
        const auto name = Theme::builtIns()[(size_t) builtInIndexOf (row)].name;
        if (Theme::builtIns().size() < 2)
        {
            juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::InfoIcon, txt ("Temas de fábrica"), txt ("Tiene que quedar al menos uno."));
            return;
        }
        juce::Component::SafePointer<ThemeEditor> safe (this);
        juce::AlertWindow::showOkCancelBox (juce::MessageBoxIconType::QuestionIcon, txt ("Quitar de los de fábrica"),
            txt ("«") + name + txt ("» deja de estar entre los de fábrica de todos los que usan el programa. A quien lo tenga puesto no le cambia.\n\n¿Quitarlo?"),
            txt ("Quitar para todos"), txt ("Cancelar"), nullptr, juce::ModalCallbackFunction::create ([safe, name] (int r)
        {
            if (safe == nullptr || r != 1) return;
            safe->changeFactory ([name] (std::vector<Theme>& all)
            {
                all.erase (std::remove_if (all.begin(), all.end(), [&] (const Theme& t) { return t.name == name; }), all.end());
            }, txt ("Tema de fábrica quitado: ") + name, {});
        }));
        return;
    }
    const int i = savedIndexOf (list.getSelectedRow());
    if (i < 0 || i >= saved.size())
        return;
    const auto file = saved[i];
    const auto name = file.getFileNameWithoutExtension();
    const bool exposed = sharedThemes.count (name) > 0;
    juce::AlertWindow::showOkCancelBox (juce::MessageBoxIconType::QuestionIcon, txt ("Eliminar tema"),
        txt ("¿Eliminar el tema «") + name + txt ("»?\n(El aspecto actual no cambia.)")
            + (exposed ? txt ("\n\nEstá expuesto: deja de ser tuyo y pasa al limbo común («Sin dueño» en Social). "
                             "Quien lo tenga lo sigue teniendo, y desaparecerá de allí cuando ya nadie lo use.\n\n"
                             "Si quieres, podrás recuperarlo como tuyo (en Social › Sin dueño): solo tú puedes reclamar su autoría.")
                       : juce::String()),
        "Eliminar", "Cancelar", nullptr,
        juce::ModalCallbackFunction::create ([this, file, name, exposed] (int r)
        {
            if (r != 1) return;
            if (exposed && moveToLimbo)
            {
                const auto shaAndPath = sharedThemes[name];
                sharedThemes.erase (name);
                moveToLimbo (shaAndPath, [] (bool ok, juce::String error)
                {
                    if (! ok)
                        juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, txt ("Limbo"),
                                                                txt ("No se pudo pasar al limbo (sigue expuesto como tuyo): ") + error);
                });
            }
            file.deleteFile();
            // Queda elegido el siguiente (sin probarlo) y la lista con el teclado: se pueden borrar varios seguidos con Supr
            int row = list.getSelectedRow();
            fillList();
            previewedRow = -1;
            row = juce::jmin (row, (int) items.size() - 1);
            if (row > 0 && isHeader (row)) --row; // era el último de su grupo: el anterior
            selectQuietly (isHeader (row) ? -1 : row);
            updateListButtons();
            // Cuando la ventana recupera el teclado de la pregunta (el sistema tarda un poco en devolverlo)
            juce::Timer::callAfterDelay (150, [safe = juce::Component::SafePointer<ThemeEditor> (this)]
            {
                if (safe == nullptr || juce::Component::getNumCurrentlyModalComponents() > 1) return;
                if (auto* w = safe->getTopLevelComponent(); w != nullptr && ! w->hasKeyboardFocus (true)) w->toFront (true);
                safe->list.grabKeyboardFocus();
            });
        }));
}

void ThemeEditor::importTheme()
{
    chooser = std::make_unique<juce::FileChooser> (txt ("Abrir un tema"), juce::File(), "*.tema;*.json");
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                          [this] (const juce::FileChooser& fc)
    {
        const auto f = fc.getResult();
        if (! f.existsAsFile())
            return;
        Theme t;
        if (! Theme::loadFrom (f, images, t))
        {
            juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, txt ("Importar"),
                                                    f.getSize() == 0
                                                        ? txt ("Ese archivo está vacío (0 bytes): el tema no llegó a guardarse en él. "
                                                               "Si el tema sigue en tu lista, vuelve a exportarlo.")
                                                        : txt ("Ese archivo no es un tema."));
            return;
        }
        folder.createDirectory();
        auto target = folder.getChildFile (juce::File::createLegalFileName (t.name.isNotEmpty() ? t.name : f.getFileNameWithoutExtension()) + ".json");
        if (target.existsAsFile())
            target = target.getNonexistentSibling (false);
        t.saveTo (target, false, images); // la imagen ya está en la carpeta de imágenes
        theme = t;
        fillList();
        changed (false);
    });
}

void ThemeEditor::exportTheme()
{
    const auto name = juce::File::createLegalFileName (theme.name.isNotEmpty() ? theme.name : "tema");
    chooser = std::make_unique<juce::FileChooser> (txt ("Guardar el tema en un archivo"),
                                                   juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile (name + ".tema"),
                                                   "*.tema");
    chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::warnAboutOverwriting,
                          [this] (const juce::FileChooser& fc)
    {
        const auto f = fc.getResult();
        if (f != juce::File())
            theme.saveTo (f.withFileExtension (".tema"), true, images);
    });
}

void ThemeEditor::chooseImage()
{
    // Una tuya, o uno de los fondos que trae el programa
    struct Builtin { const char* label; const char* file; const char* data; int size; };
    static const Builtin builtins[] = {
        // (Dibujos propios, de tools/fondos/hacer_fondos.py. Los nombres de archivo no son los de los fondos de antes de la
        // 0.99.19, para no pisar la copia de quien tenga puesto uno de aquellos en un tema)
        { "Noche de Navidad (luna llena, trineo y cabaña)", "Noche de Navidad.jpg", BinaryData::navidad_luna_jpg, BinaryData::navidad_luna_jpgSize },
        { "Bosque nevado con aurora y luces", "Bosque con aurora.jpg", BinaryData::navidad_aurora_jpg, BinaryData::navidad_aurora_jpgSize },
    };
    juce::PopupMenu menu;
    menu.addItem (1, txt ("Una imagen tuya..."));
    menu.addSectionHeader (txt ("Fondos del programa"));
    for (int i = 0; i < (int) std::size (builtins); ++i)
        menu.addItem (10 + i, txt (builtins[i].label), true, theme.imageFile == builtins[i].file);
    juce::Component::SafePointer<ThemeEditor> safe (this);
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&chooseImageButton), [safe] (int r)
    {
        if (safe == nullptr || r == 0) return;
        if (r == 1) { safe->chooseOwnImage(); return; }
        const auto& b = builtins[juce::jlimit (0, (int) std::size (builtins) - 1, r - 10)];
        // Se deja una copia junto a los temas, como las tuyas (así el tema se exporta y comparte igual)
        safe->images.createDirectory();
        const auto target = safe->images.getChildFile (b.file);
        if (target.getSize() != (juce::int64) b.size)
            target.replaceWithData (b.data, (size_t) b.size);
        safe->theme.imageFile = target.getFileName();
        safe->changed();
    });
}

void ThemeEditor::chooseOwnImage()
{
    chooser = std::make_unique<juce::FileChooser> (txt ("Imagen tras la partitura"), juce::File::getSpecialLocation (juce::File::userPicturesDirectory),
                                                   "*.png;*.jpg;*.jpeg;*.gif;*.bmp");
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                          [this] (const juce::FileChooser& fc)
    {
        const auto f = fc.getResult();
        if (! f.existsAsFile())
            return;
        if (! juce::ImageFileFormat::loadFrom (f).isValid())
        {
            juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, txt ("Imagen"), txt ("No se pudo abrir esa imagen."));
            return;
        }
        // Se guarda una copia junto a los temas (así el tema no depende de dónde estaba)
        images.createDirectory();
        auto target = images.getChildFile (juce::File::createLegalFileName (f.getFileName()));
        if (target.existsAsFile() && target.getSize() != f.getSize())
            target = target.getNonexistentSibling (false);
        if (! target.existsAsFile())
            f.copyFileTo (target);
        theme.imageFile = target.getFileName();
        changed();
    });
}
void ThemeEditor::chooseTextureImage (std::function<void (bool)> done)
{
    chooser = std::make_unique<juce::FileChooser> (txt ("Imagen para la textura"), juce::File::getSpecialLocation (juce::File::userPicturesDirectory),
                                                   "*.png;*.jpg;*.jpeg;*.gif;*.bmp");
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                          [this, done] (const juce::FileChooser& fc)
    {
        const auto f = fc.getResult();
        bool chosen = false;
        if (f.existsAsFile())
        {
            if (! juce::ImageFileFormat::loadFrom (f).isValid())
                juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, txt ("Textura"), txt ("No se pudo abrir esa imagen."));
            else
            {
                // Una copia junto a los temas (como la imagen de fondo)
                images.createDirectory();
                auto target = images.getChildFile (juce::File::createLegalFileName (f.getFileName()));
                if (target.existsAsFile() && target.getSize() != f.getSize())
                    target = target.getNonexistentSibling (false);
                if (! target.existsAsFile())
                    f.copyFileTo (target);
                theme.textureFile = target.getFileName();
                chosen = true;
            }
        }
        done (chosen);
    });
}

void ThemeEditor::showSpotControls()
{
    // Solo con el brillo "Punto de luz"; las filas se quedan reservadas para que nada salte de sitio
    const bool spot = theme.shape.glossStyle == 2 && page == 1;
    for (juce::Component* c : { (juce::Component*) &spotSize, (juce::Component*) &spotX, (juce::Component*) &spotY,
                                (juce::Component*) &spotAnchor, (juce::Component*) &spotSizeLabel,
                                (juce::Component*) &spotAnchorLabel, (juce::Component*) &spotXLabel, (juce::Component*) &spotYLabel })
        c->setVisible (spot);
    // Las líneas del bisel, solo con el volumen «Bisel»
    const bool bevel = (theme.shape.volumeStyle == 3 || theme.shape.edgeStyle != 0) && page == 1;
    // Con bisel, el relieve lo dan el grosor y la opacidad del borde: el «Volumen» solo dice cuánto
    // se hunde la pieza al pulsarla (antes seguía llamándose «Volumen» y parecía no hacer nada)
    shapeLabels[4].setText (theme.shape.volumeStyle == 3 ? txt ("Hundido al pulsar") : txt ("Volumen"), juce::dontSendNotification);
    shapeSliders[4].setTooltip (theme.shape.volumeStyle == 3
        ? txt ("Con «Bisel», el relieve lo dan el grosor y la opacidad del borde; esto dice cuánto se oscurece y se hunde la pieza al pulsarla (0 = nada; 200 = el doble)")
        : txt ("Cuánto volumen tienen las piezas (0 = plano; 200 = el doble); cómo es, en «Tipo de volumen»"));
    for (juce::Component* c : { (juce::Component*) &bevelWidth, (juce::Component*) &bevelOpacity, (juce::Component*) &bevelFade,
                                (juce::Component*) &bevelWidthLabel, (juce::Component*) &bevelOpacityLabel, (juce::Component*) &bevelFadeLabel })
        c->setVisible (bevel);
    // El color del contorno, solo con ese borde (los otros son luz y sombra)
    if (edgeSwatch)
        edgeSwatch->setVisible (theme.shape.edgeStyle == 2 && page == 1);

    // Plano: lo que es del relieve no hace nada, y sale apagado (el redondeo, la textura y los números, sí)
    const bool on = theme.relief;
    for (size_t i = 1; i < shapeSliders.size(); ++i)
    {
        shapeSliders[i].setEnabled (on);
        shapeLabels[i].setEnabled (on);
    }
    for (juce::Component* c : std::initializer_list<juce::Component*> { &volumeStyleBox, &glossStyleBox, &volumeStyleLabel, &glossStyleLabel, &edgeStyleBox, &edgeStyleLabel, &spotSize, &spotX, &spotY, &spotAnchor,
                                &spotSizeLabel, &spotAnchorLabel, &spotXLabel, &spotYLabel, &bevelWidth, &bevelOpacity, &bevelFade, &bevelWidthLabel, &bevelOpacityLabel, &bevelFadeLabel,
                                glossSwatch.get(), edgeSwatch.get() })
        if (c != nullptr)
            c->setEnabled (on);
}

} // namespace ss
