// LibraryDialog.cpp
#include "LibraryDialog.h"
#include "WebRequest.h"
#include "QrCode.h"
#include "Style.h"

namespace ss
{
namespace
{
juce::String txt (const char* s) { return juce::String::fromUTF8 (s); }

/** Cinco estrellas dibujadas (las fuentes no siempre tienen ★): rellenas hasta 'value' (redondeado). */
void paintStars (juce::Graphics& g, juce::Rectangle<float> area, int value, juce::Colour on, juce::Colour off)
{
    const float s = juce::jmin (area.getHeight(), area.getWidth() / 5.0f);
    for (int i = 1; i <= 5; ++i)
    {
        const auto c = juce::Rectangle<float> (area.getX() + (float) (i - 1) * s, area.getCentreY() - s * 0.5f, s, s).getCentre();
        juce::Path star;
        star.addStar (c, 5, s * 0.2f, s * 0.46f, 0.0f);
        if (i <= value) { g.setColour (on); g.fillPath (star); }
        else { g.setColour (off); g.strokePath (star, juce::PathStrokeType (1.0f)); }
    }
}
} // namespace

//==============================================================================
class LibraryDialog::UsersModel : public juce::ListBoxModel
{
public:
    explicit UsersModel (LibraryDialog& d) : owner (d) {}
    int getNumRows() override { return owner.users.size(); }
    void paintListBoxItem (int row, juce::Graphics& g, int w, int h, bool selected) override
    {
        if (row < 0 || row >= owner.users.size()) return;
        if (selected) g.fillAll (style::selectionColour());
        const auto& u = owner.users[row];
        if (u == library::limboUser)
        {
            // Los temas sin dueño (el limbo): un círculo gris con «?»
            const juce::Rectangle<float> pic (6.0f, ((float) h - 24.0f) * 0.5f, 24.0f, 24.0f);
            g.setColour (juce::Colour (0xff9a9a9a));
            g.fillEllipse (pic);
            g.setColour (juce::Colours::white);
            g.setFont (juce::FontOptions (14.0f, juce::Font::bold));
            g.drawText ("?", pic, juce::Justification::centred);
            g.setColour (selected ? juce::Colours::white : style::fieldInk());
            g.setFont (juce::FontOptions (14.0f, juce::Font::italic));
            g.drawText (txt ("Sin dueño"), 38, 0, w - 38, h, juce::Justification::centredLeft, true);
            g.setFont (juce::FontOptions (12.0f));
            g.setColour (selected ? juce::Colours::white.withAlpha (0.7f) : style::fieldInk (juce::Colour (0xff707070)));
            g.drawText (txt ("limbo"), 0, 0, w - 6, h, juce::Justification::centredRight);
            return;
        }
        if (u == library::examplesUser)
        {
            // Las obras de ejemplo: una estrella en un círculo
            const juce::Rectangle<float> pic (6.0f, ((float) h - 24.0f) * 0.5f, 24.0f, 24.0f);
            g.setColour (juce::Colour (0xffd9a62b));
            g.fillEllipse (pic);
            juce::Path star;
            star.addStar (pic.getCentre(), 5, 3.6f, 8.6f);
            g.setColour (juce::Colours::white);
            g.fillPath (star);
            g.setColour (selected ? juce::Colours::white : style::fieldInk());
            g.setFont (juce::FontOptions (14.0f, juce::Font::bold));
            g.drawText (txt ("Ejemplos"), 38, 0, w - 38, h, juce::Justification::centredLeft, true);
            return;
        }
        const bool me = u == owner.lib.me;
        // Su foto de GitHub (redonda); mientras llega, un círculo con la inicial
        const juce::Rectangle<float> pic (6.0f, ((float) h - 24.0f) * 0.5f, 24.0f, 24.0f);
        if (auto* img = owner.avatarOf (u); img != nullptr && img->isValid())
        {
            juce::Graphics::ScopedSaveState save (g);
            juce::Path circle;
            circle.addEllipse (pic);
            g.reduceClipRegion (circle);
            g.drawImage (*img, pic, juce::RectanglePlacement::fillDestination);
        }
        else
        {
            g.setColour (juce::Colour::fromHSV ((float) (u.hashCode() & 255) / 255.0f, 0.45f, 0.75f, 1.0f));
            g.fillEllipse (pic);
            g.setColour (juce::Colours::white);
            g.setFont (juce::FontOptions (13.0f, juce::Font::bold));
            g.drawText (u.substring (0, 1).toUpperCase(), pic, juce::Justification::centred);
        }
        if (me)
        {
            // Lo propio: un aro de color alrededor de la foto
            g.setColour (juce::Colour (0xff2e9d57));
            g.drawEllipse (pic.expanded (1.5f), 2.0f);
        }
        g.setColour (selected ? juce::Colours::white : style::fieldInk());
        g.setFont (juce::FontOptions (14.0f, me ? juce::Font::bold : juce::Font::plain));
        g.drawText (u, 38, 0, w - 38, h, juce::Justification::centredLeft, true);
        g.setFont (juce::FontOptions (12.0f));
        g.setColour (selected ? juce::Colours::white.withAlpha (0.7f) : (me ? style::readable (juce::Colour (0xff2e9d57), style::field()) : style::fieldInk (juce::Colour (0xff707070))));
        g.drawText (me ? txt ("tú") : txt ("de otro"), 0, 0, w - 6, h, juce::Justification::centredRight);
    }
    void selectedRowsChanged (int row) override
    {
        if (row >= 0 && row < owner.users.size() && owner.users[row] != owner.user)
        {
            owner.user = owner.users[row];
            owner.folder = {};
            owner.loadFiles();
        }
    }
private:
    LibraryDialog& owner;
};

class LibraryDialog::FoldersModel : public juce::ListBoxModel
{
public:
    explicit FoldersModel (LibraryDialog& d) : owner (d) {}
    int getNumRows() override { return owner.categoryFolders.size() + 1; }
    void paintListBoxItem (int row, juce::Graphics& g, int w, int h, bool selected) override
    {
        if (selected) g.fillAll (style::selectionColour());
        g.setColour (selected ? juce::Colours::white : style::fieldInk());
        g.setFont (juce::FontOptions (14.0f, row == 0 ? juce::Font::italic : juce::Font::plain));
        if (row == 0)
        {
            g.drawText (txt ("(todas)"), 8, 0, w - 8, h, juce::Justification::centredLeft, true);
            return;
        }
        if (row - 1 >= owner.categoryFolders.size()) return;
        const auto f = owner.shownFolderName (owner.categoryFolders[row - 1]);
        const int depth = f.retainCharacters ("/").length();
        g.drawText (f.fromLastOccurrenceOf ("/", false, false), 8 + depth * 14, 0, w - 8 - depth * 14, h,
                    juce::Justification::centredLeft, true);
    }
    void selectedRowsChanged (int row) override
    {
        owner.folder = row <= 0 || row - 1 >= owner.categoryFolders.size() ? juce::String() : owner.categoryFolders[row - 1];
        owner.filter();
    }
private:
    LibraryDialog& owner;
};

class LibraryDialog::FilesModel : public juce::ListBoxModel
{
public:
    explicit FilesModel (LibraryDialog& d) : owner (d) {}
    int getNumRows() override { return (int) owner.shown.size(); }
    void paintListBoxItem (int row, juce::Graphics& g, int w, int h, bool selected) override
    {
        if (row < 0 || row >= (int) owner.shown.size()) return;
        const auto& e = *owner.shown[(size_t) row];
        if (selected) g.fillAll (style::selectionColour());
        g.setColour (selected ? juce::Colours::white : style::fieldInk());
        g.setFont (juce::FontOptions (14.0f));
        // Con «(todas)», la carpeta delante del nombre
        const auto label = owner.folder.isEmpty() ? owner.shownFolderName (e.path) : e.name();
        g.drawText (label, 8, 0, w - 170, h, juce::Justification::centredLeft, true);
        const auto it = owner.ratings.find (e.key());
        g.setFont (juce::FontOptions (13.0f));
        if (it != owner.ratings.end() && it->second.count > 0)
        {
            g.setColour (selected ? juce::Colour (0xffffd257) : juce::Colour (0xffc88a00));
            paintStars (g, { (float) w - 160.0f, 3.0f, 78.0f, (float) h - 6.0f }, juce::roundToInt (it->second.average),
                        selected ? juce::Colour (0xffffd257) : juce::Colour (0xffd89a00), juce::Colour (0xff909090));
            g.setColour (selected ? juce::Colours::white : style::fieldInk (juce::Colour (0xff505050)));
            g.drawText (juce::String (it->second.average, 1) + " (" + juce::String (it->second.count) + ")", w - 78, 0, 72, h,
                        juce::Justification::centredRight);
        }
        else
        {
            g.setColour (selected ? juce::Colours::white.withAlpha (0.7f) : style::fieldInk (juce::Colour (0xff707070)));
            g.drawText (txt ("sin valorar"), w - 160, 0, 154, h, juce::Justification::centredRight);
        }
    }
    void selectedRowsChanged (int) override
    {
        if (auto* e = owner.selectedFile(); e != nullptr && owner.mode == Mode::Save && owner.mine()
                                            && library::categoryOfFile (e->path) != library::Category::Instruments)
            owner.nameEditor.setText (e->name().upToLastOccurrenceOf (".", false, false), false);
        owner.updateButtons();
        owner.selectionChangedForPreview();
    }
    void listBoxItemDoubleClicked (int, const juce::MouseEvent&) override { activate(); }
    void returnKeyPressed (int) override { activate(); }
    void activate()
    {
        if (owner.mode == Mode::Open) owner.doOpen();
        else owner.doSave();
    }
private:
    LibraryDialog& owner;
};

/** Cinco estrellas para valorar el archivo elegido (clic en la que ya está: quitar la valoración). */
/** La barra de lo que se escucha sin abrir: lo bajado (claro), lo que ya puede sonar y por dónde va. */
class LibraryDialog::PreviewBar : public juce::Component
{
public:
    PreviewInfo info;
    void paint (juce::Graphics& g) override
    {
        if (! info.active) return;
        auto r = getLocalBounds().toFloat();
        auto bar = r.removeFromLeft (r.getWidth() * 0.45f).reduced (0.0f, 4.0f);
        const auto accent = style::selectionColour();
        g.setColour (juce::Colours::black.withAlpha (0.12f));
        g.fillRoundedRectangle (bar, 3.0f);
        g.setColour (accent.withAlpha (0.25f));
        g.fillRoundedRectangle (bar.withWidth (bar.getWidth() * (float) info.loaded), 3.0f);
        g.setColour (accent.withAlpha (0.45f));
        g.fillRoundedRectangle (bar.withWidth (bar.getWidth() * (float) info.buffered), 3.0f);
        g.setColour (accent);
        g.fillRoundedRectangle (bar.withWidth (bar.getWidth() * (float) info.played), 3.0f);
        g.setColour (style::readable (juce::Colours::black, style::windowFace()));
        g.setFont (juce::FontOptions (13.0f));
        g.drawText (info.text, r.reduced (10.0f, 0.0f), juce::Justification::centredLeft, true);
    }
};

class LibraryDialog::Stars : public juce::Component, public juce::SettableTooltipClient
{
public:
    std::function<void (int)> onRate;
    int value = 0, hover = 0;
    void paint (juce::Graphics& g) override
    {
        paintStars (g, getLocalBounds().toFloat(), hover > 0 ? hover : value,
                    isEnabled() ? juce::Colour (0xffe0a000) : juce::Colour (0xffb0b0b0),
                    isEnabled() ? juce::Colour (0xff707070) : juce::Colour (0xffb0b0b0));
    }
    int starAt (int x) const { return juce::jlimit (1, 5, x / juce::jmax (1, getHeight()) + 1); }
    void mouseMove (const juce::MouseEvent& e) override { hover = starAt (e.x); repaint(); }
    void mouseExit (const juce::MouseEvent&) override { hover = 0; repaint(); }
    void mouseUp (const juce::MouseEvent& e) override
    {
        if (! isEnabled() || ! onRate) return;
        const int n = starAt (e.x);
        onRate (n == value ? 0 : n);
    }
};

//==============================================================================
LibraryDialog::LibraryDialog (Mode m, Host h) : mode (m), host (std::move (h))
{
    usersModel = std::make_unique<UsersModel> (*this);
    foldersModel = std::make_unique<FoldersModel> (*this);
    filesModel = std::make_unique<FilesModel> (*this);
    stars = std::make_unique<Stars>();
    previewBar = std::make_unique<PreviewBar>();
    addChildComponent (*previewBar);

    auto label = [this] (juce::Label& l, const juce::String& text, bool bold = false, float size = 14.0f)
    {
        l.setText (text, juce::dontSendNotification);
        l.setFont (juce::FontOptions (size, bold ? juce::Font::bold : juce::Font::plain));
        addAndMakeVisible (l);
    };
    label (title, mode == Mode::Open ? txt ("Abrir de Social") : txt ("Guardar en Social"), true, 16.0f);
    // Música, temas e instrumentos, por separado
    for (auto c : { library::Category::Music, library::Category::Themes, library::Category::Instruments })
    {
        auto* b = categoryTabs.add (new juce::TextButton (c == library::Category::Music ? txt ("Música")
                                                          : c == library::Category::Themes ? txt ("Temas") : txt ("Instrumentos")));
        b->setRadioGroupId (8201);
        b->setClickingTogglesState (false);
        b->setTooltip (c == library::Category::Music ? txt ("MIDIs y sesiones")
                       : c == library::Category::Themes ? txt ("Temas: colores, forma y fondo del programa")
                                                        : txt ("Instrumentos de muestras y sonidos del sintetizador FM"));
        b->onClick = [this, c] { showCategory (c); };
        addChildComponent (b); // no se ven: cada sitio abre solo lo suyo (música, temas o instrumentos)
    }
    label (account, {});
    account.setJustificationType (juce::Justification::centredRight);
    label (usersHead, txt ("Usuarios"), true);
    label (foldersHead, txt ("Carpetas"), true);
    label (filesHead, txt ("Archivos"), true);
    label (status, {});
    status.setFont (juce::FontOptions (13.0f));
    label (nameLabel, txt ("Nombre:"));
    label (starsLabel, txt ("Tu valoración:"));

    for (auto* l : { &usersList, &foldersList, &filesList })
    {
        l->setRowHeight (l == &usersList ? 32 : 24);
        l->setOutlineThickness (1);
        addAndMakeVisible (*l);
    }
    usersList.setModel (usersModel.get());
    foldersList.setModel (foldersModel.get());
    filesList.setModel (filesModel.get());

    auto button = [this] (juce::TextButton& b, const juce::String& text, std::function<void()> fn, const juce::String& tip = {})
    {
        b.setButtonText (text);
        b.onClick = std::move (fn);
        b.setTooltip (tip);
        addAndMakeVisible (b);
    };
    button (connect, txt ("Conectar..."), [this] { connectDialog(); },
            txt ("Tu cuenta de GitHub: para guardar en tu espacio en Social, crear carpetas y valorar las de otros"));
    button (factoryButton, txt ("De fábrica..."), [this]
    {
        auto open = host.openFactory;
        if (host.close) host.close();
        if (open) open();
    }, txt ("Los temas y los sonidos que traen los programas de todos. Este botón solo lo ves tú."));
    factoryButton.setVisible (false);
    button (refresh, txt ("Actualizar"), [this] { loadUsers(); });
    button (newFolder, txt ("Nueva carpeta..."), [this] { doNewFolder(); }, txt ("Una carpeta nueva en tu espacio en Social (dentro de la elegida)"));
    button (renameButton, txt ("Renombrar..."), [this] { doRename(); },
            txt ("Cambiar el nombre del archivo elegido o, si no hay ninguno elegido, de la carpeta"));
    button (removeButton, txt ("Eliminar"), [this] { doRemove(); },
            txt ("Quitar el archivo elegido de tu espacio en Social o, si no hay ninguno elegido, la carpeta (si está vacía)"));
    button (action, mode == Mode::Open ? txt ("Abrir") : txt ("Guardar aquí"), [this] { mode == Mode::Open ? doOpen() : doSave(); });
    button (cancel, txt ("Cerrar"), [this] { if (host.close) host.close(); });
    button (playButton, txt ("Escuchar"), [this] { togglePlay(); },
            txt ("Escuchar la obra o el instrumento elegido sin abrirlo (una sesión suena con su tema)"));
    playButton.setVisible (mode == Mode::Open);
    button (linkButton, txt ("Copiar enlace"), [this]
    {
        const auto* e = selectedFile();
        if (e == nullptr) return;
        juce::SystemClipboard::copyTextToClipboard (library::shareLink (*e));
        setStatus (txt ("Enlace copiado: quien lo abra la escucha en la web, sin instalar nada."));
    }, txt ("Copia un enlace para mandarlo: abre la obra en la web del programa y suena con un toque"));

    nameEditor.onReturnKey = [this] { doSave(); };
    format.setTooltip (txt ("MIDI: lo abre cualquier programa. Sesión: con todo (letra, marcas, instrumentos, efectos...). "
                            "Tema: los colores, la forma y la imagen de fondo. Instrumento: el de la pista elegida (de muestras o FM)"));
    addAndMakeVisible (nameEditor);
    addAndMakeVisible (format);
    nameLabel.setVisible (mode == Mode::Save);
    withSound.setButtonText (txt ("Con su sonido grabado (suena como aquí)"));
    withSound.setTooltip (txt ("Se graba la obra con tus instrumentos y efectos (MP3, dentro de la sesión): quien la abra la oye "
                               "como en tu equipo, nota a nota con la partitura, aunque no tenga tus plugins"));
    withSound.setToggleState (host.withSoundDefault, juce::dontSendNotification);
    addChildComponent (withSound);
    carrySounds.addItem (txt ("SF2 dentro: lo que usa"), 2);
    carrySounds.addItem (txt ("SF2 dentro: entero (") + host.soundFontsSize + ")", 3);
    carrySounds.addItem (txt ("SF2 dentro: no"), 1);
    carrySounds.setSelectedId (juce::jlimit (0, 2, host.carryDefault) + 1, juce::dontSendNotification);
    carrySounds.setTooltip (txt ("La obra suena con ") + host.soundFonts + txt (". Si va dentro, quien la abra podrá cambiar notas e instrumentos y seguirá sonando con él"));
    addChildComponent (carrySounds);
    format.onChange = [this] { updateButtons(); };
    nameEditor.setVisible (mode == Mode::Save);
    format.setVisible (mode == Mode::Save);
    // Al abrir no se cambia nada: ni carpetas nuevas, ni renombrar, ni eliminar
    newFolder.setVisible (mode == Mode::Save);
    renameButton.setVisible (mode == Mode::Save);
    removeButton.setVisible (mode == Mode::Save);
    showCategory (host.initialCategory);

    stars->onRate = [this] (int n) { rate (n); };
    stars->setTooltip (txt ("Valora el archivo elegido (de otro usuario). Clic en la misma estrella: quitar la valoración"));
    addAndMakeVisible (*stars);

    setWantsKeyboardFocus (true);
    updateButtons();
}

LibraryDialog::~LibraryDialog()
{
    stopTimer();
    usersList.setModel (nullptr);
    foldersList.setModel (nullptr);
    filesList.setModel (nullptr);
}

void LibraryDialog::start()
{
    lib.token = host.loadToken ? host.loadToken() : juce::String();
    if (lib.token.isEmpty())
    {
        loadUsers();
        return;
    }
    setStatus (txt ("Comprobando tu cuenta..."));
    juce::Component::SafePointer<LibraryDialog> safe (this);
    lib.verify ([safe] (juce::String, juce::String error)
    {
        if (safe == nullptr) return;
        if (error.isNotEmpty())
        {
            safe->lib.token = {};
            safe->accountProblem = error;
        }
        safe->loadUsers();
    });
}

void LibraryDialog::paint (juce::Graphics& g)
{
    style::fillSurface (g, style::windowFace(), getLocalBounds());
}

void LibraryDialog::resized()
{
    auto r = getLocalBounds().reduced (12);
    auto top = r.removeFromTop (28);
    connect.setBounds (top.removeFromRight (120).reduced (0, 1));
    top.removeFromRight (8);
    if (factoryButton.isVisible())
    {
        factoryButton.setBounds (top.removeFromRight (110).reduced (0, 1));
        top.removeFromRight (8);
        title.setBounds (top.removeFromLeft (juce::GlyphArrangement::getStringWidthInt (title.getFont(), title.getText()) + 16));
    }
    else
        title.setBounds (top.removeFromLeft (420));
    account.setBounds (top);
    r.removeFromTop (10);

    auto bottom = r.removeFromBottom (30);
    if (mode == Mode::Open)
    {
        // La barra de lo que se escucha sin abrir (bajado, listo, por dónde va), sobre los botones
        r.removeFromBottom (4);
        previewBar->setBounds (r.removeFromBottom (20));
    }
    cancel.setBounds (bottom.removeFromRight (100));
    bottom.removeFromRight (8);
    action.setBounds (bottom.removeFromRight (120));
    bottom.removeFromRight (8);
    if (mode == Mode::Open)
    {
        playButton.setBounds (bottom.removeFromRight (120));
        bottom.removeFromRight (8);
        linkButton.setBounds (bottom.removeFromRight (130));
    }
    bottom.removeFromRight (8);
    if (mode == Mode::Save)
    {
        nameLabel.setBounds (bottom.removeFromLeft (64));
        format.setBounds (bottom.removeFromRight (200).reduced (0, 2));
        bottom.removeFromRight (8);
        nameEditor.setBounds (bottom.reduced (0, 2));
    }
    else
        status.setBounds (bottom);
    r.removeFromBottom (8);
    auto tools = r.removeFromBottom (30);
    refresh.setBounds (tools.removeFromLeft (100));
    tools.removeFromLeft (8);
    newFolder.setBounds (tools.removeFromLeft (130));
    tools.removeFromLeft (8);
    renameButton.setBounds (tools.removeFromLeft (110));
    tools.removeFromLeft (8);
    removeButton.setBounds (tools.removeFromLeft (90));
    stars->setBounds (tools.removeFromRight (130).withSizeKeepingCentre (130, 24));
    starsLabel.setBounds (tools.removeFromRight (110));
    if (mode == Mode::Save)
    {
        r.removeFromBottom (4);
        auto row = r.removeFromBottom (22);
        withSound.setBounds (row.removeFromRight (300));
        if (host.soundFonts.isNotEmpty())
        {
            row.removeFromRight (8);
            carrySounds.setBounds (row.removeFromRight (230));
            row.removeFromRight (8);
        }
        status.setBounds (row);
        previewBar->setBounds (row); // al subir: cuánto va, en el sitio del texto
    }
    r.removeFromBottom (8);

    auto col = [&r] (int w) { auto c = r.removeFromLeft (w); r.removeFromLeft (10); return c; };
    auto u = col (200), f = col (210), files = r;
    usersHead.setBounds (u.removeFromTop (22));
    usersList.setBounds (u);
    foldersHead.setBounds (f.removeFromTop (22));
    foldersList.setBounds (f);
    filesHead.setBounds (files.removeFromTop (22));
    filesList.setBounds (files);
}

bool LibraryDialog::keyPressed (const juce::KeyPress& k)
{
    if (k == juce::KeyPress::escapeKey && host.close) { host.close(); return true; }
    return false;
}

void LibraryDialog::setStatus (const juce::String& text, bool error)
{
    status.setText (text, juce::dontSendNotification);
    status.setColour (juce::Label::textColourId, error ? juce::Colour (0xffa01010) : juce::Colour (0xff303030));
}

const library::Entry* LibraryDialog::selectedFile() const
{
    const int row = filesList.getSelectedRow();
    return row >= 0 && row < (int) shown.size() ? shown[(size_t) row] : nullptr;
}

void LibraryDialog::updateButtons()
{
    if (const bool owner = host.openFactory && lib.canWrite() && lib.me.equalsIgnoreCase (host.factoryOwner); owner != factoryButton.isVisible())
    {
        factoryButton.setVisible (owner);
        resized();
    }
    account.setText (lib.canWrite() ? txt ("Conectado como ") + lib.me
                   : accountProblem.isNotEmpty() ? txt ("Tu cuenta no se ha podido comprobar")
                                    : txt ("Sin cuenta: puedes abrir y ver (solo lectura)"), juce::dontSendNotification);
    account.setTooltip (accountProblem);
    connect.setButtonText (lib.canWrite() ? txt ("Cuenta...") : txt ("Conectar..."));
    const auto* e = selectedFile();
    // Crear carpeta, renombrar y borrar: solo en lo tuyo (en lo de otros ni aparecen: se ve de quién es)
    newFolder.setVisible (mine());
    renameButton.setVisible (mine());
    removeButton.setVisible (mine());
    newFolder.setEnabled (mine() && busy == 0);
    renameButton.setEnabled (mine() && busy == 0 && (e != nullptr || folder.isNotEmpty()));
    removeButton.setEnabled (mine() && busy == 0 && (e != nullptr || (folder.isNotEmpty() && folderIsEmpty (folder))));
    action.setEnabled (busy == 0 && (mode == Mode::Open ? e != nullptr : mine()));
    playButton.setVisible (mode == Mode::Open && category != library::Category::Themes);
    // Una obra que se baja a trozos: «Escuchar», solo cuando ya puede sonar (mientras, la barra dice cómo va)
    listenReady = e == nullptr || ! streams (*e) || ! host.previewReady || host.previewReady (*e);
    playButton.setEnabled (playing || (e != nullptr && busy == 0 && listenReady));
    linkButton.setVisible (mode == Mode::Open && category == library::Category::Music);
    withSound.setVisible (mode == Mode::Save && ! formatKinds.isEmpty() && formatKinds[juce::jmax (0, format.getSelectedItemIndex())] == 1);
    carrySounds.setVisible (withSound.isVisible() && host.soundFonts.isNotEmpty());
    linkButton.setEnabled (e != nullptr && library::categoryOfFile (e->name()) == library::Category::Music);
    const auto what = category == library::Category::Music ? txt ("Música") : category == library::Category::Themes ? txt ("Temas") : txt ("Instrumentos");
    filesHead.setText (user == library::examplesUser ? txt ("Obras de ejemplo")
                       : user.isEmpty() ? what
                       : user == lib.me ? what + txt (" tuya (puedes renombrar, borrar y organizar en carpetas)")
                                        : what + txt (" de ") + user + txt (" (de otro: solo abrir y valorar)"), juce::dontSendNotification);
    const bool canRate = lib.canWrite() && e != nullptr && e->owner != lib.me && busy == 0;
    stars->setEnabled (canRate);
    // Las tuyas no se valoran: ni aparece (se ve que son tuyas); en las de otros, sí
    stars->setVisible (! mine());
    starsLabel.setVisible (! mine());
    const auto it = e != nullptr ? myRatings.find (e->key()) : myRatings.end();
    stars->value = it != myRatings.end() ? it->second : 0;
    stars->repaint();
    if (mode == Mode::Save && mine() && status.getText().startsWith (txt ("Para guardar")))
        setStatus ({});
    if (mode == Mode::Save && ! mine() && busy == 0 && status.getText().isEmpty())
        setStatus (lib.canWrite() ? txt ("Para guardar, elige tu espacio en Social (arriba a la izquierda).")
                                  : txt ("Para guardar, conecta tu cuenta de GitHub (Conectar...)."));
}

void LibraryDialog::loadUsers()
{
    ++busy;
    setStatus (txt ("Buscando espacios en Social..."));
    updateButtons();
    juce::Component::SafePointer<LibraryDialog> safe (this);
    lib.listUsers ([safe] (juce::StringArray found, juce::String error)
    {
        if (safe == nullptr) return;
        --safe->busy;
        safe->users = found;
        // Lo tuyo, el primero (con su aro y «tú»): una sola lista para lo tuyo y lo de otros
        if (safe->lib.me.isNotEmpty() && safe->users.contains (safe->lib.me))
        {
            safe->users.removeString (safe->lib.me);
            safe->users.insert (0, safe->lib.me);
        }
        // Las obras de ejemplo, detrás de lo tuyo (y sin cuenta, las primeras)
        if (safe->mode == Mode::Open && safe->category == library::Category::Music && ! safe->host.examples.empty())
            safe->users.insert (safe->users.indexOf (safe->lib.me) == 0 ? 1 : 0, library::examplesUser);
        // Los temas sin dueño, al final (solo para abrir temas)
        if (safe->mode == Mode::Open && safe->category == library::Category::Themes && ! found.isEmpty())
            safe->users.add (library::limboUser);
        safe->usersList.updateContent();
        safe->usersList.repaint();
        if (error.isNotEmpty()) safe->setStatus (error, true);
        else safe->setStatus (found.isEmpty() ? txt ("Todavía no hay espacios en Social. Conecta tu cuenta y guarda algo para empezar el tuyo.")
                                              : juce::String());
        int row = safe->users.indexOf (safe->user);
        if (row < 0)
        {
            // La primera vez: en lo tuyo o en lo de otros, según por dónde se haya entrado
            row = 0;
            if (safe->host.startAt == 1 && safe->users.indexOf (safe->lib.me) >= 0)
                row = safe->users.indexOf (safe->lib.me);
            else if (safe->host.startAt == 2)
                for (int i = 0; i < safe->users.size(); ++i)
                    if (safe->users[i] != safe->lib.me) { row = i; break; }
        }
        safe->user = {};
        safe->usersList.deselectAllRows();
        if (! safe->users.isEmpty())
            safe->usersList.selectRow (row);   // carga sus archivos
        safe->loadRatings();
        safe->updateButtons();
    });
}

void LibraryDialog::loadFiles()
{
    files.clear();
    folders.clear();
    showCategory (category); // vacío mientras llega lo del usuario elegido
    ++busy;
    setStatus (txt ("Leyendo el espacio en Social de ") + user + "...");
    updateButtons();
    juce::Component::SafePointer<LibraryDialog> safe (this);
    const auto who = user;
    if (who == library::examplesUser)
    {
        // Las obras de ejemplo, en su orden: se mira lo que hay en el espacio de cada dueño (y las que ya no estén no salen)
        juce::StringArray owners;
        for (auto& e : host.examples) owners.addIfNotAlreadyThere (e.owner);
        auto pending = std::make_shared<int> (owners.size());
        auto all = std::make_shared<std::vector<library::Entry>>();
        for (auto& u : owners)
            lib.listFiles (u, [safe, who, pending, all] (std::vector<library::Entry> found, juce::StringArray, juce::String error)
            {
                if (safe == nullptr) return;
                all->insert (all->end(), found.begin(), found.end());
                if (--*pending > 0) return;
                --safe->busy;
                if (who != safe->user) { safe->updateButtons(); return; }
                safe->files.clear();
                for (auto& wanted : safe->host.examples)
                    for (auto& e : *all)
                        if (e.owner == wanted.owner && e.path == wanted.path) { safe->files.push_back (e); break; }
                safe->folders.clear();
                safe->showCategory (safe->category);
                if (error.isNotEmpty() && safe->files.empty()) safe->setStatus (error, true);
                else safe->setStatus (juce::String ((int) safe->files.size()) + (safe->files.size() == 1 ? txt (" obra para empezar") : txt (" obras para empezar")));
                safe->updateButtons();
            });
        return;
    }
    if (who == library::limboUser)
    {
        // El limbo de todos: lo que hay en limbo/temas de cada usuario
        auto pending = std::make_shared<int> (0);
        auto all = std::make_shared<std::vector<library::Entry>>();
        for (auto& u : users)
            if (u != library::limboUser) ++*pending;
        if (*pending == 0) { --busy; updateButtons(); return; }
        for (auto& u : users)
        {
            if (u == library::limboUser) continue;
            lib.listFiles (u, [safe, who, pending, all] (std::vector<library::Entry> found, juce::StringArray, juce::String)
            {
                if (safe == nullptr) return;
                for (auto& e : found)
                    if (e.path.startsWith (juce::String (library::limboRoot) + "/"))
                        all->push_back (e);
                if (--*pending > 0) return;
                --safe->busy;
                if (who != safe->user) { safe->updateButtons(); return; }
                safe->files = *all;
                safe->folders.clear();
                safe->showCategory (safe->category);
                safe->setStatus (safe->shown.empty() ? txt ("No hay temas sin dueño.")
                                                     : juce::String ((int) safe->shown.size()) + txt (" temas sin dueño (sus autores los quitaron; siguen mientras alguien los use)"));
                safe->updateButtons();
            });
        }
        return;
    }
    lib.listFiles (who, [safe, who] (std::vector<library::Entry> found, juce::StringArray dirs, juce::String error)
    {
        if (safe == nullptr) return;
        --safe->busy;
        if (who != safe->user) { safe->updateButtons(); return; }  // ya se eligió otro
        safe->files = std::move (found);
        safe->folders = dirs;
        safe->showCategory (safe->category); // carpetas y archivos de la clase que se ve
        if (error.isNotEmpty()) safe->setStatus (error, true);
        else safe->setStatus (safe->shown.empty() ? (safe->mine() ? txt ("Aquí no tienes nada todavía.") : txt ("No tiene nada de esto."))
                                                  : juce::String ((int) safe->shown.size()) + txt (" archivos"));
        safe->updateButtons();
    });
}

void LibraryDialog::loadRatings()
{
    // Las estrellas de cada archivo: la media de lo que le han dado todos los usuarios
    auto all = std::make_shared<std::map<juce::String, std::map<juce::String, int>>>();
    juce::StringArray people (users);
    people.removeString (library::examplesUser);
    people.removeString (library::limboUser);
    auto pending = std::make_shared<int> (people.size());
    if (people.isEmpty()) return;
    juce::Component::SafePointer<LibraryDialog> safe (this);
    for (auto& u : people)
        lib.ratingsOf (u, [safe, u, all, pending] (std::map<juce::String, int> given, juce::String sha)
        {
            if (safe == nullptr) return;
            if (u == safe->lib.me)
            {
                // Recién guardadas, GitHub aún puede devolver las de antes: las nuestras son las buenas
                if (juce::Time::getMillisecondCounter() - safe->myRatingsSavedAt > 180000 || safe->myRatingsSavedAt == 0)
                {
                    safe->myRatings = given;
                    if (sha.isNotEmpty()) safe->myRatingsSha = sha;
                }
                given = safe->myRatings;
            }
            (*all)[u] = given;
            if (--*pending > 0) return;
            safe->ratings.clear();
            for (auto& [who, map] : *all)
                for (auto& [key, n] : map)
                {
                    if (key.startsWith (who + "/")) continue; // lo propio no cuenta
                    auto& r = safe->ratings[key];
                    r.average = (r.average * r.count + n) / (r.count + 1);
                    ++r.count;
                }
            safe->filesList.repaint();
            safe->updateButtons();
        });
}

void LibraryDialog::showCategory (library::Category c)
{
    // El título dice qué se abre o se guarda (solo eso: desde Temas, temas; desde un instrumento, instrumentos)
    const bool open = mode == Mode::Open;
    title.setText (c == library::Category::Themes ? (open ? txt ("Abrir un tema de Social") : txt ("Publicar el tema en Social"))
                 : c == library::Category::Instruments ? (open ? txt ("Abrir un instrumento de Social") : txt ("Publicar el instrumento en Social"))
                                                       : (open ? txt ("Obras publicadas (las tuyas y las de otros)") : txt ("Publicar esta obra")),
                   juce::dontSendNotification);
    if (c != category)
        stopPreview(); // al cambiar de clase, todo como estaba (tema y sonido)
    category = c;
    for (int i = 0; i < categoryTabs.size(); ++i)
        categoryTabs[i]->setToggleState (i == (int) c, juce::dontSendNotification);
    categoryFolders.clear();
    for (auto& f : folders)
        if (library::folderIn (c, f))
            categoryFolders.add (f);
    if (! categoryFolders.contains (folder))
        folder = {};
    foldersList.updateContent();
    foldersList.repaint(); // con las mismas filas, updateContent no vuelve a pintar los nombres
    {
        const int f = categoryFolders.indexOf (folder);
        foldersList.selectRow (f >= 0 ? f + 1 : 0); // y filter()
    }
    // Qué se puede guardar en esta clase (si no cambia de clase, se queda lo elegido)
    // La música, de entrada como sesión (con todo: instrumentos, efectos, tema y su sonido grabado)
    const int keep = formatKinds.isEmpty() || shownFormatsFor != (int) c ? (c == library::Category::Music ? 1 : 0) : format.getSelectedItemIndex();
    if (shownFormatsFor != (int) c && host.suggestedName)
        nameEditor.setText (host.suggestedName (c), false); // otra clase: el nombre de lo que se va a guardar
    shownFormatsFor = (int) c;
    formatKinds.clear();
    format.clear (juce::dontSendNotification);
    if (c == library::Category::Music)
    {
        format.addItem (txt ("MIDI (.mid)"), 1);
        format.addItem (txt ("Sesión completa (.session)"), 2);
        formatKinds.addArray ({ 0, 1 });
    }
    else if (c == library::Category::Themes)
    {
        format.addItem (txt ("El tema actual (.tema)"), 1);
        formatKinds.add (2);
    }
    else
    {
        format.addItem (txt ("El instrumento de la pista elegida"), 1);
        formatKinds.add (3);
    }
    format.setSelectedItemIndex (juce::jlimit (0, format.getNumItems() - 1, keep), juce::dontSendNotification);
    filter();
    updateButtons();
}

void LibraryDialog::applyLocally (const std::function<bool (juce::String&)>& change)
{
    // Archivos y carpetas, con la misma regla que se ha mandado a GitHub
    std::vector<library::Entry> kept;
    for (auto e : files)
        if (change (e.path))
            kept.push_back (e);
    files = std::move (kept);
    juce::StringArray dirs;
    for (auto d : folders)
    {
        // Una carpeta cambia como cambiaría un archivo que estuviera dentro
        auto probe = d + "/x";
        if (change (probe))
            dirs.addIfNotAlreadyThere (probe.upToLastOccurrenceOf ("/", false, false));
    }
    for (auto& e : files)
        for (auto f = e.folder(); f.isNotEmpty(); f = f.containsChar ('/') ? f.upToLastOccurrenceOf ("/", false, false) : juce::String())
            dirs.addIfNotAlreadyThere (f);
    dirs.sortNatural();
    folders = dirs;
}

juce::String LibraryDialog::baseFolder() const
{
    return folder.isNotEmpty() ? folder : library::rootOf (category);
}

juce::String LibraryDialog::shownFolderName (const juce::String& full) const
{
    const auto root = library::rootOf (category);
    return root.isNotEmpty() && full.startsWith (root + "/") ? full.substring (root.length() + 1) : full;
}

bool LibraryDialog::folderIsEmpty (const juce::String& f) const
{
    for (auto& e : files)
        if (e.path.startsWith (f + "/"))
            return false;
    return true;
}

const juce::Image* LibraryDialog::avatarOf (const juce::String& login)
{
    if (auto it = avatars.find (login); it != avatars.end())
        return &it->second;
    avatars[login] = {}; // pedida
    juce::Component::SafePointer<LibraryDialog> safe (this);
    lib.avatar (login, [safe, login] (juce::Image img)
    {
        if (safe == nullptr) return;
        safe->avatars[login] = img;
        safe->usersList.repaint();
    });
    return nullptr;
}

void LibraryDialog::filter()
{
    shown.clear();
    for (auto& e : files)
        if (library::categoryOfFile (e.path) == category
            && e.path.startsWith (juce::String (library::limboRoot) + "/") == (user == library::limboUser) // el limbo, solo en «Sin dueño»
            && (folder.isEmpty() || e.folder() == folder))
            shown.push_back (&e);
    filesList.updateContent();
    filesList.deselectAllRows();
    filesList.repaint();
    updateButtons();
}

juce::String LibraryDialog::currentFolderForSave() const { return folder; }

void LibraryDialog::connectDialog()
{
    auto* w = new juce::AlertWindow (txt ("Cuenta de GitHub"),
        (accountProblem.isEmpty() ? juce::String()
                                  : accountProblem + txt (" El token que tenías sigue guardado, abajo: «Conectar» lo prueba otra vez.\n\n"))
        + txt ("Para guardar en tu espacio en Social y valorar las de otros, hace falta un token de GitHub "
             "(una clave que tú creas y puedes borrar cuando quieras).\n\n"
             "1. Pulsa «Crear token en GitHub» (se abre la página, ya con el permiso public_repo marcado).\n"
             "2. Abajo del todo, «Generate token», y copia el código (empieza por ghp_).\n"
             "3. Pégalo aquí y pulsa «Conectar».\n\n"
             "Se guarda en este equipo (en la web, en este navegador); para llevarla al móvil u otro equipo, «A otro equipo (QR)». Tu espacio en Social será el repositorio público "
             "«msrs-biblioteca» de tu cuenta; se crea la primera vez que guardes."),
        juce::MessageBoxIconType::NoIcon);
    // El que hay guardado, aunque GitHub no lo haya aceptado ahora: volver a conectar es pulsar «Conectar», sin pegarlo otra vez
    const auto saved = lib.token.isNotEmpty() ? lib.token : host.loadToken ? host.loadToken() : juce::String();
    w->addTextEditor ("token", saved, "Token:", true);
    // Ver el token (está tapado con puntos) y copiarlo, por si se quiere usar en otro equipo
    struct TokenTools : juce::Component
    {
        juce::ToggleButton show { txt ("Ver el token") };
        juce::TextButton copy { txt ("Copiar") };
        juce::TextButton paste { txt ("Pegar") };
        juce::TextButton qr { txt ("A otro equipo (QR)...") };
        juce::TextEditor* editor = nullptr;
        explicit TokenTools (juce::TextEditor* e) : editor (e)
        {
            addAndMakeVisible (show);
            addAndMakeVisible (copy);
            addAndMakeVisible (paste);
            addAndMakeVisible (qr);
            paste.setTooltip (txt ("Pega el token que hayas copiado (en el iPad o el móvil, el navegador pregunta: pulsa «Pegar»)"));
            paste.onClick = [safe = juce::Component::SafePointer<TokenTools> (this)]
            {
                web::readClipboard ([safe] (juce::String text)
                {
                    if (safe == nullptr || safe->editor == nullptr) return;
                    text = text.trim();
                    if (text.isEmpty())
                    {
                        juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::InfoIcon, txt ("Pegar"),
                            txt ("No hay nada copiado (o el navegador no ha dejado leerlo). Copia el token y vuelve a pulsar «Pegar»."));
                        return;
                    }
                    safe->editor->setText (text, true);
                });
            };
            qr.setTooltip (txt ("Un código QR: el móvil lo lee con la cámara y abre la web ya conectada a esta cuenta"));
            qr.onClick = [this]
            {
                if (editor != nullptr && editor->getText().trim().isNotEmpty())
                    showAccountQr (editor->getText().trim(), getTopLevelComponent());
                else
                    juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::InfoIcon, txt ("A otro equipo (QR)"),
                        txt ("Aquí todavía no hay cuenta. El QR se abre en el aparato donde ya estás conectado "
                             "(Social › Cuenta... › «A otro equipo (QR)»), y con la cámara de este se lee: "
                             "la web se abre ya conectada.\n\nO pega aquí el token con «Pegar»."));
            };
            show.onClick = [this]
            {
                if (editor == nullptr) return;
                editor->setPasswordCharacter (show.getToggleState() ? 0 : (juce::juce_wchar) 0x2022);
                editor->setText (editor->getText(), false); // se vuelve a dibujar con o sin puntos
            };
            copy.setTooltip (txt ("Copia el token al portapapeles"));
            copy.onClick = [this]
            {
                if (editor != nullptr && editor->getText().trim().isNotEmpty())
                {
                    juce::SystemClipboard::copyTextToClipboard (editor->getText().trim());
                    copy.setButtonText (txt ("Copiado"));
                }
            };
            setSize (530, 28);
        }
        void resized() override
        {
            auto r = getLocalBounds();
            show.setBounds (r.removeFromLeft (130));
            copy.setBounds (r.removeFromLeft (80).reduced (0, 2));
            r.removeFromLeft (6);
            paste.setBounds (r.removeFromLeft (80).reduced (0, 2));
            r.removeFromLeft (6);
            qr.setBounds (r.removeFromLeft (210).reduced (0, 2));
        }
    };
    auto* tools = new TokenTools (w->getTextEditor ("token"));
    w->addCustomComponent (tools); // la ventana no lo borra: se borra al cerrarla (abajo)
    w->addButton (txt ("Conectar"), 1, juce::KeyPress (juce::KeyPress::returnKey));
    w->addButton (txt ("Crear token en GitHub"), 2);
    if (saved.isNotEmpty())
        w->addButton (txt ("Desconectar"), 3);
    w->addButton (txt ("Cancelar"), 0, juce::KeyPress (juce::KeyPress::escapeKey));
    juce::Component::SafePointer<LibraryDialog> safe (this);
    w->enterModalState (true, juce::ModalCallbackFunction::create ([safe, w, tools] (int r)
    {
        delete tools;
        if (safe == nullptr) return;
        if (r == 2)
        {
            juce::URL ("https://github.com/settings/tokens/new?scopes=public_repo&description=MIDI%20Score%20Biblioteca").launchInDefaultBrowser();
            juce::MessageManager::callAsync ([safe] { if (safe != nullptr) safe->connectDialog(); });
            return;
        }
        if (r == 3)
        {
            safe->lib.token = {};
            safe->lib.me = {};
            safe->accountProblem = {};
            safe->myRatings.clear();
            if (safe->host.saveToken) safe->host.saveToken ({});
            safe->loadUsers();
            return;
        }
        if (r != 1) return;
        safe->lib.token = w->getTextEditorContents ("token").trim();
        safe->setStatus (txt ("Comprobando tu cuenta..."));
        safe->lib.verify ([safe] (juce::String login, juce::String error)
        {
            if (safe == nullptr) return;
            if (error.isNotEmpty())
            {
                safe->lib.token = {};
                safe->setStatus (error, true);
                safe->updateButtons();
                return;
            }
            if (safe->host.saveToken) safe->host.saveToken (safe->lib.token);
            safe->accountProblem = {};
            safe->user = login;
            safe->setStatus (txt ("Conectado como ") + login + ".");
            safe->loadUsers();
        });
    }), true);
    w->toFront (true);
    if (auto* ed = w->getTextEditor ("token")) ed->grabKeyboardFocus();
}

