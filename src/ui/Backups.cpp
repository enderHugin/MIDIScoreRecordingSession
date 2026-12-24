// Backups.cpp
#include "Backups.h"
#include "Dialogs.h"
#include "Style.h"
#include "../model/SongIO.h"

namespace ss::backups
{
namespace
{
constexpr const char* kStamp = "%Y-%m-%d %H.%M.%S"; // (sin dos puntos: Windows no los admite)
constexpr int kStampLength = 19;
constexpr int kAlwaysKept = 10;
#if JUCE_WASM
constexpr juce::int64 kMaxBytes = 40LL << 20; // el navegador lo tiene todo en memoria
#else
constexpr juce::int64 kMaxBytes = 500LL << 20;
#endif

/** El sonido al que se refiere una copia (está al principio del archivo: no hace falta leerlo entero). */
juce::String refIn (const juce::File& f)
{
    juce::FileInputStream in (f);
    if (! in.openedOk()) return {};
    juce::MemoryBlock head;
    in.readIntoMemoryBlock (head, 4096);
    return juce::String::fromUTF8 (static_cast<const char*> (head.getData()), (int) head.getSize())
        .fromFirstOccurrenceOf ("soundRef=\"", false, false).upToFirstOccurrenceOf ("\"", false, false);
}
} // namespace

juce::String Store::soundRefOf (const juce::File& copy) { return refIn (copy); }

juce::String Store::soundName (const RenderedSound& r)
{
    // FNV-1a de lo que suena y de dónde cae
    juce::uint64 h = 14695981039346656037ULL;
    auto mix = [&h] (const void* data, size_t size)
    {
        const auto* p = static_cast<const juce::uint8*> (data);
        for (; size >= 8; size -= 8, p += 8)
        {
            juce::uint64 v;
            memcpy (&v, p, 8);
            h = (h ^ v) * 1099511628211ULL;
            h ^= h >> 29;
        }
        for (; size > 0; --size) h = (h ^ *p++) * 1099511628211ULL;
    };
    mix (r.mp3.getData(), r.mp3.getSize());
    mix (r.ticks.data(), r.ticks.size() * sizeof (double));
    mix (r.signature.toRawUTF8(), r.signature.getNumBytesAsUTF8());
    return juce::String::toHexString ((juce::int64) h).paddedLeft ('0', 16);
}

juce::File Store::soundFile (const juce::String& ref) const
{
    return dir.getChildFile ("sonidos").getChildFile (juce::File::createLegalFileName (ref) + ".session");
}

void Store::keepSound (const Song& song, const juce::String& ref) const
{
    const auto f = soundFile (ref);
    if (f.existsAsFile() || ! f.getParentDirectory().createDirectory())
        return;
    juce::String error;
    io::saveProject (song, f, error);
}

void Store::restoreSound (Song& song) const
{
    const auto ref = std::exchange (song.soundRef, {});
    if (ref.isEmpty() || song.rendered != nullptr)
        return;
    Song with;
    juce::String error;
    if (const auto f = soundFile (ref); f.existsAsFile() && io::loadProject (f, with, error))
        song.rendered = with.rendered;
}

juce::File Store::freshFile (const juce::String& work, juce::Time when) const
{
    auto name = juce::File::createLegalFileName (work).trim();
    if (name.isEmpty())
        name = txt ("Sin título");
    const auto f = dir.getChildFile (name.substring (0, 80) + " " + when.formatted (kStamp) + ".session");
    return f.getNonexistentSibling (true);
}

bool Store::keep (const juce::File& source, const juce::String& work, juce::Time when) const
{
    if (! source.existsAsFile() || source.getSize() == 0 || ! dir.createDirectory())
        return false;
    for (auto& e : list())
        if (e.when.formatted (kStamp) == when.formatted (kStamp) && e.file.hasIdenticalContentTo (source))
            return true;
    return source.copyFileTo (freshFile (work, when));
}

std::vector<Store::Entry> Store::list() const
{
    std::vector<Entry> all;
    for (auto& f : dir.findChildFiles (juce::File::findFiles, false, "*.session"))
    {
        Entry e { f, f.getFileNameWithoutExtension(), f.getLastModificationTime(), f.getSize() };
        // La obra y la hora, del nombre (la fecha del archivo cambia si se copia a otro sitio)
        auto name = e.work.upToLastOccurrenceOf (" (", false, false);
        if (! e.work.endsWithChar (')')) name = e.work;
        const auto stamp = name.getLastCharacters (kStampLength);
        if (stamp.length() == kStampLength && stamp[4] == '-' && stamp[10] == ' ' && stamp[13] == '.')
        {
            e.when = juce::Time (stamp.substring (0, 4).getIntValue(), stamp.substring (5, 7).getIntValue() - 1, stamp.substring (8, 10).getIntValue(),
                                 stamp.substring (11, 13).getIntValue(), stamp.substring (14, 16).getIntValue(), stamp.substring (17, 19).getIntValue());
            e.work = name.dropLastCharacters (kStampLength).trim();
        }
        all.push_back (std::move (e));
    }
    std::stable_sort (all.begin(), all.end(), [] (const Entry& a, const Entry& b) { return a.when > b.when; });
    return all;
}

void Store::trim() const
{
    const auto all = list();
    juce::int64 total = 0;
    std::set<juce::String> sounds;
    for (size_t i = 0; i < all.size(); ++i)
    {
        const auto ref = refIn (all[i].file);
        total += all[i].size + (ref.isNotEmpty() && sounds.count (ref) == 0 ? soundFile (ref).getSize() : 0);
        if (total > kMaxBytes && i >= (size_t) kAlwaysKept)
            all[i].file.deleteFile();
        else if (ref.isNotEmpty())
            sounds.insert (ref);
    }
    // Los sonidos que ya no nombra ninguna copia, ni el guardado automático de ahora mismo
    for (auto& f : dir.getParentDirectory().findChildFiles (juce::File::findFiles, false, "autoguardado*.session"))
        sounds.insert (refIn (f));
    for (auto& f : dir.getParentDirectory().findChildFiles (juce::File::findFiles, false, "trabajo-*.session"))
        sounds.insert (refIn (f));
    for (auto& f : dir.getChildFile ("sonidos").findChildFiles (juce::File::findFiles, false, "*.session"))
        if (sounds.count (f.getFileNameWithoutExtension()) == 0)
            f.deleteFile();
}

//==============================================================================
namespace
{
class Panel : public juce::Component, private juce::ListBoxModel, private juce::Timer
{
public:
    Panel (const Store& s, std::unique_ptr<Elsewhere> e, std::function<void (const Store::Entry&)> open)
        : store (s), elsewhere (std::move (e)), here (s.list()), onOpen (std::move (open))
    {
        entries = here;
        if (elsewhere != nullptr)
        {
            waiting.setJustificationType (juce::Justification::centredLeft);
            waiting.setMinimumHorizontalScale (0.8f);
            addAndMakeVisible (waiting);
            refreshRemote();
            startTimer (1000);
        }
        about.setText (entries.empty()
                           ? txt ("Todavía no hay ninguna. Se guarda una cada 5 minutos mientras cambias la obra, al salir sin guardar, y "
                                  "cuando el programa o el equipo se apagan de golpe.")
                           : txt ("Se guarda una cada 5 minutos mientras cambias la obra, al salir sin guardar, y cuando el programa o el equipo "
                                  "se apagan de golpe. Ninguna pisa a otra. Al abrir una, entra como obra sin guardar: tus archivos no cambian.")
                                 + (elsewhere != nullptr ? txt (" Las de otro dispositivo están en él: se le piden, y tiene que estar encendido.") : juce::String()),
                       juce::dontSendNotification);
        about.setFont (juce::FontOptions (13.0f));
        about.setMinimumHorizontalScale (1.0f);
        about.setJustificationType (juce::Justification::topLeft);
        addAndMakeVisible (about);
        list.setModel (this);
        list.setRowHeight (24);
        addAndMakeVisible (list);
        openButton.onClick = [this] { openRow (list.getSelectedRow()); };
        openButton.setEnabled (false);
        addAndMakeVisible (openButton);
       #if ! JUCE_WASM
        folderButton.onClick = [this]
        {
            store.folder().createDirectory();
            store.folder().startAsProcess();
        };
        addAndMakeVisible (folderButton);
       #endif
        setSize (elsewhere != nullptr ? 760 : 560, 420);
        if (! entries.empty()) list.selectRow (0);
    }

