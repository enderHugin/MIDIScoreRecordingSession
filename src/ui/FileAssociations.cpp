// FileAssociations.cpp
#include "FileAssociations.h"
#include "Style.h"
#include "IconSets.h"
#include "../model/Song.h"
#include "../util/Store.h"

#if JUCE_WINDOWS
 #ifndef NOMINMAX
  #define NOMINMAX
 #endif
 #include <windows.h>
 #include <shlobj.h>
#endif

namespace ss
{
namespace assoc
{
namespace
{
const juce::String appName ("MIDI Score Recording Session");
const juce::String classes ("HKEY_CURRENT_USER\\Software\\Classes\\");
const juce::String capabilities ("HKEY_CURRENT_USER\\Software\\MIDIScoreRecordingSession\\Capabilities\\");

juce::String exePath()
{
    return juce::File::getSpecialLocation (juce::File::currentExecutableFile).getFullPathName();
}

void notifyShell()
{
   #if JUCE_WINDOWS
    SHChangeNotify (SHCNE_ASSOCCHANGED, SHCNF_IDLIST, nullptr, nullptr);
   #endif
}
} // namespace

bool supported()
{
   #if JUCE_WINDOWS
    // En la versión de la tienda los tipos de archivo los declara el paquete: aquí no se toca el registro
    return ! store::packaged();
   #else
    return false;
   #endif
}

bool declaredByPackage()
{
   #if JUCE_WINDOWS
    return store::packaged();
   #else
    return false;
   #endif
}

const std::vector<Type>& types()
{
    // Los mismos que pone el instalador (tools/make_site.py)
    static const std::vector<Type> list {
        { "MIDIScoreRecordingSession.session", txt ("Obras (.session)"), { ".session" }, true },
        { "MIDIScoreRecordingSession.mid", txt ("Archivos MIDI (.mid, .midi, .kar, .rmi)"), { ".mid", ".midi", ".kar", ".rmi" }, false },
    };
    return list;
}

State stateOf (const juce::String& ext, juce::String& who)
{
    who.clear();
   #if JUCE_WINDOWS
    const auto userChoice = juce::WindowsRegistry::getValue ("HKEY_CURRENT_USER\\Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\FileExts\\"
                                                             + ext + "\\UserChoice\\ProgId");
    auto progId = userChoice.isNotEmpty() ? userChoice : juce::WindowsRegistry::getValue ("HKEY_CLASSES_ROOT\\" + ext + "\\");
    if (progId.startsWith ("MIDIScoreRecordingSession."))
        return State::Ours;
    if (progId.isEmpty())
        return State::Nobody;
    // Nombre del programa: el de la orden "open" o la descripción del tipo
    auto command = juce::WindowsRegistry::getValue ("HKEY_CLASSES_ROOT\\" + progId + "\\shell\\open\\command\\");
    if (command.isNotEmpty())
    {
        auto exe = command.trim().startsWithChar ('"') ? command.trim().fromFirstOccurrenceOf ("\"", false, false).upToFirstOccurrenceOf ("\"", false, false)
                                                       : command.trim().upToFirstOccurrenceOf (" ", false, false);
        who = juce::File::isAbsolutePath (exe) ? juce::File (exe).getFileNameWithoutExtension() : exe;
    }
    if (who.isEmpty())
        who = juce::WindowsRegistry::getValue ("HKEY_CLASSES_ROOT\\" + progId + "\\");
    if (who.isEmpty())
        who = progId;
    return State::Other;
   #else
    juce::ignoreUnused (ext);
    return State::Nobody;
   #endif
}

juce::StringArray associate (const Type& t)
{
    juce::StringArray needConfirm;
   #if JUCE_WINDOWS
    if (store::packaged())
        return needConfirm;
    const auto exe = exePath();
    const auto key = classes + t.progId + "\\";
    juce::WindowsRegistry::setValue (key, t.description);
    juce::WindowsRegistry::setValue (key + "shell\\open\\FriendlyAppName", appName);
    juce::WindowsRegistry::setValue (key + "shell\\open\\command\\", "\"" + exe + "\" \"%1\"");
    juce::WindowsRegistry::setValue (key + "DefaultIcon\\", iconsets::fileIconLocation (t.progId.endsWith (".mid") ? iconsets::Kind::Mid : iconsets::Kind::Session));
    // Para la página de Windows "Aplicaciones predeterminadas"
    juce::WindowsRegistry::setValue (capabilities + "ApplicationName", appName);
    juce::WindowsRegistry::setValue (capabilities + "ApplicationDescription", txt ("Secuenciador MIDI centrado en la partitura"));
    juce::WindowsRegistry::setValue ("HKEY_CURRENT_USER\\Software\\RegisteredApplications\\" + appName,
                                     "Software\\MIDIScoreRecordingSession\\Capabilities");
    for (auto& ext : t.extensions)
    {
        juce::WindowsRegistry::setValue (capabilities + "FileAssociations\\" + ext, t.progId);
        juce::WindowsRegistry::setValue (classes + ext + "\\OpenWithProgids\\" + t.progId, juce::String());
        juce::String who;
        const auto state = stateOf (ext, who);
        const auto userChoice = juce::WindowsRegistry::getValue ("HKEY_CURRENT_USER\\Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\FileExts\\"
                                                                 + ext + "\\UserChoice\\ProgId");
        if (userChoice.isEmpty())
            juce::WindowsRegistry::setValue (classes + ext + "\\", t.progId); // nadie elegido: lo abrimos nosotros
        if (state == State::Other && userChoice.isNotEmpty())
            needConfirm.add (ext);
    }
    notifyShell();
   #else
    juce::ignoreUnused (t);
   #endif
    return needConfirm;
}

void dissociate (const Type& t)
{
   #if JUCE_WINDOWS
    if (store::packaged())
        return;
    for (auto& ext : t.extensions)
        if (juce::WindowsRegistry::getValue (classes + ext + "\\") == t.progId)
            juce::WindowsRegistry::deleteValue (classes + ext + "\\");
    notifyShell();
   #else
    juce::ignoreUnused (t);
   #endif
}

void removeObsolete()
{
   #if JUCE_WINDOWS
    if (store::packaged())
        return;
    const juce::String old ("MIDIScoreRecordingSession.sesion");
    if (! juce::WindowsRegistry::keyExists (classes + old + "\\"))
        return;
    juce::WindowsRegistry::deleteKey (classes + old + "\\shell\\open\\command");
    juce::WindowsRegistry::deleteKey (classes + old + "\\shell\\open");
    juce::WindowsRegistry::deleteKey (classes + old + "\\shell");
    juce::WindowsRegistry::deleteKey (classes + old + "\\DefaultIcon");
    juce::WindowsRegistry::deleteKey (classes + old);
    juce::WindowsRegistry::deleteValue (classes + ".sesion\\OpenWithProgids\\" + old);
    juce::WindowsRegistry::deleteValue (capabilities + "FileAssociations\\.sesion");
    if (juce::WindowsRegistry::getValue (classes + ".sesion\\") == old)
        juce::WindowsRegistry::deleteValue (classes + ".sesion\\");
    notifyShell();
   #endif
}

void openWindowsDefaults()
{
    // (con el paquete de la tienda no hay «aplicación registrada» con ese nombre: se abre la página general)
    juce::URL (store::packaged() ? juce::String ("ms-settings:defaultapps")
                                 : "ms-settings:defaultapps?registeredAppUser=" + juce::URL::addEscapeChars (appName, false)).launchInDefaultBrowser();
}
} // namespace assoc

//==============================================================================
FileAssociationsPanel::FileAssociationsPanel()
{
    intro.setText (assoc::supported()
                       ? txt ("Marca los tipos que quieres abrir con doble clic en este programa. Si Windows ya los abre con otro, "
                              "pedirá confirmarlo en su propia ventana (es una protección de Windows).")
                       : assoc::declaredByPackage()
                             ? txt ("En la versión de la tienda, Windows ya sabe qué archivos abre este programa: las obras (.session) "
                                    "se abren aquí con doble clic, y los MIDI salen en «Abrir con». Para cambiar con qué se abre cada "
                                    "tipo, usa el botón de abajo.")
                             : txt ("Los tipos de archivo se eligen en la configuración del sistema; aquí solo en Windows."),
                   juce::dontSendNotification);
    intro.setJustificationType (juce::Justification::topLeft);
    addAndMakeVisible (intro);
    const auto& list = assoc::types();
    // (en la versión de la tienda no hay nada que marcar: solo la explicación y el botón de Windows)
    for (size_t i = 0; i < list.size() && ! assoc::declaredByPackage(); ++i)
    {
        auto* t = toggles.add (new juce::ToggleButton (list[i].description));
        t->setEnabled (assoc::supported());
        t->onClick = [this, i]
        {
            const auto& type = assoc::types()[i];
            if (toggles[(int) i]->getToggleState())
            {
                const auto pending = assoc::associate (type);
                if (! pending.isEmpty())
                {
                    juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::InfoIcon, txt ("Tipos de archivo"),
                        pending.joinIntoString (", ") + txt (": Windows los abre con otro programa y pide confirmar el cambio. "
                                                             "Se abre la página de Windows: elige ahí «MIDI Score Recording Session» "
                                                             "para esos tipos."), {}, this);
                    assoc::openWindowsDefaults();
                }
            }
            else
                assoc::dissociate (type);
            refresh();
        };
        addAndMakeVisible (t);
        auto* s = states.add (new juce::Label());
        s->setFont (juce::FontOptions (12.0f));
        s->setAlpha (0.72f); // (más suave que el texto normal, con el color del tema)
        addAndMakeVisible (s);
    }
    windowsButton.setButtonText (txt ("Aplicaciones predeterminadas de Windows..."));
    windowsButton.onClick = [] { assoc::openWindowsDefaults(); };
    windowsButton.setEnabled (assoc::supported() || assoc::declaredByPackage());
    addAndMakeVisible (windowsButton);
    setSize (520, 110 + toggles.size() * 46 + 40);
    refresh();
}