void LibraryDialog::doOpen()
{
    const auto* e = selectedFile();
    if (e == nullptr || busy > 0) return;
    // Uno tuyo en el limbo: solo tú puedes recuperarlo como tuyo
    if (e->path.startsWith (juce::String (library::limboRoot) + "/") && e->owner == lib.me && lib.canWrite() && ! reclaimAsked)
    {
        const auto entry = *e;
        juce::Component::SafePointer<LibraryDialog> safe (this);
        juce::AlertWindow::showYesNoCancelBox (juce::MessageBoxIconType::QuestionIcon, txt ("Es tuyo"),
            txt ("Este tema lo quitaste tú. ¿Recuperarlo como tuyo? Vuelve a estar expuesto con tu nombre (y a tu lista)."),
            txt ("Recuperarlo"), txt ("Solo abrirlo"), txt ("Cancelar"), nullptr,
            juce::ModalCallbackFunction::create ([safe, entry] (int r)
        {
            if (safe == nullptr || r == 0) return;
            if (r == 2) { safe->reclaimAsked = true; safe->doOpen(); safe->reclaimAsked = false; return; }
            const auto back = entry.path.fromFirstOccurrenceOf ("/", false, false);
            ++safe->busy;
            safe->updateButtons();
            safe->lib.rewrite ([entry, back] (juce::String& p) { if (p == entry.path) p = back; return true; },
                               "Recuperado: " + back, [safe] (bool ok, juce::String error)
            {
                if (safe == nullptr) return;
                --safe->busy;
                if (! ok) { safe->setStatus (txt ("No se pudo recuperar: ") + error, true); safe->updateButtons(); return; }
                safe->setStatus (txt ("Recuperado: vuelve a ser tuyo."));
                safe->reclaimAsked = true;
                safe->doOpen();   // y a tu lista (como tuyo: sin «de»)
                safe->reclaimAsked = false;
            });
        }));
        return;
    }
    if (streams (*e) && host.openStreaming)
    {
        // Sin otra descarga aparte: la que ya se estaba precargando (o empieza ahora), por donde vaya
        const auto entry = *e;
        ++prepareToken; // (la precarga con espera, ya no: se pide ahora)
        juce::String url;
        juce::StringPairArray headers;
        lib.requestFor (entry, url, headers);
        host.previewPrepare (entry, url, headers, {});
        stopPreview(); // lo que se abre sustituye a la prueba (y el tema de antes vuelve un momento)
        host.openStreaming (entry, lib.me, url, headers); // (cierra esta ventana)
        return;
    }
    if (host.previewFile)
        if (const auto f = host.previewFile (*e); f.existsAsFile())
        {
            // Ya está bajada entera (se estaba escuchando o precargando): sin bajarla otra vez
            if (host.openedEntry) host.openedEntry (*e, lib.me);
            auto open = host.open;
            stopPreview();
            if (host.close) host.close();
            if (open) open (f);
            return;
        }
    if (host.cachedFile)
        if (const auto f = host.cachedFile (*e); f.existsAsFile())
        {
            // Ya se bajó otra vez (está guardada en este equipo): sin esperar
            if (host.openedEntry) host.openedEntry (*e, lib.me);
            auto open = host.open;
            stopPreview();
            if (host.close) host.close();
            if (open) open (f);
            return;
        }
    ++busy;
    updateButtons();
    setStatus (txt ("Descargando ") + e->name() + "...");
    const auto dest = host.tempFolder.getChildFile (e->owner).getChildFile (e->name());
    juce::Component::SafePointer<LibraryDialog> safe (this);
    const auto entry = *e;
    lib.download (*e, dest, [safe, dest, entry] (bool ok, juce::String error)
    {
        if (safe == nullptr) return;
        --safe->busy;
        safe->updateButtons();
        if (! ok) { safe->setStatus (txt ("No se pudo descargar. ") + error, true); return; }
        if (safe->host.cacheStore) safe->host.cacheStore (entry, dest);
        if (safe->host.openedEntry) safe->host.openedEntry (entry, safe->lib.me); // de dónde viene (para sus versiones)
        auto open = safe->host.open;
        safe->stopPreview(); // lo que se abre sustituye a la prueba (y el tema de antes vuelve un momento)
        if (safe->host.close) safe->host.close();
        if (open) open (dest);
    });
}