    ~Panel() override { if (bringing && elsewhere != nullptr && elsewhere->cancel) elsewhere->cancel(); }
    void visibilityChanged() override { focusList(); }
    void parentHierarchyChanged() override { focusList(); }
    /** El teclado, en la lista (flechas e Intro) en cuanto la ventana está en pantalla. */
    void focusList()
    {
        // (el sistema tarda un poco en darle el teclado a una ventana nueva)
        juce::Timer::callAfterDelay (150, [safe = juce::Component::SafePointer<Panel> (this)]
        {
            if (safe == nullptr || ! safe->isShowing()) return;
            if (auto* w = safe->getTopLevelComponent(); w != nullptr && ! w->hasKeyboardFocus (true)) w->toFront (true);
            safe->list.grabKeyboardFocus();
        });
    }

    void resized() override
    {
        auto r = getLocalBounds().reduced (12);
        about.setBounds (r.removeFromTop (54));
        r.removeFromTop (6);
        auto line = r.removeFromBottom (30);
        openButton.setBounds (line.removeFromRight (110));
        folderButton.setBounds (line.removeFromLeft (160));
        waiting.setBounds (line.reduced (10, 0));
        r.removeFromBottom (10);
        list.setBounds (r);
    }

private:
    int getNumRows() override { return (int) entries.size(); }
    void paintListBoxItem (int row, juce::Graphics& g, int w, int h, bool selected) override
    {
        if (row < 0 || row >= (int) entries.size())
            return;
        const auto& e = entries[(size_t) row];
        if (selected) g.fillAll (style::selectionColour());
        const auto ink = selected ? style::readable (juce::Colours::white, style::selectionColour()) : list.findColour (juce::ListBox::textColourId);
        auto r = juce::Rectangle<int> (w, h).reduced (8, 0);
        g.setColour (ink.withMultipliedAlpha (0.7f));
        g.setFont (juce::FontOptions (12.5f));
        g.drawText (juce::File::descriptionOfSizeInBytes (e.size), r.removeFromRight (70), juce::Justification::centredRight);
        const auto today = juce::Time::getCurrentTime();
        const auto day = e.when.formatted ("%Y%m%d");
        const auto date = day == today.formatted ("%Y%m%d") ? txt ("hoy")
                        : day == (today - juce::RelativeTime::days (1)).formatted ("%Y%m%d") ? txt ("ayer") : e.when.formatted ("%d/%m/%Y");
        g.drawText (date + ", " + e.when.formatted ("%H:%M:%S"), r.removeFromRight (150), juce::Justification::centredRight);
        if (elsewhere != nullptr)
        {
            r.removeFromRight (10);
            g.drawText (e.device.isNotEmpty() ? e.deviceName : txt ("en este"), r.removeFromRight (190), juce::Justification::centredLeft, true);
            r.removeFromRight (10);
        }
        g.setColour (ink);
        g.setFont (juce::FontOptions (14.0f));
        g.drawText (e.work, r, juce::Justification::centredLeft, true);
    }
    void selectedRowsChanged (int row) override { openButton.setEnabled (row >= 0 && ! bringing); }
    void timerCallback() override
    {
        refreshRemote();
        if (bringing) waiting.setText (bringText + " " + juce::String ((juce::Time::getMillisecondCounter() - bringSince) / 1000) + " s", juce::dontSendNotification);
    }
    /** Las de los demás van llegando: a la lista, sin mover lo elegido. */
    void refreshRemote()
    {
        const auto remote = elsewhere->list();
        if ((int) remote.size() == remoteCount && ! remote.empty()) return;
        if (remoteCount >= 0 && remote.empty() && remoteCount == 0) return;
        remoteCount = (int) remote.size();
        const int row = list.getSelectedRow();
        const auto was = row >= 0 && row < (int) entries.size() ? entries[(size_t) row] : Store::Entry();
        entries = here;
        entries.insert (entries.end(), remote.begin(), remote.end());
        std::stable_sort (entries.begin(), entries.end(), [] (const Store::Entry& a, const Store::Entry& b) { return a.when > b.when; });
        list.updateContent();
        for (int i = 0; i < (int) entries.size(); ++i)
            if (entries[(size_t) i].file == was.file && entries[(size_t) i].device == was.device && entries[(size_t) i].remoteFile == was.remoteFile && row >= 0)
                list.selectRow (i, true);
        list.repaint();
    }
    /** Una de otro dispositivo: pedírsela, y abrirla cuando llegue. */
    void bring (const Store::Entry& e)
    {
        bringing = true;
        bringSince = juce::Time::getMillisecondCounter();
        bringText = txt ("Pidiéndosela a «") + e.deviceName + txt ("»...");
        openButton.setEnabled (false);
        elsewhere->bring (e, [safe = juce::Component::SafePointer<Panel> (this), e] (juce::File file, juce::String error)
        {
            if (safe == nullptr) return;
            safe->bringing = false;
            safe->waiting.setText ({}, juce::dontSendNotification);
            safe->openButton.setEnabled (safe->list.getSelectedRow() >= 0);
            if (file == juce::File())
            {
                juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::InfoIcon, txt ("Copias de seguridad"), error, {}, safe);
                return;
            }
            auto got = e;
            got.file = file;
            got.device.clear();
            safe->finishWith (got);
        });
    }
    void finishWith (const Store::Entry& entry)
    {
        // Se cierra antes: abrir puede preguntar por lo que haya sin guardar
        juce::MessageManager::callAsync ([open = onOpen, entry] { open (entry); });
        if (auto* w = findParentComponentOfClass<juce::DialogWindow>())
            w->exitModalState (0);
    }
    void listBoxItemDoubleClicked (int row, const juce::MouseEvent&) override { openRow (row); }
    void returnKeyPressed (int row) override { openRow (row); }