void FileAssociationsPanel::refresh()
{
    const auto& list = assoc::types();
    for (size_t i = 0; i < (size_t) toggles.size(); ++i)
    {
        int ours = 0;
        juce::StringArray others;
        for (auto& ext : list[i].extensions)
        {
            juce::String who;
            const auto st = assoc::stateOf (ext, who);
            if (st == assoc::State::Ours) ++ours;
            else if (st == assoc::State::Other) others.addIfNotAlreadyThere (who);
        }
        toggles[(int) i]->setToggleState (ours == list[i].extensions.size(), juce::dontSendNotification);
        juce::String text;
        if (! assoc::supported())
            text = {};
        else if (ours == list[i].extensions.size())
            text = txt ("Se abren con este programa.");
        else if (! others.isEmpty())
            text = txt ("Ahora se abren con: ") + others.joinIntoString (", ");
        else
            text = txt ("Ningún programa los abre con doble clic.");
        states[(int) i]->setText (text, juce::dontSendNotification);
    }
}

void FileAssociationsPanel::paint (juce::Graphics& g)
{
    style::fillSurface (g, style::windowFace(), getLocalBounds());
}

void FileAssociationsPanel::resized()
{
    auto r = getLocalBounds().reduced (12);
    intro.setBounds (r.removeFromTop (60));
    r.removeFromTop (6);
    for (int i = 0; i < toggles.size(); ++i)
    {
        toggles[i]->setBounds (r.removeFromTop (24));
        states[i]->setBounds (r.removeFromTop (20).withTrimmedLeft (26));
        r.removeFromTop (2);
    }
    r.removeFromTop (8);
    windowsButton.setBounds (r.removeFromTop (28).removeFromLeft (300));
}
} // namespace ss