void LibraryDialog::doSave()
{
    if (! mine() || busy > 0) return;
    const int kind = formatKinds[juce::jmax (0, format.getSelectedItemIndex())];
    if (kind == 1 && host.prepareSession)
    {
        // Una sesión: antes, su sonido grabado (si se quiere y no está al día)
        juce::Component::SafePointer<LibraryDialog> safe (this);
        host.prepareSession (withSound.getToggleState(), host.soundFonts.isNotEmpty() ? carrySounds.getSelectedId() - 1 : -1, [safe] { if (safe != nullptr) safe->doSaveNow(); });
        return;
    }
    doSaveNow();
}

void LibraryDialog::doSaveNow()
{
    if (! mine() || busy > 0) return;
    const int kind = formatKinds[juce::jmax (0, format.getSelectedItemIndex())];
    auto name = juce::File::createLegalFileName (nameEditor.getText().trim());
    if (name.isEmpty()) { setStatus (txt ("Escribe un nombre."), true); return; }
    juce::MemoryBlock data;
    juce::String ext, why;
    if (! host.exportCurrent || ! host.exportCurrent (kind, data, ext, why) || data.getSize() == 0)
    {
        setStatus (why.isNotEmpty() ? why : txt ("No se pudo preparar el archivo."), true);
        return;
    }
    for (auto& known : library::extensionsOf (category))
        if (name.endsWithIgnoreCase (known))
            name = name.dropLastCharacters (known.length());
    name += ext;
    const auto base = baseFolder();
    const auto path = (base.isEmpty() ? juce::String() : base + "/") + name;
    juce::String sha;
    for (auto& e : files)
        if (e.path == path) sha = e.sha;

    juce::Component::SafePointer<LibraryDialog> safe (this);
    auto go = [safe, path, data, sha]
    {
        if (safe == nullptr) return;
        // Sin esperar: la subida sigue en segundo plano y la ventana se cierra ya
        if (safe->host.publishInBackground)
        {
            auto start = [safe, path, data, sha]
            {
                if (safe == nullptr) return;
                auto publish = safe->host.publishInBackground;
                auto close = safe->host.close;
                const auto me = safe->lib.me;
                safe->stopPreview();
                publish (me, path, data, sha);
                if (close) close();
            };
           #if JUCE_WASM
            // En la web no hay disco donde guardarlo mientras sube: se avisa antes
            juce::AlertWindow::showOkCancelBox (juce::MessageBoxIconType::WarningIcon, txt ("Publicar"),
                txt ("La subida puede tardar un rato y sigue en segundo plano (cómo va, en la barra de estado). Antes de subir se "
                     "guarda en este navegador: si cierras o recargas esta pestaña antes de que diga «Publicada», la próxima vez que "
                     "abras la aplicación en este mismo navegador te preguntará si subirla (en otro navegador o equipo, no).\n\n¿Continuar?"),
                txt ("Continuar"), txt ("Cancelar"), safe.getComponent(),
                juce::ModalCallbackFunction::create ([start] (int r) { if (r != 0) start(); }));
           #else
            start();
           #endif
            return;
        }
        ++safe->busy;
        safe->updateButtons();
        safe->setStatus (txt ("Guardando ") + path + "...");
        safe->lib.ensureRepo ([safe, path, data, sha] (bool ok, juce::String error)
        {
            if (safe == nullptr) return;
            if (! ok) { --safe->busy; safe->setStatus (error, true); safe->updateButtons(); return; }
            safe->lib.upload (path, data, sha, (sha.isEmpty() ? "Nuevo: " : "Cambiado: ") + path,
                              [safe, path] (bool done, juce::String, juce::String err)
            {
                if (safe == nullptr) return;
                safe->showUpload ({}, 0, 0);
                --safe->busy;
                if (! done) { safe->setStatus (txt ("No se pudo guardar. ") + err, true); safe->updateButtons(); return; }
                // Una obra: el enlace para escucharla, ya copiado
                if (library::categoryOfFile (path) == library::Category::Music)
                {
                    library::Entry e { safe->lib.me, path, {} };
                    juce::SystemClipboard::copyTextToClipboard (library::shareLink (e));
                    safe->setStatus (txt ("Publicada: ") + path + txt (". Enlace para escucharla copiado (pégalo donde quieras)."));
                }
                else
                    safe->setStatus (txt ("Guardado en tu espacio en Social: ") + path);
                safe->loadFiles();
            }, [safe, path] (juce::int64 sent, juce::int64 total)
            {
                if (safe != nullptr) safe->showUpload (path, sent, total);
            });
        });
    };
    if (sha.isEmpty()) { go(); return; }
    auto* w = new juce::AlertWindow (txt ("Ya existe"), txt ("Ya hay un «") + name + txt ("» en esa carpeta de tu espacio en Social. ¿Reemplazarlo?"),
                                     juce::MessageBoxIconType::QuestionIcon);
    w->addButton (txt ("Reemplazar"), 1);
    w->addButton (txt ("Cancelar"), 0, juce::KeyPress (juce::KeyPress::escapeKey));
    w->enterModalState (true, juce::ModalCallbackFunction::create ([go] (int r) { if (r == 1) go(); }), true);
}

