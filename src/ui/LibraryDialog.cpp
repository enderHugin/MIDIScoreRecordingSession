// LibraryDialog.cpp
#include "LibraryDialog.h"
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
        const bool me = u == owner.lib.me;
        g.setColour (selected ? juce::Colours::white : juce::Colours::black);
        g.setFont (juce::FontOptions (14.0f, me ? juce::Font::bold : juce::Font::plain));
        g.drawText (u, 8, 0, w - 8, h, juce::Justification::centredLeft, true);
        g.setFont (juce::FontOptions (12.0f));
        g.setColour (selected ? juce::Colours::white.withAlpha (0.7f) : juce::Colour (0xff808080));
        g.drawText (me ? txt ("tú") : txt ("solo lectura"), 0, 0, w - 6, h, juce::Justification::centredRight);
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
    int getNumRows() override { return owner.folders.size() + 1; }
    void paintListBoxItem (int row, juce::Graphics& g, int w, int h, bool selected) override
    {
        if (selected) g.fillAll (style::selectionColour());
        g.setColour (selected ? juce::Colours::white : juce::Colours::black);
        g.setFont (juce::FontOptions (14.0f, row == 0 ? juce::Font::italic : juce::Font::plain));
        if (row == 0)
        {
            g.drawText (txt ("(todas)"), 8, 0, w - 8, h, juce::Justification::centredLeft, true);
            return;
        }
        const auto& f = owner.folders[row - 1];
        const int depth = f.retainCharacters ("/").length();
        g.drawText (f.fromLastOccurrenceOf ("/", false, false), 8 + depth * 14, 0, w - 8 - depth * 14, h,
                    juce::Justification::centredLeft, true);
    }
    void selectedRowsChanged (int row) override
    {
        owner.folder = row <= 0 ? juce::String() : owner.folders[row - 1];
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
        g.setColour (selected ? juce::Colours::white : juce::Colours::black);
        g.setFont (juce::FontOptions (14.0f));
        // Con «(todas)», la carpeta delante del nombre
        const auto label = owner.folder.isEmpty() ? e.path : e.name();
        g.drawText (label, 8, 0, w - 170, h, juce::Justification::centredLeft, true);
        const auto it = owner.ratings.find (e.key());
        g.setFont (juce::FontOptions (13.0f));
        if (it != owner.ratings.end() && it->second.count > 0)
        {
            g.setColour (selected ? juce::Colour (0xffffd257) : juce::Colour (0xffc88a00));
            paintStars (g, { (float) w - 160.0f, 3.0f, 78.0f, (float) h - 6.0f }, juce::roundToInt (it->second.average),
                        selected ? juce::Colour (0xffffd257) : juce::Colour (0xffd89a00), juce::Colour (0xff909090));
            g.setColour (selected ? juce::Colours::white : juce::Colour (0xff505050));
            g.drawText (juce::String (it->second.average, 1) + " (" + juce::String (it->second.count) + ")", w - 78, 0, 72, h,
                        juce::Justification::centredRight);
        }
        else
        {
            g.setColour (selected ? juce::Colours::white.withAlpha (0.7f) : juce::Colour (0xff909090));
            g.drawText (txt ("sin valorar"), w - 160, 0, 154, h, juce::Justification::centredRight);
        }
    }
    void selectedRowsChanged (int) override
    {
        if (auto* e = owner.selectedFile(); e != nullptr && owner.mode == Mode::Save && owner.mine())
            owner.nameEditor.setText (e->name().upToLastOccurrenceOf (".", false, false), false);
        owner.updateButtons();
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

    auto label = [this] (juce::Label& l, const juce::String& text, bool bold = false, float size = 14.0f)
    {
        l.setText (text, juce::dontSendNotification);
        l.setFont (juce::FontOptions (size, bold ? juce::Font::bold : juce::Font::plain));
        addAndMakeVisible (l);
    };
    label (title, mode == Mode::Open ? txt ("Abrir de la biblioteca compartida") : txt ("Guardar en la biblioteca compartida"), true, 16.0f);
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
        l->setRowHeight (24);
        l->setColour (juce::ListBox::backgroundColourId, juce::Colours::white);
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
            txt ("Tu cuenta de GitHub: para guardar en tu biblioteca, crear carpetas y valorar las de otros"));
    button (refresh, txt ("Actualizar"), [this] { loadUsers(); });
    button (newFolder, txt ("Nueva carpeta..."), [this] { doNewFolder(); }, txt ("Una carpeta nueva en tu biblioteca (dentro de la elegida)"));
    button (removeButton, txt ("Eliminar"), [this] { doRemove(); }, txt ("Quitar el archivo elegido de tu biblioteca"));
    button (action, mode == Mode::Open ? txt ("Abrir") : txt ("Guardar aquí"), [this] { mode == Mode::Open ? doOpen() : doSave(); });
    button (cancel, txt ("Cerrar"), [this] { if (host.close) host.close(); });

    nameEditor.setText (host.suggestedName ? host.suggestedName() : juce::String());
    nameEditor.onReturnKey = [this] { doSave(); };
    format.addItemList ({ txt ("MIDI (.mid)"), txt ("Sesión completa (.session)"), txt ("El tema actual (.tema)") }, 1);
    format.setSelectedItemIndex (juce::jlimit (0, 2, host.initialFormat), juce::dontSendNotification);
    format.setTooltip (txt ("MIDI: lo abre cualquier programa. Sesión: con todo (letra, marcas, instrumentos, efectos...). "
                            "Tema: los colores, la forma y la imagen de fondo, para que otros lo usen"));
    addAndMakeVisible (nameEditor);
    addAndMakeVisible (format);
    nameLabel.setVisible (mode == Mode::Save);
    nameEditor.setVisible (mode == Mode::Save);
    format.setVisible (mode == Mode::Save);

    stars->onRate = [this] (int n) { rate (n); };
    stars->setTooltip (txt ("Valora el archivo elegido (de otro usuario). Clic en la misma estrella: quitar la valoración"));
    addAndMakeVisible (*stars);

    setWantsKeyboardFocus (true);
    updateButtons();
}