    void openRow (int row)
    {
        if (row < 0 || row >= (int) entries.size() || bringing)
            return;
        const auto entry = entries[(size_t) row];
        if (entry.device.isNotEmpty()) bring (entry);
        else                           finishWith (entry);
    }

    const Store store;
    std::unique_ptr<Elsewhere> elsewhere;
    const std::vector<Store::Entry> here;
    std::vector<Store::Entry> entries;
    int remoteCount = -1;
    bool bringing = false;
    juce::uint32 bringSince = 0;
    juce::String bringText;
    juce::Label waiting;
    std::function<void (const Store::Entry&)> onOpen;
    juce::Label about;
    juce::ListBox list;
    juce::TextButton openButton { txt ("Abrir") }, folderButton { txt ("Abrir la carpeta") };
};
} // namespace

void showWindow (const Store& store, std::unique_ptr<Elsewhere> elsewhere, std::function<void (const Store::Entry&)> onOpen)
{
    juce::DialogWindow::LaunchOptions options;
    options.content.setOwned (new Panel (store, std::move (elsewhere), std::move (onOpen)));
    options.dialogTitle = txt ("Copias de seguridad");
    options.dialogBackgroundColour = style::windowBackground();
    options.escapeKeyTriggersCloseButton = true;
    options.useNativeTitleBar = false;
    options.resizable = false;
    style::launchDialog (options);
}
} // namespace ss::backups