void LibraryDialog::doNewFolder()
{
    if (! mine()) return;
    auto* w = new juce::AlertWindow (txt ("Nueva carpeta"),
                                     folder.isEmpty() ? txt ("Nombre de la carpeta:") : txt ("Nombre de la carpeta (dentro de «") + shownFolderName (folder) + txt ("»):"),
                                     juce::MessageBoxIconType::NoIcon);
    w->addTextEditor ("name", {});
    w->addButton (txt ("Crear"), 1, juce::KeyPress (juce::KeyPress::returnKey));
    w->addButton (txt ("Cancelar"), 0, juce::KeyPress (juce::KeyPress::escapeKey));
    juce::Component::SafePointer<LibraryDialog> safe (this);
    w->enterModalState (true, juce::ModalCallbackFunction::create ([safe, w] (int r)
    {
        if (safe == nullptr || r != 1) return;
        const auto name = juce::File::createLegalFileName (w->getTextEditorContents ("name").trim());
        if (name.isEmpty()) return;
        const auto base = safe->baseFolder();
        const auto path = (base.isEmpty() ? juce::String() : base + "/") + name;
        ++safe->busy;
        safe->updateButtons();
        safe->lib.ensureRepo ([safe, path] (bool ok, juce::String error)
        {
            if (safe == nullptr) return;
            if (! ok) { --safe->busy; safe->setStatus (error, true); safe->updateButtons(); return; }
            // Git no guarda carpetas vacías: se crea con una marca dentro
            const juce::String note = "Carpeta del espacio en Social de MIDI Score Recording Session\n";
            safe->lib.upload (path + "/" + library::Client::folderMarker, juce::MemoryBlock (note.toRawUTF8(), note.getNumBytesAsUTF8()),
                              {}, "Carpeta: " + path, [safe, path] (bool done, juce::String, juce::String err)
            {
                if (safe == nullptr) return;
                --safe->busy;
                if (! done) { safe->setStatus (txt ("No se pudo crear la carpeta. ") + err, true); safe->updateButtons(); return; }
                safe->folder = path;
                safe->setStatus (txt ("Carpeta creada: ") + path);
                safe->loadFiles();
            });
        });
    }), true);
    if (auto* ed = w->getTextEditor ("name")) ed->grabKeyboardFocus();
}