LibraryDialog::~LibraryDialog()
{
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
            safe->setStatus (error + txt (" Sigues pudiendo abrir (solo lectura)."), true);
        }
        safe->loadUsers();
    });
}

void LibraryDialog::paint (juce::Graphics& g)
{
    g.fillAll (style::windowFace());
}

void LibraryDialog::resized()
{
    auto r = getLocalBounds().reduced (12);
    auto top = r.removeFromTop (28);
    connect.setBounds (top.removeFromRight (120).reduced (0, 1));
    top.removeFromRight (8);
    title.setBounds (top.removeFromLeft (360));
    account.setBounds (top);
    r.removeFromTop (8);

    auto bottom = r.removeFromBottom (30);
    cancel.setBounds (bottom.removeFromRight (100));
    bottom.removeFromRight (8);
    action.setBounds (bottom.removeFromRight (120));
    bottom.removeFromRight (16);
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
    removeButton.setBounds (tools.removeFromLeft (90));
    stars->setBounds (tools.removeFromRight (130).withSizeKeepingCentre (130, 24));
    starsLabel.setBounds (tools.removeFromRight (110));
    if (mode == Mode::Save)
    {
        r.removeFromBottom (4);
        status.setBounds (r.removeFromBottom (22));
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
    account.setText (lib.canWrite() ? txt ("Conectado como ") + lib.me
                                    : txt ("Sin cuenta: puedes abrir y ver (solo lectura)"), juce::dontSendNotification);
    connect.setButtonText (lib.canWrite() ? txt ("Cuenta...") : txt ("Conectar..."));
    const auto* e = selectedFile();
    newFolder.setEnabled (mine() && busy == 0);
    removeButton.setEnabled (mine() && e != nullptr && busy == 0);
    action.setEnabled (busy == 0 && (mode == Mode::Open ? e != nullptr : mine()));
    filesHead.setText (user.isEmpty() ? txt ("Archivos")
                       : mine() ? txt ("Archivos de tu biblioteca")
                                : txt ("Archivos de ") + user + txt (" (solo lectura)"), juce::dontSendNotification);
    const bool canRate = lib.canWrite() && e != nullptr && e->owner != lib.me && busy == 0;
    stars->setEnabled (canRate);
    const auto it = e != nullptr ? myRatings.find (e->key()) : myRatings.end();
    stars->value = it != myRatings.end() ? it->second : 0;
    stars->repaint();
    if (mode == Mode::Save && mine() && status.getText().startsWith (txt ("Para guardar")))
        setStatus ({});
    if (mode == Mode::Save && ! mine() && busy == 0 && status.getText().isEmpty())
        setStatus (lib.canWrite() ? txt ("Para guardar, elige tu biblioteca (arriba a la izquierda).")
                                  : txt ("Para guardar, conecta tu cuenta de GitHub (Conectar...)."));
}

void LibraryDialog::loadUsers()
{
    ++busy;
    setStatus (txt ("Buscando bibliotecas..."));
    updateButtons();
    juce::Component::SafePointer<LibraryDialog> safe (this);
    lib.listUsers ([safe] (juce::StringArray found, juce::String error)
    {
        if (safe == nullptr) return;
        --safe->busy;
        safe->users = found;
        safe->usersList.updateContent();
        safe->usersList.repaint();
        if (error.isNotEmpty()) safe->setStatus (error, true);
        else safe->setStatus (found.isEmpty() ? txt ("Todavía no hay bibliotecas. Conecta tu cuenta y guarda algo para empezar la tuya.")
                                              : juce::String());
        int row = safe->users.indexOf (safe->user);
        if (row < 0) row = 0;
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
    filter();
    foldersList.updateContent();
    ++busy;
    setStatus (txt ("Leyendo la biblioteca de ") + user + "...");
    updateButtons();
    juce::Component::SafePointer<LibraryDialog> safe (this);
    const auto who = user;
    lib.listFiles (who, [safe, who] (std::vector<library::Entry> found, juce::StringArray dirs, juce::String error)
    {
        if (safe == nullptr) return;
        --safe->busy;
        if (who != safe->user) { safe->updateButtons(); return; }  // ya se eligió otro
        safe->files = std::move (found);
        safe->folders = dirs;
        safe->foldersList.updateContent();
        const int f = safe->folders.indexOf (safe->folder);
        safe->foldersList.selectRow (f >= 0 ? f + 1 : 0);
        safe->filter();
        if (error.isNotEmpty()) safe->setStatus (error, true);
        else safe->setStatus (safe->files.empty() ? (safe->mine() ? txt ("Tu biblioteca está vacía.") : txt ("No tiene archivos."))
                                                  : juce::String (safe->files.size()) + txt (" archivos"));
        safe->updateButtons();
    });
}

void LibraryDialog::loadRatings()
{
    // Las estrellas de cada archivo: la media de lo que le han dado todos los usuarios
    auto all = std::make_shared<std::map<juce::String, std::map<juce::String, int>>>();
    auto pending = std::make_shared<int> (users.size());
    if (users.isEmpty()) return;
    juce::Component::SafePointer<LibraryDialog> safe (this);
    for (auto& u : users)
        lib.ratingsOf (u, [safe, u, all, pending] (std::map<juce::String, int> given, juce::String sha)
        {
            if (safe == nullptr) return;
            (*all)[u] = given;
            if (u == safe->lib.me)
            {
                safe->myRatings = given;
                safe->myRatingsSha = sha;
            }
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

void LibraryDialog::filter()
{
    shown.clear();
    for (auto& e : files)
        if (folder.isEmpty() || e.folder() == folder)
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
        txt ("Para guardar en tu biblioteca y valorar las de otros, hace falta un token de GitHub "
             "(una clave que tú creas y puedes borrar cuando quieras).\n\n"
             "1. Pulsa «Crear token en GitHub» (se abre la página, ya con el permiso public_repo marcado).\n"
             "2. Abajo del todo, «Generate token», y copia el código (empieza por ghp_).\n"
             "3. Pégalo aquí y pulsa «Conectar».\n\n"
             "Se guarda solo en este equipo (en la web, en este navegador). Tu biblioteca será el repositorio público "
             "«msrs-biblioteca» de tu cuenta; se crea la primera vez que guardes."),
        juce::MessageBoxIconType::NoIcon);
    w->addTextEditor ("token", lib.token, "Token:", true);
    w->addButton (txt ("Conectar"), 1, juce::KeyPress (juce::KeyPress::returnKey));
    w->addButton (txt ("Crear token en GitHub"), 2);
    if (lib.token.isNotEmpty())
        w->addButton (txt ("Desconectar"), 3);
    w->addButton (txt ("Cancelar"), 0, juce::KeyPress (juce::KeyPress::escapeKey));
    w->setAlwaysOnTop (true);
    juce::Component::SafePointer<LibraryDialog> safe (this);
    w->enterModalState (true, juce::ModalCallbackFunction::create ([safe, w] (int r)
    {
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
            safe->user = login;
            safe->setStatus (txt ("Conectado como ") + login + ".");
            safe->loadUsers();
        });
    }), true);
    if (auto* ed = w->getTextEditor ("token")) ed->grabKeyboardFocus();
}

void LibraryDialog::doOpen()
{
    const auto* e = selectedFile();
    if (e == nullptr || busy > 0) return;
    ++busy;
    updateButtons();
    setStatus (txt ("Descargando ") + e->name() + "...");
    const auto dest = host.tempFolder.getChildFile (e->owner).getChildFile (e->name());
    juce::Component::SafePointer<LibraryDialog> safe (this);
    lib.download (*e, dest, [safe, dest] (bool ok, juce::String error)
    {
        if (safe == nullptr) return;
        --safe->busy;
        safe->updateButtons();
        if (! ok) { safe->setStatus (txt ("No se pudo descargar. ") + error, true); return; }
        auto open = safe->host.open;
        if (safe->host.close) safe->host.close();
        if (open) open (dest);
    });
}

void LibraryDialog::doSave()
{
    if (! mine() || busy > 0) return;
    const int kind = format.getSelectedItemIndex();
    auto name = juce::File::createLegalFileName (nameEditor.getText().trim());
    if (name.isEmpty()) { setStatus (txt ("Escribe un nombre."), true); return; }
    const auto ext = kind == 0 ? juce::String (".mid") : kind == 1 ? juce::String (".session") : juce::String (".tema");
    if (! name.endsWithIgnoreCase (ext))
        name = name.upToLastOccurrenceOf (".mid", false, true).upToLastOccurrenceOf (".session", false, true)
                   .upToLastOccurrenceOf (".tema", false, true) + ext;
    const auto path = (folder.isEmpty() ? juce::String() : folder + "/") + name;

    juce::MemoryBlock data;
    if (! host.exportCurrent || ! host.exportCurrent (kind, data) || data.getSize() == 0)
    {
        setStatus (txt ("No se pudo preparar el archivo."), true);
        return;
    }
    juce::String sha;
    for (auto& e : files)
        if (e.path == path) sha = e.sha;

    juce::Component::SafePointer<LibraryDialog> safe (this);
    auto go = [safe, path, data, sha]
    {
        if (safe == nullptr) return;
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
                --safe->busy;
                if (! done) { safe->setStatus (txt ("No se pudo guardar. ") + err, true); safe->updateButtons(); return; }
                safe->setStatus (txt ("Guardado en tu biblioteca: ") + path);
                safe->loadFiles();
            });
        });
    };
    if (sha.isEmpty()) { go(); return; }
    auto* w = new juce::AlertWindow (txt ("Ya existe"), txt ("Ya hay un «") + name + txt ("» en esa carpeta de tu biblioteca. ¿Reemplazarlo?"),
                                     juce::MessageBoxIconType::QuestionIcon);
    w->addButton (txt ("Reemplazar"), 1);
    w->addButton (txt ("Cancelar"), 0, juce::KeyPress (juce::KeyPress::escapeKey));
    w->setAlwaysOnTop (true);
    w->enterModalState (true, juce::ModalCallbackFunction::create ([go] (int r) { if (r == 1) go(); }), true);
}

