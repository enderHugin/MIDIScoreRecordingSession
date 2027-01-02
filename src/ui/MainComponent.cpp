// MainComponent.cpp
#include "EffectChooser.h"
#include "ShortcutEditor.h"
#include "MainComponent.h"
#include "../audio/InstrumentPreview.h"
#include "FactorySounds.h"
#include "FactoryStart.h"
#include "../audio/FactoryHooks.h"
#include "../util/ReadFile.h"
#include "../model/DynamicsFromPlaying.h"
#include "../model/TempoFromPlaying.h"
#include "../audio/RenderedPlayback.h"
#include "ThemeEditor.h"
#include "../util/AppLog.h"
#include "../audio/StreamAudio.h"
#include "LibraryDialog.h"
#include "OpeningWork.h"
#include "../model/MusicXml.h"
#include "Omr.h"
#include "../audio/BasicSynth.h"
#include "../audio/Sampler.h"
#include "../audio/Dx7Synth.h"
#include "../audio/AdditiveSynth.h"
#include "AdditiveEditor.h"
#include "../audio/AudioInput.h"
#include "../audio/AudioExport.h"
#include "ScorePrint.h"
#include "FileAssociations.h"
#include "IconSets.h"
#include "InstrumentChooser.h"
#include "QrCode.h"
#include "Working.h"
#include "UnsureReview.h"
#include "PianoTranscriber.h"
#include "../transcribe/TempoFit.h"
#include "WebDownload.h"
#include "../util/Store.h"
#if JUCE_WASM
 #include <emscripten.h>
#endif
#include "../audio/GmMap.h"
#include "../model/Hyphenation.h"
#include "Style.h"
#include "../model/Notation.h"
#include "../net/CastServer.h"
#include "../net/Chromecast.h"
#include "../model/SongIO.h"
#include "HelpText.h"
#include <juce_audio_utils/juce_audio_utils.h>
#include <limits>

namespace ss
{
juce::String libraryTestServer(); // más abajo

namespace
{

/** En la web: lo guardado, al almacén del navegador ya, sin esperar a la copia de cada poco (lo que no
    puede perderse si la página se cierra de golpe: la cuenta al conectarse). */
void saveBrowserStorageNow()
{
   #if JUCE_WASM
    MAIN_THREAD_ASYNC_EM_ASM ({ if (Module.msrsPersistNow) Module.msrsPersistNow(); });
   #endif
}
}
namespace
{
juce::PropertiesFile& initSettings (juce::ApplicationProperties& props)
{
    juce::PropertiesFile::Options options;
    options.applicationName = "MIDIScoreRecordingSession";
    options.filenameSuffix = ".settings";
    options.folderName = "MIDIScoreRecordingSession";
    options.osxLibrarySubFolder = "Application Support";
    props.setStorageParameters (options);

    // Ajustes de los nombres anteriores (ScoreRecordingSession, ScoreSession): se copian una vez al nuevo.
    auto newFile = options.getDefaultFile();
    for (auto* oldName : { "ScoreRecordingSession", "ScoreSession" })
    {
        if (newFile.existsAsFile())
            break;
        auto oldOptions = options;
        oldOptions.applicationName = oldName;
        oldOptions.folderName = oldName;
        auto oldFile = oldOptions.getDefaultFile();
        if (oldFile.existsAsFile())
        {
            newFile.getParentDirectory().createDirectory();
            oldFile.copyFileTo (newFile);
        }
    }
    return *props.getUserSettings();
}

const juce::String projectExtension = ".session";
const juce::String oldProjectExtension = ".sesion"; // hasta la 0.11: se siguen abriendo
const juce::Colour face { 0xffd4d0c8 };
constexpr int titleHeight = 18;
constexpr int mixerHeight = 236;
} // namespace

//==============================================================================
MainComponent::ClassicLook::ClassicLook()
{
    applyTint ({});
}

void MainComponent::ClassicLook::applyTint (const style::Tint& t)
{
    tint = t;
    const auto ink = t.ink();
    const auto face = t.apply (style::face);
    auto scheme = juce::LookAndFeel_V4::getLightColourScheme();
    scheme.setUIColour (ColourScheme::windowBackground, face);
    scheme.setUIColour (ColourScheme::widgetBackground, t.apply (juce::Colour (0xffe8e6e0)));
    scheme.setUIColour (ColourScheme::menuBackground, t.isNeutral() ? juce::Colours::white : t.apply (juce::Colour (0xfff0f0f0)));
    scheme.setUIColour (ColourScheme::outline, t.apply (juce::Colour (0xff808080)));
    scheme.setUIColour (ColourScheme::defaultText, ink);
    scheme.setUIColour (ColourScheme::defaultFill, style::selectionColour());
    scheme.setUIColour (ColourScheme::highlightedText, juce::Colours::white);
    scheme.setUIColour (ColourScheme::highlightedFill, style::selectionColour());
    scheme.setUIColour (ColourScheme::menuText, t.isNeutral() || ! t.darkBackground() ? juce::Colours::black : juce::Colours::white);
    setColourScheme (scheme);
    setColour (juce::TextButton::buttonColourId, style::face); // se tiñe al dibujar (drawButtonBackground)
    setColour (juce::TextButton::textColourOffId, ink);

    setColour (juce::GroupComponent::textColourId, ink);
    setColour (juce::GroupComponent::outlineColourId, t.apply (juce::Colour (0xff808080)));
    // Los campos (desplegables, casillas de número, cuadros de texto, listas): con su propio tinte
    setColour (juce::ComboBox::backgroundColourId, style::field());
    setColour (juce::ComboBox::textColourId, style::fieldInk());       // fondo claro: texto y flecha oscuros
    setColour (juce::ComboBox::arrowColourId, style::fieldInk (juce::Colour (0xff404040)));
    setColour (juce::Label::textColourId, ink);
    setColour (juce::Slider::textBoxTextColourId, style::fieldInk());
    setColour (juce::Slider::textBoxBackgroundColourId, style::field());
    setColour (juce::ToggleButton::textColourId, ink);
    setColour (juce::ToggleButton::tickColourId, ink);
    setColour (juce::ToggleButton::tickDisabledColourId, ink.withAlpha (0.5f));
    setColour (juce::TooltipWindow::backgroundColourId, juce::Colour (0xffffffe1));
    setColour (juce::TooltipWindow::textColourId, juce::Colours::black);
    setColour (juce::PopupMenu::backgroundColourId, t.isNeutral() ? juce::Colours::white : t.apply (juce::Colour (0xfff0f0f0)));
    setColour (juce::PopupMenu::textColourId, t.isNeutral() || ! t.darkBackground() ? juce::Colours::black : juce::Colours::white);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, style::selectionColour());
    setColour (juce::ListBox::backgroundColourId, style::field());
    setColour (juce::ListBox::textColourId, style::fieldInk());
    // La lista de archivos de JUCE (en Linux sin zenity): también es un campo
    setColour (juce::DirectoryContentsDisplayComponent::textColourId, style::fieldInk());
    setColour (juce::DirectoryContentsDisplayComponent::highlightColourId, style::selectionColour());
    setColour (juce::DirectoryContentsDisplayComponent::highlightedTextColourId, style::readable (juce::Colours::white, style::selectionColour()));
    setColour (juce::TextEditor::backgroundColourId, style::field());
    setColour (juce::TextEditor::textColourId, style::fieldInk());
    setColour (juce::TableHeaderComponent::backgroundColourId, face);
    setColour (juce::TableHeaderComponent::textColourId, ink);
    setColour (juce::DocumentWindow::textColourId, juce::Colours::white);
}

namespace
{
/** La franja de la barra de título: con relieve, un degradado; si no, plana. */
void paintTitleBand (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour base)
{
    if (style::relief())
    {
        g.setGradientFill (juce::ColourGradient (base.brighter (0.35f), 0.0f, r.getY(), base.darker (0.25f), 0.0f, r.getBottom(), false));
        g.fillRect (r);
        g.setColour (juce::Colours::white.withAlpha (0.25f));
        g.drawHorizontalLine ((int) r.getY(), r.getX(), r.getRight());
    }
    else
    {
        g.setColour (base);
        g.fillRect (r);
    }
}

/** Cerrar: una X blanca sobre la barra; al pasar por encima, fondo rojo (en la esquina redondeada, siguiendo la curva). */
class TitleCloseButton : public juce::Button
{
public:
    TitleCloseButton() : juce::Button ("close") { setTooltip (juce::String::fromUTF8 ("Cerrar")); }
    void paintButton (juce::Graphics& g, bool over, bool down) override
    {
        auto r = getLocalBounds().toFloat();
        if (over || down)
        {
            juce::Graphics::ScopedSaveState save (g);
            if (auto* w = findParentComponentOfClass<juce::DocumentWindow>(); w != nullptr && style::roundedWindow (*w))
            {
                // La esquina de arriba a la derecha de la ventana, redondeada: el rojo no se sale
                const auto inWindow = w->getLocalArea (this, getLocalBounds()).toFloat();
                juce::Path clip;
                clip.addRoundedRectangle (w->getLocalBounds().toFloat(), style::windowRadius());
                clip.applyTransform (juce::AffineTransform::translation (-inWindow.getX(), -inWindow.getY()));
                g.reduceClipRegion (clip);
            }
            g.setColour (down ? juce::Colour (0xffa01d12) : juce::Colour (0xffc42b1c));
            g.fillRect (r.withTop (r.getY() - 8.0f).withRight (r.getRight() + 8.0f));
        }
        const float s = juce::jmin (r.getWidth(), r.getHeight()) * 0.28f;
        const auto c = r.getCentre();
        juce::Path x;
        x.startNewSubPath (c.x - s, c.y - s); x.lineTo (c.x + s, c.y + s);
        x.startNewSubPath (c.x + s, c.y - s); x.lineTo (c.x - s, c.y + s);
        g.setColour (juce::Colours::white);
        g.strokePath (x, juce::PathStrokeType (1.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }
};
} // namespace

namespace
{
/** La sombra de las ventanas sueltas. Son cuatro tiras alrededor de su rectángulo: con las esquinas redondeadas, el
    trozo de esquina que queda dentro del rectángulo lo pone la propia ventana (fillResizableWindowBackground), con
    esta misma sombra. Por eso se apunta en la ventana cuándo la lleva. */
const juce::DropShadow windowShadow (juce::Colours::black.withAlpha (0.4f), 10, { 0, 2 });

class WindowShadower : public juce::DropShadower
{
public:
    explicit WindowShadower (juce::Component& c) : juce::DropShadower (windowShadow), window (&c) { count (1); }
    ~WindowShadower() override { count (-1); }
    static bool isOn (const juce::Component& c) { return (int) c.getProperties().getWithDefault ("sombras", 0) > 0; }
private:
    void count (int d)
    {
        if (window == nullptr)
            return;
        window->getProperties().set ("sombras", (int) window->getProperties().getWithDefault ("sombras", 0) + d);
        window->repaint();
    }
    juce::Component::SafePointer<juce::Component> window;
};
} // namespace

std::unique_ptr<juce::DropShadower> MainComponent::ClassicLook::createDropShadowerForComponent (juce::Component& c)
{
    return std::make_unique<WindowShadower> (c);
}

juce::Button* MainComponent::ClassicLook::createDocumentWindowButton (int buttonType)
{
    if (buttonType == juce::DocumentWindow::closeButton)
        return new TitleCloseButton();
    return LookAndFeel_V4::createDocumentWindowButton (buttonType);
}

void MainComponent::ClassicLook::drawDocumentWindowTitleBar (juce::DocumentWindow& window, juce::Graphics& g, int w, int h,
                                                             int, int, const juce::Image*, bool)
{
    // Barra de título de las ventanas flotantes, al estilo Windows 3.1. Con esquinas redondeadas, la
    // franja ya la ha pintado el fondo de la ventana de lado a lado (hasta la curva): aquí, solo el texto
    if (! style::roundedWindow (window))
        paintTitleBand (g, juce::Rectangle<float> ((float) w, (float) h), style::windowTitle (window.isActiveWindow()));
    g.setColour (juce::Colours::white);
    g.setFont (juce::FontOptions (12.0f, juce::Font::bold));
    g.drawText (window.getName(), 4, 0, w - 26, h, juce::Justification::centred, true);
}

void MainComponent::ClassicLook::fillResizableWindowBackground (juce::Graphics& g, int w, int h, const juce::BorderSize<int>& border,
                                                                juce::ResizableWindow& window)
{
    if (! style::roundedWindow (window))
    {
        LookAndFeel_V4::fillResizableWindowBackground (g, w, h, border, window);
        return;
    }
    const juce::Rectangle<float> all ((float) w, (float) h);
    if (WindowShadower::isOn (window))
    {
        // Por fuera de la curva, la sombra de alrededor sigue (si no, las esquinas quedaban como cuadritos claros)
        // (en el cuadro entero de cada esquina: el fondo va encima, y el filo de la curva no queda claro)
        juce::Graphics::ScopedSaveState corners (g);
        const int c = juce::jmin (w / 2, h / 2, (int) std::ceil (style::windowRadius()));
        juce::RectangleList<int> clip;
        for (const int x : { 0, w - c })
            for (const int y : { 0, h - c })
                clip.add (x, y, c, c);
        g.reduceClipRegion (clip);
        windowShadow.drawForRectangle (g, juce::Rectangle<int> (w, h));
    }
    juce::Graphics::ScopedSaveState save (g);
    juce::Path shape;
    shape.addRoundedRectangle (all, style::windowRadius());
    g.reduceClipRegion (shape);
    style::fillSurface (g, window.getBackgroundColour().withAlpha (1.0f), juce::Rectangle<int> (w, h));
    // La barra de título, de borde a borde y desde arriba del todo: sin esquinas sueltas entre la curva y la barra
    if (auto* doc = dynamic_cast<juce::DocumentWindow*> (&window); doc != nullptr && doc->getTitleBarHeight() > 0 && ! doc->isUsingNativeTitleBar())
        paintTitleBand (g, all.withHeight ((float) (border.getTop() + doc->getTitleBarHeight())), style::windowTitle (doc->isActiveWindow()));
}

void MainComponent::ClassicLook::drawResizableWindowBorder (juce::Graphics& g, int w, int h, const juce::BorderSize<int>& border,
                                                            juce::ResizableWindow& window)
{
    if (! style::roundedWindow (window))
    {
        LookAndFeel_V4::drawResizableWindowBorder (g, w, h, border, window);
        return;
    }
    const auto face = window.getBackgroundColour().withAlpha (1.0f);
    g.setColour (face.darker (0.55f));
    g.drawRoundedRectangle (juce::Rectangle<float> ((float) w, (float) h).reduced (0.5f), style::windowRadius(), 1.0f);
}

void MainComponent::ClassicLook::drawResizableFrame (juce::Graphics& g, int w, int h, const juce::BorderSize<int>& border)
{
    // Con relieve, el marco ya lo pone el borde redondeado de la ventana (este es cuadrado)
    if (! style::relief() && style::windowRadius() < 0.5f)
        LookAndFeel_V4::drawResizableFrame (g, w, h, border);
}

/** Una pestaña, con la apariencia del tema (volumen, brillo, redondeo, color): las de las ventanas y las dos de encima de
    la partitura. La elegida se une con lo de debajo. */
static void paintTab (juce::Graphics& g, juce::Rectangle<float> area, juce::Colour base, bool front, const juce::String& name, float fontHeight)
{
    const auto edge = style::windowFace().darker (0.45f);
    // La elegida pasa por encima de la raya hasta tocar la página
    const auto body = front ? area.withBottom (area.getBottom() + 1.0f) : area;
    // La silueta: las dos esquinas de arriba, con el «Redondeo» del tema, y abierta por abajo
    const float c = juce::jmin (style::rounded (5.0f), body.getHeight() * 0.8f, body.getWidth() * 0.5f);
    if (style::relief())
    {
        juce::Graphics::ScopedSaveState save (g);
        g.reduceClipRegion (body.getSmallestIntegerContainer());
        // La pieza llena su silueta (como botón suelto dejaba sitio alrededor para su sombra, y su borde y
        // el de la pestaña se veían como dos). Por abajo sigue, recortada: ahí no tiene borde
        const float extra = style::rounded (5.0f) + 8.0f;
        juce::Path piece;
        piece.addRoundedRectangle (body.getX() + 0.5f, body.getY() + 0.5f, body.getWidth() - 1.0f, body.getHeight() + extra, c);
        style::rubberPiece (g, piece, base, 5.0f, body.withHeight (body.getHeight() + extra), {});
    }
    else
    {
        juce::Path shape;
        shape.addRoundedRectangle (body.getX() + 0.5f, body.getY() + 0.5f, body.getWidth() - 1.0f, body.getHeight(), c, c, true, true, false, false);
        g.setColour (style::bg (base));
        g.fillPath (shape);
    }
    {
        // El borde, de una sola línea que dobla las esquinas (tres rayas sueltas no llegaban a juntarse)
        const float x1 = body.getX() + 0.5f, x2 = body.getRight() - 0.5f, top = body.getY() + 0.5f, bottom = body.getBottom();
        juce::Path outline;
        outline.startNewSubPath (x1, bottom);
        outline.lineTo (x1, top + c);
        if (c >= 0.5f) outline.quadraticTo (x1, top, x1 + c, top);
        outline.lineTo (x2 - c, top);
        if (c >= 0.5f) outline.quadraticTo (x2, top, x2, top + c);
        outline.lineTo (x2, bottom);
        g.setColour (front ? edge : edge.withAlpha (0.6f));
        g.strokePath (outline, juce::PathStrokeType (front ? 1.2f : 1.0f));
    }
    g.setColour (style::readable (front ? style::ink() : style::ink().withAlpha (0.8f), style::bg (base)));
    g.setFont (juce::FontOptions (fontHeight, front ? juce::Font::bold : juce::Font::plain));
    g.drawText (name, area.reduced (4.0f, 0.0f), juce::Justification::centred, true);
}

void MainComponent::ClassicLook::drawTabButton (juce::TabBarButton& button, juce::Graphics& g, bool isMouseOver, bool isMouseDown)
{
    const style::TintScope scope (tintFor (button));
    const bool front = button.isFrontTab();
    // La elegida baja hasta su página y se une a ella (sin raya); las demás, un poco más bajas, acaban
    // justo en la raya. Colores: los de los botones de la ventana («Ventanas» en el tema), así se
    // integran con su fondo.
    auto area = button.getActiveArea().toFloat();
    if (! front)
        area = area.withTrimmedBottom (1.0f).withTrimmedTop (3.0f);
    // El color sin teñir (como los botones): quien pinta le pone el tinte. Teñido dos veces salía mucho más oscuro.
    auto base = button.findColour (juce::TextButton::buttonColourId);
    if (isMouseOver && ! front)
        base = base.brighter (0.08f);
    if (isMouseDown)
        base = base.darker (0.05f);
    // Con relieve, la elegida y su página pueden ser una sola pieza que dibuja la ventana (debajo):
    // aquí, solo el nombre
    const bool fused = front && style::relief() && button.getTabbedButtonBar().getProperties().getWithDefault ("piezaUnida", false);
    if (fused)
    {
        // (la pieza es del color de las ventanas: el nombre, legible sobre él)
        g.setColour (style::readable (style::windowTint().ink(), style::windowFace()));
        g.setFont (juce::FontOptions (14.5f, juce::Font::bold));
        g.drawText (button.getButtonText(), area.reduced (4.0f, 0.0f), juce::Justification::centred, true);
        return;
    }
    paintTab (g, area, base, front, button.getButtonText(), front ? 14.5f : 13.5f);
}

void MainComponent::ClassicLook::drawTabAreaBehindFrontButton (juce::TabbedButtonBar& bar, juce::Graphics& g, int w, int h)
{
    const style::TintScope scope (tintFor (bar));
    // (con la pestaña elegida unida a su página, la raya es el borde de la pieza: la dibuja la ventana)
    if (style::relief() && (bool) bar.getProperties().getWithDefault ("piezaUnida", false))
        return;
    g.setColour (style::bg (style::face).darker (0.45f));
    g.drawHorizontalLine (h - 1, 0.0f, (float) w);
}

void MainComponent::ClassicLook::drawLabel (juce::Graphics& g, juce::Label& label)
{
    const style::TintScope scope (label);
    const auto ownBg = label.findColour (juce::Label::backgroundColourId);
    g.fillAll (ownBg);
    if (label.isBeingEdited())
        return;
    // El fondo que hay detrás: el de la etiqueta si lo tiene; si no, el de su zona
    // (el texto de una lista desplegable va sobre el fondo de la lista, normalmente blanco)
    auto behind = ownBg.getAlpha() > 200 ? ownBg : style::bg (style::face);
    if (auto* combo = dynamic_cast<juce::ComboBox*> (label.getParentComponent()); combo != nullptr && ownBg.getAlpha() <= 200)
        behind = combo->findColour (juce::ComboBox::backgroundColourId);
    const auto text = style::readable (label.findColour (juce::Label::textColourId), behind);
    const float alpha = label.isEnabled() ? 1.0f : 0.5f;
    const auto font = getLabelFont (label);
    g.setColour (text.withMultipliedAlpha (alpha));
    g.setFont (font);
    const auto area = getLabelBorderSize (label).subtractedFrom (label.getLocalBounds());
    g.drawFittedText (label.getText(), area, label.getJustificationType(),
                      juce::jmax (1, (int) ((float) area.getHeight() / font.getHeight())), label.getMinimumHorizontalScale());
    g.setColour (label.findColour (juce::Label::outlineColourId).withMultipliedAlpha (alpha));
    g.drawRect (label.getLocalBounds());
}

void MainComponent::ClassicLook::drawToggleButton (juce::Graphics& g, juce::ToggleButton& button, bool highlighted, bool down)
{
    const style::TintScope scope (button);
    const auto fontSize = juce::jmin (15.0f, (float) button.getHeight() * 0.75f);
    const auto tickWidth = fontSize * 1.1f;
    drawTickBox (g, button, 4.0f, ((float) button.getHeight() - tickWidth) * 0.5f, tickWidth, tickWidth,
                 button.getToggleState(), button.isEnabled(), highlighted, down);
    const auto text = style::overField (button) ? style::fieldInk()
                    : style::readable (button.findColour (juce::ToggleButton::textColourId), style::bg (style::face));
    g.setColour (text);
    g.setFont (fontSize);
    if (! button.isEnabled())
        g.setOpacity (0.5f);
    g.drawFittedText (button.getButtonText(),
                      button.getLocalBounds().withTrimmedLeft (juce::roundToInt (tickWidth) + 10).withTrimmedRight (2),
                      juce::Justification::centredLeft, 10);
}

void MainComponent::ClassicLook::drawTickBox (juce::Graphics& g, juce::Component& c, float x, float y, float w, float h,
                                              bool ticked, bool enabled, bool highlighted, bool down)
{
    if (! style::overField (c))
    {
        LookAndFeel_V4::drawTickBox (g, c, x, y, w, h, ticked, enabled, highlighted, down);
        return;
    }
    // Dentro de una lista (las entradas MIDI, los teclados de una pista): con la letra del campo
    const juce::Rectangle<float> box (x, y, w, h);
    g.setColour (style::fieldInk().withAlpha (0.5f));
    g.drawRoundedRectangle (box, 4.0f, 1.0f);
    if (ticked)
    {
        g.setColour (style::fieldInk());
        const auto tick = getTickShape (0.75f);
        g.fillPath (tick, tick.getTransformToScaleToFit (box.reduced (4, 5), false));
    }
}

void MainComponent::ClassicLook::drawButtonText (juce::Graphics& g, juce::TextButton& button, bool highlighted, bool down)
{
    // El fondo del botón tal como lo pinta drawButtonBackground (con el tinte de la zona)
    const style::TintScope scope (tintFor (button));
    const auto face = button.findColour (button.getToggleState() ? juce::TextButton::buttonOnColourId : juce::TextButton::buttonColourId);
    const auto colourId = button.getToggleState() ? juce::TextButton::textColourOnId : juce::TextButton::textColourOffId;
    const auto behind = style::bg (face.getAlpha() > 200 ? face : style::face);
    const auto text = style::readable (button.findColour (colourId), behind);
    const juce::Font font (getTextButtonFont (button, button.getHeight()));
    g.setFont (font);
    g.setColour (text.withMultipliedAlpha (button.isEnabled() ? 1.0f : 0.5f));
    const int yIndent = juce::jmin (4, button.proportionOfHeight (0.3f));
    const int cornerSize = juce::jmin (button.getHeight(), button.getWidth()) / 2;
    const int fontHeight = juce::roundToInt (font.getHeight() * 0.6f);
    const int leftIndent = juce::jmin (fontHeight, 2 + cornerSize / (button.isConnectedOnLeft() ? 4 : 2));
    const int rightIndent = juce::jmin (fontHeight, 2 + cornerSize / (button.isConnectedOnRight() ? 4 : 2));
    const int textWidth = button.getWidth() - leftIndent - rightIndent;
    if (textWidth > 0)
        g.drawFittedText (button.getButtonText(), leftIndent, yIndent, textWidth, button.getHeight() - yIndent * 2,
                          juce::Justification::centred, 2);
    juce::ignoreUnused (highlighted, down);
}

void MainComponent::ClassicLook::drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour& background,
                                                       bool highlighted, bool down)
{
    const style::TintScope scope (tintFor (b));
    if (! style::relief())
    {
        // Como el de JUCE, pero con el «Redondeo» del tema (a 0, cuadrados; antes, siempre redondos)
        const float corner = style::rounded (6.0f);
        const auto bounds = b.getLocalBounds().toFloat().reduced (0.5f, 0.5f);
        auto base = style::bg (background).withMultipliedSaturation (b.hasKeyboardFocus (true) ? 1.3f : 0.9f)
                                          .withMultipliedAlpha (b.isEnabled() ? 1.0f : 0.5f);
        if (down || highlighted)
            base = base.contrasting (down ? 0.2f : 0.05f);
        const bool l = b.isConnectedOnLeft(), r = b.isConnectedOnRight(), t = b.isConnectedOnTop(), bo = b.isConnectedOnBottom();
        juce::Path path;
        path.addRoundedRectangle (bounds.getX(), bounds.getY(), bounds.getWidth(), bounds.getHeight(), corner, corner,
                                  ! (l || t), ! (r || t), ! (l || bo), ! (r || bo));
        g.setColour (base);
        g.fillPath (path);
        if (const auto look = style::shapeTexture(); look.kind > 0 && look.amount > 0.01f)
        {
            juce::Graphics::ScopedSaveState save (g);
            g.reduceClipRegion (path);
            style::drawTexture (g, bounds, look, b.isEnabled() ? 1.0f : 0.5f);
        }
        g.setColour (b.findColour (juce::ComboBox::outlineColourId));
        g.strokePath (path, juce::PathStrokeType (1.0f));
        return;
    }
    const auto base = b.getToggleState() ? background.darker (0.12f) : background;
    style::rubberBody (g, b.getLocalBounds().toFloat(), base, 5.0f, down, highlighted);
}

void MainComponent::ClassicLook::drawComboBox (juce::Graphics& g, int width, int height, bool, int, int, int, int, juce::ComboBox& box)
{
    // Como la de JUCE, con las esquinas del «Redondeo» del tema
    const float corner = box.findParentComponentOfClass<juce::ChoicePropertyComponent>() != nullptr ? 0.0f : style::rounded (3.0f);
    const juce::Rectangle<float> bounds (0.0f, 0.0f, (float) width, (float) height);
    g.setColour (box.findColour (juce::ComboBox::backgroundColourId));
    g.fillRoundedRectangle (bounds, corner);
    g.setColour (box.findColour (juce::ComboBox::outlineColourId));
    g.drawRoundedRectangle (bounds.reduced (0.5f, 0.5f), corner, 1.0f);
    const juce::Rectangle<int> arrowZone (width - 30, 0, 20, height);
    juce::Path path;
    path.startNewSubPath ((float) arrowZone.getX() + 3.0f, (float) arrowZone.getCentreY() - 2.0f);
    path.lineTo ((float) arrowZone.getCentreX(), (float) arrowZone.getCentreY() + 3.0f);
    path.lineTo ((float) arrowZone.getRight() - 3.0f, (float) arrowZone.getCentreY() - 2.0f);
    g.setColour (box.findColour (juce::ComboBox::arrowColourId).withAlpha (box.isEnabled() ? 0.9f : 0.2f));
    g.strokePath (path, juce::PathStrokeType (2.0f));
}

void MainComponent::ClassicLook::drawMenuBarBackground (juce::Graphics& g, int width, int height, bool, juce::MenuBarComponent&)
{
    const style::TintScope scope (tint);
    style::panel (g, juce::Rectangle<float> ((float) width, (float) height), style::face, false); // sin la de los botones:
    style::drawSurfaceTexture (g, { (float) width, (float) height }, style::menuTexture());        // con la suya propia
}

void MainComponent::ClassicLook::drawPopupMenuBackground (juce::Graphics& g, int width, int height)
{
    // Los menús que se despliegan: como los de JUCE, con la textura del menú encima (dentro del borde)
    LookAndFeel_V4::drawPopupMenuBackground (g, width, height);
    style::drawSurfaceTexture (g, juce::Rectangle<float> ((float) width, (float) height).reduced (1.0f), style::menuTexture());
}

juce::Font MainComponent::ClassicLook::getMenuBarFont (juce::MenuBarComponent& bar, int, const juce::String&)
{
    // La letra de siempre, o la que haga falta para que quepan todos los menús (un móvil en vertical)
    const float usual = (float) bar.getHeight() * 0.7f;
    auto* model = bar.getModel();
    if (model == nullptr || bar.getWidth() <= 0)
        return juce::Font (juce::FontOptions (usual));
    const auto names = model->getMenuBarNames();
    float text = 0.0f;
    for (auto& n : names)
        text += juce::GlyphArrangement::getStringWidth (juce::Font (juce::FontOptions (usual)), n);
    const float room = (float) bar.getWidth() - (float) names.size() * 8.0f; // con el aire mínimo entre uno y otro
    return juce::Font (juce::FontOptions (juce::jlimit (9.5f, usual, usual * room / juce::jmax (1.0f, text))));
}

int MainComponent::ClassicLook::getMenuBarItemWidth (juce::MenuBarComponent& bar, int index, const juce::String& itemText)
{
    const auto font = getMenuBarFont (bar, index, itemText);
    float text = 0.0f;
    int count = 0;
    if (auto* model = bar.getModel())
        for (auto& n : model->getMenuBarNames())
        {
            text += juce::GlyphArrangement::getStringWidth (font, n);
            ++count;
        }
    const float air = count > 0 ? juce::jlimit (6.0f, (float) bar.getHeight(), ((float) bar.getWidth() - text) / (float) count - 0.5f) : (float) bar.getHeight();
    return (int) (juce::GlyphArrangement::getStringWidth (font, itemText) + air);
}

void MainComponent::ClassicLook::drawMenuBarItem (juce::Graphics& g, int width, int height, int, const juce::String& itemText,
                                                  bool isMouseOverItem, bool isMenuOpen, bool, juce::MenuBarComponent& bar)
{
    const style::TintScope scope (tint);
    // Sin ponerla gris cuando la ventana no es la activa (con paletas y ventanas flotantes casi
    // nunca lo es, y parecía desactivada)
    auto text = bar.findColour (juce::PopupMenu::textColourId);
    juce::Colour back = style::bg (style::face);
    if (isMenuOpen || isMouseOverItem)
    {
        back = style::selectionColour();
        g.setColour (back);
        g.fillRect (0, 0, width, height);
        text = juce::Colours::white;
    }
    g.setColour (style::readable (text, back));
    g.setFont (getMenuBarFont (bar, 0, itemText));
    g.drawFittedText (itemText, 0, 0, width, height, juce::Justification::centred, 1);
}

void MainComponent::ClassicLook::drawLinearSlider (juce::Graphics& g, int x, int y, int width, int height, float sliderPos,
                                                   float minSliderPos, float maxSliderPos, juce::Slider::SliderStyle sliderStyle,
                                                   juce::Slider& slider)
{
    const style::TintScope scope (tint);
    if (! style::relief() || slider.isBar() || slider.isTwoValue() || slider.isThreeValue())
    {
        LookAndFeel_V4::drawLinearSlider (g, x, y, width, height, sliderPos, minSliderPos, maxSliderPos, sliderStyle, slider);
        return;
    }
    const bool vertical = slider.isVertical();
    const juce::Rectangle<float> area ((float) x, (float) y, (float) width, (float) height);
    // Carril hundido (sombra interior, sin líneas)
    auto track = vertical ? area.withSizeKeepingCentre (6.0f, area.getHeight() + 4.0f)
                          : area.withSizeKeepingCentre (area.getWidth() + 4.0f, 6.0f);
    g.setGradientFill (vertical ? juce::ColourGradient (juce::Colour (0xff2a2824), track.getX(), 0.0f, juce::Colour (0xff6a665e), track.getRight(), 0.0f, false)
                                : juce::ColourGradient (juce::Colour (0xff2a2824), 0.0f, track.getY(), juce::Colour (0xff6a665e), 0.0f, track.getBottom(), false));
    g.fillRoundedRectangle (track, 3.0f);
    // Mando de goma
    const float tw = vertical ? juce::jmin (24.0f, (float) width + 2.0f) : 14.0f;
    const float th = vertical ? 14.0f : juce::jmin (22.0f, (float) height + 2.0f);
    const auto thumb = vertical ? juce::Rectangle<float> (area.getCentreX() - tw / 2, sliderPos - th / 2, tw, th)
                                : juce::Rectangle<float> (sliderPos - tw / 2, area.getCentreY() - th / 2, tw, th);
    const auto body = style::rubberBody (g, thumb, juce::Colour (0xffd8d6d0), 3.0f, false, slider.isMouseOverOrDragging());
    g.setColour (style::markColour());
    if (vertical) g.fillRoundedRectangle (body.withSizeKeepingCentre (body.getWidth() - 7.0f, 2.0f), 1.0f);
    else          g.fillRoundedRectangle (body.withSizeKeepingCentre (2.0f, body.getHeight() - 7.0f), 1.0f);
}

//==============================================================================
MainComponent::MainComponent()
    : plugins (initSettings (settings)), engine (plugins)
{
    juce::LookAndFeel::setDefaultLookAndFeel (&look);

    auto* props = settings.getUserSettings();
    firstStart = ! props->getFile().existsAsFile() && props->getAllProperties().size() == 0; // (nadie lo ha abierto antes aquí)
    // La marca de «sesión abierta» que dejó la vez anterior, leída antes de nada: abrir una obra con
    // plugins (al arrancar con un archivo) escribe la suya enseguida, y al comprobar si hay algo que
    // recuperar parecía que la vez anterior se había cerrado de golpe cargando ese plugin
    previousMarkerExisted = stateFile ("sesion-abierta.json").existsAsFile();
    if (previousMarkerExisted)
        previousMarker = juce::JSON::parse (stateFile ("sesion-abierta.json"));
    auto audioState = props->getXmlValue ("audioState");
    applog::init (stateFile ("registro.log").getParentDirectory());
    engine.onMidiInputsOff = [this] (const juce::StringArray& off) { settings.getUserSettings()->setValue ("midiApagados", off.joinIntoString ("\n")); };
    engine.keyboards.load (props->getValue ("tecladosMidi"));
    engine.initialise (audioState.get(), juce::StringArray::fromLines (props->getValue ("midiApagados")));
    // La salida guardada no está (otro aparato, la interfaz desconectada): una, la de menos latencia
    if (juce::String chosen; engine.deviceManager.getCurrentAudioDevice() == nullptr && engine.ensureOutputDevice (chosen))
    {
        applog::write ("Sin la salida guardada: elegida sola " + chosen);
        autoChosenOutput = chosen;
        statusNotice = txt ("No estaba la salida de audio de antes: suena por ") + chosen;
        statusNoticeUntil = juce::Time::getMillisecondCounter() + 9000;
    }
    if (engine.deviceManager.getCurrentAudioDevice() == nullptr)
        applog::write ("Sin salida de audio al arrancar");
    audioinput::enable() = [this] (double& rate) { return engine.enableAudioInput (rate); }; // grabar muestras
    audioinput::disable() = [this] { engine.disableAudioInput(); };
    engine.recordInputName = settings.getUserSettings()->getValue ("entradaGrabar");
    // De quién es la cuenta: se apunta cuando GitHub lo dice (con la huella del token, no el token), para seguir
    // conectado cuando no se le puede preguntar
    library::Client::knownLogin() = [this] (const juce::String& token)
    {
        auto* p = settings.getUserSettings();
        return token.isNotEmpty() && p->getValue ("bibliotecaUsuarioDe") == juce::String::toHexString (token.hashCode64())
                   ? p->getValue ("bibliotecaUsuario") : juce::String();
    };
    library::Client::rememberLogin() = [this] (const juce::String& token, const juce::String& login)
    {
        auto* p = settings.getUserSettings();
        const auto of = juce::String::toHexString (token.hashCode64());
        if (p->getValue ("bibliotecaUsuario") == login && p->getValue ("bibliotecaUsuarioDe") == of) return;
        p->setValue ("bibliotecaUsuario", login);
        p->setValue ("bibliotecaUsuarioDe", of);
        settings.saveIfNeeded();
    };
    // En la web: si la cuenta no llegó a los ajustes (o era otra), la que se apuntó aparte
    bool accountFromQr = false;
    juce::String accountNotice;
    if (const auto copy = readAccountCopy(); ! copy.known)
    {
        if (const auto saved = settings.getUserSettings()->getValue ("bibliotecaToken"); saved.isNotEmpty()) writeAccountCopy (saved);
    }
    else if (const auto saved = settings.getUserSettings()->getValue ("bibliotecaToken"); saved != copy.token)
    {
        settings.getUserSettings()->setValue ("bibliotecaToken", copy.token);
        settings.saveIfNeeded();
        saveBrowserStorageNow();
        if (saved.isEmpty())
        {
            accountFromQr = true;
            applog::write ("La cuenta no estaba en los ajustes: recuperada (" + copy.why + ")");
            accountNotice = txt ("Tu cuenta de GitHub no estaba guardada y se ha recuperado: ") + copy.why + ".";
        }
    }
    // La web abierta desde el QR de otro equipo: trae la cuenta del Escaparate
    if (const auto token = takeAccountFromAddress(); token.isNotEmpty())
    {
        accountFromQr = token != settings.getUserSettings()->getValue ("bibliotecaToken");
        settings.getUserSettings()->setValue ("bibliotecaToken", token);
        writeAccountCopy (token);
        settings.saveIfNeeded();
        saveBrowserStorageNow();
        juce::MessageManager::callAsync ([]
        {
            juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::InfoIcon, txt ("Social"),
                                                    txt ("Conectado a tu cuenta (desde el código QR de tu otro equipo)."));
        });
    }

    auto& o = project.options;
    loadOptionsFromSettings();

    // Ajustes iguales en todos tus equipos (por el Escaparate)
    {
        SettingsSync::Host sh;
        sh.props = props;
        sh.stateDir = stateFile ("tema.json").getParentDirectory();
        sh.token = [this] { return settings.getUserSettings()->getValue ("bibliotecaToken"); };
        sh.applied = [this] { applySyncedSettings(); };
        sh.configure = [] (library::Client& c)
        {
            if (const auto server = libraryTestServer(); server.isNotEmpty())
            {
                c.api = server + "/api";
                c.raw = server + "/raw";
            }
        };
        const auto configureClient = sh.configure;
        settingsSync = std::make_unique<SettingsSync> (std::move (sh));
        createDeviceShare (configureClient);
        juce::Timer::callAfterDelay (3000, [safe = juce::Component::SafePointer<MainComponent> (this)]
        {
            if (safe != nullptr && safe->settingsSync != nullptr) safe->settingsSync->start();
        });
        if (accountFromQr)
            juce::Timer::callAfterDelay (4000, [safe = juce::Component::SafePointer<MainComponent> (this), accountNotice]
            {
                if (safe == nullptr) return;
                if (accountNotice.isNotEmpty()) // (ahora: al arrancar lo taparía el aviso del tamaño de la partitura)
                {
                    safe->statusNotice = accountNotice;
                    safe->statusNoticeUntil = juce::Time::getMillisecondCounter() + 20000;
                    safe->updateStatus();
                }
                safe->accountConnected();
            });
        // (cuando ya se sabe si hay algo que recuperar)
        struct Starter
        {
            static void later (juce::Component::SafePointer<MainComponent> safe)
            {
                juce::Timer::callAfterDelay (2000, [safe]
                {
                    if (safe == nullptr || safe->ephemeralSession) return;
                    if (safe->recoveryPending) later (safe);
                    else safe->deviceShare->start();
                });
            }
        };
        Starter::later (this);
    }
   #if JUCE_WASM
    // En un móvil (pantalla pequeña), la primera vez: todo lo que rodea a la partitura en pequeño,
    // para que se vea el pentagrama (el mezclador, oculto; se saca con Ver > Mezclador)
    if (const auto* d = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay();
        d != nullptr && juce::jmin (d->userArea.getWidth(), d->userArea.getHeight()) < 600
        && ! props->getBoolValue ("phoneLayoutApplied", false))
    {
        props->setValue ("phoneLayoutApplied", true);
        props->setValue ("toolbarCompact", true);
        props->setValue ("mixerCompact", true);
        props->setValue ("showMixer", false);
        props->setValue ("paletteZoom", 0.75);
        props->setValue ("paletteFloating", true);
        props->setValue ("showStepEntry", false); // su ventana tapaba media pantalla (Opciones la vuelve a sacar)
        paletteZoom = 0.75;
        o.showStepEntry = false;
    }
   #endif
    toolbarCompact = props->getBoolValue ("toolbarCompact", false);
    mixerCompact = props->getBoolValue ("mixerCompact", false);
    MixerStrip::compact = mixerCompact;
    transport.setCompact (toolbarCompact);
    canvas.setScoreZoom (props->getDoubleValue ("scoreZoom", 1.0));
    showMixer = props->getBoolValue ("showMixer", true);
    pianoRollView = props->getBoolValue ("pianoRoll", false);

    actions.select = [this] (int i) { project.setCurrentTrack (i); focusScore(); };
    actions.trackSettings = [this] (int i) { showTrackSettings (i); };
    actions.showInScore = [this] (int i)
    {
        // Esa pista, elegida y en el centro de la partitura (si cabe)
        if (i < 0 || i >= (int) project.song.tracks.size()) return;
        project.setCurrentTrack (i);
        const int top = canvas.rowTop (i);
        const int bottom = i + 1 < (int) project.song.tracks.size() ? canvas.rowTop (i + 1) : canvas.getHeight();
        const int centre = (top + bottom) / 2;
        viewport.setViewPosition (viewport.getViewPositionX(),
                                  juce::jlimit (0, juce::jmax (0, canvas.getHeight() - viewport.getViewHeight()), centre - viewport.getViewHeight() / 2));
        canvas.repaint();
    };
    actions.openEditor = [this] (int i) { openEditor (i); };
    actions.trackMenu = [this] (int i) { showTrackMenu (i); };
    actions.isHueWheel = [this] (const juce::ModifierKeys& m) { return Shortcuts::modsOf (m) == shortcuts.wheelMods (WheelAction::TrackHue); };
    actions.shiftHue = [this] (int i, int steps)
    {
        if (i < 0 || i >= (int) project.song.tracks.size())
            return;
        // Un solo paso de deshacer por cada giro seguido de la rueda
        const auto now = juce::Time::getMillisecondCounter();
        if (i != lastHueTrack || now - lastHueTime > 1500)
            project.checkpoint();
        lastHueTrack = i;
        lastHueTime = now;
        auto& t = project.song.tracks[(size_t) i];
        auto c = juce::Colour (t.hasColour() ? t.colour : 0xff4aa3dfu);
        float h, s, v;
        c.getHSB (h, s, v);
        if (s < 0.15f) s = 0.6f;               // un gris no tiene tono: se le da color
        if (v < 0.2f) v = 0.6f;
        h = std::fmod (h + (float) steps / 36.0f + 1.0f, 1.0f);   // 10 grados por paso
        t.colour = juce::Colour::fromHSV (h, s, v, 1.0f).getARGB();
        project.dirty = true;
        project.notifyChanged();
    };
    actions.isHueResetWheel = [this] (const juce::ModifierKeys& m) { return Shortcuts::modsOf (m) == shortcuts.wheelMods (WheelAction::TrackHueReset); };
    actions.resetHue = [this] (int i)
    {
        if (i < 0 || i >= (int) project.song.tracks.size() || ! project.song.tracks[(size_t) i].hasColour())
            return;
        project.checkpoint();
        project.song.tracks[(size_t) i].colour = 0; // sin color propio: el de fábrica
        project.dirty = true;
        project.notifyChanged();
    };
    actions.instrumentName = [this] (int i) { return instrumentLabel (i); };
    actions.instrumentKind = [this] (int i)
    {
        using Kind = TrackActions::InstrumentKind;
        if (i < 0 || i >= (int) project.song.tracks.size()) return Kind::Opl;
        const auto& t = project.song.tracks[(size_t) i];
        if (t.usesMidiOutput()) return Kind::MidiPort;
        if (dynamic_cast<Sampler*> (engine.getProcessor (t.id)) != nullptr) return Kind::Samples;
        if (dynamic_cast<Dx7Synth*> (engine.getProcessor (t.id)) != nullptr) return Kind::Fm6;
        if (dynamic_cast<AdditiveSynth*> (engine.getProcessor (t.id)) != nullptr) return Kind::Additive;
        if (engine.hasPlugin (t.id)) return Kind::Plugin;
        if (auto* synth = dynamic_cast<BasicSynth*> (engine.getProcessor (t.id)))
            return ! synth->isGeneralMidi() ? Kind::Fm : synth->isRecorded() ? Kind::SoundFont : Kind::Opl;
        return Kind::Opl;
    };
    // Clic en el instrumento: la ventana para elegirlo (por tipos); clic derecho: el menú rápido
    actions.instrumentMenu = [this] (int i, bool selector) { if (selector) showInstrumentMenu (i); else showInstrumentChooser (i); };
    actions.insertMenu = [this] (int i, bool selector) { showInsertMenu (i, selector); };
    actions.openInserts = [this] (int i) { openAllInserts (i); };

    // La rueda del ratón cambia cualquier desplegable al pasar por encima (en todas las ventanas)
    struct ComboWheel : juce::MouseListener
    {
        void mouseEnter (const juce::MouseEvent& e) override
        {
            for (auto* c = e.eventComponent; c != nullptr; c = c->getParentComponent())
                if (auto* box = dynamic_cast<juce::ComboBox*> (c))
                {
                    box->setScrollWheelEnabled (true);
                    break;
                }
        }
        // Y sobre la casilla del número de un deslizador, lo mismo que sobre su barra (JUCE la deja sorda a la rueda)
        void mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel) override
        {
            auto* number = dynamic_cast<juce::Label*> (e.eventComponent);
            if (number == nullptr || number->isBeingEdited())
                return;
            if (auto* slider = dynamic_cast<juce::Slider*> (number->getParentComponent()); slider != nullptr && slider->isEnabled())
                slider->mouseWheelMove (e.getEventRelativeTo (slider), wheel);
        }
    };
    comboWheel = std::make_unique<ComboWheel>();
    juce::Desktop::getInstance().addGlobalMouseListener (comboWheel.get());
    actions.insertSummary = [this] (int i) { return insertSummary (i); };
    actions.level = [this] (int i)
    {
        return i < (int) project.song.tracks.size() ? engine.trackLevel (project.song.tracks[(size_t) i].id) : 0.0f;
    };
    actions.showMeters = [this] { return project.options.showMeters; };

    transport.onNew = [this] { invoke (cmdNew); };
    transport.onOpen = [this] { invoke (cmdOpen); };
    transport.onSave = [this] { invoke (cmdSave); };
    transport.onPrint = [this] { invoke (cmdPrint); };
    transport.onStop = [this] { stopPlayback(); focusScore(); };
    transport.onPause = [this] { pausePlayback(); focusScore(); };
    transport.onRewind = [this] { moveByMeasures (-1); focusScore(); };
    transport.onForward = [this] { moveByMeasures (1); focusScore(); };
    transport.onRewindToStart = [this] { rewindToStart(); focusScore(); };
    transport.onPlay = [this] { if (! engine.isPlaying() || loopPlaying) { if (loopPlaying) engine.stop(); loopPlaying = false; paused = false; startPlayback(); } focusScore(); };
    transport.onLoop = [this] { toggleLoopPlayback(); focusScore(); };
    transport.onRecord = [this] { toggleRecord(); focusScore(); };
    transport.onStep = [this] { toggleStep(); focusScore(); };
    transport.onFullScreen = [this] { toggleFullScreen(); };
    transport.onToggleCompact = [this] { setToolbarCompact (! toolbarCompact); };
    transport.getMidiCounts = [this]
    {
        return TransportBar::MidiCounts { engine.midiActivity.in.load(), engine.midiActivity.out.load(), engine.midiActivity.alive.load() };
    };
    transport.onMidiLeds = [this] { showConfig ("audio"); };
    mixerCompactButton.ink = [this] { return theme.zone (ThemeZone::Toolbar).ink(); };
    mixerCompactButton.onClick = [this] { setMixerCompact (! mixerCompact); menuItemsChanged(); };
    mixerCompactButton.pointsUp = mixerCompact;
    mixerCompactButton.setTooltip (mixerCompact ? txt ("Desplegar el mezclador") : txt ("Encoger el mezclador: nombre, M / S / R y volumen"));
    addAndMakeVisible (mixerCompactButton);
    transport.onTempoScale = [this] (double s)
    {
        engine.setTempoScale (s);
        // Se guarda con la obra (antes se perdía al guardar y volver a abrir)
        if (std::abs (project.song.playbackScale - s) > 1e-9)
        {
            project.song.playbackScale = s;
            project.notifyChanged();
        }
    };
    addAndMakeVisible (transport);

    palette.onAction = [this] { updateFloatingWindows(); focusScore(); };
    // Sale o se va la columna de figuras (al elegir o dejar la nota): la paleta cambia de ancho
    palette.onColumnsChanged = [this]
    {
        juce::MessageManager::callAsync ([safe = juce::Component::SafePointer<MainComponent> (this)]
        {
            if (safe == nullptr) return;
            safe->fitPaletteWindow();
            safe->paletteHolder.resized();
            safe->resized();
        });
    };
    palette.onUndock = [this] (juce::Point<int> at) { setPaletteFloating (true, at); };
    palette.setSize (Palette::preferredWidth, Palette::preferredHeight);
    paletteHolder.addAndMakeVisible (palette);
    addAndMakeVisible (paletteHolder);
    addChildComponent (phoneBar);
    phoneBar.onTap = [this] (PhoneBar::Button b, juce::Component& c) { phoneTap (b, c); };
    phoneBar.onHold = [this] (PhoneBar::Button b, juce::Component& c) { phoneHold (b, c); };
    stepPanel.onAction = [this] { focusScore(); };

    canvas.onPreview = [this] (int pitch) { engine.previewNote (pitch, project.stepEntry.velocityOn); };
    canvas.getPlayhead = [this]
    {
        // Con la tele escuchando, el cursor va donde suena allí (retrasado)
        if (const double d = castDelay(); d > 0.0 && ! guestPlaying)
        {
            bool was = false;
            const double pos = engine.delayedPosition (d, was);
            return was ? pos : -1.0;
        }
        return engine.isPlaying() ? engine.positionTicks() : -1.0;
    };
    canvas.onTogglePlay = [this] { togglePlay(); };
    canvas.onPreviewVelocity = [this] (int pitch, int velocity) { engine.previewNote (pitch, velocity); };
    canvas.onNotice = [this] (const juce::String& s)
    {
        statusNotice = s;
        statusNoticeUntil = juce::Time::getMillisecondCounter() + 2500;
        updateStatus();
    };
    canvas.onPaste = [this] { pasteChecked(); };
    canvas.onViewChanged = [this] { updateScrollBar(); ruler.repaint(); if (pianoRollView) pianoRoll.repaint(); };
    canvas.onDragGridChanged = [this] { ruler.repaint(); if (pianoRollView) pianoRoll.repaint(); };
    canvas.onLayoutChanged = [this] { layoutTracks(); };
    canvas.onNoteProperties = [this] (int ti, uint32_t id) { showNoteProperties (ti, id); };
    canvas.onFullLyrics = [this] (int trackIndex, int tick) { dialogFullLyrics (trackIndex, tick); };
    canvas.onTrackSettings = [this] (int i) { showTrackSettings (i); };
    canvas.onTrackMenu = [this] (int i) { showTrackMenu (i); };
    canvas.addTrackMenuItems = [this] (juce::PopupMenu& m, int i) { addTrackMenuItems (m, i); };
    canvas.onTrackMenuItem = [this] (int r, int i) { trackMenuChosen (r, i); };
    canvas.onEmptyPaperDoubleClick = [this] { dialogTrackInsert(); }; // pista nueva, al final
    canvas.onTempoMark = [this] (int tick) { dialogTempoAt (tick); };
    canvas.onScoreZoomChanged = [this] (double z)
    {
        saveOptions(); layoutTracks(); ruler.repaint();
        showZoomNotice (txt ("Partitura"), z);
        if (themeEditor != nullptr) themeEditor->refreshZooms();
    };
    addMouseListener (this, true); // Ctrl+rueda en la barra superior y el mezclador
    // Sintetizador interno: dónde se guardan sus sonidos y qué hacen sus botones
    BasicSynth::soundsFolder() = stateFile ("sonidos");
    soundfonts::setFolder (stateFile ("sonidos-sf2")); // los SF2 de las pistas
    setupFactorySounds(); // (antes que el mapa de aquí, que va encima)
    // Mapa General MIDI (sonidos propios y SoundFont) de la última vez
    {
        juce::String ignored;
        const auto saved = juce::JSON::parse (stateFile ("mapa-gm.json").loadFileAsString());
        if (saved.isObject())
            gmmap::fromVar (saved, ignored, true);
        gmmap::onChanged() = [this]
        {
            for (auto& t : project.song.tracks)
                if (auto* synth = dynamic_cast<BasicSynth*> (engine.getProcessor (t.id)))
                    synth->refreshGeneralMidi();
            stateFile ("mapa-gm.json").replaceWithText (juce::JSON::toString (gmmap::toVar (true)));
        };
        // El SF2, cuando ya está (o es otro): solo lo notan las pistas que lo llevan
        gmmap::onSoundFontChanged() = [this]
        {
            if (! gmmap::soundFontLoading()) // (las obras que lo piden por su huella, venga de donde venga, también lo encuentran)
                soundfonts::alsoFind (gmmap::isStockSoundFont (gmmap::soundFontFile()) ? juce::File() : gmmap::soundFontFile());
            if (! gmmap::soundFontLoading())
                for (auto& t : project.song.tracks)
                    if (auto* synth = dynamic_cast<BasicSynth*> (engine.getProcessor (t.id)))
                        if (synth->isRecorded()) synth->refreshSoundFont();
            for (auto& [id, key] : guestInstrumentKeys) // (las de la obra ajena que se está escuchando)
                if (auto* synth = dynamic_cast<BasicSynth*> (engine.getProcessor (id)); synth != nullptr && synth->isRecorded())
                    synth->refreshSoundFont();
            if (! gmmap::soundFontLoading() && gmmap::soundFontFile() == juce::File()) // (el elegido no se puede abrir: el de serie)
                juce::MessageManager::callAsync ([safe = juce::Component::SafePointer<MainComponent> (this)]
                {
                    if (safe != nullptr && ! safe->soundFontFailed) safe->prepareSoundFont();
                });
            if (trackWindow != nullptr) trackWindow->soundsChanged();
            repaint(); // los nombres de los instrumentos (mezclador, partitura) son los del SF2
        };
    }
    BasicSynth::onGmMapMenu() = [this] (BasicSynth& synth, juce::Component* button, const SynthPatch& shown)
    {
        showGmMapMenu (button, &shown, synth.isGeneralMidi() ? synth.getGmProgram() : -1);
    };
    BasicSynth::onPatchEdited() = [this] (BasicSynth& s) { instrumentEdited (s); };
    Sampler::onFileOpened() = [this] (const juce::File& f) { rememberSampleFile (f); };
    Sampler::onEdited() = [this] (Sampler& s) { instrumentEdited (s); };
    Sampler::onAudioSettings() = [this] { showConfig ("audio"); };
    Dx7Synth::onEdited() = [this] (Dx7Synth& s) { instrumentEdited (s); };
    Dx7Synth::onChooseOtherInstrument() = [this] (Dx7Synth& synth)
    {
        for (int i = 0; i < (int) project.song.tracks.size(); ++i)
            if (engine.getProcessor (project.song.tracks[(size_t) i].id) == &synth)
            {
                showTrackSettings (i, TrackSettings::Instrument);
                return;
            }
    };
    AdditiveSynth::onEdited() = [this] (AdditiveSynth& s) { instrumentEdited (s); };
    AdditiveSynth::onChooseOtherInstrument() = [this] (AdditiveSynth& synth)
    {
        for (int i = 0; i < (int) project.song.tracks.size(); ++i)
            if (engine.getProcessor (project.song.tracks[(size_t) i].id) == &synth)
            {
                showTrackSettings (i, TrackSettings::Instrument);
                return;
            }
    };
    BasicSynth::onChooseOtherInstrument() = [this] (BasicSynth& synth)
    {
        for (int i = 0; i < (int) project.song.tracks.size(); ++i)
            if (engine.getProcessor (project.song.tracks[(size_t) i].id) == &synth)
            {
                showTrackSettings (i, TrackSettings::Instrument);
                return;
            }
    };
    instrumentpreview::allowed() = [this] { return instrumentPreview(); };
    additiveview::curve() = settings.getUserSettings()->getBoolValue ("aditivoCurva", false);
    additiveview::onCurveChanged() = [this] (bool on) { settings.getUserSettings()->setValue ("aditivoCurva", on); };
    registerShortcuts();
    setupLive();
    // Un enlace a una obra publicada (?obra=dueño/ruta&reproducir=1): abrirla, en una sesión aparte
    {
        library::Entry linked;
        bool autoplay = false;
        ephemeralSession = library::linkedWork (linked, autoplay);
        if (ephemeralSession)
            juce::Timer::callAfterDelay (900, [safe = juce::Component::SafePointer<MainComponent> (this), linked, autoplay]
            {
                if (safe != nullptr) safe->openLinkedWork (linked, autoplay);
            });
        // (quien llega por un enlace, a escuchar: solo si la obra lo necesita; al abrirla)
       #if JUCE_WASM
        else if (stateFile (factorystart::fileName).existsAsFile()) // (la primera vez: al saber cuál es el de serie, para no bajar dos)
       #else
        else
       #endif
            prepareSoundFont();
    }
   #if JUCE_WASM
    juce::BrowserGlyphs::setEnabled (settings.getUserSettings()->getBoolValue ("letrasNavegador", true));
   #endif
    canvas.touchAid = TouchAid::fromVar (juce::JSON::parse (settings.getUserSettings()->getValue ("ayudaTactil")));
    canvas.soundOnAim = settings.getUserSettings()->getBoolValue ("sonarAlApuntar", false);
   #if JUCE_WASM
    EM_ASM ({ Module.juceTouchAid = $0; }, canvas.touchAid.mode != TouchAid::Off ? 1 : 0);
   #endif
    // Los temas de fábrica: los de la última vez y, dentro de un momento, si hay otros
    factorythemes::loadCached (stateFile (factorythemes::fileName), themeImagesFolder());
    juce::Timer::callAfterDelay (firstStart ? 200 : 4000, [safe = juce::Component::SafePointer<MainComponent> (this)] { if (safe != nullptr) safe->refreshFactory(); });
    // Instalación nueva (sin tema guardado): el tema predeterminado
    if (! stateFile ("tema.json").existsAsFile())
        theme = Theme::defaultTheme();
    Theme::loadFrom (stateFile ("tema.json"), themeImagesFolder(), theme);
    // Antes el relieve era una opción suelta; ahora es del tema (los temas guardados antes, con esa opción)
    if (! stateFile ("tema.json").loadFileAsString().contains ("\"relieve\""))
        if (auto* p = settings.getUserSettings())
            theme.relief = p->getBoolValue ("relief", true);
    applyTheme();
    noteFirstStart();
    canvas.shortcuts = &shortcuts;
    canvas.onShortcutKey = [this] (const juce::KeyPress& k) { return handleShortcut (k); };
    canvas.onClefMenu = [this] (int ti, int staff, int measure) { showClefMenu (ti, staff, measure, nullptr); };
    canvas.onMeterMenu = [this] (int m) { showMeterMenu (m, nullptr); };
    canvas.onKeySignature = [this] { dialogKeySignature(); };
    canvas.onMarkMenu = [this] (int ti, uint32_t id) { showMarkMenu (ti, id); };
    canvas.onBarlineMenu = [this] (int m) { showBarlineMenu (m, nullptr); };
    canvas.onProgramMenu = [this] (int ti, uint32_t id) { showProgramMenu (ti, id, nullptr); };
    canvas.programName = [this] (int ti, int p)
    {
        return juce::String (p + 1) + " " + (ti >= 0 && ti < (int) project.song.tracks.size() ? programLabel (project.song.tracks[(size_t) ti], p)
                                                                                                : juce::String (gmInstrumentName (p)));
    };
    palette.onMarksButton = [this] (int which, juce::Component* button)
    {
        const int ti = project.currentTrack;
        const auto& song = project.song;
        switch (which)
        {
            case Palette::ClefMenu:    showClefMenu (ti, -1, song.measureAt (project.cursorTick), button); break;
            case Palette::DynamicMenu: showDynamicMenu (ti, 0, button); break;
            case Palette::HairpinMenu: showHairpinMenu (ti, 0, button); break;
            case Palette::PedalMenu:   showPedalMenu (ti, 0, button); break;
            case Palette::BarlineMenu: showBarlineMenu (song.nearestBarline (project.cursorTick), button); break;
            case Palette::ProgramMenu: showProgramMenu (ti, 0, button); break;
            case Palette::MeterMenu:   showMeterMenu (song.measureAt (project.cursorTick), button); break;
            case Palette::ArticulationMenu: showArticulationMenu (button); break;
            default: break;
        }
    };
    tracksArea.addAndMakeVisible (canvas);
    ruler.getPlayhead = canvas.getPlayhead;
    ruler.onLoopChanged = [this]
    {
        // Cambiar el bucle mientras suena en bucle: vale al momento
        if (loopPlaying)
        {
            if (project.song.hasLoop()) engine.setLoop (project.song.loopStart, project.song.loopEnd);
        }
        transport.refresh (transportState());
    };
    ruler.onSetPlayTick = [this] (int tick)
    {
        if (engine.isPlaying())
        {
            // Durante la reproducción, el clic en la regla salta a ese punto
            engine.stop();
            playStartTick = tick;
            engine.play (tick);
        }
        else
            setPlayTick (tick);
    };
    addAndMakeVisible (ruler);

    viewport.setViewedComponent (&tracksArea, false);
    // Con el dedo, la partitura no se arrastra como una página: arrastrar mueve notas, y para
    // desplazar está arrastrar en un hueco o los dos dedos (si no, al mover una nota se movía también la vista)
    viewport.setScrollOnDragMode (juce::Viewport::ScrollOnDragMode::never);
    viewport.setScrollBarsShown (true, false);
    addAndMakeVisible (viewport);
    // El piano roll, en el mismo sitio (se ve una cosa o la otra), y las dos pestañas de encima
    addChildComponent (pianoRoll);
    addAndMakeVisible (viewTabs);

    hScroll.addListener (this);
    hScroll.setAutoHide (false);
    addAndMakeVisible (hScroll);

    mixerViewport.setViewedComponent (&mixerContent, false);
    mixerViewport.setScrollOnDragMode (juce::Viewport::ScrollOnDragMode::never); // los deslizadores se mueven con el dedo
    mixerViewport.setScrollBarsShown (false, true);
    addAndMakeVisible (mixerViewport);

    master.onVolume = [this] (float v) { engine.setMasterVolume (v); };
    master.fxSummary = [this] { return insertSummaryFor (AudioEngine::masterId); };
    master.onFxMenu = [this] (bool selector) { showInsertMenuFor (AudioEngine::masterId, selector); };
    master.onOpenFx = [this] { openAllInsertsFor (AudioEngine::masterId); };
    master.onEffects = [this] (float r, float c) { engine.setMasterEffects (r, c); };
    master.level = [this] { return engine.masterLevel(); };
    addAndMakeVisible (master);

    status.setFont (juce::FontOptions (12.0f));
    status.setColour (juce::Label::backgroundColourId, face);
    addAndMakeVisible (status);

    engine.onKeyboardsChanged = [this]
    {
        settings.getUserSettings()->setValue ("tecladosMidi", engine.keyboards.save());
        project.notifyChanged (false); // (los teclados se reparten otra vez)
    };
    if (engine.keyboards.takeChanged())
        settings.getUserSettings()->setValue ("tecladosMidi", engine.keyboards.save());
    applyInputShifts();
    engine.onMidiInput = [this] (const juce::MidiMessage& m, double tick, const juce::String& device) { handleMidiInput (m, tick, device); };

    project.addChangeListener (this);
    applyOptions();
    setSize (1280, 820);
    projectChanged();
    startTimerHz (30);
    // Lo que quedó sin publicar la otra vez: al poco de abrir, se pregunta qué hacer con ello
    juce::Timer::callAfterDelay (15000, [safe = juce::Component::SafePointer<MainComponent> (this)]
    {
        if (safe != nullptr) safe->retryPendingPublishes();
    });

    // Actualizaciones, como en los programas en Python
    UpdateController::Hooks hooks;
    // No reiniciar para actualizar mientras suena, se graba, se exporta audio o se transcribe
    hooks.busy = [this] { return engine.isPlaying() || recording || engine.isRenderingOffline() || transcribe::isWorking(); };
    hooks.notify = [this] (const juce::String& text)
    {
        statusNotice = text;
        statusNoticeUntil = juce::Time::getMillisecondCounter() + 20000;
        updateStatus();
    };
    hooks.prepareRestart = [this]
    {
        // Se guarda el trabajo tal cual (sin tocar el archivo del usuario) y se reabre al volver
        stopPlayback();
        juce::StringArray args { "--tras-actualizar" };
        auto recovery = settings.getUserSettings()->getFile().getSiblingFile ("recuperado-al-actualizar" + projectExtension);
        storeSongForSaving (project.song);
        juce::String error;
        if (io::saveProject (project.song, recovery, error))
            args.addArray ({ "--recuperar", recovery.getFullPathName(),
                             "--original", project.file.getFullPathName(),
                             "--sucio", project.dirty ? "1" : "0" });
        saveOptions();
        settings.saveIfNeeded();
        return args;
    };
    hooks.quit = [] { juce::JUCEApplication::quit(); };
    instance = this;
    engine.onMidiDevicesChanged = [this]
    {
        if (engine.keyboards.takeChanged()) // (uno nuevo: su nombre, para siempre)
            settings.getUserSettings()->setValue ("tecladosMidi", engine.keyboards.save());
        // Uno que no estaba al abrir la obra: a su pista. (Con la ventana de una pista abierta no: se está eligiendo ahí)
        if (trackWindow == nullptr) engine.settleMidi (project.song);
        if (! guestPlaying)
            engine.updateSequence (project.song); // (abre los aparatos de las pistas: el que acaba de volver, también)
        updateSeenMidi (true);
        tellRefusedMidi();
        if (trackWindow != nullptr)
            trackWindow->devicesChanged();
        // El elegidor de instrumentos suelto, si está abierto («Aparato MIDI»)
        std::function<void (juce::Component&)> look = [&look] (juce::Component& c)
        {
            if (auto* chooser = dynamic_cast<InstrumentChooser*> (&c)) { chooser->refresh(); return; }
            for (auto* child : c.getChildren()) look (*child);
        };
        auto& desktop = juce::Desktop::getInstance();
        for (int i = 0; i < desktop.getNumComponents(); ++i)
            look (*desktop.getComponent (i));
        applog::write ("MIDI conectado: " + juce::String (engine.midiInputDevices().size()) + " entradas, "
                       + juce::String (AudioEngine::midiOutputs().size()) + " salidas");
    };
    engine.onPluginLoad = [this] (const juce::String& name, bool starting)
    {
        applog::doing ((starting ? "Cargando el plugin " : "Plugin cargado: ") + name);
        if (starting) loadingPlugins.add (name);
        else          loadingPlugins.removeString (name, false); // quita una aparición
        writeSessionMarker();
    };
    engine.onPluginProgress = [this] (const juce::String& name, int done, int total)
    {
        if (name.isEmpty()) { workNotice.hide(); return; }
        placeNotices();
        workNotice.setProgress (total > 1 ? (double) done / total : -1.0);
        workNotice.show (txt ("Cargando ") + name + (total > 1 ? txt (" · plugin ") + juce::String (done + 1) + txt (" de ") + juce::String (total) : juce::String ("...")),
                         {}, nullptr, true);
    };
    plugins.onScanFinished = [this] (const PluginManager::Scan& s)
    {
        // Con la ventana de Configuración cerrada, se dice aquí
        if (configPanel == nullptr)
            toast.show (PluginManager::describe (s), txt ("Ver"), [this] { toast.hide(); showConfig ("plugins"); });
    };
    updates = std::make_unique<UpdateController> (txt (JUCE_APPLICATION_NAME_STRING), std::move (hooks));
}

MainComponent* MainComponent::instance = nullptr;

juce::File MainComponent::stateFile (const char* name) const
{
    return const_cast<juce::ApplicationProperties&> (settings).getUserSettings()->getFile().getSiblingFile (name);
}

void MainComponent::writeSessionMarker()
{
    if (ephemeralSession)
        return; // la sesión de un enlace no se recupera: la marca es de la sesión de siempre
    auto* o = new juce::DynamicObject();
    o->setProperty ("original", project.file.getFullPathName());
    o->setProperty ("obra", backupName());
    o->setProperty ("dirty", project.dirty);
    o->setProperty ("loading", loadingPlugins);
    o->setProperty ("time", juce::Time::getCurrentTime().toISO8601 (true));
    stateFile ("sesion-abierta.json").replaceWithText (juce::JSON::toString (juce::var (o)));
    sessionMarkerActive = true;
}

void MainComponent::missingPlugins (const juce::String& title, const juce::String& text)
{
    if (! shownIsShared)
    {
        showError (title, text);
        return;
    }
    // Lo que llega de otro equipo trae sus plugins, y aquí no tienen por qué estar: se dice en la barra de
    // estado, sin parar a nadie a cada cambio (no se pierden: al volver allí, siguen puestos)
    applog::write (title + ": " + text);
    statusNotice = text.replace ("\n", " ");
    statusNoticeUntil = juce::Time::getMillisecondCounter() + 15000;
    updateStatus();
}

void MainComponent::keepSkippedPlugins (Song& song) const
{
    for (auto& t : song.tracks)
    {
        if (auto it = skippedInstruments.find (t.id); it != skippedInstruments.end() && t.pluginXml.isEmpty())
        {
            t.pluginXml = it->second.first;
            t.pluginState = it->second.second;
        }
        if (auto it = skippedInserts.find (t.id); it != skippedInserts.end())
            for (auto& fx : it->second)
                if (std::none_of (t.inserts.begin(), t.inserts.end(), [&] (const auto& has) { return has.slot == fx.slot; })) // (ya puede venir del último guardado completo)
                    t.inserts.push_back (fx);
    }
    if (auto it = skippedInserts.find (AudioEngine::masterId); it != skippedInserts.end())
        for (auto& fx : it->second)
            if (std::none_of (song.masterInserts.begin(), song.masterInserts.end(), [&] (const auto& has) { return has.slot == fx.slot; }))
                song.masterInserts.push_back (fx);
}

void MainComponent::storeSongForSaving (Song& song)
{
    engine.storeInstrumentStates (song);
    engine.settleMidi (song); // (qué aparatos son los de sus pistas, para encontrarlos al volver a abrirla)
    keepSkippedPlugins (song); // los plugins que no se cargaron esta vez no se pierden al guardar
}

void MainComponent::clearAutosaves()
{
    for (auto* name : { "autoguardado.session", "autoguardado-emergencia.session", "autoguardado-emergencia-completo.session",
                        "autoguardado.sesion", "autoguardado-emergencia.sesion", "autoguardado-emergencia-completo.sesion" })
        stateFile (name).deleteFile();
}

void MainComponent::songForAutosave (Song& copy, bool full)
{
    copy.soundRef = backupSoundRef();
    copy.rendered.reset(); // el sonido grabado (varios MB) no va en cada guardado automático
    if (full)
    {
        storeSongForSaving (copy);
        masterInsertCache = copy.masterInserts;
        pluginStateCache.clear();
        for (auto& t : copy.tracks)
            if (t.pluginXml.isNotEmpty() || ! t.inserts.empty())
                pluginStateCache[t.id] = t;
        return;
    }
    // Sin tocar los plugins: los sonidos del sintetizador interno al momento; los plugins, como en el
    // último guardado completo
    for (auto& t : copy.tracks)
        if (auto it = pluginStateCache.find (t.id); it != pluginStateCache.end())
        {
            t.pluginXml = it->second.pluginXml;
            t.pluginState = it->second.pluginState;
            t.synthPatch = it->second.synthPatch;
            t.inserts = it->second.inserts;
        }
    copy.masterInserts = masterInsertCache;
    engine.storeInternalSynthPatches (copy);
    keepSkippedPlugins (copy);
}

void MainComponent::autosaveIfNeeded()
{
    // Se guarda en cuanto se hace un cambio (con un segundo de margen, para no guardar a cada paso de
    // un arrastre); si los cambios no paran, al menos cada 10 segundos. Y cada medio minuto se mira si
    // hay que rehacer la marca de sesión.
    if (ephemeralSession)
        return; // no pisar el guardado automático de la sesión de siempre
    const auto now = juce::Time::getMillisecondCounter();
    const bool pending = project.dirty && changeCount != autosavedChangeCount;
    if (! pending)
        firstUnsavedChangeTime = 0;
    const bool due = pending && (now - lastChangeTime >= 1000 || now - firstUnsavedChangeTime >= 10000);
    if (! due && now - lastAutosaveCheck < 30000)
        return;
    lastAutosaveCheck = now;
    if (! sessionMarkerActive && ! recoveryPending)
        writeSessionMarker();
    // Nunca mientras se decide si recuperar (no pisar el guardado bueno), ni grabando (cambia sin parar)
    if (! due || recoveryPending || recording)
        return;
    // Guardado automático aparte (el archivo del usuario no se toca). Sonando, sin pedir nada a los plugins.
    Song copy = project.song;
    songForAutosave (copy, ! engine.isPlaying());
    keepSoundForBackups (false);
    juce::String error;
    if (io::saveProject (copy, stateFile ("autoguardado.session"), error))
    {
        autosavedChangeCount = changeCount;
        firstUnsavedChangeTime = 0;
        writeSessionMarker();
        // Y cada 5 minutos de cambios, una copia aparte con su fecha y hora (para poder volver atrás)
        if (nextBackup == 0)
            nextBackup = now + 5 * 60 * 1000;
        else if (now >= nextBackup)
        {
            const auto store = backupStore();
            if (store.keep (stateFile ("autoguardado.session"), backupName(), juce::Time::getCurrentTime()))
                store.trim();
            nextBackup = 0;
        }
    }
}

juce::String MainComponent::backupSoundRef()
{
    const auto& r = project.song.rendered;
    if (r == nullptr || ! project.song.renderedValid())
        return {};
    if (backupSoundOf != r.get() || backupSoundSignature != r->signature)
    {
        backupSoundOf = r.get();
        backupSoundSignature = r->signature;
        backupSoundName = backups::Store::soundName (*r);
    }
    return backupSoundName;
}

void MainComponent::keepSoundForBackups (bool wait)
{
    const auto ref = backupSoundRef();
    if (ref.isEmpty() || (backupSoundKept == ref && ! wait))
        return;
    backupSoundKept = ref;
    auto write = [store = backupStore(), ref, song = std::make_shared<Song> (project.song)] { store.keepSound (*song, ref); };
    if (wait) write();
    else      juce::Thread::launch (write);
}

juce::String MainComponent::backupName() const
{
    return project.file.getFullPathName().isNotEmpty() ? project.file.getFileNameWithoutExtension()
         : workName.isNotEmpty() ? workName : txt ("Sin título");
}

void MainComponent::backupNow (bool evenIfSaved)
{
    if (ephemeralSession || (! project.dirty && ! evenIfSaved))
        return;
    const auto store = backupStore();
    if (! store.folder().createDirectory())
        return;
    Song copy = project.song;
    songForAutosave (copy, true);
    keepSoundForBackups (true);
    juce::String error;
    const auto file = store.freshFile (backupName(), juce::Time::getCurrentTime());
    applog::write ("Copia de seguridad: " + (io::saveProject (copy, file, error) ? file.getFileName() : error));
    store.trim();
    nextBackup = 0;
}

void MainComponent::keepLeftoverAutosaves (const juce::String& work)
{
    const auto store = backupStore();
    bool any = false;
    for (auto* name : { "autoguardado.session", "autoguardado-emergencia.session", "autoguardado-emergencia-completo.session" })
        if (const auto f = stateFile (name); f.existsAsFile())
            any = store.keep (f, work, f.getLastModificationTime()) || any;
    if (any)
        store.trim();
}

void MainComponent::showBackups()
{
    std::unique_ptr<backups::Elsewhere> elsewhere;
    if (deviceShare != nullptr && deviceShare->registry() && deviceShare->connected())
    {
        deviceShare->pollSoon();
        elsewhere = std::make_unique<backups::Elsewhere>();
        auto safe = juce::Component::SafePointer<MainComponent> (this);
        elsewhere->thisDevice = SettingsSync::deviceName();
        elsewhere->list = [safe]
        {
            std::vector<backups::Store::Entry> all;
            if (safe != nullptr && safe->deviceShare != nullptr)
                for (auto& b : safe->deviceShare->remoteBackups())
                    all.push_back ({ juce::File(), b.work, b.when, b.size, b.device, b.deviceName, b.file });
            return all;
        };
        elsewhere->bring = [safe] (const backups::Store::Entry& e, std::function<void (juce::File, juce::String)> done)
        {
            if (safe != nullptr && safe->deviceShare != nullptr)
                safe->deviceShare->request ({ e.device, e.deviceName, e.remoteFile, e.work, e.when, e.size }, std::move (done));
        };
        elsewhere->cancel = [safe] { if (safe != nullptr && safe->deviceShare != nullptr) safe->deviceShare->cancelRequest(); };
    }
    backups::showWindow (backupStore(), std::move (elsewhere), [safe = juce::Component::SafePointer<MainComponent> (this)] (const backups::Store::Entry& copy)
    {
        if (safe == nullptr) return;
        safe->maybeSave ([safe, copy]
        {
            // Sin archivo propio: Guardar pregunta dónde, y ni la copia ni la obra de la que salió cambian
            if (safe == nullptr) return;
            safe->openRecovered (copy.file, juce::File(), true);
            safe->workName = copy.work;
            safe->writeSessionMarker();
        });
    });
}

void MainComponent::emergencySave (std::function<void()> afterNotesSaved)
{
    // Se llama cuando el programa se está cerrando de golpe.
    // 1) Lo imprescindible (las notas), que es seguro. 2) Lo que pida quien llama (volver a abrirse).
    // 3) Intentar también el estado de los plugins, en otro archivo (si eso fallara, lo anterior ya está hecho).
    auto* self = instance;
    if (self != nullptr && self->ephemeralSession)
    {
        // La sesión de un enlace no deja nada que recuperar (ni pisa lo de la sesión de siempre)
        if (afterNotesSaved)
            afterNotesSaved();
        return;
    }
    if (self != nullptr)
    {
        // Las notas y los sonidos del sintetizador interno (seguro); los plugins, como en el último guardado
        Song quick = self->project.song;
        self->songForAutosave (quick, false);
        juce::String error;
        io::saveProject (quick, self->stateFile ("autoguardado-emergencia.session"), error);
    }
    if (afterNotesSaved)
        afterNotesSaved();
    if (self != nullptr)
    {
        Song copy = self->project.song;
        self->storeSongForSaving (copy);
        juce::String error;
        auto tmp = self->stateFile ("autoguardado-emergencia-completo.tmp");
        if (io::saveProject (copy, tmp, error))
            tmp.moveFileTo (self->stateFile ("autoguardado-emergencia-completo.session"));
    }
}

void MainComponent::checkRecoveryAtStartup (bool restartedAfterCrash)
{
    const auto markerFile = stateFile ("sesion-abierta.json");
    recoveryPending = false;
    // Abierta por un enlace: sesión aparte; lo que haya que recuperar se ofrece la próxima vez que
    // se abra el programa sin enlace
    if (ephemeralSession)
    {
        applog::write ("Sesión de un enlace: sin recuperar nada (aparte de la de siempre)");
        return;
    }
    juce::ignoreUnused (markerFile);
    {
        // Lo que dejó un cierre de golpe (o un corte de luz), a salvo con su fecha y hora antes de nada: ni el
        // siguiente guardado automático ni «Empezar de cero» se lo pueden llevar
        keepLeftoverAutosaves (previousMarker.getProperty ("obra", {}).toString());
    }
    if (! previousMarkerExisted)
    {
        writeSessionMarker();
        return;
    }
    const auto marker = previousMarker; // la de la vez anterior (no la que acaba de escribir esta)
    juce::StringArray crashedLoading;
    if (auto* arr = marker.getProperty ("loading", {}).getArray())
        for (auto& v : *arr)
            crashedLoading.addIfNotAlreadyThere (v.toString());

    // El guardado más reciente que se pueda abrir: el de emergencia completo, el de emergencia (solo notas)
    // o el automático (con plugins)
    juce::Array<juce::File> candidates { stateFile ("autoguardado-emergencia-completo.session"),
                                         stateFile ("autoguardado-emergencia.session"), stateFile ("autoguardado.session"),
                                         // los de antes de la 0.12 (.sesion)
                                         stateFile ("autoguardado-emergencia-completo.sesion"),
                                         stateFile ("autoguardado-emergencia.sesion"), stateFile ("autoguardado.sesion") };
    std::stable_sort (candidates.begin(), candidates.end(), [] (const juce::File& a, const juce::File& b)
    {
        return a.getLastModificationTime() > b.getLastModificationTime();
    });
    const juce::File original (juce::File::isAbsolutePath (marker.getProperty ("original", {}).toString())
                                   ? marker.getProperty ("original", {}).toString() : juce::String());
    // La obra tal como la guardó el usuario también cuenta: si es más nueva que los guardados automáticos,
    // se abre ella y no una copia vieja
    if (original.existsAsFile())
    {
        candidates.insert (0, original);
        std::stable_sort (candidates.begin(), candidates.end(), [] (const juce::File& a, const juce::File& b)
        {
            return a.getLastModificationTime() > b.getLastModificationTime();
        });
    }
    juce::File recover;
    for (auto& f : candidates)
    {
        Song test;
        juce::String error;
        if (f.existsAsFile() && io::loadProject (f, test, error))
        {
            recover = f;
            break;
        }
    }
    const bool recoverIsOriginal = recover.existsAsFile() && recover == original;

    if (! recover.existsAsFile() && original == juce::File() && crashedLoading.isEmpty())
    {
        writeSessionMarker();
        return;
    }

    juce::String text = restartedAfterCrash ? txt ("El programa se cerró de golpe y se ha vuelto a abrir solo.\n\n")
                                            : txt ("La última vez el programa se cerró de golpe.\n\n");
    if (crashedLoading.size() > 0)
        text << txt ("Se cerró mientras cargaba el plugin: ") << crashedLoading.joinIntoString (", ") << ".\n\n";
    if (recoverIsOriginal)
        text << txt ("Lo último que hay es ") << original.getFileName() << txt (", guardado a las ")
             << original.getLastModificationTime().formatted ("%H:%M") << txt (". Se puede volver a abrir.");
    else if (recover.existsAsFile())
        text << txt ("Hay un guardado automático de ") << recover.getLastModificationTime().formatted ("%H:%M") << txt (" con tu trabajo.");
    else if (original != juce::File())
        text << txt ("No hay guardado automático, pero se puede volver a abrir ") << original.getFileName() << ".";

    if (recover.existsAsFile() && ! recoverIsOriginal)
        text << txt ("\n\nElijas lo que elijas, queda una copia en Archivo › Copias de seguridad.");

   #if JUCE_WASM
    // En la web no hay cierre «normal» (se cierra la pestaña y ya): con «Abrir la última obra al iniciar», lo que aquí se
    // ofrecería recuperar se abre sin preguntar
    if ((recover.existsAsFile() || original.existsAsFile()) && crashedLoading.isEmpty() && mayReopenLast())
    {
        applog::write ("Al iniciar: se abre lo ultimo sin preguntar");
        reopeningLast (true);
        if (recover.existsAsFile() && ! recoverIsOriginal)
        {
            openRecovered (recover, original, true);
            workName = previousMarker.getProperty ("obra", {}).toString();
            if (deviceShare != nullptr) deviceShare->workReplaced (true);
        }
        else
        {
            const juce::ScopedValueSetter<bool> restoring (restoringLast, true);
            openFile (recoverIsOriginal ? recover : original);
        }
        recoveryPending = false;
        writeSessionMarker();
        updateStatus();
        return;
    }
   #endif
    recoveryPending = true;
    auto* box = new juce::AlertWindow (txt ("Recuperar el trabajo"), text, juce::MessageBoxIconType::WarningIcon);
    const bool hasWork = recover.existsAsFile() || original.existsAsFile();
    if (crashedLoading.size() > 0)
    {
        if (hasWork) box->addButton (txt ("Recuperar y reintentar el plugin"), 1);
        box->addButton (hasWork ? txt ("Recuperar sin cargar ese plugin") : txt ("No cargar ese plugin esta vez"), 2);
    }
    else if (hasWork)
        box->addButton (txt ("Recuperar"), 1);
    box->addButton (txt ("Empezar de cero"), 0, juce::KeyPress (juce::KeyPress::escapeKey));

    juce::Component::SafePointer<MainComponent> self (this);
    box->enterModalState (true, juce::ModalCallbackFunction::create ([self, recover, original, crashedLoading] (int result)
    {
        if (self == nullptr)
            return;
        self->recoveryPending = false;
        if (result == 2)
            self->skipPluginNames.addArray (crashedLoading);
        if (result == 1 || result == 2)
        {
            if (recover.existsAsFile() && recover == original)
                self->openFile (original);
            else if (recover.existsAsFile())
            {
                self->openRecovered (recover, original, true);
                self->workName = self->previousMarker.getProperty ("obra", {}).toString();
                if (self->deviceShare != nullptr) self->deviceShare->workReplaced (true);
            }
            else if (original.existsAsFile())
                self->openFile (original);
            if (result == 2 && crashedLoading.size() > 0)
                self->statusNotice = txt ("No se ha cargado: ") + crashedLoading.joinIntoString (", ")
                                     + txt (" (la pista suena con el sintetizador interno; al guardar se conserva)"),
                self->statusNoticeUntil = juce::Time::getMillisecondCounter() + 60000;
        }
        else
        {
            for (auto* name : { "autoguardado.session", "autoguardado-emergencia.session", "autoguardado-emergencia-completo.session",
                                "autoguardado.sesion", "autoguardado-emergencia.sesion", "autoguardado-emergencia-completo.sesion" })
                self->stateFile (name).deleteFile();
        }
        self->writeSessionMarker();
        self->updateStatus();
    }), true);
}

//==============================================================================
std::unique_ptr<juce::Drawable> MainComponent::glyphIcon (juce::juce_wchar symbol, float staffSpace) const
{
    juce::Image img (juce::Image::ARGB, 40, 28, true);
    {
        juce::Graphics g (img);
        g.setColour (juce::Colours::black);
        music.drawFitted (g, symbol, { 0.0f, 0.0f, 40.0f, 28.0f }, staffSpace, 0.9f);
    }
    auto d = std::make_unique<juce::DrawableImage>();
    d->setImage (img);
    return d;
}

juce::PopupMenu::Options MainComponent::menuOptions (juce::Component* target) const
{
    auto o = juce::PopupMenu::Options().withStandardItemHeight (28);
    return target != nullptr ? o.withTargetComponent (target) : o.withMousePosition();
}

//==============================================================================
namespace
{

    std::unique_ptr<juce::Drawable> swatchIcon (juce::Colour c)
    {
        juce::Image img (juce::Image::ARGB, 14, 14, true);
        {
            juce::Graphics g (img);
            g.setColour (c);
            g.fillRoundedRectangle (1.0f, 1.0f, 12.0f, 12.0f, 2.5f);
            g.setColour (juce::Colours::black.withAlpha (0.35f));
            g.drawRoundedRectangle (1.0f, 1.0f, 12.0f, 12.0f, 2.5f, 1.0f);
        }
        auto d = std::make_unique<juce::DrawableImage>();
        d->setImage (img);
        return d;
    }

    /** Selector de color de una pista: cada cambio se ve enseguida (con un solo paso de deshacer). */
    class TrackColourPicker : public juce::ColourSelector, private juce::ChangeListener
    {
    public:
        TrackColourPicker (Project& p, uint32_t id)
            : juce::ColourSelector (showColourAtTop | showSliders | showColourspace | editableColour), project (p), trackId (id)
        {
            setName (txt ("Color de la pista"));
            if (auto* t = project.song.findTrack (trackId))
                setCurrentColour (juce::Colour (t->hasColour() ? t->colour : 0xff4aa3dfu), juce::dontSendNotification);
            addChangeListener (this);
            setSize (300, 380);
        }
    private:
        void changeListenerCallback (juce::ChangeBroadcaster*) override
        {
            auto* t = project.song.findTrack (trackId);
            if (t == nullptr)
                return;
            if (! checkpointed)
            {
                project.checkpoint();
                checkpointed = true;
                t = project.song.findTrack (trackId);
            }
            t->colour = getCurrentColour().withAlpha (1.0f).getARGB();
            project.notifyChanged();
        }
        Project& project;
        uint32_t trackId;
        bool checkpointed = false;
    };
}

void MainComponent::addTrackMenuItems (juce::PopupMenu& m, int ti)
{
    if (ti < 0 || ti >= (int) project.song.tracks.size())
        return;
    const auto& t = project.song.tracks[(size_t) ti];
    m.addItem (1001, txt ("Duplicar pista (clonar)"));
    if (auto others = joinMenu (ti); others.getNumItems() > 0)
        m.addSubMenu (txt ("Unir a esta pista"), others);
    if (canSplitPercussion (ti))
        m.addItem (1005, txt ("Separar la percusión: una pista por instrumento"));

    juce::PopupMenu colours;
    const auto& trackColours = trackColourChoices();
    for (int i = 0; i < (int) trackColours.size(); ++i)
    {
        juce::PopupMenu::Item it (txt (trackColours[i].name));
        it.setID (1300 + i).setTicked (t.hasColour() && t.colour == trackColours[i].argb)
          .setImage (swatchIcon (juce::Colour (trackColours[i].argb)));
        colours.addItem (std::move (it));
    }
    colours.addSeparator();
    colours.addItem (1002, txt ("Otro color..."));
    colours.addItem (1003, txt ("Sin color"), t.hasColour());
    juce::PopupMenu::Item colourItem (txt ("Color de la pista"));
    colourItem.subMenu = std::make_unique<juce::PopupMenu> (colours);
    if (t.hasColour()) colourItem.setImage (swatchIcon (juce::Colour (t.colour)));
    m.addItem (std::move (colourItem));

    juce::PopupMenu modes;
    modes.addSectionHeader (txt ("Modo de fusi\xc3\xb3n"));
    for (int b = 0; b < (int) style::Blend::Count; ++b)
        modes.addItem (1100 + b, txt (style::blendName ((style::Blend) b)), t.hasColour(), t.colourBlend == b);
    modes.addSectionHeader (txt ("Intensidad"));
    for (int pct : { 15, 30, 45, 60, 80, 100 })
        modes.addItem (1400 + pct, juce::String (pct) + " %", t.hasColour(), t.colourAmount == pct);
    m.addSubMenu (txt ("Color en el mezclador (fusi\xc3\xb3n con el tema)"), modes, t.hasColour());

    juce::PopupMenu metricMenu;
    const int mode = project.options.metricMode;
    const bool byOptions = mode == 2 || (mode == 1 && t.handWritten());
    metricMenu.addItem (1600, txt ("Como en las demás (aquí: ") + (byOptions ? txt ("sí") : txt ("no")) + ")", true, t.metricAccents < 0);
    metricMenu.addItem (1602, txt ("Sí"), true, t.metricAccents == 1);
    metricMenu.addItem (1601, txt ("No"), true, t.metricAccents == 0);
    metricMenu.addSeparator();
    metricMenu.addItem (1603, txt ("Cuánto, y en qué pistas por defecto..."));
    m.addSubMenu (txt ("Acentos del compás al tocar"), metricMenu);
    m.addItem (1604, txt ("Fuerza de referencia para las dinámicas: ") + juce::String (t.typicalVelocity())
                         + (t.referenceVelocity > 0 ? juce::String() : txt (" (sin fijar)")) + "...");
}

void MainComponent::trackMenuChosen (int r, int ti)
{
    if (ti < 0 || ti >= (int) project.song.tracks.size())
        return;
    auto change = [this, ti] (auto&& fn)
    {
        project.checkpoint();
        fn (project.song.tracks[(size_t) ti]);
        project.dirty = true;
        project.notifyChanged();
    };
    const auto& trackColours = trackColourChoices();
    if (r == 1001)      project.duplicateTrack (ti, ti + 1);
    else if (r == 1002)
    {
        // Otro color: en la ventana de la pista, con el selector ya abierto
        showTrackSettings (ti, TrackSettings::General);
        juce::MessageManager::callAsync ([w = trackWindow] { if (w != nullptr) w->pickColour(); });
    }
    else if (r == 1003) change ([] (Track& t) { t.colour = 0; });
    else if (r == 1004) showTrackSettings (ti);
    else if (r == 1005) splitPercussion (ti);
    else if (r >= joinMenuBase) joinInto (ti, r);
    else if (r >= 1100 && r < 1100 + (int) style::Blend::Count) change ([r] (Track& t) { t.colourBlend = r - 1100; });
    else if (r >= 1300 && r < 1300 + (int) trackColours.size())
        change ([r, &trackColours] (Track& t) { t.colour = trackColours[(size_t) (r - 1300)].argb; });
    else if (r > 1400 && r <= 1500) change ([r] (Track& t) { t.colourAmount = r - 1400; });
    else if (r >= 1600 && r <= 1602) change ([r] (Track& t) { t.metricAccents = r - 1601; });
    else if (r == 1603) showMetricAccentsSettings();
    else if (r == 1604) showTrackSettings (ti, TrackSettings::Performance);
}

void MainComponent::showTrackMenu (int ti)
{
    if (ti < 0 || ti >= (int) project.song.tracks.size())
        return;
    project.setCurrentTrack (ti);
    juce::PopupMenu m;
    m.addSectionHeader (txt ("Pista ") + juce::String (ti + 1) + " - " + project.song.tracks[(size_t) ti].name);
    addTrackMenuItems (m, ti);
    m.addSeparator();
    m.addItem (1004, txt ("Ajustes de la pista..."));
    m.showMenuAsync (juce::PopupMenu::Options(), [this, ti] (int r) { trackMenuChosen (r, ti); });
}

void MainComponent::pickTrackColour (int ti)
{
    if (ti < 0 || ti >= (int) project.song.tracks.size())
        return;
    auto picker = std::make_unique<TrackColourPicker> (project, project.song.tracks[(size_t) ti].id);
    const auto at = juce::Desktop::getMousePosition();
    juce::CallOutBox::launchAsynchronously (std::move (picker), { at.x, at.y, 1, 1 }, nullptr);
}

void MainComponent::showClefMenu (int ti, int staff, int measure, juce::Component* target)
{
    if (ti < 0 || ti >= (int) project.song.tracks.size())
        return;
    const auto& t = project.song.tracks[(size_t) ti];
    struct C { Clef clef; const char* name; juce::juce_wchar sym; };
    const C clefs[] = { { Clef::Treble, "Clave de sol", glyph::gClef }, { Clef::Bass, "Clave de fa", glyph::fClef },
                        { Clef::Treble8va, "Clave de sol 8va", glyph::gClef8va }, { Clef::Bass8va, "Clave de fa 8va", glyph::fClef8va },
                        { Clef::Alto, "Clave de do en 3.\xc2\xaa (contralto)", glyph::cClef }, { Clef::Tenor, "Clave de do en 4.\xc2\xaa (tenor)", glyph::cClef },
                        { Clef::Treble8vb, "Clave de sol 8vb (suena una octava m\xc3\xa1s grave)", glyph::gClef8vb },
                        { Clef::Bass8vb, "Clave de fa 8vb (suena una octava m\xc3\xa1s grave)", glyph::fClef8vb } };
    constexpr int numSimple = 8;
    juce::PopupMenu m;

    if (measure < 0)
    {
        // La clave del principio de la pista
        m.addSectionHeader (txt ("Clave de la pista ") + juce::String (ti + 1));
        for (int i = 0; i < numSimple; ++i)
        {
            juce::PopupMenu::Item it (txt (clefs[i].name));
            it.setID (1 + i).setTicked (t.shownClef() == clefs[i].clef).setImage (glyphIcon (clefs[i].sym, 7.0f));
            m.addItem (std::move (it));
        }
        juce::PopupMenu::Item grand (txt ("Gran pentagrama (piano)"));
        grand.setID (1 + numSimple).setTicked (t.shownClef() == Clef::Grand).setImage (glyphIcon (glyph::gClef, 7.0f));
        m.addItem (std::move (grand));
        juce::PopupMenu::Item five (txt ("Percusión (cinco líneas)")), one (txt ("Percusión (una línea)"));
        five.setID (10).setTicked (t.shownClef() == Clef::Percussion).setImage (glyphIcon (glyph::percussionClef, 7.0f));
        one.setID (11).setTicked (t.shownClef() == Clef::PercussionLine).setImage (glyphIcon (glyph::percussionClef, 7.0f));
        m.addItem (std::move (five));
        m.addItem (std::move (one));
        m.addSeparator();
        addTrackMenuItems (m, ti);
        m.showMenuAsync (menuOptions (target), [this, ti] (int r)
        {
            const Clef choice[] = { Clef::Treble, Clef::Bass, Clef::Treble8va, Clef::Bass8va, Clef::Alto, Clef::Tenor,
                                    Clef::Treble8vb, Clef::Bass8vb, Clef::Grand, Clef::Percussion, Clef::PercussionLine };
            if (r >= 1 && r <= 11) project.setClef (ti, choice[r - 1]);
            else if (r >= 1000) trackMenuChosen (r, ti);
        });
        return;
    }

    if (t.percussion != 0)
    {
        // En la percusión no hay cambios de clave a mitad: la de toda la pista
        showClefMenu (ti, staff, -1, target);
        return;
    }

    // Cambio de clave a partir de un compás (en el gran pentagrama, se elige el pentagrama)
    auto addSection = [&] (int st, juce::PopupMenu& menu)
    {
        const bool exists = std::any_of (t.clefChanges.begin(), t.clefChanges.end(),
                                         [&] (const ClefChange& c) { return c.staff == st && c.measure == measure; });
        for (int i = 0; i < numSimple; ++i)
        {
            juce::PopupMenu::Item it (txt (clefs[i].name));
            it.setID (100 * (st + 1) + i).setTicked (t.clefFor (st, measure) == clefs[i].clef).setImage (glyphIcon (clefs[i].sym, 7.0f));
            menu.addItem (std::move (it));
        }
        if (exists)
            menu.addItem (100 * (st + 1) + 9, txt ("Quitar este cambio de clave"));
    };
    m.addSectionHeader (txt ("Cambio de clave desde el compás ") + juce::String (measure + 1));
    if (t.numStaves() == 2 && staff < 0)
    {
        juce::PopupMenu up, down;
        addSection (0, up);
        addSection (1, down);
        m.addSubMenu (txt ("Pentagrama superior"), up);
        m.addSubMenu (txt ("Pentagrama inferior"), down);
    }
    else
        addSection (juce::jmax (0, staff), m);

    m.showMenuAsync (menuOptions (target), [this, ti, measure] (int r)
    {
        if (r < 100) return;
        const int st = r / 100 - 1, i = r % 100;
        const Clef choice[] = { Clef::Treble, Clef::Bass, Clef::Treble8va, Clef::Bass8va, Clef::Alto, Clef::Tenor,
                                Clef::Treble8vb, Clef::Bass8vb };
        if (i == 9) project.removeClefChange (ti, st, measure);
        else if (i < 8) project.setClefChange (ti, st, measure, choice[i]);
    });
}

void MainComponent::showMeterMenu (int measure, juce::Component* target)
{
    const auto& song = project.song;
    const int m = juce::jmax (0, measure);
    const TimeSig current = song.timeSigAt (m);
    const bool exists = m > 0 && song.meterChanges.count (m) > 0;
    static const TimeSig common[] = { { 2, 4 }, { 3, 4 }, { 4, 4 }, { 5, 4 }, { 6, 4 }, { 2, 2 }, { 3, 2 },
                                      { 3, 8 }, { 5, 8 }, { 6, 8 }, { 7, 8 }, { 9, 8 }, { 12, 8 } };
    juce::PopupMenu menu;
    menu.addSectionHeader (m == 0 ? txt ("Compás del principio")
                                  : txt ("Cambio de compás desde el compás ") + juce::String (m + 1));
    for (int i = 0; i < (int) std::size (common); ++i)
        menu.addItem (juce::PopupMenu::Item (juce::String (common[i].num) + "/" + juce::String (common[i].den))
                          .setID (1 + i).setTicked (common[i] == current));
    menu.addSeparator();
    menu.addItem (50, txt ("Otro..."));
    if (exists)
        menu.addItem (99, txt ("Quitar este cambio de compás"));
    menu.showMenuAsync (menuOptions (target), [this, m, current] (int r)
    {
        if (r == 99) { project.removeMeterChange (m); return; }
        if (r >= 1 && r <= (int) std::size (common)) { project.setMeterAt (m, common[r - 1]); return; }
        if (r != 50) return;
        auto f = std::make_unique<Form>();
        f->addNumber ("num", txt ("Tiempos (arriba):"), 1, 32, current.num);
        static const juce::StringArray dens { "1", "2", "4", "8", "16", "32" };
        f->addCombo ("den", txt ("Figura (abajo):"), dens, juce::jmax (0, dens.indexOf (juce::String (current.den))));
        Form::show (std::move (f), txt ("Compás"), [this, m] (Form& form)
        {
            project.setMeterAt (m, TimeSig { form.getInt ("num"), 1 << juce::jlimit (0, 5, form.getInt ("den")) });
        });
    });
}

void MainComponent::showDynamicMenu (int ti, uint32_t markId, juce::Component* target)
{
    if (ti < 0) return;
    const auto* existing = markId != 0 ? project.findMark (ti, markId) : nullptr;
    juce::PopupMenu m;
    m.addSectionHeader (existing != nullptr ? txt ("Dinámica") : txt ("Dinámica en el cursor (") + project.song.formatPosition (project.cursorTick) + ")");
    for (int i = 0; i < kNumDynamics; ++i)
    {
        juce::PopupMenu::Item it (juce::String (kDynamics[i].name));
        it.setID (1 + i).setTicked (existing != nullptr && existing->value == i).setImage (glyphIcon (glyph::dynamics[i], 10.0f));
        m.addItem (std::move (it));
    }
    if (existing != nullptr)
    {
        m.addSeparator();
        m.addItem (98, txt ("Este símbolo solo representa lo leído, no tiene efecto"), true, existing->showOnly);
        m.addItem (99, "Borrar");
    }
    m.showMenuAsync (menuOptions (target), [this, ti, markId] (int r)
    {
        if (r == 99) project.removeMark (ti, markId);
        else if (r == 98) { if (auto* mk = project.findMark (ti, markId)) project.setMarkEffect (ti, markId, mk->showOnly); }
        else if (r >= 1 && r <= kNumDynamics)
        {
            if (markId != 0) project.changeMark (ti, markId, Mark::Type::Dynamic, r - 1);
            else             project.addMark (ti, Mark::Type::Dynamic, project.cursorTick, r - 1);
        }
        focusScore();
    });
}

void MainComponent::showHairpinMenu (int ti, uint32_t markId, juce::Component* target)
{
    if (ti < 0) return;
    const auto* existing = markId != 0 ? project.findMark (ti, markId) : nullptr;
    const int beat = project.song.beatAt (project.cursorTick);
    juce::PopupMenu m;
    m.addSectionHeader (existing != nullptr ? txt ("Regulador") : txt ("Regulador desde el cursor (un compás; o lo seleccionado)"));
    m.addItem (1, txt ("<  crescendo (cada vez más fuerte)"), true, existing != nullptr && existing->type == Mark::Type::Crescendo);
    m.addItem (2, txt (">  diminuendo (cada vez más suave)"), true, existing != nullptr && existing->type == Mark::Type::Decrescendo);
    if (existing != nullptr)
    {
        m.addSeparator();
        m.addItem (3, txt ("Alargar un tiempo"));
        m.addItem (4, txt ("Acortar un tiempo"), existing->value > beat);
        m.addItem (98, txt ("Este símbolo solo representa lo leído, no tiene efecto"), true, existing->showOnly);
        m.addItem (99, "Borrar");
    }
    m.showMenuAsync (menuOptions (target), [this, ti, markId, beat] (int r)
    {
        if (r == 0) return;
        if (markId != 0)
        {
            auto* mk = project.findMark (ti, markId);
            if (mk == nullptr) return;
            if (r == 99) project.removeMark (ti, markId);
            else if (r == 98) project.setMarkEffect (ti, markId, mk->showOnly);
            else if (r == 1 || r == 2) project.changeMark (ti, markId, r == 1 ? Mark::Type::Crescendo : Mark::Type::Decrescendo, mk->value);
            else if (r == 3) project.changeMark (ti, markId, mk->type, mk->value + beat);
            else if (r == 4) project.changeMark (ti, markId, mk->type, juce::jmax (beat, mk->value - beat));
            return;
        }
        // Nuevo: sobre las notas seleccionadas, o un compás desde el cursor
        int from = project.cursorTick, to = project.cursorTick + project.song.measureLength (project.song.measureAt (project.cursorTick));
        if (! project.selection.empty())
        {
            from = std::numeric_limits<int>::max(); to = 0;
            project.forEachSelected ([&] (Track&, Note& n) { from = juce::jmin (from, n.start); to = juce::jmax (to, n.end()); });
        }
        project.addMark (ti, r == 1 ? Mark::Type::Crescendo : Mark::Type::Decrescendo, from, juce::jmax (beat, to - from));
        focusScore();
    });
}

void MainComponent::showPedalMenu (int ti, uint32_t markId, juce::Component* target)
{
    if (ti < 0) return;
    const auto* existing = markId != 0 ? project.findMark (ti, markId) : nullptr;
    juce::PopupMenu m;
    m.addSectionHeader (txt ("Pedal de resonancia"));
    juce::PopupMenu::Item down (existing != nullptr ? txt ("Ped. (pisar)") : txt ("Ped. en el cursor (pisar)"));
    down.setID (1).setTicked (existing != nullptr && existing->type == Mark::Type::PedalDown).setImage (glyphIcon (glyph::pedalDown, 9.0f));
    m.addItem (std::move (down));
    juce::PopupMenu::Item up (existing != nullptr ? txt ("* (soltar)") : txt ("* en el cursor (soltar)"));
    up.setID (2).setTicked (existing != nullptr && existing->type == Mark::Type::PedalUp).setImage (glyphIcon (glyph::pedalUp, 9.0f));
    m.addItem (std::move (up));
    if (existing == nullptr)
        m.addItem (3, txt ("Pedal en lo seleccionado (Ped. al principio, * al final)"), ! project.selection.empty());
    else
    {
        m.addSeparator();
        m.addItem (99, "Borrar");
    }
    m.showMenuAsync (menuOptions (target), [this, ti, markId] (int r)
    {
        if (r == 99) project.removeMark (ti, markId);
        else if ((r == 1 || r == 2) && markId != 0)
        {
            if (auto* mk = project.findMark (ti, markId))
                project.changeMark (ti, markId, r == 1 ? Mark::Type::PedalDown : Mark::Type::PedalUp, mk->value);
        }
        else if (r == 1 || r == 2) project.addMark (ti, r == 1 ? Mark::Type::PedalDown : Mark::Type::PedalUp, project.cursorTick, 0);
        else if (r == 3)
        {
            int from = std::numeric_limits<int>::max(), to = 0;
            project.forEachSelected ([&] (Track&, Note& n) { from = juce::jmin (from, n.start); to = juce::jmax (to, n.end()); });
            if (to > from)
            {
                project.addMark (ti, Mark::Type::PedalDown, from, 0);
                project.addMark (ti, Mark::Type::PedalUp, to, 0);
            }
        }
        focusScore();
    });
}

void MainComponent::showBarlineMenu (int measure, juce::Component* target)
{
    const auto current = project.song.barlineAt (measure);
    struct B { Barline type; const char* name; };
    const B bars[] = { { Barline::Single, "Simple" }, { Barline::Double, "Doble" }, { Barline::Final, "Final" },
                       { Barline::Dashed, "Discontinua" }, { Barline::RepeatStart, "Inicio de repetición  |:" },
                       { Barline::RepeatEnd, "Fin de repetición  :|" }, { Barline::RepeatBoth, "Fin e inicio de repetición  :|:" } };
    juce::PopupMenu m;
    m.addSectionHeader (txt ("Barra al principio del compás ") + juce::String (measure + 1));
    for (int i = 0; i < 7; ++i)
        m.addItem (1 + i, txt (bars[i].name), true, current == bars[i].type);
    m.showMenuAsync (menuOptions (target), [this, measure] (int r)
    {
        const Barline types[] = { Barline::Single, Barline::Double, Barline::Final, Barline::Dashed,
                                  Barline::RepeatStart, Barline::RepeatEnd, Barline::RepeatBoth };
        if (r >= 1 && r <= 7) project.setBarline (measure, types[r - 1]);
        focusScore();
    });
}

void MainComponent::showProgramMenu (int ti, uint32_t eventId, juce::Component* target)
{
    if (ti < 0 || ti >= (int) project.song.tracks.size())
        return;
    const auto& t = project.song.tracks[(size_t) ti];
    int tick = project.cursorTick;
    for (auto& e : t.events)
        if (e.id == eventId) tick = e.tick;
    const int current = project.programAt (ti, tick);

    // Las 16 familias de General MIDI, con 8 instrumentos cada una
    static const char* families[16] = { "Pianos", "Percusión afinada", "Órganos", "Guitarras", "Bajos", "Cuerdas",
                                        "Conjuntos y coros", "Metales", "Lengüetas", "Flautas", "Sintetizador (solista)",
                                        "Sintetizador (fondo)", "Efectos de sintetizador", "Étnicos", "Percusión",
                                        "Efectos de sonido" };
    juce::PopupMenu m;
    m.addSectionHeader ((eventId != 0 ? txt ("Cambio de instrumento en ") : txt ("Insertar cambio de instrumento en "))
                        + project.song.formatPosition (tick) + txt (" (ahora: ") + programLabel (t, current) + ")");
    const bool own = usesSoundFont (t) && t.channel != 10 && ! soundFontPresetsOf (t.id, false).empty();
    for (int f = 0; f < 16; ++f)
    {
        juce::PopupMenu sub;
        for (int i = 0; i < 8; ++i)
        {
            const int p = f * 8 + i;
            // (con un SF2, los suyos y con su nombre; los que no trae, apagados)
            const auto name = own ? soundFontPresetNameOf (t.id, p, false) : juce::String (gmInstrumentName (p));
            sub.addItem (1 + p, juce::String (p + 1) + "  " + (name.isNotEmpty() ? name : juce::String (gmInstrumentName (p))), name.isNotEmpty(), p == current);
        }
        m.addSubMenu (txt (families[f]), sub, true, nullptr, current / 8 == f);
    }
    if (t.usesMidiOutput() == false && engine.hasPlugin (t.id))
    {
        m.addSeparator();
        m.addItem (-1, txt ("(con un plugin, el cambio de programa le llega; si el plugin no lo usa, no cambia el sonido)"), false);
    }
    if (eventId != 0)
    {
        m.addSeparator();
        m.addItem (999, "Borrar este cambio de instrumento");
    }
    m.showMenuAsync (menuOptions (target), [this, ti, tick, eventId] (int r)
    {
        if (r == 999) project.removeEvent (ti, eventId);
        else if (r >= 1 && r <= 128) project.setProgramAt (ti, tick, r - 1);
        focusScore();
    });
}

void MainComponent::showSlurMenu (int ti, uint32_t markId)
{
    const auto* mk = project.findMark (ti, markId);
    if (mk == nullptr) return;
    // Las notas de la pista, para alargar o acortar hasta la siguiente o la anterior
    const auto onsets = project.song.tracks[(size_t) ti].onsetTicks();
    const int end = mk->tick + mk->value;
    auto next = std::upper_bound (onsets.begin(), onsets.end(), end);
    auto prev = std::lower_bound (onsets.begin(), onsets.end(), end);
    juce::PopupMenu m;
    m.addSectionHeader (txt ("Ligadura de expresión (legato)"));
    m.addItem (1, txt ("Hasta la nota siguiente"), next != onsets.end());
    m.addItem (2, txt ("Hasta la nota anterior"), prev != onsets.begin() && *std::prev (prev) > mk->tick);
    m.addSeparator();
    m.addItem (99, "Borrar");
    const int nextTick = next != onsets.end() ? *next : end;
    const int prevTick = prev != onsets.begin() ? *std::prev (prev) : end;
    m.showMenuAsync (juce::PopupMenu::Options().withMousePosition(), [this, ti, markId, nextTick, prevTick] (int r)
    {
        auto* k = project.findMark (ti, markId);
        if (k == nullptr || r == 0) return;
        if (r == 99) project.removeMark (ti, markId);
        else project.changeMark (ti, markId, Mark::Type::Slur, (r == 1 ? nextTick : prevTick) - k->tick);
        focusScore();
    });
}

void MainComponent::showArticulationMenu (juce::Component* target)
{
    juce::PopupMenu m;
    const bool sel = ! project.selection.empty();
    m.addSectionHeader (sel ? txt ("Articulación de las notas seleccionadas") : txt ("Elige antes las notas (se aplica a la selección)"));
    struct A { int flag; const char* name; juce::juce_wchar sym; };
    const A items[] = { { art::Staccato, "Staccato (picado: la mitad)", glyph::staccatoAbove },
                        { art::Staccatissimo, "Staccatissimo (muy picado: un cuarto)", glyph::staccatissimoAbove },
                        { art::Staccato | art::Tenuto, "Portato (tres cuartos)", glyph::portatoAbove },
                        { art::Tenuto, "Tenuto (entera)", glyph::tenutoAbove },
                        { art::Accent, "Acento (más fuerte)", glyph::accentAbove },
                        { art::Marcato, "Marcato (muy fuerte y algo corta)", glyph::marcatoAbove } };
    for (int i = 0; i < 6; ++i)
    {
        juce::PopupMenu::Item it (txt (items[i].name));
        it.setID (10 + i).setEnabled (sel).setImage (glyphIcon (items[i].sym, 9.0f));
        m.addItem (std::move (it));
    }
    m.addItem (20, txt ("Sin articulación"), sel);
    m.addSeparator();
    m.addItem (30, txt ("Ligadura de expresión (legato) de la primera a la última seleccionada"), sel);
    m.addItem (31, txt ("Glissando hasta la nota siguiente (o quitarlo)"), sel);
    m.addSeparator();
    m.addItem (40, txt ("(Con la rueda: Ctrl+Alt sobre una nota = articulación; Alt+Mayús = fuerza; Ctrl+Alt+Mayús = cuánto suena)"), false);
    m.showMenuAsync (menuOptions (target), [this, items] (int r)
    {
        if (r >= 10 && r < 16) project.toggleArticulation (items[r - 10].flag);
        else if (r == 20) project.toggleArticulation (0);
        else if (r == 30) project.addSlurOverSelection();
        else if (r == 31) project.toggleGliss();
        focusScore();
    });
}

void MainComponent::showMarkMenu (int ti, uint32_t markId)
{
    if (auto* mk = project.findMark (ti, markId))
    {
        switch (mk->type)
        {
            case Mark::Type::Dynamic:     showDynamicMenu (ti, markId, nullptr); break;
            case Mark::Type::Crescendo:
            case Mark::Type::Decrescendo: showHairpinMenu (ti, markId, nullptr); break;
            case Mark::Type::PedalDown:
            case Mark::Type::PedalUp:     showPedalMenu (ti, markId, nullptr); break;
            case Mark::Type::Slur:        showSlurMenu (ti, markId); break;
        }
    }
}

void MainComponent::openRecovered (const juce::File& recovered, const juce::File& original, bool wasDirty)
{
    recoveryPending = false;
    openFile (recovered);
    project.file = original.getFullPathName().isNotEmpty() ? original : juce::File();
    project.dirty = wasDirty;
    // El archivo recuperado no se borra aquí: si el programa volviera a cerrarse, seguiría ahí
    project.notifyChanged (false);
    updateTitle();
    writeSessionMarker();
}

/** El aviso de lo que se está haciendo, debajo de los que haya. */
void MainComponent::placeNotices()
{
    auto r = shareNotice.getBounds();
    if (shareNotice.isVisible()) r.translate (0, 72);
    if (soundNotice.isVisible()) r = soundNotice.getBounds().translated (0, 72);
    workNotice.setBounds (r);
}

MainComponent::~MainComponent()
{
    Working::show() = nullptr;
    instrumentpreview::allowed() = nullptr;
    additiveview::onCurveChanged() = nullptr;
    library::Client::knownLogin() = nullptr;
    library::Client::rememberLogin() = nullptr;
    if (deviceShare != nullptr) deviceShare->keepForNextTime(); // lo que no dio tiempo a mandar
    deviceShare.reset();
    mouseShortcut = nullptr;
    listenToExtraButtons (false);
    // El panel de Configuración usa cosas de aquí: antes que nada
    if (configPanel != nullptr)
        delete configPanel->findParentComponentOfClass<juce::DialogWindow>();
    watchWindows.clear();
    watchViews.clear();
    liveWindow.reset();
    live.setSharing (false);
    cast::stopCasting (true); // la tele cierra el receptor (vuelve a su pantalla)
    juce::Desktop::getInstance().removeGlobalMouseListener (comboWheel.get());
    audioinput::enable() = nullptr;
    audioinput::disable() = nullptr;
    stopTimer();
    transcribe::shutdown();
    if (auto* window = findParentComponentOfClass<juce::DocumentWindow>())
        if (auto* bar = window->getMenuBarComponent())
            bar->setLookAndFeel (nullptr); // la barra es de la ventana, que vive más que zoneLooks
    if (themeSaveDue != 0)
        (themeEditor != nullptr ? themeEditor->chosenTheme() : themeToKeep()).saveTo (stateFile ("tema.json"), false, themeImagesFolder());
    themeEditor = nullptr;
    themeWindow.reset();
    reviewWindow.reset();
    // Cierre normal: ya no hace falta recuperar nada (la sesión de un enlace no toca la de siempre)
    if (! ephemeralSession)
    {
        stateFile ("sesion-abierta.json").deleteFile();
        clearAutosaves();
    }
    instance = nullptr;
    if (! ephemeralSession)
        saveOptions();
    project.removeChangeListener (this);
    hScroll.removeListener (this);
    editorWindows.clear();
    insertWindows.clear();

    auto* props = settings.getUserSettings();
    auto saveWindow = [props] (const std::unique_ptr<ToolWindow>& w, const juce::String& key)
    {
        if (w != nullptr)
        {
            props->setValue (key + "X", w->getX());
            props->setValue (key + "Y", w->getY());
        }
    };
    saveWindow (paletteWindow, "palette");
    saveWindow (stepWindow, "stepEntry");
    saveWindow (midiListWindow, "midiList");
    midiListWindow.reset();
    midiListPanel.reset();
    stepWindow.reset();
    paletteWindow.reset();

    // La elegida sola (porque no estaba la tuya) no sustituye a la tuya: cuando vuelva a estar, es la que se abre
    const auto setupNow = engine.deviceManager.getAudioDeviceSetup();
    const bool onlyAuto = autoChosenOutput.isNotEmpty() && engine.deviceManager.getCurrentAudioDeviceType() + ": " + setupNow.outputDeviceName == autoChosenOutput;
    if (! onlyAuto)
        if (auto state = engine.deviceManager.createStateXml())
            props->setValue ("audioState", state.get());
    settings.saveIfNeeded();

    engine.shutdown();
    juce::LookAndFeel::setDefaultLookAndFeel (nullptr);
}

void MainComponent::loadOptionsFromSettings()
{
    auto* props = settings.getUserSettings();
    auto& o = project.options;
    if (props->containsKey ("playFrom"))
        o.playFrom = (PlayFrom) juce::jlimit (0, 2, props->getIntValue ("playFrom"));
    else if (props->containsKey ("autoRewind")) // ajuste de versiones anteriores
        o.playFrom = props->getBoolValue ("autoRewind") ? PlayFrom::LastStart : PlayFrom::Resume;
    o.playFollowsEdit = props->getBoolValue ("playFollowsEdit", o.playFollowsEdit);
    o.metronome = props->getBoolValue ("metronome", o.metronome);
    o.metronomeOnlyRecording = props->getBoolValue ("metronomeOnlyRecording", o.metronomeOnlyRecording);
    o.metronomeSound = juce::jlimit (0, 2, props->getIntValue ("metronomeSound", o.metronomeSound));
    o.metronomeVolume = juce::jlimit (0, 150, props->getIntValue ("metronomeVolume", o.metronomeVolume));
    o.metronomeAccent = props->getBoolValue ("metronomeAccent", o.metronomeAccent);
    o.splitAtMiddleC = props->getBoolValue ("splitAtMiddleC", o.splitAtMiddleC);
    o.showStepEntry = props->getBoolValue ("showStepEntry", o.showStepEntry);
    o.midiThru = props->getBoolValue ("midiThru", o.midiThru);
    o.leadIn = props->getBoolValue ("leadIn", o.leadIn);
    o.recordQuantize = juce::jlimit (0, 6, props->getIntValue ("cuantizarAlGrabar", o.recordQuantize));
    o.recordQuantizeEnds = props->getBoolValue ("cuantizarFinales", o.recordQuantizeEnds);
    o.followNotes = props->getBoolValue ("followNotes", o.followNotes);
    o.showMeters = props->getBoolValue ("showMeters", o.showMeters);
    o.showAgogics = props->getBoolValue ("showAgogics", o.showAgogics);
    o.agogicTempo = juce::jlimit (0, 2, props->getIntValue ("agogicTempo", o.agogicTempo));
    o.wheelUpForward = props->getBoolValue ("ruedaArribaAvanza", o.wheelUpForward);
    o.rulerZoomInverted = props->getBoolValue ("reglaZoomInvertido", o.rulerZoomInverted);
    o.paletteFiguresAlways = props->getBoolValue ("paletteFiguresAlways", o.paletteFiguresAlways);
    o.modernClipboardKeys = props->getBoolValue ("modernClipboardKeys", o.modernClipboardKeys);
    o.ownInstrumentOnChannel1 = props->getBoolValue ("ownInstrumentOnChannel1", o.ownInstrumentOnChannel1);
    o.metricMode = juce::jlimit (0, 2, props->getIntValue ("metricAccents", o.metricMode));
    {
        const char* keys[] = { "metricStrong", "metricSemi", "metricWeak", "metricOffbeat" };
        for (size_t k = 0; k < 4; ++k)
            o.metricPercent[k] = juce::jlimit (-50, 50, props->getIntValue (keys[k], o.metricPercent[k]));
    }
    toolbarZoom = props->getDoubleValue ("toolbarZoom", DefaultSizes::toolbar);
    mixerZoom = props->getDoubleValue ("mixerZoom", DefaultSizes::mixer);
    paletteZoom = props->getDoubleValue ("paletteZoom", DefaultSizes::palette);
}

void MainComponent::applySyncedSettings()
{
    // Traído de otro equipo: tema, opciones, tamaños y atajos, como al arrancar
    auto* props = settings.getUserSettings();
    loadOptionsFromSettings();
    // La disposición de la obra abierta (barra, mezclador, tamaño de la partitura), igual: se queda
    if (! songLayoutShown && previewSavedLayout.isVoid())
    {
        toolbarCompact = props->getBoolValue ("toolbarCompact", toolbarCompact);
        mixerCompact = props->getBoolValue ("mixerCompact", mixerCompact);
        MixerStrip::compact = mixerCompact;
        transport.setCompact (toolbarCompact);
        canvas.setScoreZoom (props->getDoubleValue ("scoreZoom", canvas.scoreZoom));
        showMixer = props->getBoolValue ("showMixer", showMixer);
    }
    // El tema traído es el tuyo: se ve ya, salvo si lo que se ve es el de la obra abierta (el de un
    // enlace, p. ej.: la sincronización podía llegar después de abrirla y ponerle el tuyo encima). Queda
    // guardado como el tuyo, y sale al abrir otra cosa sin tema.
    const bool songOwnsTheme = songThemeShown.isNotEmpty() && songThemeShown == themeSignature();
    if (songOwnsTheme)
        applog::write ("Sincronizar: tu tema llega, pero la obra abierta sigue con el suyo");
    if (themeEditor == nullptr && previewSavedTheme == nullptr && ! songOwnsTheme) // con la ventana de temas abierta, se deja para luego
    {
        Theme t;
        if (Theme::loadFrom (stateFile ("tema.json"), themeImagesFolder(), t))
        {
            theme = t;
            applyTheme();
        }
    }
    shortcuts.loadFrom (stateFile ("atajos.json"));
    applyOptions();
    fitPaletteWindow();
    paletteHolder.resized();
    layoutTracks();
    resized();
    menuItemsChanged();
}

juce::String MainComponent::themeSignature() const
{
    return juce::String::toHexString (juce::JSON::toString (theme.toVar (false, themeImagesFolder()), true).hashCode64());
}

void MainComponent::updateMetronome()
{
    const auto& o = project.options;
    engine.setMetronome (o.metronome && (! o.metronomeOnlyRecording || recording));
    engine.setMetronomeSound (o.metronomeSound, (float) o.metronomeVolume / 100.0f, o.metronomeAccent);
}

void MainComponent::showMetronomeSettings()
{
    // Encender, cuándo, cómo suena, volumen y acento; y el compás de entrada al grabar. Se oye al momento.
    struct Panel : juce::Component
    {
        MainComponent& main;
        juce::ToggleButton on { txt ("Metrónomo encendido (Ctrl+M)") }, onlyRec { txt ("Solo al grabar (si no, también al reproducir)") },
                           accent { txt ("Acento en el primer tiempo del compás") }, leadIn { txt ("Compás de entrada al grabar") };
        juce::Label soundLabel, volumeLabel;
        juce::ComboBox sound;
        juce::Slider volume;
        explicit Panel (MainComponent& m) : main (m)
        {
            auto& o = main.project.options;
            soundLabel.setText (txt ("Sonido:"), juce::dontSendNotification);
            volumeLabel.setText (txt ("Volumen:"), juce::dontSendNotification);
            sound.addItemList ({ txt ("Clic"), txt ("Madera (seco y agudo)"), txt ("Suave (grave)") }, 1);
            sound.setSelectedItemIndex (o.metronomeSound, juce::dontSendNotification);
            volume.setSliderStyle (juce::Slider::LinearHorizontal);
            volume.setTextBoxStyle (juce::Slider::TextBoxRight, false, 56, 20);
            volume.setRange (0.0, 150.0, 1.0);
            volume.setTextValueSuffix (" %");
            volume.setValue (o.metronomeVolume, juce::dontSendNotification);
            volume.setDoubleClickReturnValue (true, 100.0);
            on.setToggleState (o.metronome, juce::dontSendNotification);
            onlyRec.setToggleState (o.metronomeOnlyRecording, juce::dontSendNotification);
            accent.setToggleState (o.metronomeAccent, juce::dontSendNotification);
            leadIn.setToggleState (o.leadIn, juce::dontSendNotification);
            auto apply = [this]
            {
                auto& op = main.project.options;
                op.metronome = on.getToggleState();
                op.metronomeOnlyRecording = onlyRec.getToggleState();
                op.metronomeAccent = accent.getToggleState();
                op.leadIn = leadIn.getToggleState();
                op.metronomeSound = juce::jmax (0, sound.getSelectedItemIndex());
                op.metronomeVolume = juce::roundToInt (volume.getValue());
                main.saveOptions();
                main.applyOptions();
                main.projectChanged();
            };
            for (auto* b : { &on, &onlyRec, &accent, &leadIn }) b->onClick = apply;
            sound.onChange = apply;
            volume.onValueChange = apply;
            for (auto* c : std::initializer_list<juce::Component*> { &on, &onlyRec, &soundLabel, &sound, &volumeLabel, &volume, &accent, &leadIn })
                addAndMakeVisible (c);
            setSize (420, 230);
        }
        void resized() override
        {
            auto r = getLocalBounds().reduced (12);
            on.setBounds (r.removeFromTop (28));
            onlyRec.setBounds (r.removeFromTop (28));
            auto line = r.removeFromTop (32);
            soundLabel.setBounds (line.removeFromLeft (80));
            sound.setBounds (line.reduced (0, 4));
            line = r.removeFromTop (32);
            volumeLabel.setBounds (line.removeFromLeft (80));
            volume.setBounds (line.reduced (0, 4));
            accent.setBounds (r.removeFromTop (28));
            leadIn.setBounds (r.removeFromTop (28));
        }
    };
    juce::DialogWindow::LaunchOptions options;
    options.content.setOwned (new Panel (*this));
    options.dialogTitle = txt ("Metrónomo");
    options.dialogBackgroundColour = style::windowBackground();
    options.escapeKeyTriggersCloseButton = true;
    options.useNativeTitleBar = false;
    options.resizable = false;
    style::launchDialog (options);
}

void MainComponent::showDynamicsBlend (int focusTrack)
{
    // De esta obra (se guarda en la sesión): cuánto matiza cada nota a la dinámica escrita, y la fuerza
    // de referencia de cada pista (la que suena justo a la dinámica; sacada del MIDI al abrirlo)
    struct Panel : juce::Component
    {
        MainComponent& main;
        juce::Label nuanceLabel, example, refTitle;
        juce::Slider nuance;
        bool dragging = false;
        struct Row : juce::Component
        {
            Panel& panel;
            int index;
            juce::Label name, state;
            juce::Slider ref;
            juce::TextButton median { txt ("Mediana") }, mean { txt ("Media") }, loose { txt ("Sin fijar") };
            bool dragging = false;
            Row (Panel& p, int ti) : panel (p), index (ti)
            {
                ref.setSliderStyle (juce::Slider::LinearHorizontal);
                ref.setTextBoxStyle (juce::Slider::TextBoxRight, false, 44, 20);
                ref.setRange (1.0, juce::jmax (127.0, (double) (track() != nullptr ? track()->typicalVelocity() : 127)), 1.0); // (una pista leída: 1024)
                ref.onDragStart = [this] { panel.main.project.checkpoint(); dragging = true; };
                ref.onDragEnd = [this] { dragging = false; };
                ref.onValueChange = [this] { set (juce::roundToInt (ref.getValue()), ! dragging); };
                median.setTooltip (txt ("Fijarla en la fuerza más habitual de sus notas (la mediana)"));
                mean.setTooltip (txt ("Fijarla en la media de sus notas"));
                loose.setTooltip (txt ("Sin fijar: la mediana de sus notas en cada momento (se mueve si cambias muchas)"));
                median.onClick = [this] { if (auto* t = track()) set (t->deducedVelocity (false), true); };
                mean.onClick = [this] { if (auto* t = track()) set (t->deducedVelocity (true), true); };
                loose.onClick = [this] { set (-1, true); };
                for (auto* c : std::initializer_list<juce::Component*> { &name, &ref, &median, &mean, &loose, &state })
                    addAndMakeVisible (c);
                state.setFont (juce::FontOptions (12.0f));
                refresh();
            }
            Track* track() const
            {
                auto& ts = panel.main.project.song.tracks;
                return index >= 0 && index < (int) ts.size() ? &ts[(size_t) index] : nullptr;
            }
            void set (int value, bool checkpoint)
            {
                auto* t = track();
                if (t == nullptr || t->referenceVelocity == value) { refresh(); return; }
                if (checkpoint) panel.main.project.checkpoint();
                t->referenceVelocity = value;
                panel.main.project.dirty = true;
                panel.main.project.notifyChanged();
                refresh();
            }
            void refresh()
            {
                if (auto* t = track())
                {
                    name.setText (juce::String (index + 1) + " - " + t->name, juce::dontSendNotification);
                    ref.setValue (t->typicalVelocity(), juce::dontSendNotification);
                    ref.setAlpha (t->referenceVelocity > 0 ? 1.0f : 0.55f);
                    state.setText (t->referenceVelocity > 0 ? txt ("fijada") : txt ("sin fijar"), juce::dontSendNotification);
                }
            }
            void resized() override
            {
                auto r = getLocalBounds().reduced (0, 2);
                name.setBounds (r.removeFromLeft (170));
                state.setBounds (r.removeFromRight (64));
                loose.setBounds (r.removeFromRight (74).reduced (2, 0));
                mean.setBounds (r.removeFromRight (60).reduced (2, 0));
                median.setBounds (r.removeFromRight (72).reduced (2, 0));
                ref.setBounds (r.reduced (4, 2));
            }
        };
        juce::Viewport view;
        juce::Component rows;
        std::vector<std::unique_ptr<Row>> rowList;
        explicit Panel (MainComponent& m, int focusTrack) : main (m)
        {
            nuanceLabel.setText (txt ("Cuánto pesa la fuerza propia de cada nota:"), juce::dontSendNotification);
            nuance.setSliderStyle (juce::Slider::LinearHorizontal);
            nuance.setTextBoxStyle (juce::Slider::TextBoxRight, false, 64, 20);
            nuance.setRange (0.0, 100.0, 1.0);
            nuance.setTextValueSuffix (" %");
            nuance.setDoubleClickReturnValue (true, 50.0);
            nuance.setValue (main.project.song.dynamicsNuance, juce::dontSendNotification);
            nuance.onDragStart = [this] { main.project.checkpoint(); dragging = true; };
            nuance.onDragEnd = [this] { dragging = false; };
            nuance.onValueChange = [this]
            {
                const int v = juce::roundToInt (nuance.getValue());
                if (v == main.project.song.dynamicsNuance) return;
                if (! dragging) main.project.checkpoint();
                main.project.song.dynamicsNuance = v;
                main.project.dirty = true;
                main.project.notifyChanged();
                updateExample();
            };
            refTitle.setText (txt ("Fuerza de referencia de cada pista: la que suena justo a la dinámica escrita "
                                   "(al abrir un MIDI, 64: cada nota guarda su matiz respecto a las dinámicas leídas):"),
                              juce::dontSendNotification);
            refTitle.setFont (juce::FontOptions (13.0f));
            example.setFont (juce::FontOptions (13.0f));
            for (auto* c : std::initializer_list<juce::Component*> { &nuanceLabel, &nuance, &example, &refTitle, &view })
                addAndMakeVisible (c);
            const int n = (int) main.project.song.tracks.size();
            for (int i = 0; i < n; ++i)
            {
                rowList.push_back (std::make_unique<Row> (*this, i));
                rows.addAndMakeVisible (*rowList.back());
            }
            view.setViewedComponent (&rows, false);
            view.setScrollBarsShown (true, false);
            updateExample();
            setSize (640, 150 + 30 * juce::jlimit (1, 12, n));
            if (focusTrack >= 0 && focusTrack < n)
                juce::MessageManager::callAsync ([safe = juce::Component::SafePointer<Panel> (this), focusTrack]
                {
                    if (safe != nullptr) safe->view.setViewPosition (0, juce::jmax (0, focusTrack * 30 - 60));
                });
        }
        void updateExample()
        {
            // Una nota a la de referencia, una el doble de fuerte y una a la mitad, en f
            Track t;
            Mark f; f.type = Mark::Type::Dynamic; f.tick = 0; f.value = 5; t.marks.push_back (f);
            Note n; n.start = 0; n.velocity = 60;
            const int nu = main.project.song.dynamicsNuance;
            auto at = [&] (int v) { Note k = n; k.velocity = v; return t.playedVelocity (k, 1.0, 60, nu); };
            example.setText (txt ("En f (86): la nota a la fuerza de referencia suena ") + juce::String (at (60))
                             + txt ("; una el doble de fuerte, ") + juce::String (at (120))
                             + txt ("; una a la mitad, ") + juce::String (at (30)) + ".", juce::dontSendNotification);
        }
        void resized() override
        {
            auto r = getLocalBounds().reduced (12);
            auto line = r.removeFromTop (28);
            nuanceLabel.setBounds (line.removeFromLeft (290));
            nuance.setBounds (line.reduced (0, 3));
            example.setBounds (r.removeFromTop (24));
            r.removeFromTop (8);
            refTitle.setBounds (r.removeFromTop (36));
            view.setBounds (r);
            const int w = r.getWidth() - view.getScrollBarThickness();
            rows.setSize (w, 30 * (int) rowList.size());
            for (size_t i = 0; i < rowList.size(); ++i)
                rowList[i]->setBounds (0, 30 * (int) i, w, 30);
        }
    };
    juce::DialogWindow::LaunchOptions options;
    options.content.setOwned (new Panel (*this, focusTrack));
    options.dialogTitle = txt ("Dinámicas y fuerza de las notas (de esta obra)");
    options.dialogBackgroundColour = style::windowBackground();
    options.escapeKeyTriggersCloseButton = true;
    options.useNativeTitleBar = false;
    options.resizable = true;
    style::launchDialog (options);
}

void MainComponent::showPlayingRead()
{
    // De esta obra (se guarda en la sesión); con el botón, también los valores de partida para las próximas.
    // Cada cambio vuelve a leer del original guardado en las notas.
    struct Panel : juce::Component
    {
        MainComponent& main;
        juce::Slider level, keep;
        juce::Label levelTitle, levelText[4], showTitle, keepLabel, status, about;
        juce::ToggleButton showNormal, showAll, notice;
        juce::TextButton asDefault, savePreset, loadPreset;
        std::unique_ptr<juce::FileChooser> chooser;
        bool dragging = false;
        explicit Panel (MainComponent& m) : main (m)
        {
            const auto& r = main.project.song.reading;
            levelTitle.setText (txt ("Qué manda sobre el sonido"), juce::dontSendNotification);
            levelTitle.setFont (juce::FontOptions (14.0f, juce::Font::bold));
            level.setSliderStyle (juce::Slider::LinearVertical);
            level.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
            level.setRange (0.0, 3.0, 1.0);
            level.setValue (r.level, juce::dontSendNotification);
            level.onValueChange = [this] { apply(); };
            const char* texts[4] = {
                "0  Desactivado: el archivo en crudo, sin leer nada.",
                "1  Se leen y se escriben los símbolos, pero ninguno manda: suena el original, tal cual.",
                "2  Mandan los normales (los que llevaría una partitura impresa); los extra solo informan.",
                "3  Mandan todos los símbolos, normales y extra." };
            for (int i = 0; i < 4; ++i)
            {
                levelText[i].setText (txt (texts[i]), juce::dontSendNotification);
                levelText[i].setMinimumHorizontalScale (1.0f);
                levelText[i].setInterceptsMouseClicks (true, false);
                levelText[i].addMouseListener (this, false);
                addAndMakeVisible (levelText[i]);
            }
            showTitle.setText (txt ("Qué se ve"), juce::dontSendNotification);
            showTitle.setFont (juce::FontOptions (14.0f, juce::Font::bold));
            showNormal.setButtonText (txt ("Solo los normales, como una partitura impresa"));
            showAll.setButtonText (txt ("Los normales, y los extra atenuados (dinámicas pasajeras, el pedal de cada compás)"));
            for (auto* b : { &showNormal, &showAll })
            {
                b->setRadioGroupId (71);
                b->setClickingTogglesState (true);
                b->onClick = [this] { apply(); };
            }
            (r.show == 0 ? showNormal : showAll).setToggleState (true, juce::dontSendNotification);
            keepLabel.setText (txt ("Cuánto del original conserva cada nota (0: solo los símbolos que mandan  ...  100: como el original):"), juce::dontSendNotification);
            keep.setSliderStyle (juce::Slider::LinearHorizontal);
            keep.setTextBoxStyle (juce::Slider::TextBoxRight, false, 64, 20);
            keep.setRange (0.0, 100.0, 1.0);
            keep.setTextValueSuffix (" %");
            keep.setValue (r.keep, juce::dontSendNotification);
            keep.setDoubleClickReturnValue (true, 100.0);
            keep.onDragStart = [this] { dragging = true; };
            keep.onDragEnd = [this] { dragging = false; apply(); };
            keep.onValueChange = [this] { if (! dragging) apply(); };
            notice.setButtonText (txt ("Avisar al abrir un MIDI"));
            notice.setToggleState (main.settings.getUserSettings()->getBoolValue ("readNotice", true), juce::dontSendNotification);
            notice.onClick = [this] { main.settings.getUserSettings()->setValue ("readNotice", notice.getToggleState()); };
            asDefault.setButtonText (txt ("Usar para las próximas obras"));
            asDefault.onClick = [this]
            {
                const auto& now = main.project.song.reading;
                auto* props = main.settings.getUserSettings();
                props->setValue ("readLevel", now.level);
                props->setValue ("readShow", now.show);
                props->setValue ("readKeep", now.keep);
                io::readingDefaults() = now;
                asDefault.setButtonText (txt ("Guardados para las próximas"));
            };
            savePreset.setButtonText (txt ("Guardar ajustes..."));
            savePreset.setTooltip (txt ("Estos ajustes, en un archivo con nombre («para piano», «para ese intérprete»)"));
            savePreset.onClick = [this]
            {
                chooser = std::make_unique<juce::FileChooser> (txt ("Guardar los ajustes de la lectura"), juce::File(), "*.lectura");
                chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles
                                          | juce::FileBrowserComponent::warnAboutOverwriting,
                                      [this] (const juce::FileChooser& fc)
                {
                    auto f = fc.getResult();
                    if (f == juce::File()) return;
                    const auto& now = main.project.song.reading;
                    auto* o = new juce::DynamicObject();
                    o->setProperty ("lectura", 1);
                    o->setProperty ("nivel", now.level);
                    o->setProperty ("ver", now.show);
                    o->setProperty ("conserva", now.keep);
                    f.withFileExtension (".lectura").replaceWithText (juce::JSON::toString (juce::var (o)));
                });
            };
            loadPreset.setButtonText (txt ("Cargar ajustes..."));
            loadPreset.onClick = [this]
            {
                chooser = std::make_unique<juce::FileChooser> (txt ("Cargar ajustes de la lectura"), juce::File(), "*.lectura;*.json");
                chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                                      [this] (const juce::FileChooser& fc)
                {
                    const auto v = juce::JSON::parse (fc.getResult());
                    if (! v.isObject() || ! v.hasProperty ("nivel")) return;
                    level.setValue (juce::jlimit (0, 3, (int) v.getProperty ("nivel", 2)), juce::dontSendNotification);
                    (((int) v.getProperty ("ver", 1)) == 0 ? showNormal : showAll).setToggleState (true, juce::dontSendNotification);
                    keep.setValue (juce::jlimit (0, 100, (int) v.getProperty ("conserva", 100)), juce::dontSendNotification);
                    apply();
                });
            };
            about.setText (txt ("Cada cambio vuelve a leer del original, que se guarda siempre en la sesión: sustituye las dinámicas y los "
                                "reguladores de las pistas que vienen de un MIDI (se puede deshacer). En un piano, una sola lectura para las dos "
                                "manos, entre los dos pentagramas. Cada símbolo puede mandar o no: clic derecho, o Alt+Mayús+rueda; al cambiar "
                                "uno, pasa a mandar y a ser normal."), juce::dontSendNotification);
            for (auto* l : { &status, &about })
            {
                l->setFont (juce::FontOptions (13.0f));
                l->setJustificationType (juce::Justification::topLeft);
                l->setMinimumHorizontalScale (1.0f);
            }
            for (auto* c : std::initializer_list<juce::Component*> { &levelTitle, &level, &showTitle, &showNormal, &showAll, &keepLabel, &keep, &notice,
                                                                     &status, &about, &asDefault, &savePreset, &loadPreset })
                addAndMakeVisible (c);
            refresh();
            setSize (680, 520);
        }
        void mouseDown (const juce::MouseEvent& e) override
        {
            for (int i = 0; i < 4; ++i)
                if (e.eventComponent == &levelText[i])
                    level.setValue (i, juce::sendNotificationSync);
        }
        void apply()
        {
            PlayingRead r;
            r.level = juce::roundToInt (level.getValue());
            r.show = showNormal.getToggleState() ? 0 : 1;
            r.keep = juce::roundToInt (keep.getValue());
            auto& song = main.project.song;
            if (r == song.reading) { refresh(); return; }
            const bool onlyShow = r.level == song.reading.level && r.keep == song.reading.keep;
            main.project.checkpoint();
            song.reading = r;
            if (! onlyShow)
            {
                dynamicsFromPlaying::applyAll (song, r);
                tempoFromPlaying::apply (song, r); // y el tempo, con lo mismo
            }
            main.project.dirty = true;
            main.project.notifyChanged();
            asDefault.setButtonText (txt ("Usar para las próximas obras"));
            refresh();
        }
        void refresh()
        {
            const int lv = juce::roundToInt (level.getValue());
            for (int i = 0; i < 4; ++i)
                levelText[i].setFont (juce::FontOptions (13.5f, i == lv ? juce::Font::bold : juce::Font::plain));
            for (auto* c : std::initializer_list<juce::Component*> { &showTitle, &showNormal, &showAll })
                c->setEnabled (lv > 0);
            keepLabel.setEnabled (lv >= 2);
            keep.setEnabled (lv >= 2);
            const auto loss = dynamicsFromPlaying::loss (main.project.song);
            if (loss.notes == 0)
                status.setText (txt ("Esta obra no guarda la fuerza original de sus notas (no viene de un MIDI abierto con esta versión): "
                                     "aquí solo se dejan los valores para las próximas."), juce::dontSendNotification);
            else
                status.setText (txt ("Esta obra: ") + juce::String (loss.dynamics + loss.hairpins - loss.extras) + txt (" dinámicas y reguladores normales y ")
                                + juce::String (loss.extras) + txt (" extra; ") + juce::String (loss.pedals - loss.extraPedals) + txt (" pedales normales y ")
                                + juce::String (loss.extraPedals) + txt (" extra. ")
                                + (loss.changed == 0 ? txt ("Suena exactamente igual que el original (") + juce::String (loss.notes) + txt (" notas).")
                                                     : txt ("Respecto al original: ") + juce::String (loss.changed) + txt (" de ") + juce::String (loss.notes)
                                                       + txt (" notas suenan distinto; de media todas se desvían un ") + juce::String (loss.meanPercent, 1)
                                                       + txt (" %, la que más un ") + juce::String (juce::roundToInt (loss.maxPercent)) + " %."),
                                juce::dontSendNotification);
        }
        void resized() override
        {
            auto r = getLocalBounds().reduced (12);
            levelTitle.setBounds (r.removeFromTop (22));
            auto block = r.removeFromTop (4 * 34);
            level.setBounds (block.removeFromLeft (40).reduced (0, 8));
            for (int i = 3; i >= 0; --i) // el 3 arriba, el 0 abajo, como el deslizador
                levelText[i].setBounds (block.removeFromTop (34));
            r.removeFromTop (10);
            showTitle.setBounds (r.removeFromTop (22));
            showNormal.setBounds (r.removeFromTop (24));
            showAll.setBounds (r.removeFromTop (24));
            r.removeFromTop (10);
            keepLabel.setBounds (r.removeFromTop (22));
            keep.setBounds (r.removeFromTop (26));
            r.removeFromTop (8);
            status.setBounds (r.removeFromTop (54));
            auto bottom = r.removeFromBottom (28);
            asDefault.setBounds (bottom.removeFromRight (200));
            bottom.removeFromRight (6);
            loadPreset.setBounds (bottom.removeFromRight (130));
            bottom.removeFromRight (6);
            savePreset.setBounds (bottom.removeFromRight (130));
            notice.setBounds (bottom);
            r.removeFromBottom (6);
            about.setBounds (r);
        }
    };
    juce::DialogWindow::LaunchOptions options;
    options.content.setOwned (new Panel (*this));
    options.dialogTitle = txt ("Lectura de lo tocado");
    options.dialogBackgroundColour = style::windowBackground();
    options.escapeKeyTriggersCloseButton = true;
    options.useNativeTitleBar = false;
    options.resizable = false;
    style::launchDialog (options);
}

void MainComponent::showConfig (const juce::String& section)
{
    if (configPanel != nullptr)
    {
        configPanel->show (section);
        if (auto* w = configPanel->getTopLevelComponent()) w->toFront (true);
        return;
    }
    auto* panel = new ConfigPanel (configSections(), section);
    configPanel = panel;
    juce::DialogWindow::LaunchOptions options;
    options.content.setOwned (panel);
    options.dialogTitle = txt ("Configuración");
    options.dialogBackgroundColour = style::windowBackground();
    options.escapeKeyTriggersCloseButton = true;
    options.useNativeTitleBar = false; // barra propia, con el tema (como las paletas)
    options.resizable = true;
    options.componentToCentreAround = this;
    if (auto* w = style::launchDialog (options))
        w->setResizeLimits (juce::jmin (360, w->getWidth()), juce::jmin (360, w->getHeight()), 1800, 1400);
}

void MainComponent::leaveConfigFor (std::function<void()> then)
{
    if (configPanel != nullptr)
        if (auto* w = configPanel->findParentComponentOfClass<juce::DialogWindow>()) w->closeButtonPressed();
    juce::MessageManager::callAsync ([safe = juce::Component::SafePointer<MainComponent> (this), then = std::move (then)] { if (safe != nullptr) then(); });
}

std::vector<ConfigPanel::Section> MainComponent::configSections()
{
    auto prefs = [this]() -> juce::PropertiesFile& { return *settings.getUserSettings(); };
    auto run = [this] (int command) { return [this, command] { invoke (command); }; };
    std::vector<ConfigPanel::Section> all;

    all.push_back ({ "raton", txt ("Ratón"), [this]
    {
        auto p = std::make_unique<SettingsPage>();
        p->heading (txt ("Ratón"));
        p->toggle (txt ("Invertir la rueda del ratón al moverse por la obra"), [this] { return project.options.wheelUpForward; },
                   [this] { project.options.wheelUpForward = ! project.options.wheelUpForward; saveOptions(); },
                   [] (bool on) { return on ? txt ("Ahora: arriba avanza, abajo retrocede.") : txt ("Ahora: abajo avanza, arriba retrocede (lo habitual)."); });
        p->toggle (txt ("Invertir el zoom al arrastrar desde la regla"), [this] { return project.options.rulerZoomInverted; },
                   [this] { project.options.rulerZoomInverted = ! project.options.rulerZoomInverted; saveOptions(); },
                   [] (bool on) { return on ? txt ("Ahora: arriba amplía, abajo reduce.") : txt ("Ahora: abajo amplía, arriba reduce (como en Nuendo)."); });
        p->button (txt ("Lo que hace la rueda con cada tecla..."), [this] { showConfig ("atajos"); },
                   txt ("Con Ctrl, Alt o Mayús, la rueda hace otras cosas: se cambian con los atajos de teclado."));
        return p;
    } });
    all.push_back ({ "tactil", txt ("Pantalla táctil"), [this] { return createTouchAidPanel(); }, 460, 760 });
    all.push_back ({ "reproduccion", txt ("Reproducción"), [this, run]
    {
        auto p = std::make_unique<SettingsPage>();
        p->choice (txt ("Al volver a reproducir"), { txt ("Seguir desde donde se detuvo"), txt ("Volver a donde empezó (rebobinado automático)"), txt ("Siempre desde el principio") },
                   [this] { const auto f = project.options.playFrom; return f == PlayFrom::Resume ? 0 : f == PlayFrom::LastStart ? 1 : 2; },
                   [this] (int i) { project.options.playFrom = i == 0 ? PlayFrom::Resume : i == 1 ? PlayFrom::LastStart : PlayFrom::SongStart; saveOptions(); projectChanged(); });
        p->heading (txt ("Cursor de reproducción"));
        p->toggle (txt ("Al escribir, llevar el cursor de reproducción a la nota"), [this] { return project.options.playFollowsEdit; }, run (cmdPlayFollowsEdit));
        return p;
    } });
    all.push_back ({ "edicion", txt ("Edición"), [this, prefs, run]
    {
        auto p = std::make_unique<SettingsPage>();
        p->heading (txt ("Escribir y copiar"));
        p->toggle (txt ("Ctrl+X / C / V para cortar, copiar y pegar"), [this] { return project.options.modernClipboardKeys; }, run (cmdModernKeys),
                   [] (bool on) { return on ? txt ("Ahora: las de siempre en cualquier programa.") : txt ("Ahora: los atajos de Midisoft (Mayús+Supr, Ctrl+Insert, Mayús+Insert)."); });
        p->toggle (txt ("Al apuntar una nota nueva, oírla en cada altura"), [this] { return canvas.soundOnAim; }, run (cmdSoundOnAim),
                   [] (bool) { return txt ("Al arrastrar una nota suena siempre."); });
        p->choice (txt ("Al pegar sobre notas que ya hay, o en otro instrumento"),
                   { txt ("Preguntar"), txt ("Pegar encima (en la pista del cursor y las siguientes)"), txt ("Pegar en pistas nuevas") },
                   [prefs] { return prefs().getIntValue ("pegarSobreNotas", 0); }, [prefs] (int i) { prefs().setValue ("pegarSobreNotas", i); });
        p->choice (txt ("Al cerrar la ventana de una pista con cambios sin aplicar"), { txt ("Preguntar"), txt ("Aplicarlos"), txt ("Descartarlos") },
                   [prefs] { return prefs().getIntValue ("pistaSinAplicar", 0); }, [prefs] (int i) { prefs().setValue ("pistaSinAplicar", i); });
        return p;
    } });
    all.push_back ({ "midi", "MIDI", [this, prefs, run]
    {
        juce::ignoreUnused (prefs);
        auto p = std::make_unique<SettingsPage>();
        p->heading ("MIDI");
        p->toggle (txt ("Plugins y sintetizador interno: tocar siempre por el canal 1"), [this] { return project.options.ownInstrumentOnChannel1; }, run (cmdOwnChannel1),
                   [] (bool) { return txt ("Cada pista tiene el suyo, así que no se mezclan."); });
        p->toggle (txt ("Al abrir un MIDI, la batería (canal 10) separada"), [prefs] { return prefs().getBoolValue ("drumsApart", true); }, run (cmdDrumsApart),
                   [] (bool on) { return on ? txt ("Una pista por instrumento. Se juntan en Pista › Unir a esta pista.") : txt ("En una sola pista. Se separa en Pista › Separar la percusión."); });
       #if JUCE_WASM
        p->note (txt ("Al importar MIDI, tocarlo por el sintetizador GS de Windows: no disponible en la versión web."));
       #else
        p->toggle (txt ("Al importar MIDI, tocarlo por el sintetizador GS de Windows"), [prefs] { return prefs().getBoolValue ("midiImportOnPort", false); }, run (cmdMidiImportPort),
                   [] (bool on) { return on ? txt ("Ahora: por el sintetizador de Windows.") : txt ("Ahora: por el General MIDI interno."); });
       #endif
        p->button (txt ("Teclados y aparatos MIDI..."), [this] { showConfig ("audio"); }, txt ("Qué entradas y salidas se usan, y qué llega de cada teclado."));
        return p;
    } });
    all.push_back ({ "audio", txt ("Audio y dispositivos"), [this] { return createAudioPanel(); }, 460, 660, false,
                    txt ("Preguntando al sistema por los aparatos de sonido y MIDI...") });
    all.push_back ({ "plugins", "Plugins VST3", [this]() -> std::unique_ptr<juce::Component>
    {
       #if JUCE_WASM
        auto p = std::make_unique<SettingsPage>();
        p->heading ("Plugins VST3");
        p->note (txt ("No disponibles en la versión web: un navegador no puede cargarlos. En el programa de escritorio, sí."));
        return p;
       #else
        return plugins.createPanel();
       #endif
    }, 600, 380 });
    all.push_back ({ "sonidos", txt ("Sonidos General MIDI"), [this]
    {
        auto p = std::make_unique<SettingsPage>();
        p->choice (txt ("Las pistas nuevas y los MIDI que importes empiezan con"),
                   { txt ("OPL: el sintetizador interno (FM), ligero"), txt ("SF2: sonidos grabados") },
                   [] { return SynthPatch::newTracksRecorded.load() ? 1 : 0; },
                   [] (int i) { SynthPatch::newTracksRecorded = i == 1; gmmap::changed(); });
        p->button (txt ("El de una pista: elegir su instrumento..."), [this]
        {
            if (project.track() != nullptr) showTrackSettings (project.currentTrack, TrackSettings::Instrument);
        }, txt ("Esto es solo con qué empiezan. Cada pista puede llevar el suyo (una batería OPL en una obra con SF2), y se guarda con la obra. El botón abre la de la pista elegida."));
        auto own = [] { const auto sf = gmmap::soundFontFile(); return sf != juce::File() && ! gmmap::isStockSoundFont (sf); };
        p->choice (txt ("El SF2"), { stockSoundFontName() + txt (", el de serie"), txt ("Otro (.sf2)") },
                   [own] { return own() ? 1 : 0; }, [this] (int i) { gmMapAction (i == 0 ? 8 : 6, -1, nullptr); });
        p->button (txt ("Elegir otro SoundFont..."), [this] { gmMapAction (6, -1, nullptr); });
        p->note ({}, [this, own]
        {
            const auto now = soundFontStatus();
            return now.isNotEmpty() ? now : own() ? txt ("Ahora: ") + gmmap::soundFontFile().getFileName() : juce::String();
        });
        p->heading (txt ("El mapa: qué sonido lleva cada uno de los 128 instrumentos y la batería"));
        p->button (txt ("Exportar el mapa completo..."), [this] { gmMapAction (3, -1, nullptr); });
        p->button (txt ("Importar un mapa..."), [this] { gmMapAction (4, -1, nullptr); });
        p->button (txt ("Volver al mapa de fábrica..."), [this]
        {
            juce::AlertWindow::showAsync (juce::MessageBoxOptions().withIconType (juce::MessageBoxIconType::QuestionIcon)
                                              .withTitle (txt ("Volver al mapa de fábrica"))
                                              .withMessage (txt ("Se pierden los sonidos que hayas puesto en el mapa. Si los quieres guardar, expórtalo antes."))
                                              .withButton (txt ("Volver al de fábrica")).withButton (txt ("Cancelar")),
                [safe = juce::Component::SafePointer<MainComponent> (this)] (int r) { if (r == 1 && safe != nullptr) safe->gmMapAction (5, -1, nullptr); });
        },
                   txt ("Para cambiar el sonido de un solo instrumento, con el sintetizador interno: en la ventana de su sonido (doble clic en el instrumento, en el mezclador), botón «Mapa GM»."));
        return p;
    } });
    all.push_back ({ "atajos", txt ("Atajos y rueda"), [this]() -> std::unique_ptr<juce::Component>
        { return std::make_unique<ShortcutEditor> (shortcuts, stateFile ("esquemas-atajos")); }, 700, 420, true });
    all.push_back ({ "aspecto", txt ("Aspecto"), [this, prefs, run]
    {
        auto p = std::make_unique<SettingsPage>();
        p->heading (txt ("Temas"));
        auto keys = std::make_shared<juce::StringArray>();
        p->list (txt ("Tema por defecto"), [this, keys] (juce::ComboBox& c)
        {
            auto addKey = [&] (const juce::String& key, const juce::String& label) { keys->add (key); c.addItem (label, keys->size()); };
            addKey ({}, txt ("Ninguno (se queda el que esté)"));
            c.addSeparator();
            auto files = themesFolder().findChildFiles (juce::File::findFiles, false, "*.json");
            files.sort();
            for (auto& f : files) addKey ("tuyo:" + f.getFileNameWithoutExtension(), f.getFileNameWithoutExtension());
            c.addSeparator();
            for (auto& t : Theme::builtIns()) addKey ("fabrica:" + t.name, t.name + txt (" (de fábrica)"));
        }, [prefs, keys] { return keys->indexOf (prefs().getValue ("temaPorDefecto")) + 1; }, [this, keys] (int id) { setDefaultTheme ((*keys)[id - 1]); });
        p->note (txt ("El que se pone al empezar de cero o al importar un MIDI."));
        p->toggle (txt ("Al abrir una obra, usar el tema con que se guardó"), [prefs] { return prefs().getBoolValue ("useSongTheme", true); }, run (cmdSongTheme));
        p->button (txt ("Temas..."), [this] { leaveConfigFor ([this] { invoke (cmdThemes); }); }, txt ("Los colores, el relieve, las texturas y el fondo, viendo la partitura."));

        p->heading (txt ("Tamaños y paleta"));
        p->toggle (txt ("Restaurar paletas, mezclador y botones como se guardaron en la sesión"), [this] { return usesSongLayout(); }, run (cmdSongLayout),
                   [] (bool on) { return on ? txt ("Al abrirla o escucharla, con su tamaño y tal como estaban: acoplados o sueltos, encogidos u ocultos.")
                                            : txt ("Al abrirla o escucharla, se quedan como los tienes tú."); });
        p->button (txt ("Tamaños de partida"), run (cmdDefaultSizes), txt ("El mezclador, los botones y la paleta, al 100 %, sin escalar."));
        p->toggle (txt ("Paleta: figuras siempre a la vista"), [this] { return project.options.paletteFiguresAlways; }, run (cmdPaletteFigures),
                   [] (bool on) { return on ? txt ("Ahora: siempre.") : txt ("Ahora: solo con la nota elegida, como el original."); });

        p->heading (txt ("Partitura"));
        p->list (txt ("\xe2\x99\xa9\xe2\x89\x88 del tempo tocado"), [] (juce::ComboBox& c)
        {
            c.addItem (txt ("Al pasar el ratón por la palabra"), 1);
            c.addItem (txt ("Siempre"), 2);
            c.addItem (txt ("Nunca"), 3);
        }, [this] { const int a = project.options.agogicTempo; return a == 1 ? 1 : a == 2 ? 2 : 3; },
           [this] (int id) { invoke (id == 1 ? cmdAgogicTempoHover : id == 2 ? cmdAgogicTempoAlways : cmdAgogicTempoNever); });
        p->note (txt ("Junto a rit., a tempo y calderones. Se ve si está puesto Ver › Indicaciones del tempo tocado."));
       #if JUCE_WASM
        p->toggle (txt ("Letras dibujadas por el navegador"), [] { return juce::BrowserGlyphs::isEnabled(); }, run (cmdBrowserText),
                   [] (bool on) { return on ? txt ("Ahora: por el navegador.") : txt ("Ahora: por el programa."); });
       #endif

        p->heading (txt ("Iconos del programa y de sus archivos"));
        p->list (txt ("Juego de iconos"), [] (juce::ComboBox& c)
        {
            auto* menu = c.getRootMenu();
            auto addSet = [menu] (int id, const juce::String& name, const juce::String& set)
            {
                juce::PopupMenu::Item it (name);
                it.itemID = id;
                it.image = iconsets::preview (set);
                menu->addItem (std::move (it));
            };
            addSet (1, txt ("Los de siempre"), {});
            const auto& sets = iconsets::builtInData();
            bool sectionSmall = false;
            for (size_t i = 0; i < sets.size(); ++i)
            {
                if (sets[i].forSmallSizes && ! sectionSmall)
                {
                    sectionSmall = true;
                    menu->addSectionHeader (txt ("Pensados para verse bien en pequeño"));
                }
                addSet ((int) i + 2, juce::String::fromUTF8 (sets[i].name), sets[i].id);
            }
        }, []
        {
            const auto now = iconsets::current();
            const auto& sets = iconsets::builtInData();
            for (size_t i = 0; i < sets.size(); ++i) if (now == sets[i].id) return (int) i + 2;
            return 1;
        }, [prefs] (int id) { iconsets::choose (prefs(), id <= 1 ? juce::String() : juce::String (iconsets::builtInData()[(size_t) id - 2].id)); });
       #if JUCE_WINDOWS
        p->note (store::packaged() ? txt ("En la versión de la tienda cambian la ventana; el icono del menú Inicio y el de los archivos los pone la tienda.")
                                   : txt ("Cambian la ventana, los accesos directos y los .mid y .session de Windows."));
       #elif JUCE_WASM
        p->note (txt ("En el navegador, cambia el icono de la pestaña."));
       #endif
        return p;
    } });
    if (isFactoryOwner())
        all.push_back ({ "fabrica", txt ("De fábrica"), [this] { return createFactoryPage(); } });
    if (settingsSync != nullptr)
        all.push_back ({ "sincronizar", txt ("Mis equipos"), [this]
        {
            auto p = std::make_unique<SettingsPage>();
            p->heading (txt ("Este trabajo"));
            p->toggle (txt ("Compartir este trabajo entre mis equipos (con su tema)"), [this] { return deviceShare->sharing(); }, [this] { toggleWorkSharing(); },
                       [this] (bool on)
                       {
                           return on && deviceShare->status().isNotEmpty() ? deviceShare->status()
                                : txt ("Lo que toques aquí se manda a tus otros equipos. Lo de ellos nunca se pone solo: si es otro proyecto, se baja sin "
                                       "enseñarlo y se ofrece, con un aviso y una marca en el botón de la barra de estado; al abrirlo ya es el mismo en "
                                       "los dos, y se va actualizando. Lo que deja de estar compartido queda en las copias de seguridad.");
                       });
            p->heading (txt ("Copias de seguridad"));
            p->toggle (txt ("Ver y recuperar las copias de todos mis equipos"), [this] { return deviceShare->registry(); }, [this] { deviceShare->setRegistry (! deviceShare->registry()); },
                       [] (bool)
                       {
                           return txt ("Cada copia se queda en el equipo donde se hizo; lo que se comparte es la lista. Para recuperar una de otro, ese otro tiene "
                                       "que estar encendido y con el programa abierto.");
                       });
            p->button (txt ("Ver las copias..."), [this] { invoke (cmdBackups); });
            p->note (txt ("Las dos cosas van cifradas: en tu espacio de Social, que es público, solo se ve un archivo ilegible. Las abre quien tenga la clave de "
                          "tu cuenta: conecta cada equipo con el QR."));
            p->button (txt ("Mi cuenta y su QR..."), [this] { invoke (cmdCloudAccount); });
            p->heading (txt ("Ajustes"));
            auto sync = SettingsSync::createPanel (*settingsSync);
            const int h = sync->getHeight();
            p->panel (std::move (sync), h);
            return p;
        }, 460, 0 });
    all.push_back ({ "equipo", txt ("Este equipo"), [this, prefs, run]
    {
        auto p = std::make_unique<SettingsPage>();
        p->heading (txt ("Al abrir el programa"));
        p->toggle (txt ("Abrir la última obra"), [prefs] { return prefs().getBoolValue ("abrirUltimaAlIniciar", false); },
                   [prefs] { prefs().setValue ("abrirUltimaAlIniciar", ! prefs().getBoolValue ("abrirUltimaAlIniciar", false)); },
                   [] (bool on)
                   {
                      #if JUCE_WASM
                       return on ? txt ("Ahora: se sigue con lo último que había abierto aquí, sin preguntar. Si compartes el trabajo entre tus equipos y en "
                                        "otro hay algo más nuevo, se pone eso.")
                                 : txt ("Ahora: si había algo abierto, se pregunta si recuperarlo. Las últimas están en Archivo › «Abrir reciente».");
                      #else
                       return on ? txt ("Ahora: se abre la primera de Archivo › «Abrir reciente». Si compartes el trabajo entre tus equipos y en otro hay algo "
                                        "más nuevo, se pone eso.")
                                 : txt ("Ahora: se empieza de cero. Las últimas están en Archivo › «Abrir reciente».");
                      #endif
                   });
        p->heading (txt ("Tipos de archivo (abrir con doble clic)"));
       #if JUCE_WASM
        p->note (txt ("No disponible en la versión web: lo decide el sistema con los programas instalados."));
       #else
        auto files = std::make_unique<FileAssociationsPanel>();
        const int h = files->getHeight();
        p->panel (std::move (files), h);
       #endif
       #if JUCE_WINDOWS
        p->heading (txt ("Dibujo"));
        p->toggle (txt ("Dibujar con la tarjeta gráfica"), [prefs] { return prefs().getBoolValue ("dibujoTarjeta", true); }, run (cmdGpuDrawing),
                   [] (bool) { return txt ("Si va lento, prueba a quitarlo."); });
       #endif
        return p;
    } });
    return all;
}

void MainComponent::showMetricAccentsSettings()
{
    // Por defecto para todas las obras (cada pista puede decir sí o no en su menú). Se oye al momento.
    struct Panel : juce::Component
    {
        MainComponent& main;
        juce::Label modeLabel, about, names[4];
        juce::ComboBox mode;
        juce::Slider amount[4];
        explicit Panel (MainComponent& m) : main (m)
        {
            auto& o = main.project.options;
            modeLabel.setText (txt ("Llevan acentos:"), juce::dontSendNotification);
            mode.addItemList ({ txt ("Ninguna pista"), txt ("Solo las pistas escritas a mano (todas sus notas a la misma fuerza)"),
                                txt ("Todas las pistas (también lo tocado)") }, 1);
            mode.setSelectedItemIndex (o.metricMode, juce::dontSendNotification);
            const char* labels[] = { "Tiempo fuerte (el 1.º del compás)", "Semifuerte (el 3.º en 4/4)",
                                     "Débil (los demás tiempos)", "A contratiempo (entre tiempos)" };
            const int defaults[] = { 12, 6, 0, -6 };
            for (int k = 0; k < 4; ++k)
            {
                names[k].setText (txt (labels[k]), juce::dontSendNotification);
                amount[k].setSliderStyle (juce::Slider::LinearHorizontal);
                amount[k].setTextBoxStyle (juce::Slider::TextBoxRight, false, 64, 20);
                amount[k].setRange (-30.0, 30.0, 1.0);
                amount[k].setTextValueSuffix (" %");
                amount[k].setValue (o.metricPercent[(size_t) k], juce::dontSendNotification);
                amount[k].setDoubleClickReturnValue (true, defaults[k]);
                amount[k].onValueChange = [this] { apply(); };
                addAndMakeVisible (names[k]);
                addAndMakeVisible (amount[k]);
            }
            about.setText (txt ("Cuánto más fuerte (o más suave) suena cada nota según dónde cae en el compás, "
                                "encima de la dinámica. Cada pista puede decir sí o no: clic derecho en su nombre, o en sus ajustes (Interpretación)."),
                           juce::dontSendNotification);
            about.setJustificationType (juce::Justification::topLeft);
            about.setFont (juce::FontOptions (13.0f));
            mode.onChange = [this] { apply(); };
            for (auto* c : std::initializer_list<juce::Component*> { &modeLabel, &mode, &about })
                addAndMakeVisible (c);
            setSize (560, 222);
        }
        void apply()
        {
            auto& op = main.project.options;
            op.metricMode = juce::jmax (0, mode.getSelectedItemIndex());
            for (size_t k = 0; k < 4; ++k)
                op.metricPercent[k] = juce::roundToInt (amount[k].getValue());
            main.saveOptions();
            main.applyOptions();
            main.canvas.repaint();
            main.menuItemsChanged();
        }
        void resized() override
        {
            auto r = getLocalBounds().reduced (12);
            auto line = r.removeFromTop (30);
            modeLabel.setBounds (line.removeFromLeft (110));
            mode.setBounds (line.reduced (0, 3));
            r.removeFromTop (6);
            for (int k = 0; k < 4; ++k)
            {
                line = r.removeFromTop (30);
                names[k].setBounds (line.removeFromLeft (250));
                amount[k].setBounds (line.reduced (0, 4));
            }
            r.removeFromTop (6);
            about.setBounds (r);
        }
    };
    juce::DialogWindow::LaunchOptions options;
    options.content.setOwned (new Panel (*this));
    options.dialogTitle = txt ("Acentos del compás");
    options.dialogBackgroundColour = style::windowBackground();
    options.escapeKeyTriggersCloseButton = true;
    options.useNativeTitleBar = false;
    options.resizable = false;
    style::launchDialog (options);
}

void MainComponent::applyOptions()
{
    updateMetronome();
    {
        // Lectura de lo tocado: los valores de partida para los MIDI que se abran
        auto* props = settings.getUserSettings();
        auto& r = io::readingDefaults();
        r.level = juce::jlimit (0, 3, props->getIntValue ("readLevel", 2));
        r.show = juce::jlimit (0, 1, props->getIntValue ("readShow", 1));
        r.keep = juce::jlimit (0, 100, props->getIntValue ("readKeep", 100));
        io::drumsApart() = props->getBoolValue ("drumsApart", true);
    }
    {
        auto& m = metric::settings();
        const bool changed = m.mode != project.options.metricMode || m.percent != project.options.metricPercent;
        m.mode = project.options.metricMode;
        m.percent = project.options.metricPercent;
        if (changed && ! guestPlaying)
            engine.updateSequence (project.song); // se oye al momento
    }
    palette.setFiguresAlways (project.options.paletteFiguresAlways);
    engine.setMidiThru (project.options.midiThru);
    engine.setOwnInstrumentOnChannel1 (project.options.ownInstrumentOnChannel1);
}

void MainComponent::saveOptions()
{
    auto* props = settings.getUserSettings();
    const auto& o = project.options;
    props->setValue ("playFrom", (int) o.playFrom);
    props->setValue ("playFollowsEdit", o.playFollowsEdit);
    props->setValue ("metronome", o.metronome);
    props->setValue ("metronomeOnlyRecording", o.metronomeOnlyRecording);
    props->setValue ("metronomeSound", o.metronomeSound);
    props->setValue ("metronomeVolume", o.metronomeVolume);
    props->setValue ("metronomeAccent", o.metronomeAccent);
    props->setValue ("splitAtMiddleC", o.splitAtMiddleC);
    props->setValue ("showStepEntry", o.showStepEntry);
    props->setValue ("midiThru", o.midiThru);
    props->setValue ("ownInstrumentOnChannel1", o.ownInstrumentOnChannel1);
    props->setValue ("metricAccents", o.metricMode);
    {
        const char* keys[] = { "metricStrong", "metricSemi", "metricWeak", "metricOffbeat" };
        for (size_t k = 0; k < 4; ++k)
            props->setValue (keys[k], o.metricPercent[k]);
    }
    props->setValue ("leadIn", o.leadIn);
    props->setValue ("cuantizarAlGrabar", o.recordQuantize);
    props->setValue ("cuantizarFinales", o.recordQuantizeEnds);
    props->setValue ("followNotes", o.followNotes);
    props->setValue ("showMeters", o.showMeters);
    props->setValue ("showAgogics", o.showAgogics);
    props->setValue ("agogicTempo", o.agogicTempo);
    props->setValue ("ruedaArribaAvanza", o.wheelUpForward);
    props->setValue ("reglaZoomInvertido", o.rulerZoomInverted);
    props->setValue ("paletteFiguresAlways", o.paletteFiguresAlways);
    props->setValue ("modernClipboardKeys", o.modernClipboardKeys);
    if (! previewSavedLayout.isVoid())
        return; // se escucha una obra con su disposición: la guardada como tuya sigue siendo la tuya
    props->setValue ("toolbarZoom", toolbarZoom);
    props->setValue ("mixerZoom", mixerZoom);
    props->setValue ("paletteZoom", paletteZoom);
    props->setValue ("toolbarCompact", toolbarCompact);
    props->setValue ("mixerCompact", mixerCompact);
    props->setValue ("scoreZoom", canvas.scoreZoom);
    props->setValue ("showMixer", showMixer);
    props->setValue ("pianoRoll", pianoRollView);
}

//==============================================================================
void MainComponent::focusScore()
{
    if (pianoRoll.isShowing())
        pianoRoll.grabKeyboardFocus();
    else if (canvas.isShowing())
        canvas.grabKeyboardFocus();
}

void MainComponent::setPianoRollView (bool on)
{
    // La zona de arriba enseña la partitura o el piano roll (y si estaba escondida, vuelve)
    const bool changed = on != pianoRollView || ! showScore;
    pianoRollView = on;
    showScore = true;
    if (! changed)
        return;
    saveOptions();
    resized();
    menuItemsChanged();
    focusScore();
}

//==============================================================================
juce::Rectangle<int> MainComponent::ViewTabs::tabBounds (int index) const
{
    const juce::Font font (juce::FontOptions (12.5f, juce::Font::bold)); // (la elegida va en negrita: las dos, con su sitio)
    const int w0 = juce::roundToInt (juce::GlyphArrangement::getStringWidth (font, txt ("Partitura"))) + 22;
    const int w1 = juce::roundToInt (juce::GlyphArrangement::getStringWidth (font, "Piano roll")) + 22;
    return index == 0 ? juce::Rectangle<int> (6, 0, w0, getHeight()) : juce::Rectangle<int> (6 + w0 + 2, 0, w1, getHeight());
}

void MainComponent::ViewTabs::paint (juce::Graphics& g)
{
    // Sobre la franja de la partitura, que es de la botonera: con su color y la forma de las piezas del tema,
    // como las pestañas de las ventanas
    const auto& zone = owner.theme.zone (ThemeZone::Toolbar);
    const auto ink = zone.ink();
    const style::TintScope scope (zone);
    for (int i = 0; i < 2; ++i)
    {
        const bool selected = (i == 1) == owner.pianoRollView;
        auto r = tabBounds (i).toFloat();
        // (la raya de debajo es la de la franja: las demás acaban en ella; la elegida la tapa)
        r = selected ? r.withTrimmedTop (0.5f).withTrimmedBottom (1.0f) : r.withTrimmedTop (2.0f).withTrimmedBottom (1.0f);
        const auto base = ! selected && hover == i ? style::face.brighter (0.08f) : style::face;
        paintTab (g, r, base, selected, i == 0 ? txt ("Partitura") : juce::String ("Piano roll"), 12.5f);
    }
    g.setFont (juce::FontOptions (12.5f));
    // Con el piano roll, la pista que enseña (en la partitura se ven todas)
    if (owner.pianoRollView)
        if (const auto* t = owner.project.track())
        {
            const int left = tabBounds (1).getRight() + 14;
            g.setColour (ink.withAlpha (0.85f));
            g.drawText (txt ("Pista: ") + juce::String (owner.project.currentTrack + 1) + " - " + t->name,
                        juce::Rectangle<int> (left, 0, juce::jmax (0, getWidth() - left - 8), getHeight()).withTrimmedBottom (1),
                        juce::Justification::centredLeft, true);
        }
}

void MainComponent::ViewTabs::mouseDown (const juce::MouseEvent& e)
{
    for (int i = 0; i < 2; ++i)
        if (tabBounds (i).contains (e.getPosition()))
            owner.setPianoRollView (i == 1);
    repaint();
}

void MainComponent::ViewTabs::mouseMove (const juce::MouseEvent& e)
{
    int now = -1;
    for (int i = 0; i < 2; ++i)
        if (tabBounds (i).contains (e.getPosition()))
            now = i;
    if (now != hover)
    {
        hover = now;
        repaint();
    }
}

void MainComponent::ViewTabs::mouseExit (const juce::MouseEvent&)
{
    if (hover >= 0)
    {
        hover = -1;
        repaint();
    }
}

void MainComponent::applyRenderingEngine()
{
   #if JUCE_WINDOWS
    // Motores de JUCE en Windows: 0 = GDI (por programa), 1 = Direct2D (tarjeta gráfica)
    const bool gpu = settings.getUserSettings()->getBoolValue ("dibujoTarjeta", true);
    for (int i = juce::Desktop::getInstance().getNumComponents(); --i >= 0;)
        if (auto* peer = juce::Desktop::getInstance().getComponent (i)->getPeer())
        {
            const auto engines = peer->getAvailableRenderingEngines();
            const int want = gpu ? engines.indexOf ("Direct2D") : engines.indexOf ("Software Renderer");
            if (want >= 0 && peer->getCurrentRenderingEngine() != want)
            {
                peer->setCurrentRenderingEngine (want);
                peer->getComponent().repaint();
            }
        }
   #endif
}

void MainComponent::restoreIcons()
{
    assoc::removeObsolete();
    applyRenderingEngine();
    iconsets::restore (*settings.getUserSettings());
}

void MainComponent::restoreFloatingWindows()
{
    setPaletteFloating (settings.getUserSettings()->getBoolValue ("paletteFloating", true));
    updateFloatingWindows();
    applyTheme(); // ahora ya existe la barra de menús
}

void MainComponent::requestApplyTheme()
{
    // Al arrastrar un deslizador del editor de temas llegan muchos cambios seguidos: aplicar el tema
    // (rehacer los colores de todas las ventanas) como mucho unas 15 veces por segundo; el último, siempre
    const auto now = juce::Time::getMillisecondCounter();
    lastThemeRequest = now;
    // En un equipo lento (un iPad antiguo), redibujarlo todo en cada paso del dedo dejaba el programa parado muchos
    // segundos: allí se aplica al soltar, y mientras tanto se mueve solo el deslizador
    if (themeApplyCost > slowTheme)
    {
        themeApplyDue = true;
        return;
    }
    if (now - lastThemeApply >= 66)
    {
        lastThemeApply = now;
        themeApplyDue = false;
        applyTheme();
    }
    else
        themeApplyDue = true;
}

void MainComponent::loadThemeImage (const juce::File& file, int maxSide, std::function<void (const juce::Image&, bool)> done)
{
    const auto read = [file, maxSide]
    {
        juce::MemoryBlock data;
        if (! readWholeFile (file, data))
            return juce::Image();
        auto img = juce::ImageFileFormat::loadFrom (data.getData(), data.getSize());
        const int longest = juce::jmax (img.getWidth(), img.getHeight());
        if (maxSide > 0 && longest > maxSide)
            img = img.rescaled (juce::jmax (1, img.getWidth() * maxSide / longest), juce::jmax (1, img.getHeight() * maxSide / longest),
                                juce::Graphics::highResamplingQuality);
        return img;
    };
   #if JUCE_WASM
    // En el navegador, descomprimir una foto grande dejaba el programa parado (sobre todo en un iPad): en otro
    // hilo. El tema se ve ya con sus colores, y la imagen aparece cuando está
    juce::Component::SafePointer<MainComponent> safe (this);
    juce::Thread::launch ([safe, read, done = std::move (done)]
    {
        auto img = read();
        juce::MessageManager::callAsync ([safe, img, done] { if (safe != nullptr) done (img, true); });
    });
   #else
    done (read(), false);
   #endif
}

void MainComponent::applyTheme()
{
    themeJustApplied = true; // (para medir lo que tarda en dibujarse)
    // La textura propia: su imagen (se vuelve a leer solo si cambia)
    if (theme.textureFile != loadedTextureName)
    {
        loadedTextureName = theme.textureFile;
        style::setCustomTexture ({});
        if (theme.textureFile.isNotEmpty())
            loadThemeImage (themeImagesFolder().getChildFile (theme.textureFile), 256, [this, name = theme.textureFile] (const juce::Image& img, bool later)
            {
                if (name != loadedTextureName)
                    return; // (ya se ha puesto otro tema)
                style::setCustomTexture (img);
                if (later)
                    for (int i = juce::Desktop::getInstance().getNumComponents(); --i >= 0;)
                        juce::Desktop::getInstance().getComponent (i)->repaint();
            });
    }
    style::setShape (theme.shape);
    style::setSurfaceTextures (theme.surface (Theme::WindowSurface), theme.surface (Theme::MenuSurface));
    style::setRelief (theme.relief);
    style::setLed (juce::Colour::fromHSV (theme.ledHue / 360.0f, 0.76f, 1.0f, 1.0f), theme.ledInvert);
    style::setIcons (theme.icons);
    style::setMixerTrackLook (theme.trackMixer);
    canvas.trackScoreLook = theme.trackScore;
    style::setPaletteUsesIcons (theme.linkedTogether (ThemeZone::Toolbar, ThemeZone::Palettes));
    style::setAccents (theme.selection, theme.active);
    style::setLockGlow (theme.lockGlow());
    // Ventanas y diálogos (temas, atajos, avisos...): con el color de las paletas, como las ventanas flotantes
    style::setFieldTint (theme.zone (ThemeZone::Fields));   // los campos y las listas, con el suyo
    style::setWindowTint (theme.zone (ThemeZone::Windows)); // las ventanas, con su propio color
    look.applyTint (theme.zone (ThemeZone::Palettes));
    auto* mainWindow = findParentComponentOfClass<juce::DocumentWindow>();
    for (int i = juce::Desktop::getInstance().getNumComponents(); --i >= 0;)
        if (auto* w = dynamic_cast<juce::DocumentWindow*> (juce::Desktop::getInstance().getComponent (i)); w != nullptr && w != mainWindow && w->getProperties()["ventanaConTema"])
        {
            // Con o sin relieve cambia si la ventana es transparente por las esquinas: rehacerla
            const bool wasOpaque = w->isOpaque();
            w->setBackgroundColour (style::windowBackground());
            if (w->isOpaque() != wasOpaque && w->getPeer() != nullptr)
                w->addToDesktop (w->getDesktopWindowStyleFlags());
            w->sendLookAndFeelChange();
            if (auto* tool = dynamic_cast<ToolWindow*> (w))
                tool->refit(); // con otro borde, la ventana se ajusta a lo de dentro
        }
    for (int i = juce::Desktop::getInstance().getNumComponents(); --i >= 0;)
        juce::Desktop::getInstance().getComponent (i)->repaint(); // ventanas flotantes incluidas
    // Cada zona con su LookAndFeel teñido: los fondos se tiñen al dibujar; textos e iconos, no
    for (int i = 0; i < kNumThemeZones; ++i)
        zoneLooks[(size_t) i].applyTint (theme.zones[(size_t) i]);
    auto set = [this] (juce::Component& c, ThemeZone z)
    {
        c.setComponentEffect (nullptr);
        c.setLookAndFeel (&zoneLooks[(size_t) z]);
        c.repaint();
    };
    set (palette, ThemeZone::Palettes);
    set (stepPanel, ThemeZone::Palettes);
    applyMixerTint();
    set (transport, ThemeZone::Toolbar);
    set (phoneBar, ThemeZone::Toolbar);
    set (ruler, ThemeZone::Ruler);
    if (auto* window = findParentComponentOfClass<juce::DocumentWindow>())
        if (auto* bar = window->getMenuBarComponent())
            set (*bar, ThemeZone::Menu);
    // Menús desplegables que no salen de una zona (clic derecho en la partitura...): como el menú
    const auto& menuTint = theme.zone (ThemeZone::Menu);
    look.setColour (juce::PopupMenu::backgroundColourId, menuTint.isNeutral() ? juce::Colours::white : menuTint.apply (juce::Colour (0xfff0f0f0)));
    look.setColour (juce::PopupMenu::textColourId, menuTint.darkBackground() ? juce::Colours::white : juce::Colours::black);
    look.setColour (juce::PopupMenu::highlightedBackgroundColourId, style::selectionColour());

    // Imagen tras la partitura
    if (theme.imageFile != loadedImageName)
    {
        loadedImageName = theme.imageFile;
        loadedImage = {};
        if (theme.imageFile.isNotEmpty())
            loadThemeImage (themeImagesFolder().getChildFile (theme.imageFile), 0, [this, name = theme.imageFile] (const juce::Image& img, bool later)
            {
                if (name != loadedImageName)
                    return;
                loadedImage = img;
                if (! later)
                    return;
                styleCanvas (canvas);
                if (previewView != nullptr)
                    styleCanvas (previewView->scoreCanvas());
            });
    }
    styleCanvas (canvas);
    if (previewView != nullptr)
        styleCanvas (previewView->scoreCanvas()); // la que se escucha sin abrir: con su tema
    repaint();
}

void MainComponent::styleCanvas (ScoreCanvas& c)
{
    c.trackScoreLook = theme.trackScore;
    c.setBackground (theme.paper, loadedImage, theme.imageOpacity, theme.imageMode, theme.imageAlignX, theme.imageAlignY);
    c.setPaperTexture (theme.paperLook());
    c.setScoreColours (theme.staff, theme.notes, theme.text);
    c.setStateColours (theme.selected, theme.hover, theme.sounding); // seleccionado, bajo el ratón y sonando, del tema
    c.colours.markEffect = theme.markColour (false);
    c.colours.markShown = theme.markColour (true);
    c.colours.markEffectWeight = theme.markWeight[0];
    c.colours.markShownWeight = theme.markWeight[1];
    c.colours.play = theme.playhead;
    c.repaint();
    if (&c == &canvas)
        pianoRoll.repaint(); // (pinta con esos mismos datos)
}

void MainComponent::applyMixerTint()
{
    auto* mixLook = &zoneLooks[(size_t) ThemeZone::Mixer];
    for (auto* s : strips)
        s->setLookAndFeel (mixLook);
    master.setLookAndFeel (mixLook);
    mixerContent.repaint();
    master.repaint();
}

namespace
{
/** Ventana de temas, no modal: se puede seguir usando el programa y ver los cambios al momento
    (las paletas flotantes no se esconden, como con los diálogos). */
class ThemeWindow : public style::RoundedWindow<juce::DocumentWindow>
{
public:
    ThemeWindow() : RoundedWindow (txt ("Temas"), style::windowBackground(), juce::DocumentWindow::closeButton) {}
    std::function<void()> onClose;
    void closeButtonPressed() override { if (onClose) onClose(); }
    bool keyPressed (const juce::KeyPress& k) override
    {
        // Esc cierra la ventana (como su botón de cerrar)
        if (k == juce::KeyPress::escapeKey) { closeButtonPressed(); return true; }
        return juce::DocumentWindow::keyPressed (k);
    }

};
} // namespace

//==============================================================================
namespace
{
class LibraryWindow : public style::RoundedWindow<juce::DocumentWindow>
{
public:
    LibraryWindow() : RoundedWindow (txt ("Nube / Social"), style::windowBackground(), juce::DocumentWindow::closeButton) {}
    std::function<void()> onClose;
    void closeButtonPressed() override { if (onClose) onClose(); }
    bool keyPressed (const juce::KeyPress& k) override
    {
        if (k == juce::KeyPress::escapeKey) { closeButtonPressed(); return true; }
        return juce::DocumentWindow::keyPressed (k);
    }
};

} // namespace

/** Para probar con un servidor de mentira: otra dirección en lugar de la de GitHub. */
juce::String libraryTestServer()
{
   #if JUCE_WASM
    char* s = (char*) EM_ASM_PTR ({
        const v = new URLSearchParams (location.search).get ('biblioteca') || '';
        return stringToNewUTF8 (v);
    });
    const auto out = juce::String::fromUTF8 (s);
    free (s);
    return out;
   #else
    return juce::SystemStats::getEnvironmentVariable ("MSRS_BIBLIOTECA", {});
   #endif
}

void MainComponent::showCloudAccount()
{
    showLibrary (false, 1);
    // un poco después: la ventana de la cuenta, encima
    juce::Timer::callAfterDelay (250, [safe = juce::Component::SafePointer<MainComponent> (this)]
    {
        if (safe != nullptr && safe->libraryWindow != nullptr)
            if (auto* d = dynamic_cast<LibraryDialog*> (safe->libraryWindow->getContentComponent()))
                d->connectDialog();
    });
}

OpeningWindow& MainComponent::showOpeningWindow (const juce::String& workName)
{
    if (openingWindow == nullptr)
    {
        openingWindow = std::make_unique<OpeningWindow> (workName);
        openingWindow->setVisible (true);
        openingWindow->enterModalState (true, nullptr, false);
    }
    return *openingWindow;
}

void MainComponent::openStreaming (const library::Entry& e, const juce::String& me, const juce::String& url, const juce::StringPairArray& headers)
{
    if (previewLoad == nullptr) return;
    // La descarga pasa a la ventana pequeña tal como está (cerrar Nube / Social la pararía)
    std::shared_ptr<std::unique_ptr<PreviewStream>> load = std::make_shared<std::unique_ptr<PreviewStream>> (std::move (previewLoad));
    const auto dest = (*load)->file();
    applog::write ("Abrir de la nube: " + e.owner + "/" + e.path + ", bajada al " + juce::String (juce::roundToInt ((*load)->loadedFraction() * 100.0)) + " %");
    endPreview();
    juce::Component::SafePointer<MainComponent> safe (this);
    juce::MessageManager::callAsync ([safe, load, e, me, url, headers, dest]
    {
        if (safe == nullptr) return;
        safe->libraryWindow.reset();
        safe->openingWindow.reset();
        auto& work = safe->showOpeningWindow (e.name().upToLastOccurrenceOf (".", false, false)).work();
        work.onCancel = [safe]
        {
            juce::MessageManager::callAsync ([safe] { if (safe != nullptr) safe->openingWindow.reset(); });
        };
        work.onLoaded = [safe, e, me] (juce::File f)
        {
            juce::MessageManager::callAsync ([safe, e, me, f]
            {
                if (safe == nullptr || safe->openingWindow == nullptr) return; // (cancelada mientras tanto)
                safe->storeCachedWork (e, f);
                safe->pendingOrigin = e; // de dónde viene (para sus versiones)
                safe->pendingOriginMe = me;
                safe->openFromCloud (f);
            });
        };
        work.follow (std::move (*load), [e, url, headers, dest]
        {
            return std::make_unique<PreviewStream> (e, url, headers, juce::String(), 48000.0, dest, 0u);
        });
    });
}

/** Un archivo ya bajado de Nube / Social: un tema, un instrumento o una obra (preguntando antes por lo que haya sin guardar). */
void MainComponent::openFromCloud (const juce::File& f)
{
    endPreview();
    if (f.hasFileExtension (".tema")) { importThemeFile (f); return; } // a la lista de temas, y se pone
    if (library::categoryOfFile (f.getFileName()) == library::Category::Instruments) { openInstrumentFile (f); return; } // para la pista elegida
    if (project.dirty)
        openingWindow.reset(); // la pregunta de guardar, sola
    juce::Component::SafePointer<MainComponent> safe (this);
    maybeSave ([safe, f]
    {
        if (safe == nullptr) return;
        auto open = [safe, f]
        {
            if (safe == nullptr) return;
            const auto origin = safe->pendingOrigin;
            const auto me = safe->pendingOriginMe;
            safe->pendingOrigin = {};
            safe->openFile (f);
            if (origin.path.isNotEmpty() && safe->project.file == f)
            {
                // Abierta de la nube: Guardar la actualiza allí (si es tuya)
                safe->cloudWork = origin;
                safe->cloudWorkMe = me;
                safe->updateTitle();
                // De otro y con su sonido grabado: en modo escucha (suena como en su equipo)
                if (origin.owner != me && safe->project.song.rendered != nullptr)
                {
                    safe->renderFromOthers = true;
                    safe->setListeningMode (true);
                    safe->refreshRenderedSound();
                }
            }
            juce::MessageManager::callAsync ([safe] { if (safe != nullptr) safe->openingWindow.reset(); });
        };
        if (f.hasFileExtension (".session"))
            safe->showOpeningWindow (f.getFileNameWithoutExtension()).work().showOpening (open);
        else
            open();
    });
}

void MainComponent::showLibrary (bool save, int start)
{
    if (libraryWindow != nullptr)
    {
        libraryWindow->toFront (true);
        return;
    }
    LibraryDialog::Host host;
    host.startAt = start;
    host.loadToken = [this] { return settings.getUserSettings()->getValue ("bibliotecaToken"); };
    host.saveToken = [this] (const juce::String& t)
    {
        const bool fresh = t.isNotEmpty() && t != settings.getUserSettings()->getValue ("bibliotecaToken");
        settings.getUserSettings()->setValue ("bibliotecaToken", t);
        writeAccountCopy (t);
        settings.saveIfNeeded();
        saveBrowserStorageNow();
        checkFactoryOwner();
        if (fresh) accountConnected();
    };
    host.factoryOwner = factorythemes::owner;
    host.examples = factorystart::current().examples;
    host.openFactory = [this]
    {
        checkFactoryOwner();
        juce::MessageManager::callAsync ([safe = juce::Component::SafePointer<MainComponent> (this)] { if (safe != nullptr) safe->showConfig ("fabrica"); });
    };
    host.open = [this] (const juce::File& f)
    {
        juce::Component::SafePointer<MainComponent> safe (this);
        juce::MessageManager::callAsync ([safe, f] { if (safe != nullptr) safe->openFromCloud (f); });
    };
    host.openStreaming = [this] (const library::Entry& e, const juce::String& me, const juce::String& url, const juce::StringPairArray& h)
    {
        openStreaming (e, me, url, h);
    };
    host.withSoundDefault = settings.getUserSettings()->getBoolValue ("publicarConSonido", true);
    // Los SF2 que en otro equipo pueden no estar: si van dentro (lo mismo que Archivo > Sonidos dentro del archivo)
    if (const auto [names, bytes] = outsideSoundFonts(); ! names.isEmpty())
    {
        host.soundFonts = names.joinIntoString (", ");
        host.soundFontsSize = soundFontsSize (bytes);
        host.carryDefault = project.song.carrySounds < 0 ? 1 : project.song.carrySounds;
    }
    host.prepareSession = [this] (bool withSound, int carry, std::function<void()> go)
    {
        if (carry >= 0 && project.song.carrySounds != carry)
        {
            project.song.carrySounds = carry;
            project.dirty = true;
        }
        settings.getUserSettings()->setValue ("publicarConSonido", withSound);
        if (project.song.keepRendered != withSound)
        {
            project.song.keepRendered = withSound; // y desde ahora, al guardar, también
            project.dirty = true;
        }
        juce::Component::SafePointer<MainComponent> safe (this);
        const auto r = project.song.rendered;
        auto ask = [this] (const juce::String& title, const juce::String& message, const juce::String& yes, std::function<void()> then)
        {
            const auto options = juce::MessageBoxOptions()
                .withIconType (juce::MessageBoxIconType::QuestionIcon)
                .withTitle (title)
                .withMessage (message)
                .withButton (yes)
                .withButton (txt ("Cancelar"))
                .withAssociatedComponent (this);
            juce::AlertWindow::showAsync (options, [then] (int answer) { if (answer == 1) then(); });
        };
        // Grabarlo aquí: el sonido nuevo cierra el candado (quien genera el audio lo cierra)
        auto recordHere = [safe, go]
        {
            if (safe == nullptr) return;
            safe->recordSoundThen ([safe, go] (bool ok)
            {
                if (safe == nullptr) return;
                if (ok) { safe->setListeningMode (true); safe->refreshRenderedSound(); }
                go(); // (aunque no se haya podido grabar: se publica igual)
            });
        };
        if (! withSound)
        {
            if (r == nullptr) { go(); return; }
            ask (txt ("Publicar sin su sonido grabado"),
                 txt ("La obra lleva su sonido grabado, pero «Con su sonido grabado» está desmarcado: se publicará sin él, y quien "
                      "la abra la oirá con los instrumentos de su equipo.\n\n¿Publicarla sin su sonido?"),
                 txt ("Publicar sin sonido"), go);
            return;
        }
        if (r == nullptr) { recordHere(); return; }
        // Candado cerrado: el audio que trae, tal cual
        if (listeningMode && renderMatchesNow()) { go(); return; }
        // Candado abierto: se graba de nuevo aquí (con los instrumentos y efectos de este equipo)
        const bool unchanged = renderMatchesNow();
        const auto missing = missingForRecording();
        ask (txt ("Publicar con el candado abierto"),
             txt ("Con el candado abierto, el sonido se graba de nuevo en este equipo, con sus instrumentos y efectos, y sustituye "
                  "al que trae la obra") + (r->external ? txt (" (una grabación de fuera)") : juce::String()) + txt (".")
             + (unchanged ? txt ("\n\nNo has cambiado nada de lo grabado: si prefieres publicar el que trae, cierra antes el candado.")
                          : txt ("\n\nHas cambiado cosas de lo grabado: el que trae ya no corresponde."))
             + (missing.isEmpty() ? juce::String()
                                  : txt ("\n\nEn este equipo faltan instrumentos o efectos de: ") + missing.joinIntoString (", ")
                                        + txt (". Esas pistas sonarán con un sustituto."))
             + txt ("\n\n¿Grabarlo aquí y publicar?"),
             txt ("Grabar aquí y publicar"), recordHere);
    };
    host.initialCategory = libraryFormat == 2 ? library::Category::Themes : libraryFormat == 3 ? library::Category::Instruments : library::Category::Music;
    host.exportCurrent = [this] (int kind, juce::MemoryBlock& out, juce::String& ext, juce::String& why)
    {
        if (kind == 2)
        {
            // El tema que se ve ahora, con su imagen dentro
            const auto json = juce::JSON::toString (theme.toVar (true, themeImagesFolder()), true);
            out.replaceAll (json.toRawUTF8(), json.getNumBytesAsUTF8());
            ext = ".tema";
            return true;
        }
        if (kind == 3)
        {
            // El instrumento de la pista elegida: de muestras (con sus sonidos) o un sonido FM
            const int ti = project.currentTrack;
            if (ti < 0 || ti >= (int) project.song.tracks.size())
                return false;
            auto* p = engine.getProcessor (project.song.tracks[(size_t) ti].id);
            if (auto* sampler = dynamic_cast<Sampler*> (p))
            {
                out = sampler->getInstrument()->toMemory();
                ext = ".muestras";
                return true;
            }
            if (auto* synth = dynamic_cast<BasicSynth*> (p); synth != nullptr && ! synth->isGeneralMidi())
            {
                const auto json = synth->getPatch().toJson();
                out.replaceAll (json.toRawUTF8(), json.getNumBytesAsUTF8());
                ext = ".sonidofm";
                return true;
            }
            if (auto* fm6 = dynamic_cast<Dx7Synth*> (p))
            {
                const auto bytes = fm6->getVoice().toSysex();
                out.replaceAll (bytes.data(), bytes.size());
                ext = ".syx";
                return true;
            }
            if (auto* additive = dynamic_cast<AdditiveSynth*> (p))
            {
                const auto json = additive->getPatch().toJson();
                out.replaceAll (json.toRawUTF8(), json.getNumBytesAsUTF8());
                ext = ".aditivo";
                return true;
            }
            why = txt ("La pista ") + juce::String (ti + 1) + txt (" no tiene un instrumento de muestras ni un sonido FM: eso es lo que se puede compartir.");
            return false;
        }
        ext = kind == 0 ? ".mid" : ".session";
        const bool midi = kind == 0;
        const auto tmp = juce::File::createTempFile (midi ? ".mid" : ".session");
        juce::String error;
        bool ok;
        if (midi)
            ok = io::exportMidi (project.song, tmp, error);
        else
        {
            Song copy = project.song;
            storeSongForSaving (copy);
            copy.themeJson = juce::JSON::toString (themeToKeep().toVar (true, themeImagesFolder()), true);
            copy.layoutJson = juce::JSON::toString (captureLayout(), true);
            const auto carried = packSounds (copy);
            ok = io::saveProject (copy, tmp, error, &carried);
        }
        ok = ok && tmp.loadFileAsData (out);
        tmp.deleteFile();
        return ok;
    };
    host.suggestedName = [this] (library::Category c)
    {
        if (c == library::Category::Themes) return theme.name.isNotEmpty() ? theme.name : juce::String (txt ("Mi tema"));
        if (c == library::Category::Instruments)
        {
            const int ti = project.currentTrack;
            return ti >= 0 && ti < (int) project.song.tracks.size() ? instrumentLabel (ti) : juce::String (txt ("Instrumento"));
        }
        if (project.file.getFullPathName().isNotEmpty()) return project.file.getFileNameWithoutExtension();
        if (importedFrom.getFullPathName().isNotEmpty()) return importedFrom.getFileNameWithoutExtension();
        return juce::String (txt ("Sin título"));
    };
    host.tempFolder = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("msrs-biblioteca");
    host.close = [this] { endPreview(); previewLoad.reset(); juce::MessageManager::callAsync ([this] { libraryWindow.reset(); }); };
    host.previewTheme = [this] (const juce::File& f) { previewThemeFile (f); };
    host.previewPlay = [this] (const juce::File& f, juce::String& why) { return previewPlayFile (f, why); };
    host.previewSounding = [this] { return previewStillSounding(); };
    host.endPreview = [this] { endPreview(); };
    host.previewPrepare = [this] (const library::Entry& e, const juce::String& url, const juce::StringPairArray& h, const juce::String& tail)
    {
        previewPrepareEntry (e, url, h, tail);
    };
    host.previewListen = [this] (const library::Entry& e, juce::String& state) { return previewListenEntry (e, state); };
    host.previewInfo = [this] { return previewInfo(); };
    host.previewReady = [this] (const library::Entry& e)
    {
        return previewLoad != nullptr && previewLoad->entry.owner == e.owner && previewLoad->entry.path == e.path
               && previewLoad->entry.sha == e.sha
               && (previewLoad->failed() || previewLoad->canPlayFrom (0.0)); // (si falló, se puede pulsar: dice por qué)
    };
    host.previewFile = [this] (const library::Entry& e)
    {
        return previewLoad != nullptr && previewLoad->complete() && previewLoad->entry.owner == e.owner && previewLoad->entry.path == e.path
                   && previewLoad->entry.sha == e.sha ? previewLoad->file() : juce::File();
    };
    host.openedEntry = [this] (const library::Entry& e, const juce::String& me) { pendingOrigin = e; pendingOriginMe = me; };
    host.cachedFile = [this] (const library::Entry& e) { return cachedWork (e); };
    host.cacheStore = [this] (const library::Entry& e, const juce::File& f) { storeCachedWork (e, f); };
    host.publishInBackground = [this] (const juce::String& owner, const juce::String& path, const juce::MemoryBlock& data, const juce::String& sha)
    {
        publishInBackground (owner, path, data, sha);
    };

    auto* dialog = new LibraryDialog (save ? LibraryDialog::Mode::Save : LibraryDialog::Mode::Open, std::move (host));
    if (const auto server = libraryTestServer(); server.isNotEmpty())
    {
        dialog->client().api = server + "/api";
        dialog->client().raw = server + "/raw";
        dialog->client().avatars = server + "/avatars";
    }
    const auto area = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay()->userArea;
    dialog->setSize (juce::jmin (960, area.getWidth() - 40), juce::jmin (560, area.getHeight() - 60));
    auto window = std::make_unique<LibraryWindow>();
    window->onClose = [this] { endPreview(); previewLoad.reset(); juce::MessageManager::callAsync ([this] { libraryWindow.reset(); }); };
    window->setUsingNativeTitleBar (false); // barra propia, con el tema
    window->setContentOwned (dialog, true);
    libraryDialog = dialog;
    window->setResizable (true, false);
    window->setResizeLimits (720, 420, 2000, 1400);
    window->setCentrePosition (area.getCentre());
    style::floatAbove (*window); // (antes de mostrarla: en Linux, el gestor de ventanas lo mira al mostrarla)
    window->setVisible (true);
    window->enterModalState (true, nullptr, false);
    libraryWindow = std::move (window);
    dialog->start();
}

//==============================================================================
namespace
{
class PlainWindow : public style::RoundedWindow<juce::DocumentWindow>
{
public:
    explicit PlainWindow (const juce::String& name)
        : RoundedWindow (name, style::windowBackground(), juce::DocumentWindow::closeButton) {}
    std::function<void()> onClose;
    void closeButtonPressed() override { if (onClose) onClose(); }
    bool keyPressed (const juce::KeyPress& k) override
    {
        if (k == juce::KeyPress::escapeKey) { closeButtonPressed(); return true; }
        return juce::DocumentWindow::keyPressed (k);
    }
};

/** Para probar con un servidor de mensajes propio. */
juce::String liveTestServer (bool web)
{
   #if JUCE_WASM
    juce::ignoreUnused (web);
    char* s = (char*) EM_ASM_PTR ({
        const v = new URLSearchParams (location.search).get ('directo') || '';
        return stringToNewUTF8 (v);
    });
    const auto out = juce::String::fromUTF8 (s);
    free (s);
    return out;
   #else
    return web ? juce::String() : juce::SystemStats::getEnvironmentVariable ("MSRS_DIRECTO", {});
   #endif
}
} // namespace

void MainComponent::setupLive()
{
    auto* props = settings.getUserSettings();
    auto id = props->getValue ("directoId");
    if (id.length() < 8)
    {
        id = juce::String::toHexString (juce::Random::getSystemRandom().nextInt64()).paddedLeft ('0', 16).substring (0, 12);
        props->setValue ("directoId", id);
    }
    auto name = props->getValue ("directoNombre");
    if (name.isEmpty())
    {
        name = juce::SystemStats::getLogonName();
        if (name.isEmpty() || name == "web_user") name = txt ("Usuario ") + id.substring (0, 4).toUpperCase();
    }
   #if JUCE_WASM
    live.setServer ({}, liveTestServer (true));
   #else
    live.setServer (liveTestServer (false), {});
   #endif
    live.setIdentity (id, name);
    live.onPeopleChanged = [this]
    {
        if (liveDialog != nullptr) liveDialog->peopleChanged();
        for (auto& [who, view] : watchViews)
            view->setPresent (live.people().find (who) != live.people().end());
        refreshWatchSessions();
    };
    live.onArrived = [this] (const net::Live::Person& p)
    {
        if (p.account.isNotEmpty() && p.account == live.myAccount)
            return; // eres tú en otro aparato: sin aviso
        if (! settings.getUserSettings()->getBoolValue ("directoAvisos", false)) return;
        const auto id = p.id;
        // Ya emitía desde otro equipo: no es que haya empezado, es que también está en este
        if (live.sessionsOf (p.account, p.name).size() > 1)
        {
            toast.show (p.name + txt (": también desde ") + (p.device.isNotEmpty() ? p.device : txt ("otro equipo")),
                        txt ("Mirar"), [this, id] { watchUser (id); });
            return;
        }
        toast.show (p.name + txt (" ha empezado a compartir") + (p.title.isNotEmpty() ? txt (" «") + p.title + txt ("»") : juce::String()),
                    txt ("Mirar"), [this, id] { watchUser (id); });
    };
    // Para conectar directamente (WebRTC): lo que llega a quien mira o a quien comparte
    live.onSignal = [this] (const juce::String& from, const juce::var& m)
    {
        const auto t = m.getProperty ("t", {}).toString();
       #if JUCE_WASM
        // En la web lo hace el navegador: «oferta» es para quien mira; «hola» y «respuesta», para
        // quien emite; «adios» y «candidato», para los dos (cada uno mira si es de los suyos)
        {
            const auto json = juce::JSON::toString (m, true);
            if (t == "oferta" || t == "adios" || t == "candidato")
                EM_ASM ({ if (window.msrsVisor) window.msrsVisor.senal (UTF8ToString ($0), UTF8ToString ($1)); },
                        from.toRawUTF8(), json.toRawUTF8());
            if (t != "oferta")
                EM_ASM ({ if (window.msrsEmisor) window.msrsEmisor.senal (UTF8ToString ($0), UTF8ToString ($1)); },
                        from.toRawUTF8(), json.toRawUTF8());
        }
       #else
        // «oferta»: para quien mira; «hola» y «respuesta»: para quien comparte; «adios» y
        // «candidato»: a quien corresponda (al que miro, o al que me mira)
        if (t == "oferta" || t == "adios" || t == "candidato")
            if (auto it = watchViews.find (from); it != watchViews.end())
                it->second->signal (m);
        if (t != "oferta" && screenSender != nullptr)
            screenSender->signal (from, m);
       #endif
    };
    live.onWatchersChanged = [this] { liveBadge.setWatchers ((int) live.watchers().size()); };
    addAndMakeVisible (liveBadge); // siempre: ojo gris sin emitir, aviso rojo emitiendo
    addChildComponent (lockBadge); // solo en las obras con su sonido grabado
    lockBadge.onClick = [this] { toggleListenLock(); };
    lockBadge.onHover = [this] (bool over)
    {
        lockHovered = over;
        lockHoverSince = juce::Time::getMillisecondCounter();
        lockSheenFrames = over ? std::make_unique<juce::VBlankAttachment> (this, [this] { updateLockSheen(); }) : nullptr;
        updateLockSheen();
    };
    liveBadge.onClick = [this] { showWatchersMenu(); };
    addChildComponent (toast);
    addChildComponent (shareNotice);
    addChildComponent (soundNotice);
    addChildComponent (workNotice);
    Working::show() = [this] (const juce::String& text)
    {
        if (text.isEmpty()) { if (! engine.isLoadingPlugins()) workNotice.hide(); return; }
        placeNotices();
        workNotice.setProgress (-1.0);
        workNotice.show (text, {}, nullptr, true);
        if (auto* peer = getPeer()) peer->performAnyPendingRepaintsNow(); // (ya: lo que viene ahora no deja dibujar)
    };
    setupMidiTray();
    juce::MessageManager::callAsync ([safe = juce::Component::SafePointer<MainComponent> (this)] { if (safe != nullptr) safe->tellRefusedMidi(); });
    // Con los avisos activados, se escucha desde el principio (no publica nada)
    if (props->getBoolValue ("directoAvisos", false))
        live.setListening (true);
    // Si la última vez se cerró compartiendo, se sigue compartiendo, y se avisa al empezar
    if (props->getBoolValue ("directoCompartiendo", false))
        juce::MessageManager::callAsync ([this]
        {
            setLiveSharing (true);
            toast.show (txt ("Estás EN DIRECTO: quien te mire ve la ventana del programa y oye lo que suena"),
                        txt ("Dejar de compartir"), [this] { setLiveSharing (false); });
        });
}

juce::String MainComponent::liveTitle() const
{
    if (project.file.getFullPathName().isNotEmpty()) return project.file.getFileNameWithoutExtension();
    if (importedFrom.getFullPathName().isNotEmpty()) return importedFrom.getFileNameWithoutExtension();
    return {};
}

#if JUCE_WASM
void webLiveOwnerSet (MainComponent*);
#endif

void MainComponent::setLiveSharing (bool on)
{
   #if JUCE_WASM
    // En la web emite el navegador (juce-web.js, msrsEmisor): la página, el puntero y el sonido
    webLiveOwnerSet (this);
    EM_ASM ({ if (window.msrsEmisor) window.msrsEmisor.activar ($0); }, on ? 1 : 0);
   #endif
    if (screenSender == nullptr)
        if (auto* top = getTopLevelComponent())
            screenSender = std::make_unique<net::ScreenSender> (live, *top);
    if (screenSender != nullptr)
        screenSender->setActive (on);
    if (on && settings.getUserSettings()->getValue ("directoNombre").trim().isEmpty())
    {
        // Sin nombre todavía: el de la cuenta o, si no hay, uno corto (se cambia en «Ver en directo a otros»)
        auto name = settingsSync != nullptr ? settingsSync->account() : juce::String();
        if (name.isEmpty()) name = txt ("Usuario ") + live.myId().substring (0, 4).toUpperCase();
        settings.getUserSettings()->setValue ("directoNombre", name);
        live.setIdentity (settings.getUserSettings()->getValue ("directoId"), name);
    }
    live.setSharing (on);
    settings.getUserSettings()->setValue ("directoCompartiendo", on); // se recuerda al volver a abrir
    liveBadge.setLive (on);
    liveBadge.setWatchers ((int) live.watchers().size());
    lastGestureSent.clear();
    livePlayingSent = false;
    resized();
    if (on)
    {
        live.setIdentity (settings.getUserSettings()->getValue ("directoId"),
                          settings.getUserSettings()->getValue ("directoNombre", live.myId()));
        sendLiveScore();
        statusNotice = txt ("Compartiendo en directo: quien te mire ve la ventana del programa y oye lo que suena");
    }
    else
        statusNotice = txt ("Has dejado de compartir en directo");
    statusNoticeUntil = juce::Time::getMillisecondCounter() + 8000;
    updateStatus();
    menuItemsChanged();
}

void MainComponent::sendLiveScore()
{
    // La obra ya no viaja (se ve la pantalla): solo su título, para la lista
    liveScoreDue = false;
    live.setTitle (liveTitle());
}

//==============================================================================
void MainComponent::sendLiveGestureAndPlayback()
{
    // El puntero y lo que suena van con la pantalla (ScreenSender): aquí ya no hay nada que mandar
}

void MainComponent::showWatchersMenu()
{
    // Para saber quién hay conectado hay que estar a la escucha: se conecta y, un momento después,
    // sale el menú (al cerrarlo, si no hacía falta para otra cosa, se suelta)
    const bool wasListening = live.isListening();
    if (! wasListening && ! live.isSharing())
        live.setListening (true);
    juce::Component::SafePointer<MainComponent> safe (this);
    juce::Timer::callAfterDelay (live.isConnected() ? 0 : 900, [safe, wasListening]
    {
        if (safe == nullptr) return;
        auto& live = safe->live;
        juce::PopupMenu m;
        // Los títulos de cada apartado: letra normal, apagada (no se pueden pulsar), entre separadores
        auto heading = [&m] (const juce::String& text)
        {
            m.addSeparator();
            m.addItem (juce::PopupMenu::Item (text).setEnabled (false));
        };
        m.addItem (1, txt ("Emitir en directo desde este aparato"), true, live.isSharing());
        if (live.isSharing())
        {
            heading (live.watchers().empty() ? txt ("Nadie te está mirando ahora") : txt ("Te están mirando:"));
            for (auto& [id, p] : live.watchers())
                m.addItem (juce::PopupMenu::Item ("    " + p.name).setEnabled (false));
        }
        // Tus otros aparatos (la misma cuenta) y los demás que emiten: pulsar = mirar. Quien emite
        // desde varios equipos sale una vez, con «elegir automáticamente» y cada equipo
        std::vector<juce::String> ids;
        std::vector<std::pair<int, juce::String>> mine;
        std::map<juce::String, std::vector<net::Live::Person>> groups;
        const auto myName = safe->settings.getUserSettings()->getValue ("directoNombre");
        for (auto& [id, p] : live.people())
        {
            if (id == live.myId() || ! p.sharing) continue;
            // Tuyo: la misma cuenta; o, si alguno de los dos no la dice (la web sin conectar, una
            // versión anterior), el mismo nombre que tu cuenta o que tu nombre aquí
            const bool me = (p.account.isNotEmpty() && p.account == live.myAccount)
                         || (p.name.isNotEmpty() && (p.name == live.myAccount || p.name == myName));
            if (me)
            {
                ids.push_back (id);
                mine.push_back ({ 100 + (int) ids.size() - 1, p.device.isNotEmpty() ? p.device : txt ("otro aparato") });
            }
            else
                groups[p.account.isNotEmpty() ? "a:" + p.account : "n:" + p.name + (p.name.isEmpty() ? id : juce::String())].push_back (p);
        }
        if (! mine.empty())
        {
            heading (txt ("Ya estás emitiendo desde (pulsa para mirar):"));
            for (auto& [id, label] : mine) m.addItem (id, label);
        }
        // (los ids del 10000 en adelante: un equipo elegido a mano, que quita lo automático)
        std::vector<juce::String> picked;
        if (! groups.empty())
        {
            heading (txt ("Otros que emiten ahora (pulsa para mirar):"));
            std::vector<std::vector<net::Live::Person>> sorted;
            for (auto& [key, g] : groups)
            {
                std::stable_sort (g.begin(), g.end(), [] (const auto& a, const auto& b)
                {
                    return juce::jmax (a.active, a.since) > juce::jmax (b.active, b.since);
                });
                sorted.push_back (g);
            }
            std::sort (sorted.begin(), sorted.end(), [] (const auto& a, const auto& b) { return a[0].name.compareNatural (b[0].name) < 0; });
            const bool autoPick = safe->followSessions();
            // Primero quien emite desde un solo sitio; después, cada uno de los que emiten desde
            // varios con su apartado: elegir automáticamente, o uno de sus equipos
            for (auto& g : sorted)
            {
                if (g.size() != 1) continue;
                const auto& p = g[0];
                ids.push_back (p.id);
                m.addItem (100 + (int) ids.size() - 1, (p.name.isNotEmpty() ? p.name : txt ("(sin nombre)"))
                                                     + (p.title.isNotEmpty() ? juce::String (" - ") + p.title : juce::String())
                                                     + (p.device.isNotEmpty() ? txt (" (desde ") + p.device + ")" : juce::String()));
            }
            for (auto& g : sorted)
            {
                if (g.size() == 1) continue;
                const auto& p = g[0];
                heading ((p.name.isNotEmpty() ? p.name : txt ("(sin nombre)")) + txt (", desde ") + juce::String ((int) g.size()) + txt (" equipos:"));
                // (pulsarlo pone lo automático: el que ha usado lo último, y salta solo de uno a otro)
                ids.push_back (p.id);
                m.addItem (juce::PopupMenu::Item (txt ("Elegir automáticamente (el que esté usando)"))
                               .setID (20000 + (int) ids.size() - 1).setTicked (autoPick));
                for (auto& d : g)
                {
                    picked.push_back (d.id);
                    m.addItem (10000 + (int) picked.size() - 1, (d.device.isNotEmpty() ? d.device : txt ("(equipo sin nombre)"))
                                                                  + (d.title.isNotEmpty() ? juce::String (" - ") + d.title : juce::String()));
                }
            }
        }
        else
            heading (live.isSharing() || ! mine.empty() ? txt ("Solo estás emitiendo tú") : txt ("Nadie emite ahora"));
        m.addSeparator();
        m.addItem (2, txt ("Nombre, avisos y más..."));
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&safe->liveBadge), [safe, ids, picked, wasListening] (int r)
        {
            if (safe == nullptr) return;
            if (r == 1) safe->setLiveSharing (! safe->live.isSharing());
            else if (r == 2) safe->showLiveWindow();
            else if (r >= 20000 && r - 20000 < (int) ids.size())
            {
                safe->setFollowSessions (true);
                safe->watchUser (ids[(size_t) (r - 20000)]);
            }
            else if (r >= 10000 && r - 10000 < (int) picked.size())
            {
                safe->setFollowSessions (false); // elegido a mano: ese, sin saltar solo a otro
                safe->watchUser (picked[(size_t) (r - 10000)]);
            }
            else if (r >= 100 && r - 100 < (int) ids.size()) safe->watchUser (ids[(size_t) (r - 100)]);
            else if (! wasListening && safe->liveDialog == nullptr && safe->watchViews.empty()
                     && ! safe->settings.getUserSettings()->getBoolValue ("directoAvisos", false))
                safe->live.setListening (false);
        });
    });
}

Song MainComponent::guestSong (const Song& s)
{
    // Sus pistas con otros números: el motor tiene a la vez las mías (con sus plugins) y las suyas
    Song g = s;
    for (auto& t : g.tracks)
        t.id |= guestTrackFlag;
    return g;
}

Song MainComponent::guestSequence (const Song& g) const
{
    // Lo que suena: lo de la otra obra. Mis pistas siguen en el motor (con sus instrumentos, para
    // volver enseguida), pero sin notas ni solo: si no, sonaban a la vez, con la posición de la otra
    Song seq = g;
    for (auto t : project.song.tracks)
    {
        t.notes.clear();
        t.events.clear();
        t.marks.clear();
        t.solo = false;
        t.mute = true;
        seq.tracks.push_back (std::move (t));
    }
    return seq;
}

void MainComponent::loadGuestInstruments (const Song& guest)
{
    // Los mismos sonidos que oye quien comparte: su sintetizador interno con sus ajustes y, si aquí
    // están instalados, sus plugins y efectos (si no, el General MIDI interno con su programa)
    if (guest.carried != nullptr && guest.carried != guestCarried)
    {
        soundfonts::keepFrom (*guest.carried);
        guestCarried = guest.carried;
    }
    for (auto& t : guest.tracks)
    {
        const auto key = t.pluginXml + "|" + t.synthPatch + "|" + juce::String (t.program) + "|" + juce::String ((int) t.pluginState.getSize());
        if (guestInstrumentKeys[t.id] == key)
            continue; // ya está como debe
        guestInstrumentKeys[t.id] = key;
        if (t.pluginXml.isEmpty())
        {
            if (auto* synth = dynamic_cast<BasicSynth*> (engine.getProcessor (t.id)))
            {
                if (t.synthPatch.isNotEmpty())
                    synth->setPatch (SynthPatch::fromJson (t.synthPatch));
                synth->setGmProgram (juce::jmax (0, t.program));
            }
        }
        else
        {
            juce::PluginDescription desc;
            if (auto xml = juce::parseXML (t.pluginXml); xml != nullptr && desc.loadFromXml (*xml) && ! skipPluginNames.contains (desc.name))
                engine.loadPlugin (t.id, desc, t.pluginState, [] (const juce::String&) {});
        }
        for (auto& fx : t.inserts)
        {
            juce::PluginDescription fxDesc;
            if (auto fxXml = juce::parseXML (fx.pluginXml); fxXml != nullptr && fxDesc.loadFromXml (*fxXml) && ! skipPluginNames.contains (fxDesc.name))
                engine.loadInsert (t.id, fx.slot, fxDesc, fx.state, fx.bypass, [] (const juce::String&) {});
        }
    }
}

bool MainComponent::startGuestPlayback (const Song& s, double tick, std::shared_ptr<const AudioEngine::RenderPlayback> render)
{
    if ((engine.isPlaying() && ! guestPlaying) || recording)
        return false; // suena lo mío: no se pisa
    const auto g = guestSong (s);
    Song both = project.song;
    for (auto& t : g.tracks)
        both.tracks.push_back (t);
    if (! guestPlaying)
        guestSavedTempoScale = engine.getTempoScale();
    engine.syncTracks (both);
    // Sus instrumentos, solo los de las pistas que no cubre su sonido grabado (cargar un Pianoteq que no
    // va a sonar tardaba segundos y hacía parecer que no reaccionaba)
    if (render != nullptr && render->source != nullptr)
    {
        Song needed = g;
        const auto& covered = render->source->tracks;
        needed.tracks.erase (std::remove_if (needed.tracks.begin(), needed.tracks.end(), [&covered] (const Track& t)
                                 { return std::find (covered.begin(), covered.end(), t.id) != covered.end(); }),
                             needed.tracks.end());
        loadGuestInstruments (needed);
    }
    else
        loadGuestInstruments (g);
    engine.updateSequence (guestSequence (g));
    // Lo grabado de la obra abierta no suena encima de la otra (iba con la posición del motor, que
    // ahora es la de la otra); suena lo grabado de la otra, si lo lleva. Al parar, vuelve lo de antes.
    if (render == nullptr && renderInEngine != nullptr)
        applog::write ("Sonido grabado de la obra abierta: calla mientras suena otra");
    engine.setRenderPlayback (render);
    renderInEngine.reset();
    engine.setLoop (0, 0);
    engine.setTempoScale (1.0);
    engine.play (juce::jmax (0, (int) tick));
    guestPlaying = true;
    return true;
}

void MainComponent::updateGuestSequence (const Song& s)
{
    if (! guestPlaying)
        return;
    const auto g = guestSong (s);
    Song both = project.song;
    for (auto& t : g.tracks)
        both.tracks.push_back (t);
    engine.syncTracks (both);
    loadGuestInstruments (g);
    engine.updateSequence (guestSequence (g));
}

void MainComponent::stopGuestPlayback()
{
    if (! guestPlaying)
        return;
    guestPlaying = false;
    guestInstrumentKeys.clear(); // sus pistas salen del motor: la próxima vez se cargan de nuevo
    engine.stop();
    engine.setRenderPlayback (nullptr);
    engine.setTempoScale (guestSavedTempoScale);
    engine.syncTracks (project.song);
    engine.updateSequence (project.song);
    refreshRenderedSound(); // lo grabado de la obra abierta, otra vez en su sitio
}

void MainComponent::showLiveWindow()
{
    if (liveWindow != nullptr)
    {
        liveWindow->toFront (true);
        return;
    }
    LiveDialog::Host host;
    host.name = [this] { return settings.getUserSettings()->getValue ("directoNombre", juce::String()); };
    host.setName = [this] (const juce::String& n)
    {
        settings.getUserSettings()->setValue ("directoNombre", n);
        live.setIdentity (live.myId(), n);
    };
    host.notify = [this] { return settings.getUserSettings()->getBoolValue ("directoAvisos", false); };
    host.setNotify = [this] (bool on) { settings.getUserSettings()->setValue ("directoAvisos", on); };
    host.setSharing = [this] (bool on) { setLiveSharing (on); };
    host.watch = [this] (const juce::String& id)
    {
        // Mirar: esta ventana se cierra (bloquea a las demás) y se abre la de mirar
        juce::Component::SafePointer<MainComponent> safe (this);
        juce::MessageManager::callAsync ([safe, id]
        {
            if (safe == nullptr) return;
            safe->liveDialog = nullptr;
            safe->liveWindow.reset();
            safe->watchUser (id); // sigue conectado mientras se mira (al cerrar lo de mirar, se suelta)
        });
    };
    host.autoPick = [this] { return followSessions(); };
    host.setAutoPick = [this] (bool on) { setFollowSessions (on); };
    host.account = [this] { return settingsSync != nullptr ? settingsSync->account() : juce::String(); };
    host.openAccount = [this]
    {
        showLibrary (false);
        // un poco después: la ventana de cuenta encima de la de Social ya abierta
        juce::Timer::callAfterDelay (250, [safe = juce::Component::SafePointer<MainComponent> (this)]
        {
            if (safe != nullptr && safe->libraryWindow != nullptr)
                if (auto* d = dynamic_cast<LibraryDialog*> (safe->libraryWindow->getContentComponent()))
                    d->connectDialog();
        });
    };
    host.openMusic = [this] { showLibrary (false); };
    host.publishMusic = [this] { showLibrary (true); };
    host.syncSettings = [this] { showConfig ("sincronizar"); };
    if (host.name().isEmpty() && host.account().isNotEmpty())
        host.setName (host.account()); // tu nombre de GitHub, para empezar
    if (host.name().isEmpty())
        host.setName (live.myId().isNotEmpty() ? txt ("Usuario ") + live.myId().substring (0, 4).toUpperCase() : juce::String());
    live.setListening (true);
    auto* dialog = new LiveDialog (live, std::move (host));
    liveDialog = dialog;
    dialog->setSize (560, 520);
    auto window = std::make_unique<PlainWindow> (txt ("En directo"));
    window->onClose = [this]
    {
        liveDialog = nullptr;
        // Sin avisos, deja de escuchar al cerrar
        if (! settings.getUserSettings()->getBoolValue ("directoAvisos", false))
            live.setListening (false);
        juce::MessageManager::callAsync ([this] { liveWindow.reset(); });
    };
    window->setUsingNativeTitleBar (false); // barra propia, con el tema
    window->setContentOwned (dialog, true);
    window->setResizable (true, false);
    window->setResizeLimits (420, 360, 1200, 1400);
    window->centreAroundComponent (this, dialog->getWidth(), dialog->getHeight());
    window->setVisible (true);
    // Como las demás ventanas de diálogo: mientras está abierta, la principal (menús, barra) espera
    window->enterModalState (true, nullptr, false);
    liveWindow = std::move (window);
}

#if JUCE_WASM
// La web mira con el navegador (juce-web.js, msrsVisor): lo que manda para conectar sale por el
// directo de aquí, y al cerrar se deja de mirar
namespace { juce::Component::SafePointer<MainComponent> webLiveOwner; }
void webLiveOwnerSet (MainComponent* m) { webLiveOwner = m; }
extern "C" EMSCRIPTEN_KEEPALIVE void scoresession_streamCapture (int on) { streamaudio::setCapturing (on != 0); }
extern "C" EMSCRIPTEN_KEEPALIVE int scoresession_streamRead (juce::int16* dest, int maxFrames)
{
    // Trozos de 20 ms enteros (480 muestras), para que quien mira los reciba regulares
    static juce::int16 hold[480 * 2];
    static int held = 0;
    held += streamaudio::readCaptured (hold + held * 2, 480 - held);
    if (held < 480 || maxFrames < 480) return 0;
    std::copy (hold, hold + 480 * 2, dest);
    held = 0;
    return 480;
}
void MainComponent::webSignal (const juce::String& to, const juce::String& json)
{
    live.sendSignal (to, juce::JSON::parse (json));
}
void MainComponent::webWatchClosed (const juce::String& id)
{
    live.unwatch (id);
    watchedWho.erase (id);
    if (id != webWatchingId)
        return; // (era la de antes de saltar a otra sesión suya: se sigue mirando)
    webWatchingId = {};
    if (liveDialog == nullptr && ! settings.getUserSettings()->getBoolValue ("directoAvisos", false))
        live.setListening (false);
}
extern "C" EMSCRIPTEN_KEEPALIVE void scoresession_watchChoose (const char* id)
{
    if (auto* m = webLiveOwner.getComponent()) m->webChooseSession (juce::String::fromUTF8 (id));
}
extern "C" EMSCRIPTEN_KEEPALIVE void scoresession_watchFollow (int on)
{
    if (auto* m = webLiveOwner.getComponent()) m->setFollowSessions (on != 0);
}
extern "C" EMSCRIPTEN_KEEPALIVE void scoresession_liveSignal (const char* to, const char* json)
{
    if (auto* m = webLiveOwner.getComponent()) m->webSignal (juce::String::fromUTF8 (to), juce::String::fromUTF8 (json));
}
extern "C" EMSCRIPTEN_KEEPALIVE void scoresession_watchClosed (const char* id)
{
    if (auto* m = webLiveOwner.getComponent()) m->webWatchClosed (juce::String::fromUTF8 (id));
}
#endif

bool MainComponent::followSessions()
{
    return settings.getUserSettings()->getBoolValue ("directoSeguir", true);
}

void MainComponent::setFollowSessions (bool on)
{
    settings.getUserSettings()->setValue ("directoSeguir", on);
    refreshWatchSessions();
}

void MainComponent::refreshWatchSessions()
{
    const bool follow = followSessions();
    std::vector<std::pair<juce::String, juce::String>> jumps;
    auto check = [&] (const juce::String& who, const std::vector<net::Live::Person>& sessions)
    {
        // Seguirle: si en otra sesión suya ha hecho algo después (o la que se miraba ya no está), allí
        if (! follow || sessions.empty() || sessions[0].id == who)
            return;
        const auto cur = live.people().find (who);
        if (cur == live.people().end() || sessions[0].active > cur->second.active)
            jumps.push_back ({ who, sessions[0].id });
    };
   #if JUCE_WASM
    if (webWatchingId.isEmpty()) return;
    const auto& w = watchedWho[webWatchingId];
    const auto sessions = live.sessionsOf (w.account, w.name);
    juce::Array<juce::var> list;
    for (auto& p : sessions)
    {
        auto* o = new juce::DynamicObject();
        o->setProperty ("id", p.id);
        o->setProperty ("etiqueta", p.device.isNotEmpty() ? p.device : txt ("(equipo sin nombre)"));
        list.add (juce::var (o));
    }
    auto* o = new juce::DynamicObject();
    o->setProperty ("lista", list);
    o->setProperty ("actual", webWatchingId);
    o->setProperty ("seguir", follow);
    const auto json = juce::JSON::toString (juce::var (o), true);
    EM_ASM ({ if (window.msrsVisor && window.msrsVisor.sesiones) window.msrsVisor.sesiones (UTF8ToString ($0)); }, json.toRawUTF8());
    check (webWatchingId, sessions);
   #else
    for (auto& [who, view] : watchViews)
    {
        const auto& w = watchedWho[who];
        const auto sessions = live.sessionsOf (w.account, w.name);
        view->setSessions (sessions, who, follow);
        check (who, sessions);
    }
   #endif
    for (auto& [from, to] : jumps)
        switchWatch (from, to);
}

void MainComponent::switchWatch (const juce::String& from, const juce::String& to)
{
    if (from == to) return;
    applog::write ("En directo: de la sesión " + from + " a " + to);
    watchedWho[to] = watchedWho[from];
   #if JUCE_WASM
    webWatchingId = to; // (al cerrarse la de antes, no se deja de escuchar)
    watchUser (to);
   #else
    auto it = watchWindows.find (from);
    if (it == watchWindows.end()) return;
    const auto bounds = it->second->getBounds();
    auto old = std::move (it->second);
    watchWindows.erase (it);
    watchViews.erase (from);
    watchedWho.erase (from);
    live.unwatch (from);
    watchUser (to);
    if (auto w = watchWindows.find (to); w != watchWindows.end())
        w->second->setBounds (bounds);
    // La de antes, fuera (después: esto puede venir de su propia lista de sesiones)
    old->setVisible (false);
    juce::MessageManager::callAsync ([w = old.release()] { delete w; });
   #endif
}

void MainComponent::watchUser (const juce::String& id)
{
    juce::String name = id;
    live.setListening (true); // (para ver también sus otras sesiones, si comparte desde más de un sitio)
    if (auto p = live.people().find (id); p != live.people().end() && watchedWho.count (id) == 0)
        watchedWho[id] = { p->second.account, p->second.name };
    if (auto p = live.people().find (id); p != live.people().end())
    {
        name = p->second.name;
        // Desde qué aparato emite («Mirando a Ana · desde iPad, en la web (Safari)»)
        if (p->second.device.isNotEmpty())
            name << txt (" · desde ") << p->second.device;
    }
   #if JUCE_WASM
    // En la web lo enseña el navegador (encima de todo), con la imagen y el sonido que llegan
    webLiveOwner = this;
    webWatchingId = id;
    live.watch (id);
    EM_ASM ({ if (window.msrsVisor) window.msrsVisor.abrir (UTF8ToString ($0), UTF8ToString ($1)); },
            id.toRawUTF8(), name.toRawUTF8());
    refreshWatchSessions();
   #else
    if (auto it = watchWindows.find (id); it != watchWindows.end())
    {
        it->second->toFront (true);
        return;
    }
    live.watch (id);
    auto* view = new ScreenView (live, id, name);
    // Grande: casi como la ventana del programa (se puede achicar)
    view->setSize (juce::jmax (700, getWidth() - 40), juce::jmax (420, getHeight() - 60));
    auto window = std::make_unique<PlainWindow> (txt ("Mirando a ") + name);
    view->onChooseSession = [this, id] (const juce::String& other)
    {
        // Elegida a mano: se deja de seguirle solo (si no, volvería enseguida a la otra)
        settings.getUserSettings()->setValue ("directoSeguir", false);
        juce::MessageManager::callAsync ([this, id, other] { switchWatch (id, other); });
    };
    view->onFollowChanged = [this] (bool on)
    {
        settings.getUserSettings()->setValue ("directoSeguir", on);
        juce::MessageManager::callAsync ([this] { refreshWatchSessions(); });
    };
    window->onClose = [this, id]
    {
        watchViews.erase (id);
        watchedWho.erase (id);
        live.unwatch (id);
        if (watchViews.empty() && liveDialog == nullptr && ! settings.getUserSettings()->getBoolValue ("directoAvisos", false))
            live.setListening (false);
        juce::MessageManager::callAsync ([this, id] { watchWindows.erase (id); });
    };
    window->setUsingNativeTitleBar (false); // barra propia, con el tema
    window->setContentOwned (view, true);
    window->setResizable (true, false);
    window->setResizeLimits (480, 300, 3000, 2000);
    window->centreAroundComponent (this, view->getWidth(), view->getHeight());
    window->setVisible (true);
    watchViews[id] = view;
    watchWindows[id] = std::move (window);
    refreshWatchSessions();
   #endif
}

void MainComponent::importScoreImage()
{
   #if ! JUCE_WASM
    auto* props = settings.getUserSettings();
    const auto audiveris = omr::findAudiveris (props->getValue ("audiverisRuta"));
    if (audiveris == juce::File())
    {
        // Sin Audiveris: dónde conseguirlo, o buscarlo a mano
        auto* w = new juce::AlertWindow (txt ("Hace falta Audiveris"),
            txt ("Para leer partituras desde fotos, escaneos o PDF se usa Audiveris, un programa libre y gratuito que "
                 "hay que instalar aparte (necesita Java, que el instalador trae).\n\n"
                 "Instálalo y vuelve a elegir esta opción; si lo tienes en otro sitio, búscalo a mano.\n\n"
                 "Nota: ningún programa lee partituras sin fallos. Con partituras impresas y limpias va bien; "
                 "con fotos torcidas o manuscritas, peor. Repasa siempre el resultado."),
            juce::MessageBoxIconType::InfoIcon, this);
        w->addButton (txt ("Descargar Audiveris"), 1);
        w->addButton (txt ("Buscar el programa..."), 2);
        w->addButton (txt ("Cancelar"), 0, juce::KeyPress (juce::KeyPress::escapeKey));
        w->enterModalState (true, juce::ModalCallbackFunction::create ([this] (int r)
        {
            if (r == 1) juce::URL ("https://github.com/Audiveris/audiveris/releases").launchInDefaultBrowser();
            if (r != 2) return;
            chooser = std::make_unique<juce::FileChooser> (txt ("Dónde está Audiveris"), juce::File(), "*");
            chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                                  [this] (const juce::FileChooser& fc)
            {
                if (fc.getResult() == juce::File()) return;
                settings.getUserSettings()->setValue ("audiverisRuta", fc.getResult().getFullPathName());
                importScoreImage();
            });
        }), true);
        return;
    }

    chooser = std::make_unique<juce::FileChooser> (txt ("Partitura: foto, escaneo o PDF"),
        juce::File (props->getValue ("lastFolder")), "*.pdf;*.png;*.jpg;*.jpeg;*.tif;*.tiff;*.bmp;*.gif");
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                          [this, audiveris] (const juce::FileChooser& fc)
    {
        const auto input = fc.getResult();
        if (input == juce::File()) return;
        maybeSave ([this, audiveris, input]
        {
            // Mientras lee: un aviso con «Cancelar» (puede tardar un minuto o más por página)
            auto* w = new juce::AlertWindow (txt ("Leyendo la partitura"),
                txt ("Audiveris está leyendo «") + input.getFileName() + txt ("». Puede tardar un rato (sobre todo un PDF de varias páginas)..."),
                juce::MessageBoxIconType::NoIcon, this);
            w->addButton (txt ("Cancelar"), 0, juce::KeyPress (juce::KeyPress::escapeKey));
            juce::Component::SafePointer<juce::AlertWindow> box (w);
            w->enterModalState (true, juce::ModalCallbackFunction::create ([this] (int)
            {
                if (omrCancel) omrCancel();
            }), true);
            omrCancel = omr::recognise (audiveris, input, [this, box, input] (juce::File mxl, juce::String error)
            {
                omrCancel = nullptr;
                if (box != nullptr) box->exitModalState (1);
                if (error == "cancelado") return;
                if (error.isNotEmpty())
                {
                    showError (txt ("No se pudo leer la partitura"), error);
                    return;
                }
                openFile (mxl);
                importedFrom = input;
                updateTitle();
                statusNotice = txt ("Partitura leída de «") + input.getFileName() + txt ("»: repásala, puede haber errores de lectura");
                statusNoticeUntil = juce::Time::getMillisecondCounter() + 10000;
                updateStatus();
            });
        });
    });
   #endif
}

juce::String MainComponent::deviceType()
{
   #if JUCE_WASM
    // Web: móvil (pantalla pequeña), tableta (táctil sin ratón) u ordenador
    if (const auto* d = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay();
        d != nullptr && juce::jmin (d->userArea.getWidth(), d->userArea.getHeight()) < 600)
        return "movil";
    const int touchOnly = EM_ASM_INT ({ return (navigator.maxTouchPoints > 0 && ! matchMedia ('(pointer: fine)').matches) ? 1 : 0; });
    return touchOnly ? "tableta" : "ordenador";
   #else
    return "ordenador";
   #endif
}

juce::var MainComponent::captureLayout() const
{
    if (! previewSavedLayout.isVoid())
        return previewSavedLayout; // la que se ve es la de la obra que se escucha
    auto* o = new juce::DynamicObject();
    o->setProperty ("paletaFlotante", paletteWindow != nullptr);
    o->setProperty ("mezcladorVisible", showMixer);
    o->setProperty ("mezcladorEncogido", mixerCompact);
    o->setProperty ("barraEncogida", toolbarCompact);
    o->setProperty ("aparato", deviceType());
    auto* z = new juce::DynamicObject();
    z->setProperty ("barra", toolbarZoom);
    z->setProperty ("mezclador", mixerZoom);
    z->setProperty ("paleta", paletteZoom);
    z->setProperty ("partitura", canvas.scoreZoom);
    o->setProperty ("tamanos", juce::var (z));
    return juce::var (o);
}

bool MainComponent::usesSongLayout()
{
    // (iba con «usar el tema con que se guardó»: quien lo tuviera quitado sigue igual hasta que lo cambie)
    auto* props = settings.getUserSettings();
    return props->getBoolValue ("useSongLayout", props->getBoolValue ("useSongTheme", true));
}

void MainComponent::applyLayout (const juce::var& v, bool anySizes)
{
    if (! v.isObject()) return;
    if (v.hasProperty ("mezcladorVisible")) showMixer = (bool) v["mezcladorVisible"];
    if (v.hasProperty ("barraEncogida")) setToolbarCompact ((bool) v["barraEncogida"]);
    if (v.hasProperty ("mezcladorEncogido")) setMixerCompact ((bool) v["mezcladorEncogido"]);
    // Los tamaños de un tema, solo si se guardó en el mismo tipo de equipo (los de un móvil no valen en un
    // ordenador); los de una obra, tal como se guardó
    if (anySizes || v["aparato"].toString() == deviceType())
        if (const auto z = v["tamanos"]; z.isObject())
        {
            toolbarZoom = juce::jlimit (0.7, 2.0, (double) z.getProperty ("barra", toolbarZoom));
            mixerZoom = juce::jlimit (0.6, 2.0, (double) z.getProperty ("mezclador", mixerZoom));
            paletteZoom = juce::jlimit (0.6, 2.0, (double) z.getProperty ("paleta", paletteZoom));
            if (z.hasProperty ("partitura") && previewSavedLayout.isVoid()) // (escuchando otra, la tuya ni se toca)
                canvas.setScoreZoom ((double) z["partitura"]);
        }
    if (v.hasProperty ("paletaFlotante") && (bool) v["paletaFlotante"] != (paletteWindow != nullptr))
        setPaletteFloating ((bool) v["paletaFlotante"]);
    fitPaletteWindow();
    paletteHolder.resized();
    if (! ephemeralSession) // la de un enlace se ve así, pero lo tuyo (y lo de tus otros equipos) no cambia
        saveOptions();
    resized();
    menuItemsChanged();
}

std::unique_ptr<juce::Component> MainComponent::createTouchAidPanel()
{
    return std::make_unique<TouchAidEditor> (canvas.touchAid, [this] (const TouchAid& t)
    {
        canvas.touchAid = t;
        settings.getUserSettings()->setValue ("ayudaTactil", juce::JSON::toString (t.toVar(), true));
       #if JUCE_WASM
        EM_ASM ({ Module.juceTouchAid = $0; }, t.mode != TouchAid::Off ? 1 : 0);
       #endif
    });
}

void MainComponent::openInstrumentFile (const juce::File& f)
{
    const int ti = project.currentTrack;
    if (ti < 0 || ti >= (int) project.song.tracks.size())
        return;
    if (f.hasFileExtension (".sonidofm"))
    {
        // Un sonido del sintetizador FM: a la carpeta de sonidos guardados, y a la pista
        auto dest = BasicSynth::soundsFolder().getChildFile (f.getFileNameWithoutExtension() + ".json");
        dest.getParentDirectory().createDirectory();
        f.copyFileTo (dest);
        auto saved = BasicSynth::soundsFolder().findChildFiles (juce::File::findFiles, false, "*.json");
        saved.sort();
        const int i = saved.indexOf (dest);
        if (i >= 0)
            applyInstrumentChoice (project.song.tracks[(size_t) ti].id, 300 + (int) SynthPatch::builtIns().size() + i);
        return;
    }
    if (f.hasFileExtension (".syx"))
    {
        importFm6Files (ti, { f }); // del DX7: a la lista de bancos, y el primero a la pista
        return;
    }
    if (f.hasFileExtension (".aditivo"))
    {
        importAdditiveFiles (ti, { f }); // aditivo: a la lista de bancos, y el primero a la pista
        return;
    }
    useSamplesFile (ti, f); // de muestras (.muestras, o un sonido: WAV, XI, ITI...)
}

//==============================================================================
// Previsualizar lo de la biblioteca sin abrirlo

void MainComponent::previewThemeFile (const juce::File& f)
{
    Theme t;
    if (! Theme::loadFrom (f, themeImagesFolder(), t))
        return;
    if (previewSavedTheme == nullptr)
        previewSavedTheme = std::make_unique<Theme> (theme);
    theme = t;
    applyTheme(); // se ve, pero no se guarda
}

bool MainComponent::previewPlayFile (const juce::File& f, juce::String& why)
{
    if ((engine.isPlaying() && ! guestPlaying) || recording)
    {
        why = txt ("Ahora suena (o se graba) tu obra: párala primero.");
        return false;
    }
    if (previewSounding)
        endPreview();
    Song song;
    if (library::categoryOfFile (f.getFileName()) == library::Category::Instruments)
    {
        // Un instrumento: una frase corta en una pista con él
        auto& t = song.addTrack (txt ("Prueba"), Clef::Treble);
        if (f.hasFileExtension (".sonidofm"))
            t.synthPatch = f.loadFileAsString();
        else if (f.hasFileExtension (".syx"))
        {
            std::vector<Dx7Voice> voices;
            if (! dx7bank::readFile (f, voices, why))
                return false;
            if (auto xml = Dx7Synth::description().createXml())
                t.pluginXml = xml->toString();
            Dx7Synth temp;
            temp.setVoice (voices.front(), false);
            temp.getStateInformation (t.pluginState);
        }
        else if (f.hasFileExtension (".aditivo"))
        {
            std::vector<AdditivePatch> patches;
            juce::String bankName;
            if (! additivebank::readFile (f, patches, bankName, why))
                return false;
            if (auto xml = AdditiveSynth::description().createXml())
                t.pluginXml = xml->toString();
            AdditiveSynth temp;
            temp.setPatch (patches.front(), false);
            temp.getStateInformation (t.pluginState);
        }
        else
        {
            SampleInstrument inst;
            if (! SampleInstrument::load (f, inst, why))
                return false;
            if (auto xml = Sampler::description().createXml())
                t.pluginXml = xml->toString();
            t.pluginState = inst.toMemory();
        }
        const int notes[] = { 60, 64, 67, 72, 67, 64 };
        int at = 0;
        for (int p : notes)
        {
            Note n;
            n.id = song.nextId++;
            n.start = at;
            n.length = kPPQ / 2;
            n.pitch = p;
            t.notes.push_back (n);
            at += kPPQ / 2;
        }
        for (int p : { 48, 60, 64, 67 }) // y un acorde
        {
            Note n;
            n.id = song.nextId++;
            n.start = at;
            n.length = kPPQ * 3;
            n.pitch = p;
            t.notes.push_back (n);
        }
    }
    else
    {
        const bool isMidi = f.hasFileExtension ("mid;midi;kar;rmi");
        const bool ok = isMidi ? io::importMidi (f, song, why)
                      : io::isMusicXmlFile (f) ? io::importMusicXml (f, song, why)
                                               : io::loadProject (f, song, why);
        if (! ok)
            return false;
        // Una sesión suena con su tema, mientras suena
        if (song.themeJson.isNotEmpty())
        {
            const auto v = juce::JSON::parse (song.themeJson);
            if (v.isObject())
            {
                if (previewSavedTheme == nullptr)
                    previewSavedTheme = std::make_unique<Theme> (theme);
                theme = Theme::fromVar (v, themeImagesFolder());
                applyTheme();
            }
        }
    }
    previewEndTick = 0.0;
    for (auto& t : song.tracks)
        for (auto& n : t.notes)
            previewEndTick = juce::jmax (previewEndTick, (double) (n.start + n.length));
    previewEndTick += kPPQ / 2;
    previewEndPerf = 1.0e18;

    // Con su sonido grabado (el de quien la publicó, o una grabación de fuera): suena eso, como al
    // abrirla con su enlace, no los instrumentos de aquí. Se prepara en otro hilo y entonces empieza.
    if (song.renderedValid())
    {
        auto rec = std::make_shared<RenderedSound> (*song.rendered);
        for (auto& id : rec->tracks)
            id |= guestTrackFlag; // como guestSong
        const double notesEnd = previewEndTick;
        previewEndTick = 1.0e18;
        previewEndPerf = rec->ticks.back();
        if (previewDecodeCancel != nullptr) previewDecodeCancel->store (true);
        auto cancel = std::make_shared<std::atomic<bool>> (false);
        previewDecodeCancel = cancel;
        previewPreparing = true;
        previewSounding = true;
        applog::write ("Escuchar sin abrir: con su sonido grabado (" + juce::String (rec->seconds(), 1) + " s)");
        why = txt ("Sonando su sonido grabado (sin abrirla)");
        const double rate = engine.currentSampleRate();
        auto songPtr = std::make_shared<Song> (std::move (song));
        juce::Component::SafePointer<MainComponent> safe (this);
        juce::Thread::launch ([safe, rec, rate, cancel, songPtr, notesEnd]
        {
            std::shared_ptr<const AudioEngine::RenderPlayback> pb = rendered::decode (rec, rate, cancel.get());
            juce::MessageManager::callAsync ([safe, pb, cancel, songPtr, notesEnd]
            {
                if (safe == nullptr || cancel->load() || ! safe->previewSounding)
                    return;
                safe->previewPreparing = false;
                applog::write (pb != nullptr ? "Escuchar sin abrir: suena lo grabado" : "Escuchar sin abrir: no se pudo leer lo grabado, con los instrumentos");
                if (pb == nullptr) // no se pudo leer: con los instrumentos de aquí
                {
                    safe->previewEndTick = notesEnd;
                    safe->previewEndPerf = 1.0e18;
                }
                if (! safe->startGuestPlayback (*songPtr, 0.0, pb))
                {
                    safe->previewSounding = false;
                    return;
                }
                safe->transport.refresh (safe->transportState());
            });
        });
        return true;
    }

    if (! startGuestPlayback (song, 0.0))
    {
        why = txt ("No se puede escuchar ahora.");
        return false;
    }
    applog::write ("Escuchar sin abrir: con los instrumentos");
    if (song.rendered != nullptr)
        why = txt ("Sonando con tus instrumentos: su sonido grabado ya no corresponde a la partitura");
    else if (f.hasFileExtension (".session"))
        why = txt ("Sonando con tus instrumentos: esta versión no lleva su sonido grabado");
    previewSounding = true;
    transport.refresh (transportState());
    return true;
}

void MainComponent::endPreview()
{
    if (previewDecodeCancel != nullptr) previewDecodeCancel->store (true); // lo que se preparaba, ya no
    previewDecodeCancel.reset();
    previewPreparing = false;
    previewPhase = PreviewPhase::off;
    previewThemeShown = {};
    previewScoreShown = false;
    if (previewView != nullptr)
    {
        // Fuera ya de la vista; se borra después (esto puede venir de su propio aviso de cada poco)
        previewView->setVisible (false); // (su aviso de cada poco ya no hace nada: la prueba está parada)
        juce::Component::SafePointer<juce::Component> v (previewView.release());
        juce::MessageManager::callAsync ([v] { delete v.getComponent(); });
    }
    if (previewSounding)
    {
        previewSounding = false;
        stopGuestPlayback();
        transport.refresh (transportState());
    }
    if (! previewSavedLayout.isVoid())
    {
        applyLayout (previewSavedLayout, true);
        previewSavedLayout = juce::var();
    }
    if (previewSavedTheme != nullptr)
    {
        theme = *previewSavedTheme;
        previewSavedTheme.reset();
        applyTheme();
    }
}

void MainComponent::cleanLimbo (const juce::String& me, const std::vector<library::Entry>& limbo)
{
    // Los temas tuyos que están en el limbo y que ya no usa nadie, fuera (una vez al día como mucho)
    auto* props = settings.getUserSettings();
    const auto now = juce::Time::currentTimeMillis();
    if (limbo.empty() || now - (juce::int64) props->getDoubleValue ("limboRevisado", 0.0) < 24 * 3600 * 1000)
        return;
    props->setValue ("limboRevisado", (double) now);
    themeShareClient.listUsers ([this, me, limbo] (juce::StringArray users, juce::String error)
    {
        if (error.isNotEmpty()) return;
        auto used = std::make_shared<juce::StringArray>();
        auto pending = std::make_shared<int> (users.size());
        for (auto& u : users)
            themeShareClient.readText (u, library::usedThemesFile, [this, me, limbo, used, pending] (bool found, juce::String text, juce::String)
            {
                if (found)
                    if (auto* arr = juce::JSON::parse (text).getArray())
                        for (auto& k : *arr) used->add (k.toString());
                if (--*pending > 0) return;
                for (auto& e : limbo)
                {
                    const auto key = me + "/" + e.path.fromFirstOccurrenceOf ("/", false, false); // la ruta de cuando era tuyo
                    if (! used->contains (key))
                        themeShareClient.remove (e.path, e.sha, [] (bool, juce::String) {});
                }
            });
    });
}

void MainComponent::importThemeFile (const juce::File& f)
{
    Theme t;
    if (! Theme::loadFrom (f, themeImagesFolder(), t))
    {
        showError ("Tema", txt ("Ese archivo no es un tema."));
        return;
    }
    // Del Escaparate de otro (o del limbo): se recuerda de dónde, para avisar de sus versiones nuevas
    if (pendingOrigin.path.isNotEmpty())
    {
        if (pendingOrigin.owner != pendingOriginMe)
        {
            t.originOwner = pendingOrigin.owner;
            t.originPath = pendingOrigin.path.startsWith (juce::String (library::limboRoot) + "/")
                         ? pendingOrigin.path.fromFirstOccurrenceOf ("/", false, false) : pendingOrigin.path;
            t.originSha = pendingOrigin.sha;
            t.skippedSha = {};
        }
        pendingOrigin = {};
    }
    auto folder = themesFolder();
    folder.createDirectory();
    auto target = folder.getChildFile (juce::File::createLegalFileName (t.name.isNotEmpty() ? t.name : f.getFileNameWithoutExtension()) + ".json");
    if (target.existsAsFile())
        target = target.getNonexistentSibling (false);
    t.saveTo (target, false, themeImagesFolder());
    // Si el editor de temas está abierto, se cierra y se vuelve a abrir con el tema nuevo en la lista
    const bool editorOpen = themeWindow != nullptr;
    themeEditor = nullptr;
    themeWindow.reset();
    theme = t;
    applyTheme();
    theme.saveTo (stateFile ("tema.json"), false, themeImagesFolder());
    statusNotice = txt ("Tema «") + t.name + txt ("» añadido a tus temas y puesto");
    statusNoticeUntil = juce::Time::getMillisecondCounter() + 6000;
    updateStatus();
    if (editorOpen)
        showThemeEditor();
}

bool MainComponent::findTheme (const juce::String& key, Theme& out) const
{
    if (key.startsWith ("fabrica:"))
    {
        for (auto& t : Theme::builtIns())
            if (t.name == key.fromFirstOccurrenceOf (":", false, false)) { out = t; return true; }
        return false;
    }
    if (key.startsWith ("tuyo:"))
        return Theme::loadFrom (themesFolder().getChildFile (key.fromFirstOccurrenceOf (":", false, false) + ".json"), themeImagesFolder(), out);
    return false;
}

void MainComponent::setDefaultTheme (const juce::String& key)
{
    settings.getUserSettings()->setValue ("temaPorDefecto", key);
    settings.saveIfNeeded();
    statusNotice = key.isEmpty() ? txt ("Sin tema por defecto: al empezar de cero o importar un MIDI se queda el que esté")
                                 : txt ("Tema por defecto: ") + key.fromFirstOccurrenceOf (":", false, false)
                                       + txt (" (al empezar de cero o importar un MIDI)");
    statusNoticeUntil = juce::Time::getMillisecondCounter() + 6000;
    updateStatus();
    menuItemsChanged();
}

void MainComponent::applyDefaultTheme()
{
    const auto key = settings.getUserSettings()->getValue ("temaPorDefecto");
    Theme t;
    if (key.isEmpty() || ! findTheme (key, t))
        return;
    theme = t;
    applyTheme();
    if (! ephemeralSession)
        theme.saveTo (stateFile ("tema.json"), false, themeImagesFolder());
    if (themeEditor != nullptr) themeEditor->repaint();
}

void MainComponent::showThemeEditor()
{
    if (themeWindow != nullptr)
    {
        themeWindow->toFront (true);
        return;
    }
    auto* editor = new ThemeEditor (theme, themesFolder(), themeImagesFolder(), [this]
    {
        requestApplyTheme();
        themeSaveDue = juce::Time::getMillisecondCounter() + 800; // se guarda al dejar de mover (no en cada paso)
    },
    [this] { applyTheme(); }); // probar un tema: se ve, pero no se guarda
    themeEditor = editor;
    editor->defaultThemeKey = [this] { return settings.getUserSettings()->getValue ("temaPorDefecto"); };
    editor->setDefaultThemeKey = [this] (const juce::String& key) { setDefaultTheme (key); };
    editor->onLibrary = [this] (bool save)
    {
        // La biblioteca compartida, para temas (guardar el actual, o abrir uno de otros)
        juce::MessageManager::callAsync ([this, save]
        {
            libraryFormat = 2;
            showLibrary (save);
            libraryFormat = 0;
        });
    };
    // Los de fábrica: su dueño los puede cambiar para todos
    editor->canEditFactory = [this] { return themeShareClient.token.isNotEmpty() && themeShareClient.me.equalsIgnoreCase (factorythemes::owner); };
    editor->editFactory = [this] (std::function<void (std::vector<Theme>&)> change, juce::String message, std::function<void (bool, juce::String)> done)
    {
        factorythemes::edit (themeShareClient, stateFile (factorythemes::fileName), themeImagesFolder(), std::move (change), message, std::move (done));
    };
    // La casilla «Compartir» de cada tema tuyo: en el Escaparate, en temas/<nombre>.tema
    editor->loadShared = [this] (std::function<void (bool, std::map<juce::String, juce::String>)> done)
    {
        themeShareClient.token = settings.getUserSettings()->getValue ("bibliotecaToken");
        if (const auto server = libraryTestServer(); server.isNotEmpty())
        {
            themeShareClient.api = server + "/api";
            themeShareClient.raw = server + "/raw";
        }
        if (themeShareClient.token.isEmpty()) { done (false, {}); return; }
        themeShareClient.verify ([this, done] (juce::String login, juce::String)
        {
            if (login.isEmpty()) { done (false, {}); return; }
            themeShareClient.listFiles (login, [this, login, done] (std::vector<library::Entry> files, juce::StringArray, juce::String)
            {
                std::map<juce::String, juce::String> shared;
                std::vector<library::Entry> limbo;
                for (auto& e : files)
                {
                    if (e.path.startsWith ("temas/") && e.path.endsWithIgnoreCase (".tema"))
                        shared[e.name().upToLastOccurrenceOf (".", false, false)] = e.sha + "|" + e.path;
                    if (e.path.startsWith (juce::String (library::limboRoot) + "/"))
                        limbo.push_back (e);
                }
                done (true, shared);
                cleanLimbo (login, limbo);
            });
        });
    };
    editor->fetchShared = [this] (const juce::String& shaAndPath, const juce::File& dest, std::function<void (bool)> done)
    {
        library::Entry e { themeShareClient.me, shaAndPath.fromFirstOccurrenceOf ("|", false, false), shaAndPath.upToFirstOccurrenceOf ("|", false, false) };
        if (e.owner.isEmpty() || e.path.isEmpty()) { done (false); return; }
        const auto temp = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("tema-traido-" + juce::String (juce::Random::getSystemRandom().nextInt()) + ".tema");
        themeShareClient.download (e, temp, [this, temp, dest, done] (bool ok, juce::String)
        {
            Theme t;
            ok = ok && Theme::loadFrom (temp, themeImagesFolder(), t); // las imágenes que lleve dentro, a su carpeta
            temp.deleteFile();
            if (ok && ! dest.existsAsFile())
                ok = t.saveTo (dest, false, themeImagesFolder());
            done (ok);
        });
    };
    editor->setShared = [this] (const juce::File& file, bool share, const juce::String& shaAndPath,
                                std::function<void (bool, juce::String, juce::String)> done)
    {
        if (! share)
        {
            const auto sha = shaAndPath.upToFirstOccurrenceOf ("|", false, false);
            const auto path = shaAndPath.fromFirstOccurrenceOf ("|", false, false);
            themeShareClient.remove (path, sha, [done] (bool ok, juce::String error) { done (ok, {}, error); });
            return;
        }
        // Con sus imágenes dentro (el nombre del archivo lo pone el programa: el del tema)
        Theme t;
        if (! Theme::loadFrom (file, themeImagesFolder(), t)) { done (false, {}, txt ("No se pudo leer el tema.")); return; }
        auto tmp = juce::File::createTempFile (".tema");
        t.saveTo (tmp, true, themeImagesFolder());
        juce::MemoryBlock data;
        tmp.loadFileAsData (data);
        tmp.deleteFile();
        const auto existingSha = shaAndPath.upToFirstOccurrenceOf ("|", false, false);
        const auto path = shaAndPath.contains ("|") ? shaAndPath.fromFirstOccurrenceOf ("|", false, false)
                                                    : "temas/" + juce::File::createLegalFileName (file.getFileNameWithoutExtension()) + ".tema";
        themeShareClient.ensureRepo ([this, path, data, existingSha, done] (bool ok, juce::String error)
        {
            if (! ok) { done (false, {}, error); return; }
            themeShareClient.upload (path, data, existingSha, (existingSha.isEmpty() ? "Tema compartido: " : "Versión nueva: ") + path,
                                     [path, done] (bool ok2, juce::String sha, juce::String error2) { done (ok2, sha + "|" + path, error2); });
        });
    };
    // Los temas de otros que tienes: ¿versión nueva? ¿sin dueño? (y se apunta cuáles usas, para el limbo)
    editor->checkOrigins = [this] (std::vector<ThemeEditor::Origin> origins,
                                   std::function<void (std::map<juce::String, library::Entry>, std::set<juce::String>)> done)
    {
        if (const auto server = libraryTestServer(); server.isNotEmpty())
        {
            themeShareClient.api = server + "/api";
            themeShareClient.raw = server + "/raw";
            themeShareClient.avatars = server + "/avatars";
        }
        std::map<juce::String, std::vector<ThemeEditor::Origin>> byOwner;
        for (auto& o : origins) byOwner[o.owner].push_back (o);
        auto updates = std::make_shared<std::map<juce::String, library::Entry>>();
        auto gone = std::make_shared<std::set<juce::String>>();
        auto pending = std::make_shared<int> ((int) byOwner.size());
        for (auto& [owner, list] : byOwner)
        {
            themeShareClient.listFiles (owner, [list, updates, gone, pending, done] (std::vector<library::Entry> files, juce::StringArray, juce::String error)
            {
                if (error.isEmpty())
                    for (auto& o : list)
                    {
                        const library::Entry* now = nullptr;
                        bool inLimbo = false;
                        for (auto& e : files)
                        {
                            if (e.path == o.path) now = &e;
                            if (e.path == juce::String (library::limboRoot) + "/" + o.path) inLimbo = true;
                        }
                        if (now != nullptr && now->sha != o.sha && now->sha != o.skipped)
                            (*updates)[o.name] = *now;
                        else if (now == nullptr && inLimbo)
                            gone->insert (o.name);
                    }
                if (--*pending == 0) done (*updates, *gone);
            });
        }
        // Cuáles usas (en tu Escaparate), para que un tema sin dueño no desaparezca mientras alguien lo tenga
        juce::StringArray used;
        for (auto& o : origins) used.addIfNotAlreadyThere (o.owner + "/" + o.path);
        used.sort (true);
        const auto json = juce::JSON::toString (juce::var (used), true);
        if (json != settings.getUserSettings()->getValue ("temasUsadosSubidos") && themeShareClient.token.isNotEmpty())
            themeShareClient.verify ([this, json] (juce::String login, juce::String)
            {
                if (login.isEmpty()) return;
                themeShareClient.readText (login, library::usedThemesFile, [this, json] (bool, juce::String, juce::String sha)
                {
                    themeShareClient.ensureRepo ([this, json, sha] (bool ok, juce::String)
                    {
                        if (! ok) return;
                        themeShareClient.upload (library::usedThemesFile, juce::MemoryBlock (json.toRawUTF8(), json.getNumBytesAsUTF8()), sha,
                                                 "Temas de otros que uso", [this, json] (bool ok2, juce::String, juce::String)
                        {
                            if (ok2) settings.getUserSettings()->setValue ("temasUsadosSubidos", json);
                        });
                    });
                });
            });
    };
    editor->fetchEntry = [this] (const library::Entry& e, std::function<void (bool, juce::File)> done)
    {
        const auto dest = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("msrs-temas").getChildFile (e.owner).getChildFile (e.name());
        themeShareClient.download (e, dest, [dest, done] (bool ok, juce::String) { done (ok, dest); });
    };
    editor->moveToLimbo = [this] (const juce::String& shaAndPath, std::function<void (bool, juce::String)> done)
    {
        const auto path = shaAndPath.fromFirstOccurrenceOf ("|", false, false);
        themeShareClient.rewrite ([path] (juce::String& p)
        {
            if (p == path) p = juce::String (library::limboRoot) + "/" + p; // mismo contenido, en el limbo
            return true;
        }, "Al limbo (sin dueño): " + path, done);
    };
    editor->renameShared = [this] (const juce::String& shaAndPath, const juce::String& newName, std::function<void (bool, juce::String)> done)
    {
        // El archivo nuevo (con el nombre nuevo dentro) y fuera el viejo
        const auto oldSha = shaAndPath.upToFirstOccurrenceOf ("|", false, false);
        const auto oldPath = shaAndPath.fromFirstOccurrenceOf ("|", false, false);
        Theme t;
        if (! Theme::loadFrom (themesFolder().getChildFile (newName + ".json"), themeImagesFolder(), t)) { done (false, {}); return; }
        auto tmp = juce::File::createTempFile (".tema");
        t.saveTo (tmp, true, themeImagesFolder());
        juce::MemoryBlock data;
        tmp.loadFileAsData (data);
        tmp.deleteFile();
        const auto path = "temas/" + newName + ".tema";
        themeShareClient.upload (path, data, {}, "Renombrado: " + oldPath + " -> " + path,
                                 [this, path, oldPath, oldSha, done] (bool ok, juce::String sha, juce::String)
        {
            if (! ok) { done (false, {}); return; }
            themeShareClient.remove (oldPath, oldSha, [] (bool, juce::String) {});
            done (true, sha + "|" + path);
        });
    };
    editor->refreshShared();
    editor->captureLayout = [this] { return captureLayout(); };
    editor->getZoom = [this] (const juce::String& key) { return zoneZoom (key); };
    editor->setZoom = [this] (const juce::String& key, double z) { setZoneZoom (key, z); };
    editor->refreshZooms();
    editor->loadAvatar = [this] (const juce::String& login, std::function<void (juce::Image)> done) { themeShareClient.avatar (login, done); };
    editor->applyLayout = [this] (const juce::var& v) { applyLayout (v); };
    editor->setSize (980, 656); // pestañas: la más alta es la de las zonas (una fila por zona)

    auto window = std::make_unique<ThemeWindow>();
    editor->onClose = [this]
    {
        themeEditor = nullptr;
        juce::MessageManager::callAsync ([this] { themeWindow.reset(); });
    };
    window->onClose = [this, editor]
    {
        // Cerrar sin elegir el tema que se probaba: vuelve el de antes. Con cambios sin guardar,
        // pregunta: guardarlos como tema nuevo o descartarlos.
        editor->requestClose ([this]
        {
            themeEditor = nullptr;
            juce::MessageManager::callAsync ([this] { themeWindow.reset(); });
        });
    };
    window->setUsingNativeTitleBar (false); // barra propia, con el tema
    // En pantallas bajas (portátiles), con barra de desplazamiento
    const auto area = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay()->userArea;
    const int h = juce::jmin (editor->getHeight(), area.getHeight() - 60);
    // El editor ocupa lo que haya (al cambiar el borde de la ventana con el redondeo, el sitio cambia
    // un poco): solo si no cabe ni lo mínimo sale la barra de desplazamiento
    struct FitViewport : juce::Viewport
    {
        int minHeight = 520;
        void resized() override
        {
            if (auto* c = getViewedComponent())
            {
                const bool scroll = getHeight() < minHeight;
                c->setSize (juce::jmax (100, getWidth() - (scroll ? getScrollBarThickness() : 0)), juce::jmax (minHeight, getHeight()));
            }
            juce::Viewport::resized();
        }
    };
    auto* holder = new FitViewport();
    holder->setViewedComponent (editor, true);
    holder->setScrollBarsShown (true, false);
    holder->setSize (editor->getWidth() + (h < holder->minHeight ? holder->getScrollBarThickness() : 0), h);
    window->setContentOwned (holder, true);
    window->setResizable (true, false);
    window->setResizeLimits (400, 300, editor->getWidth() + 40, editor->getHeight() + 40);
    // Siempre en el centro y a su tamaño, aunque la última vez se cerrara en otro sitio o con otro tamaño
    window->setCentrePosition (area.getCentre());
    style::floatAbove (*window); // (antes de mostrarla: en Linux, el gestor de ventanas lo mira al mostrarla)
    window->setVisible (true);
    // Con una ventana delante no se puede usar lo de detrás (menús, botones, paletas): se evita que
    // dos cosas cambien a la vez. Se cierra destruyéndola, y con eso deja de bloquear.
    window->enterModalState (true, nullptr, false);
    themeWindow = std::move (window);
}

bool MainComponent::paletteWouldDock() const
{
    if (paletteWindow == nullptr || ! viewport.isShowing())
        return false;
    // El borde izquierdo de la paleta cerca del margen izquierdo de la partitura (o más a la
    // izquierda, incluso algo fuera de la ventana), y a la altura de la partitura o del mezclador
    const auto w = paletteWindow->getScreenBounds();
    const auto main = getScreenBounds();
    const int left = viewport.getScreenX();
    return w.getX() <= left + 120 && w.getRight() >= main.getX() - 20
        && w.getY() < main.getBottom() && w.getBottom() > viewport.getScreenY();
}

void MainComponent::showDockHint (bool show)
{
    if (! show)
    {
        dockHint.setVisible (false);
        return;
    }
    if (dockHint.getParentComponent() == nullptr)
        addChildComponent (dockHint);
    // Exactamente donde quedará: la columna de la izquierda, de la regla a la barra de desplazamiento
    const auto area = ruler.getBounds().getUnion (viewport.getBounds()).getUnion (hScroll.getBounds());
    const int w = juce::roundToInt (palette.dockedWidthForHeight (juce::roundToInt (area.getHeight() / paletteScale())) * paletteScale());
    dockHint.setBounds (area.withWidth (w));
    dockHint.setVisible (true);
    dockHint.toFront (false);
}

void MainComponent::setPaletteFloating (bool shouldFloat, std::optional<juce::Point<int>> at)
{
    auto* props = settings.getUserSettings();
    const bool listening = ! previewSavedLayout.isVoid(); // la de la obra que se escucha: no es la tuya
    if (! listening)
        props->setValue ("paletteFloating", shouldFloat);

    if (shouldFloat && paletteWindow == nullptr)
    {
        removeChildComponent (&paletteHolder);
        palette.setDocked (false);
        paletteHolder.setSize (juce::roundToInt (palette.floatingWidth() * paletteScale()), juce::roundToInt (Palette::preferredHeight * paletteScale()));
        paletteWindow = std::make_unique<ToolWindow> ("Paleta", paletteHolder);
        paletteWindow->onClose = [this] { juce::MessageManager::callAsync ([this] { setPaletteFloating (false); }); };
        paletteWindow->onKey = [this] (const juce::KeyPress& k) { return keyPressed (k); };

        const auto origin = viewport.getScreenPosition();
        juce::Point<int> pos (props->getIntValue ("paletteX", origin.x + 8), props->getIntValue ("paletteY", origin.y + 8));
        if (at) // soltada desde el asa: donde se soltó
            pos = *at - juce::Point<int> (0, paletteWindow->getTitleBarHeight());
        if (juce::Desktop::getInstance().getDisplays().getDisplayForPoint (pos) == nullptr)
            pos = { origin.x + 40, origin.y + 8 };
        paletteWindow->setTopLeftPosition (pos);
        style::keepOnScreen (*paletteWindow); // (guardada en otra pantalla más grande: que no se salga)
        paletteWindow->setVisible (true);
        // Arrastrada hasta el margen izquierdo: se acopla (mientras se arrastra, una franja lo anuncia).
        // También con doble clic en su barra de título.
        paletteWindow->onMoving = [this] { showDockHint (paletteWouldDock()); };
        paletteWindow->onMoveEnd = [this]
        {
            const bool dock = paletteWouldDock();
            showDockHint (false);
            if (dock)
                juce::MessageManager::callAsync ([this] { setPaletteFloating (false); });
        };
        paletteWindow->onTitleDoubleClick = [this] { juce::MessageManager::callAsync ([this] { setPaletteFloating (false); }); };
    }
    else if (! shouldFloat && paletteWindow != nullptr)
    {
        props->setValue ("paletteX", paletteWindow->getX());
        props->setValue ("paletteY", paletteWindow->getY());
        paletteWindow.reset();
        addAndMakeVisible (paletteHolder);
    }
    palette.setDocked (paletteWindow == nullptr);

    resized();
    menuItemsChanged();
    if (! listening)
        focusScore();
}

void MainComponent::updateFloatingWindows()
{
    auto* props = settings.getUserSettings();

    // Parámetros de entrada por pasos: visibles mientras se escribe con la herramienta Nota
    const bool wantStep = project.options.showStepEntry && isShowing()
                          && (project.tool == Tool::Note || (project.tool == Tool::Hairpin && project.toolBeforeHairpin == Tool::Note));
    if (wantStep && stepWindow == nullptr)
    {
        stepWindow = std::make_unique<ToolWindow> (txt ("Parámetros de entrada por pasos"), stepPanel);
        stepWindow->onKey = [this] (const juce::KeyPress& k) { return keyPressed (k); };
        stepPanel.onDontShow = [this] { if (stepWindow != nullptr) stepWindow->onClose(); };
        stepWindow->onClose = [this]
        {
            juce::MessageManager::callAsync ([this]
            {
                project.options.showStepEntry = false;
                saveOptions();
                updateFloatingWindows();
                menuItemsChanged();
            });
        };
        // La primera vez de cada sesión, centrada sobre la partitura; luego, donde se dejó
        const auto area = viewport.getScreenBounds();
        const auto centred = area.getCentre() - juce::Point<int> (stepWindow->getWidth() / 2, stepWindow->getHeight() / 2);
        juce::Point<int> pos = centred;
        if (stepShownThisSession)
            pos = { props->getIntValue ("stepEntryX", centred.x), props->getIntValue ("stepEntryY", centred.y) };
        if (juce::Desktop::getInstance().getDisplays().getDisplayForPoint (pos) == nullptr)
            pos = centred;
        stepShownThisSession = true;
        stepWindow->setTopLeftPosition (pos);
        style::keepOnScreen (*stepWindow); // (guardada en otra pantalla más grande: que no se salga)
        stepWindow->setVisible (true);
    }
    else if (! wantStep && stepWindow != nullptr)
    {
        props->setValue ("stepEntryX", stepWindow->getX());
        props->setValue ("stepEntryY", stepWindow->getY());
        stepWindow.reset();
    }
    if (stepWindow != nullptr)
        stepPanel.refresh();

    // Lista MIDI
    if (showMidiList && midiListWindow == nullptr)
    {
        midiListPanel = std::make_unique<MidiListPanel> (project);
        midiListPanel->onPreview = [this] (int pitch) { engine.previewNote (pitch); };
        midiListWindow = std::make_unique<ToolWindow> ("Lista MIDI", *midiListPanel, true);
        midiListWindow->setResizeLimits (420, 200, 2000, 2000);
        midiListWindow->onKey = [this] (const juce::KeyPress& k) { return keyPressed (k); };
        midiListWindow->onClose = [this] { juce::MessageManager::callAsync ([this] { showMidiList = false; updateFloatingWindows(); menuItemsChanged(); }); };
        const auto area = viewport.getScreenBounds();
        juce::Point<int> pos (props->getIntValue ("midiListX", area.getX() + 120), props->getIntValue ("midiListY", area.getY() + 80));
        if (juce::Desktop::getInstance().getDisplays().getDisplayForPoint (pos) == nullptr)
            pos = area.getCentre();
        midiListWindow->setTopLeftPosition (pos);
        style::keepOnScreen (*midiListWindow); // (guardada en otra pantalla más grande: que no se salga)
        midiListWindow->setVisible (true);
    }
    else if (! showMidiList && midiListWindow != nullptr)
    {
        props->setValue ("midiListX", midiListWindow->getX());
        props->setValue ("midiListY", midiListWindow->getY());
        midiListWindow.reset();
        midiListPanel.reset();
    }
}

void MainComponent::updateLockSheen()
{
    // Al pasar el ratón por el candado: lo que cubre el audio grabado (sus pistas, en la partitura y en el
    // mezclador) brilla con un reflejo que pasa, como diciendo «este candado me tiene atrapada a mí»
    const auto r = project.song.rendered;
    const bool on = lockHovered && r != nullptr;
    const float progress = on ? style::lockSheenProgress (juce::Time::getMillisecondCounter() - lockHoverSince) : -1.0f;
    std::set<uint32_t> covered;
    if (on)
        covered.insert (r->tracks.begin(), r->tracks.end());
    // Del haz, solo se repinta de dónde sale y adónde llega (la partitura entera no daría para tantos pasos)
    const auto repaintBeam = [] (juce::Component& c, juce::Rectangle<int> area, float before, float now)
    {
        for (const float p : { before, now })
            if (const auto b = style::lockSheenBounds (area.toFloat(), p); ! b.isEmpty())
                c.repaint (b.getSmallestIntegerContainer().expanded (1, 0).getIntersection (area));
    };
    const bool otherTracks = covered != canvas.lockSheenTracks;
    const float before = canvas.lockSheen;
    canvas.lockSheenTracks = covered;
    canvas.lockSheen = progress;
    for (int i = 0; i < strips.size() && i < (int) project.song.tracks.size(); ++i)
    {
        const float want = covered.count (project.song.tracks[(size_t) i].id) > 0 ? progress : -2.0f;
        if (! juce::exactlyEqual (want, strips[i]->lockSheen))
        {
            const float was = strips[i]->lockSheen;
            strips[i]->lockSheen = want;
            if ((want < -1.5f) != (was < -1.5f))
                strips[i]->repaint(); // aparece o se va también el filo de arriba
            else
                repaintBeam (*strips[i], strips[i]->getLocalBounds(), was, want);
        }
    }
    for (int i = 0; i < (int) project.song.tracks.size(); ++i)
    {
        if (otherTracks)
            canvas.repaint (canvas.rowBounds (i));
        else if (! juce::exactlyEqual (progress, before) && covered.count (project.song.tracks[(size_t) i].id) > 0)
            repaintBeam (canvas, canvas.rowBounds (i), before, progress);
    }
}

void MainComponent::paint (juce::Graphics& g)
{
    if (std::exchange (themeJustApplied, false))
        fullPaintStart = juce::Time::getMillisecondCounterHiRes(); // (ver paintOverChildren)
    g.fillAll (theme.window); // el fondo de la ventana, con su textura propia si la tiene
    style::drawSurfaceTexture (g, getLocalBounds().toFloat(), style::windowTexture());
    const auto titleFace = theme.zone (ThemeZone::Toolbar).apply (face);

    auto drawTitle = [&] (juce::Rectangle<int> r, const juce::String& text)
    {
        if (r.isEmpty()) return;
        g.setColour (titleFace);
        g.fillRect (r);
        g.setColour (juce::Colour (0xff808080));
        g.drawHorizontalLine (r.getBottom() - 1, (float) r.getX(), (float) r.getRight());
        g.setColour (theme.zone (ThemeZone::Toolbar).ink());
        g.setFont (juce::FontOptions (13.0f));
        g.drawText (text, r, juce::Justification::centred);
    };
    // La de la partitura, sin palabra: como la botonera de arriba, a la que pertenece (su color, brillo y
    // contraste, su volumen y la textura de botones y paneles)
    if (! scoreTitle.isEmpty())
    {
        const style::TintScope scope (theme.zone (ThemeZone::Toolbar));
        style::panel (g, scoreTitle.toFloat(), style::face);
        g.setColour (style::bg (juce::Colour (0xff808080)));
        g.drawHorizontalLine (scoreTitle.getBottom() - 1, (float) scoreTitle.getX(), (float) scoreTitle.getRight());
    }
    drawTitle (mixerTitle, "Mezclador");
}

void MainComponent::mouseUp (const juce::MouseEvent&) {}

void MainComponent::ChevronButton::paintButton (juce::Graphics& g, bool over, bool down)
{
    auto r = getLocalBounds().toFloat();
    if (over || down)
    {
        g.setColour (juce::Colours::black.withAlpha (down ? 0.18f : 0.09f));
        g.fillRoundedRectangle (r.reduced (1.0f), 3.0f);
    }
    const auto c = r.getCentre();
    const float d = pointsUp ? -1.0f : 1.0f;
    juce::Path p;
    p.startNewSubPath (c.x - 5, c.y - d * 2.5f);
    p.lineTo (c.x, c.y + d * 2.5f);
    p.lineTo (c.x + 5, c.y - d * 2.5f);
    g.setColour (ink ? ink() : juce::Colours::black);
    g.strokePath (p, juce::PathStrokeType (1.8f));
}

void MainComponent::setToolbarCompact (bool c)
{
    toolbarCompact = c;
    transport.setCompact (c);
    saveOptions();
    resized();
}

void MainComponent::setMixerCompact (bool c)
{
    mixerCompact = c;
    mixerCompactButton.pointsUp = c;
    mixerCompactButton.setTooltip (c ? txt ("Desplegar el mezclador") : txt ("Encoger el mezclador: nombre, M / S / R y volumen"));
    mixerCompactButton.repaint();
    MixerStrip::compact = c;
    for (auto* s : strips)
        s->resized();
    master.resized();
    master.repaint();
    saveOptions();
    resized();
}

void MainComponent::toggleFullScreen()
{
   #if JUCE_WASM
    // En el navegador: la pantalla completa del navegador (la ventana ya ocupa la página)
    EM_ASM ({ if (Module.juceToggleFullscreen) Module.juceToggleFullscreen(); });
   #else
    if (auto* w = findParentComponentOfClass<juce::ResizableWindow>())
        w->setFullScreen (! w->isFullScreen());
   #endif
}

void MainComponent::PaletteHolder::resized()
{
    auto& p = owner.palette;
    const double z = owner.paletteScale();
    p.setBounds (0, 0, juce::roundToInt (getWidth() / z), juce::roundToInt (getHeight() / z));
    p.setTransform (juce::AffineTransform::scale ((float) z));
}

void MainComponent::PaletteHolder::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel)
{
    // Acoplada ya lo ve la ventana principal (escucha a todos sus hijos); flotante, se lo pasa
    if (getParentComponent() != &owner)
        owner.mouseWheelMove (e.getEventRelativeTo (this), wheel);
}

void MainComponent::fitPaletteWindow()
{
    if (paletteWindow != nullptr)
        paletteHolder.setSize (juce::roundToInt (palette.floatingWidth() * paletteScale()), juce::roundToInt (Palette::preferredHeight * paletteScale()));
}

void MainComponent::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel)
{
    if (handleMouseShortcut (e, &wheel))
        return;
    // Ctrl+rueda: tamaño de la zona que hay debajo del ratón (barra superior o mezclador).
    // La partitura lo gestiona ella misma.
    if (e.eventComponent == nullptr || Shortcuts::modsOf (e.mods) != shortcuts.wheelMods (WheelAction::ZoomZone))
        return;
    const float d = ! juce::exactlyEqual (wheel.deltaY, 0.0f) ? wheel.deltaY : wheel.deltaX;
    const double factor = d > 0 ? 1.1 : 1.0 / 1.1;
    auto isIn = [&e] (juce::Component& zone) { return &zone == e.eventComponent || zone.isParentOf (e.eventComponent); };
    if (isIn (transport))
    {
        toolbarZoom = juce::jlimit (0.7, 2.0, toolbarZoom * factor);
        showZoomNotice (txt ("Botones superiores"), toolbarZoom);
    }
    else if (isIn (mixerViewport) || isIn (master))
    {
        mixerZoom = juce::jlimit (0.6, 2.0, mixerZoom * factor);
        showZoomNotice (txt ("Mezclador"), mixerZoom);
    }
    else if (isIn (paletteHolder))
    {
        paletteZoom = juce::jlimit (0.6, 2.0, paletteZoom * factor);
        fitPaletteWindow();
        paletteHolder.resized();
        showZoomNotice (txt ("Paleta"), paletteZoom);
    }
    else
        return;
    saveOptions();
    resized();
    if (themeEditor != nullptr) themeEditor->refreshZooms();
}

void MainComponent::showZoomNotice (const juce::String& zone, double zoom)
{
    if (themeEditor != nullptr) themeEditor->zoomChangedOutside(); // el tamaño va con el tema: «Actualizar»
    // Ctrl+rueda: el tamaño de la zona, en la barra de estado mientras se cambia
    statusNotice = zone + ": " + juce::String (juce::roundToInt (zoom * 100.0)) + " %";
    statusNoticeUntil = juce::Time::getMillisecondCounter() + 2500;
    updateStatus();
}

double MainComponent::zoneZoom (const juce::String& key) const
{
    return key == "barra" ? toolbarZoom : key == "mezclador" ? mixerZoom : key == "paleta" ? paletteZoom : canvas.scoreZoom;
}

void MainComponent::setZoneZoom (const juce::String& key, double z)
{
    if (key == "barra") toolbarZoom = juce::jlimit (0.7, 2.0, z);
    else if (key == "mezclador") mixerZoom = juce::jlimit (0.6, 2.0, z);
    else if (key == "paleta") { paletteZoom = juce::jlimit (0.6, 2.0, z); fitPaletteWindow(); paletteHolder.resized(); }
    else canvas.setScoreZoom (z);
    saveOptions();
    resized();
}

//============================================================================== en un móvil
bool MainComponent::wantsPhone() const
{
   #if JUCE_WASM
    return EM_ASM_INT ({ return Module.mscIsPhone && Module.mscIsPhone() ? 1 : 0; }) != 0
           && const_cast<juce::ApplicationProperties&> (settings).getUserSettings()->getBoolValue ("disposicionMovil", true);
   #else
    return false;
   #endif
}

void MainComponent::setPhone (bool on)
{
    if (on == phone) return;
    phone = on;
    auto* props = settings.getUserSettings();
    phoneTools = props->getBoolValue ("movilPaleta", true);
    phoneChannel = props->getBoolValue ("movilCanal", true);
    palette.setForFingers (on);
    canvas.phone = on;
    if (on)
    {
        setPaletteFloating (false);
        mixerCompact = MixerStrip::compact = false;
        if (! props->containsKey ("ayudaTactil")) // (de entrada: el dedo tapa la nota)
        {
            canvas.touchAid.mode = TouchAid::Magnifier;
            canvas.touchAid.zoom = 1.6f;
            canvas.touchAid.lensSize = 150.0f;
        }
    }
   #if JUCE_WASM
    EM_ASM ({ Module.juceTouchAid = $0; if (Module.mscSetPhone) Module.mscSetPhone ($1); }, canvas.touchAid.mode != TouchAid::Off ? 1 : 0, on ? 1 : 0);
   #endif
    phoneKeys = false;
    viewport.setScrollBarsShown (! on, false, true, false);
    mixerViewport.setScrollBarsShown (false, ! on, false, true);
    // El menú, en la columna
    if (auto* w = findParentComponentOfClass<juce::DocumentWindow>()) w->setMenuBar (on ? nullptr : this);
    for (auto* s : strips) s->resized();
    applyTheme();
    resized();
    menuItemsChanged();
}

void MainComponent::layoutPhone (juce::Rectangle<int> r)
{
    int left = 0, right = 0; // (la cámara, en la esquina o en el borde)
   #if JUCE_WASM
    left = EM_ASM_INT ({ return Module.mscInset ? Module.mscInset (0) : 0; });
    right = EM_ASM_INT ({ return Module.mscInset ? Module.mscInset (1) : 0; });
   #endif
    phoneBar.setBounds (r.removeFromLeft (PhoneBar::width + left));
    r.removeFromRight (right);
    mixerTitle = scoreTitle = {};
    const bool scoreVisible = showScore || ! showMixer;
    const bool channel = scoreVisible && phoneChannel && ! strips.isEmpty() && r.getWidth() > 560;
    auto placeScaled = [] (juce::Component& c, juce::Rectangle<int> area, double zoom)
    {
        c.setTransform ({});
        c.setBounds (area.withSize (juce::roundToInt (area.getWidth() / zoom), juce::roundToInt (area.getHeight() / zoom)).withPosition (0, 0));
        c.setTransform (juce::AffineTransform::scale ((float) zoom).translated ((float) area.getX(), (float) area.getY()));
    };
    if (channel)
        placeScaled (mixerViewport, r.removeFromRight (MixerStrip::width), 1.0);
    else if (! scoreVisible)
    {
        // El mezclador entero, en el sitio de la partitura
        placeScaled (master, r.removeFromRight (MasterStrip::width), 1.0);
        placeScaled (mixerViewport, r, 1.0);
    }
    mixerViewport.setVisible (channel || ! scoreVisible);
    master.setVisible (! scoreVisible);
    mixerCompactButton.setVisible (false);
    hScroll.setVisible (false);
    viewTabs.setVisible (false);
    ruler.setVisible (scoreVisible);
    viewport.setVisible (scoreVisible && ! pianoRollView);
    pianoRoll.setVisible (scoreVisible && pianoRollView);
    paletteHolder.setVisible (scoreVisible && phoneTools);
    if (scoreVisible)
    {
        if (phoneTools)
            paletteHolder.setBounds (r.removeFromLeft (juce::roundToInt (palette.dockedWidthForHeight (juce::roundToInt (r.getHeight() / paletteScale())) * paletteScale())));
        previewArea = r;
        ruler.setBounds (r.removeFromTop (22));
        viewport.setBounds (r);
        pianoRoll.setBounds (r);
    }
    else
        previewArea = r;
}

void MainComponent::refreshPhoneBar()
{
    if (! phone) return;
    PhoneBar::State s;
    s.playing = engine.isPlaying();
    s.recording = recording;
    s.tools = phoneTools;
    s.roll = pianoRollView;
    s.keys = phoneKeys;
    s.canUndo = project.canUndo();
    s.canRedo = project.canRedo();
    phoneBar.setState (s);
    // El canal de la derecha: el de la pista elegida
    if (mixerViewport.isVisible() && ! master.isVisible())
        if (const int x = project.currentTrack * MixerStrip::width; mixerViewport.getViewPositionX() != x)
            mixerViewport.setViewPosition (x, 0);
}

void MainComponent::phoneTap (PhoneBar::Button b, juce::Component&)
{
    auto* props = settings.getUserSettings();
    switch (b)
    {
        case PhoneBar::Menu:
        {
            auto m = std::make_shared<juce::PopupMenu>();
            const auto names = getMenuBarNames();
            for (int i = 0; i < names.size(); ++i) m->addSubMenu (names[i], getMenuForIndex (i, names[i]));
            showPhoneMenu (m);
            break;
        }
        case PhoneBar::Play:
            if (recording) transport.onRecord();
            else if (engine.isPlaying()) transport.onStop();
            else transport.onPlay();
            break;
        case PhoneBar::File: invoke (cmdOpen); break;
        case PhoneBar::Tools:
            phoneTools = ! phoneTools;
            props->setValue ("movilPaleta", phoneTools);
            resized();
            break;
        case PhoneBar::Undo: invoke (cmdUndo); break;
        case PhoneBar::Redo: invoke (cmdRedo); break;
        case PhoneBar::Roll: invoke (cmdViewPianoRoll); break;
        case PhoneBar::Keys:
            phoneKeys = ! phoneKeys;
           #if JUCE_WASM
            EM_ASM ({ if (Module.mscShowKeys) Module.mscShowKeys ($0); }, phoneKeys ? 1 : 0);
           #endif
            break;
        case PhoneBar::count: break;
    }
    refreshPhoneBar();
}

void MainComponent::phoneHold (PhoneBar::Button b, juce::Component&)
{
    if (b == PhoneBar::Play) { if (! recording) transport.onRecord(); refreshPhoneBar(); return; }
    if (b != PhoneBar::File) return;
    showPhoneMenu (std::make_shared<juce::PopupMenu> (getMenuForIndex (0, getMenuBarNames()[0])));
}

void MainComponent::showPhoneMenu (std::shared_ptr<juce::PopupMenu> menu, std::vector<std::shared_ptr<juce::PopupMenu>> from)
{
    constexpr int backId = 0x6200, firstSub = 0x6201;
    juce::PopupMenu shown;
    std::vector<std::shared_ptr<juce::PopupMenu>> subs;
    if (! from.empty())
    {
        shown.addItem (backId, txt ("‹ Volver"));
        shown.addSeparator();
    }
    // Lo que no cabe de alto, en otra página («Más»): con el dedo no se puede desplazar un menú
    constexpr int rowH = 38, lineH = 14;
    int room = getHeight() - 24 - (from.empty() ? 0 : rowH + lineH), need = 0;
    for (juce::PopupMenu::MenuItemIterator it (*menu); it.next();) need += it.getItem().isSeparator ? lineH : rowH;
    std::shared_ptr<juce::PopupMenu> rest;
    for (juce::PopupMenu::MenuItemIterator it (*menu); it.next();)
    {
        auto& item = it.getItem();
        const int h = item.isSeparator ? lineH : rowH;
        if (rest == nullptr && need > room && h > room - rowH) rest = std::make_shared<juce::PopupMenu>();
        if (rest != nullptr) { rest->addItem (item); continue; }
        room -= h;
        need -= h;
        if (item.subMenu == nullptr) { shown.addItem (item); continue; }
        shown.addItem (firstSub + (int) subs.size(), item.text + txt ("  ›"), item.isEnabled, item.isTicked);
        subs.push_back (std::make_shared<juce::PopupMenu> (*item.subMenu));
    }
    if (rest != nullptr)
    {
        shown.addItem (firstSub + (int) subs.size(), txt ("Más  ›"));
        subs.push_back (rest);
    }
    shown.setLookAndFeel (&getLookAndFeel());
    shown.showMenuAsync (juce::PopupMenu::Options().withTargetScreenArea (phoneBar.getScreenBounds().withHeight (1)).withStandardItemHeight (38),
                         [safe = juce::Component::SafePointer<MainComponent> (this), menu, from, subs] (int id)
    {
        if (safe == nullptr || id == 0) return;
        auto path = from;
        if (id == backId) { const auto last = path.back(); path.pop_back(); safe->showPhoneMenu (last, path); }
        else if (id >= firstSub && id < firstSub + (int) subs.size()) { path.push_back (menu); safe->showPhoneMenu (subs[(size_t) (id - firstSub)], path); }
        else safe->menuItemSelected (id, 0);
    });
}

void MainComponent::resized()
{
    auto r = getLocalBounds();
    toast.setBounds (getWidth() - 440, 70, 420, 58);
    {
        const int w = juce::jmin (520, getWidth() - 20);
        shareNotice.setBounds (getWidth() - w - 20 + (w < 520 ? 10 : 0), 134, w, 66);
        soundNotice.setBounds (shareNotice.getBounds().translated (0, 72));
        placeNotices();
    }

    if (const bool want = wantsPhone(); want != phone)
        juce::MessageManager::callAsync ([safe = juce::Component::SafePointer<MainComponent> (this)] { if (safe != nullptr) safe->setPhone (safe->wantsPhone()); });
    phoneBar.setVisible (phone);
    for (auto* c : std::initializer_list<juce::Component*> { &transport, &status, &shareBadge, &midiBadge, &liveBadge })
        c->setVisible (! phone);
    if (phone)
    {
        lockBadge.setVisible (false);
        layoutPhone (r);
        if (previewView != nullptr) previewView->setBounds (previewArea);
        layoutTracks();
        refreshPhoneBar();
        repaint();
        return;
    }

    // Cada zona con su tamaño (Ctrl+rueda sobre ella): se dibuja a escala
    auto placeScaled = [] (juce::Component& c, juce::Rectangle<int> area, double zoom)
    {
        c.setBounds (0, 0, juce::roundToInt (area.getWidth() / zoom), juce::roundToInt (area.getHeight() / zoom));
        c.setTransform (juce::AffineTransform::scale ((float) zoom).translated ((float) area.getX(), (float) area.getY()));
    };
    placeScaled (transport, r.removeFromTop (juce::roundToInt (transport.currentHeight() * toolbarZoom)), toolbarZoom);
    {
        auto bar = r.removeFromBottom (20);
        liveBadge.setBounds (bar.removeFromRight (liveBadge.isLive() ? 160 : 34));
        if (lockBadge.isVisible())
            lockBadge.setBounds (bar.removeFromRight (24));
        shareBadge.setBounds (bar.removeFromRight (30));
        midiBadge.setBounds (bar.removeFromRight (30));
        status.setBounds (bar);
        midiNotice.place();
    }

    mixerTitle = {};
    if (showMixer)
    {
        const int stripsHeight = mixerCompact ? MixerStrip::compactHeight + 2 : mixerHeight - titleHeight;
        auto mixer = r.removeFromBottom (juce::roundToInt (stripsHeight * mixerZoom) + titleHeight);
        mixerTitle = mixer.removeFromTop (titleHeight);
        mixerCompactButton.setBounds (mixerTitle.withLeft (mixerTitle.getRight() - titleHeight - 14));
        placeScaled (master, mixer.removeFromRight (juce::roundToInt ((mixerCompact ? MasterStrip::compactWidth : MasterStrip::width) * mixerZoom)), mixerZoom);
        placeScaled (mixerViewport, mixer, mixerZoom);
        if (showScore) r.removeFromBottom (3);
    }
    mixerViewport.setVisible (showMixer);
    mixerCompactButton.setVisible (showMixer);
    master.setVisible (showMixer);

    scoreTitle = {};
    const bool scoreVisible = showScore || ! showMixer;
    for (auto* c : std::initializer_list<juce::Component*> { &ruler, &hScroll, &viewTabs })
        c->setVisible (scoreVisible);
    // La partitura o el piano roll: en el mismo sitio, con la misma regla y el mismo desplazamiento
    viewport.setVisible (scoreVisible && ! pianoRollView);
    pianoRoll.setVisible (scoreVisible && pianoRollView);
    if (scoreVisible)
    {
        // La franja de la partitura: como parte de la botonera de arriba; en ella, las dos pestañas
        scoreTitle = r.removeFromTop (titleHeight);
        viewTabs.setBounds (scoreTitle);
        if (paletteWindow == nullptr)
        {
            paletteHolder.setVisible (true);
            // Columna fija a la izquierda, a todo el alto: nunca tapa la partitura
            const int w = juce::roundToInt (palette.dockedWidthForHeight (juce::roundToInt (r.getHeight() / paletteScale())) * paletteScale());
            paletteHolder.setBounds (r.removeFromLeft (w));
        }
        previewArea = r;
        hScroll.setBounds (r.removeFromBottom (14));
        ruler.setBounds (r.removeFromTop (22));
        viewport.setBounds (r);
        pianoRoll.setBounds (r);
    }
    else
    {
        previewArea = r;
        if (paletteWindow == nullptr)
            paletteHolder.setVisible (false);
    }
    // Lo que se escucha sin abrir ocupa el sitio de la partitura y nada más: el mezclador y la paleta se quedan
    if (previewView != nullptr)
        previewView->setBounds (previewArea);
    layoutTracks();
    repaint();
}

void MainComponent::layoutTracks()
{
    const int width = viewport.getMaximumVisibleWidth();
    // Siempre queda papel debajo de la última pista (doble clic: pista nueva; soltar ahí: pista nueva)
    tracksArea.setSize (width, juce::jmax (canvas.totalHeight() + 60, viewport.getMaximumVisibleHeight()));
    tracksArea.resized();

    int x = 0;
    const int h = mixerCompact ? MixerStrip::compactHeight
                               : juce::jmax (120, mixerViewport.getHeight() - (mixerContent.getWidth() > mixerViewport.getWidth() ? 12 : 0));
    for (auto* s : strips)
    {
        s->setBounds (x, 0, MixerStrip::width, h);
        x += MixerStrip::width;
    }
    mixerContent.setSize (juce::jmax (x, 1), h);
    updateScrollBar();
}

void MainComponent::TracksArea::resized()
{
    owner.canvas.setBounds (getLocalBounds());
}

//==============================================================================
void MainComponent::changeListenerCallback (juce::ChangeBroadcaster*)
{
    if (pianoRollView)
        viewTabs.repaint(); // (el nombre de la pista que enseña)
    if (project.takeFullChange())
        projectChanged();
    else
        levelsChanged();
}

void MainComponent::levelsChanged()
{
    // Moviendo un mando del mezclador: que suene ya, y solo la franja de esa pista. El resto (partitura, paleta,
    // barra...) no cambia; al parar de mover se repasa todo, por si acaso (el candado del sonido grabado...)
    if (live.isSharing()) liveScoreDue = true;
    ++changeCount;
    lastChangeTime = juce::Time::getMillisecondCounter();
    if (firstUnsavedChangeTime == 0)
        firstUnsavedChangeTime = lastChangeTime;
    if (! guestPlaying)
        engine.updateSequence (project.song);
    for (auto* s : strips) s->refreshLevels();
    fullRefreshDue = lastChangeTime + 300;
}

void MainComponent::projectChanged()
{
    if (live.isSharing()) liveScoreDue = true;
    ++changeCount;
    fullRefreshDue = 0;
    lastChangeTime = juce::Time::getMillisecondCounter();
    if (firstUnsavedChangeTime == 0)
        firstUnsavedChangeTime = lastChangeTime;
    if (knownStructure != project.structureVersion)
    {
        knownStructure = project.structureVersion;
        for (auto it = editorWindows.begin(); it != editorWindows.end();)
        {
            if (project.song.findTrack (it->first) == nullptr) it = editorWindows.erase (it);
            else ++it;
        }
        for (auto it = insertWindows.begin(); it != insertWindows.end();)
        {
            if (project.song.findTrack (it->first.first) == nullptr) it = insertWindows.erase (it);
            else ++it;
        }
        if (! guestPlaying) // mientras suena lo de quien miro, sus pistas siguen en el motor
            engine.syncTracks (project.song, true);
        rebuildTrackPanels();
    }

    if (! guestPlaying)
        engine.updateSequence (project.song);
    if (auto* t = project.track())
        engine.setLiveTrack (t->id, engine.channelFor (*t));

    for (auto* s : strips) s->refresh();
    palette.refresh();
    stepPanel.refresh();
    transport.refresh (transportState());
    // "Al escribir, llevar el cursor de reproducción a la nota"
    if (project.cursorTick != lastCursorTick)
    {
        lastCursorTick = project.cursorTick;
        if (project.options.playFollowsEdit && ! engine.isPlaying() && ! recording)
            project.playTick = project.cursorTick;
    }
    if (! engine.isPlaying())
        transport.setPosition (project.playTick);

    layoutTracks();
    canvas.repaint();
    ruler.repaint();
    updateTitle();
    updateStatus();
    updateFloatingWindows();
    menuItemsChanged();
}

void MainComponent::rebuildTrackPanels()
{
    strips.clear();
    for (int i = 0; i < (int) project.song.tracks.size(); ++i)
        mixerContent.addAndMakeVisible (strips.add (new MixerStrip (project, actions, i)));
    applyMixerTint();
    layoutTracks();
}

void MainComponent::updateScrollBar()
{
    const double total = juce::jmax ((double) project.song.endTick() + project.song.ticksPerMeasure() * 8,
                                     canvas.scrollTick + canvas.visibleTicks() * 1.5);
    hScroll.setRangeLimits (0.0, total, juce::dontSendNotification);
    hScroll.setCurrentRange (canvas.scrollTick, canvas.visibleTicks(), juce::dontSendNotification);
}

void MainComponent::scrollBarMoved (juce::ScrollBar*, double start)
{
    canvas.scrollTick = juce::jmax (0.0, start);
    canvas.repaint();
    ruler.repaint();
    if (pianoRollView) pianoRoll.repaint();
}

void MainComponent::updateTitle()
{
    juce::String title ("MIDI Score Recording Session - ");
    title << (project.file.existsAsFile() ? project.file.getFileName() : txt ("Sin título"));
    if (cloudWork.path.isNotEmpty())
        title << (cloudWork.owner == cloudWorkMe ? txt (" (en tu nube)") : txt (" (de ") + cloudWork.owner + ")");
    transport.setCloudWork (cloudWork.path.isNotEmpty() && cloudWork.owner == cloudWorkMe);
    if (project.dirty)
        title << " *";
    if (onTitleChanged)
        onTitleChanged (title);
}

void MainComponent::updateStatus()
{
    const auto& song = project.song;
    juce::String text;
    if (auto* t = project.track())
        text << (project.currentTrack + 1) << " - " << t->name << "  |  ";

    text << "Cursor: " << song.formatPosition (project.cursorTick)
         << "  |  Figura: " << notation::durationName (project.inputLength());

    if (project.measures.active())
        text << txt ("  |  Compases ") << (project.measures.from + 1) << "-" << (project.measures.to + 1) << " seleccionados";
    else if (! project.selection.empty())
    {
        if (project.selection.size() == 1)
            project.forEachSelected ([&] (Track& t, Note& n)
            {
                text << txt ("  |  Selección: ") << percussion::noteLabel (t, n.pitch, song.keyFifths, n.spelling)
                     << " (" << notation::durationName (percussion::writtenLength (song, t, n)) << ", vel. " << juce::jlimit (1, 127, project.song.playedVelocity (t, n, project.song.playContext (t))) << ")"; // (la que suena, no la que guarda bajo una dinámica)
            });
        else
            text << txt ("  |  Selección: ") << (int) project.selection.size() << " notas";
    }

    if (recording) text << "  |  GRABANDO";
    if (stepMode) text << "  |  Paso a paso (teclado MIDI)";
    text << "  |  " << (project.pianoMode ? txt ("Teclado: piano, octava ") + juce::String (project.pianoOctave)
                                          : txt ("Teclado: letras"))
         << txt ("  |  F1: atajos")
         << txt ("  |  Versión ") << JUCE_APPLICATION_VERSION_STRING;
    if (soundFontFetched > 0.0) // (en segundo plano, como las publicaciones)
        text << txt ("  |  Bajando los sonidos SF2: ") << juce::roundToInt (soundFontFetched * 100.0) << " %";
    if (statusNotice.isNotEmpty())
    {
        if (juce::Time::getMillisecondCounter() < statusNoticeUntil)
            text = statusNotice + "  |  " + text;
        else
            statusNotice.clear();
    }
    status.setText (text, juce::dontSendNotification);
}

TransportBar::State MainComponent::transportState() const
{
    return { engine.isPlaying() && ! guestPlaying, paused, recording, stepMode, loopPlaying };
}

bool MainComponent::instrumentPreview()
{
    // Sonando la obra, apagada de fábrica cada vez (se oye ya con el instrumento nuevo); parada, como se dejó
    return engine.isPlaying() ? previewWhilePlaying : settings.getUserSettings()->getBoolValue ("preescucha", true);
}

void MainComponent::setInstrumentPreview (bool on)
{
    if (engine.isPlaying())
    {
        previewWhilePlaying = on;
        return;
    }
    settings.getUserSettings()->setValue ("preescucha", on);
    settings.saveIfNeeded();
}

void MainComponent::timerCallback()
{
    if (previewWhilePlaying && ! engine.isPlaying())
        previewWhilePlaying = false;
    applog::alive(); // para el vigilante del registro: la ventana responde
    refreshPhoneBar();
    keepMidiOpen();
    // De vuelta en el programa: el teclado que tenía otro, quizá ya esté libre
    if (const bool front = juce::Process::isForegroundProcess(); front != wasInFront)
    {
        wasInFront = front;
        if (front) retryRefusedMidi();
    }
    // Lo que ha llegado de otro equipo ya se está usando: el aviso sobra
    if (shareNotice.isVisible() && shareNoticeIsPut && (engine.isPlaying() || deviceShare == nullptr || deviceShare->changedAfterTaking()))
        shareNotice.hide();
    if (heldToggleKey != 0 && ! juce::KeyPress::isKeyCurrentlyDown (heldToggleKey))
        heldToggleKey = 0; // soltada: la próxima pulsación vuelve a valer
    if (lockHovered)
        updateLockSheen(); // el reflejo sobre lo que cubre el audio grabado
    // Sonido grabado: tras un cambio (con el ratón suelto), ¿sigue valiendo? ¿cambió la tarjeta?
    if (! engine.isRenderingOffline()
        && ((changeCount != renderCheckedChange && juce::Time::getMillisecondCounter() - lastChangeTime > 250
             && ! juce::Desktop::getInstance().getMainMouseSource().isDragging())
            || (renderInEngine != nullptr && std::abs (renderInEngine->rate - engine.currentSampleRate()) >= 1.0)))
        refreshRenderedSound();
    // La obra de tu nube que no se pudo subir al guardar: se reintenta cada minuto
    {
        static juce::uint32 lastCloudTry = 0;
        const auto now = juce::Time::getMillisecondCounter();
        if (cloudPending && ! cloudUploading && now - lastCloudTry > 60000)
        {
            lastCloudTry = now;
            uploadCloudWork();
        }
    }
    // En directo: la obra se manda un poco después de dejar de cambiarla
    if (liveScoreDue && juce::Time::getMillisecondCounter() - lastChangeTime > 600)
        sendLiveScore();
    autosaveIfNeeded();
    // En directo: con qué cuenta de Social y desde qué aparato (para verte a ti mismo como tú en los demás)
    // (el aparato, siempre: quien te mira ve desde dónde emites, aunque no hayas conectado la cuenta)
    if (++accountTicks % 150 == 1)
        live.setAccount (settingsSync != nullptr ? settingsSync->account() : juce::String(), SettingsSync::deviceName());
    // Compartiendo: ¿has hecho algo aquí? (un clic o un toque, un cambio en la obra, el teclado MIDI, dar
    // a Reproducir): quien te mira puede seguirte de una sesión tuya a otra (PC, iPad...)
    if (live.isSharing())
    {
        juce::int64 lastDown = 0;
        for (auto& src : juce::Desktop::getInstance().getMouseSources())
            lastDown = juce::jmax (lastDown, src.getLastMouseDownTime().toMilliseconds());
        const auto midi = engine.midiActivity.in.load();
        if (lastDown != activitySeen.mouse || changeCount != activitySeen.change || midi != activitySeen.midi || engine.isPlaying() != activitySeen.playing)
        {
            const bool first = activitySeen.mouse == -1;
            activitySeen = { lastDown, changeCount, midi, engine.isPlaying() };
            if (! first)
                live.markActive();
        }
    }
   #if JUCE_WINDOWS || JUCE_LINUX
    // Las ventanas que se abren (paleta, diálogos, avisos...): por encima de la principal, pero no de otras
    // aplicaciones, y se minimizan con ella
    if (renderCheckTicks++ % 6 == 0)
        style::keepAboveMainWindow(); // 5 veces por segundo: unas pocas llamadas al sistema
   #endif
   #if JUCE_WINDOWS
    // Las ventanas que se abren (paleta, diálogos...), con el mismo dibujo que la principal
    if (renderCheckTicks % 30 == 0 && ! settings.getUserSettings()->getBoolValue ("dibujoTarjeta", true))
        applyRenderingEngine();
   #endif
    {
        const auto now = juce::Time::getMillisecondCounter();
        if (fullRefreshDue != 0 && now >= fullRefreshDue)
            projectChanged();
        if (themeApplyDue && themeApplyCost > slowTheme)
        {
            // (con el dedo puesto no: tras un dibujo largo, los movimientos que esperan parecerían una pausa)
            if (now - lastThemeRequest >= 200 && ! juce::Desktop::getInstance().getMainMouseSource().isDragging())
            {
                themeApplyDue = false;
                lastThemeApply = now;
                applyTheme();
            }
        }
        else if (themeApplyDue && now - lastThemeApply >= 66)
            requestApplyTheme();
    }
    if (themeSaveDue != 0 && juce::Time::getMillisecondCounter() >= themeSaveDue)
    {
        themeSaveDue = 0;
        (themeEditor != nullptr ? themeEditor->chosenTheme() : themeToKeep()).saveTo (stateFile ("tema.json"), false, themeImagesFolder());
    }
    if (statusNotice.isNotEmpty() && juce::Time::getMillisecondCounter() >= statusNoticeUntil)
        updateStatus();

    sendLiveGestureAndPlayback();
    const bool playing = engine.isPlaying() && ! guestPlaying; // lo que suena de quien miro no mueve lo mío
    // Con la tele escuchando, lo que se ve va retrasado lo que tarda en sonar allí
    const double tvDelay = guestPlaying ? 0.0 : castDelay();
    bool shownPlaying = playing;
    double shownPos = 0.0;
    if (tvDelay > 0.0)
        shownPos = engine.delayedPosition (tvDelay, shownPlaying);
    else if (playing)
        shownPos = engine.positionTicks();
    if (shownPlaying && ! playing)
    {
        // Ya parado aquí, pero la tele aún suena lo último: el cursor sigue hasta que acabe
        transport.setPosition (shownPos);
        canvas.repaintPlayhead (shownPos);
        ruler.repaint();
    }
    if (playing)
    {
        const double pos = shownPlaying ? shownPos : engine.positionTicks();
        transport.setPosition (pos);

        if (project.options.followNotes
            && (pos > canvas.scrollTick + canvas.visibleTicks() * 0.92 || pos < canvas.scrollTick))
        {
            canvas.scrollTick = juce::jmax (0.0, pos - canvas.visibleTicks() * 0.05);
            updateScrollBar();
            canvas.repaint();
        }
        else
            canvas.repaintPlayhead (pos); // solo la franja que cambia (cursor y notas que suenan)
        ruler.repaint();

        // Fin de la canción (al grabar se sigue hasta que se pulse Parar)
        // (lo de otro, en directo o de Social, lo para quien lo hace sonar: no el final de mi obra)
        if (! recording && ! loopPlaying && ! guestPlaying && engine.positionTicks() > project.song.endTick() + project.song.ticksPerMeasure())
            stopPlayback();
    }

    if (playing != wasPlaying)
    {
        wasPlaying = playing;
        transport.refresh (transportState());
        if (! playing)
        {
            transport.setPosition (project.playTick);
            canvas.repaint();
            ruler.repaint();
        }
    }

    for (auto* s : strips) s->updateMeter();
    master.updateMeter();

    // Las ventanas flotantes se ocultan cuando se usa otro programa o hay un diálogo abierto. Con el
    // editor de temas (también bloquea lo de detrás) la paleta se queda, para ver cómo cambia; y con Nube /
    // Social (o abriendo una obra de ahí), también: al escuchar una obra no desaparece nada de lo tuyo.
    auto* modal = juce::ModalComponentManager::getInstance();
    const bool dialog = modal->getNumModalComponents() > 0;
    bool keepPalette = dialog;
    for (int i = 0; i < modal->getNumModalComponents(); ++i)
        keepPalette = keepPalette && modal->getModalComponent (i) == themeWindow.get();
    keepPalette = keepPalette || libraryWindow != nullptr || openingWindow != nullptr;
    const bool app = juce::Process::isForegroundProcess();
    for (auto* w : { paletteWindow.get(), stepWindow.get(), midiListWindow.get() })
    {
        const bool show = app && (! dialog || (keepPalette && w == paletteWindow.get()));
        if (w != nullptr && w->isVisible() != show)
        {
            w->setVisible (show);
            if (show && dialog) // (al mostrarse se pone delante: la ventana con la que se está, encima)
                if (auto* top = modal->getModalComponent (0))
                    top->toFront (false);
        }
    }
}

//==============================================================================
void MainComponent::pasteChecked()
{
    if (! project.canPaste())
        return;
    const auto check = project.checkPaste();
    if (project.pastingMeasures() || (! check.overlap && ! check.otherInstrument))
    {
        project.paste();
        return;
    }
    const int pref = settings.getUserSettings()->getIntValue ("pegarSobreNotas", 0);
    if (pref == 1 || pref == 2)
    {
        project.paste (pref == 2 ? Project::PasteMode::NewTracks : Project::PasteMode::Over);
        return;
    }

    auto form = std::make_unique<Form>();
    juce::String why;
    if (check.overlap)
        why << txt (check.tracks > 1 ? "Ya hay notas en esa zona de alguna de las pistas donde se va a pegar."
                                     : "Ya hay notas en esa zona de la pista donde se va a pegar.");
    if (check.otherInstrument)
        why << (why.isEmpty() ? "" : "\n")
            << txt (check.tracks > 1 ? "Lo copiado es de otros instrumentos que las pistas donde se va a pegar."
                                     : "Lo copiado es de otro instrumento que la pista donde se va a pegar.");
    form->addNote (why);
    form->addRadio ("modo", txt ("Pegar"),
                    { txt (check.tracks > 1 ? "Encima, en esta pista y las siguientes (mezclado con lo que hay)"
                                            : "Encima, en esta pista (mezclado con lo que hay)"),
                      txt (check.tracks > 1 ? "En pistas nuevas, tras la del cursor (con los instrumentos de donde se copió)"
                                            : "En una pista nueva, tras la del cursor (con el instrumento de donde se copió)") },
                    1);
    form->addCheck ("siempre", txt ("Hacer siempre esto y no volver a preguntar (se cambia en Configuración › Edición)"), false);
    Form::show (std::move (form), txt ("Pegar"), [this] (Form& f)
    {
        const bool asNew = f.getInt ("modo") == 1;
        if (f.getBool ("siempre"))
            settings.getUserSettings()->setValue ("pegarSobreNotas", asNew ? 2 : 1);
        project.paste (asNew ? Project::PasteMode::NewTracks : Project::PasteMode::Over);
    });
}

//==============================================================================
void MainComponent::toggleLoopPlayback()
{
    stopGuestPlayback();
    if (engine.isPlaying() && loopPlaying)
    {
        stopPlayback();
        return;
    }
    if (! project.song.hasLoop())
    {
        statusNotice = txt ("Primero marca el bucle en la regla: Ctrl+clic = principio, Alt+clic = final (o Ctrl+arrastrar)");
        statusNoticeUntil = juce::Time::getMillisecondCounter() + 8000;
        updateStatus();
        return;
    }
    if (engine.isPlaying() || recording)
        stopPlayback();
    paused = false;
    pausedAt = -1;
    loopPlaying = true;
    lastPlayWasLoop = true;
    engine.updateSequence (project.song);
    engine.setLoop (project.song.loopStart, project.song.loopEnd);
    engine.play (project.song.loopStart);
    canvas.ensureTickVisible (project.song.loopStart);
    transport.refresh (transportState());
    updateStatus();
}

void MainComponent::openLinkedWork (const library::Entry& e, bool autoplay, bool quiet)
{
    openedFromLink = true;
    applog::write ("Enlace: abrir " + e.owner + "/" + e.path);
    // Quien llega a escuchar: con la flecha (sin la ventana de entrada por pasos encima)
    project.tool = Tool::Select;
    project.notifyChanged (false);
    updateFloatingWindows();
    statusNotice = txt ("Abriendo «") + e.name() + txt ("» de ") + e.owner + "...";
    statusNoticeUntil = juce::Time::getMillisecondCounter() + 15000;
    updateStatus();
    configureShareClient();
    const auto dest = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("msrs-enlace")
                          .getChildFile (juce::File::createLegalFileName (e.name()));
    juce::Component::SafePointer<MainComponent> safe (this);
    library::Entry byPath = e; // sin sha: la última versión, por su ruta
    byPath.sha = {};
    themeShareClient.download (byPath, dest, [safe, e, dest, autoplay, quiet] (bool ok, juce::String error)
    {
        if (safe == nullptr || (quiet && ! ok)) return;
        if (! ok)
        {
            safe->showError ("No se pudo abrir la obra del enlace",
                             txt ("«") + e.name() + txt ("» de ") + e.owner + txt (": ") + (error.isNotEmpty() ? error : txt ("no está (o ya no está) publicada.")));
            return;
        }
        safe->maybeSave ([safe, e, dest, autoplay, quiet] // lo que hubiera sin guardar, primero
        {
        if (safe == nullptr) return;
        {
            const juce::ScopedValueSetter<bool> keep (safe->keepThemeOnce, quiet); // (la de ejemplo, al empezar: con el tema de quien empieza)
            safe->openFile (dest);
        }
        if (safe->project.file != dest && ! dest.hasFileExtension (".mid;.midi"))
            return;
        safe->cloudWork = e;
        safe->cloudWorkMe = safe->themeShareClient.me;
        safe->updateTitle();
        // Con su sonido grabado: en modo escucha (suena como en el equipo de quien la hizo)
        if (safe->project.song.rendered != nullptr)
        {
            safe->renderFromOthers = e.owner != safe->themeShareClient.me || safe->themeShareClient.me.isEmpty();
            safe->setListeningMode (true);
            safe->refreshRenderedSound();
        }
        // Se escucha con el Reproducir de siempre (en la web, ese toque es el que deja sonar)
        safe->statusNotice = txt ("«") + e.name() + txt ("» de ") + e.owner + txt (": pulsa Reproducir para escucharla");
        safe->statusNoticeUntil = juce::Time::getMillisecondCounter() + 20000;
        safe->updateStatus();
        juce::ignoreUnused (autoplay);
        });
    });
}

void MainComponent::startPlayback()
{
    // Su sonido grabado: si se está preparando, empieza en cuanto esté (y no con otros sonidos antes)
    if (project.song.rendered != nullptr)
    {
        if (renderCheckedChange != changeCount)
            refreshRenderedSound();
        if (renderInEngine == nullptr && renderDecodingFor != nullptr)
        {
            playWhenRenderReady = true;
            statusNotice = txt ("Preparando su sonido grabado...");
            statusNoticeUntil = juce::Time::getMillisecondCounter() + 4000;
            updateStatus();
            return;
        }
    }
    applog::doing ("Reproducir desde " + juce::String (project.playTick));
    const bool silent = engine.deviceManager.getCurrentAudioDevice() == nullptr;
    const Working working (txt ("No hay salida de audio: buscando otra..."), silent); // (se prueban una a una)
    if (juce::String chosen; silent && engine.ensureOutputDevice (chosen))
    {
        // La que había ya no está (se desconectó): suena por otra, la de menos latencia, y se dice
        applog::write ("Sin salida de audio al reproducir: elegida sola " + chosen);
        autoChosenOutput = chosen;
        statusNotice = txt ("No había salida de audio: suena por ") + chosen;
        statusNoticeUntil = juce::Time::getMillisecondCounter() + 9000;
        updateStatus();
    }
    if (engine.deviceManager.getCurrentAudioDevice() == nullptr)
    {
        // Sin salida de audio no suena nada (ni avanza): decirlo, en vez de no hacer nada
        applog::write ("No hay salida de audio elegida");
        statusNotice = txt ("No hay salida de audio: elígela en Configuración › Audio y dispositivos");
        statusNoticeUntil = juce::Time::getMillisecondCounter() + 9000;
        updateStatus();
        showConfig ("audio");
        return;
    }
    stopGuestPlayback(); // si sonaba lo de quien miro, ahora suena lo mío
    // Reproducir normal: sin bucle (salvo al seguir tras una pausa en bucle)
    if (! (paused && loopPlaying))
        loopPlaying = false;
    if (loopPlaying && project.song.hasLoop())
        engine.setLoop (project.song.loopStart, project.song.loopEnd);
    else
    {
        loopPlaying = false;
        engine.setLoop (0, 0);
    }
    if (paused && pausedAt >= 0)
    {
        engine.updateSequence (project.song);
        engine.play ((int) pausedAt);
        paused = false;
        pausedAt = -1;
    }
    else
    {
        playStartTick = project.playTick;
        engine.updateSequence (project.song);
        engine.play (playStartTick);
    }
    lastPlayWasLoop = loopPlaying;
    transport.refresh (transportState());
    updateStatus();
}

void MainComponent::togglePlay()
{
    // Espacio: vuelve a sonar como la última vez (normal o en bucle, si el bucle sigue marcado)
    if (guestPlaying) { stopGuestPlayback(); startPlayback(); return; }
    if (engine.isPlaying()) stopPlayback();
    else if (lastPlayWasLoop && project.song.hasLoop() && ! paused) toggleLoopPlayback();
    else startPlayback();
}

void MainComponent::stopPlayback()
{
    if (guestPlaying)
    {
        stopGuestPlayback(); // Parar: también lo que sonaba de quien miro
        transport.refresh (transportState());
        return;
    }
    const double pos = engine.positionTicks();
    const bool wasRunning = engine.isPlaying();
    engine.stop();
    if (recording)
        finishRecording();

    if (wasRunning || paused)
    {
        const int beat = project.song.beatAt ((int) pos);
        const double stoppedAt = paused && pausedAt >= 0 ? pausedAt : pos;
        switch (project.options.playFrom)
        {
            case PlayFrom::Resume:
                // al llegar al final de la canción se vuelve al principio
                project.playTick = stoppedAt >= project.song.endTick() ? 0 : juce::jmax (0, (int) (stoppedAt / beat) * beat);
                break;
            case PlayFrom::LastStart: project.playTick = playStartTick; break;
            case PlayFrom::SongStart: project.playTick = 0; break;
        }
        canvas.repaint();
        ruler.repaint();
    }
    paused = false;
    pausedAt = -1;
    loopPlaying = false;
    engine.setLoop (0, 0);
    transport.refresh (transportState());
    updateStatus();
}

void MainComponent::pausePlayback()
{
    if (engine.isPlaying())
    {
        pausedAt = engine.positionTicks();
        engine.stop();
        paused = true;
    }
    else if (paused)
    {
        startPlayback();
        return;
    }
    transport.refresh (transportState());
}

void MainComponent::setPlayTick (int tick)
{
    project.playTick = juce::jmax (0, tick);
    paused = false;
    pausedAt = -1;
    transport.setPosition (project.playTick);
    canvas.ensureTickVisible (project.playTick);
    canvas.repaint();
    ruler.repaint();
    transport.refresh (transportState());
}

void MainComponent::rewindToStart()
{
    if (engine.isPlaying())
    {
        engine.stop();
        playStartTick = 0;
        engine.play (0);
        return;
    }
    setPlayTick (0);
}

void MainComponent::moveByMeasures (int delta)
{
    const auto& song = project.song;
    if (engine.isPlaying())
    {
        const int now = (int) engine.positionTicks();
        const int target = song.measureStart (juce::jmax (0, song.measureAt (now) + delta));
        engine.stop();
        engine.play (target);
        return;
    }
    // Parado: Rebobinar / Avanzar mueven el cursor de reproducción (como en Midisoft)
    const int current = song.measureAt (project.playTick);
    const int target = delta < 0 && project.playTick != song.measureStart (current) ? current : current + delta;
    setPlayTick (song.measureStart (juce::jmax (0, target)));
}

void MainComponent::toggleRecord()
{
    if (recording)
    {
        stopPlayback();
        return;
    }
    if (engine.isPlaying())
        engine.stop();

    recording = true;
    updateMetronome(); // «solo al grabar»: ahora sí
    loopPlaying = false;
    engine.setLoop (0, 0);
    recordCheckpointed = false;
    pendingNotes.clear();
    playStartTick = project.playTick;
    engine.updateSequence (project.song);
    engine.play (playStartTick, project.options.leadIn ? project.song.measureLength (project.song.measureAt (playStartTick)) : 0);
    transport.refresh (transportState());
    updateStatus();
}

void MainComponent::toggleStep()
{
    stepMode = ! stepMode;
    transport.refresh (transportState());
    updateStatus();
}

void MainComponent::handleMidiInput (const juce::MidiMessage& m, double tick, const juce::String& device)
{
    if (! m.isNoteOnOrOff())
        return;

    // (la del teclado, como si se hubiera movido entero; la de la pista se suma al saber cuál es)
    const int pitch = m.getNoteNumber() + engine.inputShiftOf (device);
    const auto& tracks = project.song.tracks;
    const bool anyRec = std::any_of (tracks.begin(), tracks.end(), [] (const Track& t) { return t.record; });

    // Un teclado con su propia pista (Entrada MIDI de la pista): a ella
    int ownTrack = -1;
    if (const auto id = device.isNotEmpty() ? engine.trackOfInput (device) : 0u; id != 0)
        for (int i = 0; i < (int) tracks.size(); ++i)
            if (tracks[(size_t) i].id == id)
                ownTrack = i;
    // Y una pista con sus teclados, solo con ellos
    auto takes = [this, &tracks, ownTrack] (int i)
    {
        return juce::isPositiveAndBelow (i, (int) tracks.size()) && (i == ownTrack || (ownTrack < 0 && ! engine.onlyOwnInputs (tracks[(size_t) i].id)));
    };

    // Pista de destino: la que tenga Rec activado, o la actual. Con "Dividir entrada en Do central",
    // lo que está por debajo del Do central va a la pista siguiente. La de un teclado propio: la suya
    // (si hay pistas con Rec, solo si lo tiene).
    auto targetTrack = [this, pitch, ownTrack, anyRec, &tracks, &takes]
    {
        if (ownTrack >= 0)
            return ! anyRec || tracks[(size_t) ownTrack].record ? ownTrack : -1;
        int target = project.currentTrack;
        for (int i = 0; i < (int) tracks.size(); ++i)
            if (tracks[(size_t) i].record && takes (i)) { target = i; break; }
        if (project.options.splitAtMiddleC && pitch < 60 && target + 1 < (int) tracks.size())
            ++target;
        return takes (target) ? target : -1;
    };

    if (recording && engine.isPlaying())
    {
        recordMidiNote (m, tick, targetTrack(), device); // (sin pista, nada)
        return;
    }

    if (stepMode && ! engine.isPlaying() && m.isNoteOn() && takes (project.currentTrack))
    {
        const double now = juce::Time::getMillisecondCounterHiRes() * 0.001;
        const bool chord = now - lastMidiNoteTime < 0.06;
        lastMidiNoteTime = now;
        const int written = m.getNoteNumber() + engine.inputShift (device, tracks[(size_t) project.currentTrack].id);
        if (written < 0 || written > 127) return;
        project.enterPitch (written, chord, m.getVelocity());
        canvas.ensureTickVisible (project.cursorTick);
    }
}

void MainComponent::recordMidiNote (const juce::MidiMessage& m, double tick, int target, const juce::String& device)
{
    const std::pair<juce::String, int> key { device, m.getNoteNumber() };
    if (m.isNoteOn())
    {
        if (target < 0 || target >= (int) project.song.tracks.size())
            return;
        const int pitch = m.getNoteNumber() + engine.inputShift (device, project.song.tracks[(size_t) target].id);
        if (pitch >= 0 && pitch <= 127)
            pendingNotes[key] = { juce::jmax ((double) playStartTick, tick), m.getVelocity(), target, pitch };
    }
    else if (auto it = pendingNotes.find (key); it != pendingNotes.end())
    {
        const auto p = it->second;
        pendingNotes.erase (it);
        writeRecordedNote (p, tick);
        project.notifyChanged();
    }
}

void MainComponent::writeRecordedNote (const PendingNote& p, double end)
{
    if (p.track >= (int) project.song.tracks.size())
        return;
    if (! recordCheckpointed)
    {
        project.checkpoint();
        recordCheckpointed = true;
    }
    int start = (int) p.start;
    const int played = juce::jmax (10, (int) (end - p.start));
    int length = played;
    // Cuantizada al grabar: el principio y el final, cada uno a su línea (así las ligadas siguen tocándose, sin pisarse)
    if (const int grid = Options::recordGrid (project.options.recordQuantize); grid > 0)
    {
        auto snap = [grid] (double t) { return (int) std::lround (t / grid) * grid; };
        start = snap (p.start);
        if (project.options.recordQuantizeEnds)
            length = juce::jmax (grid, snap (p.start + played) - start);
    }
    const auto id = project.insertNote (p.track, start, p.pitch, length, 0, false);
    if (auto& t = project.song.tracks[(size_t) p.track]; auto* n = t.findNote (id))
    {
        n->velocity = p.velocity;
        if (t.percussion != 0)
            n->hit = played; // un golpe: lo que se tarda en soltar la tecla no es su figura
    }
}

void MainComponent::finishRecording()
{
    const double end = engine.positionTicks();
    for (auto& [key, p] : pendingNotes)
        writeRecordedNote (p, end);
    pendingNotes.clear();
    recording = false;
    updateMetronome();
    project.notifyChanged (recordCheckpointed);
}

//==============================================================================
bool MainComponent::usesSoundFont (const Track& t) const
{
    if (t.usesMidiOutput()) return false;
    auto* synth = dynamic_cast<BasicSynth*> (const_cast<AudioEngine&> (engine).getProcessor (t.id));
    return synth != nullptr && synth->isRecorded();
}

juce::String MainComponent::programLabel (const Track& t, int program) const
{
    program = juce::jlimit (0, 127, program);
    const bool drums = t.channel == 10;
    const auto* kit = gmDrumKitName (validDrumKit (program));
    const auto standard = drums ? txt ("Batería ") + (kit != nullptr ? kit : "") : juce::String (gmInstrumentName (program));
    if (! usesSoundFont (t) || soundFontPresetsOf (t.id, drums).empty()) return standard;
    auto name = soundFontPresetNameOf (t.id, program, drums);
    if (name.isEmpty() && drums) name = soundFontPresetsOf (t.id, true).front().name; // (suena la primera)
    return name.isNotEmpty() ? name : standard + txt (" (no está en el SF2)");
}

juce::String MainComponent::instrumentLabel (int trackIndex) const
{
    if (trackIndex < 0 || trackIndex >= (int) project.song.tracks.size())
        return {};
    const auto& t = project.song.tracks[(size_t) trackIndex];
    if (t.usesMidiOutput())
        return t.program >= 0 ? juce::String (gmInstrumentName (t.program)) : t.midiOutputName;
    if (auto* synth = dynamic_cast<BasicSynth*> (const_cast<AudioEngine&> (engine).getProcessor (t.id)))
    {
        if (synth->isGeneralMidi()) // General MIDI interno: el instrumento de la pista
            return programLabel (t, juce::jmax (0, t.program));
        return synth->getPatch().name; // el sonido del sintetizador interno
    }
    if (auto* sampler = dynamic_cast<Sampler*> (const_cast<AudioEngine&> (engine).getProcessor (t.id)))
        return sampler->getName();
    if (auto* fm6 = dynamic_cast<Dx7Synth*> (const_cast<AudioEngine&> (engine).getProcessor (t.id)))
        return fm6->getName();
    if (auto* additive = dynamic_cast<AdditiveSynth*> (const_cast<AudioEngine&> (engine).getProcessor (t.id)))
        return additive->getName();
    return engine.instrumentName (t.id);
}

void MainComponent::showTrackSettings (int trackIndex, TrackSettings::Section section)
{
    if (trackIndex < 0 || trackIndex >= (int) project.song.tracks.size())
        return;
    if (trackWindow != nullptr)
    {
        // Ya abierta: se ha pedido desde una ventana abierta desde ella (la del sonido: «Otros
        // instrumentos...»). Esa se cierra (bloquea a la de la pista hasta cerrarse) y la de la pista
        // pasa a esa sección
        const auto id = project.song.tracks[(size_t) trackIndex].id;
        if (trackWindow->trackId == id)
            trackWindow->showSection (section);
        juce::MessageManager::callAsync ([this, id, w = trackWindow]
        {
            closeEditor (id);
            if (w != nullptr)
                if (auto* top = w->getTopLevelComponent())
                    top->toFront (true);
        });
        return;
    }
    project.setCurrentTrack (trackIndex);
    trackWindow = TrackWindow::show (project, trackWindowHost(), trackIndex, section, this);
}

juce::String MainComponent::midiAlias (const juce::String& device)
{
    const auto all = juce::JSON::parse (settings.getUserSettings()->getValue ("nombresTeclados"));
    return all.getProperty (juce::Identifier ("n" + juce::String::toHexString (device.hashCode64())), {}).toString();
}

void MainComponent::setMidiAlias (const juce::String& device, const juce::String& alias)
{
    auto all = juce::JSON::parse (settings.getUserSettings()->getValue ("nombresTeclados"));
    if (all.getDynamicObject() == nullptr)
        all = juce::var (new juce::DynamicObject());
    const juce::Identifier key ("n" + juce::String::toHexString (device.hashCode64()));
    if (alias.isEmpty() || alias == device) all.getDynamicObject()->removeProperty (key);
    else                                    all.getDynamicObject()->setProperty (key, alias);
    settings.getUserSettings()->setValue ("nombresTeclados", juce::JSON::toString (all, true));
    settings.saveIfNeeded();
}

// La transposición de cada teclado: «o,s» por su nombre, en este equipo
static std::map<juce::String, std::pair<int, int>> readInputShifts (juce::PropertiesFile& props)
{
    std::map<juce::String, std::pair<int, int>> out;
    const auto all = juce::JSON::parse (props.getValue ("transposicionTeclados"));
    if (auto* list = all.getArray())
        for (auto& e : *list)
            out[e.getProperty ("teclado", {}).toString()] = { juce::jlimit (-4, 4, (int) e.getProperty ("octavas", 0)),
                                                              juce::jlimit (-11, 11, (int) e.getProperty ("semitonos", 0)) };
    return out;
}

std::pair<int, int> MainComponent::inputShiftOf (const juce::String& device)
{
    const auto all = readInputShifts (*settings.getUserSettings());
    const auto it = all.find (device);
    return it != all.end() ? it->second : std::make_pair (0, 0);
}

void MainComponent::setInputShiftOf (const juce::String& device, int octaves, int semitones)
{
    auto all = readInputShifts (*settings.getUserSettings());
    for (auto& port : engine.keyboards.portsOf (device)) // (todos los puertos del mismo teclado)
        all[port] = { octaves, semitones };
    juce::Array<juce::var> list;
    for (auto& [name, shift] : all)
        if (shift != std::make_pair (0, 0))
        {
            auto* o = new juce::DynamicObject();
            o->setProperty ("teclado", name);
            o->setProperty ("octavas", shift.first);
            o->setProperty ("semitonos", shift.second);
            list.add (juce::var (o));
        }
    settings.getUserSettings()->setValue ("transposicionTeclados", juce::JSON::toString (juce::var (list), true));
    settings.saveIfNeeded();
    applyInputShifts();
}

void MainComponent::applyInputShifts()
{
    std::map<juce::String, int> shifts;
    for (auto& [name, shift] : readInputShifts (*settings.getUserSettings()))
        shifts[name] = shift.first * 12 + shift.second;
    engine.setInputShifts (std::move (shifts));
}

void MainComponent::showInputSettings()
{
    // Cada teclado, sus octavas y semitonos; y a qué se ajusta lo que se graba. Al momento
    struct Panel : juce::Component, private juce::Timer
    {
        struct Row : juce::Component
        {
            Row()
            {
                name.setMinimumHorizontalScale (0.8f);
                for (int i = 4; i >= -4; --i)   octaves.addItem (i > 0 ? "+" + juce::String (i) : juce::String (i), i + 5);
                for (int i = 11; i >= -11; --i) semitones.addItem (i > 0 ? "+" + juce::String (i) : juce::String (i), i + 12);
                for (auto* c : std::initializer_list<juce::Component*> { &name, &octaves, &semitones }) addAndMakeVisible (c);
            }
            void resized() override
            {
                auto r = getLocalBounds().reduced (0, 3);
                semitones.setBounds (r.removeFromRight (86));
                r.removeFromRight (10);
                octaves.setBounds (r.removeFromRight (86));
                name.setBounds (r.withTrimmedRight (8));
            }
            juce::Label name;
            juce::ComboBox octaves, semitones;
        };
        MainComponent& main;
        juce::Label keyboards, octavesTitle, semitonesTitle, none, sums, quantizeTitle, gridLabel, heard;
        juce::OwnedArray<Row> rows;
        juce::StringArray shown;
        bool filled = false;
        juce::ComboBox grid;
        juce::ToggleButton ends { txt ("También dónde acaban las notas") };

        explicit Panel (MainComponent& m) : main (m)
        {
            for (auto* l : { &keyboards, &quantizeTitle }) l->setFont (juce::FontOptions (14.0f, juce::Font::bold));
            for (auto* l : { &sums, &heard, &octavesTitle, &semitonesTitle }) l->setFont (juce::FontOptions (13.0f));
            for (auto* l : { &sums, &heard }) l->setJustificationType (juce::Justification::topLeft);
            keyboards.setText (txt ("Transposición de cada teclado"), juce::dontSendNotification);
            octavesTitle.setText (txt ("Octavas"), juce::dontSendNotification);
            semitonesTitle.setText (txt ("Semitonos"), juce::dontSendNotification);
            none.setText (txt ("(no hay teclados MIDI conectados)"), juce::dontSendNotification);
            sums.setText (txt ("Suena y se escribe ya transpuesto. Cada pista puede tener además la suya (ventana Pista, «Tocar y grabar»): "
                               "se suman. Las pistas de percusión no se transponen."), juce::dontSendNotification);
            quantizeTitle.setText (txt ("Cuantizar al grabar"), juce::dontSendNotification);
            gridLabel.setText (txt ("Ajustar a:"), juce::dontSendNotification);
            heard.setText (txt ("Las notas se escriben ya ajustadas. Mientras tocas las oyes al momento, como las tocas."), juce::dontSendNotification);
            grid.addItemList ({ txt ("No cuantizar"), txt ("Negra"), txt ("Corchea"), txt ("Corchea de tresillo"), txt ("Semicorchea"),
                                txt ("Semicorchea de tresillo"), txt ("Fusa") }, 1);
            auto& o = main.project.options;
            grid.setSelectedItemIndex (o.recordQuantize, juce::dontSendNotification);
            ends.setToggleState (o.recordQuantizeEnds, juce::dontSendNotification);
            ends.setEnabled (o.recordQuantize != 0);
            auto apply = [this]
            {
                auto& op = main.project.options;
                op.recordQuantize = juce::jmax (0, grid.getSelectedItemIndex());
                op.recordQuantizeEnds = ends.getToggleState();
                ends.setEnabled (op.recordQuantize != 0);
                main.saveOptions();
                main.menuItemsChanged();
            };
            grid.onChange = apply;
            ends.onClick = apply;
            for (auto* c : std::initializer_list<juce::Component*> { &keyboards, &octavesTitle, &semitonesTitle, &none, &sums, &quantizeTitle, &gridLabel, &grid, &ends, &heard })
                addAndMakeVisible (c);
            fill();
            startTimer (1000); // (se puede enchufar uno con esto abierto)
        }
        void timerCallback() override { fill(); }
        void fill()
        {
            juce::StringArray now, seen;
            for (auto& d : main.engine.midiInputDevices())
            {
                if (seen.contains (d.name)) continue;
                seen.addArray (main.engine.keyboards.portsOf (d.name));
                seen.add (d.name);
                now.add (d.name);
            }
            if (now == shown && filled) return;
            filled = true;
            shown = now;
            rows.clear();
            for (auto& device : shown)
            {
                auto* row = rows.add (new Row());
                const auto alias = main.midiAlias (device);
                row->name.setText (alias.isNotEmpty() ? alias : device, juce::dontSendNotification);
                const auto [o, s] = main.inputShiftOf (device);
                row->octaves.setSelectedId (o + 5, juce::dontSendNotification);
                row->semitones.setSelectedId (s + 12, juce::dontSendNotification);
                row->octaves.onChange = row->semitones.onChange = [this, device, row]
                {
                    main.setInputShiftOf (device, row->octaves.getSelectedId() - 5, row->semitones.getSelectedId() - 12);
                };
                addAndMakeVisible (row);
            }
            none.setVisible (shown.isEmpty());
            octavesTitle.setVisible (! shown.isEmpty());
            semitonesTitle.setVisible (! shown.isEmpty());
            setSize (440, 254 + 32 * juce::jmax (1, rows.size()));
            resized();
        }
        void resized() override
        {
            auto r = getLocalBounds().reduced (14, 12);
            auto head = r.removeFromTop (24);
            semitonesTitle.setBounds (head.removeFromRight (86));
            head.removeFromRight (10);
            octavesTitle.setBounds (head.removeFromRight (86));
            keyboards.setBounds (head);
            auto list = r.removeFromTop (32 * juce::jmax (1, rows.size()));
            none.setBounds (list);
            for (auto* row : rows) row->setBounds (list.removeFromTop (32));
            r.removeFromTop (6);
            sums.setBounds (r.removeFromTop (54));
            r.removeFromTop (12);
            quantizeTitle.setBounds (r.removeFromTop (24));
            auto line = r.removeFromTop (32);
            gridLabel.setBounds (line.removeFromLeft (90));
            grid.setBounds (line.reduced (0, 3).removeFromLeft (220));
            ends.setBounds (r.removeFromTop (28));
            r.removeFromTop (4);
            heard.setBounds (r.removeFromTop (40));
        }
    };
    juce::DialogWindow::LaunchOptions options;
    options.content.setOwned (new Panel (*this));
    options.dialogTitle = txt ("Teclados MIDI");
    options.dialogBackgroundColour = style::windowBackground();
    options.escapeKeyTriggersCloseButton = true;
    options.useNativeTitleBar = false;
    options.resizable = false;
    style::launchDialog (options);
}

TrackWindow::Host MainComponent::trackWindowHost()
{
    TrackWindow::Host h;
    h.changed = [this] (uint32_t id, const TrackSettings& before)
    {
        auto* t = project.song.findTrack (id);
        if (t == nullptr)
            return;
        // Lo que se oye: el programa General MIDI del sintetizador interno (con un aparato de fuera o un
        // plugin, el motor lo lee de la pista)
        if ((t->program != before.program || t->channel != before.channel) && ! t->usesMidiOutput())
            if (auto* synth = dynamic_cast<BasicSynth*> (engine.getProcessor (id)); synth != nullptr && synth->isGeneralMidi())
                synth->setGmProgram (juce::jmax (0, t->program));
        if (t->clef != before.clef || t->percussion != before.percussion)
            project.structureChanged();
        else
            project.notifyChanged (false); // (provisional: la obra no cambia hasta aplicar)
    };
    h.instruments = [this] (uint32_t id) { return instrumentSource (id); };
    h.inputDevices = [this]
    {
        juce::StringArray names;
        for (auto& d : engine.midiInputDevices())
            names.addIfNotAlreadyThere (d.name);
        return names;
    };
    h.inputActivity = [this] (const juce::String& device)
    {
        const auto d = engine.midiActivity.of (device);
        return std::make_pair (d.count, d.held.any());
    };
    h.portsOf = [this] (const juce::String& device) { return engine.keyboards.portsOf (device); };
    h.inputAlias = [this] (const juce::String& device) { return midiAlias (device); };
    h.setInputAlias = [this] (const juce::String& device, const juce::String& alias) { setMidiAlias (device, alias); };
    h.metricSettings = [this] { showMetricAccentsSettings(); };
    h.midiDevices = [this] { showConfig ("audio"); };
    h.inputSettings = [this] { showInputSettings(); };
    h.isTrackWindow = [this] (uint32_t id, const juce::Component& top)
    {
        if (auto it = editorWindows.find (id); it != editorWindows.end() && it->second.get() == &top)
            return true;
        for (auto& [key, w] : insertWindows)
            if (key.first == id && w.get() == &top)
                return true;
        return libraryWindow != nullptr && libraryWindow.get() == &top; // (explorar sonidos de otros)
    };
    h.closeChoice = [this] { return juce::jlimit (0, 2, settings.getUserSettings()->getIntValue ("pistaSinAplicar", 0)); };
    h.setCloseChoice = [this] (int c)
    {
        settings.getUserSettings()->setValue ("pistaSinAplicar", c);
        settings.saveIfNeeded();
    };
    h.mixer = actions;
    return h;
}

void MainComponent::openEditor (int trackIndex)
{
    if (trackIndex < 0 || trackIndex >= (int) project.song.tracks.size())
        return;
    const auto& track = project.song.tracks[(size_t) trackIndex];
    // General MIDI con el SoundFont: no hay sonido que retocar (por dentro es el mismo sintetizador que el del FM, y se
    // abría su editor): la lista de instrumentos
    if (auto* synth = dynamic_cast<BasicSynth*> (engine.getProcessor (track.id));
        synth != nullptr && ! track.usesMidiOutput() && synth->isRecorded())
    {
        showTrackSettings (trackIndex, TrackSettings::Instrument);
        return;
    }
    if (auto it = editorWindows.find (track.id); it != editorWindows.end())
    {
        it->second->toFront (true);
        return;
    }

    auto* processor = engine.getProcessor (track.id);
    if (track.usesMidiOutput())
    {
        // Puerto MIDI (p. ej. el GS Wavetable de Windows): su "instrumento" es la lista General MIDI
        showTrackSettings (trackIndex, TrackSettings::Instrument);
        return;
    }
    if (processor == nullptr || ! processor->hasEditor())
    {
        // Sintetizador interno (o un plugin sin ventana): los ajustes, con la lista de instrumentos
        // (plugins y los 128 de General MIDI)
        showTrackSettings (trackIndex, TrackSettings::Instrument);
        return;
    }

    // Un plugin de una pista grabada: no avisa de si se le cambia algo, así que al abrirlo lo grabado ya no vale
    // (quien la hizo: se vuelve a grabar al guardar; quien la escucha: pasa a sonar con sus sonidos). Los
    // instrumentos del programa sí avisan: solo si se cambian de verdad (instrumentEdited)
    if (dynamic_cast<BasicSynth*> (processor) == nullptr && dynamic_cast<Sampler*> (processor) == nullptr && dynamic_cast<Dx7Synth*> (processor) == nullptr
        && dynamic_cast<AdditiveSynth*> (processor) == nullptr)
        soundTouched (track.id);

    const uint32_t id = track.id;
    auto window = std::make_unique<PluginWindow> (*processor, track.name + " - " + processor->getName());
    window->onClose = [this, id] { juce::MessageManager::callAsync ([this, id] { closeEditor (id); }); };
    if (dynamic_cast<BasicSynth*> (processor) != nullptr)
    {
        // Editor del sintetizador interno: mientras está abierto no se puede usar lo de detrás (que
        // nada cambie a la vez que el sonido); solo Espacio, para oír cómo suena
        window->onKey = [this] (const juce::KeyPress& k)
        {
            if (k != juce::KeyPress::spaceKey)
                return false;
            togglePlay();
            return true;
        };
        window->enterModalState (true, nullptr, false);
    }
    else
    {
        window->onKey = [this] (const juce::KeyPress& k) { return keyPressed (k); };
        // Si la abre otra ventana que bloquea (los ajustes de la pista, el elegidor de instrumentos...),
        // JUCE devuelve siempre delante a la que bloquea y el plugin se queda detrás, sin poder usarse.
        // Bloqueando ella también, queda encima de la que la abrió (que espera a que se cierre).
        if (juce::Component::getCurrentlyModalComponent() != nullptr)
            window->enterModalState (true, nullptr, false);
    }
    editorWindows[id] = std::move (window);
    notePluginOpened (id, -1);
}

void MainComponent::offerPlace (const juce::String& title, const juce::String& text, const juce::String& where, std::function<void()> go)
{
    juce::AlertWindow::showAsync (juce::MessageBoxOptions().withIconType (juce::MessageBoxIconType::InfoIcon).withTitle (title).withMessage (text)
                                      .withButton (where).withButton (txt ("Ahora no")).withAssociatedComponent (this),
                                  [go = std::move (go)] (int r) { if (r == 1 && go) go(); });
}

void MainComponent::soundTouched (uint32_t trackId)
{
    if (! renderCovers (trackId) || renderInstrumentTouched)
        return;
    renderInstrumentTouched = true;
    refreshRenderedSound();
}

void MainComponent::instrumentEdited (juce::AudioProcessor& p)
{
    for (auto& t : project.song.tracks)
        if (engine.getProcessor (t.id) == &p)
        {
            soundTouched (t.id);
            break;
        }
    project.dirty = true;
    project.notifyChanged (false);
}

void MainComponent::closeEditor (uint32_t trackId)
{
    editorWindows.erase (trackId);
}

//==============================================================================
static juce::String pluginLabel (const juce::PluginDescription& d)
{
    return d.name + (d.manufacturerName.isNotEmpty() ? " (" + d.manufacturerName + ")" : juce::String());
}

void MainComponent::loadInstrument (uint32_t trackId, const juce::PluginDescription* desc)
{
    skippedInstruments.erase (trackId);
    auto* t = project.song.findTrack (trackId);
    if (t == nullptr)
        return;

    closeEditor (trackId);
    if (t->usesMidiOutput())
    {
        // Elegir un instrumento devuelve la pista a "instrumento de la pista" (sin puerto MIDI)
        project.checkpoint();
        t->midiOutput.clear();
        t->midiOutputName.clear();
    }

    if (desc == nullptr)
    {
        engine.useBasicSynth (trackId);
        project.notifyChanged();
        return;
    }

    engine.loadPlugin (trackId, *desc, {}, [this, trackId] (const juce::String& error)
    {
        if (error.isNotEmpty())
        {
            showError ("No se pudo cargar el instrumento", error);
            return;
        }
        project.dirty = true;
        project.notifyChanged();
        const int index = project.song.indexOfTrack (trackId);
        if (index >= 0)
            openEditor (index);
    });
}

void MainComponent::applyInstrumentChoice (uint32_t trackId, int result)
{
    // 100+ plugin, 300+ sonido FM, 400+ puerto MIDI, 1000+ programa General MIDI
    auto instruments = plugins.instruments();
    std::sort (instruments.begin(), instruments.end(), [] (const auto& a, const auto& b)
    {
        return a.manufacturerName + a.name < b.manufacturerName + b.name;
    });
    auto savedSounds = BasicSynth::soundsFolder().findChildFiles (juce::File::findFiles, false, "*.json");
    savedSounds.sort();
    const int numBuiltInSounds = (int) SynthPatch::builtIns().size();
    if (result >= 400 && result < 500)
    {
        const int index = project.song.indexOfTrack (trackId);
        const auto outs = AudioEngine::midiOutputs();
        if (index < 0 || result - 400 >= outs.size())
            return;
        closeEditor (trackId);
        project.checkpoint();
        auto& t = project.song.tracks[(size_t) index];
        t.midiOutput = outs[result - 400].identifier;
        t.midiOutputName = outs[result - 400].name;
        project.dirty = true;
        project.notifyChanged();
        return;
    }
    const int index = project.song.indexOfTrack (trackId);
    if (result == 0 || index < 0)
        return;
    if (result >= 300 && result < 300 + numBuiltInSounds + savedSounds.size())
    {
        // Un sonido del sintetizador interno (si la pista tenía otro instrumento, se cambia)
        SynthPatch patch;
        if (result - 300 < numBuiltInSounds) patch = SynthPatch::builtIns()[(size_t) (result - 300)];
        else if (! SynthPatch::loadFrom (savedSounds[result - 300 - numBuiltInSounds], patch)) return;
        if (dynamic_cast<BasicSynth*> (engine.getProcessor (trackId)) == nullptr || project.song.tracks[(size_t) index].usesMidiOutput())
            loadInstrument (trackId, nullptr);
        if (auto* synth = dynamic_cast<BasicSynth*> (engine.getProcessor (trackId)))
        {
            synth->setPatch (patch);
            soundTouched (trackId);
            if (instrumentpreview::on()) synth->auditionInstrument (project.song.tracks[(size_t) index].channel == 10);
        }
        project.dirty = true;
        project.notifyChanged();
        return;
    }
    if (result >= 1000 && result < 1128)
    {
        // Instrumento General MIDI de la pista
        auto& t = project.song.tracks[(size_t) index];
        project.checkpoint();
        t.program = result - 1000;
        if (auto* synth = dynamic_cast<BasicSynth*> (engine.getProcessor (trackId)); synth != nullptr && synth->isGeneralMidi())
        {
            synth->setGmProgram (t.program);
            if (instrumentpreview::on()) synth->auditionInstrument (project.song.tracks[(size_t) index].channel == 10);
        }
        project.dirty = true;
        project.notifyChanged();
        return;
    }
    if (result >= 100 && result - 100 < instruments.size())
        loadInstrument (trackId, &instruments.getReference (result - 100));
}

void MainComponent::chooseGeneralMidi (uint32_t trackId, int program, bool recorded)
{
    // Uno de los 128 (o un juego de batería), con el set OPL o el SF2
    const int index = project.song.indexOfTrack (trackId);
    if (index < 0)
        return;
    project.checkpoint();
    project.song.tracks[(size_t) index].program = program;
    auto* synth = dynamic_cast<BasicSynth*> (engine.getProcessor (trackId));
    if (synth == nullptr || project.song.tracks[(size_t) index].usesMidiOutput())
    {
        loadInstrument (trackId, nullptr);
        synth = dynamic_cast<BasicSynth*> (engine.getProcessor (trackId));
    }
    if (synth != nullptr)
    {
        if (recorded)
            prepareSoundFont();
        if (! synth->isGeneralMidi() || synth->isRecorded() != recorded)
        {
            auto patch = SynthPatch::generalMidiPatch (recorded);
            if (const auto before = synth->getPatch(); before.generalMidi) // (su SF2 y sus sonidos OPL siguen siendo los suyos)
            {
                soundfonts::putRef (patch, soundfonts::refOf (before));
                patch.own = before.own;
            }
            synth->setPatch (patch);
            soundTouched (trackId);
        }
        synth->setGmProgram (juce::jmax (0, program));
        if (instrumentpreview::on()) synth->auditionInstrument (project.song.tracks[(size_t) index].channel == 10);
    }
    project.dirty = true;
    project.notifyChanged();
}

InstrumentChooser::Source MainComponent::instrumentSource (uint32_t trackId)
{
    using Kind = TrackActions::InstrumentKind;
    InstrumentChooser::Source src;
    auto track = [this, trackId]() -> const Track* { return project.song.findTrack (trackId); };
    auto sortedPlugins = [this]
    {
        auto list = plugins.instruments();
        std::sort (list.begin(), list.end(), [] (const auto& a, const auto& b) { return a.manufacturerName + a.name < b.manufacturerName + b.name; });
        return list;
    };
    auto fmSounds = []
    {
        juce::StringArray names;
        for (auto& p : SynthPatch::builtIns())
            names.add (p.name);
        auto saved = BasicSynth::soundsFolder().findChildFiles (juce::File::findFiles, false, "*.json");
        saved.sort();
        for (auto& f : saved)
            names.add (f.getFileNameWithoutExtension());
        return names;
    };
    auto recentSamples = [this]
    {
        juce::Array<juce::File> files;
        for (auto& p : juce::StringArray::fromLines (settings.getUserSettings()->getValue ("muestrasRecientes")))
            if (p.isNotEmpty())
                files.add (juce::File (p));
        return files;
    };
    src.currentKind = [this, trackId, track]
    {
        auto* t = track();
        if (t == nullptr || t->usesMidiOutput()) return Kind::MidiPort;
        auto* p = engine.getProcessor (trackId);
        if (dynamic_cast<Sampler*> (p) != nullptr) return Kind::Samples;
        if (dynamic_cast<Dx7Synth*> (p) != nullptr) return Kind::Fm6;
        if (dynamic_cast<AdditiveSynth*> (p) != nullptr) return Kind::Additive;
        if (auto* synth = dynamic_cast<BasicSynth*> (p)) return ! synth->isGeneralMidi() ? Kind::Fm : synth->isRecorded() ? Kind::SoundFont : Kind::Opl;
        return engine.hasPlugin (trackId) ? Kind::Plugin : Kind::Opl;
    };
    src.heading = [this, trackId, track]
    {
        auto* t = track();
        if (t == nullptr) return juce::String();
        const int i = project.song.indexOfTrack (trackId);
        return txt ("Suena con: ") + TrackActions::kindTag (actions.instrumentKind (i)) + "  " + instrumentLabel (i);
    };
    // Los FM6, con la percusión aparte (los demás tipos no se reparten)
    auto fm6Voice = [] (int row) -> const Dx7Voice*
    {
        for (auto& b : dx7bank::all())
        {
            if (row >= 0 && row < (int) b.voices.size()) return &b.voices[(size_t) row];
            row -= (int) b.voices.size();
        }
        return nullptr;
    };
    src.groups = [] (Kind k) { return k == Kind::Fm6 ? juce::StringArray { txt ("Percusión"), txt ("Lo demás") } : juce::StringArray(); };
    src.groupOf = [fm6Voice] (Kind, int row) { const auto* v = fm6Voice (row); return v != nullptr && dx7bank::isPercussion (*v) ? 0 : 1; };
    src.moveToGroup = [fm6Voice] (Kind, int row, int group) { if (const auto* v = fm6Voice (row)) dx7bank::setPercussion (*v, group == 0); };
    src.previewOn = [this] { return instrumentPreview(); };
    src.setPreview = [this] (bool on) { setInstrumentPreview (on); };
    // En el canal 10, General MIDI son los juegos de batería
    auto drums = [track] { auto* t = track(); return t != nullptr && t->channel == 10; };
    src.items = [this, trackId, sortedPlugins, fmSounds, recentSamples, drums] (Kind k)
    {
        juce::StringArray rows;
        switch (k)
        {
            case Kind::SoundFont:
                // Lo que trae el SF2 que hay, con los nombres que lleva dentro (mientras no esté listo, los del estándar)
                if (const auto presets = soundFontPresetsOf (trackId, drums()); ! presets.empty())
                {
                    for (auto& p : presets) rows.add (juce::String (p.program + 1) + "   " + p.name);
                    break;
                }
                [[fallthrough]];
            case Kind::Opl:
                if (drums())
                    for (auto& kit : gmDrumKits()) rows.add (juce::String (kit.program + 1) + "   " + txt (kit.name));
                else
                    for (int p = 0; p < 128; ++p) rows.add (juce::String (p + 1) + "   " + gmInstrumentName (p));
                break;
            case Kind::Fm:        rows = fmSounds(); break;
            case Kind::Samples:   for (auto& f : recentSamples()) rows.add (f.getFileName() + "   (" + f.getParentDirectory().getFileName() + ")"); break;
            case Kind::Plugin:
                rows.add (txt ("Ninguno (la pista vuelve a General MIDI)"));
                for (auto& d : sortedPlugins()) rows.add (pluginLabel (d));
                break;
            case Kind::Fm6:
                for (auto& b : dx7bank::all())
                    for (auto& v : b.voices) rows.add (juce::String (v.name()) + "   (" + b.shownName() + ")");
                break;
            case Kind::Additive:
                for (auto& b : additivebank::all())
                    for (auto& p : b.patches) rows.add (p.name + "   (" + b.shownName() + ")");
                break;
            case Kind::MidiPort:  for (auto& d : AudioEngine::midiOutputs()) rows.add (d.name); break;
        }
        return rows;
    };
    src.currentRow = [this, trackId, track, sortedPlugins, fmSounds, drums] (Kind k)
    {
        auto* t = track();
        if (t == nullptr) return -1;
        switch (k)
        {
            case Kind::SoundFont:
                if (const auto presets = soundFontPresetsOf (trackId, drums()); ! presets.empty())
                {
                    for (size_t i = 0; i < presets.size(); ++i)
                        if (presets[i].program == juce::jmax (0, t->program)) return (int) i;
                    return drums() ? 0 : -1;
                }
                [[fallthrough]];
            case Kind::Opl:
                if (drums())
                {
                    const auto& kits = gmDrumKits();
                    for (size_t i = 0; i < kits.size(); ++i)
                        if (kits[i].program == validDrumKit (t->program)) return (int) i;
                    return 0;
                }
                return juce::jlimit (0, 127, t->program);
            case Kind::Fm:
                if (auto* synth = dynamic_cast<BasicSynth*> (engine.getProcessor (trackId)))
                    return fmSounds().indexOf (synth->getPatch().name);
                return -1;
            case Kind::Plugin:
            {
                const auto list = sortedPlugins();
                for (int i = 0; i < list.size(); ++i)
                    if (list[i].name == engine.instrumentName (trackId)) return i + 1; // (el primero es «Ninguno»)
                return -1;
            }
            case Kind::MidiPort:
            {
                const auto outs = AudioEngine::midiOutputs();
                for (int i = 0; i < outs.size(); ++i)
                    if (outs[i].identifier == t->midiOutput) return i;
                return -1;
            }
            case Kind::Fm6:
                if (auto* fm6 = dynamic_cast<Dx7Synth*> (engine.getProcessor (trackId)))
                {
                    const auto now = fm6->getVoice();
                    int row = 0;
                    for (auto& b : dx7bank::all())
                        for (auto& v : b.voices)
                        {
                            if (v.sameSound (now) && v.name() == now.name()) return row;
                            ++row;
                        }
                }
                return -1;
            case Kind::Additive:
                if (auto* additive = dynamic_cast<AdditiveSynth*> (engine.getProcessor (trackId)))
                {
                    const auto now = additive->getPatch();
                    int row = 0;
                    for (auto& b : additivebank::all())
                        for (auto& p : b.patches)
                        {
                            if (p == now) return row;
                            ++row;
                        }
                }
                return -1;
            case Kind::Samples: return -1;
        }
        return -1;
    };
    src.choose = [this, trackId, recentSamples, drums] (Kind k, int row)
    {
        const int index = project.song.indexOfTrack (trackId);
        if (index < 0) return;
        switch (k)
        {
            case Kind::SoundFont:
                if (const auto presets = soundFontPresetsOf (trackId, drums()); ! presets.empty())
                {
                    if (row >= 0 && row < (int) presets.size())
                        chooseGeneralMidi (trackId, presets[(size_t) row].program, true);
                    break;
                }
                [[fallthrough]];
            case Kind::Opl:
                if (drums())
                {
                    if (row < 0 || row >= (int) gmDrumKits().size()) return;
                    row = gmDrumKits()[(size_t) row].program;
                }
                chooseGeneralMidi (trackId, row, k == Kind::SoundFont);
                break;
            case Kind::Fm:       applyInstrumentChoice (trackId, 300 + row); break;
            case Kind::Plugin:
                if (row > 0) applyInstrumentChoice (trackId, 100 + row - 1);
                else if (dynamic_cast<BasicSynth*> (engine.getProcessor (trackId)) == nullptr) loadInstrument (trackId, nullptr);
                break;
            case Kind::Fm6:
                for (auto& b : dx7bank::all())
                {
                    if (row >= 0 && row < (int) b.voices.size())
                    {
                        const auto v = b.voices[(size_t) row];
                        useFm6 (index, &v, false);
                        break;
                    }
                    row -= (int) b.voices.size();
                }
                break;
            case Kind::Additive:
                for (auto& b : additivebank::all())
                {
                    if (row >= 0 && row < (int) b.patches.size())
                    {
                        const auto p = b.patches[(size_t) row];
                        useAdditive (index, &p, false);
                        break;
                    }
                    row -= (int) b.patches.size();
                }
                break;
            case Kind::MidiPort: applyInstrumentChoice (trackId, 400 + row); break;
            case Kind::Samples:
            {
                const auto files = recentSamples();
                if (row < files.size())
                    useSamplesFile (index, files[row]);
                break;
            }
        }
    };
    src.status = [this, trackId, drums, kindOf = src.currentKind] (Kind k)
    {
        if (const auto now = k == Kind::SoundFont ? soundFontStatusOf (trackId) : juce::String(); now.isNotEmpty())
            return now;
        // Cuál es el SF2 y cuánto trae
        juce::String which;
        if (const auto presets = soundFontPresetsOf (trackId, drums()); k == Kind::SoundFont && ! presets.empty())
        {
            const int n = (int) presets.size();
            const auto ref = trackSoundFont (trackId);
            const bool part = soundfonts::fileOf (ref) != juce::File() && ! soundfonts::isWhole (ref);
            which = txt ("De ") + soundFontFileNameOf (trackId) + (part ? txt (", lo que trae la obra: ") : juce::String (": ")) + juce::String (n)
                  + (drums() ? (n == 1 ? txt (" batería, con sonidos grabados.") : txt (" baterías, con sonidos grabados."))
                             : (n == 1 ? txt (" instrumento, con sonidos grabados.") : txt (" instrumentos, con sonidos grabados.")));
        }
        if (! drums() || (k != Kind::Opl && k != Kind::SoundFont))
            return which;
        // En una pista de percusión, qué juegos son estos, y que hay que elegir uno
        return (k == Kind::Opl ? txt ("Juegos de batería FM, del sintetizador interno (el sabor de las tarjetas OPL).")
                               : which.isNotEmpty() ? which : txt ("Juegos de batería con sonidos grabados (SoundFont)."))
               + (kindOf() == k ? juce::String() : txt (" Elige uno para que esta pista suene con él, sea cual sea el de Configuración."));
    };
    src.shown = [this] (Kind k) { if (k == Kind::SoundFont) prepareSoundFont(); };
    // Lo que se puede hacer con cada tipo. Editar, abrir su ventana o publicar, solo si la pista suena con ese
    // tipo (si no, sería con el instrumento que tiene, que es otro); si no, empezar con uno
    src.actions = [this, trackId, kindOf = src.currentKind] (Kind k)
    {
        const bool has = kindOf() == k;
        switch (k)
        {
            // (el canal, el programa y el banco están debajo, en la misma ventana)
            case Kind::Opl: break;
            case Kind::SoundFont:
            {
                juce::StringArray names { txt ("Elegir o importar el SF2...") };
                if (has && ! otherGeneralMidiTracks (trackId).empty()) names.add (txt ("Aplicar a las otras pistas"));
                return names;
            }
            case Kind::MidiPort:  return juce::StringArray { txt ("Aparatos MIDI...") };
            case Kind::Fm:        return has ? juce::StringArray { txt ("Editar el sonido..."), txt ("Explorar otros"), txt ("Publicar este") }
                                             : juce::StringArray { txt ("Empezar con uno..."), txt ("Explorar otros") };
            case Kind::Fm6:       return has ? juce::StringArray { txt ("Editar el sonido..."), txt ("Importar .syx..."), txt ("Explorar otros"), txt ("Publicar este") }
                                             : juce::StringArray { txt ("Empezar con uno..."), txt ("Importar .syx..."), txt ("Explorar otros") };
            case Kind::Additive:  return has ? juce::StringArray { txt ("Editar el sonido..."), txt ("Importar .aditivo..."), txt ("Explorar otros"), txt ("Publicar este") }
                                             : juce::StringArray { txt ("Empezar con uno..."), txt ("Importar .aditivo..."), txt ("Explorar otros") };
            case Kind::Samples:   return has ? juce::StringArray { txt ("Editar: bucles, teclas, envolvente..."), txt ("Abrir archivo..."), txt ("Explorar otros"), txt ("Publicar este") }
                                             : juce::StringArray { txt ("Empezar con uno vacío..."), txt ("Abrir archivo..."), txt ("Explorar otros") };
            case Kind::Plugin:    return has ? juce::StringArray { txt ("Abrir su ventana"), txt ("Buscar plugins VST3...") }
                                             : juce::StringArray { txt ("Buscar plugins VST3...") };
        }
        return juce::StringArray();
    };
    src.act = [this, trackId, namesOf = src.actions] (Kind k, int action)
    {
        if (project.song.indexOfTrack (trackId) < 0) return;
        const auto what = namesOf (k)[action];
        juce::MessageManager::callAsync ([this, trackId, k, what]
        {
            const int i = project.song.indexOfTrack (trackId);
            if (i < 0) return;
            if (const bool publish = what == txt ("Publicar este"); publish || what == txt ("Explorar otros"))
            {
                // Del escaparate (de otros o tuyos), para esta pista; o publicar el suyo
                project.currentTrack = i;
                libraryFormat = 3;
                showLibrary (publish);
                libraryFormat = 0;
                return;
            }
            switch (k)
            {
                case Kind::Opl: break;
                case Kind::SoundFont: if (what.startsWith (txt ("Aplicar"))) spreadSoundFont (trackId); else chooseTrackSoundFont (trackId); break;
                case Kind::MidiPort: showConfig ("audio"); break;
                case Kind::Fm:
                    if (what.startsWith (txt ("Empezar")))
                        applyInstrumentChoice (trackId, 300); // el primer sonido FM, para tener qué editar
                    openEditor (i);
                    break;
                case Kind::Fm6:
                    if (what.startsWith (txt ("Importar"))) importFm6 (i);
                    else                                    useFm6 (i, nullptr, true);
                    break;
                case Kind::Additive:
                    if (what.startsWith (txt ("Importar"))) importAdditive (i);
                    else                                    useAdditive (i, nullptr, true);
                    break;
                case Kind::Samples: useSamples (i, what.startsWith (txt ("Abrir archivo"))); break;
                case Kind::Plugin:  if (what.startsWith (txt ("Buscar"))) showConfig ("plugins"); else openEditor (i); break;
            }
        });
    };
    return src;
}

void MainComponent::showInstrumentChooser (int trackIndex, std::optional<TrackActions::InstrumentKind> kind)
{
    // Se elige siempre en el mismo sitio: la sección Instrumento de la ventana de la pista
    showTrackSettings (trackIndex, TrackSettings::Instrument);
    if (kind.has_value() && trackWindow != nullptr)
        trackWindow->showInstrumentKind (*kind);
}

void MainComponent::useSamplesFile (int trackIndex, const juce::File& file)
{
    auto inst = std::make_shared<SampleInstrument>();
    juce::String error;
    if (! SampleInstrument::load (file, *inst, error))
    {
        showError ("No se pudo abrir", error);
        return;
    }
    rememberSampleFile (file);
    useSamples (trackIndex, false, inst);
}

void MainComponent::useFm6 (int trackIndex, const Dx7Voice* voice, bool openWindow)
{
    if (trackIndex < 0 || trackIndex >= (int) project.song.tracks.size())
        return;
    const auto trackId = project.song.tracks[(size_t) trackIndex].id;
    auto* fm6 = dynamic_cast<Dx7Synth*> (engine.getProcessor (trackId));
    const bool already = fm6 != nullptr && ! project.song.tracks[(size_t) trackIndex].usesMidiOutput();
    if (! already || voice != nullptr)
        closeEditor (trackId); // (la del instrumento de antes, o con los datos de antes)
    if (! already)
    {
        skippedInstruments.erase (trackId);
        project.checkpoint();
        auto& t = project.song.tracks[(size_t) trackIndex];
        t.midiOutput.clear();
        t.midiOutputName.clear();
        engine.loadPlugin (trackId, Dx7Synth::description(), {}, nullptr); // (se crea al momento)
        fm6 = dynamic_cast<Dx7Synth*> (engine.getProcessor (trackId));
    }
    if (fm6 == nullptr)
        return;
    if (voice != nullptr)
    {
        fm6->setVoice (*voice, false);
        soundTouched (trackId);
    }
    if (! already || voice != nullptr)
    {
        if (instrumentpreview::on()) fm6->auditionInstrument();
        project.dirty = true;
        project.notifyChanged();
    }
    if (openWindow)
        openEditor (trackIndex);
}

void MainComponent::useAdditive (int trackIndex, const AdditivePatch* patch, bool openWindow)
{
    if (trackIndex < 0 || trackIndex >= (int) project.song.tracks.size())
        return;
    const auto trackId = project.song.tracks[(size_t) trackIndex].id;
    auto* additive = dynamic_cast<AdditiveSynth*> (engine.getProcessor (trackId));
    const bool already = additive != nullptr && ! project.song.tracks[(size_t) trackIndex].usesMidiOutput();
    if (! already || patch != nullptr)
        closeEditor (trackId); // (la del instrumento de antes, o con los datos de antes)
    if (! already)
    {
        skippedInstruments.erase (trackId);
        project.checkpoint();
        auto& t = project.song.tracks[(size_t) trackIndex];
        t.midiOutput.clear();
        t.midiOutputName.clear();
        engine.loadPlugin (trackId, AdditiveSynth::description(), {}, nullptr); // (se crea al momento)
        additive = dynamic_cast<AdditiveSynth*> (engine.getProcessor (trackId));
    }
    if (additive == nullptr)
        return;
    if (patch != nullptr)
    {
        additive->setPatch (*patch, false);
        soundTouched (trackId);
    }
    if (! already || patch != nullptr)
    {
        if (instrumentpreview::on()) additive->auditionInstrument();
        project.dirty = true;
        project.notifyChanged();
    }
    if (openWindow)
        openEditor (trackIndex);
}

void MainComponent::importAdditive (int trackIndex)
{
    if (trackIndex < 0 || trackIndex >= (int) project.song.tracks.size())
        return;
    const auto trackId = project.song.tracks[(size_t) trackIndex].id;
    chooser = std::make_unique<juce::FileChooser> (txt ("Importar sonidos aditivos"), juce::File(), "*.aditivo;*.json");
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles | juce::FileBrowserComponent::canSelectMultipleItems,
        [this, trackId] (const juce::FileChooser& fc) { importAdditiveFiles (project.song.indexOfTrack (trackId), fc.getResults()); });
}

void MainComponent::importAdditiveFiles (int trackIndex, const juce::Array<juce::File>& files)
{
    juce::String why, bankName;
    std::vector<AdditivePatch> first;
    for (auto& f : files)
    {
        juce::String w;
        if (additivebank::addFile (f, w) == 0) why << (why.isEmpty() ? "" : "\n") << f.getFileName() << ": " << w;
        else if (first.empty())               additivebank::readFile (f, first, bankName, w);
    }
    if (! first.empty())
        useAdditive (trackIndex, &first.front(), true); // (en su ventana salen los demás)
    if (why.isNotEmpty())
        showError ("No se pudo abrir", why);
}

void MainComponent::importFm6 (int trackIndex)
{
    if (trackIndex < 0 || trackIndex >= (int) project.song.tracks.size())
        return;
    const auto trackId = project.song.tracks[(size_t) trackIndex].id;
    chooser = std::make_unique<juce::FileChooser> (txt ("Importar sonidos del DX7"), juce::File(), "*.syx");
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles | juce::FileBrowserComponent::canSelectMultipleItems,
        [this, trackId] (const juce::FileChooser& fc) { importFm6Files (project.song.indexOfTrack (trackId), fc.getResults()); });
}

void MainComponent::importFm6Files (int trackIndex, const juce::Array<juce::File>& files)
{
    juce::String why;
    std::vector<Dx7Voice> first;
    for (auto& f : files)
    {
        juce::String w;
        if (dx7bank::addFile (f, w) == 0) why << (why.isEmpty() ? "" : "\n") << f.getFileName() << ": " << w;
        else if (first.empty())          dx7bank::readFile (f, first, w);
    }
    if (! first.empty())
        useFm6 (trackIndex, &first.front(), true); // (en su ventana salen los demás)
    if (why.isNotEmpty())
        showError ("No se pudo abrir", why);
}

void MainComponent::rememberSampleFile (const juce::File& file)
{
    auto recent = juce::StringArray::fromLines (settings.getUserSettings()->getValue ("muestrasRecientes"));
    recent.removeString (file.getFullPathName());
    recent.insert (0, file.getFullPathName());
    recent.removeEmptyStrings();
    while (recent.size() > 20)
        recent.remove (recent.size() - 1);
    settings.getUserSettings()->setValue ("muestrasRecientes", recent.joinIntoString ("\n"));
}

void MainComponent::useSamples (int trackIndex, bool chooseFile, std::shared_ptr<SampleInstrument> preloaded)
{
    if (trackIndex < 0 || trackIndex >= (int) project.song.tracks.size())
        return;
    const auto trackId = project.song.tracks[(size_t) trackIndex].id;
    auto start = [this, trackId] (std::shared_ptr<SampleInstrument> loaded)
    {
        if (auto* existing = dynamic_cast<Sampler*> (engine.getProcessor (trackId)))
        {
            // Ya tiene uno: se cambia lo que tiene (y se vuelve a abrir su ventana con lo nuevo)
            if (loaded != nullptr)
            {
                closeEditor (trackId);
                existing->setInstrument (*loaded);
                soundTouched (trackId);
                project.dirty = true;
                project.notifyChanged();
            }
            if (const int i = project.song.indexOfTrack (trackId); i >= 0)
                openEditor (i);
            return;
        }
        const auto desc = Sampler::description();
        project.checkpoint();
        loadInstrument (trackId, &desc); // se crea al momento y abre su ventana
        if (loaded != nullptr)
            if (auto* created = dynamic_cast<Sampler*> (engine.getProcessor (trackId)))
            {
                closeEditor (trackId);
                created->setInstrument (*loaded);
                if (const int i = project.song.indexOfTrack (trackId); i >= 0)
                    openEditor (i);
            }
    };
    if (! chooseFile)
    {
        start (preloaded);
        return;
    }
    chooser = std::make_unique<juce::FileChooser> (txt ("Abrir un sonido o un instrumento"), juce::File(), SampleInstrument::fileFilter());
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
        [this, start] (const juce::FileChooser& fc)
        {
            const auto file = fc.getResult();
            if (file == juce::File())
                return;
            auto inst = std::make_shared<SampleInstrument>();
            juce::String error;
            if (! SampleInstrument::load (file, *inst, error))
            {
                showError ("No se pudo abrir", error);
                return;
            }
            rememberSampleFile (file);
            start (inst);
        });
}

void MainComponent::showInstrumentMenu (int trackIndex)
{
    if (trackIndex < 0 || trackIndex >= (int) project.song.tracks.size())
        return;
    const auto& track = project.song.tracks[(size_t) trackIndex];
    // Qué suena, su ventana y los tipos de instrumento, con las marcas de color del mezclador. Aquí no se elige:
    // cada tipo lleva a su lista, en la ventana de la pista
    using Kind = TrackActions::InstrumentKind;
    const auto kind = actions.instrumentKind (trackIndex);
    auto row = [] (Kind k, const juce::String& text)
    {
        juce::Path box;
        box.addRoundedRectangle (2.0f, 2.0f, 12.0f, 12.0f, 2.5f);
        auto d = std::make_unique<juce::DrawablePath>();
        d->setPath (box);
        d->setFill (TrackActions::kindColour (k));
        juce::PopupMenu::Item it (TrackActions::kindTag (k) + "   " + text);
        it.image = std::move (d);
        return it;
    };
    juce::PopupMenu m;
    m.addSectionHeader (txt ("Pista ") + juce::String (trackIndex + 1) + " «" + track.name + "»" + txt (": suena con"));
    {
        auto info = row (kind, (kind == Kind::MidiPort ? track.midiOutputName + ": " : juce::String()) + instrumentLabel (trackIndex));
        info.itemID = -1;
        info.isEnabled = false;
        info.colour = getLookAndFeel().findColour (juce::PopupMenu::textColourId);
        m.addItem (std::move (info));
    }
    // (General MIDI con el SoundFont y los aparatos de fuera no tienen ventana propia)
    if (kind != Kind::SoundFont && kind != Kind::MidiPort)
        m.addItem (1, txt ("Abrir su ventana (también con doble clic)"));
    m.addSectionHeader (txt ("Elegir otro"));
    const std::pair<Kind, juce::String> kinds[] = {
        { Kind::Opl,       txt ("General MIDI, con el sintetizador interno...") },
        { Kind::SoundFont, txt ("General MIDI, con sonidos grabados...") },
        { Kind::Fm,        txt ("Sintetizador interno: sonidos propios...") },
        { Kind::Fm6,       txt ("FM de 6 operadores, como el DX7 (sonidos .syx)...") },
        { Kind::Additive,  txt ("Aditivo: parciales y ruido, uno a uno...") },
        { Kind::Samples,   txt ("Muestras: sonidos grabados (WAV, XI, ITI...)...") },
        { Kind::Plugin,    txt ("Plugin de instrumento (VST3)...") },
        { Kind::MidiPort,  txt ("Un aparato o puerto MIDI de fuera...") } };
    for (int i = 0; i < (int) std::size (kinds); ++i)
    {
        auto it = row (kinds[i].first, kinds[i].second + (kinds[i].first == kind ? "   " + txt ("(el que tiene)") : juce::String()));
        it.itemID = 100 + i;
        m.addItem (std::move (it));
    }
    m.addSeparator();
    m.addItem (2, txt ("Canal MIDI: ") + juce::String (track.channel) + "...");
    m.addItem (3, txt ("Todos los ajustes de la pista..."));
    m.showMenuAsync (juce::PopupMenu::Options().withMousePosition().withStandardItemHeight (24),
        [this, trackId = track.id, order = std::vector<Kind> { Kind::Opl, Kind::SoundFont, Kind::Fm, Kind::Fm6, Kind::Additive, Kind::Samples, Kind::Plugin, Kind::MidiPort }] (int r)
        {
            const int i = project.song.indexOfTrack (trackId);
            if (r <= 0 || i < 0) return;
            if (r == 1)      openEditor (i);
            else if (r == 2) showInstrumentChooser (i);
            else if (r == 3) showTrackSettings (i);
            else             showInstrumentChooser (i, order[(size_t) (r - 100)]);
        });
}

bool MainComponent::insertTargetExists (uint32_t id) const
{
    return id == AudioEngine::masterId || project.song.findTrack (id) != nullptr;
}

juce::String MainComponent::insertTargetName (uint32_t id) const
{
    if (id == AudioEngine::masterId)
        return "Master";
    if (auto* t = project.song.findTrack (id))
        return t->name;
    return {};
}

juce::String MainComponent::insertSummaryFor (uint32_t id) const
{
    juce::StringArray names;
    for (int i = 0; i < Track::numInserts; ++i)
    {
        const auto n = engine.insertName (id, i);
        if (n.isNotEmpty())
            names.add (engine.insertBypassed (id, i) ? "(" + n + ")" : n);
    }
    // Con más de uno, cuántos: van en cadena, y en el hueco del mezclador solo cabe el nombre del primero
    return names.isEmpty() ? juce::String()
                           : (names.size() > 1 ? "FX " + juce::String (names.size()) + ": " : juce::String ("FX: ")) + names.joinIntoString (", ");
}

juce::String MainComponent::insertSummary (int trackIndex) const
{
    if (trackIndex < 0 || trackIndex >= (int) project.song.tracks.size())
        return {};
    return insertSummaryFor (project.song.tracks[(size_t) trackIndex].id);
}

void MainComponent::openInsertEditor (uint32_t trackId, int slot)
{
    // Igual con sus efectos. Los del master de quien escucha no tocan lo grabado (lo grabado ya trae los suyos)
    const bool masterOfAuthor = trackId == AudioEngine::masterId && project.song.rendered != nullptr && renderInEngine == nullptr;
    if ((renderCovers (trackId) || masterOfAuthor) && ! renderInstrumentTouched)
    {
        renderInstrumentTouched = true;
        refreshRenderedSound();
    }
    const auto key = std::make_pair (trackId, slot);
    if (auto it = insertWindows.find (key); it != insertWindows.end())
    {
        it->second->toFront (true);
        return;
    }
    auto* fx = engine.getInsert (trackId, slot);
    if (fx == nullptr || ! insertTargetExists (trackId) || ! fx->hasEditor())
        return;
    auto window = std::make_unique<PluginWindow> (*fx, insertTargetName (trackId) + " - FX " + juce::String (slot + 1) + " - " + fx->getName());
    window->onClose = [this, key] { juce::MessageManager::callAsync ([this, key] { insertWindows.erase (key); }); };
    window->onKey = [this] (const juce::KeyPress& k) { return keyPressed (k); };
    if (juce::Component::getCurrentlyModalComponent() != nullptr) // abierta desde otra que bloquea: encima de ella
        window->enterModalState (true, nullptr, false);
    insertWindows[key] = std::move (window);
    notePluginOpened (trackId, slot);
}

void MainComponent::showInsertMenu (int trackIndex, bool selector)
{
    if (trackIndex < 0 || trackIndex >= (int) project.song.tracks.size())
        return;
    showInsertMenuFor (project.song.tracks[(size_t) trackIndex].id, selector);
}

void MainComponent::showInsertMenuFor (uint32_t id, bool selector)
{
    if (! insertTargetExists (id))
        return;
    const bool isMaster = id == AudioEngine::masterId;
    const auto* track = project.song.findTrack (id);
    int trackNumber = 0;
    for (size_t i = 0; i < project.song.tracks.size(); ++i)
        if (project.song.tracks[i].id == id) trackNumber = (int) i + 1;
    const auto title = isMaster ? txt ("Efectos del master (toda la mezcla)")
                                : txt ("Efectos de la pista ") + juce::String (trackNumber) + " (" + track->name + ")";
    int freeSlot = -1, used = 0; // used: cuántos hay puestos
    for (int slot = 0; slot < Track::numInserts; ++slot)
    {
        if (engine.insertName (id, slot).isEmpty()) { if (freeSlot < 0) freeSlot = slot; }
        else ++used;
    }

    if (track != nullptr && track->usesMidiOutput())
    {
        juce::PopupMenu m;
        m.addSectionHeader (title);
        m.addItem (-1, txt ("Esta pista suena por un puerto MIDI: los efectos solo se aplican a instrumentos VST3 "
                            "o al sintetizador interno."), false);
        m.showMenuAsync (juce::PopupMenu::Options().withMousePosition());
        return;
    }

    // Clic derecho (o sin efectos todavía): directamente la ventana de los efectos, para añadir uno más
    if ((selector || used == 0) && freeSlot >= 0)
    {
        showEffectChooser (id, freeSlot, title);
        return;
    }

    // Los que hay, en orden (cada uno con sus opciones) y, debajo, «Añadir otro efecto»
    // ids: ranura * 1000 + (1 abrir, 2 desactivar, 3 quitar, 4 cambiar por otro); 900000 añadir
    juce::PopupMenu m;
    m.addSectionHeader (title);
    if (used > 1) m.addItem (-1, txt ("(en cadena: el sonido pasa por cada uno, en este orden)"), false);
    for (int slot = 0; slot < Track::numInserts; ++slot)
    {
        const auto name = engine.insertName (id, slot);
        if (name.isEmpty())
            continue;
        const bool bypass = engine.insertBypassed (id, slot);
        juce::PopupMenu sub;
        sub.addItem (slot * 1000 + 1, txt ("Abrir la ventana del efecto"));
        sub.addItem (slot * 1000 + 2, txt ("Desactivado (bypass)"), true, bypass);
        sub.addItem (slot * 1000 + 3, txt ("Quitar"));
        sub.addSeparator();
        sub.addItem (slot * 1000 + 4, txt ("Cambiar por otro..."));
        // En qué trabaja, y su variante estéreo si la hay
        if (const auto [in, out] = engine.insertChannels (id, slot); out > 0)
        {
            sub.addSeparator();
            sub.addItem (-1, in == 1 && out == 1 ? txt ("Trabaja en mono: junta izquierda y derecha")
                           : in == 1 ? txt ("Entra en mono (junta izquierda y derecha) y sale en estéreo")
                           : out == 1 ? txt ("Sale en mono") : txt ("Trabaja en estéreo"), false);
            if (in == 1 || out == 1)
                if (const auto better = stereoVariant (name))
                    sub.addItem (slot * 1000 + 5, txt ("Cambiar por «") + better->name + txt ("» (los ajustes no se pasan)"));
        }
        m.addSubMenu (juce::String (slot + 1) + ". " + name + (bypass ? txt ("  [desactivado]") : juce::String()), sub);
    }
    m.addSeparator();
    if (freeSlot >= 0)
        m.addItem (900000, txt ("Añadir otro efecto..."));
    else
        m.addItem (-1, txt ("(las ") + juce::String (Track::numInserts) + txt (" ranuras están ocupadas)"), false);
    m.addItem (999998, txt ("Abrir las ventanas de todos"));
    m.addItem (999999, txt ("Buscar plugins VST3..."));

    m.showMenuAsync (juce::PopupMenu::Options().withMousePosition(),
        [this, id, title, freeSlot] (int result)
        {
            if (result <= 0 || ! insertTargetExists (id))
                return;
            if (result == 999999) { showConfig ("plugins"); return; }
            if (result == 999998) { openAllInsertsFor (id); return; }
            if (result == 900000) { showEffectChooser (id, freeSlot, title); return; }
            const int slot = result / 1000, action = result % 1000;
            if (slot < 0 || slot >= Track::numInserts)
                return;
            if (action == 1) openInsertEditor (id, slot);
            else if (action == 2)
            {
                engine.setInsertBypass (id, slot, ! engine.insertBypassed (id, slot));
                project.dirty = true;
                project.notifyChanged (false);
                master.repaint();
            }
            else if (action == 3) removeInsertAt (id, slot);
            else if (action == 5)
            {
                if (const auto better = stereoVariant (engine.insertName (id, slot))) loadInsertAt (id, slot, *better);
            }
            else if (action == 4)
                showEffectChooser (id, slot, title);
        });
}

void MainComponent::removeInsertAt (uint32_t id, int slot)
{
    toast.hideIf (monoNotice);
    insertWindows.erase (std::make_pair (id, slot));
    engine.removeInsert (id, slot);
    project.dirty = true;
    project.notifyChanged (false);
    master.repaint();
}

std::optional<juce::PluginDescription> MainComponent::stereoVariant (const juce::String& name) const
{
    // «C1 comp Mono», «H-Delay Mono/Stereo» o «Plate (m->s)» -> «... Stereo» o «... (s)»
    static const char* const endings[] = { " mono/stereo", " mono->stereo", " mono to stereo", " (m->s)", " (m/s)", " mono", " (m)" };
    for (auto* ending : endings)
        if (name.endsWithIgnoreCase (ending))
        {
            const auto base = name.dropLastCharacters (juce::String (ending).length());
            for (auto& d : plugins.effects())
                if (d.name.equalsIgnoreCase (base + " stereo") || d.name.equalsIgnoreCase (base + " (s)"))
                    return d;
            break;
        }
    return {};
}

void MainComponent::showEffectChooser (uint32_t id, int slot, const juce::String& title)
{
    if (slot < 0)
        return;
    EffectChooser::Source src;
    src.effects = plugins.effects();
    src.current = engine.insertName (id, slot);
    src.none = [safe = juce::Component::SafePointer<MainComponent> (this), id, slot]
    {
        if (safe != nullptr && safe->insertTargetExists (id) && safe->engine.insertName (id, slot).isNotEmpty()) safe->removeInsertAt (id, slot);
    };
    // Lo que va a pasar: cambiar el que hay, o añadir uno detrás de los que ya hay
    juce::String before;
    for (int i = 0; i < slot; ++i)
        if (const auto n = engine.insertName (id, i); n.isNotEmpty()) before = n;
    const auto what = src.current.isNotEmpty() ? txt ("Cambiar «") + src.current + txt ("» por otro")
                    : before.isNotEmpty() ? txt ("Añadir otro efecto, detrás de «") + before + txt ("»") : txt ("Añadir un efecto");
    src.choose = [safe = juce::Component::SafePointer<MainComponent> (this), id, slot] (const juce::PluginDescription& d)
    {
        if (safe != nullptr && safe->insertTargetExists (id)) safe->loadInsertAt (id, slot, d);
    };
    src.scan = [safe = juce::Component::SafePointer<MainComponent> (this)] { if (safe != nullptr) safe->showConfig ("plugins"); };
    juce::DialogWindow::LaunchOptions o;
    o.content.setOwned (new EffectChooser (std::move (src), *settings.getUserSettings()));
    o.dialogTitle = what + txt (" · ") + title;
    o.dialogBackgroundColour = style::windowBackground();
    o.escapeKeyTriggersCloseButton = true;
    o.useNativeTitleBar = false;
    o.resizable = true;
    o.componentToCentreAround = this;
    if (auto* w = style::launchDialog (o))
        w->setResizeLimits (juce::jmin (380, w->getWidth()), juce::jmin (320, w->getHeight()), 1200, 1400);
}

void MainComponent::loadInsertAt (uint32_t trackId, int slot, const juce::PluginDescription& desc)
{
    toast.hideIf (monoNotice);
    insertWindows.erase (std::make_pair (trackId, slot));
    engine.loadInsert (trackId, slot, desc, {}, false, [this, trackId, slot] (const juce::String& error)
    {
        if (error.isNotEmpty())
        {
            showError ("No se pudo cargar el efecto", error);
            return;
        }
        project.dirty = true;
        project.notifyChanged (false);
        master.repaint();
        openInsertEditor (trackId, slot);
        // Uno que solo oye un canal deja en mono una pista estéreo: que se sepa, y su variante estéreo si la hay
        if (const auto [in, out] = engine.insertChannels (trackId, slot); in == 1 || out == 1)
        {
            const auto name = engine.insertName (trackId, slot);
            const auto better = stereoVariant (name);
            monoNotice = txt ("«") + name + txt ("» trabaja en mono: junta el canal izquierdo y el derecho.");
            toast.show (monoNotice, better ? txt ("Poner el estéreo") : juce::String(),
                        [this, trackId, slot, better, name] { if (better && engine.insertName (trackId, slot) == name) loadInsertAt (trackId, slot, *better); });
        }
    });
}

void MainComponent::openAllInserts (int trackIndex)
{
    if (trackIndex < 0 || trackIndex >= (int) project.song.tracks.size())
        return;
    openAllInsertsFor (project.song.tracks[(size_t) trackIndex].id);
}

void MainComponent::openAllInsertsFor (uint32_t id)
{
    bool any = false;
    for (int slot = 0; slot < Track::numInserts; ++slot)
        if (engine.getInsert (id, slot) != nullptr)
        {
            openInsertEditor (id, slot);
            any = true;
        }
    if (! any)
        showInsertMenuFor (id, true); // sin efectos: elegir uno
}

void MainComponent::loadInstrumentsFromSong()
{
    if (project.song.carried != nullptr) // los SF2 que trae: a la carpeta del programa (y fuera de la memoria)
    {
        soundfonts::keepFrom (*project.song.carried);
        project.song.carried.reset();
    }
    juce::MessageManager::callAsync ([safe = juce::Component::SafePointer<MainComponent> (this)] { if (safe != nullptr) safe->tellMissingSoundFonts(); });
    engine.forgetRemoved();
    engine.syncTracks (project.song);
    // Los efectos del master: los de esta obra (fuera los de la anterior)
    engine.clearMasterInserts();
    skippedInserts.erase (AudioEngine::masterId);
    pluginStateCache.clear(); // (lo del último guardado era de la obra anterior)
    masterInsertCache = project.song.masterInserts;
    openedPlugins.clear();
    // Mientras un plugin se carga cuenta como los que faltan: si justo entonces se guarda, no se pierde
    engine.forgetPendingPlugins();
    const int load = ++instrumentsLoad;
    auto waitFor = [this] (uint32_t id, const Track::InsertEffect& fx)
    {
        auto& list = skippedInserts[id];
        list.erase (std::remove_if (list.begin(), list.end(), [&] (const auto& x) { return x.slot == fx.slot; }), list.end());
        list.push_back (fx);
    };
    auto loaded = [this] (uint32_t id, int slot)
    {
        auto it = skippedInserts.find (id);
        if (it == skippedInserts.end()) return;
        auto& list = it->second;
        list.erase (std::remove_if (list.begin(), list.end(), [&] (const auto& x) { return x.slot == slot; }), list.end());
        if (list.empty()) skippedInserts.erase (it);
    };
    for (auto& fx : project.song.masterInserts)
    {
        juce::PluginDescription fxDesc;
        auto fxXml = juce::parseXML (fx.pluginXml);
        if (fxXml == nullptr || ! fxDesc.loadFromXml (*fxXml))
            continue;
        if (skipPluginNames.contains (fxDesc.name))
        {
            waitFor (AudioEngine::masterId, fx);
            continue;
        }
        waitFor (AudioEngine::masterId, fx);
        engine.loadInsert (AudioEngine::masterId, fx.slot, fxDesc, fx.state, fx.bypass, [this, load, loaded, slot = fx.slot, name = fxDesc.name] (const juce::String& error)
        {
            if (load != instrumentsLoad) return; // (de la obra anterior)
            if (error.isEmpty())
                loaded (AudioEngine::masterId, slot);
            else
            {
                // Con su sonido grabado, suena igual: no hace falta avisar
                if (project.song.rendered == nullptr)
                    missingPlugins ("Faltan plugins", txt ("No se pudo cargar el efecto del master: ") + name + ".");
                else
                    applog::write ("Sin el efecto del master " + name + " (suena lo grabado)");
            }
            master.repaint();
        });
    }
    // Sonidos del sintetizador interno guardados con la obra (y, en las pistas con un plugin, lo que suena mientras se
    // carga o si aquí no está: General MIDI con el set de siempre)
    for (auto& t : project.song.tracks)
        if (t.pluginXml.isNotEmpty() || t.synthPatch.isNotEmpty())
            if (auto* synth = dynamic_cast<BasicSynth*> (engine.getProcessor (t.id)))
            {
                synth->setPatch (t.pluginXml.isEmpty() ? SynthPatch::fromJson (t.synthPatch)
                                                       : SynthPatch::generalMidiPatch (SynthPatch::oldWorksRecorded.load()));
                synth->setGmProgram (juce::jmax (0, t.program));
                if (synth->isRecorded() && project.song.rendered == nullptr)
                    prepareSoundFont();
            }
    auto missing = std::make_shared<juce::StringArray>();

    for (auto& t : project.song.tracks)
    {
        for (auto& fx : t.inserts)
        {
            juce::PluginDescription fxDesc;
            auto fxXml = juce::parseXML (fx.pluginXml);
            if (fxXml == nullptr || ! fxDesc.loadFromXml (*fxXml))
                continue;
            if (skipPluginNames.contains (fxDesc.name))
            {
                waitFor (t.id, fx); // se conserva al guardar
                continue;
            }
            waitFor (t.id, fx);
            engine.loadInsert (t.id, fx.slot, fxDesc, fx.state, fx.bypass, [this, missing, load, loaded, slot = fx.slot, id = t.id, name = fxDesc.name] (const juce::String& error)
            {
                if (load != instrumentsLoad) return; // (de la obra anterior)
                if (error.isEmpty())
                    loaded (id, slot);
                else
                {
                    missing->addIfNotAlreadyThere (name);
                   #if JUCE_WASM
                    if (! renderCovers (id))
                    {
                        statusNotice = txt ("En la web no hay plugins: suena sin ") + missing->joinIntoString (", ")
                                     + txt (". Para oírla como en el equipo de quien la hizo, hay que publicarla con su sonido grabado");
                        statusNoticeUntil = juce::Time::getMillisecondCounter() + 20000;
                        updateStatus();
                    }
                   #else
                    if (! renderCovers (id))
                        missingPlugins ("Faltan plugins", txt ("No se pudieron cargar: ") + missing->joinIntoString (", ") + ".");
                   #endif
                    else
                        applog::write ("Sin el efecto " + name + " (suena lo grabado)");
                }
                project.notifyChanged (false);
            });
        }

        if (t.pluginXml.isEmpty())
            continue;

        juce::PluginDescription desc;
        auto xml = juce::parseXML (t.pluginXml);
        if (xml == nullptr || ! desc.loadFromXml (*xml))
            continue;
        if (skipPluginNames.contains (desc.name))
        {
            skippedInstruments[t.id] = { t.pluginXml, t.pluginState }; // se conserva al guardar
            continue;
        }

        skippedInstruments[t.id] = { t.pluginXml, t.pluginState };
        engine.loadPlugin (t.id, desc, t.pluginState, [this, missing, load, id = t.id, name = desc.name] (const juce::String& error)
        {
            if (load != instrumentsLoad) return; // (de la obra anterior)
            if (error.isEmpty())
                skippedInstruments.erase (id);
            else
            {
                if (renderCovers (id))
                {
                    // Con su sonido grabado, la pista suena igual: no hace falta avisar
                    applog::write ("Sin el instrumento " + name + " (suena lo grabado)");
                    project.notifyChanged (false);
                    return;
                }
                missing->addIfNotAlreadyThere (name);
               #if JUCE_WASM
                // En la web no hay plugins: decirlo sin una ventana que cerrar
                statusNotice = txt ("En la web no hay plugins: ") + missing->joinIntoString (", ")
                             + txt (" suena con el sintetizador básico. Para oírla como en el equipo de quien la hizo, hay que publicarla con su sonido grabado");
                statusNoticeUntil = juce::Time::getMillisecondCounter() + 20000;
                updateStatus();
                project.notifyChanged (false);
                return;
               #endif
                missingPlugins ("Faltan instrumentos",
                           txt ("No se pudieron cargar: ") + missing->joinIntoString (", ")
                               + txt (".\nEsas pistas usarán el sintetizador básico."));
            }
            project.notifyChanged (false);
        });
    }
}

//==============================================================================
juce::StringArray MainComponent::trackNames() const
{
    juce::StringArray names;
    for (int i = 0; i < (int) project.song.tracks.size(); ++i)
        names.add (juce::String (i + 1) + " - " + project.song.tracks[(size_t) i].name);
    return names;
}

namespace
{
juce::StringArray scopeNames() { return { txt ("Notas seleccionadas"), "Pista actual", "Todas las pistas" }; }
}

void MainComponent::dialogSelectMeasures()
{
    auto f = std::make_unique<Form>();
    const int last = project.song.numMeasures();
    const int cur = project.song.measureAt (project.cursorTick) + 1;
    f->addNumber ("from", txt ("Del compás:"), 1, 9999, cur);
    f->addNumber ("to", txt ("Al compás:"), 1, 9999, juce::jmin (cur, last));
    f->addRadio ("mode", "", { txt ("Nueva selección"), txt ("Añadir a la selección") }, 0);
    Form::show (std::move (f), "Seleccionar compases", [this] (Form& form)
    {
        project.selectMeasures (form.getInt ("from") - 1, form.getInt ("to") - 1, form.getInt ("mode") == 1);
    });
}

void MainComponent::dialogSelectTracks()
{
    auto f = std::make_unique<Form>();
    f->addList ("tracks", "Pistas:", trackNames(), true, { project.currentTrack }, 160);
    Form::show (std::move (f), "Seleccionar pistas", [this] (Form& form)
    {
        std::set<int> indices;
        for (int i : form.getSelected ("tracks")) indices.insert (i);
        project.selectTracks (indices);
    });
}

void MainComponent::dialogClef()
{
    auto f = std::make_unique<Form>();
    f->addCombo ("track", "Pista:", trackNames(), project.currentTrack);
    const auto* t = project.track();
    const int current = t == nullptr ? 0 : (int) t->shownClef();
    // Orden como en Midisoft: sol, fa, sol 8va, fa 8va (y el gran pentagrama de piano)
    static const Clef order[] = { Clef::Treble, Clef::Bass, Clef::Treble8va, Clef::Bass8va, Clef::Grand, Clef::Treble8vb, Clef::Bass8vb,
                                  Clef::Percussion, Clef::PercussionLine };
    int selected = 0;
    for (int i = 0; i < 9; ++i) if ((int) order[i] == current) selected = i;
    f->addRadio ("clef", "Tipo de clave:", { "Clave de sol", "Clave de fa", "Clave de sol 8va", "Clave de fa 8va", "Piano (sol + fa)",
                                              "Clave de sol 8vb", "Clave de fa 8vb", txt ("Percusión (cinco líneas)"), txt ("Percusión (una línea)") }, selected);
    f->addNote (txt ("La clave se aplica a toda la pista."));
    Form::show (std::move (f), "Cambiar clave", [this] (Form& form)
    {
        static const Clef orderOk[] = { Clef::Treble, Clef::Bass, Clef::Treble8va, Clef::Bass8va, Clef::Grand, Clef::Treble8vb, Clef::Bass8vb,
                                        Clef::Percussion, Clef::PercussionLine };
        project.setClef (form.getInt ("track"), orderOk[juce::jlimit (0, 8, form.getInt ("clef"))]);
    });
}

void MainComponent::dialogTimeSignature()
{
    auto f = std::make_unique<Form>();
    f->addNumber ("num", txt ("Pulsos por compás:"), 1, 32, project.song.timeSigNum);
    const juce::StringArray dens { "2", "4", "8", "16" };
    f->addCombo ("den", "Figura del pulso:", { "2 (blanca)", "4 (negra)", "8 (corchea)", "16 (semicorchea)" },
                 dens.indexOf (juce::String (project.song.timeSigDen)));
    f->addNote (txt ("Este es el compás del principio. Para cambiarlo a mitad de la obra: Alt + rueda o doble clic sobre las cifras, o el botón Compás de la paleta."));
    Form::show (std::move (f), txt ("Compás"), [this] (Form& form)
    {
        static const int values[] = { 2, 4, 8, 16 };
        project.setTimeSignature (form.getInt ("num"), values[juce::jlimit (0, 3, form.getInt ("den"))]);
    });
}

void MainComponent::dialogKeySignature()
{
    auto f = std::make_unique<Form>();
    juce::StringArray keys;
    for (int k = -7; k <= 7; ++k)
        keys.add (notation::keyName (k) + "  (" + (k == 0 ? juce::String ("sin alteraciones")
                                                          : juce::String (std::abs (k)) + (k > 0 ? " #" : " b")) + ")");
    f->addList ("key", "Tonalidad:", keys, false, { project.song.keyFifths + 7 }, 260);
    Form::show (std::move (f), "Armadura", [this] (Form& form)
    {
        const auto sel = form.getSelected ("key");
        if (! sel.isEmpty())
            project.setKeySignature (sel[0] - 7);
    });
}

int MainComponent::lyricStartTick() const
{
    // En la nota elegida (la primera de la selección) o en la del cursor
    int tick = project.cursorTick;
    if (! project.selection.empty())
    {
        int first = std::numeric_limits<int>::max();
        for (auto& n : project.song.tracks[(size_t) project.currentTrack].notes)
            if (project.selection.count (n.id) > 0)
                first = std::min (first, n.start);
        if (first != std::numeric_limits<int>::max())
            tick = first;
    }
    return tick;
}

void MainComponent::startLyricsHere()
{
    const int tick = lyricStartTick();
    if (project.song.tracks[(size_t) project.currentTrack].notes.empty())
    {
        showError (txt ("Escribir letra"), txt ("La pista no tiene notas: la letra va debajo de las notas, una sílaba en cada una."));
        return;
    }
    canvas.startLyrics (project.currentTrack, tick);
}

namespace
{
/** Fuente, tamaño y estilo de la letra, con una muestra. */
class LyricFontPanel : public juce::Component
{
public:
    LyricFontPanel (const Song& song)
    {
        names = juce::Font::findAllTypefaceNames();
        family.addItem (txt ("(la de siempre)"), 1);
        for (int i = 0; i < names.size(); ++i)
            family.addItem (names[i], i + 2);
        const int index = names.indexOf (song.lyricFontName);
        family.setSelectedId (index >= 0 ? index + 2 : 1, juce::dontSendNotification);
        size.setRange (40, 300, 5);
        size.setValue (song.lyricFontSize, juce::dontSendNotification);
        size.setTextValueSuffix (" %");
        size.setTextBoxStyle (juce::Slider::TextBoxRight, false, 60, 20);
        bold.setButtonText ("Negrita");
        italic.setButtonText ("Cursiva");
        bold.setToggleState (song.lyricBold, juce::dontSendNotification);
        italic.setToggleState (song.lyricItalic, juce::dontSendNotification);
        for (auto* c : std::initializer_list<juce::Component*> { &family, &size, &bold, &italic })
            addAndMakeVisible (c);
        family.onChange = [this] { repaint(); };
        size.onValueChange = [this] { repaint(); };
        bold.onClick = [this] { repaint(); };
        italic.onClick = [this] { repaint(); };
        setSize (420, 150);
    }

    juce::String fontName() const { return family.getSelectedId() > 1 ? names[family.getSelectedId() - 2] : juce::String(); }
    int fontSize() const { return (int) size.getValue(); }
    bool isBold() const { return bold.getToggleState(); }
    bool isItalic() const { return italic.getToggleState(); }

    void resized() override
    {
        auto r = getLocalBounds();
        family.setBounds (r.removeFromTop (26));
        r.removeFromTop (6);
        auto line = r.removeFromTop (24);
        bold.setBounds (line.removeFromRight (80));
        italic.setBounds (line.removeFromRight (80));
        size.setBounds (line);
    }

    void paint (juce::Graphics& g) override
    {
        auto r = getLocalBounds().withTrimmedTop (62).toFloat();
        g.setColour (juce::Colours::white);
        g.fillRect (r);
        g.setColour (juce::Colour (0xff808080));
        g.drawRect (r);
        const float h = 9.0f * 1.55f * (float) fontSize() / 100.0f * 1.4f;
        const int style = (isBold() ? juce::Font::bold : 0) | (isItalic() ? juce::Font::italic : 0);
        g.setFont (fontName().isNotEmpty() ? juce::Font (juce::FontOptions (fontName(), h, style)) : juce::Font (juce::FontOptions (h, style)));
        g.setColour (juce::Colours::black);
        g.drawText (txt ("Can - ta, can - ta la can - ción"), r, juce::Justification::centred);
    }

private:
    juce::StringArray names;
    juce::ComboBox family;
    juce::Slider size;
    juce::ToggleButton bold, italic;
};
} // namespace

namespace
{
/** "Poner letra completa": se escribe o se pega la letra; se separa en sílabas (según el idioma),
    se puede corregir a mano y se reparte una sílaba por nota. */
class FullLyricsPanel : public juce::Component
{
public:
    FullLyricsPanel (int notesFromHere, juce::PropertiesFile& p) : props (p), notes (notesFromHere)
    {
        for (int i = 0; i < hyphen::kNumLanguages; ++i)
            language.addItem (txt (hyphen::languageName ((hyphen::Language) i)), i + 1);
        language.setSelectedId (props.getIntValue ("lyricsLanguage", 0) + 1, juce::dontSendNotification);
        addAndMakeVisible (language);
        separate.setButtonText (txt ("Separar sílabas"));
        separate.setTooltip (txt ("Separa con guiones las palabras que aún no los llevan. Luego se puede corregir a mano."));
        separate.onClick = [this] { text.setText (hyphen::hyphenate (text.getText(), lang())); };
        addAndMakeVisible (separate);
        text.setMultiLine (true, true);
        text.setReturnKeyStartsNewLine (true);
        text.setFont (juce::FontOptions (16.0f));
        text.onTextChange = [this] { updateInfo(); };
        addAndMakeVisible (text);
        replace.setButtonText (txt ("Sustituir la letra que haya desde esta nota"));
        insert.setButtonText (txt ("Meterla delante (la que había se corre hacia delante)"));
        replace.setRadioGroupId (77);
        insert.setRadioGroupId (77);
        replace.setToggleState (true, juce::dontSendNotification);
        addAndMakeVisible (replace);
        addAndMakeVisible (insert);
        hint.setText (txt ("Una sílaba por nota. Guion entre sílabas (can-ción); _ = nota sin sílaba (la anterior se alarga); "
                           "~ = dos palabras en la misma nota (de~a). Si no pones ningún guion, se separa sola al aplicar."),
                      juce::dontSendNotification);
        hint.setFont (juce::FontOptions (12.0f));
        hint.setAlpha (0.72f); // (más suave que el texto normal, con el color del tema)
        hint.setJustificationType (juce::Justification::topLeft);
        addAndMakeVisible (hint);
        addAndMakeVisible (info);
        setSize (560, 360);
        updateInfo();
    }

    hyphen::Language lang() const { return (hyphen::Language) juce::jmax (0, language.getSelectedId() - 1); }

    juce::StringArray syllables() const
    {
        auto t = text.getText();
        if (! t.containsAnyOf ("-_~") && lang() != hyphen::Language::None)
            t = hyphen::hyphenate (t, lang());
        return hyphen::tokens (t);
    }

    bool replacing() const { return replace.getToggleState(); }
    void focusText() { if (text.isShowing()) text.grabKeyboardFocus(); }
    void remember() { props.setValue ("lyricsLanguage", language.getSelectedId() - 1); }

    void resized() override
    {
        auto r = getLocalBounds();
        auto top = r.removeFromTop (26);
        language.setBounds (top.removeFromLeft (250));
        top.removeFromLeft (8);
        separate.setBounds (top.removeFromLeft (140));
        r.removeFromTop (6);
        hint.setBounds (r.removeFromBottom (44));
        insert.setBounds (r.removeFromBottom (22));
        replace.setBounds (r.removeFromBottom (22));
        info.setBounds (r.removeFromBottom (22));
        text.setBounds (r.withTrimmedBottom (4));
    }

private:
    void updateInfo()
    {
        const int n = syllables().size();
        juce::String s;
        s << n << txt (n == 1 ? " sílaba" : " sílabas") << "  ·  " << notes << txt (notes == 1 ? " nota desde aquí" : " notas desde aquí");
        if (n > notes)
            s << txt ("  —  sobran ") << (n - notes) << txt (": quedan esperando al final (en rojo)");
        info.setText (s, juce::dontSendNotification);
        info.setColour (juce::Label::textColourId, n > notes ? juce::Colour (0xffb00020) : juce::Colours::black);
    }

    juce::PropertiesFile& props;
    int notes;
    juce::ComboBox language;
    juce::TextButton separate;
    juce::TextEditor text;
    juce::ToggleButton replace, insert;
    juce::Label hint, info;
};
} // namespace

void MainComponent::dialogFullLyrics (int trackIndex, int tick)
{
    if (trackIndex < 0 || trackIndex >= (int) project.song.tracks.size())
        return;
    const auto onsets = project.song.tracks[(size_t) trackIndex].onsetTicks();
    const int startSlot = Track::lyricSlotOf (tick, onsets);
    const int notesHere = juce::jmax (0, (int) onsets.size() - startSlot);
    auto* box = new juce::AlertWindow (txt ("Poner letra completa"),
                                       txt ("Pista: ") + project.song.tracks[(size_t) trackIndex].name
                                           + txt (", desde la nota ") + project.song.formatPosition (Track::slotTick (startSlot, onsets)),
                                       juce::MessageBoxIconType::NoIcon, this);
    auto panel = std::make_shared<FullLyricsPanel> (notesHere, *settings.getUserSettings());
    box->addCustomComponent (panel.get());
    box->addButton ("Aplicar", 1);
    box->addButton ("Cancelar", 0, juce::KeyPress (juce::KeyPress::escapeKey));
    box->enterModalState (true, juce::ModalCallbackFunction::create ([this, panel, trackIndex, tick] (int result)
    {
        if (result != 1)
            return;
        panel->remember();
        const auto syl = panel->syllables();
        if (syl.isEmpty())
            return;
        project.checkpoint();
        project.song.tracks[(size_t) trackIndex].placeLyrics (tick, syl, panel->replacing(), [this] { return project.song.newId(); });
        project.notifyChanged();
        layoutTracks();
        canvas.repaint();
    }), true);
    juce::Timer::callAfterDelay (50, [panel] { panel->focusText(); });
}

void MainComponent::dialogLyricFont()
{
    auto* box = new juce::AlertWindow (txt ("Fuente de la letra"), txt ("Se guarda con la obra. El tamaño es relativo al de la partitura (sigue al zoom)."),
                                       juce::MessageBoxIconType::NoIcon, this);
    auto panel = std::make_shared<LyricFontPanel> (project.song);
    box->addCustomComponent (panel.get());
    box->addButton ("Aceptar", 1, juce::KeyPress (juce::KeyPress::returnKey));
    box->addButton ("Cancelar", 0, juce::KeyPress (juce::KeyPress::escapeKey));
    box->enterModalState (true, juce::ModalCallbackFunction::create ([this, panel] (int result)
    {
        if (result != 1)
            return;
        project.checkpoint();
        auto& s = project.song;
        s.lyricFontName = panel->fontName();
        s.lyricFontSize = panel->fontSize();
        s.lyricBold = panel->isBold();
        s.lyricItalic = panel->isItalic();
        project.notifyChanged();
        layoutTracks();
    }), true);
}

void MainComponent::dialogTempo()
{
    dialogTempoAt (project.cursorTick);
}

void MainComponent::dialogTempoAt (int tick)
{
    // El tempo de la obra (el del principio) o un cambio desde el cursor (o desde la marca ♩ = ...)
    const auto& song = project.song;
    tick = juce::jmax (0, tick);
    const bool hereIsChange = song.tempoChanges.count (tick) > 0;
    const auto where = song.formatPosition (tick);
    auto f = std::make_unique<Form>();
    juce::StringArray places { txt ("Toda la obra (el tempo del principio)") };
    if (tick > 0)
        places.add (txt ("Desde aquí (") + where + txt ("): cambio de tempo"));
    if (hereIsChange)
        places.add (txt ("Quitar el cambio de tempo de aquí (") + where + ")");
    f->addCombo ("where", txt ("Dónde:"), places, tick > 0 ? 1 : 0);
    f->addNumber ("tempo", "Negras por minuto:", 10, 400, tick > 0 ? song.tempoAt (tick) : song.tempo);
    if (! song.tempoChanges.empty())
    {
        int hidden = 0;
        for (auto& [t, c] : song.tempoChanges) hidden += c.written ? 0 : 1;
        f->addNote (txt ("La obra tiene ") + juce::String ((int) song.tempoChanges.size()) + txt (" cambios de tempo")
                    + (hidden > 0 ? txt (" (") + juce::String (hidden) + txt (" de la interpretación, que no se ven en la partitura: el rubato)") : juce::String())
                    + txt (". Los escritos se ven como ♩ = ... encima de la partitura; doble clic en uno para cambiarlo."));
    }
    Form::show (std::move (f), "Tempo", [this, tick] (Form& form)
    {
        const int where = form.getInt ("where");
        const double bpm = form.getDouble ("tempo");
        if (where == 0) project.setTempoAt (0, bpm);
        else if (where == 1 && tick > 0) project.setTempoAt (tick, bpm);
        else project.removeTempoChange (tick);
    });
}

void MainComponent::dialogScaleVelocity()
{
    auto f = std::make_unique<Form>();
    f->addCombo ("scope", "Aplicar a:", scopeNames(), project.selection.empty() ? 1 : 0);
    f->addNumber ("percent", "Porcentaje:", 1, 400, 100);
    f->addNumber ("add", "Sumar:", -127, 127, 0);
    f->addNote (txt ("Nueva velocidad = velocidad × porcentaje / 100 + sumar."));
    Form::show (std::move (f), "Escalar velocidad", [this] (Form& form)
    {
        project.scaleVelocity ((Scope) form.getInt ("scope"), form.getInt ("percent"), form.getInt ("add"));
    });
}

void MainComponent::dialogTranspose()
{
    auto f = std::make_unique<Form>();
    f->addCombo ("scope", "Aplicar a:", scopeNames(), project.selection.empty() ? 1 : 0);
    f->addNumber ("semitones", "Semitonos:", -48, 48, 0);
    Form::show (std::move (f), "Transportar", [this] (Form& form)
    {
        project.transpose ((Scope) form.getInt ("scope"), form.getInt ("semitones"));
    });
}

void MainComponent::dialogQuantize()
{
    auto f = std::make_unique<Form>();
    f->addCombo ("scope", "Aplicar a:", scopeNames(), project.selection.empty() ? 1 : 0);
    f->addCombo ("grid", "Ajustar a:", { "Negra", "Corchea", "Corchea de tresillo", "Semicorchea", "Semicorchea de tresillo", "Fusa" }, 3);
    f->addCheck ("starts", "Ajustar el inicio de las notas", true);
    f->addCheck ("durations", txt ("Ajustar la duración de las notas"), true);
    Form::show (std::move (f), "Cuantizar", [this] (Form& form)
    {
        static const int grids[] = { kPPQ, kPPQ / 2, kPPQ / 3, kPPQ / 4, kPPQ / 6, kPPQ / 8 };
        project.quantize ((Scope) form.getInt ("scope"), grids[juce::jlimit (0, 5, form.getInt ("grid"))],
                          form.getBool ("starts"), form.getBool ("durations"));
    });
}

void MainComponent::dialogInsertMeasure()
{
    auto f = std::make_unique<Form>();
    f->addNumber ("at", txt ("Antes del compás:"), 1, 9999, project.song.measureAt (project.cursorTick) + 1);
    f->addNumber ("count", txt ("Número de compases:"), 1, 999, 1);
    Form::show (std::move (f), txt ("Insertar compás"), [this] (Form& form)
    {
        project.insertMeasures (form.getInt ("at") - 1, form.getInt ("count"));
    });
}

void MainComponent::dialogDeleteMeasure()
{
    auto f = std::make_unique<Form>();
    const int cur = project.song.measureAt (project.cursorTick) + 1;
    f->addNumber ("from", txt ("Del compás:"), 1, 9999, project.measures.active() ? project.measures.from + 1 : cur);
    f->addNumber ("to", txt ("Al compás:"), 1, 9999, project.measures.active() ? project.measures.to + 1 : cur);
    f->addNote (txt ("Se borran los compases en todas las pistas y la música posterior se adelanta."));
    Form::show (std::move (f), txt ("Borrar compás"), [this] (Form& form)
    {
        project.deleteMeasures (form.getInt ("from") - 1, form.getInt ("to") - 1);
    });
}

void MainComponent::dialogTrackInsert()
{
    auto f = std::make_unique<Form>();
    f->addText ("name", txt ("Descripción:"), "Pista " + juce::String ((int) project.song.tracks.size() + 1));
    f->addCombo ("clef", "Clave:", { "Clave de sol", "Clave de fa", "Piano (sol + fa)", "Clave de sol 8va", "Clave de fa 8va" }, 0);
    auto positions = trackNames();
    positions.add ("(al final)");
    f->addCombo ("position", "Insertar antes de:", positions, positions.size() - 1);
    Form::show (std::move (f), "Insertar pista nueva", [this] (Form& form)
    {
        project.insertTrack (form.getText ("name"), (Clef) form.getInt ("clef"), form.getInt ("position"));
    });
}

void MainComponent::dialogTrackDelete()
{
    auto f = std::make_unique<Form>();
    f->addCombo ("track", "Pista:", trackNames(), project.currentTrack);
    f->addNote (txt ("Se borran la pista y todas sus notas (se puede deshacer con Ctrl+Z)."));
    Form::show (std::move (f), "Borrar pista", [this] (Form& form)
    {
        const int i = form.getInt ("track");
        if (i >= 0 && i < (int) project.song.tracks.size())
            closeEditor (project.song.tracks[(size_t) i].id);
        project.deleteTrack (i);
    });
}

void MainComponent::dialogTrackMove()
{
    auto f = std::make_unique<Form>();
    f->addCombo ("track", "Pista:", trackNames(), project.currentTrack);
    juce::StringArray positions;
    for (int i = 0; i < (int) project.song.tracks.size(); ++i) positions.add (txt ("Posición ") + juce::String (i + 1));
    f->addCombo ("to", "Mover a:", positions, project.currentTrack);
    Form::show (std::move (f), "Mover pista", [this] (Form& form) { project.moveTrack (form.getInt ("track"), form.getInt ("to")); });
}

void MainComponent::dialogTrackCopy()
{
    auto f = std::make_unique<Form>();
    f->addCombo ("track", "Copiar la pista:", trackNames(), project.currentTrack);
    f->addNote (txt ("La copia se coloca justo debajo, con el sintetizador básico como instrumento."));
    Form::show (std::move (f), "Copiar pista", [this] (Form& form) { project.copyTrack (form.getInt ("track")); });
}

void MainComponent::dialogTrackCombine()
{
    auto f = std::make_unique<Form>();
    f->addCombo ("source", "Juntar la pista:", trackNames(), project.currentTrack);
    f->addCombo ("destination", "Con la pista:", trackNames(), project.currentTrack == 0 ? 1 : 0);
    f->addNote (txt ("Las notas de la primera pasan a la segunda y la primera se elimina."));
    Form::show (std::move (f), "Unir dos pistas", [this] (Form& form)
    {
        project.combineTracks (form.getInt ("source"), form.getInt ("destination"));
    });
}

void MainComponent::dialogTrackRechannel()
{
    auto f = std::make_unique<Form>();
    f->addCombo ("track", "Pista:", trackNames(), project.currentTrack);
    juce::StringArray channels;
    for (int c = 1; c <= 16; ++c) channels.add (juce::String (c));
    f->addCombo ("channel", "Nuevo canal MIDI:", channels, project.track() != nullptr ? project.track()->channel - 1 : 0);
    Form::show (std::move (f), "Cambiar canal", [this] (Form& form)
    {
        project.rechannelTrack (form.getInt ("track"), form.getInt ("channel") + 1);
    });
}

void MainComponent::dialogTrackSplit()
{
    auto f = std::make_unique<Form>();
    f->addCombo ("track", "Pista:", trackNames(), project.currentTrack);
    juce::StringArray pitches;
    for (int p = 36; p <= 84; ++p) pitches.add (notation::noteName (p, 0, 0));
    f->addCombo ("pitch", "Punto de corte:", pitches, 60 - 36);
    f->addNote (txt ("Las notas por debajo del punto de corte pasan a una pista nueva."));
    Form::show (std::move (f), "Dividir por altura", [this] (Form& form)
    {
        project.splitByPitch (form.getInt ("track"), 36 + form.getInt ("pitch"));
    });
}

//==============================================================================
void MainComponent::maybeSave (std::function<void()> then)
{
    if (! project.dirty)
    {
        then();
        return;
    }

    auto options = juce::MessageBoxOptions()
                       .withIconType (juce::MessageBoxIconType::QuestionIcon)
                       .withTitle ("Cambios sin guardar")
                       .withMessage (txt ("¿Quieres guardar los cambios?")
                                     + (ephemeralSession ? juce::String()
                                                         : txt ("\n\n(Si eliges No guardar, queda una copia en Archivo › Copias de seguridad.)")))
                       .withButton ("Guardar")
                       .withButton ("No guardar")
                       .withButton ("Cancelar")
                       .withAssociatedComponent (this);

    // Lo siguiente (el diálogo de abrir o de guardar), cuando esta pregunta ya se ha ido del todo:
    // en Windows, abierto desde dentro de su respuesta, no llegaba a salir
    juce::Component::SafePointer<MainComponent> safe (this);
    juce::AlertWindow::showAsync (options, [safe, then] (int result)
    {
        juce::Timer::callAfterDelay (60, [safe, then, result]
        {
            if (safe == nullptr) return;
            applog::write ("Cambios sin guardar: respuesta " + juce::String (result));
            if (result == 1)
                safe->save ([then] (bool ok) { if (ok) then(); });
            else if (result == 2)
            {
                safe->backupNow(); // por si era un error: queda en Archivo > Copias de seguridad
                then();
            }
        });
    });
}

void MainComponent::applyPlaybackScale()
{
    engine.setTempoScale (project.song.playbackScale);
    transport.setTempoScale (project.song.playbackScale);
}

void MainComponent::newProject()
{
    maybeSave ([this]
    {
        cloudWork = {}; // (después de guardar: la que se deja puede ser de la nube, y es allí donde se guarda)
        cloudPending = false;
        stopPlayback();
        editorWindows.clear();
        insertWindows.clear();
        project.newSong();
        workSince = 0;
        // (Compartiendo entre equipos, de cero es de cero: lo de los demás no se pone solo. Esto nuevo se mandará en
        // cuanto tenga algo; lo que se deja, si sigue allí, queda ofrecido en el botón de la barra de estado)
        if (deviceShare != nullptr) deviceShare->workReplaced();
        workName.clear();
        resetRenderedSoundState();
        songThemeShown = {}; // de cero: lo de tus otros equipos ya se puede ver
        songLayoutShown = false;
        restoreOwnTheme();   // si el que se ve vino con el trabajo de otro equipo
        applyDefaultTheme(); // de cero: con el tema por defecto (si hay uno elegido)
        engine.forgetRemoved();
        engine.syncTracks (project.song);
        engine.clearMasterInserts();
        skippedInserts.erase (AudioEngine::masterId);
        master.repaint();
        applyPlaybackScale();
        canvas.scrollTick = 0;
        focusScore();
    });
}

void MainComponent::openFile (const juce::File& file)
{
    cloudWork = {}; // otra obra: ya no es la de la nube (si lo es, se vuelve a poner después)
    cloudPending = false;
    reviewWindow.reset(); // era de la obra anterior
    Song song;
    juce::String error;
    const bool isMidi = file.hasFileExtension ("mid;midi;kar;rmi");
    const bool isXml = io::isMusicXmlFile (file);
    applog::doing (txt ("Abrir «") + file.getFileName() + txt ("» (") + juce::File::descriptionOfSizeInBytes (file.getSize()) + ")");
    const Working working (txt ("Abriendo «") + file.getFileNameWithoutExtension() + txt ("»..."), file.getSize() > (isMidi ? 150 * 1024 : 2 * 1024 * 1024));
    const auto began = juce::Time::getMillisecondCounter();
    const juce::ScopeGuard told { [began] { if (const auto ms = juce::Time::getMillisecondCounter() - began; ms > 300) applog::write (txt ("Abierta en ") + juce::String (ms / 1000.0, 1) + " s"); } };
    const bool ok = isMidi ? io::importMidi (file, song, error)
                  : isXml ? io::importMusicXml (file, song, error)
                          : io::loadProject (file, song, error);
    if (! ok)
    {
        showError ("No se pudo abrir el archivo", error);
        return;
    }
    if (song.soundRef.isNotEmpty())
        backupStore().restoreSound (song); // una copia de seguridad: su sonido grabado está aparte

    stopPlayback();
    resetRenderedSoundState();
    editorWindows.clear();
    insertWindows.clear();
    // MIDI importado: todas las pistas por el mismo aparato General MIDI. Por defecto, el interno;
    // con la opción, el sintetizador GS de Windows (u otro puerto GM)
    if (isMidi && settings.getUserSettings()->getBoolValue ("midiImportOnPort", false))
    {
        const auto outs = AudioEngine::midiOutputs();
        int best = -1;
        for (int i = 0; i < outs.size(); ++i)
            if (best < 0 || outs[i].name.containsIgnoreCase ("GS Wavetable"))
                best = outs[i].name.containsIgnoreCase ("GS Wavetable") || best < 0 ? i : best;
        if (best >= 0)
            for (auto& t : song.tracks)
            {
                t.midiOutput = outs[best].identifier;
                t.midiOutputName = outs[best].name;
            }
    }
    const auto songTheme = song.themeJson;
    const auto songLayout = song.layoutJson;
    shownIsShared = applyingShared;
    if (! applyingShared)
    {
        // Abierta a mano: es lo último que se ha hecho. Abierta sola al iniciar: es de cuando se guardó
        const auto saved = file.getLastModificationTime().toMilliseconds();
        workSince = restoringLast ? saved : juce::Time::currentTimeMillis();
        if (deviceShare != nullptr)
            deviceShare->workOpened (isMidi || isXml ? juce::File() : file, ! restoringLast, saved);
    }
    engine.midiInputDevices(); // (los que hay ahora)
    engine.settleMidi (song);  // los teclados y las salidas de sus pistas, los de este equipo
    project.setSong (std::move (song), isMidi || isXml ? juce::File() : file);
    workName = file.getFileNameWithoutExtension();
    canvas.scrollTick = 0;
    loadInstrumentsFromSong();
    applyPlaybackScale();
    // Con su sonido grabado: llega siempre con el candado cerrado (suena el audio que trae), venga de donde
    // venga (los instrumentos pueden tardar en cargarse: en cuanto corresponde, suena él)
    if (project.song.rendered != nullptr)
    {
        setListeningMode (true);
        refreshRenderedSound();
    }
    // Un MIDI (o MusicXML) importado: con el tema por defecto (si hay uno elegido)
    if (isMidi || isXml)
        applyDefaultTheme();
    // Aviso (se puede quitar): las dinámicas que se ven no venían en el MIDI, se han leído de él; y cuánto
    // se aparta lo que suena del original
    if (isMidi && project.song.reading.level > 0 && settings.getUserSettings()->getBoolValue ("readNotice", true))
    {
        const auto loss = dynamicsFromPlaying::loss (project.song);
        juce::String how = project.song.reading.level == 1
            ? txt ("Los símbolos solo representan lo leído: suena el original, tal cual.")
            : loss.changed == 0 ? txt ("Suena exactamente igual que el original: cada nota guarda su matiz respecto a esas marcas.")
                                : txt ("Respecto al original, ") + juce::String (loss.changed) + txt (" de ") + juce::String (loss.notes)
                                  + txt (" notas suenan distinto: de media todas se desvían un ") + juce::String (loss.meanPercent, 1)
                                  + txt (" %; la que más, un ") + juce::String (juce::roundToInt (loss.maxPercent)) + txt (" %.");
        const auto options = juce::MessageBoxOptions()
                               .withIconType (juce::MessageBoxIconType::InfoIcon)
                               .withTitle (txt ("Lectura de lo tocado"))
                               .withMessage (txt ("Este MIDI no trae dinámicas, reguladores ni acentos escritos: los que ves (")
                                             + juce::String (loss.dynamics + loss.hairpins - loss.extras) + txt (" normales y ") + juce::String (loss.extras)
                                             + txt (" extra, atenuados) se han leído de cómo está tocado.\n\n") + how
                                             + txt ("\n\nSi cambias esas marcas, o pides menos exactitud, dejará de ser idéntico "
                                                    "(también al exportarlo a MIDI). El original se guarda siempre en la sesión y se puede volver "
                                                    "a leer.\n\nSe ajusta o se desactiva en Reproducir › «Lectura de lo tocado»."))
                               .withButton (txt ("Ajustar..."))
                               .withButton (txt ("No avisar más"))
                               .withButton (txt ("Vale")) // (el último es el de Esc: que cerrar sin más no quite el aviso)
                               .withAssociatedComponent (this);
        juce::Component::SafePointer<MainComponent> safeNotice (this);
        juce::AlertWindow::showAsync (options, [safeNotice] (int result)
        {
            if (safeNotice == nullptr) return;
            if (result == 2)
                safeNotice->settings.getUserSettings()->setValue ("readNotice", false);
            else if (result == 1)
                juce::Timer::callAfterDelay (80, [safeNotice] { if (safeNotice != nullptr) safeNotice->showPlayingRead(); });
        });
    }
    // El tema con el que se guardó la obra (si la opción está activada)
    songThemeShown = {};
    songLayoutShown = false;
    if (songTheme.isNotEmpty() && ! keepThemeOnce && (applyingShared || settings.getUserSettings()->getBoolValue ("useSongTheme", true)))
    {
        const auto v = juce::JSON::parse (songTheme);
        if (v.isObject())
        {
            theme = Theme::fromVar (v, themeImagesFolder());
            applyTheme();
            if (! ephemeralSession) // la de un enlace se ve con su tema, pero el tuyo no cambia
                theme.saveTo (stateFile ("tema.json"), false, themeImagesFolder());
            songThemeShown = themeSignature(); // (lo que llegue luego de tus otros equipos no lo tapa)
        }
    }
    // Y la disposición con la que se guardó (Configuración: restaurarla o no)
    if (songLayout.isNotEmpty() && usesSongLayout())
    {
        applyLayout (juce::JSON::parse (songLayout), true); // (con sus tamaños, se guardara donde se guardara)
        songLayoutShown = true;
    }
    settings.getUserSettings()->setValue ("lastFolder", file.getParentDirectory().getFullPathName());
    if (! applyingShared) noteRecent (file);
    focusScore();
    importedFrom = isMidi || isXml ? file : juce::File();

    // Notas cuya duración no dice el archivo: se avisa y quedan seleccionadas para revisarlas
    if (isMidi)
    {
        int unsure = 0;
        project.selection.clear();
        for (auto& t : project.song.tracks)
            for (auto& n : t.notes)
                if (n.unsure)
                {
                    ++unsure;
                    project.selection.insert (n.id);
                }
        if (unsure > 0)
        {
            project.notifyChanged (false);
            auto* box = new juce::AlertWindow (txt ("Notas sin duración en el archivo"),
                juce::String (unsure) + txt (" notas no traen su duración en el archivo: su final está antes que su principio, "
                                             "o no tienen final (pasa, por ejemplo, con los MIDI exportados de Online Sequencer). "
                                             "Ahora suenan como en un reproductor: cada una hasta el siguiente final de esa tecla "
                                             "(a veces muchos compases).\n\n"
                                             "· Revisar una a una: escuchas cada nota en su contexto, con cada duración posible, y eliges.\n"
                                             "· Corte automático: cada una dura hasta que empieza la siguiente nota de su pista "
                                             "(sale del propio archivo, pero es una suposición; se deshace con Ctrl+Z).\n"
                                             "· Dejarlas así: quedan seleccionadas; Edición › Notas de duración dudosa › Revisarlas, para más tarde."),
                juce::MessageBoxIconType::InfoIcon, this);
            box->addButton (txt ("Revisar una a una..."), 1);
            box->addButton (txt ("Corte automático"), 2);
            box->addButton (txt ("Dejarlas así"), 0, juce::KeyPress (juce::KeyPress::escapeKey));
            box->enterModalState (true, juce::ModalCallbackFunction::create ([this] (int r)
            {
                if (r == 1)
                    showUnsureReview();
                else if (r == 2)
                {
                    project.checkpoint();
                    for (auto& t : project.song.tracks)
                        for (auto& n : t.notes)
                            if (n.unsure)
                            {
                                n.length = UnsureReview::untilNextOnset (t, n);
                                n.unsure = false;
                            }
                    project.clearSelection();
                    project.notifyChanged();
                }
            }), true);
        }
    }
}

namespace
{
enum class DropKind { None, Song, Theme, Sound, Image };
DropKind dropKind (const juce::File& f)
{
    if (f.hasFileExtension ("mid;midi;kar;rmi;session;sesion;musicxml;mxl;xml"))
        return DropKind::Song;
    if (f.hasFileExtension ("png;jpg;jpeg;gif;bmp"))
        return DropKind::Image;
    if (f.hasFileExtension ("json") && f.getSize() < 64 * 1024 * 1024)
    {
        const auto v = juce::JSON::parse (f.loadFileAsString());
        if (v.isObject() && v.hasProperty ("zonas"))
            return DropKind::Theme;
        if (v.isObject() && v.getProperty ("tipo", {}).toString() == "sonido-midi-score-recording-session")
            return DropKind::Sound;
    }
    return DropKind::None;
}
} // namespace

bool MainComponent::isInterestedInFileDrag (const juce::StringArray& files)
{
    for (auto& f : files)
        if (juce::File (f).hasFileExtension ("mid;midi;kar;rmi;session;sesion;musicxml;mxl;xml;json;syx;png;jpg;jpeg;gif;bmp"))
            return true;
    return false;
}

void MainComponent::paintOverChildren (juce::Graphics& g)
{
    // Lo que tarda en dibujarse la ventana entera: si es mucho, los temas no se aplican en cada paso de un
    // deslizador, sino al parar (requestApplyTheme)
    if (fullPaintStart > 0.0)
        themeApplyCost = (int) (juce::Time::getMillisecondCounterHiRes() - fullPaintStart);
    fullPaintStart = 0.0;
    if (! dropHover)
        return;
    g.setColour (juce::Colour (0xff0a5fd0).withAlpha (0.12f));
    g.fillAll();
    g.setColour (juce::Colour (0xff0a5fd0));
    g.drawRect (getLocalBounds(), 3);
}

void MainComponent::filesDropped (const juce::StringArray& files, int, int)
{
    dropHover = false;
    repaint();
    // Primero lo que se aplica (tema, sonido, imagen); la obra, la última (y solo una)
    juce::File song;
    juce::StringArray unknown;
    juce::Array<juce::File> dx7, additive;
    for (auto& path : files)
    {
        const juce::File f (path);
        if (f.hasFileExtension (".syx"))
        {
            dx7.add (f); // sonidos del DX7: todos a la lista, y el primero a la pista actual
            continue;
        }
        if (f.hasFileExtension (".aditivo"))
        {
            additive.add (f); // lo mismo con los aditivos
            continue;
        }
        const auto kind = dropKind (f);
        if (kind == DropKind::Song)
            song = f;
        else if (kind == DropKind::None)
            unknown.add (f.getFileName());
        else
            openDroppedFile (f);
    }
    if (! dx7.isEmpty())
        importFm6Files (project.currentTrack, dx7);
    if (! additive.isEmpty())
        importAdditiveFiles (project.currentTrack, additive);
    if (song.existsAsFile())
        maybeSave ([this, song] { openFile (song); });
    if (! unknown.isEmpty())
        showError (txt ("Archivos que no se pueden abrir"),
                   unknown.joinIntoString ("\n") + txt ("\n\nSe pueden arrastrar obras (.session), MIDI (.mid, .midi, .kar), "
                                                         "temas y sonidos (.json), sonidos del DX7 (.syx) e imágenes de fondo (.png, .jpg)."));
}

void MainComponent::openDroppedFile (const juce::File& f)
{
    switch (dropKind (f))
    {
        case DropKind::Song:
            maybeSave ([this, f] { openFile (f); });
            break;
        case DropKind::Theme:
        {
            themeWindow.reset(); // si estaba abierta, con el tema de antes
            Theme t;
            if (! Theme::loadFrom (f, themeImagesFolder(), t))
                return;
            // Se guarda con los demás temas y se usa ya
            themesFolder().createDirectory();
            auto target = themesFolder().getChildFile (juce::File::createLegalFileName (t.name.isNotEmpty() ? t.name : f.getFileNameWithoutExtension()) + ".json");
            if (target.existsAsFile() && target != f)
                target = target.getNonexistentSibling (false);
            t.saveTo (target, false, themeImagesFolder());
            theme = t;
            applyTheme();
            theme.saveTo (stateFile ("tema.json"), false, themeImagesFolder());
            break;
        }
        case DropKind::Sound:
        {
            // Al sintetizador interno de la pista actual (y a la lista de sonidos)
            SynthPatch patch;
            if (! SynthPatch::loadFrom (f, patch) || project.song.tracks.empty())
                return;
            BasicSynth::soundsFolder().createDirectory();
            auto target = BasicSynth::soundsFolder().getChildFile (juce::File::createLegalFileName (patch.name) + ".json");
            if (! target.existsAsFile())
                patch.saveTo (target);
            const auto& track = project.song.tracks[(size_t) project.currentTrack];
            const auto trackId = track.id;
            if (dynamic_cast<BasicSynth*> (engine.getProcessor (trackId)) == nullptr || track.usesMidiOutput())
                loadInstrument (trackId, nullptr);
            if (auto* synth = dynamic_cast<BasicSynth*> (engine.getProcessor (trackId)))
            {
                synth->setPatch (patch);
                soundTouched (trackId);
                synth->auditionNote (60);
            }
            project.dirty = true;
            project.notifyChanged();
            break;
        }
        case DropKind::Image:
        {
            themeWindow.reset();
            // Imagen tras la partitura (del tema actual)
            themeImagesFolder().createDirectory();
            auto target = themeImagesFolder().getChildFile (f.getFileName());
            if (target != f && ! (target.existsAsFile() && target.getSize() == f.getSize()))
            {
                if (target.existsAsFile())
                    target = target.getNonexistentSibling (false);
                f.copyFileTo (target);
            }
            theme.imageFile = target.getFileName();
            applyTheme();
            theme.saveTo (stateFile ("tema.json"), false, themeImagesFolder());
            break;
        }
        case DropKind::None:
            break;
    }
}

void MainComponent::prepareSoundFont()
{
    // El de serie, si no se ha elegido otro. Lo elige el dueño de lo de fábrica (FactoryStart); si no, GeneralUser GS
    const auto target = gmmap::stockSoundFontFile(), loaded = gmmap::soundFontFile();
    if (loaded == target || (loaded != juce::File() && ! gmmap::isStockSoundFont (loaded)) || soundFontFetched >= 0.0)
        return; // ya está, hay otro elegido, o en ello
    if (gmmap::soundFontLoading())
        if (const auto next = gmmap::soundFontWantedFile(); next == target || ! gmmap::isStockSoundFont (next))
            return;
    const auto& chosen = factorystart::current().soundFont;
    const auto url = chosen.path.isEmpty() ? juce::String ("dl/sonidos/GeneralUser-GS.sf2")
                                           : factoryThemesClient.publicUrl (chosen.entry()) + "?v=" + chosen.sha.substring (0, 12);
    juce::Component::SafePointer<MainComponent> safe (this);
    // Sin conexión, o a medias: más tarde, otra vez (y al elegir un instrumento SF2, en el momento)
    auto failed = [safe] (const juce::String& why)
    {
        if (safe == nullptr) return;
        if (! safe->soundFontFailed) applog::write ("SF2 de serie: " + why);
        safe->soundFontFailed = true;
        safe->soundFontProgress (-1.0);
        juce::Timer::callAfterDelay (5 * 60 * 1000, [safe] { if (safe != nullptr) safe->prepareSoundFont(); });
    };
    auto progress = [safe] (double f) { if (safe != nullptr) safe->soundFontProgress (f); };
    // ¿Sigue haciendo falta lo que se acaba de bajar? (entre medias se ha podido elegir otro, o cambiar el de serie)
    auto stillWanted = [safe, target]
    {
        safe->soundFontFailed = false;
        safe->soundFontProgress (-1.0);
        const auto now = gmmap::soundFontLoading() ? gmmap::soundFontWantedFile() : gmmap::soundFontFile();
        return gmmap::stockSoundFontFile() == target && (now == juce::File() || (now != target && gmmap::isStockSoundFont (now)));
    };
   #if JUCE_WASM
    soundFontFetched = 0.0; // (sin enseñarlo: si está en la caché del navegador, es un momento)
    const auto before = juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
                            .getChildFile ("MIDIScoreRecordingSession/sonidos/GeneralUser-GS.sf2"); // (hasta la 0.89)
    web::fetchCached (url, chosen.path.isEmpty() ? before.getFullPathName() : juce::String(), progress, [safe, target, failed, stillWanted] (void* data, int size)
    {
        if (safe == nullptr || data == nullptr)
        {
            std::free (data);
            failed ("no se pudo bajar");
            return;
        }
        if (stillWanted())
            gmmap::loadSoundFontInBackground (data, size, target, [failed] (bool ok, juce::String error) { if (! ok) failed (error); });
        else
        {
            std::free (data);
            safe->prepareSoundFont();
        }
    });
   #else
    if (target.existsAsFile())
    {
        gmmap::loadSoundFontInBackground (target, [failed] (bool ok, juce::String error) { if (! ok) failed (error); });
        return;
    }
    // Mientras llega el elegido, el que trae el programa
    if (const auto own = gmmap::bundledSoundFontFile(); own != target && loaded == juce::File() && ! gmmap::soundFontLoading() && own.existsAsFile())
        gmmap::loadSoundFontInBackground (own);
    soundFontFetched = 0.0;
    web::download (url, target, progress, [safe, target, failed, stillWanted] (bool ok)
    {
        if (safe == nullptr) return;
        if (! ok) { failed ("no se pudo bajar"); return; }
        if (! stillWanted()) { safe->prepareSoundFont(); return; }
        gmmap::loadSoundFontInBackground (target, [target, failed] (bool good, juce::String error)
        {
            if (good)
            {
                // Los de serie de antes ya no hacen falta (hasta 50 MB cada uno)
                if (target.getParentDirectory().getFileName() == "sonidos-de-serie")
                    for (auto& f : target.getParentDirectory().findChildFiles (juce::File::findFiles, false, "*.sf2"))
                        if (f != target) f.deleteFile();
                return;
            }
            target.deleteFile(); // (lo bajado no era: una página de aviso de la wifi, por ejemplo)
            failed (error);
        });
    });
   #endif
}

void MainComponent::whenSoundsReady (std::function<void (bool go)> then)
{
    // El SF2 propio de alguna se está abriendo: un momento
    for (auto& t : project.song.tracks)
        if (auto* synth = dynamic_cast<BasicSynth*> (engine.getProcessor (t.id)); synth != nullptr && ! t.usesMidiOutput() && ! t.mute && synth->waitsForSoundFont())
        {
            juce::Timer::callAfterDelay (200, [safe = juce::Component::SafePointer<MainComponent> (this), then] { if (safe != nullptr) safe->whenSoundsReady (then); });
            return;
        }
    // Lo que se va a grabar lleva pistas SF2 y aún se están preparando: se espera (si no, saldrían con el OPL)
    bool needed = false;
    for (auto& t : project.song.tracks)
        if (auto* synth = dynamic_cast<BasicSynth*> (engine.getProcessor (t.id)))
            needed = needed || (! t.usesMidiOutput() && ! t.mute && synth->isRecorded() && ! synth->usesSoundFont());
    if (! needed) { then (true); return; }
    prepareSoundFont();
    juce::Component::SafePointer<MainComponent> safe (this);
    if (gmmap::soundFontLoading() || soundFontFetched >= 0.0)
    {
        statusNotice = txt ("Esperando a los sonidos SF2 de la obra...");
        statusNoticeUntil = juce::Time::getMillisecondCounter() + 2000;
        updateStatus();
        juce::Timer::callAfterDelay (300, [safe, then] { if (safe != nullptr) safe->whenSoundsReady (then); });
        return;
    }
    juce::AlertWindow::showOkCancelBox (juce::MessageBoxIconType::QuestionIcon, txt ("Sonidos SF2"),
        txt ("Esta obra tiene pistas con sonidos grabados (SF2) y no se han podido bajar. ¿Seguir, y que esas pistas salgan con el OPL?"),
        txt ("Seguir con el OPL"), txt ("Cancelar"), this,
        juce::ModalCallbackFunction::create ([then] (int r) { then (r == 1); }));
}

void MainComponent::soundFontProgress (double fraction)
{
    soundFontFetched = fraction;
    updateStatus();
    if (trackWindow != nullptr) trackWindow->soundsChanged();
}

juce::String MainComponent::soundFontStatus() const
{
    const auto meanwhile = gmmap::soundFontFile() == juce::File() ? txt (" Mientras tanto, estas pistas suenan con el OPL.") : txt (" Mientras tanto, suenan con el de antes.");
    if (soundFontFetched > 0.0)
        return txt ("Bajando los sonidos grabados: ") + juce::String (juce::roundToInt (soundFontFetched * 100.0)) + " %." + meanwhile;
    if (gmmap::soundFontLoading() || (soundFontFetched >= 0.0 && gmmap::soundFontFile() == juce::File()))
        return txt ("Preparando los sonidos grabados.") + meanwhile;
    if (soundFontFailed && gmmap::soundFontFile() == juce::File())
        return txt ("No se han podido bajar los sonidos grabados (¿sin conexión?): se vuelve a intentar solo.") + meanwhile;
    return {};
}

void MainComponent::showGmMapMenu (juce::Component* target, const SynthPatch* shown, int shownProgram)
{
    juce::PopupMenu m;
    m.addSectionHeader (txt ("Sonidos General MIDI"));
    // El sonido que se está viendo: "GM 41: Violin" (elegido de la lista) o el de la pista en modo GM
    int prog = shownProgram;
    if (shown != nullptr && shown->name.startsWith ("GM "))
        prog = shown->name.fromFirstOccurrenceOf ("GM ", false, false).getIntValue() - 1;
    const bool canStore = shown != nullptr && ! shown->generalMidi && prog >= 0 && prog < 128;
    m.addItem (1, canStore ? txt ("Usar este sonido para «") + juce::String (prog + 1) + ": " + gmInstrumentName (prog) + txt ("» en el mapa")
                           : txt ("Usar este sonido en el mapa (elige antes un instrumento de «General MIDI: un instrumento»)"),
               canStore);
    m.addItem (2, txt ("Volver al sonido de fábrica de ese instrumento"), prog >= 0 && prog < 128 && gmmap::isCustom (prog));
    m.addSeparator();
    m.addItem (100, txt ("El mapa completo, y con qué suena General MIDI..."));
    juce::Component::SafePointer<MainComponent> safe (this);
    auto patch = shown != nullptr ? std::make_shared<SynthPatch> (*shown) : nullptr;
    m.showMenuAsync (target != nullptr ? juce::PopupMenu::Options().withTargetComponent (target) : juce::PopupMenu::Options().withMousePosition(),
                     [safe, patch, prog] (int r)
    {
        if (safe == nullptr || r == 0) return;
        if (r == 100) safe->showConfig ("sonidos");
        else          safe->gmMapAction (r, prog, patch);
    });
}

void MainComponent::gmMapAction (int what, int prog, std::shared_ptr<SynthPatch> patch)
{
    juce::Component::SafePointer<MainComponent> safe (this);
    {
        auto& self = *this;
        switch (what)
        {
            case 1: gmmap::setPatch (prog, *patch); break;
            case 2: gmmap::resetPatch (prog); break;
            case 3:
                self.chooser = std::make_unique<juce::FileChooser> (txt ("Exportar el mapa General MIDI"),
                    juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("mapa-gm.json"), "*.json");
                self.chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::warnAboutOverwriting,
                                           [safe] (const juce::FileChooser& fc)
                {
                    const auto f = fc.getResult();
                    if (f == juce::File() || safe == nullptr) return;
                    if (! gmmap::exportTo (f.withFileExtension (".json")))
                        safe->showError (txt ("Exportar"), txt ("No se pudo escribir ") + f.getFullPathName());
                    else if (gmmap::soundFontFile() != juce::File() && ! gmmap::isStockSoundFont (gmmap::soundFontFile()))
                        juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::InfoIcon, txt ("Mapa exportado"),
                            txt ("El mapa dice que usa el SoundFont «") + gmmap::soundFontFile().getFileName()
                                + txt ("», pero no lo lleva dentro (suelen ser muy grandes): para compartirlo, pon el .sf2 junto al archivo del mapa."), {}, safe.getComponent());
                });
                break;
            case 4:
                self.chooser = std::make_unique<juce::FileChooser> (txt ("Importar un mapa General MIDI"), juce::File(), "*.json");
                self.chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                                           [safe] (const juce::FileChooser& fc)
                {
                    const auto f = fc.getResult();
                    if (! f.existsAsFile() || safe == nullptr) return;
                    juce::String error;
                    if (! gmmap::importFrom (f, error))
                        safe->showError (txt ("Importar"), error);
                    else if (error.isNotEmpty())
                        juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::InfoIcon, txt ("Mapa importado"), error, {}, safe.getComponent());
                });
                break;
            case 5: gmmap::resetAll(); break;
            case 6:
                self.chooser = std::make_unique<juce::FileChooser> (txt ("Usar un SoundFont"), gmmap::soundFontFile(), "*.sf2");
                self.chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                                           [safe] (const juce::FileChooser& fc)
                {
                    const auto f = fc.getResult();
                    if (! f.existsAsFile() || safe == nullptr) return;
                    gmmap::loadSoundFontInBackground (f, [safe] (bool ok, juce::String error)
                    {
                        if (safe == nullptr) return;
                        if (ok) gmmap::changed(); // (se guarda cuál es)
                        else    safe->showError (txt ("SoundFont"), error);
                    });
                });
                break;
            case 8:
                gmmap::clearSoundFont();
                gmmap::changed(); // (se guarda cuál es)
                prepareSoundFont();
                break;
            default: break;
        }
    }
}

namespace
{
/** Las características de una nota (doble clic en ella). */
class NotePanel : public juce::Component
{
public:
    NotePanel (const Song& song, const Track& t, const Note& n, int selectedCount) : count (selectedCount), drums (t.percussion != 0)
    {
        auto label = [this] (juce::Label& l, const juce::String& text)
        {
            l.setText (text, juce::dontSendNotification);
            l.setJustificationType (juce::Justification::centredRight);
            addAndMakeVisible (l);
        };
        label (pitchL, txt ("Nota"));
        label (spellL, txt ("Se escribe con"));
        label (startL, txt ("Empieza (compás:tiempo:tick)"));
        label (lengthL, txt ("Duración"));
        label (velL, txt ("Fuerza (velocidad)"));
        label (offL, txt ("Velocidad al soltar"));
        label (fillL, txt ("Cuánto suena"));
        label (artL, txt ("Articulación"));
        label (lyricL, txt ("Sílaba de la letra"));
        for (int p = 0; p < 128; ++p)
            pitch.addItem (percussion::noteLabel (t, p, song.keyFifths, n.spelling) + "  (" + juce::String (p) + ")", p + 1);
        pitch.setSelectedId (n.pitch + 1, juce::dontSendNotification);
        if (drums)
        {
            // Percusión: en vez de sostenidos o bemoles, cómo se escribe ese sonido en toda la pista
            staff = std::make_unique<percussion::Staff> (t);
            looks = t.drumLooks;
            pitchL.setText (txt ("Sonido"), juce::dontSendNotification);
            label (headL, txt ("Se escribe con"));
            label (placeL, txt ("En el pentagrama"));
            for (int h = 0; h < percussion::numHeads; ++h)
                head.addItem (txt (percussion::headName (h)), h + 1);
            for (int s = 14; s >= -6; --s)
                place.addItem (placeName (s), s + 100);
            feet.setButtonText (txt ("Con los pies (plica hacia abajo)"));
            factory.setButtonText (txt ("Como de fábrica"));
            pitch.onChange = [this] { showLook(); };
            head.onChange = place.onChange = feet.onClick = [this]
            {
                looks[pitch.getSelectedId() - 1] = { place.getSelectedId() - 100, head.getSelectedId() - 1, feet.getToggleState() };
                showLook();
            };
            factory.onClick = [this] { looks.erase (pitch.getSelectedId() - 1); showLook(); };
            for (auto* c : std::initializer_list<juce::Component*> { &head, &place, &feet, &factory })
                addAndMakeVisible (c);
            showLook();
        }
        spell.addItemList ({ txt ("Automático"), txt ("Sostenidos"), txt ("Bemoles") }, 1);
        spell.setSelectedItemIndex (n.spelling == 1 ? 1 : n.spelling == -1 ? 2 : 0, juce::dontSendNotification);
        start.setText (song.formatPosition (n.start));
        static const std::pair<int, const char*> figs[] = { { kPPQ * 4, "Redonda" }, { kPPQ * 3, "Blanca con puntillo" }, { kPPQ * 2, "Blanca" },
                                                             { kPPQ * 3 / 2, "Negra con puntillo" }, { kPPQ, "Negra" }, { kPPQ * 3 / 4, "Corchea con puntillo" },
                                                             { kPPQ / 2, "Corchea" }, { kPPQ / 3, "Corchea de tresillo" }, { kPPQ / 4, "Semicorchea" },
                                                             { kPPQ / 8, "Fusa" }, { kPPQ / 16, "Semifusa" } };
        figure.addItem (txt ("Otra (en ticks)"), 1);
        for (int i = 0; i < 11; ++i)
            figure.addItem (txt (figs[i].second), figs[i].first + 1000);
        // (un golpe de percusión: la figura con la que se ve, no lo poco que dura)
        const int length = percussion::writtenLength (song, t, n);
        figure.setSelectedId (length + 1000, juce::dontSendNotification);
        if (figure.getSelectedId() == 0) figure.setSelectedId (1, juce::dontSendNotification);
        figure.onChange = [this] { if (figure.getSelectedId() > 1000) ticks.setValue (figure.getSelectedId() - 1000); };
        ticks.setRange (1, kPPQ * 64, 1);
        ticks.setValue (length, juce::dontSendNotification);
        ticks.setSliderStyle (juce::Slider::IncDecButtons);
        ticks.setTextBoxStyle (juce::Slider::TextBoxLeft, false, 70, 22);
        ticks.setTextValueSuffix (" ticks");
        for (auto* s : { &velocity, &velocityOff, &fill })
        {
            s->setSliderStyle (juce::Slider::LinearHorizontal);
            s->setTextBoxStyle (juce::Slider::TextBoxRight, false, 56, 20);
            addAndMakeVisible (s);
        }
        velocity.setRange (1, 127, 1);  velocity.setValue (juce::jlimit (1, 127, song.playedVelocity (t, n, song.playContext (t))), juce::dontSendNotification); // (la que suena: bajo una dinámica, la nota guarda otra cosa)
        velocityOff.setRange (0, 127, 1); velocityOff.setValue (n.velocityOff, juce::dontSendNotification);
        fill.setRange (10, 100, 1); fill.setValue (n.fill, juce::dontSendNotification); fill.setTextValueSuffix (" %");
        const std::pair<juce::ToggleButton*, const char*> arts[] = { { &stacc, "Staccato" }, { &staccis, "Staccatissimo" }, { &ten, "Tenuto" },
                                                                     { &acc, "Acento" }, { &marc, "Marcato" }, { &gliss, "Glissando" } };
        for (auto& [b, name] : arts)
        {
            b->setButtonText (txt (name));
            addAndMakeVisible (b);
        }
        stacc.setToggleState ((n.articulation & art::Staccato) != 0, juce::dontSendNotification);
        staccis.setToggleState ((n.articulation & art::Staccatissimo) != 0, juce::dontSendNotification);
        ten.setToggleState ((n.articulation & art::Tenuto) != 0, juce::dontSendNotification);
        acc.setToggleState ((n.articulation & art::Accent) != 0, juce::dontSendNotification);
        marc.setToggleState ((n.articulation & art::Marcato) != 0, juce::dontSendNotification);
        gliss.setToggleState (n.gliss, juce::dontSendNotification);
        if (const auto* l = t.lyricAt (n.start))
            lyric.setText (l->text);
        allSelected.setButtonText (txt ("Fuerza, cuánto suena y articulación también a las ") + juce::String (count) + txt (" notas seleccionadas"));
        allSelected.setToggleState (count > 1, juce::dontSendNotification);
        was = { (int) velocity.getValue(), (int) velocityOff.getValue(), (int) fill.getValue(), n.articulation, n.gliss, length };
        for (auto* c : std::initializer_list<juce::Component*> { &pitch, &spell, &start, &figure, &ticks, &lyric, &allSelected })
            addAndMakeVisible (c);
        allSelected.setVisible (count > 1);
        spell.setVisible (! drums);
        spellL.setVisible (! drums);
        setSize (560, (drums ? 11 : 10) * 30 + 70 + (count > 1 ? 28 : 0));
    }

    /** «3.ª línea», «2.º espacio», «encima de la 5.ª línea»... (paso desde la línea de abajo). */
    static juce::String placeName (int step)
    {
        if (step >= 0 && step <= 8)
            return step % 2 == 0 ? juce::String (step / 2 + 1) + txt (".ª línea") : juce::String (step / 2 + 1) + txt (".º espacio");
        if (step == 9)  return txt ("Encima del pentagrama");
        if (step == -1) return txt ("Debajo del pentagrama");
        const int out = step > 8 ? step - 8 : -step;
        return (out % 2 == 0 ? txt ("En la ") + juce::String (out / 2) + txt (".ª línea adicional ")
                             : txt ("Fuera de la ") + juce::String (out / 2) + txt (".ª línea adicional ")) + (step > 8 ? txt ("de arriba") : txt ("de abajo"));
    }

    void showLook()
    {
        const int p = pitch.getSelectedId() - 1;
        const auto own = looks.find (p);
        const auto l = own != looks.end() ? own->second : percussion::factoryLook (p, staff->kit);
        head.setSelectedId (l.head + 1, juce::dontSendNotification);
        place.setSelectedId (l.step + 100, juce::dontSendNotification);
        feet.setToggleState (l.feet, juce::dontSendNotification);
        factory.setEnabled (own != looks.end());
        place.setEnabled (staff->lines == 5); // (en una línea, todos en ella)
        feet.setEnabled (staff->lines == 5);
    }

    void resized() override
    {
        auto r = getLocalBounds();
        auto row = [&r] (juce::Label& l) { auto line = r.removeFromTop (28); r.removeFromTop (2); l.setBounds (line.removeFromLeft (170)); line.removeFromLeft (8); return line; };
        pitch.setBounds (row (pitchL).removeFromLeft (200));
        if (drums)
        {
            { auto line = row (headL); head.setBounds (line.removeFromLeft (200)); line.removeFromLeft (8); factory.setBounds (line.removeFromLeft (130)); }
            { auto line = row (placeL); place.setBounds (line.removeFromLeft (200)); line.removeFromLeft (8); feet.setBounds (line); }
        }
        else
            spell.setBounds (row (spellL).removeFromLeft (200));
        start.setBounds (row (startL).removeFromLeft (120));
        { auto line = row (lengthL); figure.setBounds (line.removeFromLeft (190)); line.removeFromLeft (6); ticks.setBounds (line); }
        velocity.setBounds (row (velL));
        velocityOff.setBounds (row (offL));
        fill.setBounds (row (fillL));
        {
            auto line = row (artL);
            const int w = line.getWidth() / 3;
            stacc.setBounds (line.removeFromLeft (w)); staccis.setBounds (line.removeFromLeft (w)); ten.setBounds (line);
            auto line2 = r.removeFromTop (28).withTrimmedLeft (178);
            acc.setBounds (line2.removeFromLeft (w)); marc.setBounds (line2.removeFromLeft (w)); gliss.setBounds (line2);
            r.removeFromTop (2);
        }
        lyric.setBounds (row (lyricL).removeFromLeft (200));
        allSelected.setBounds (r.removeFromTop (26));
    }

    int count;
    const bool drums;
    /** Como estaba al abrir: al aceptar solo se cambia lo que se haya tocado. */
    struct Was { int velocity = 0, velocityOff = 0, fill = 0, articulation = 0; bool gliss = false; int length = 0; } was;
    std::unique_ptr<percussion::Staff> staff;
    std::map<int, DrumLook> looks; // cómo se escribe cada sonido en la pista
    juce::Label headL, placeL;
    juce::ComboBox head, place;
    juce::ToggleButton feet;
    juce::TextButton factory;
    juce::Label pitchL, spellL, startL, lengthL, velL, offL, fillL, artL, lyricL;
    juce::ComboBox pitch, spell, figure;
    juce::TextEditor start, lyric;
    juce::Slider ticks, velocity, velocityOff, fill;
    juce::ToggleButton stacc, staccis, ten, acc, marc, gliss, allSelected;
};
} // namespace

void MainComponent::showUnsureReview()
{
    if (reviewWindow != nullptr)
    {
        reviewWindow->toFront (true);
        return;
    }
    auto* review = new UnsureReview (project, engine);
    review->onShowNote = [this] (int ti, uint32_t noteId)
    {
        if (ti != project.currentTrack)
            project.setCurrentTrack (ti);
        project.clearSelection();
        project.selection.insert (noteId);
        if (const auto* n = project.song.tracks[(size_t) ti].findNote (noteId))
        {
            project.setCursor (n->start);
            canvas.ensureTickVisible (n->start);
        }
        project.notifyChanged (false);
        canvas.repaint();
    };
    struct Window : public style::RoundedWindow<juce::DocumentWindow>
    {
        Window() : RoundedWindow (txt ("Notas de duración dudosa"), style::windowBackground(), juce::DocumentWindow::closeButton) {}
        std::function<void()> onClose;
        void closeButtonPressed() override { if (onClose) onClose(); }
        bool keyPressed (const juce::KeyPress& k) override
        {
            if (k == juce::KeyPress::escapeKey) { closeButtonPressed(); return true; } // Esc cierra
            return juce::DocumentWindow::keyPressed (k);
        }
    };
    auto window = std::make_unique<Window>();
    window->setUsingNativeTitleBar (false); // barra propia, con el tema
    window->setContentOwned (review, true);
    window->setResizable (true, false);
    window->onClose = [this] { juce::MessageManager::callAsync ([this] { reviewWindow.reset(); focusScore(); }); };
    window->centreWithSize (review->getWidth(), review->getHeight());
    window->setVisible (true);
    reviewWindow = std::move (window);
}

void MainComponent::showNoteProperties (int ti, uint32_t noteId)
{
    if (ti < 0 || ti >= (int) project.song.tracks.size()) return;
    const auto* n = project.song.tracks[(size_t) ti].findNote (noteId);
    if (n == nullptr) return;
    const int selected = project.selection.count (noteId) > 0 ? (int) project.selection.size() : 1;
    auto* box = new juce::AlertWindow (txt ("Nota"), txt ("Pista ") + juce::String (ti + 1) + ": " + project.song.tracks[(size_t) ti].name,
                                       juce::MessageBoxIconType::NoIcon, this);
    auto panel = std::make_shared<NotePanel> (project.song, project.song.tracks[(size_t) ti], *n, selected);
    box->addCustomComponent (panel.get());
    box->addButton ("Aceptar", 1, juce::KeyPress (juce::KeyPress::returnKey));
    box->addButton ("Cancelar", 0, juce::KeyPress (juce::KeyPress::escapeKey));
    box->enterModalState (true, juce::ModalCallbackFunction::create ([this, panel, ti, noteId] (int result)
    {
        if (result != 1) return;
        auto& song = project.song;
        auto& t = song.tracks[(size_t) ti];
        auto* note = t.findNote (noteId);
        if (note == nullptr) return;
        project.checkpoint();
        // Posición escrita como "compás:tiempo:tick"
        int start = note->start;
        {
            auto parts = juce::StringArray::fromTokens (panel->start.getText(), ":", {});
            if (parts.size() >= 1)
            {
                const int m = juce::jmax (0, parts[0].getIntValue() - 1);
                const int beat = song.timeSigAt (m).beat();
                start = song.measureStart (m) + juce::jmax (0, (parts.size() > 1 ? parts[1].getIntValue() : 1) - 1) * beat
                        + (parts.size() > 2 ? parts[2].getIntValue() : 0);
            }
        }
        const int oldStart = note->start;
        int art = 0;
        if (panel->stacc.getToggleState()) art |= art::Staccato;
        if (panel->staccis.getToggleState()) art |= art::Staccatissimo;
        if (panel->ten.getToggleState()) art |= art::Tenuto;
        if (panel->acc.getToggleState()) art |= art::Accent;
        if (panel->marc.getToggleState()) art |= art::Marcato;
        const auto& was = panel->was;
        auto common = [&] (Track& track, Note& x)
        {
            if (const int v = (int) panel->velocity.getValue(); v != was.velocity)
                dynamicsFromPlaying::setSounding (project.song, track, x, v);
            if (const int v = (int) panel->velocityOff.getValue(); v != was.velocityOff) x.velocityOff = v;
            if (const int v = (int) panel->fill.getValue(); v != was.fill) x.fill = v;
            if (art != was.articulation) x.articulation = art;
            if (panel->gliss.getToggleState() != was.gliss) x.gliss = panel->gliss.getToggleState();
        };
        if (panel->allSelected.getToggleState() && panel->allSelected.isVisible())
            project.forEachSelected ([&] (Track& track, Note& x) { if (x.id != noteId) common (track, x); });
        note = t.findNote (noteId);
        common (t, *note);
        note->pitch = panel->pitch.getSelectedId() - 1;
        if (panel->drums)
        {
            // (lo que ha quedado igual que de fábrica no se guarda)
            const int kit = percussion::Staff (t).kit;
            for (auto it = panel->looks.begin(); it != panel->looks.end();)
                it = it->second == percussion::factoryLook (it->first, kit) ? panel->looks.erase (it) : std::next (it);
            t.drumLooks = panel->looks;
        }
        const int sp = panel->spell.getSelectedItemIndex();
        note->spelling = sp == 1 ? 1 : sp == 2 ? -1 : 0;
        if ((int) panel->ticks.getValue() != was.length)
        {
            note->length = (int) panel->ticks.getValue();
            note->unsure = false;
        }
        note->start = start;
        // La sílaba va con la nota
        const auto syllable = panel->lyric.getText().trim();
        const auto* old = t.lyricAt (oldStart);
        if (start != oldStart && old != nullptr && syllable == old->text)
            t.setLyric (oldStart, {}, 0);
        if (syllable.isNotEmpty() || old != nullptr)
            t.setLyric (start, syllable, song.newId());
        t.sortNotes();
        project.notifyChanged();
        layoutTracks();
    }), true);
}

//============================================================================== de cuándo es lo abierto
bool MainComponent::workUntouched() const
{
    if (project.dirty || project.file != juce::File() || cloudWork.path.isNotEmpty() || importedFrom != juce::File())
        return false;
    for (auto& t : project.song.tracks)
        if (! t.notes.empty() || ! t.marks.empty())
            return false;
    return true;
}

juce::int64 MainComponent::workStamp() const
{
    if (workUntouched()) return 0;
    const auto now = juce::Time::currentTimeMillis();
    if (project.dirty) // el último cambio (o ahora mismo, si no se sabe)
        return lastChangeTime != 0 ? now - (juce::int64) (juce::Time::getMillisecondCounter() - lastChangeTime) : now;
    return workSince;
}

//============================================================================== Archivo › Abrir reciente
juce::Array<juce::File> MainComponent::recentFiles() const
{
    juce::Array<juce::File> out;
    const auto lines = juce::StringArray::fromLines (const_cast<juce::ApplicationProperties&> (settings).getUserSettings()->getValue ("obrasRecientes"));
    for (auto& p : lines)
        if (out.size() < maxRecent && juce::File::isAbsolutePath (p))
            if (const juce::File file (p); file.existsAsFile())
                out.add (file);
    return out;
}

void MainComponent::noteRecent (const juce::File& file)
{
    if (ephemeralSession || ! file.existsAsFile()) return;
    // Solo lo que abre o guarda quien usa el programa. Lo que el programa deja por su cuenta no entra: ni lo de su carpeta de
    // ajustes (copias de seguridad, guardados automáticos, obras bajadas, lo que llega de otros equipos) ni sus descargas
    const auto temp = juce::File::getSpecialLocation (juce::File::tempDirectory);
    if (file.isAChildOf (stateFile ("x").getParentDirectory())
        || (file.isAChildOf (temp) && file.getRelativePathFrom (temp).startsWith ("msrs-")))
        return;
    auto* props = settings.getUserSettings();
    auto list = juce::StringArray::fromLines (props->getValue ("obrasRecientes"));
    list.removeEmptyStrings();
   #if JUCE_WINDOWS || JUCE_MAC
    list.removeString (file.getFullPathName(), true);
   #else
    list.removeString (file.getFullPathName(), false);
   #endif
    list.insert (0, file.getFullPathName());
    while (list.size() > 3 * maxRecent) list.remove (list.size() - 1); // (de sobra: las que ya no estén en su sitio no se enseñan)
    props->setValue ("obrasRecientes", list.joinIntoString ("\n"));
    menuItemsChanged();
}

void MainComponent::openRecent (const juce::File& file)
{
    applog::doing (txt ("Abrir reciente: «") + file.getFileName() + txt ("»"));
    maybeSave ([this, file]
    {
        if (file.existsAsFile()) openFile (file);
        else showError ("No se pudo abrir el archivo", txt ("Ya no está en su sitio: ") + file.getFullPathName());
    });
}

bool MainComponent::mayReopenLast()
{
    auto* props = settings.getUserSettings();
    if (ephemeralSession || ! props->getBoolValue ("abrirUltimaAlIniciar", false)) return false;
    if (props->getBoolValue ("abriendoUltima", false))
    {
        // La vez anterior el programa se cerró mientras la abría: por si es ella la que lo cierra, esta vez no
        props->setValue ("abriendoUltima", false);
        applog::write ("Al iniciar: la vez anterior se quedo a medias abriendo la ultima obra; esta vez no se abre sola");
        return false;
    }
    return true;
}

void MainComponent::reopeningLast (bool begin)
{
    auto* props = settings.getUserSettings();
    props->setValue ("abriendoUltima", begin);
    props->saveIfNeeded();
   #if JUCE_WASM
    EM_ASM ({ if (Module.msrsPersistNow) Module.msrsPersistNow(); }); // (que quede apuntado en el navegador ya)
   #endif
    if (begin)
        juce::Timer::callAfterDelay (6000, [safe = juce::Component::SafePointer<MainComponent> (this)] { if (safe != nullptr) safe->reopeningLast (false); });
}

bool MainComponent::openLastAtStartup()
{
    // (Tras un cierre de golpe no: ahí se pregunta qué recuperar. En la web, donde cerrar la pestaña es lo normal, se hace
    // al mirar qué hay que recuperar: checkRecoveryAtStartup)
    if (previousMarkerExisted || ! mayReopenLast())
        return false;
    for (auto& file : recentFiles())
        if (file.hasFileExtension ("session;sesion")) // una obra guardada (un MIDI habría que volver a importarlo)
        {
            applog::write ("Al iniciar: se abre la ultima obra, " + file.getFileName());
            reopeningLast (true);
            const juce::ScopedValueSetter<bool> restoring (restoringLast, true);
            openFile (file);
            return project.file == file;
        }
    return false;
}

void MainComponent::openDialog()
{
    applog::doing (txt ("Abrir: diálogo"));
    maybeSave ([this]
    {
        chooser = std::make_unique<juce::FileChooser> ("Abrir",
            juce::File (settings.getUserSettings()->getValue ("lastFolder")), "*.session;*.sesion;*.mid;*.midi;*.kar;*.rmi;*.musicxml;*.mxl;*.xml");
        chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                              [this] (const juce::FileChooser& fc)
                              {
                                  const auto file = fc.getResult();
                                  if (file.existsAsFile())
                                      openFile (file);
                              });
    });
}

void MainComponent::save (std::function<void (bool)> done)
{
    // Una obra de otro, abierta de la nube: la suya no se toca; se guarda una copia tuya
    if (cloudWork.path.isNotEmpty() && cloudWork.owner != cloudWorkMe)
    {
        juce::Component::SafePointer<MainComponent> safe (this);
        auto options = juce::MessageBoxOptions()
                           .withIconType (juce::MessageBoxIconType::QuestionIcon)
                           .withTitle (txt ("Guardar"))
                           .withMessage (txt ("Esta obra es de ") + cloudWork.owner + txt (": la suya no cambia. ¿Dónde guardas tu copia?"))
                           .withButton (txt ("En tu nube"))
                           .withButton (txt ("En este equipo..."))
                           .withButton (txt ("Cancelar"))
                           .withAssociatedComponent (this);
        juce::AlertWindow::showAsync (options, [safe, done] (int answer)
        {
          juce::Timer::callAfterDelay (60, [safe, done, choice = answer]
          {
            if (safe == nullptr) return;
            if (choice == 1)
            {
                safe->configureShareClient();
                if (safe->themeShareClient.token.isEmpty())
                {
                    safe->offerPlace (txt ("Sin cuenta"), txt ("Para guardar en tu nube hace falta tu cuenta. De momento, guárdala en este equipo."),
                                      txt ("Conectar mi cuenta..."), [safe] { if (safe != nullptr) safe->invoke (cmdCloudAccount); });
                    safe->cloudWork = {};
                    safe->saveAs (done);
                    return;
                }
                // Tu copia: en tu nube, con el mismo nombre (a partir de aquí, Guardar la actualiza)
                library::Entry mine;
                mine.owner = safe->cloudWorkMe;
                mine.path = safe->project.file.getFileName();
                safe->cloudWork = mine;
                safe->save (done);
            }
            else if (choice == 2)
            {
                safe->cloudWork = {};
                safe->saveAs (done);
            }
            else if (done) done (false);
          });
        });
        return;
    }
    // Obras de antes (.sesion): se guardan al lado con la extensión nueva (.session); la vieja no se toca
    if (project.file.getFullPathName().endsWith (oldProjectExtension))
        project.file = project.file.withFileExtension (projectExtension);
    if (! project.file.getFullPathName().endsWith (projectExtension))
    {
        saveAs (std::move (done));
        return;
    }

    // Los SF2 que en otro equipo pueden no estar: si van dentro, y cómo
    if (askCarryingSounds ([this, done] (bool go) { if (go) save (done); else if (done) done (false); }))
        return;

    // El audio que llegó ya no corresponde (se cambió o añadió algo): al guardar se pierde. Se avisa una vez
    if (! skipSoundCheck && ! saveLosesSoundConfirmed && project.song.rendered != nullptr && ! renderMatchesNow())
    {
        const bool recordAgain = shouldRecordSound();
        const auto options = juce::MessageBoxOptions()
            .withIconType (juce::MessageBoxIconType::WarningIcon)
            .withTitle (txt ("Se pierde el audio original"))
            .withMessage (txt ("El audio grabado que llegó con la obra ya no corresponde a ella (has cambiado o añadido algo): al guardar, "
                               "se pierde.")
                          + (recordAgain ? txt (" Como está activado «Guardar con su sonido grabado», se graba uno nuevo aquí, con los "
                                                "instrumentos de este equipo.")
                                         : txt (" Se guarda sin sonido grabado."))
                          + txt ("\n\n¿Guardar?"))
            .withButton (txt ("Guardar"))
            .withButton (txt ("Cancelar"))
            .withAssociatedComponent (this);
        juce::Component::SafePointer<MainComponent> safe (this);
        juce::AlertWindow::showAsync (options, [safe, done] (int answer)
        {
            if (safe == nullptr) return;
            if (answer != 1) { if (done) done (false); return; }
            safe->saveLosesSoundConfirmed = true;
            safe->save (done);
            safe->saveLosesSoundConfirmed = false;
        });
        return;
    }
    // Con su sonido grabado: si no está al día (o no lo tiene), se graba antes
    if (! skipSoundCheck && shouldRecordSound())
    {
        juce::Component::SafePointer<MainComponent> safe (this);
        recordSoundThen ([safe, done] (bool)
        {
            if (safe == nullptr) return;
            safe->skipSoundCheck = true; // aunque no se haya podido grabar: se guarda igual
            safe->save (done);
            safe->skipSoundCheck = false;
        });
        return;
    }
    applog::doing (txt ("Guardar «") + project.file.getFileName() + txt ("»"));
    // Preguntar a cada plugin por sus ajustes, y escribir los sonidos que van dentro, puede tardar
    const Working working (txt ("Guardando «") + project.file.getFileNameWithoutExtension() + txt ("»..."),
                           project.song.rendered != nullptr || project.song.carrySounds > 0 || std::any_of (project.song.tracks.begin(), project.song.tracks.end(), [this] (const Track& t) { return engine.hasPlugins (t.id); }));
    const auto began = juce::Time::getMillisecondCounter();
    const juce::ScopeGuard told { [began] { if (const auto ms = juce::Time::getMillisecondCounter() - began; ms > 300) applog::write (txt ("Guardada en ") + juce::String (ms / 1000.0, 1) + " s"); } };
    storeSongForSaving (project.song);
    // El tema va con la obra (con su imagen), para verla igual en otro ordenador
    project.song.themeJson = juce::JSON::toString (theme.toVar (true, themeImagesFolder()), true);
    project.song.layoutJson = juce::JSON::toString (captureLayout(), true);
    juce::String error;
    const auto carried = packSounds (project.song);
    const bool ok = io::saveProject (project.song, project.file, error, &carried);
    if (ok)
    {
        // El audio que ya no correspondía no se ha guardado: desde ahora la obra no lo tiene (sin candado)
        if (project.song.rendered != nullptr && ! project.song.renderedValid())
        {
            project.song.rendered.reset();
            soundValidState.reset();
            setListeningMode (false);
            refreshRenderedSound();
        }
        project.dirty = false;
        workSince = juce::Time::currentTimeMillis();
        noteRecent (project.file);
        project.notifyChanged (false);
        // Los guardados automáticos ya son más viejos que el archivo: si se quedaran, al recuperar tras un
        // cierre de golpe se abriría uno de ellos y se perdería lo guardado después (el tempo, por ejemplo)
        clearAutosaves();
        autosavedChangeCount = changeCount;
        nextBackup = 0;
        writeSessionMarker();
        if (cloudWork.path.isNotEmpty())
            uploadCloudWork(); // tuya, de la nube: también allí
        updateTitle();
    }
    else
        showError ("No se pudo guardar", error);

    if (done) done (ok);
}

void MainComponent::configureShareClient()
{
    themeShareClient.token = settings.getUserSettings()->getValue ("bibliotecaToken");
    if (const auto server = libraryTestServer(); server.isNotEmpty())
    {
        themeShareClient.api = server + "/api";
        themeShareClient.raw = server + "/raw";
    }
}

juce::File MainComponent::worksCacheFolder() const
{
    return stateFile ("obras-bajadas");
}

juce::File MainComponent::cachedWork (const library::Entry& e)
{
   #if JUCE_WASM
    juce::ignoreUnused (e);
    return {};
   #else
    if (e.sha.isEmpty() || settings.getUserSettings()->getIntValue ("obrasBajadasMB", 500) <= 0)
        return {};
    // (por su huella: si la obra cambia allí, es otra)
    const auto f = worksCacheFolder().getChildFile (juce::File::createLegalFileName (e.owner))
                       .getChildFile (e.sha.substring (0, 12) + "-" + juce::File::createLegalFileName (e.name()));
    if (! f.existsAsFile())
        return {};
    f.setLastModificationTime (juce::Time::getCurrentTime()); // usada ahora: de las últimas en quitarse
    return f;
   #endif
}

void MainComponent::storeCachedWork (const library::Entry& e, const juce::File& downloaded)
{
   #if JUCE_WASM
    juce::ignoreUnused (e, downloaded);
   #else
    const int maxMB = settings.getUserSettings()->getIntValue ("obrasBajadasMB", 500);
    if (e.sha.isEmpty() || maxMB <= 0 || ! downloaded.existsAsFile() || downloaded.getSize() > (juce::int64) maxMB * 1024 * 1024)
        return;
    const auto f = worksCacheFolder().getChildFile (juce::File::createLegalFileName (e.owner))
                       .getChildFile (e.sha.substring (0, 12) + "-" + juce::File::createLegalFileName (e.name()));
    if (f == downloaded || f.existsAsFile())
        return;
    f.getParentDirectory().createDirectory();
    // (la copia, en otro hilo: pueden ser muchos MB)
    juce::Component::SafePointer<MainComponent> safe (this);
    juce::Thread::launch ([safe, downloaded, f]
    {
        const auto part = f.getSiblingFile (f.getFileName() + ".parte");
        if (downloaded.copyFileTo (part) && part.moveFileTo (f))
            juce::MessageManager::callAsync ([safe] { if (safe != nullptr) safe->trimWorksCache(); });
        else
            part.deleteFile();
    });
   #endif
}

void MainComponent::trimWorksCache()
{
   #if ! JUCE_WASM
    const juce::int64 limit = (juce::int64) juce::jmax (0, settings.getUserSettings()->getIntValue ("obrasBajadasMB", 500)) * 1024 * 1024;
    auto files = worksCacheFolder().findChildFiles (juce::File::findFiles, true);
    std::sort (files.begin(), files.end(), [] (const juce::File& a, const juce::File& b) { return a.getLastModificationTime() > b.getLastModificationTime(); });
    juce::int64 used = 0;
    for (auto& f : files) // de la más reciente a la más antigua: lo que no quepa, fuera
    {
        used += f.getSize();
        if (used > limit)
            f.deleteFile();
    }
   #endif
}

void MainComponent::showWorksCacheSettings()
{
    juce::int64 used = 0;
    int count = 0;
    for (auto& f : worksCacheFolder().findChildFiles (juce::File::findFiles, true))
    {
        used += f.getSize();
        ++count;
    }
    auto* w = new juce::AlertWindow (txt ("Obras ya bajadas"),
                                     txt ("Las obras publicadas que abres o escuchas se guardan en este equipo, para no tener que bajarlas otra vez. "
                                          "Cuando no caben más, se quitan las que hace más que no usas.\n\nAhora: ") + juce::String (count) + txt (" obras, ")
                                         + juce::String ((double) used / (1024.0 * 1024.0), 1) + " MB.",
                                     juce::MessageBoxIconType::NoIcon);
    w->addTextEditor ("mb", juce::String (settings.getUserSettings()->getIntValue ("obrasBajadasMB", 500)), txt ("Espacio máximo, en MB (0: no guardar):"));
    w->getTextEditor ("mb")->setInputRestrictions (6, "0123456789");
    w->addButton (txt ("Guardar"), 1, juce::KeyPress (juce::KeyPress::returnKey));
    w->addButton (txt ("Vaciar ahora"), 2);
    w->addButton (txt ("Cancelar"), 0, juce::KeyPress (juce::KeyPress::escapeKey));
    juce::Component::SafePointer<MainComponent> safe (this);
    w->enterModalState (true, juce::ModalCallbackFunction::create ([safe, w] (int r)
    {
        if (safe == nullptr || r == 0) return;
        if (r == 2)
            safe->worksCacheFolder().deleteRecursively();
        else
        {
            safe->settings.getUserSettings()->setValue ("obrasBajadasMB", juce::jlimit (0, 100000, w->getTextEditorContents ("mb").getIntValue()));
            safe->trimWorksCache();
        }
    }), true);
}

void MainComponent::publishInBackground (const juce::String& owner, const juce::String& path, const juce::MemoryBlock& data, const juce::String& sha)
{
    // Primero, a este equipo: si la subida falla o se sale antes de que acabe, no se pierde (al volver, se pregunta si subirlo)
    const auto id = juce::String::toHexString (juce::Time::currentTimeMillis()) + juce::String::toHexString (path.hashCode());
    const auto folder = stateFile ("por-publicar");
    folder.createDirectory();
    auto* meta = new juce::DynamicObject();
    meta->setProperty ("owner", owner);
    meta->setProperty ("path", path);
    meta->setProperty ("sha", sha);
    const juce::var metaVar (meta);
    if (folder.getChildFile (id + ".dat").replaceWithData (data.getData(), data.getSize()))
        folder.getChildFile (id + ".json").replaceWithText (juce::JSON::toString (metaVar));
    publishQueue.push_back ({ id, owner, path, sha, data });
    startNextPublish();
}

void MainComponent::retryPendingPublishes()
{
    // Lo que quedó sin subir la otra vez (falló, o se salió antes de que acabara): no se sube solo, se
    // pregunta cuáles (pueden ser pruebas o versiones viejas que ya no se quieren publicar)
    struct Pending { juce::File json, dat; juce::String owner, path; juce::Time when; juce::int64 bytes = 0; };
    std::vector<Pending> pending;
    for (auto& f : stateFile ("por-publicar").findChildFiles (juce::File::findFiles, false, "*.json"))
    {
        const auto v = juce::JSON::parse (f);
        const auto dat = f.withFileExtension (".dat");
        if (! v.isObject() || ! dat.existsAsFile() || dat.getSize() == 0)
        {
            f.deleteFile();
            dat.deleteFile();
            continue;
        }
        bool queued = false;
        for (auto& q : publishQueue)
            if (q.id == f.getFileNameWithoutExtension()) queued = true;
        if (! queued)
            pending.push_back ({ f, dat, v["owner"].toString(), v["path"].toString(), dat.getLastModificationTime(), dat.getSize() });
    }
    if (pending.empty())
        return;
    std::sort (pending.begin(), pending.end(), [] (const Pending& a, const Pending& b) { return a.when > b.when; });

    // Una casilla por cada una (marcadas de entrada: la más reciente de cada nombre; una más vieja con el
    // mismo nombre quedaría tapada por la nueva)
    struct Checklist : public juce::Component
    {
        juce::OwnedArray<juce::ToggleButton> boxes;
        void resized() override
        {
            for (int i = 0; i < boxes.size(); ++i)
                boxes[i]->setBounds (0, i * 26, getWidth(), 24);
        }
    };
    auto* list = new Checklist();
    juce::StringArray seen;
    for (auto& p : pending)
    {
        auto* b = list->boxes.add (new juce::ToggleButton (p.path + "   (" + p.when.formatted ("%d/%m %H:%M") + ", "
                                                           + juce::File::descriptionOfSizeInBytes (p.bytes) + ")"));
        b->setToggleState (! seen.contains (p.path), juce::dontSendNotification);
        seen.add (p.path);
        list->addAndMakeVisible (b);
    }
    list->setSize (560, (int) pending.size() * 26);
    auto* viewport = new juce::Viewport();
    viewport->setViewedComponent (list, true);
    viewport->setScrollBarsShown (true, false);
    viewport->setSize (580, juce::jmin (8, (int) pending.size()) * 26 + 4);

    auto* w = new juce::AlertWindow (txt ("Obras sin publicar"),
                                     txt ("Estas obras no se llegaron a subir la otra vez (falló la subida, o se cerró antes de que acabara).\n"
                                          "Marca las que quieras publicar ahora. Las que no marques se descartan: solo esta copia pendiente "
                                          "(tu obra no se toca)."),
                                     juce::MessageBoxIconType::QuestionIcon, this);
    w->addCustomComponent (viewport);
    w->addButton (txt ("Publicar las marcadas"), 1, juce::KeyPress (juce::KeyPress::returnKey));
    w->addButton (txt ("Descartar todas"), 2);
    w->addButton (txt ("Más tarde"), 0, juce::KeyPress (juce::KeyPress::escapeKey));
    juce::Component::SafePointer<MainComponent> safe (this);
    w->enterModalState (true, juce::ModalCallbackFunction::create ([safe, w, viewport, list, pending] (int r)
    {
        std::vector<bool> marked;
        for (auto* b : list->boxes)
            marked.push_back (b->getToggleState());
        w->removeCustomComponent (0);
        delete viewport; // (y la lista, que es suya)
        if (safe == nullptr || r == 0)
            return; // más tarde: se preguntará la próxima vez
        for (size_t i = 0; i < pending.size(); ++i)
        {
            const auto& p = pending[i];
            juce::MemoryBlock data;
            if (r == 1 && marked[i] && p.dat.loadFileAsData (data) && data.getSize() > 0)
                safe->publishQueue.push_back ({ p.json.getFileNameWithoutExtension(), p.owner, p.path, {}, data, true });
            else
            {
                p.json.deleteFile();
                p.dat.deleteFile();
            }
        }
        safe->startNextPublish();
    }), true);
}

void MainComponent::startNextPublish()
{
    if (publishActive || publishQueue.empty())
        return;
    configureShareClient();
    const auto job = publishQueue.front();
    publishQueue.erase (publishQueue.begin());
    publishActive = true;
    publishPath = job.path;
    publishFraction = 0.0;
    // Cómo va, en la barra de estado (con su barra); y, si se está saliendo, en la ventana de salir
    auto notice = [this] (const juce::String& text, int ms)
    {
        statusNotice = text;
        statusNoticeUntil = juce::Time::getMillisecondCounter() + (juce::uint32) ms;
        updateStatus();
    };
    auto bar = [] (double fraction)
    {
        const int filled = juce::jlimit (0, 12, juce::roundToInt (fraction * 12.0));
        return juce::String::repeatedString (juce::String::fromUTF8 ("\xe2\x96\x88"), filled)
             + juce::String::repeatedString (juce::String::fromUTF8 ("\xe2\x96\x91"), 12 - filled);
    };
    notice (txt ("Publicando ") + job.path + "  " + bar (0.0) + "  0 %  " + txt ("(puedes seguir trabajando)"), 120000);
    applog::write ("Publicar: subiendo " + job.path + " en segundo plano" + (job.retry ? " (reintento)" : ""));
    juce::Component::SafePointer<MainComponent> safe (this);
    auto finish = [safe, notice, job] (bool done, const juce::String& why)
    {
        if (safe == nullptr) return;
        safe->publishActive = false;
        safe->publishFraction = done ? 1.0 : 0.0;
        const auto folder = safe->stateFile ("por-publicar");
        if (done)
        {
            folder.getChildFile (job.id + ".dat").deleteFile();
            folder.getChildFile (job.id + ".json").deleteFile();
            applog::write ("Publicar: subido " + job.path);
            if (library::categoryOfFile (job.path) == library::Category::Music)
            {
                juce::SystemClipboard::copyTextToClipboard (library::shareLink (library::Entry { job.owner, job.path, {} }));
                notice (txt ("Publicada: ") + job.path + txt (". Enlace para escucharla copiado (pégalo donde quieras)."), 12000);
            }
            else
                notice (txt ("Guardado en tu espacio en Social: ") + job.path, 10000);
        }
        else
        {
            // Que no pase desapercibido: una ventana, no solo la barra de estado
            applog::write ("Publicar: no se pudo subir " + job.path + " (" + why + ")");
            notice (txt ("No se pudo publicar ") + job.path + txt (": al volver a abrir el programa, te preguntará si subirla"), 20000);
            if (safe->publishExitDialog == nullptr)
                juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, txt ("No se pudo publicar"),
                    txt ("«") + job.path + txt ("» no se ha podido subir") + (why.isNotEmpty() ? " (" + why + ")" : juce::String())
                       #if JUCE_WASM
                        + txt (".\n\nEstá guardada en este navegador: la próxima vez que abras la aplicación en él, te preguntará si subirla. "
                       #else
                        + txt (".\n\nEstá guardada en este equipo: la próxima vez que abras el programa, te preguntará si subirla. "
                       #endif
                               "También puedes publicarla otra vez ahora."), txt ("Vale"), safe.getComponent());
        }
        if (safe->publishQueue.empty())
        {
            // Se estaba esperando para salir: ya
            if (auto* w = safe->publishExitDialog.getComponent())
                w->exitModalState (2);
        }
        else
            safe->startNextPublish();
    };
    // De quién es (la cuenta con la que se pulsó Publicar): sin eso, el cliente de fondo no sabe a qué
    // espacio escribir y todo fallaba con «Conecta tu cuenta» aunque la cuenta estuviera conectada
    if (job.owner.isNotEmpty())
        themeShareClient.me = job.owner;
    auto start = [safe, job, finish, notice, bar]
    {
    if (safe == nullptr) return;
    safe->themeShareClient.ensureRepo ([safe, job, finish, notice, bar] (bool ok, juce::String error)
    {
        if (safe == nullptr) return;
        if (! ok) { finish (false, error); return; }
        auto upload = [safe, job, finish, notice, bar] (const juce::String& sha)
        {
            if (safe == nullptr) return;
            safe->themeShareClient.upload (job.path, job.data, sha, (sha.isEmpty() ? "Nuevo: " : "Cambiado: ") + job.path,
                                           [finish] (bool done, juce::String, juce::String err) { finish (done, err); },
                                           [safe, job, notice, bar] (juce::int64 sent, juce::int64 total)
            {
                if (safe == nullptr || total <= 0) return;
                safe->publishFraction = juce::jlimit (0.0, 1.0, (double) sent / (double) total);
                if (sent < total)
                    notice (txt ("Publicando ") + job.path + "  " + bar (safe->publishFraction) + "  "
                            + juce::String (juce::roundToInt (100.0 * safe->publishFraction)) + " %", 120000);
                else
                    notice (txt ("Subido; GitHub lo está guardando..."), 120000);
            });
        };
        if (! job.retry) { upload (job.sha); return; }
        // Un reintento: puede haber cambiado allí desde entonces; se mira cómo está ahora
        safe->themeShareClient.listFiles (job.owner, [job, upload] (std::vector<library::Entry> files, juce::StringArray, juce::String)
        {
            juce::String sha;
            for (auto& e : files)
                if (e.path == job.path) sha = e.sha;
            upload (sha);
        });
    });
    };
    if (themeShareClient.me.isNotEmpty() || themeShareClient.token.isEmpty())
    {
        start();
        return;
    }
    // (sin saber de quién es: se pregunta a GitHub con el token)
    themeShareClient.verify ([safe, start, finish] (juce::String login, juce::String error)
    {
        if (safe == nullptr) return;
        if (login.isEmpty()) { finish (false, error); return; }
        start();
    });
}

void MainComponent::waitForPublish (std::function<void()> then)
{
    if (! publishActive && publishQueue.empty())
    {
        if (then) then();
        return;
    }
    // Saliendo con una publicación a medias: que se vea, con su progreso
    auto* w = new juce::AlertWindow (txt ("Aún se está publicando"),
                                     txt ("«") + publishPath + txt ("» todavía se está subiendo en segundo plano. Si esperas, el programa se cierra solo "
                                          "en cuanto termine.\n\nSi sales ahora no se pierde: está guardada en este equipo y la próxima vez que abras "
                                          "el programa te preguntará si subirla."),
                                     juce::MessageBoxIconType::InfoIcon, this);
    w->addProgressBarComponent (publishFraction);
    w->addButton (txt ("Salir ahora"), 1);
    w->addButton (txt ("No salir"), 0, juce::KeyPress (juce::KeyPress::escapeKey));
    publishExitDialog = w;
    w->enterModalState (true, juce::ModalCallbackFunction::create ([then] (int r)
    {
        if (r != 0 && then) then(); // 1: salir ahora; 2: terminó
    }), true);
}

void MainComponent::uploadCloudWork (bool retried)
{
    if (cloudWork.path.isEmpty() || cloudUploading) return;
    configureShareClient();
    auto notice = [this] (const juce::String& text)
    {
        statusNotice = text;
        statusNoticeUntil = juce::Time::getMillisecondCounter() + 6000;
        updateStatus();
    };
    if (themeShareClient.token.isEmpty())
    {
        notice (txt ("Guardado en este equipo (sin cuenta conectada, tu nube no se actualiza)"));
        return;
    }
    juce::MemoryBlock data;
    if (! project.file.loadFileAsData (data)) return;
    cloudUploading = true;
    applog::write ("Nube: guardando " + cloudWork.path);
    juce::Component::SafePointer<MainComponent> safe (this);
    const auto path = cloudWork.path, sha = cloudWork.sha;
    themeShareClient.ensureRepo ([safe, path, sha, data, retried, notice] (bool ok, juce::String error)
    {
        if (safe == nullptr) return;
        if (! ok)
        {
            safe->cloudUploading = false;
            safe->cloudPending = true;
            applog::write ("Nube: no se pudo (" + error + ")");
            notice (txt ("Guardado en este equipo; tu nube se actualizará en cuanto se pueda"));
            return;
        }
        safe->themeShareClient.upload (path, data, sha, "Guardado: " + path,
                                       [safe, path, retried, notice] (bool done, juce::String newSha, juce::String err)
        {
            if (safe == nullptr) return;
            safe->cloudUploading = false;
            if (done)
            {
                if (safe->cloudWork.path == path) safe->cloudWork.sha = newSha;
                safe->cloudPending = false;
                applog::write ("Nube: guardado " + path);
                notice (txt ("Guardado también en tu nube"));
                return;
            }
            if (! retried)
            {
                // Probablemente cambió allí (otro aparato): se lee su versión y gana lo de ahora
                safe->themeShareClient.listFiles (safe->cloudWorkMe, [safe, path] (std::vector<library::Entry> files, juce::StringArray, juce::String)
                {
                    if (safe == nullptr || safe->cloudWork.path != path) return;
                    for (auto& e : files)
                        if (e.path == path) safe->cloudWork.sha = e.sha;
                    safe->uploadCloudWork (true);
                });
                return;
            }
            safe->cloudPending = true;
            applog::write ("Nube: no se pudo guardar " + path + " (" + err + ")");
            notice (txt ("Guardado en este equipo; tu nube se actualizará en cuanto se pueda"));
        }, [safe, notice] (juce::int64 sent, juce::int64 total)
        {
            // Una obra con su sonido grabado son varios MB: cuánto va, abajo
            if (safe == nullptr) return;
            if (total > 0 && sent < total)
                notice (txt ("Subiendo a tu nube... ") + juce::String (juce::roundToInt (100.0 * (double) sent / (double) total)) + " %");
            else if (total > 0)
                notice (txt ("Subido; GitHub lo está guardando..."));
        });
    });
}

void MainComponent::saveAs (std::function<void (bool)> done)
{
    auto start = project.file.existsAsFile() ? project.file
                                             : juce::File (settings.getUserSettings()->getValue ("lastFolder"))
                                                   .getChildFile ("Sin titulo" + projectExtension);
    chooser = std::make_unique<juce::FileChooser> ("Guardar como", start, "*" + projectExtension + ";*.mid");
    chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::warnAboutOverwriting,
                          [this, done] (const juce::FileChooser& fc)
                          {
                              auto file = fc.getResult();
                              if (file == juce::File())
                              {
                                  if (done) done (false);
                                  return;
                              }
                              settings.getUserSettings()->setValue ("lastFolder", file.getParentDirectory().getFullPathName());

                              // Como en Midisoft, también se puede guardar directamente como MIDI
                              if (file.hasFileExtension ("mid;midi"))
                              {
                                  juce::String error;
                                  const bool ok = io::exportMidi (project.song, file, error);
                                  if (! ok) showError ("No se pudo guardar", error);
                                  if (done) done (ok);
                                  return;
                              }
                              project.file = file.withFileExtension (projectExtension);
                              save (done);
                          });
}

void MainComponent::exportMidiDialog()
{
    auto start = juce::File (settings.getUserSettings()->getValue ("lastFolder"))
                     .getChildFile ((project.file.existsAsFile() ? project.file.getFileNameWithoutExtension() : "cancion") + ".mid");
    chooser = std::make_unique<juce::FileChooser> ("Exportar MIDI", start, "*.mid");
    chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::warnAboutOverwriting,
                          [this] (const juce::FileChooser& fc)
                          {
                              auto file = fc.getResult();
                              if (file == juce::File()) return;
                              juce::String error;
                              if (! io::exportMidi (project.song, file.withFileExtension (".mid"), error))
                                  showError ("No se pudo exportar", error);
                          });
}

namespace
{
struct AudioExportChoice { const char* label; ss::AudioFileSink::Format format; int kbps; const char* ext; };
const AudioExportChoice audioExportChoices[] = {
    { "WAV, 16 bits (calidad CD)", ss::AudioFileSink::Format::wav16, 0, ".wav" },
    { "WAV, 24 bits", ss::AudioFileSink::Format::wav24, 0, ".wav" },
    { "MP3, 128 kbps (pequeño)", ss::AudioFileSink::Format::mp3, 128, ".mp3" },
    { "MP3, 192 kbps", ss::AudioFileSink::Format::mp3, 192, ".mp3" },
    { "MP3, 256 kbps", ss::AudioFileSink::Format::mp3, 256, ".mp3" },
    { "MP3, 320 kbps (máxima calidad)", ss::AudioFileSink::Format::mp3, 320, ".mp3" },
};

/** Interpreta la obra fuera de tiempo real y la escribe al archivo, con una barra de progreso. */
class AudioExportJob : public juce::ThreadWithProgressWindow
{
public:
    AudioExportJob (ss::AudioEngine& e, const juce::File& f, const AudioExportChoice& c, double r,
                    std::function<void (bool ok, bool cancelled, juce::String message)> d)
        : juce::ThreadWithProgressWindow ("Exportando audio...", true, true),
          engine (e), file (f), choice (c), rate (r), done (std::move (d))
    {
        setStatusMessage (f.getFileName());
    }

    bool avoidClipping = true;

    void run() override
    {
        constexpr int block = 512;
        std::vector<float> left (block), right (block);
        // Para no recortar: primero a un archivo intermedio sin límite, luego se baja el volumen lo justo
        juce::TemporaryFile temp (file.withFileExtension (".tmp.wav"));
        ss::AudioFileSink sink; // después de temp: se cierra antes de que temp borre el archivo
        const auto& first = avoidClipping ? temp.getFile() : file;
        if (! sink.open (first, avoidClipping ? ss::AudioFileSink::Format::wavFloat : choice.format, rate, choice.kbps, error))
            return;
        const double share = avoidClipping ? 0.8 : 1.0;
        juce::int64 total = 0;
        float peak = 0.0f;
        for (;;)
        {
            if (threadShouldExit())
                return;
            const int n = engine.renderOfflineBlock (left.data(), right.data());
            if (n <= 0)
                break;
            if (avoidClipping)
                for (int i = 0; i < n; ++i)
                    peak = juce::jmax (peak, std::abs (left[(size_t) i]), std::abs (right[(size_t) i]));
            if (! sink.write (left.data(), right.data(), n))
            {
                error = "No se pudo escribir en " + first.getFullPathName();
                return;
            }
            total += n;
            setProgress (engine.offlineProgress() * share);
        }
        if (! sink.close())
        {
            error = txt ("No se pudo terminar el archivo.");
            return;
        }

        if (avoidClipping)
        {
            // -1 dB (en MP3, -1,5 dB: al codificar, los picos suben un poco)
            const float ceiling = choice.format == ss::AudioFileSink::Format::mp3 ? 0.84f : 0.891f;
            gainDb = peak > ceiling ? juce::Decibels::gainToDecibels (ceiling / peak) : 0.0f;
            const float gain = peak > ceiling ? ceiling / peak : 1.0f;
            juce::WavAudioFormat wav;
            std::unique_ptr<juce::AudioFormatReader> reader (wav.createReaderFor (temp.getFile().createInputStream().release(), true));
            if (reader == nullptr || ! sink.open (file, choice.format, rate, choice.kbps, error))
            {
                if (error.isEmpty()) error = txt ("No se pudo leer el archivo intermedio.");
                return;
            }
            juce::AudioBuffer<float> buffer (2, 8192);
            for (juce::int64 pos = 0; pos < reader->lengthInSamples; pos += buffer.getNumSamples())
            {
                if (threadShouldExit())
                    return;
                const int n = (int) juce::jmin ((juce::int64) buffer.getNumSamples(), reader->lengthInSamples - pos);
                reader->read (&buffer, 0, n, pos, true, true);
                buffer.applyGain (0, n, gain);
                if (! sink.write (buffer.getReadPointer (0), buffer.getReadPointer (1), n))
                {
                    error = "No se pudo escribir en " + file.getFullPathName();
                    return;
                }
                setProgress (share + (1.0 - share) * (double) pos / (double) juce::jmax ((juce::int64) 1, reader->lengthInSamples));
            }
            reader.reset();
            if (! sink.close())
            {
                error = txt ("No se pudo terminar el archivo.");
                return;
            }
        }
        clipped = sink.clippedSamples();
        seconds = (double) total / rate;
        finished = true;
    }

    void threadComplete (bool userPressedCancel) override
    {
        engine.endOfflineRender();
        if (! finished)
            file.deleteFile();
        juce::String message;
        if (finished)
        {
            const int secs = juce::roundToInt (seconds);
            message = file.getFileName() + "\n" + juce::String (secs / 60) + ":" + juce::String (secs % 60).paddedLeft ('0', 2)
                    + ", " + juce::File::descriptionOfSizeInBytes (file.getSize());
            if (gainDb < -0.05f)
                message << txt ("\n\nSe ha bajado el volumen ") << juce::String (-gainDb, 1)
                        << txt (" dB para que los picos no se recorten.");
            if (clipped > 0)
                message << txt ("\n\nAlgunos picos pasaban del máximo y se han recortado (") << juce::String (clipped)
                        << txt (" muestras). Si se oye distorsión, baja el volumen general o el de las pistas más fuertes y vuelve a exportar.");
        }
        else
            message = error;
        auto d = std::move (done);
        d (finished, userPressedCancel && ! finished, message);
        delete this;
    }

private:
    ss::AudioEngine& engine;
    juce::File file;
    AudioExportChoice choice;
    double rate;
    std::function<void (bool, bool, juce::String)> done;
    juce::String error;
    juce::int64 clipped = 0;
    float gainDb = 0.0f;
    double seconds = 0.0;
    bool finished = false;
};
} // namespace

void MainComponent::exportAudioDialog()
{
    engine.stop();
    auto* props = settings.getUserSettings();
    auto* box = new juce::AlertWindow (txt ("Exportar audio"),
                                       txt ("Se graba la obra entera, desde el principio, con los instrumentos del programa "
                                            "(sintetizador interno y plugins), los efectos y el mezclador. Las pistas mudas no suenan."),
                                       juce::MessageBoxIconType::NoIcon, this);
    juce::StringArray formats;
    for (auto& c : audioExportChoices)
        formats.add (txt (c.label));
    box->addComboBox ("formato", formats, txt ("Formato"));
    box->getComboBoxComponent ("formato")->setSelectedItemIndex (juce::jlimit (0, formats.size() - 1, props->getIntValue ("audioExportFormat", 0)));
    box->addComboBox ("frecuencia", { "44100 Hz", "48000 Hz" }, txt ("Frecuencia"));
    box->getComboBoxComponent ("frecuencia")->setSelectedItemIndex (props->getIntValue ("audioExportRate", 44100) == 48000 ? 1 : 0);
    box->addComboBox ("picos", { txt ("Bajar el volumen lo justo para que no se recorte"), txt ("Tal cual (los picos se recortan)") },
                      txt ("Volumen"));
    box->getComboBoxComponent ("picos")->setSelectedItemIndex (props->getBoolValue ("audioExportAvoidClip", true) ? 0 : 1);

    if (const int onPorts = engine.tracksOnMidiPorts(); onPorts > 0)
        box->addTextBlock (juce::String (onPorts) + (onPorts == 1 ? " pista suena" : " pistas suenan")
                           + txt (" por un puerto MIDI (por ejemplo, el sintetizador GS de Windows): ese sonido no se puede grabar "
                                  "y no estará en el archivo. Para incluirla, elige en sus ajustes el General MIDI interno o un plugin."));

    box->addButton (txt ("Exportar..."), 1, juce::KeyPress (juce::KeyPress::returnKey));
    box->addButton (txt ("Cancelar"), 0, juce::KeyPress (juce::KeyPress::escapeKey));
    box->enterModalState (true, juce::ModalCallbackFunction::create ([this, box] (int result)
    {
        const int formatIndex = box->getComboBoxComponent ("formato")->getSelectedItemIndex();
        const double rate = box->getComboBoxComponent ("frecuencia")->getSelectedItemIndex() == 1 ? 48000.0 : 44100.0;
        const bool avoidClip = box->getComboBoxComponent ("picos")->getSelectedItemIndex() == 0;
        if (result != 1 || formatIndex < 0)
            return;
        auto* p = settings.getUserSettings();
        p->setValue ("audioExportFormat", formatIndex);
        p->setValue ("audioExportRate", (int) rate);
        p->setValue ("audioExportAvoidClip", avoidClip);

        const auto& choice = audioExportChoices[formatIndex];
        auto start = juce::File (p->getValue ("lastFolder"))
                         .getChildFile ((project.file.existsAsFile() ? project.file.getFileNameWithoutExtension() : "cancion") + choice.ext);
        chooser = std::make_unique<juce::FileChooser> (txt ("Exportar audio"), start, juce::String ("*") + choice.ext);
        chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::warnAboutOverwriting,
                              [this, formatIndex, rate, avoidClip] (const juce::FileChooser& fc)
                              {
                                  auto file = fc.getResult();
                                  if (file == juce::File()) return;
                                  whenSoundsReady ([this, file, formatIndex, rate, avoidClip] (bool go)
                                  {
                                      if (go) exportAudio (file.withFileExtension (audioExportChoices[formatIndex].ext), formatIndex, rate, avoidClip);
                                  });
                              });
    }), true);
}

void MainComponent::exportAudio (const juce::File& file, int formatIndex, double rate, bool avoidClipping)
{
    engine.updateSequence (project.song);
    engine.beginOfflineRender (rate);
    auto* job = new AudioExportJob (engine, file, audioExportChoices[formatIndex], rate,
                                    [this] (bool ok, bool cancelled, juce::String message)
                                    {
                                        if (cancelled)
                                            return;
                                        if (ok)
                                            juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::InfoIcon,
                                                                                    txt ("Audio exportado"), message, {}, this);
                                        else
                                            showError (txt ("No se pudo exportar el audio"), message);
                                    });
    job->avoidClipping = avoidClipping;
    job->launchThread();
}

namespace
{
/** Opciones de impresión, con lo que se eligió la última vez. */
class PrintPanel : public juce::Component
{
public:
    PrintPanel (const Song& song, int currentTrack, const juce::String& defaultTitle, juce::PropertiesFile& p) : props (p)
    {
        auto label = [this] (juce::Label& l, const char* text)
        {
            l.setText (txt (text), juce::dontSendNotification);
            l.setJustificationType (juce::Justification::centredRight);
            addAndMakeVisible (l);
        };
        label (titleLabel, "Título");
        label (subtitleLabel, "Subtítulo");
        label (composerLabel, "Autor");
        label (paperLabel, "Papel");
        label (sizeLabel, "Tamaño de las notas");
        label (perLineLabel, "Compases por línea");
        label (tracksLabel, "Pistas");
        label (colourLabel, "Color");
        for (auto* e : { &title, &subtitle, &composer })
            addAndMakeVisible (e);
        title.setText (props.getValue ("printTitle_" + defaultTitle, defaultTitle));
        subtitle.setText (props.getValue ("printSubtitle_" + defaultTitle));
        composer.setText (props.getValue ("printComposer_" + defaultTitle));
        key = defaultTitle;

        paper.addItemList ({ "A4", "Carta (Letter)", "A3" }, 1);
        paper.setSelectedItemIndex (props.getIntValue ("printPaper", 0));
        orientation.addItemList ({ "Vertical", "Apaisado" }, 1);
        orientation.setSelectedItemIndex (props.getIntValue ("printLandscape", 0));
        size.addItemList ({ txt ("Pequeño"), txt ("Mediano"), txt ("Grande"), txt ("Muy grande") }, 1);
        size.setSelectedItemIndex (props.getIntValue ("printSize", 1));
        perLine.addItem (txt ("Automático (según lo apretadas que estén las notas)"), 1);
        for (int n = 1; n <= 8; ++n)
            perLine.addItem (juce::String (n), n + 1);
        perLine.setSelectedId (props.getIntValue ("printPerLine", 0) + 1);
        tracks.addItem (txt ("Todas"), 1);
        tracks.addItem (txt ("Las que no están mudas"), 2);
        tracks.addItem (txt ("Solo la pista actual: ") + song.tracks[(size_t) juce::jlimit (0, (int) song.tracks.size() - 1, currentTrack)].name, 3);
        tracks.setSelectedId (props.getIntValue ("printTracks", 1));
        colour.addItem (txt ("Negro sobre blanco"), 1);
        colour.addItem (txt ("Los colores de la partitura del tema"), 2);
        colour.setSelectedId (props.getBoolValue ("printThemeColours", false) ? 2 : 1);
        measureNumbers.setButtonText (txt ("Números de compás al principio de cada línea"));
        measureNumbers.setToggleState (props.getBoolValue ("printMeasureNumbers", true), juce::dontSendNotification);
        for (auto* c : std::initializer_list<juce::Component*> { &paper, &orientation, &size, &perLine, &tracks, &colour, &measureNumbers })
            addAndMakeVisible (c);
        setSize (520, 300);
    }

    PrintOptions options (const Song& song, int currentTrack) const
    {
        PrintOptions o;
        o.title = title.getText().trim();
        o.subtitle = subtitle.getText().trim();
        o.composer = composer.getText().trim();
        o.paper = paper.getSelectedItemIndex();
        o.landscape = orientation.getSelectedItemIndex() == 1;
        static const float sizes[] = { 4.2f, 5.0f, 6.0f, 7.2f };
        o.staffSpace = sizes[juce::jlimit (0, 3, size.getSelectedItemIndex())];
        o.measuresPerSystem = juce::jmax (0, perLine.getSelectedId() - 1);
        if (tracks.getSelectedId() == 3)
            o.tracks = { currentTrack };
        else if (tracks.getSelectedId() == 2)
        {
            bool anySolo = false;
            for (auto& t : song.tracks) anySolo = anySolo || t.solo;
            for (int i = 0; i < (int) song.tracks.size(); ++i)
                if (anySolo ? song.tracks[(size_t) i].solo : ! song.tracks[(size_t) i].mute)
                    o.tracks.push_back (i);
            if (o.tracks.empty())
                o.tracks = { currentTrack };
        }
        o.themeColours = colour.getSelectedId() == 2;
        o.measureNumbers = measureNumbers.getToggleState();
        return o;
    }

    void remember()
    {
        props.setValue ("printTitle_" + key, title.getText());
        props.setValue ("printSubtitle_" + key, subtitle.getText());
        props.setValue ("printComposer_" + key, composer.getText());
        props.setValue ("printPaper", paper.getSelectedItemIndex());
        props.setValue ("printLandscape", orientation.getSelectedItemIndex());
        props.setValue ("printSize", size.getSelectedItemIndex());
        props.setValue ("printPerLine", perLine.getSelectedId() - 1);
        props.setValue ("printTracks", tracks.getSelectedId());
        props.setValue ("printThemeColours", colour.getSelectedId() == 2);
        props.setValue ("printMeasureNumbers", measureNumbers.getToggleState());
    }

    void resized() override
    {
        auto r = getLocalBounds();
        auto line = [&r] (juce::Label& l, std::initializer_list<juce::Component*> cs)
        {
            auto row = r.removeFromTop (28);
            r.removeFromTop (4);
            l.setBounds (row.removeFromLeft (140));
            row.removeFromLeft (8);
            const int w = row.getWidth() / (int) cs.size();
            for (auto* c : cs)
                c->setBounds (row.removeFromLeft (w).reduced (cs.size() > 1 ? 2 : 0, 0));
        };
        line (titleLabel, { &title });
        line (subtitleLabel, { &subtitle });
        line (composerLabel, { &composer });
        line (paperLabel, { &paper, &orientation });
        line (sizeLabel, { &size });
        line (perLineLabel, { &perLine });
        line (tracksLabel, { &tracks });
        line (colourLabel, { &colour });
        measureNumbers.setBounds (r.removeFromTop (26).withTrimmedLeft (148));
    }

private:
    juce::PropertiesFile& props;
    juce::String key;
    juce::Label titleLabel, subtitleLabel, composerLabel, paperLabel, sizeLabel, perLineLabel, tracksLabel, colourLabel;
    juce::TextEditor title, subtitle, composer;
    juce::ComboBox paper, orientation, size, perLine, tracks, colour;
    juce::ToggleButton measureNumbers;
};

/** Hace el PDF página a página (con barra de progreso, sin dejar colgada la ventana). */
class PdfJob : private juce::Timer
{
public:
    PdfJob (const Song& song, const MusicFont& music, const PrintOptions& o, juce::File f, juce::Component* parent,
            std::function<void (bool ok, const juce::String& error, int pages)> d)
        : writer (song, music, o), file (std::move (f)), done (std::move (d))
    {
        if (! writer.ok())
        {
            auto cb = std::move (done);
            const auto e = writer.error;
            juce::MessageManager::callAsync ([cb, e] { cb (false, e, 0); });
            juce::MessageManager::callAsync ([this] { delete this; });
            return;
        }
        window = std::make_unique<juce::AlertWindow> (txt ("Partitura"), txt ("Preparando ") + juce::String (writer.numPages())
                                                      + (writer.numPages() == 1 ? txt (" página...") : txt (" páginas...")),
                                                      juce::MessageBoxIconType::NoIcon, parent);
        window->addProgressBarComponent (progress);
        window->enterModalState (true);
        startTimer (1);
    }

private:
    void timerCallback() override
    {
        const auto until = juce::Time::getMillisecondCounter() + 60;
        while (page < writer.numPages() && juce::Time::getMillisecondCounter() < until)
            writer.renderPage (page++);
        progress = (double) page / juce::jmax (1, writer.numPages());
        if (page < writer.numPages())
            return;
        stopTimer();
        juce::String error;
        const bool ok = writer.write (file, error);
        window->exitModalState (0);
        window.reset();
        done (ok, error, writer.numPages());
        delete this;
    }

    ScorePdfWriter writer;
    juce::File file;
    std::function<void (bool, const juce::String&, int)> done;
    std::unique_ptr<juce::AlertWindow> window;
    double progress = 0.0;
    int page = 0;
};
} // namespace

void MainComponent::printDialog (bool toPrinter)
{
    engine.stop();
    auto* props = settings.getUserSettings();
    const auto name = project.file.existsAsFile() ? project.file.getFileNameWithoutExtension()
                    : importedFrom != juce::File() ? importedFrom.getFileNameWithoutExtension().replaceCharacter ('_', ' ')
                    : txt ("Partitura");
    auto* box = new juce::AlertWindow (toPrinter ? txt ("Imprimir la partitura") : txt ("Guardar la partitura en PDF"),
                                       toPrinter ? txt ("Se prepara un PDF con la partitura y se abre en el visor de PDF del sistema, "
                                                        "desde donde se imprime (Ctrl+P) eligiendo impresora y copias.")
                                                 : txt ("La partitura en un PDF de calidad de imprenta (vectorial)."),
                                       juce::MessageBoxIconType::NoIcon, this);
    auto panel = std::make_shared<PrintPanel> (project.song, project.currentTrack, name, *props);
    box->addCustomComponent (panel.get());
    box->addButton (toPrinter ? txt ("Imprimir...") : txt ("Guardar..."), 1, juce::KeyPress (juce::KeyPress::returnKey));
    box->addButton ("Cancelar", 0, juce::KeyPress (juce::KeyPress::escapeKey));
    box->enterModalState (true, juce::ModalCallbackFunction::create ([this, panel, toPrinter, name] (int result)
    {
        if (result != 1)
            return;
        panel->remember();
        const auto options = panel->options (project.song, project.currentTrack);
        auto run = [this, options, toPrinter] (const juce::File& file)
        {
            new PdfJob (project.song, music, options, file, this, [this, file, toPrinter] (bool ok, const juce::String& error, int pages)
            {
                if (! ok)
                {
                    showError (txt ("No se pudo hacer el PDF"), error);
                    return;
                }
                if (toPrinter)
                {
                    if (! file.startAsProcess())
                        showError (txt ("Imprimir"), txt ("El PDF está hecho, pero no hay ningún programa para abrirlo:\n") + file.getFullPathName());
                }
                else
                    juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::InfoIcon, txt ("Partitura en PDF"),
                                                            file.getFileName() + "\n" + juce::String (pages)
                                                                + (pages == 1 ? txt (" página") : txt (" páginas")),
                                                            {}, this);
            });
        };
        if (toPrinter)
        {
            // Con otro nombre cada vez: el visor puede tener abierto (y bloqueado) el anterior
            run (juce::File::getSpecialLocation (juce::File::tempDirectory)
                     .getNonexistentChildFile (juce::File::createLegalFileName (options.title.isNotEmpty() ? options.title : "partitura"), ".pdf", false));
            return;
        }
        auto start = juce::File (settings.getUserSettings()->getValue ("lastFolder"))
                         .getChildFile (juce::File::createLegalFileName (options.title.isNotEmpty() ? options.title : name)
                                            .trimCharactersAtEnd (". ") + ".pdf"); // sin "Powell..pdf" si el título acaba en punto
        chooser = std::make_unique<juce::FileChooser> (txt ("Guardar la partitura en PDF"), start, "*.pdf");
        chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::warnAboutOverwriting,
                              [run] (const juce::FileChooser& fc)
                              {
                                  auto file = fc.getResult();
                                  if (file != juce::File())
                                      run (file.withFileExtension (".pdf"));
                              });
    }), true);
}

std::unique_ptr<juce::Component> MainComponent::createAudioPanel()
{
    // La salida (y MIDI) con el selector de JUCE; debajo, la entrada para grabar muestras (va aparte,
    // a su propia frecuencia: no tiene que coincidir con la de la salida)
    struct AudioPanel : juce::Component, private juce::Timer
    {
        juce::AudioDeviceSelectorComponent selector;
        juce::Label recordLabel, note;
        juce::ComboBox recordBox;
        AudioEngine& engine;
        juce::PropertiesFile& props;
        std::function<juce::String (const juce::String&)> aliasOf; // el nombre que le ha puesto el usuario
        juce::String fromWho()
        {
            const auto device = engine.midiActivity.from();
            const auto alias = aliasOf ? aliasOf (device) : juce::String();
            return alias.isNotEmpty() ? alias + " (" + device + ")" : device;
        }
        // Monitor MIDI: un piloto, lo último que ha llegado (y de dónde) y cómo están las entradas
        struct Led : juce::Component
        {
            float level = 0.0f;
            void paint (juce::Graphics& g) override
            {
                const auto r = getLocalBounds().toFloat().reduced (3.0f);
                const auto on = juce::Colour (0xff3cff5a), off = juce::Colour (0xff1d3a22);
                if (level > 0.0f) { g.setColour (on.withAlpha (0.35f * level)); g.fillEllipse (r.expanded (2.5f)); }
                g.setColour (off.interpolatedWith (on, level));
                g.fillEllipse (r);
                g.setColour (juce::Colours::black.withAlpha (0.6f));
                g.drawEllipse (r, 1.0f);
            }
        } led;
        juce::Label monitorTitle, monitorText, inputsText, outputText;
        juce::TextButton reopen { txt ("Abrir otra vez") }, outputButton { txt ("La de la pista actual...") };
        std::function<void()> chooseOutput;
        int lastIn = -1, lastAlive = -1, ticks = 0;
        juce::uint32 litUntil = 0, aliveUntil = 0;
        bool heardSomething = false, heardAlive = false;
        juce::String reopenReport;

        AudioPanel (AudioEngine& e, juce::PropertiesFile& p)
            // (sin salida MIDI: la de JUCE no la usa nadie, cada pista tiene la suya)
            : selector (e.deviceManager, 0, 0, 2, 2, true, false, true, false), engine (e), props (p)
        {
            // Las listas (entradas MIDI, canales) son blancas: su texto, oscuro (con un tema oscuro no se leía)
            // (el texto de sus listas, el de los campos del tema: lo pone el aspecto del programa)
            selector.setColour (juce::TextEditor::highlightColourId, juce::Colour (0xff3a7bd5));
            addAndMakeVisible (selector);
            monitorTitle.setText (txt ("Lo que llega por MIDI:"), juce::dontSendNotification);
            monitorTitle.setFont (juce::FontOptions (14.0f, juce::Font::bold));
            monitorText.setFont (juce::FontOptions (14.0f));
            inputsText.setFont (juce::FontOptions (13.0f));
            inputsText.setJustificationType (juce::Justification::topLeft);
            monitorText.setText (txt ("Nada todavía: toca una tecla del teclado MIDI."), juce::dontSendNotification);
            reopen.setTooltip (txt ("Normalmente no hace falta: se abren solas. Por si un teclado no responde: cierra todas las entradas y las vuelve a abrir"));
            reopen.onClick = [this] { reopenInputs(); };
            outputText.setText (txt ("Salida MIDI: cada pista elige la suya."), juce::dontSendNotification);
            outputText.setFont (juce::FontOptions (14.0f));
            outputButton.onClick = [this] { if (chooseOutput) chooseOutput(); };
            for (auto* c : std::initializer_list<juce::Component*> { &led, &monitorTitle, &monitorText, &inputsText, &reopen, &outputText, &outputButton })
                addAndMakeVisible (c);
            recordLabel.setText (txt ("Entrada para grabar muestras:"), juce::dontSendNotification);
            addAndMakeVisible (recordLabel);
            addAndMakeVisible (recordBox);
            note.setFont (juce::FontOptions (13.0f));
            note.setJustificationType (juce::Justification::topLeft);
           #if JUCE_WINDOWS
            note.setText (txt ("La entrada graba a su propia frecuencia (no hace falta que sea la de la salida). "
                               "La frecuencia de la salida se elige arriba si el aparato deja; con «Windows Audio» la fija Windows "
                               "(Configuración de sonido › el dispositivo › Formato), y en «Exclusive Mode» o con ASIO se elige aquí."),
                          juce::dontSendNotification);
           #elif JUCE_WASM
            note.setText (txt ("En el navegador se graba por el micrófono que elija el navegador (lo pregunta la primera vez)."), juce::dontSendNotification);
           #else
            note.setText (txt ("La entrada graba a su propia frecuencia (no hace falta que sea la de la salida)."), juce::dontSendNotification);
           #endif
            addAndMakeVisible (note);
            recordBox.addItem (txt ("La predeterminada del sistema"), 1);
            if (auto* type = e.deviceManager.getCurrentDeviceTypeObject())
            {
                type->scanForDevices();
                const auto names = type->getDeviceNames (true);
                for (int i = 0; i < names.size(); ++i)
                    recordBox.addItem (names[i], i + 2);
                const int at = names.indexOf (e.recordInputName);
                recordBox.setSelectedId (at >= 0 ? at + 2 : 1, juce::dontSendNotification);
            }
            recordBox.onChange = [this]
            {
                engine.recordInputName = recordBox.getSelectedId() > 1 ? recordBox.getText() : juce::String();
                props.setValue ("entradaGrabar", engine.recordInputName);
            };
            setSize (560, 720);
            startTimerHz (15);
            timerCallback();
        }
        void resized() override
        {
            auto r = getLocalBounds().reduced (8);
            note.setBounds (r.removeFromBottom (50));
            auto line = r.removeFromBottom (30);
            recordLabel.setBounds (line.removeFromLeft (220));
            recordBox.setBounds (line.reduced (0, 3));
            r.removeFromBottom (10);
            // El monitor MIDI, encima de la entrada para grabar
            monitorText.setBounds (r.removeFromBottom (24).withTrimmedLeft (22));
            auto m = r.removeFromBottom (26);
            led.setBounds (m.removeFromLeft (22));
            reopen.setBounds (m.removeFromRight (120).reduced (0, 1));
            monitorTitle.setBounds (m);
            r.removeFromBottom (8);
            auto out = r.removeFromBottom (28);
            outputButton.setBounds (out.removeFromRight (170));
            outputText.setBounds (out);
            r.removeFromBottom (4);
            // Los teclados que hay, o por qué no hay ninguno, justo debajo de la lista (hasta seis líneas)
            selector.setBounds (r.withTrimmedBottom (96)); // (se queda en lo que ocupa)
            inputsText.setBounds (r.withTop (juce::jmin (selector.getBottom(), r.getBottom() - 96)).withHeight (96));
        }

        static juce::String describe (juce::uint32 packed)
        {
            const int status = (int) (packed & 0xff), d1 = (int) ((packed >> 8) & 0xff), d2 = (int) ((packed >> 16) & 0xff);
            const int ch = (status & 0x0f) + 1;
            const juce::String canal = txt (", canal ") + juce::String (ch);
            switch (status & 0xf0)
            {
                case 0x90: if (d2 > 0) return txt ("Nota ") + notation::noteName (d1, 0, 0) + " (" + juce::String (d1) + txt ("), fuerza ") + juce::String (d2) + canal;
                           [[fallthrough]];
                case 0x80: return txt ("Nota suelta ") + notation::noteName (d1, 0, 0) + canal;
                case 0xb0: return txt ("Control ") + juce::String (d1) + (d1 == 64 ? txt (" (pedal)") : d1 == 1 ? txt (" (modulación)") : juce::String())
                                  + " = " + juce::String (d2) + canal;
                case 0xc0: return txt ("Cambio de instrumento ") + juce::String (d1 + 1) + canal;
                case 0xe0: return txt ("Rueda de tono ") + juce::String (((d2 << 7) | d1) - 8192) + canal;
                case 0xd0: return txt ("Presión ") + juce::String (d1) + canal;
                case 0xa0: return txt ("Presión de la nota ") + notation::noteName (d1, 0, 0) + canal;
                default:   break;
            }
            return status == 0xf0 ? txt ("Mensaje de sistema (SysEx)") : txt ("Mensaje ") + juce::String::toHexString (status);
        }

        void reopenInputs()
        {
            // Todas, también las que parecen abiertas; y las apagadas
            engine.reopenMidiInputs (true);
            const auto failed = engine.refusedMidiInputs();
            reopenReport = failed.isEmpty() && ! engine.midiInputDevices().isEmpty() ? txt ("Cerradas y vueltas a abrir.") : juce::String();
            ticks = 0; // que se vea ya
            timerCallback();
        }

        void timerCallback() override
        {
            auto& a = engine.midiActivity;
            const int in = a.in.load(), alive = a.alive.load();
            const auto now = juce::Time::getMillisecondCounter();
            if (lastIn < 0) { lastIn = in; lastAlive = alive; } // solo lo que llegue desde que se abre
            if (in != lastIn)
            {
                lastIn = in;
                heardSomething = true;
                litUntil = now + 150;
                monitorText.setText (describe (a.last.load()) + txt (" · de ") + fromWho(), juce::dontSendNotification);
            }
            if (alive != lastAlive)
            {
                lastAlive = alive;
                aliveUntil = now + 700;
                if (! heardSomething && ! heardAlive)
                    monitorText.setText (txt ("Llega la señal de vida de ") + fromWho() + txt (": la conexión funciona. Toca una tecla."),
                                         juce::dontSendNotification);
                heardAlive = true;
            }
            const float level = now < litUntil ? 1.0f : (now < aliveUntil ? 0.35f : 0.0f);
            if (! juce::exactlyEqual (level, led.level)) { led.level = level; led.repaint(); }

            // Cómo están las entradas (una vez por segundo: preguntar por los aparatos cuesta)
            if (ticks++ % 15 != 0)
                return;
            juce::StringArray on, off;
            for (auto& d : engine.midiInputDevices())
                if (engine.midiInputIsOff (d.identifier, d.name))                     off.add (d.name);
                else if (engine.deviceManager.isMidiInputDeviceEnabled (d.identifier)) on.add (d.name);
            const auto busy = engine.refusedMidiInputs();
            for (auto& n : busy) on.removeString (n);
            juce::String s;
           #if JUCE_WASM
            // Sin MIDI en el navegador (en iPad y iPhone, ninguno lo tiene): no es el teclado ni el cable
            if (EM_ASM_INT ({ return navigator.requestMIDIAccess ? 1 : 0; }) == 0)
            {
                inputsText.setText (txt ("Este navegador no deja usar teclados MIDI. En iPad y iPhone no lo permite ninguno: Safari, Chrome "
                                         "y los demás usan por dentro el motor de Safari, que no tiene MIDI (aunque el teclado esté "
                                         "conectado al iPad por Bluetooth o por cable). Para tocar con él: un navegador para iPad con "
                                         "MIDI (por ejemplo MIDIWeb, gratis), o la web en un ordenador o un Android con Chrome, o el "
                                         "programa de escritorio."), juce::dontSendNotification);
                return;
            }
           #endif
            if (! busy.isEmpty())
                s = txt ("La tiene otro programa: ") + busy.joinIntoString (", ")
                  + txt (". En Windows cada entrada MIDI solo la puede abrir un programa a la vez (la versión web en Chrome, otro secuenciador...). "
                         "En cuanto la suelte, se abre sola.")
                  + (on.isEmpty() ? juce::String() : txt (" Abierta: ") + on.joinIntoString (", ") + ".");
            else if (on.isEmpty() && off.isEmpty())
                s = txt ("No hay ninguna entrada MIDI. Conecta el teclado (o el interfaz MIDI) y espera unos segundos.");
            else if (! off.isEmpty())
                s = (on.isEmpty() ? juce::String() : txt ("Abierta: ") + on.joinIntoString (", ") + ". ")
                  + txt ("La tienes apagada: ") + off.joinIntoString (", ") + txt (". Para usarla, márcala arriba.");
            else
                s = txt ("Abierta: ") + on.joinIntoString (", ") + "."
                  + (heardSomething || heardAlive ? juce::String()
                                                  : txt (" Si tocas y no llega nada: el cable va del OUT del teclado al IN del interfaz, "
                                                         "y el teclado tiene que mandar por esa salida (no solo por su USB)."));
            if (reopenReport.isNotEmpty())
                s = reopenReport + "\n" + s;
            inputsText.setText (s, juce::dontSendNotification);
        }
    };
    auto panel = std::make_unique<AudioPanel> (engine, *settings.getUserSettings());
    panel->aliasOf = [this] (const juce::String& device) { return midiAlias (device); };
    panel->chooseOutput = [this] { leaveConfigFor ([this] { showInstrumentChooser (project.currentTrack, TrackActions::InstrumentKind::MidiPort); }); };
    return panel;
}

double MainComponent::castDelay() const
{
    // Con la tele escuchando, el cursor va retrasado lo que tarda en sonar allí (medido, más el ajuste)
    if (! cast::isRunning() || cast::listeners() == 0 || cast::alsoLocal())
        return 0.0;
    const double measured = cast::measuredDelay();
    return juce::jmax (0.0, (measured >= 0.0 ? measured : 0.0) + castDelayAdjust);
}

void MainComponent::showCastToTv()
{
   #if JUCE_WASM
    juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::InfoIcon, txt ("A la tele"),
        txt ("En la web, la tele se elige en el propio Chrome: menú ⋮ › Enviar… › Enviar pestaña (se ven la partitura y el sonido "
             "en la tele). En el programa de escritorio, el sonido se manda solo, por la wifi, a un Chromecast o a una tele DLNA."),
        {}, this);
   #else
    // El sonido a la tele, sin dar de alta nada y sin navegador: el programa busca en la wifi los
    // Chromecast y las teles DLNA, y les manda él mismo el MP3 en directo
    struct CastPanel : juce::Component, private juce::Timer
    {
        MainComponent& main;
        juce::Label intro, status, delayLabel, tvLabel;
        juce::TextButton search { txt ("Buscar") }, play { txt ("Mandar") }, stopTv { txt ("Parar") },
                         stopButton { txt ("Dejar de enviar") }, openPage { txt ("Con el navegador...") };
        juce::ToggleButton alsoHere { txt ("Que suene también en el PC (sin retrasar el cursor)") };
        juce::Slider adjust;
        juce::ComboBox tvs;
        // Lo encontrado: primero los Chromecast, luego las teles DLNA
        std::vector<cast::Chromecast> chromecasts;
        std::vector<cast::Renderer> found;
        juce::String note;
        std::atomic<bool> searching { false };

        explicit CastPanel (MainComponent& m) : main (m)
        {
            intro.setText (txt ("El sonido sale por la tele en vez de por el PC (por la wifi, sin cables): elige la tele y pulsa "
                                "«Mandar». Sirven los Chromecast (o una tele con Chromecast dentro) y las teles DLNA (Samsung, LG, "
                                "Sony...). La tele suena un poco más tarde: el cursor de la partitura se retrasa lo mismo, para que "
                                "vaya a la par. Para tocar en directo no sirve.\n"
                                "La primera vez, Windows puede preguntar por el cortafuegos: permítelo en redes privadas."),
                           juce::dontSendNotification);
            intro.setJustificationType (juce::Justification::topLeft);
            intro.setFont (juce::FontOptions (13.5f));
            status.setFont (juce::FontOptions (14.0f, juce::Font::bold));
            status.setJustificationType (juce::Justification::topLeft);
            delayLabel.setText (txt ("Ajuste del retraso (s):"), juce::dontSendNotification);
            adjust.setSliderStyle (juce::Slider::LinearHorizontal);
            adjust.setTextBoxStyle (juce::Slider::TextBoxRight, false, 60, 20);
            adjust.setRange (-3.0, 10.0, 0.05);
            adjust.setValue (main.castDelayAdjust, juce::dontSendNotification);
            adjust.setDoubleClickReturnValue (true, 0.0);
            adjust.setTooltip (txt ("Se suma al retraso medido (con Chromecast se mide solo; con DLNA no, ajústalo a oído: "
                                    "que la nota que suena en la tele coincida con el cursor). Doble clic: 0"));
            adjust.onValueChange = [this] { main.castDelayAdjust = adjust.getValue(); };
            alsoHere.setToggleState (cast::alsoLocal(), juce::dontSendNotification);
            alsoHere.onClick = [this] { cast::setAlsoLocal (alsoHere.getToggleState()); };
            tvLabel.setText (txt ("Tele:"), juce::dontSendNotification);
            tvs.setTextWhenNothingSelected (txt ("(buscando...)"));
            search.onClick = [this] { startSearch(); };
            play.onClick = [this] { playOnChosen(); };
            stopTv.onClick = [this] { stopChosen(); };
            stopButton.onClick = [this]
            {
                cast::stopCasting();
                cast::stop();
                note.clear();
                refresh();
            };
            // Por si un Chromecast no sale en la lista (otra red, un router que no deja buscar): lo de antes
            openPage.setTooltip (txt ("Si tu Chromecast no sale en la lista: se abre una página en Chrome o Edge y allí se elige con su icono de Cast"));
            openPage.onClick = [this]
            {
                if (! ensureRunning()) return;
                juce::URL (cast::pageUrl()).launchInDefaultBrowser();
            };
            for (auto* c : std::initializer_list<juce::Component*> { &intro, &status, &tvLabel, &tvs, &search, &play, &stopTv, &stopButton,
                                                                     &alsoHere, &delayLabel, &adjust, &openPage })
                addAndMakeVisible (c);
            setSize (620, 400);
            startTimerHz (4);
            startSearch(); // al abrir, ya busca
            refresh();
        }

        bool ensureRunning()
        {
            juce::String error;
            if (cast::start (error))
            {
                cast::setTitle (main.project.file.existsAsFile() ? main.project.file.getFileNameWithoutExtension() : juce::String ("MIDI Score Recording Session"));
                return true;
            }
            note = error;
            refresh();
            return false;
        }

        /** De las direcciones de este PC, la de la misma red que la tele (si no, la primera). */
        static juce::String addressFacing (const juce::String& tv)
        {
            const auto all = cast::addresses();
            const auto prefix = tv.upToLastOccurrenceOf (".", true, false);
            for (auto& a : all)
                if (prefix.isNotEmpty() && a.startsWith (prefix)) return a;
            return all.isEmpty() ? juce::String() : all[0];
        }

        void playOnChosen()
        {
            const int i = tvs.getSelectedItemIndex();
            if (i < 0 || ! ensureRunning()) return;
            if (i < (int) chromecasts.size())
            {
                const auto& c = chromecasts[(size_t) i];
                cast::castTo (c, cast::streamUrl (addressFacing (c.host)), main.project.file.existsAsFile()
                                  ? main.project.file.getFileNameWithoutExtension() : juce::String ("MIDI Score Recording Session"));
                note.clear();
            }
            else if (const int d = i - (int) chromecasts.size(); d < (int) found.size())
            {
                askTv (found[(size_t) d], true);
            }
            refresh();
        }

        /** A una tele DLNA: la respuesta llega por la red (y puede no llegar), así que se espera en otro hilo. */
        void askTv (const cast::Renderer& tv, bool start)
        {
            note = (start ? txt ("Mandando a ") : txt ("Parando ")) + tv.name + "...";
            juce::Thread::launch ([safe = juce::Component::SafePointer<CastPanel> (this), tv, start]
            {
                juce::String error;
                const bool ok = start ? cast::playOn (tv, error) : cast::stopOn (tv, error);
                juce::MessageManager::callAsync ([safe, ok, start, error, name = tv.name]
                {
                    if (safe == nullptr) return;
                    safe->note = ! ok ? error : start ? txt ("Mandado a ") + name + "." : txt ("Parado.");
                    safe->refresh();
                });
            });
        }

        void stopChosen()
        {
            const int i = tvs.getSelectedItemIndex();
            if (i < 0) return;
            if (i < (int) chromecasts.size())
                cast::stopCasting();
            else if (const int d = i - (int) chromecasts.size(); d < (int) found.size())
            {
                askTv (found[(size_t) d], false);
            }
            refresh();
        }

        void startSearch()
        {
            if (searching.exchange (true)) return;
            note = txt ("Buscando teles en la wifi...");
            refresh();
            juce::Component::SafePointer<CastPanel> safe (this);
            juce::Thread::launch ([safe]
            {
                // Los dos a la vez (Chromecast por mDNS, DLNA por SSDP): unos 3 segundos
                auto casts = std::make_shared<std::vector<cast::Chromecast>>();
                auto dlna = std::make_shared<std::vector<cast::Renderer>>();
                auto castsDone = std::make_shared<juce::WaitableEvent>();
                auto castsFound = std::make_shared<std::vector<cast::Chromecast>>();
                juce::Thread::launch ([castsFound, castsDone] { *castsFound = cast::findChromecasts (3000); castsDone->signal(); });
                *dlna = cast::findRenderers (3000);
                if (castsDone->wait (6000)) *casts = *castsFound;
                juce::MessageManager::callAsync ([safe, casts, dlna]
                {
                    if (safe == nullptr) return;
                    safe->chromecasts = *casts;
                    safe->found = *dlna;
                    safe->tvs.clear (juce::dontSendNotification);
                    int id = 1;
                    for (auto& c : safe->chromecasts)
                        safe->tvs.addItem (c.name + "  (" + (c.model.isNotEmpty() ? c.model : juce::String ("Chromecast")) + ")", id++);
                    for (auto& r : safe->found)
                        safe->tvs.addItem (r.name + txt ("  (DLNA, ") + r.host + ")", id++);
                    // Si ya se estaba mandando a uno, ese; si no, el primero
                    int pick = 0;
                    const auto now = cast::castingTo();
                    for (size_t i = 0; i < safe->chromecasts.size(); ++i)
                        if (now.isNotEmpty() && safe->chromecasts[i].name == now) pick = (int) i;
                    if (id > 1) safe->tvs.setSelectedItemIndex (pick, juce::dontSendNotification);
                    safe->tvs.setTextWhenNothingSelected (txt ("(ninguna)"));
                    safe->note = id == 1 ? txt ("No se ha encontrado ninguna tele (tiene que estar encendida y en la misma wifi). "
                                                "Si es un Chromecast, prueba «Con el navegador...».")
                                         : juce::String();
                    safe->searching = false;
                    safe->refresh();
                });
            });
        }

        void refresh()
        {
            juce::String s;
            const auto chromecastNow = cast::castStatus();
            if (! cast::isRunning())
                s = txt ("Sin enviar.");
            else if (chromecastNow.isNotEmpty() && cast::castingTo().isNotEmpty())
            {
                s = chromecastNow;
                const double d = cast::measuredDelay();
                if (cast::castPlaying() && d >= 0.0) s << txt (" Retraso medido: ") << juce::String (d, 1) << " s.";
            }
            else
            {
                const int n = cast::listeners();
                const double d = cast::measuredDelay();
                s = n == 0 ? txt ("Listo: nadie escucha aún.")
                           : txt ("La tele escucha") + (n > 1 ? " (" + juce::String (n) + ")" : juce::String()) + ". "
                               + (d >= 0.0 ? txt ("Retraso medido: ") + juce::String (d, 1) + " s." : txt ("Retraso: sin medir."));
                if (chromecastNow.isNotEmpty() && note.isEmpty()) s << "\n" << chromecastNow; // (un error del Chromecast)
            }
            if (note.isNotEmpty()) s << "\n" << note;
            status.setText (s, juce::dontSendNotification);
            stopButton.setEnabled (cast::isRunning());
            const bool any = tvs.getNumItems() > 0;
            play.setEnabled (any && ! searching.load());
            stopTv.setEnabled (any);
            search.setEnabled (! searching.load());
        }
        void timerCallback() override { refresh(); }

        void resized() override
        {
            auto r = getLocalBounds().reduced (12);
            intro.setBounds (r.removeFromTop (96));
            r.removeFromTop (6);
            auto line = r.removeFromTop (30);
            tvLabel.setBounds (line.removeFromLeft (44));
            tvs.setBounds (line.removeFromLeft (300).reduced (0, 3));
            line.removeFromLeft (8);
            search.setBounds (line.removeFromLeft (70).reduced (0, 2));
            line.removeFromLeft (4);
            play.setBounds (line.removeFromLeft (76).reduced (0, 2));
            line.removeFromLeft (4);
            stopTv.setBounds (line.removeFromLeft (64).reduced (0, 2));
            r.removeFromTop (10);
            alsoHere.setBounds (r.removeFromTop (26));
            line = r.removeFromTop (30);
            delayLabel.setBounds (line.removeFromLeft (170));
            adjust.setBounds (line.reduced (0, 4));
            auto bottom = r.removeFromBottom (30);
            stopButton.setBounds (bottom.removeFromRight (150).reduced (0, 2));
            openPage.setBounds (bottom.removeFromLeft (170).reduced (0, 2));
            r.removeFromTop (8);
            status.setBounds (r.withTrimmedBottom (6));
        }
    };

    juce::DialogWindow::LaunchOptions options;
    options.content.setOwned (new CastPanel (*this));
    options.dialogTitle = txt ("El sonido, a la tele (Chromecast, DLNA)");
    options.dialogBackgroundColour = style::windowBackground();
    options.escapeKeyTriggersCloseButton = true;
    options.useNativeTitleBar = false;
    options.resizable = true;
    style::launchDialog (options);
   #endif
}

void MainComponent::showHelp()
{
    auto* text = new juce::TextEditor();
    text->setMultiLine (true);
    text->setReadOnly (true);
    text->setFont (juce::FontOptions (juce::Font::getDefaultMonospacedFontName(), 14.0f, juce::Font::plain));
    text->setText (txt (helpText()));
    text->setSize (760, 660);

    juce::DialogWindow::LaunchOptions options;
    options.content.setOwned (text);
    options.dialogTitle = "Atajos de teclado";
    options.dialogBackgroundColour = juce::Colours::white;
    options.escapeKeyTriggersCloseButton = true;
    options.useNativeTitleBar = false; // barra propia, con el tema (como las paletas)
    options.resizable = true;
    style::launchDialog (options);
}

void MainComponent::showError (const juce::String& title, const juce::String& message)
{
    juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, title, message);
}

//==============================================================================
juce::StringArray MainComponent::getMenuBarNames()
{
    return { "Archivo", txt ("Edición"), "Pista", txt ("Música"), "Reproducir", "Ver", txt ("Configuración"), "Ayuda" };
}

juce::PopupMenu MainComponent::getMenuForIndex (int index, const juce::String&)
{
    juce::PopupMenu m;
    const bool modern = project.options.modernClipboardKeys;
    juce::PopupMenu* target = &m; // donde van las entradas (el menú o un submenú)
    auto item = [&target, this] (int id, const char* text, const char* /*shortcut*/ = "", bool enabled = true, bool ticked = false)
    {
        juce::PopupMenu::Item it (txt (text));
        it.itemID = id;
        it.shortcutKeyDescription = shortcuts.textForCommand (id); // los atajos personalizados
        it.isEnabled = enabled;
        it.isTicked = ticked;
        target->addItem (it);
    };
    // En la versión web, lo que el navegador no permite se ve en gris y dice por qué
    [[maybe_unused]] auto notInBrowser = [&target] (const char* text, const char* why = "no disponible en la versión web")
    {
        juce::PopupMenu::Item it (txt (text) + "  (" + txt (why) + ")");
        it.isEnabled = false;
        target->addItem (it);
    };
    // Un submenú: lo que se añade dentro de fill va a él
    auto submenu = [&target, &m] (const char* name, const std::function<void()>& fill)
    {
        juce::PopupMenu sub;
        target = &sub;
        fill();
        target = &m;
        m.addSubMenu (txt (name), sub);
    };
    const auto& o = project.options;
    const bool hasSelection = ! project.selection.empty() || project.measures.active();

    switch (index)
    {
        case 0: // Archivo
            item (cmdNew, "Nuevo", "Ctrl+N");
            item (cmdOpen, "Abrir...", "Ctrl+O");
            {
                // Las últimas obras abiertas o guardadas en este equipo (las que siguen en su sitio)
                juce::PopupMenu recent;
                const auto files = recentFiles();
                for (int i = 0; i < files.size(); ++i)
                {
                   #if JUCE_WASM
                    juce::PopupMenu::Item it (juce::String (i + 1) + "  " + files[i].getFileName()); // (dentro del navegador no hay carpetas que decir)
                   #else
                    juce::PopupMenu::Item it (juce::String (i + 1) + "  " + files[i].getFileName() + "   (" + files[i].getParentDirectory().getFileName() + ")");
                   #endif
                    it.itemID = recentMenuBase + i;
                    recent.addItem (it);
                }
                if (! files.isEmpty())
                {
                    recent.addSeparator();
                    juce::PopupMenu::Item clear (txt ("Vaciar la lista"));
                    clear.itemID = recentMenuClear;
                    recent.addItem (clear);
                }
                m.addSubMenu (txt ("Abrir reciente"), recent, ! files.isEmpty());
            }
            {
                const bool mine = cloudWork.path.isNotEmpty() && cloudWork.owner == cloudWorkMe;
                item (cmdSave, mine ? "Guardar (también en tu nube)" : "Guardar", "Ctrl+S");
                item (cmdSaveAs, "Guardar como...");
                item (cmdKeepRendered, "Guardar con su sonido grabado (suena igual en cualquier equipo)", "", true, project.song.keepRendered);
                submenu ("Sonidos dentro del archivo", [&]
                {
                    // (sin decidir es como «Ninguno»: no van)
                    item (cmdCarryNone, "Ninguno", "", true, project.song.carrySounds <= 0);
                    item (cmdCarryUsed, "Solo los instrumentos que usa (del SF2, y del OPL si están cambiados)", "", true, project.song.carrySounds == 1);
                    item (cmdCarryWhole, "Los SF2 enteros", "", true, project.song.carrySounds == 2);
                    target->addSeparator();
                    juce::PopupMenu::Item always (txt ("Las muestras y los sonidos FM van siempre"));
                    always.isEnabled = false;
                    target->addItem (always);
                });
                item (cmdSoundFromRecording, "Su sonido: una grabación de la obra (MP3 de MuseScore, de un intérprete...)...");
                m.addSeparator();
                // Nube / Social: lo tuyo en la nube y lo que es con los demás, cada cosa con su entrada
                juce::PopupMenu cloud;
                target = &cloud;
                item (cmdLibraryOpen, "Explorar obras publicadas (las tuyas y las de otros)...");
                item (cmdLibrarySave, "Publicar esta obra...");
                target->addSeparator();
                item (cmdLiveShare, "Emitir en directo (quien mire ve y oye el programa)", "", true, live.isSharing());
                item (cmdLiveUsers, "Ver en directo a otros...");
                target->addSeparator();
                item (cmdCopyWorkLink, "Copiar enlace para escuchar esta obra", "", cloudWork.path.isNotEmpty());
                target->addSeparator();
                item (cmdCloudAccount, "Mi cuenta...");
               #if ! JUCE_WASM
                item (cmdWorksCache, "Obras ya bajadas: espacio en este equipo...");
               #endif
                target = &m;
                m.addSubMenu (txt ("Nube / Social"), cloud, true, std::make_unique<juce::DrawableImage> (style::socialIconImage (32)));
            }
            m.addSeparator();
            item (cmdBackups, "Copias de seguridad...");
            submenu ("Importar", [&]
            {
                item (cmdImportMidi, "MIDI...");
               #if JUCE_WASM
                notInBrowser ("Partitura desde foto o PDF (con Audiveris)", "solo en el programa de escritorio");
               #else
                item (cmdImportScoreImage, "Partitura desde foto o PDF (con Audiveris)...");
               #endif
                item (cmdTranscribePiano, "Grabación de piano (audio a partitura)...");
            });
            submenu ("Exportar", [&]
            {
                item (cmdExportMidi, "MIDI...");
                item (cmdExportAudio, "Audio...");
                item (cmdExportRendered, "Su sonido grabado (MP3)...", "", project.song.rendered != nullptr && renderValidNow);
                item (cmdExportPdf, "Partitura en PDF...");
            });
            item (cmdPrint, "Imprimir...");
           #if JUCE_WASM
            m.addSeparator();
            notInBrowser ("Salir", "en el navegador se sale cerrando la pestaña");
           #else
            m.addSeparator();
            item (cmdQuit, "Salir", modern ? "Alt+F4" : "Ctrl+X");
           #endif
            break;
        case 1: // Edición
            item (cmdUndo, "Deshacer", "Ctrl+Z", project.canUndo());
            item (cmdRedo, "Rehacer", "Ctrl+Y", project.canRedo());
            m.addSeparator();
            item (cmdSelectAll, "Seleccionar todo", "Ctrl+A");
            item (cmdSelectMeasures, "Seleccionar compases...");
            item (cmdSelectTracks, "Seleccionar pistas...");
            {
                bool any = false;
                for (auto& t : project.song.tracks)
                    for (auto& n : t.notes)
                        any = any || n.unsure;
                if (any)
                    submenu ("Notas de duración dudosa (del MIDI importado)", [&]
                    {
                        item (cmdReviewUnsure, "Revisarlas (escucharlas una a una)...");
                        item (cmdSelectUnsure, "Seleccionarlas");
                    });
            }
            m.addSeparator();
            item (cmdCut, "Cortar", modern ? "Ctrl+X" : "Mayús+Supr", hasSelection);
            item (cmdCopy, "Copiar", modern ? "Ctrl+C" : "Ctrl+Insert", hasSelection);
            item (cmdPaste, "Pegar", modern ? "Ctrl+V" : "Mayús+Insert");
            item (cmdDelete, "Borrar", "Supr", hasSelection);
            break;
        case 5: // Ver: lo que cambia lo que se ve
           #if JUCE_WASM
            if (EM_ASM_INT ({ return Module.mscIsPhone && Module.mscIsPhone() ? 1 : 0; }) != 0)
            {
                juce::PopupMenu::Item it (txt ("Disposición de móvil (si no, como en el PC)"));
                it.itemID = phoneMenuItem;
                it.isTicked = phone;
                m.addItem (it);
                m.addSeparator();
            }
           #endif
            item (cmdViewScore, "Partitura", "Ctrl+1", true, showScore && ! pianoRollView);
            item (cmdViewPianoRoll, "Piano roll (en el sitio de la partitura)", "Ctrl+4", true, showScore && pianoRollView);
            item (cmdViewMixer, "Mezclador", "Ctrl+2", true, showMixer);
            item (cmdViewMidiList, "Lista MIDI", "Ctrl+3", true, showMidiList);
            item (cmdFloatingPalette, "Paleta flotante (si no, acoplada a la izquierda)", "", true, paletteWindow != nullptr);
            item (cmdShowStepEntry, "Parámetros de entrada por pasos", "", true, o.showStepEntry);
            m.addSeparator();
            item (cmdFollowNotes, "Seguir las notas en la partitura", "", true, o.followNotes);
            item (cmdShowMeters, "Vúmetros", "", true, o.showMeters);
            item (cmdShowAgogics, "Indicaciones del tempo tocado (rit., a tempo, calderones)", "", true, o.showAgogics);
            m.addSeparator();
            item (cmdFullScreen, "Pantalla completa", "F11");
            item (cmdCompactToolbar, "Barra de botones encogida (solo iconos)", "", true, toolbarCompact);
            item (cmdCompactMixer, "Mezclador encogido", "", true, mixerCompact);
            item (cmdTouchAid, "Pantalla táctil: puntero o lupa para el dedo...", "", true, canvas.touchAid.mode != TouchAid::Off);
            m.addSeparator();
            item (cmdThemes, "Temas (colores, forma, texturas y fondo)...");
            break;
        case 4: // Reproducir: lo que se usa al tocar, al grabar y al escuchar
            item (cmdLoopPlay, "En bucle (en la regla: Ctrl+clic = principio, Alt+clic = final)", "", project.song.hasLoop(), loopPlaying && engine.isPlaying());
            item (cmdLoopClear, "Quitar el bucle", "Ctrl+doble clic en la regla", project.song.loopStart >= 0);
            m.addSeparator();
            item (cmdMetronome, "Metrónomo", "Ctrl+M", true, o.metronome);
            item (cmdMetronomeSettings, "Metrónomo: cuándo, sonido y volumen...");
            item (cmdLeadIn, "Compás de entrada al grabar", "", true, o.leadIn);
            m.addSeparator();
            item (cmdInputSettings, "Teclados MIDI: transposición y cuantizar al grabar...", "", true, o.recordQuantize != 0);
            item (cmdKeyboardMode, "Teclado del ordenador como piano", "F12", true, project.pianoMode);
            item (cmdSplitInput, "Dividir la entrada en el Do central", "Ctrl+B", true, o.splitAtMiddleC);
            item (cmdMidiThru, "MIDI Thru", "", true, o.midiThru);
            m.addSeparator();
            item (cmdMetricAccents, "Acentos del compás (tiempo fuerte, semifuerte, débil)...", "", true, o.metricMode != 0);
            item (cmdDynamicsBlend, "Dinámicas y fuerza de las notas (de esta obra)...");
            item (cmdPlayingRead, "Lectura de lo tocado: dinámicas leídas de un MIDI (de esta obra)...");
            m.addSeparator();
            if (project.song.rendered != nullptr)
                item (cmdListenLock, "Modo escucha (candado cerrado: suena lo grabado)", "", true, listeningMode);
            item (cmdCastToTv, "El sonido, a la tele (Chromecast, DLNA)...", "", true, cast::isRunning());
            m.addSeparator();
            item (cmdConfigPlay, "Desde dónde se reproduce y más ajustes...");
            break;
        case 2: // Pista
            item (cmdTrackInsert, "Insertar nueva...", "Ctrl+I");
            item (cmdTrackDelete, "Borrar...", "Ctrl+D", project.song.tracks.size() > 1);
            item (cmdTrackMove, "Mover...", "", project.song.tracks.size() > 1);
            item (cmdTrackCopy, "Copiar...");
            {
                auto others = joinMenu (project.currentTrack);
                if (others.getNumItems() > 0) others.addSeparator();
                others.addItem (cmdTrackCombine, txt ("Elegir las dos..."));
                m.addSubMenu (txt ("Unir a esta pista"), others, project.song.tracks.size() > 1);
            }
            item (cmdTrackSplit, "Dividir por altura...");
            item (cmdPercussionSplit, "Separar la percusión: una pista por instrumento", "", canSplitPercussion (project.currentTrack));
            m.addSeparator();
            item (cmdOpenEditor, "Ventana de su instrumento");
            item (cmdTrackSettings, "Ajustes de la pista (nombre, instrumento, teclados, interpretación...)...");
            break;
        case 3: // Música
            item (cmdInsertMeasure, "Insertar compás...");
            item (cmdDeleteMeasure, "Borrar compás...");
            m.addSeparator();
            item (cmdClef, "Clave...", modern ? "Ctrl+Mayús+C" : "Ctrl+C");
            item (cmdAutoOctaveClefs, "Claves 8va / 8vb automáticas (pasajes muy agudos o graves)");
            item (cmdTimeSignature, "Compás...", "Ctrl+G");
            item (cmdKeySignature, "Armadura...", "Ctrl+K");
            item (cmdTempo, "Tempo...", "Ctrl+E");
           #if ! JUCE_MAC
            item (cmdTempoFromRecording, "Tempo de una grabación (rubato)...");
           #endif
            m.addSeparator();
            item (cmdScaleVelocity, "Escalar velocidad...", modern ? "Ctrl+Mayús+V" : "Ctrl+V");
            item (cmdTranspose, "Transportar...", "Ctrl+T");
            item (cmdQuantize, "Cuantizar...", "Ctrl+Q");
            m.addSeparator();
            item (cmdArticulation, "Articulación (staccato, portato, tenuto, acento...)...");
            item (cmdSlur, "Ligadura de expresión (legato) sobre la selección", "Mayús+L");
            item (cmdGliss, "Glissando hasta la nota siguiente", "Ctrl+Mayús+G");
            m.addSeparator();
            item (cmdLyrics, "Escribir letra (Espacio o - = nota siguiente, Intro = terminar)", "Ctrl+L");
            item (cmdFullLyrics, "Poner letra completa (separa las sílabas)...", "Ctrl+Mayús+L");
            item (cmdLyricFont, "Fuente de la letra...");
            break;
        case 6: // Configuración: un índice del panel, cada línea por su sección
            item (cmdOptions, "Ratón...");
            item (cmdTouchAid, "Pantalla táctil...", "", true, canvas.touchAid.mode != TouchAid::Off);
            item (cmdConfigPlay, "Reproducción...");
            item (cmdConfigEdit, "Edición...");
            m.addSeparator();
            item (cmdConfigMidi, "MIDI...");
            item (cmdAudioSettings, "Audio y dispositivos (y teclados MIDI)...");
           #if JUCE_WASM
            notInBrowser ("Plugins VST3...");
           #else
            item (cmdScanPlugins, "Plugins VST3...");
           #endif
            item (cmdGmMap, "Sonidos General MIDI (mapa completo, SoundFont .sf2)...");
            m.addSeparator();
            item (cmdShortcuts, "Atajos de teclado y rueda del ratón...");
            item (cmdConfigLook, "Aspecto (tema por defecto, tamaños, iconos)...");
            item (cmdSettingsSync, "Mis equipos: ajustes iguales en todos...");
            item (cmdConfigComputer, "Este equipo (al abrir el programa, tipos de archivo...)...");
            break;
        case 7: // Ayuda
            item (cmdHelp, "Atajos de teclado", "F1");
            item (cmdReference, "Equivalencias con Midisoft");
            m.addSeparator();
           #if JUCE_WASM
            notInBrowser ("Buscar actualizaciones...", "la versión web es siempre la última: recarga la página");
           #else
            item (cmdUpdates, "Buscar actualizaciones...");
            // El registro, solo si se ha destapado (Acerca de › Ctrl+Alt+Mayús+F12, con o sin la tecla Windows)
            if (settings.getUserSettings()->getBoolValue ("registroVisible", false))
                item (cmdShowLog, "Registro (para encontrar fallos)...");
           #endif
            m.addSeparator();
            item (cmdKofi, "Invítame a un café en Ko-fi");
            item (cmdAbout, "Acerca de MIDI Score Recording Session");
           #if ! JUCE_WASM // el navegador no la dice
            {
                juce::PopupMenu::Item mem (txt ("Memoria del sistema: ") + juce::String (juce::SystemStats::getMemorySizeInMegabytes()) + " MB");
                mem.itemID = cmdMemory;
                mem.isEnabled = false;
                m.addItem (mem);
            }
           #endif
            break;
        default:
            break;
    }
    return m;
}

void MainComponent::menuItemSelected (int itemId, int)
{
    // Archivo › Abrir reciente: sus entradas no son órdenes con atajo
    if (itemId == recentMenuClear)
    {
        settings.getUserSettings()->setValue ("obrasRecientes", juce::String());
        menuItemsChanged();
        return;
    }
    if (itemId == phoneMenuItem)
    {
        settings.getUserSettings()->setValue ("disposicionMovil", ! phone);
        setPhone (wantsPhone());
        return;
    }
    if (itemId >= recentMenuBase && itemId < recentMenuBase + maxRecent)
    {
        const auto files = recentFiles();
        if (itemId - recentMenuBase < files.size())
            openRecent (files[itemId - recentMenuBase]);
        return;
    }
    invoke (itemId);
}

void MainComponent::invoke (int command)
{
    // En el registro, la orden (si la ventana se queda colgada, se sabe con qué)
    applog::doing ("Orden " + juce::String (command));
    auto& o = project.options;
    auto toggle = [this] (bool& flag) { flag = ! flag; saveOptions(); applyOptions(); projectChanged(); };
    auto setPlayFrom = [this, &o] (PlayFrom mode) { o.playFrom = mode; saveOptions(); projectChanged(); };

    switch (command)
    {
        case cmdNew:          newProject(); break;
        case cmdOpen:
        case cmdImportMidi:   openDialog(); break;
        case cmdSave:         save(); break;
        case cmdSaveAs:       saveAs(); break;
        case cmdLibraryOpen:  showLibrary (false, 1); break; // las tuyas primero (arriba de la lista)
        case cmdLibraryMine:  showLibrary (false, 1); break;
        case cmdCloudAccount: showCloudAccount(); break;
        case cmdWorksCache: showWorksCacheSettings(); break;
        case cmdKeepRendered:
            project.song.keepRendered = ! project.song.keepRendered;
            project.dirty = true;
            project.notifyChanged (false);
            if (project.song.keepRendered)
            {
                statusNotice = txt ("Al guardar, se graba también su sonido (con tus instrumentos): sonará igual en cualquier equipo");
                statusNoticeUntil = juce::Time::getMillisecondCounter() + 8000;
                updateStatus();
            }
            break;
        case cmdCarryNone:  setCarrySounds (0); break;
        case cmdCarryUsed:  setCarrySounds (1); break;
        case cmdCarryWhole: setCarrySounds (2); break;
        case cmdExportRendered: exportRenderedMp3(); break;
        case cmdSoundFromRecording: soundFromRecording(); break;
        case cmdListenLock: toggleListenLock(); break;
        case cmdCopyWorkLink:
            if (cloudWork.path.isNotEmpty())
            {
                juce::SystemClipboard::copyTextToClipboard (library::shareLink (cloudWork));
                statusNotice = txt ("Enlace copiado: quien lo abra escucha la obra en la web, sin instalar nada");
                statusNoticeUntil = juce::Time::getMillisecondCounter() + 7000;
                updateStatus();
            }
            break;
        case cmdLibrarySave:  showLibrary (true); break;
        case cmdLiveUsers:    showLiveWindow(); break;
        case cmdLiveShare:    setLiveSharing (! live.isSharing()); break;
        case cmdTouchAid:     showConfig ("tactil"); break;
        case cmdImportScoreImage: importScoreImage(); break;
        case cmdSoundOnAim:
            canvas.soundOnAim = ! canvas.soundOnAim;
            settings.getUserSettings()->setValue ("sonarAlApuntar", canvas.soundOnAim);
            break;
        case cmdExportMidi:   exportMidiDialog(); break;
        case cmdTempoFromRecording:
            // La obra ya está escrita: de una grabación, solo cómo se toca en el tiempo (el rubato)
            transcribe::startForTempo (this, settings, stateFile ("x").getParentDirectory(),
                [safe = juce::Component::SafePointer<MainComponent> (this)] (const std::vector<transkun::Note>& notes, const juce::File& audio) -> juce::String
                {
                    if (safe == nullptr) return {};
                    tempofit::Result r;
                    juce::String error;
                    if (! tempofit::fit (safe->project.song, notes, r, error))
                        return txt ("No se pudo: ") + error;
                    safe->project.checkpoint();
                    tempofit::apply (safe->project.song, r);
                    safe->project.notifyChanged();
                    safe->engine.setTempoScale (safe->project.song.playbackScale);
                    safe->transport.setTempoScale (safe->project.song.playbackScale);
                    applog::write ("Tempo de una grabación: " + juce::String (r.anchors) + " de " + juce::String (r.scoreEvents) + " acordes");
                    safe->statusNotice = txt ("Tempo de «") + audio.getFileNameWithoutExtension() + txt ("»: ")
                                       + juce::String ((int) r.changes.size()) + txt (" cambios (")
                                       + juce::String (juce::roundToInt (100.0 * r.anchors / juce::jmax (1, r.scoreEvents)))
                                       + txt (" % de los acordes emparejados). Cada nota cae donde en la grabación (con un tempo fijo se iría ")
                                       + juce::String (r.fixedError, 1) + txt (" s de media). Deshacer lo quita");
                    safe->statusNoticeUntil = juce::Time::getMillisecondCounter() + 15000;
                    safe->updateStatus();
                    return juce::String (r.anchors) + txt (" de ") + juce::String (r.scoreEvents) + txt (" acordes de la partitura emparejados con la grabación; ")
                         + juce::String ((int) r.changes.size()) + txt (" cambios de tempo (no se ven en la partitura: suenan).\n")
                         + txt ("Ahora cada nota cae donde la tocó el intérprete. Con un tempo fijo se habría ido ")
                         + juce::String (r.fixedError, 1) + txt (" s de media.\nSi no te gusta: Edición › Deshacer.");
                });
            break;
        case cmdTranscribePiano:
            transcribe::start (this, settings, stateFile ("x").getParentDirectory(),
                               juce::String (project.song.timeSigNum) + "/" + juce::String (project.song.timeSigDen),
                               [safe = juce::Component::SafePointer<MainComponent> (this)] (const juce::File& midi)
                               {
                                   if (safe != nullptr)
                                       safe->maybeSave ([safe, midi] { if (safe != nullptr) safe->openFile (midi); });
                               });
            break;
        case cmdExportAudio:  exportAudioDialog(); break;
        case cmdPrint:        printDialog (true); break;
        case cmdExportPdf:    printDialog (false); break;
        case cmdFileAssociations: showConfig ("equipo"); break;
        case cmdGmMap:        showConfig ("sonidos"); break;
        case cmdQuit:         juce::JUCEApplication::getInstance()->systemRequestedQuit(); break;

        case cmdUndo:         project.undo(); break;
        case cmdRedo:         project.redo(); break;
        case cmdSelectAll:
            project.clearSelection();
            project.selectMeasures (0, project.song.numMeasures() - 1, false);
            break;
        case cmdReviewUnsure: showUnsureReview(); break;
        case cmdSelectUnsure:
            project.clearSelection();
            for (auto& t : project.song.tracks)
                for (auto& n : t.notes)
                    if (n.unsure)
                        project.selection.insert (n.id);
            project.notifyChanged (false);
            break;
        case cmdSelectMeasures: dialogSelectMeasures(); break;
        case cmdSelectTracks:   dialogSelectTracks(); break;
        case cmdCut:          project.cutSelection(); break;
        case cmdCopy:         project.copySelection(); break;
        case cmdPaste:        pasteChecked(); break;
        case cmdBrowserText:
           #if JUCE_WASM
            juce::BrowserGlyphs::setEnabled (! juce::BrowserGlyphs::isEnabled());
            settings.getUserSettings()->setValue ("letrasNavegador", juce::BrowserGlyphs::isEnabled());
            for (int i = juce::Desktop::getInstance().getNumComponents(); --i >= 0;)
                if (auto* c = juce::Desktop::getInstance().getComponent (i))
                    c->repaint();
           #endif
            break;
        case cmdPasteAsk:     settings.getUserSettings()->setValue ("pegarSobreNotas", 0); break;
        case cmdPasteOver:    settings.getUserSettings()->setValue ("pegarSobreNotas", 1); break;
        case cmdPasteNew:     settings.getUserSettings()->setValue ("pegarSobreNotas", 2); break;
        case cmdTrackCloseAsk:     settings.getUserSettings()->setValue ("pistaSinAplicar", 0); break;
        case cmdTrackCloseApply:   settings.getUserSettings()->setValue ("pistaSinAplicar", 1); break;
        case cmdTrackCloseDiscard: settings.getUserSettings()->setValue ("pistaSinAplicar", 2); break;
        case cmdDelete:       if (project.measures.active()) project.cutMeasures(); else project.deleteSelection(); break;

        case cmdAutoRewind:   setPlayFrom (o.playFrom == PlayFrom::LastStart ? PlayFrom::Resume : PlayFrom::LastStart); break;
        case cmdPlayResume:   setPlayFrom (PlayFrom::Resume); break;
        case cmdPlaySongStart: setPlayFrom (PlayFrom::SongStart); break;
        case cmdLoopPlay:     toggleLoopPlayback(); break;
        case cmdLoopClear:
            project.song.loopStart = project.song.loopEnd = -1;
            project.notifyChanged();
            if (loopPlaying) stopPlayback();
            ruler.repaint();
            break;
        case cmdPlayFollowsEdit: toggle (o.playFollowsEdit); break;
        case cmdModernKeys: toggle (o.modernClipboardKeys); applyClipboardDefaults (true); break;
        case cmdMetronome:    toggle (o.metronome); break;
        case cmdMetronomeSettings: showMetronomeSettings(); break;
        case cmdInputSettings: showInputSettings(); break;
        case cmdMetricAccents: showMetricAccentsSettings(); break;
        case cmdDynamicsBlend: showDynamicsBlend(); break;
        case cmdSplitInput:   toggle (o.splitAtMiddleC); break;
        case cmdShowStepEntry: toggle (o.showStepEntry); break;
        case cmdMidiThru:     toggle (o.midiThru); break;
        case cmdOwnChannel1:  toggle (o.ownInstrumentOnChannel1); engine.midiReset(); break;
        case cmdLeadIn:       toggle (o.leadIn); break;
        case cmdFollowNotes:  toggle (o.followNotes); break;
        case cmdShowMeters:   toggle (o.showMeters); break;
        case cmdShowAgogics:  toggle (o.showAgogics); canvas.repaint(); break;
        case cmdAgogicTempoAlways: o.agogicTempo = 2; saveOptions(); canvas.repaint(); break;
        case cmdAgogicTempoHover:  o.agogicTempo = 1; saveOptions(); canvas.repaint(); break;
        case cmdAgogicTempoNever:  o.agogicTempo = 0; saveOptions(); canvas.repaint(); break;
        case cmdDefaultSizes:
            // Los tres a su tamaño de partida (las proporciones de Midisoft); se guarda como cualquier tamaño
            toolbarZoom = DefaultSizes::toolbar;
            mixerZoom = DefaultSizes::mixer;
            paletteZoom = DefaultSizes::palette;
            fitPaletteWindow();
            paletteHolder.resized();
            saveOptions();
            resized();
            if (themeEditor != nullptr) { themeEditor->refreshZooms(); themeEditor->zoomChangedOutside(); }
            break;
        case cmdRelief:
            // El relieve es del tema: se cambia en el tema actual
            theme.relief = ! theme.relief;
            applyTheme();
            themeSaveDue = juce::Time::getMillisecondCounter() + 800;
            break;
        case cmdGpuDrawing:
            settings.getUserSettings()->setValue ("dibujoTarjeta", ! settings.getUserSettings()->getBoolValue ("dibujoTarjeta", true));
            applyRenderingEngine();
            menuItemsChanged();
            break;
        case cmdKeyboardMode: project.pianoMode = ! project.pianoMode; project.notifyChanged (false); break;
        case cmdFloatingPalette: setPaletteFloating (paletteWindow == nullptr); break;
        case cmdOptions: showConfig ("raton"); break;
        case cmdConfigPlay: showConfig ("reproduccion"); break;
        case cmdConfigEdit: showConfig ("edicion"); break;
        case cmdConfigMidi: showConfig ("midi"); break;
        case cmdConfigLook: showConfig ("aspecto"); break;
        case cmdConfigComputer: showConfig ("equipo"); break;
        case cmdBackups: showBackups(); break;
        case cmdPaletteFigures:
            project.options.paletteFiguresAlways = ! project.options.paletteFiguresAlways;
            palette.setFiguresAlways (project.options.paletteFiguresAlways);
            saveOptions();
            break;
        case cmdShortcuts:    showConfig ("atajos"); break;
        case cmdSettingsSync: showConfig ("sincronizar"); break;
        case cmdThemes:       showThemeEditor(); break;
        case cmdPlayingRead: showPlayingRead(); break;
        case cmdDrumsApart:
            settings.getUserSettings()->setValue ("drumsApart", ! settings.getUserSettings()->getBoolValue ("drumsApart", true));
            applyOptions();
            menuItemsChanged();
            break;
        case cmdMidiImportPort:
            settings.getUserSettings()->setValue ("midiImportOnPort", ! settings.getUserSettings()->getBoolValue ("midiImportOnPort", false));
            menuItemsChanged();
            break;
        case cmdSongLayout:
            settings.getUserSettings()->setValue ("useSongLayout", ! usesSongLayout());
            menuItemsChanged();
            break;
        case cmdSongTheme:
            settings.getUserSettings()->setValue ("useSongTheme", ! settings.getUserSettings()->getBoolValue ("useSongTheme", true));
            menuItemsChanged();
            break;

        case cmdAudioSettings: showConfig ("audio"); break;
        case cmdCastToTv:      showCastToTv(); break;
        case cmdScanPlugins:   showConfig ("plugins"); break;

        case cmdViewScore:
            // Desde el piano roll, a la partitura; si ya se ve, esconde la zona (como siempre)
            if (showScore && pianoRollView) setPianoRollView (false);
            else { showScore = ! showScore; resized(); menuItemsChanged(); }
            break;
        case cmdViewPianoRoll: setPianoRollView (! (showScore && pianoRollView)); break; // ir y volver
        case cmdViewMixer:
            if (phone && showScore) // en el móvil: el canal de la derecha
            {
                phoneChannel = ! phoneChannel;
                settings.getUserSettings()->setValue ("movilCanal", phoneChannel);
                resized(); menuItemsChanged();
                break;
            }
            showMixer = ! showMixer; saveOptions(); resized(); menuItemsChanged(); break;
        case cmdFullScreen:   toggleFullScreen(); break;
        case cmdCompactToolbar: setToolbarCompact (! toolbarCompact); menuItemsChanged(); break;
        case cmdCompactMixer: setMixerCompact (! mixerCompact); menuItemsChanged(); break;
        case cmdViewMidiList: showMidiList = ! showMidiList; updateFloatingWindows(); menuItemsChanged(); break;

        case cmdTrackInsert:    dialogTrackInsert(); break;
        case cmdTrackDelete:    dialogTrackDelete(); break;
        case cmdTrackMove:      dialogTrackMove(); break;
        case cmdTrackCopy:      dialogTrackCopy(); break;
        case cmdTrackCombine:   dialogTrackCombine(); break;
        case cmdTrackRechannel: dialogTrackRechannel(); break;
        case cmdTrackSplit:     dialogTrackSplit(); break;
        case cmdPercussionSplit: splitPercussion (project.currentTrack); break;
        case cmdTrackSettings:  showTrackSettings (project.currentTrack); break;
        case cmdInstrumentChooser: showInstrumentChooser (project.currentTrack); break;
        case cmdOpenEditor:     openEditor (project.currentTrack); break;

        case cmdInsertMeasure: dialogInsertMeasure(); break;
        case cmdDeleteMeasure: dialogDeleteMeasure(); break;
        case cmdClef:          dialogClef(); break;
        case cmdAutoOctaveClefs: project.autoOctaveClefs(); canvas.repaint(); break;
        case cmdTimeSignature: dialogTimeSignature(); break;
        case cmdKeySignature:  dialogKeySignature(); break;
        case cmdTempo:         dialogTempo(); break;
        case cmdLyrics:        startLyricsHere(); break;
        case cmdLyricFont:     dialogLyricFont(); break;
        case cmdArticulation:  showArticulationMenu (nullptr); break;
        case cmdSlur:          project.addSlurOverSelection(); break;
        case cmdGliss:         project.toggleGliss(); break;
        case cmdFullLyrics:    dialogFullLyrics (project.currentTrack, lyricStartTick()); break;
        case cmdScaleVelocity: dialogScaleVelocity(); break;
        case cmdTranspose:     dialogTranspose(); break;
        case cmdQuantize:      dialogQuantize(); break;

        case cmdHelp: showHelp(); break;
        case cmdReference:
            juce::URL ("https://github.com/enderHugin/MIDIScoreRecordingSession/blob/main/docs/REFERENCIA_MIDISOFT.md").launchInDefaultBrowser();
            break;
        case cmdUpdates:
            updates->show();
            break;
        case cmdKofi:
            juce::URL ("https://ko-fi.com/jaimeluisolguinmesina").launchInDefaultBrowser();
            break;
        case cmdShowLog:
            // El archivo, señalado en su carpeta: para mandarlo cuando algo falla
            applog::write ("Se abre el registro");
            applog::file().revealToUser();
            break;
        case cmdAbout: showAbout(); break;
        default:
            if (command >= joinMenuBase) joinInto (project.currentTrack, command);
            break;
    }
    focusScore();
}

namespace
{
/** Ctrl+Alt+Mayús+F12 (con o sin la tecla Windows, que el sistema no siempre deja ver): el atajo
    secreto de todos los programas. */
bool isSecretKey (const juce::KeyPress& k)
{
    const auto m = k.getModifiers();
    return k.getKeyCode() == juce::KeyPress::F12Key && m.isCtrlDown() && m.isShiftDown() && m.isAltDown();
}

/** «Acerca de», que con el atajo secreto destapa lo oculto: el registro y las actualizaciones sin avisos. */
class AboutWindow : public juce::AlertWindow
{
public:
    AboutWindow (const juce::String& title, const juce::String& message)
        : juce::AlertWindow (title, message, juce::MessageBoxIconType::InfoIcon) {}
    std::function<void()> onSecret;
    bool keyPressed (const juce::KeyPress& k) override
    {
        if (isSecretKey (k))
        {
            if (onSecret) onSecret();
            return true;
        }
        return juce::AlertWindow::keyPressed (k);
    }
};
} // namespace

void MainComponent::showAbout()
{
    auto* box = new AboutWindow ("MIDI Score Recording Session " JUCE_APPLICATION_VERSION_STRING,
                                 txt ("Secuenciador MIDI con partitura, inspirado en los clásicos Midisoft\n"
                                      "Recording Session y Studio.\n\n"
                                      "MIDI Score Recording Session es gratis y sin anuncios. Si te resulta útil, puedes invitarme a un café.\n\n"
                                      "Notación: fuente Bravura (SIL Open Font License). Audio y plugins: JUCE. MP3: shine (LGPL)."));
    box->addButton (txt ("Invítame a un café en Ko-fi"), 1);
    box->addButton (txt ("Cerrar"), 0, juce::KeyPress (juce::KeyPress::escapeKey));
    auto addHidden = [this, box]
    {
       #if ! JUCE_WASM
        box->addButton (txt ("Registro..."), 2);
        if (! store::packaged()) // (en la tienda las versiones nuevas las reparte la tienda)
            box->addButton (txt ("Actualizaciones sin avisos..."), 3);
       #endif
        juce::ignoreUnused (box);
    };
    if (settings.getUserSettings()->getBoolValue ("registroVisible", false))
        addHidden();
    box->onSecret = [this, box, addHidden]
    {
        if (settings.getUserSettings()->getBoolValue ("registroVisible", false))
            return;
        settings.getUserSettings()->setValue ("registroVisible", true); // y en Ayuda, desde ahora
        settings.saveIfNeeded();
        applog::write ("Destapado el registro (Acerca de)");
        addHidden();
        box->setSize (box->getWidth(), box->getHeight()); // vuelve a colocar los botones
        menuItemsChanged();
    };
    box->setAlwaysOnTop (true);
    juce::Component::SafePointer<MainComponent> safe (this);
    box->enterModalState (true, juce::ModalCallbackFunction::create ([safe] (int result)
    {
        if (safe == nullptr) return;
        if (result == 1)
            juce::URL ("https://ko-fi.com/jaimeluisolguinmesina").launchInDefaultBrowser();
        else if (result == 2)
            safe->invoke (cmdShowLog);
        else if (result == 3)
            safe->updates->secret();
    }), true);
}

bool MainComponent::keyPressed (const juce::KeyPress& k)
{
    const auto mods = k.getModifiers();
    const int code = k.getKeyCode();

    // Atajo secreto de las actualizaciones (el mismo en todos los programas; no se puede cambiar)
    if (isSecretKey (k))
    {
        updates->secret();
        return true;
    }
    if (handleShortcut (k))
        return true;
    return canvas.fixedKeyPressed (k);
}
} // namespace ss