void LibraryDialog::doRemove()
{
    const auto* e = selectedFile();
    if (! mine()) return;
    if (e == nullptr)
    {
        // Una carpeta vacía (con sus subcarpetas vacías): se quitan sus marcas, de una vez
        if (folder.isEmpty() || ! folderIsEmpty (folder)) return;
        const auto gone = folder;
        auto* w = new juce::AlertWindow (txt ("Eliminar carpeta"), txt ("¿Quitar la carpeta vacía «") + shownFolderName (gone) + txt ("»?"),
                                         juce::MessageBoxIconType::QuestionIcon);
        w->addButton (txt ("Eliminar"), 1);
        w->addButton (txt ("Cancelar"), 0, juce::KeyPress (juce::KeyPress::escapeKey));
        juce::Component::SafePointer<LibraryDialog> safe (this);
        w->enterModalState (true, juce::ModalCallbackFunction::create ([safe, gone] (int r)
        {
            if (safe == nullptr || r != 1) return;
            ++safe->busy;
            safe->updateButtons();
            safe->lib.rewrite ([gone] (juce::String& p) { return ! p.startsWith (gone + "/"); }, "Quitar la carpeta " + gone,
                               [safe, gone] (bool ok, juce::String error)
            {
                if (safe == nullptr) return;
                --safe->busy;
                if (! ok) { safe->setStatus (txt ("No se pudo eliminar la carpeta. ") + error, true); safe->updateButtons(); return; }
                safe->applyLocally ([gone] (juce::String& p) { return p != gone && ! p.startsWith (gone + "/"); });
                safe->folder = {};
                safe->showCategory (safe->category);
                safe->setStatus (txt ("Carpeta eliminada: ") + safe->shownFolderName (gone));
            });
        }), true);
        return;
    }
    const auto path = e->path, sha = e->sha;
    auto* w = new juce::AlertWindow (txt ("Eliminar"), txt ("¿Quitar «") + path + txt ("» de tu espacio en Social?"), juce::MessageBoxIconType::WarningIcon);
    w->addButton (txt ("Eliminar"), 1);
    w->addButton (txt ("Cancelar"), 0, juce::KeyPress (juce::KeyPress::escapeKey));
    juce::Component::SafePointer<LibraryDialog> safe (this);
    w->enterModalState (true, juce::ModalCallbackFunction::create ([safe, path, sha] (int r)
    {
        if (safe == nullptr || r != 1) return;
        ++safe->busy;
        safe->updateButtons();
        safe->lib.remove (path, sha, [safe, path] (bool ok, juce::String error)
        {
            if (safe == nullptr) return;
            --safe->busy;
            if (! ok) { safe->setStatus (txt ("No se pudo eliminar. ") + error, true); safe->updateButtons(); return; }
            safe->setStatus (txt ("Eliminado: ") + path);
            safe->loadFiles();
        });
    }), true);
}