void LibraryDialog::doNewFolder()
{
    if (! mine()) return;
    auto* w = new juce::AlertWindow (txt ("Nueva carpeta"),
                                     folder.isEmpty() ? txt ("Nombre de la carpeta:") : txt ("Nombre de la carpeta (dentro de «") + folder + txt ("»):"),
                                     juce::MessageBoxIconType::NoIcon);
    w->addTextEditor ("name", {});
    w->addButton (txt ("Crear"), 1, juce::KeyPress (juce::KeyPress::returnKey));
    w->addButton (txt ("Cancelar"), 0, juce::KeyPress (juce::KeyPress::escapeKey));
    w->setAlwaysOnTop (true);
    juce::Component::SafePointer<LibraryDialog> safe (this);
    w->enterModalState (true, juce::ModalCallbackFunction::create ([safe, w] (int r)
    {
        if (safe == nullptr || r != 1) return;
        const auto name = juce::File::createLegalFileName (w->getTextEditorContents ("name").trim());
        if (name.isEmpty()) return;
        const auto path = (safe->folder.isEmpty() ? juce::String() : safe->folder + "/") + name;
        ++safe->busy;
        safe->updateButtons();
        safe->lib.ensureRepo ([safe, path] (bool ok, juce::String error)
        {
            if (safe == nullptr) return;
            if (! ok) { --safe->busy; safe->setStatus (error, true); safe->updateButtons(); return; }
            // Git no guarda carpetas vacías: se crea con una marca dentro
            const juce::String note = "Carpeta de la biblioteca de MIDI Score Recording Session\n";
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
    if (e == nullptr || ! mine()) return;
    const auto path = e->path, sha = e->sha;
    auto* w = new juce::AlertWindow (txt ("Eliminar"), txt ("¿Quitar «") + path + txt ("» de tu biblioteca?"), juce::MessageBoxIconType::WarningIcon);
    w->addButton (txt ("Eliminar"), 1);
    w->addButton (txt ("Cancelar"), 0, juce::KeyPress (juce::KeyPress::escapeKey));
    w->setAlwaysOnTop (true);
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

void LibraryDialog::rate (int n)
{
    const auto* e = selectedFile();
    if (e == nullptr || ! lib.canWrite() || e->owner == lib.me) return;
    const auto key = e->key();
    auto mineNow = myRatings;
    if (n > 0) mineNow[key] = n;
    else mineNow.erase (key);
    auto* o = new juce::DynamicObject();
    for (auto& [k, v] : mineNow)
        o->setProperty (k, v);
    const auto json = juce::JSON::toString (juce::var (o));
    ++busy;
    updateButtons();
    setStatus (txt ("Guardando tu valoración..."));
    juce::Component::SafePointer<LibraryDialog> safe (this);
    lib.ensureRepo ([safe, json, mineNow] (bool ok, juce::String error)
    {
        if (safe == nullptr) return;
        if (! ok) { --safe->busy; safe->setStatus (error, true); safe->updateButtons(); return; }
        safe->lib.upload (library::Client::ratingsFile, juce::MemoryBlock (json.toRawUTF8(), json.getNumBytesAsUTF8()),
                          safe->myRatingsSha, juce::String::fromUTF8 ("Valoraciones"),
                          [safe, mineNow] (bool done, juce::String sha, juce::String err)
        {
            if (safe == nullptr) return;
            --safe->busy;
            if (! done) { safe->setStatus (txt ("No se pudo guardar la valoración. ") + err, true); safe->updateButtons(); return; }
            safe->myRatings = mineNow;
            safe->myRatingsSha = sha;
            safe->setStatus (txt ("Valoración guardada."));
            safe->loadRatings();
            safe->updateButtons();
        });
    });
}
} // namespace ss
