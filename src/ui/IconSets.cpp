// IconSets.cpp
#include "IconSets.h"
#include "../util/Store.h"

#if JUCE_WINDOWS
 #ifndef NOMINMAX
  #define NOMINMAX
 #endif
 #include <windows.h>
 #include <shlobj.h>
 #include <shobjidl.h>
 #pragma comment (lib, "ole32.lib")
 #pragma comment (lib, "shell32.lib")
#endif
#if JUCE_WASM
 #include <emscripten.h>
#endif

namespace ss
{
namespace iconsets
{
namespace
{
const char* settingKey = "iconoSet";
juce::String chosen;

const SetData* find (const juce::String& id)
{
    for (auto& s : builtInData())
        if (id == s.id)
            return &s;
    return nullptr;
}

const juce::Image& classicImage()
{
    static juce::Image img = []
    {
        juce::MemoryOutputStream out;
        juce::Base64::convertFromBase64 (out, classicIconPngBase64());
        return juce::ImageFileFormat::loadFrom (out.getData(), out.getDataSize());
    }();
    return img;
}

std::unique_ptr<juce::Drawable> drawable (const SetData& s, Kind kind)
{
    const char* text = kind == Kind::App ? s.app : kind == Kind::Mid ? s.mid : s.session;
    if (auto xml = juce::XmlDocument::parse (juce::String::fromUTF8 (text)))
        return juce::Drawable::createFromSVG (*xml);
    return {};
}

#if JUCE_WINDOWS
const char* kindName (Kind k) { return k == Kind::App ? "app" : k == Kind::Mid ? "mid" : "session"; }

juce::File iconFolder()
{
    return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
               .getChildFile ("MIDIScoreRecordingSession").getChildFile ("iconos");
}

/** Un .ico con varias medidas, cada una como PNG (Windows Vista y posteriores lo entienden). */
bool writeIco (const juce::File& file, const juce::String& setId, Kind kind)
{
    const int sizes[] = { 16, 20, 24, 32, 40, 48, 64, 256 };
    const int n = (int) std::size (sizes);
    juce::Array<juce::MemoryBlock> pngs;
    for (auto sz : sizes)
    {
        juce::MemoryOutputStream png;
        juce::PNGImageFormat().writeImageToStream (render (setId, kind, sz), png);
        pngs.add (png.getMemoryBlock());
    }
    juce::MemoryOutputStream out;
    out.writeShort (0);
    out.writeShort (1);
    out.writeShort ((short) n);
    int offset = 6 + 16 * n;
    for (int i = 0; i < n; ++i)
    {
        out.writeByte ((char) (sizes[i] >= 256 ? 0 : sizes[i]));
        out.writeByte ((char) (sizes[i] >= 256 ? 0 : sizes[i]));
        out.writeByte (0);
        out.writeByte (0);
        out.writeShort (1);
        out.writeShort (32);
        out.writeInt ((int) pngs[i].getSize());
        out.writeInt (offset);
        offset += (int) pngs[i].getSize();
    }
    for (auto& p : pngs)
        out.write (p.getData(), p.getSize());
    file.getParentDirectory().createDirectory();
    return file.replaceWithData (out.getData(), out.getDataSize());
}

juce::String icoPath (Kind kind)
{
    if (chosen.isEmpty())
        return {};
    // Con una huella del dibujo en el nombre: Windows guarda los iconos en caché por la ruta,
    // y si un dibujo cambia en otra versión, tiene que ser otro archivo
    const auto* s = find (chosen);
    const char* text = s == nullptr ? "" : kind == Kind::App ? s->app : kind == Kind::Mid ? s->mid : s->session;
    const auto print = juce::String::toHexString (juce::String (text).hashCode64()).substring (0, 8);
    return iconFolder().getChildFile (chosen + "_" + kindName (kind) + "_" + print + ".ico").getFullPathName();
}

void setShortcutIcons (const juce::String& location)
{
    const juce::String name ("MIDI Score Recording Session.lnk");
    wchar_t programs[MAX_PATH] = {};
    SHGetFolderPathW (nullptr, CSIDL_PROGRAMS, nullptr, 0, programs);
    const juce::File dirs[] = { juce::File::getSpecialLocation (juce::File::userDesktopDirectory),
                                programs[0] != 0 ? juce::File (juce::String (programs)) : juce::File() };
    const bool comOk = SUCCEEDED (CoInitializeEx (nullptr, COINIT_APARTMENTTHREADED));
    for (auto& dir : dirs)
    {
        const auto lnk = dir.getChildFile (name);
        if (dir == juce::File() || ! lnk.existsAsFile())
            continue;
        IShellLinkW* link = nullptr;
        if (FAILED (CoCreateInstance (CLSID_ShellLink, nullptr, CLSCTX_INPROC_SERVER, IID_IShellLinkW, (void**) &link)))
            continue;
        IPersistFile* pf = nullptr;
        if (SUCCEEDED (link->QueryInterface (IID_IPersistFile, (void**) &pf)))
        {
            if (SUCCEEDED (pf->Load (lnk.getFullPathName().toWideCharPointer(), STGM_READWRITE)))
            {
                const auto path = location.upToLastOccurrenceOf (",", false, false);
                const int index = location.fromLastOccurrenceOf (",", false, false).getIntValue();
                wchar_t current[MAX_PATH] = {};
                int currentIndex = 0;
                link->GetIconLocation (current, MAX_PATH, &currentIndex);
                if (juce::String (current) != path || currentIndex != index)
                {
                    link->SetIconLocation (path.toWideCharPointer(), index);
                    pf->Save (lnk.getFullPathName().toWideCharPointer(), TRUE);
                }
            }
            pf->Release();
        }
        link->Release();
    }
    if (comOk)
        CoUninitialize();
}

void applyToSystem()
{
    // Versión de la tienda: los iconos de los archivos y del menú Inicio los pone el paquete
    if (store::packaged())
        return;
    const auto exe = juce::File::getSpecialLocation (juce::File::currentExecutableFile).getFullPathName();
    bool changed = false;
    if (chosen.isNotEmpty())
        for (auto k : { Kind::App, Kind::Mid, Kind::Session })
        {
            const juce::File f (icoPath (k));
            if (! f.existsAsFile())
                changed |= writeIco (f, chosen, k);
        }
    // Los tipos de archivo registrados (por el instalador o en Configuración)
    const juce::String classes ("HKEY_CURRENT_USER\\Software\\Classes\\");
    const std::pair<const char*, Kind> types[] = { { "MIDIScoreRecordingSession.session", Kind::Session },
                                                   { "MIDIScoreRecordingSession.mid", Kind::Mid } };
    for (auto& [progId, kind] : types)
    {
        const auto key = classes + progId + "\\";
        if (! juce::WindowsRegistry::keyExists (key + "shell\\open\\command\\"))
            continue;
        const auto want = fileIconLocation (kind);
        if (juce::WindowsRegistry::getValue (key + "DefaultIcon\\") != want)
        {
            juce::WindowsRegistry::setValue (key + "DefaultIcon\\", want);
            changed = true;
        }
    }
    setShortcutIcons (chosen.isEmpty() ? exe + ",0" : icoPath (Kind::App) + ",0");
    if (changed)
        SHChangeNotify (SHCNE_ASSOCCHANGED, SHCNF_IDLIST, nullptr, nullptr);
}
#endif

#if JUCE_WASM
void applyToPage()
{
    juce::MemoryOutputStream png;
    juce::PNGImageFormat().writeImageToStream (render (chosen, Kind::App, 192), png);
    const auto url = "data:image/png;base64," + juce::Base64::toBase64 (png.getData(), png.getDataSize());
    EM_ASM ({
        var url = UTF8ToString ($0);
        document.querySelectorAll ('link[rel="icon"], link[rel="apple-touch-icon"]').forEach (function (l) { l.href = url; });
    }, url.toRawUTF8());
}
#endif
} // namespace

juce::String current() { return chosen; }

juce::Image render (const juce::String& setId, Kind kind, int size)
{
    juce::Image img (juce::Image::ARGB, size, size, true);
    juce::Graphics g (img);
    g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
    const auto* s = find (setId);
    std::unique_ptr<juce::Drawable> d = s != nullptr ? drawable (*s, kind) : nullptr;
    if (d != nullptr)
        d->drawWithin (g, juce::Rectangle<float> ((float) size, (float) size), juce::RectanglePlacement::centred, 1.0f);
    else
        g.drawImage (classicImage(), juce::Rectangle<float> ((float) size, (float) size), juce::RectanglePlacement::centred);
    return img;
}

std::unique_ptr<juce::Drawable> preview (const juce::String& setId)
{
    if (const auto* s = find (setId))
        return drawable (*s, Kind::App);
    auto d = std::make_unique<juce::DrawableImage>();
    d->setImage (classicImage());
    return d;
}

void applyToWindow (juce::Component& window)
{
    if (auto* peer = window.getPeer())
        peer->setIcon (render (chosen, Kind::App, 256));
}

juce::String fileIconLocation (Kind kind)
{
   #if JUCE_WINDOWS
    if (chosen.isNotEmpty())
        return icoPath (kind) + ",0";
   #endif
    juce::ignoreUnused (kind);
    return juce::File::getSpecialLocation (juce::File::currentExecutableFile).getFullPathName() + ",0";
}

void choose (juce::PropertiesFile& settings, const juce::String& setId)
{
    chosen = find (setId) != nullptr ? setId : juce::String();
    settings.setValue (settingKey, chosen);
    auto& desktop = juce::Desktop::getInstance();
    for (int i = desktop.getNumComponents(); --i >= 0;)
        if (auto* c = desktop.getComponent (i))
            applyToWindow (*c);
   #if JUCE_WINDOWS
    applyToSystem();
   #elif JUCE_WASM
    applyToPage();
   #endif
}

void restore (juce::PropertiesFile& settings)
{
    chosen = settings.getValue (settingKey);
    if (find (chosen) == nullptr)
        chosen.clear();
    if (chosen.isEmpty())
        return; // el de siempre: no hay nada que poner
    auto& desktop = juce::Desktop::getInstance();
    for (int i = desktop.getNumComponents(); --i >= 0;)
        if (auto* c = desktop.getComponent (i))
            applyToWindow (*c);
   #if JUCE_WINDOWS
    applyToSystem();
   #elif JUCE_WASM
    applyToPage();
   #endif
}
} // namespace iconsets
} // namespace ss