void LibraryDialog::askName (const juce::String& heading, const juce::String& message, const juce::String& initial,
                             std::function<void (juce::String)> done)
{
    auto* w = new juce::AlertWindow (heading, message, juce::MessageBoxIconType::NoIcon);
    w->addTextEditor ("name", initial);
    w->addButton (txt ("Aceptar"), 1, juce::KeyPress (juce::KeyPress::returnKey));
    w->addButton (txt ("Cancelar"), 0, juce::KeyPress (juce::KeyPress::escapeKey));
    w->enterModalState (true, juce::ModalCallbackFunction::create ([w, done] (int r)
    {
        if (r != 1) return;
        const auto name = juce::File::createLegalFileName (w->getTextEditorContents ("name").trim());
        if (name.isNotEmpty()) done (name);
    }), true);
    if (auto* ed = w->getTextEditor ("name")) { ed->grabKeyboardFocus(); ed->selectAll(); }
}

void LibraryDialog::doRename()
{
    if (! mine() || busy > 0) return;
    juce::Component::SafePointer<LibraryDialog> safe (this);
    // Mover en GitHub = un cambio con las rutas nuevas (sin volver a subir nada)
    auto run = [safe] (std::function<bool (juce::String&)> change, juce::String message, juce::String done, juce::String newFolder)
    {
        if (safe == nullptr) return;
        ++safe->busy;
        safe->updateButtons();
        safe->setStatus (txt ("Renombrando..."));
        safe->lib.rewrite (change, message, [safe, change, done, newFolder] (bool ok, juce::String error)
        {
            if (safe == nullptr) return;
            --safe->busy;
            if (! ok) { safe->setStatus (txt ("No se pudo renombrar. ") + error, true); safe->updateButtons(); return; }
            // Se cambia aquí lo que ya se tenía (GitHub puede tardar un poco en dar la lista nueva)
            safe->applyLocally (change);
            if (newFolder.isNotEmpty()) safe->folder = newFolder;
            safe->showCategory (safe->category);
            safe->setStatus (done);
        });
    };
    if (const auto* e = selectedFile())
    {
        const auto oldPath = e->path;
        const auto ext = "." + oldPath.fromLastOccurrenceOf (".", false, false);
        const auto dir = e->folder();
        askName (txt ("Renombrar"), txt ("Nombre nuevo de «") + e->name() + "»:", e->name().upToLastOccurrenceOf (".", false, false),
                 [safe, run, oldPath, ext, dir] (juce::String name)
        {
            if (safe == nullptr) return;
            if (! name.endsWithIgnoreCase (ext)) name += ext;
            const auto newPath = (dir.isEmpty() ? juce::String() : dir + "/") + name;
            for (auto& f : safe->files)
                if (f.path == newPath) { safe->setStatus (txt ("Ya hay un archivo con ese nombre ahí."), true); return; }
            run ([oldPath, newPath] (juce::String& p) { if (p == oldPath) p = newPath; return true; },
                 "Renombrar " + oldPath + " a " + newPath, txt ("Renombrado: ") + name, {});
        });
        return;
    }
    if (folder.isEmpty()) return;
    const auto oldFolder = folder;
    const auto parent = oldFolder.containsChar ('/') ? oldFolder.upToLastOccurrenceOf ("/", false, false) : juce::String();
    askName (txt ("Renombrar carpeta"), txt ("Nombre nuevo de la carpeta «") + shownFolderName (oldFolder) + "»:",
             oldFolder.fromLastOccurrenceOf ("/", false, false),
             [safe, run, oldFolder, parent] (juce::String name)
    {
        if (safe == nullptr) return;
        const auto newFolder = (parent.isEmpty() ? juce::String() : parent + "/") + name;
        if (newFolder == oldFolder) return;
        if (safe->folders.contains (newFolder)) { safe->setStatus (txt ("Ya hay una carpeta con ese nombre ahí."), true); return; }
        run ([oldFolder, newFolder] (juce::String& p) { if (p.startsWith (oldFolder + "/")) p = newFolder + p.substring (oldFolder.length()); return true; },
             "Renombrar la carpeta " + oldFolder + " a " + newFolder, txt ("Carpeta renombrada: ") + name, newFolder);
    });
}

