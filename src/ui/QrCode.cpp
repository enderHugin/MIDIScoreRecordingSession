// QrCode.cpp
#include "QrCode.h"
#include "Style.h"
#include "../model/Song.h" // txt
#include "../../third_party/qrcodegen/qrcodegen.hpp"
#if JUCE_WASM
 #include <emscripten.h>
#endif

namespace ss
{
juce::Image makeQrImage (const juce::String& text, int moduleSize)
{
    const auto qr = qrcodegen::QrCode::encodeText (text.toRawUTF8(), qrcodegen::QrCode::Ecc::MEDIUM);
    const int border = 4, n = qr.getSize();
    const int side = (n + border * 2) * moduleSize;
    // (ARGB y en memoria: en Windows, con Direct2D, una imagen RGB nativa no se dibujaba)
    juce::Image img (juce::Image::ARGB, side, side, true, juce::SoftwareImageType());
    juce::Graphics g (img);
    g.fillAll (juce::Colours::white);
    g.setColour (juce::Colours::black);
    for (int y = 0; y < n; ++y)
        for (int x = 0; x < n; ++x)
            if (qr.getModule (x, y))
                g.fillRect ((x + border) * moduleSize, (y + border) * moduleSize, moduleSize, moduleSize);
    return img;
}

namespace
{
juce::String webAppAddress()
{
   #if JUCE_WASM
    // La misma web en la que estamos (sirve también para probar con un servidor propio)
    char* s = (char*) EM_ASM_PTR ({ return stringToNewUTF8 (location.origin + location.pathname + location.search); });
    const auto out = juce::String::fromUTF8 (s);
    free (s);
    return out;
   #else
    return "https://enderhugin.github.io/MIDIScoreRecordingSession/app/";
   #endif
}

struct QrPanel : juce::Component
{
    // El código, como cuadros (se dibuja en vectores: nítido a cualquier escala y sin pasar por una imagen)
    int modules = 0;
    std::vector<bool> dark;
    static constexpr int moduleSize = 5, quiet = 4;
    int side() const noexcept { return (modules + quiet * 2) * moduleSize; }
    juce::Label text;
    juce::TextButton copy;
    juce::String link;
    explicit QrPanel (const juce::String& address) : link (address)
    {
        const auto qr = qrcodegen::QrCode::encodeText (address.toRawUTF8(), qrcodegen::QrCode::Ecc::MEDIUM);
        modules = qr.getSize();
        dark.resize ((size_t) (modules * modules));
        for (int y = 0; y < modules; ++y)
            for (int x = 0; x < modules; ++x)
                dark[(size_t) (y * modules + x)] = qr.getModule (x, y);
        text.setJustificationType (juce::Justification::centredTop);
        text.setText (txt ("Ábrelo con la cámara del móvil (o de la tableta): la web de MIDI Score Recording Session se abre ya "
                           "conectada a tu cuenta, para abrir y guardar en Social.\n"
                           "Quien vea este código puede usar tu cuenta: enséñalo solo a tu dispositivo."),
                      juce::dontSendNotification);
        addAndMakeVisible (text);
        copy.setButtonText (txt ("Copiar el enlace"));
        copy.setTooltip (txt ("Para abrirlo en otro equipo (lleva tu token: no lo mandes a nadie)"));
        copy.onClick = [this] { juce::SystemClipboard::copyTextToClipboard (link); copy.setButtonText (txt ("Copiado")); };
        addAndMakeVisible (copy);
        setSize (juce::jmax (420, side() + 40), side() + 150);
    }
    void paint (juce::Graphics& g) override
    {
        style::fillSurface (g, style::windowFace(), getLocalBounds());
        // Blanco con su margen (la cámara lo necesita) y los módulos en negro, sea cual sea el tema
        const int x0 = (getWidth() - side()) / 2, y0 = 12;
        g.setColour (juce::Colours::white);
        g.fillRect (x0, y0, side(), side());
        g.setColour (juce::Colours::black);
        for (int y = 0; y < modules; ++y)
            for (int x = 0; x < modules; ++x)
                if (dark[(size_t) (y * modules + x)])
                    g.fillRect (x0 + (x + quiet) * moduleSize, y0 + (y + quiet) * moduleSize, moduleSize, moduleSize);
    }
    void resized() override
    {
        auto r = getLocalBounds().reduced (14);
        r.removeFromTop (side() + 8);
        copy.setBounds (r.removeFromBottom (28).withSizeKeepingCentre (180, 28));
        text.setBounds (r);
    }
};
} // namespace

void showAccountQr (const juce::String& token, juce::Component* centreAround)
{
    auto* panel = new QrPanel (webAppAddress() + "#cuenta=" + juce::URL::addEscapeChars (token, true));
    juce::DialogWindow::LaunchOptions o;
    o.content.setOwned (panel);
    o.dialogTitle = txt ("Llevar la cuenta a otro dispositivo");
    o.dialogBackgroundColour = style::windowBackground();
    o.escapeKeyTriggersCloseButton = true;
    o.useNativeTitleBar = false;
    o.resizable = false;
    o.componentToCentreAround = centreAround;
    style::launchDialog (o);
}

juce::String takeAccountFromAddress()
{
   #if JUCE_WASM
    char* s = (char*) EM_ASM_PTR ({
        const m = /[#&]cuenta=([^&]*)/.exec (location.hash);
        if (! m) return stringToNewUTF8 ('');
        // Fuera de la dirección y del historial: el token no se queda a la vista
        history.replaceState (null, '', location.pathname + location.search);
        return stringToNewUTF8 (decodeURIComponent (m[1]));
    });
    const auto out = juce::String::fromUTF8 (s);
    free (s);
    return out.trim();
   #else
    return {};
   #endif
}

AccountCopy readAccountCopy()
{
    AccountCopy out;
   #if JUCE_WASM
    auto take = [] (char* s) { const auto t = juce::String::fromUTF8 (s); free (s); return t; };
    const auto kept = take ((char*) EM_ASM_PTR ({ return stringToNewUTF8 (Module.msrsCuentaLee ? Module.msrsCuentaLee() : ''); }));
    out.known = kept.isNotEmpty();
    out.token = kept == "-" ? juce::String() : kept;
    out.why = take ((char*) EM_ASM_PTR ({ return stringToNewUTF8 (Module.msrsCuentaMotivo ? Module.msrsCuentaMotivo() : ''); }));
   #endif
    return out;
}

void writeAccountCopy (const juce::String& token)
{
   #if JUCE_WASM
    EM_ASM ({ if (Module.msrsCuentaGuarda) Module.msrsCuentaGuarda (UTF8ToString ($0)); }, token.toRawUTF8());
   #else
    juce::ignoreUnused (token);
   #endif
}
} // namespace ss
