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
    juce::Image img (juce::Image::RGB, side, side, false);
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
    juce::Image image;
    juce::Label text;
    juce::TextButton copy;
    juce::String link;
    explicit QrPanel (const juce::String& address) : link (address)
    {
        image = makeQrImage (address, 5);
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
        setSize (juce::jmax (420, image.getWidth() + 40), image.getHeight() + 150);
    }
    void paint (juce::Graphics& g) override
    {
        style::fillSurface (g, style::windowFace(), getLocalBounds());
        g.drawImageAt (image, (getWidth() - image.getWidth()) / 2, 12);
    }
    void resized() override
    {
        auto r = getLocalBounds().reduced (14);
        r.removeFromTop (image.getHeight() + 8);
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
} // namespace ss