void LibraryDialog::rate (int n)
{
    const auto* e = selectedFile();
    if (e == nullptr || ! lib.canWrite() || e->owner == lib.me) return;
    const auto key = e->key();
    auto mineNow = myRatings;
    if (n > 0) mineNow[key] = n;
    else mineNow.erase (key);
    stars->value = n; // se ve ya; si no se puede guardar, vuelve a como estaba
    stars->repaint();
    saveRatings (mineNow, true);
}

void LibraryDialog::saveRatings (std::map<juce::String, int> mineNow, bool retry)
{
    auto* o = new juce::DynamicObject();
    for (auto& [k, v] : mineNow)
        o->setProperty (k, v);
    const auto json = juce::JSON::toString (juce::var (o));
    ++busy;
    updateButtons();
    setStatus (txt ("Guardando tu valoración..."));
    juce::Component::SafePointer<LibraryDialog> safe (this);
    lib.ensureRepo ([safe, json, mineNow, retry] (bool ok, juce::String error)
    {
        if (safe == nullptr) return;
        if (! ok) { --safe->busy; safe->setStatus (error, true); safe->updateButtons(); return; }
        safe->lib.upload (library::Client::ratingsFile, juce::MemoryBlock (json.toRawUTF8(), json.getNumBytesAsUTF8()),
                          safe->myRatingsSha, juce::String::fromUTF8 ("Valoraciones"),
                          [safe, mineNow, retry] (bool done, juce::String sha, juce::String err)
        {
            if (safe == nullptr) return;
            --safe->busy;
            if (! done && retry)
            {
                // Lo más normal: el archivo cambió (otro aparato, o GitHub iba con retraso). Se lee
                // de nuevo para tener su versión y se vuelve a guardar, una vez.
                safe->lib.ratingsOf (safe->lib.me, [safe, mineNow] (std::map<juce::String, int>, juce::String freshSha)
                {
                    if (safe == nullptr) return;
                    safe->myRatingsSha = freshSha;
                    safe->saveRatings (mineNow, false);
                });
                return;
            }
            if (! done)
            {
                safe->setStatus (txt ("No se pudo guardar la valoración. ") + err, true);
                safe->updateButtons(); // las estrellas vuelven a lo guardado
                return;
            }
            safe->myRatings = mineNow;
            safe->myRatingsSha = sha;
            safe->myRatingsSavedAt = juce::Time::getMillisecondCounter();
            safe->setStatus (txt ("Valoración guardada."));
            safe->loadRatings();
            safe->updateButtons();
        });
    });
}
//==============================================================================
void LibraryDialog::fetch (const library::Entry& e, std::function<void (bool, juce::File, juce::String)> done)
{
    const auto dest = host.tempFolder.getChildFile (e.owner).getChildFile (e.name());
    const auto key = dest.getFullPathName();
    if (dest.existsAsFile() && e.sha.isNotEmpty() && downloadedSha[key] == e.sha)
    {
        done (true, dest, {});
        return;
    }
    juce::Component::SafePointer<LibraryDialog> safe (this);
    const auto sha = e.sha;
    lib.download (e, dest, [safe, dest, key, sha, done] (bool ok, juce::String error)
    {
        if (safe == nullptr) return;
        if (ok) safe->downloadedSha[key] = sha;
        done (ok, dest, error);
    });
}

void LibraryDialog::showUpload (const juce::String& path, juce::int64 sent, juce::int64 total)
{
    // Cuánto se ha subido (una obra con su sonido grabado son varios MB): la barra, en el sitio del texto
    if (path.isEmpty() || total <= 0)
    {
        previewBar->info = {};
        previewBar->setVisible (false);
        status.setVisible (true);
        return;
    }
    auto mb = [] (juce::int64 b) { return juce::String ((double) b / (1024.0 * 1024.0), 1).replaceCharacter ('.', ','); };
    const double f = juce::jlimit (0.0, 1.0, (double) sent / (double) total);
    previewBar->info.active = true;
    previewBar->info.loaded = previewBar->info.buffered = previewBar->info.played = f;
    previewBar->info.text = (sent >= total ? txt ("Subido; GitHub lo está guardando...") : txt ("Subiendo... ") + juce::String (juce::roundToInt (f * 100.0)) + " %")
                            + " (" + mb (sent) + txt (" de ") + mb (total) + " MB)";
    status.setVisible (false);
    previewBar->setVisible (true);
    previewBar->repaint();
}

void LibraryDialog::selectionChangedForPreview()
{
    if (mode != Mode::Open)
        return;
    // Otra cosa elegida: deja de sonar lo que sonaba; si es otra obra, suena esa (como en un reproductor:
    // se está escuchando, y la barra dice cómo va mientras llega)
    const bool wasPlaying = playing;
    if (playing)
    {
        playing = false;
        if (host.endPreview) host.endPreview();
        playButton.setButtonText (txt ("Escuchar"));
        updateButtons();
    }
    const auto* chosen = selectedFile();
    if (wasPlaying && chosen != nullptr && library::categoryOfFile (chosen->path) == library::Category::Music)
    {
        togglePlay();
        return;
    }
    // Una obra (.session): se empieza a bajar ya (precarga), para que al darle a Escuchar suene antes.
    // Hasta que pueda sonar, el botón queda apagado (desde ya)
    updateButtons();
    prepareSelected();
    if (! listenReady && ! isTimerRunning()) startTimer (150);
    // Un tema: se pone al momento (con un poco de espera, para que recorrer la lista con las
    // flechas no descargue cada uno de los que se pasan)
    const auto* e = selectedFile();
    if (e == nullptr || library::categoryOfFile (e->path) != library::Category::Themes || ! host.previewTheme)
        return;
    const int token = ++previewToken;
    const auto entry = *e;
    juce::Component::SafePointer<LibraryDialog> safe (this);
    juce::Timer::callAfterDelay (220, [safe, token, entry]
    {
        if (safe == nullptr || token != safe->previewToken) return;
        safe->fetch (entry, [safe, token] (bool ok, juce::File f, juce::String error)
        {
            if (safe == nullptr || token != safe->previewToken) return;
            if (! ok) { safe->setStatus (txt ("No se pudo descargar. ") + error, true); return; }
            safe->setStatus (txt ("Probando el tema (se queda solo si pulsas Abrir)"));
            safe->host.previewTheme (f);
        });
    });
}

bool LibraryDialog::streams (const library::Entry& e) const
{
    return e.path.endsWithIgnoreCase (".session") && host.previewPrepare && host.previewListen;
}

void LibraryDialog::prepareSelected()
{
    const auto* e = selectedFile();
    if (e == nullptr || ! streams (*e))
        return;
    // Con un poco de espera: recorrer la lista con las flechas no baja cada una de las que se pasan
    const int token = ++prepareToken;
    const auto entry = *e;
    juce::Component::SafePointer<LibraryDialog> safe (this);
    juce::Timer::callAfterDelay (350, [safe, token, entry]
    {
        if (safe == nullptr || token != safe->prepareToken) return;
        juce::String url;
        juce::StringPairArray headers;
        safe->lib.requestFor (entry, url, headers);
        safe->host.previewPrepare (entry, url, headers, safe->lib.publicUrl (entry));
        if (! safe->isTimerRunning()) safe->startTimer (150); // la barra: cómo va la precarga
    });
}

void LibraryDialog::togglePlay()
{
    if (playing)
    {
        stopPreview();
        return;
    }
    const auto* e = selectedFile();
    if (e != nullptr && streams (*e))
    {
        // A trozos: suena en cuanto hay bastante (y se ve su partitura con su tema)
        ++prepareToken; // (la precarga con espera, ya no: se pide ahora)
        juce::String url, state;
        juce::StringPairArray headers;
        lib.requestFor (*e, url, headers);
        host.previewPrepare (*e, url, headers, lib.publicUrl (*e));
        if (! host.previewListen (*e, state))
        {
            setStatus (state.isNotEmpty() ? state : txt ("No se puede escuchar."), true);
            return;
        }
        playing = true;
        playButton.setButtonText (juce::String::fromUTF8 ("\xe2\x96\xa0 ") + txt ("Parar"));
        setStatus ({}); // cómo va, en la barra
        updateButtons();
        startTimer (150);
        return;
    }
    if (e == nullptr || ! host.previewPlay) return;
    const int token = ++previewToken;
    ++busy;
    updateButtons();
    setStatus (txt ("Descargando ") + e->name() + "...");
    juce::Component::SafePointer<LibraryDialog> safe (this);
    fetch (*e, [safe, token] (bool ok, juce::File f, juce::String error)
    {
        if (safe == nullptr) return;
        --safe->busy;
        safe->updateButtons();
        if (token != safe->previewToken) return;
        if (! ok) { safe->setStatus (txt ("No se pudo descargar. ") + error, true); return; }
        juce::String why;
        if (! safe->host.previewPlay (f, why))
        {
            safe->setStatus (why.isNotEmpty() ? why : txt ("No se puede escuchar."), true);
            return;
        }
        safe->playing = true;
        safe->playButton.setButtonText (juce::String::fromUTF8 ("\xe2\x96\xa0 ") + txt ("Parar"));
        safe->setStatus (why.isNotEmpty() ? why : txt ("Sonando (sin abrirlo)")); // con qué suena
        safe->updateButtons();
        safe->startTimer (400);
    });
}

void LibraryDialog::stopPreview()
{
    ++previewToken; // lo que se estuviera descargando para probar, ya no
    playing = false;
    if (host.endPreview) host.endPreview();
    playButton.setButtonText (txt ("Escuchar"));
    updateButtons();
}

void LibraryDialog::timerCallback()
{
    // La barra: lo bajado, lo listo para sonar y por dónde va
    if (host.previewInfo)
    {
        const auto info = host.previewInfo();
        if (info.active != previewBar->info.active || info.text != previewBar->info.text || std::abs (info.played - previewBar->info.played) > 0.001
            || std::abs (info.loaded - previewBar->info.loaded) > 0.001 || std::abs (info.buffered - previewBar->info.buffered) > 0.001)
        {
            previewBar->info = info;
            previewBar->setVisible (info.active);
            previewBar->repaint();
        }
        // «Escuchar» se enciende en cuanto la elegida puede sonar
        const auto* e = selectedFile();
        const bool ready = e == nullptr || ! streams (*e) || ! host.previewReady || host.previewReady (*e);
        if (ready != listenReady)
            updateButtons();
        if (! info.active && ! playing && listenReady)
            stopTimer();
    }
    else if (! playing)
        stopTimer();
    // Terminó de sonar sola: el botón vuelve a «Escuchar» (y el tema de una sesión, al de antes)
    if (playing && host.previewSounding && ! host.previewSounding())
        stopPreview();
}
} // namespace ss
