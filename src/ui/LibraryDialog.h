// LibraryDialog.h
#pragma once
#include "Library.h"
#include <juce_gui_basics/juce_gui_basics.h>

namespace ss
{
/** Ventana de la biblioteca compartida, como un diálogo de abrir/guardar: a la izquierda los usuarios
    (tú primero), en medio sus carpetas, a la derecha los archivos con sus estrellas. Lo tuyo se puede
    cambiar; lo de los demás, solo abrir y valorar. */
class LibraryDialog : public juce::Component
{
public:
    enum class Mode { Open, Save };

    struct Host
    {
        std::function<juce::String()> loadToken;
        std::function<void (const juce::String&)> saveToken;
        /** Abrir un archivo descargado (después de preguntar si guardar lo actual). */
        std::function<void (const juce::File&)> open;
        /** Lo actual como archivo: midi = true, .mid; si no, sesión. Nombre sugerido. */
        /** kind: 0 = MIDI (.mid), 1 = sesión (.session), 2 = el tema actual (.tema). */
        std::function<bool (int kind, juce::MemoryBlock& out)> exportCurrent;
        int initialFormat = 0;
        std::function<juce::String()> suggestedName;
        std::function<void()> close;
        juce::File tempFolder;
    };

    LibraryDialog (Mode, Host);
    ~LibraryDialog() override;

    void resized() override;
    void paint (juce::Graphics&) override;
    bool keyPressed (const juce::KeyPress&) override;

    /** Para pruebas: otra dirección de la API (un servidor de mentira). */
    library::Client& client() { return lib; }
    void start();

private:
    class UsersModel;
    class FoldersModel;
    class FilesModel;
    class Stars;

    Mode mode;
    Host host;
    library::Client lib;

    juce::StringArray users;
    juce::String user;                       // el que se ve
    std::vector<library::Entry> files;       // del usuario que se ve
    juce::StringArray folders;
    juce::String folder;                     // la carpeta que se ve ("" = todas)
    std::vector<const library::Entry*> shown;
    std::map<juce::String, library::Rating> ratings;     // «dueño/ruta» -> media de todos
    std::map<juce::String, int> myRatings;
    juce::String myRatingsSha;
    int busy = 0;

    juce::Label title, account, usersHead, foldersHead, filesHead, status, nameLabel, starsLabel;
    juce::TextButton connect, refresh, newFolder, removeButton, action, cancel;
    juce::TextEditor nameEditor;
    juce::ComboBox format;
    std::unique_ptr<UsersModel> usersModel;
    std::unique_ptr<FoldersModel> foldersModel;
    std::unique_ptr<FilesModel> filesModel;
    juce::ListBox usersList, foldersList, filesList;
    std::unique_ptr<Stars> stars;

    bool mine() const { return lib.canWrite() && user == lib.me; }
    const library::Entry* selectedFile() const;
    void setStatus (const juce::String& text, bool error = false);
    void loadUsers();
    void loadFiles();
    void loadRatings();
    void filter();
    void updateButtons();
    void connectDialog();
    void doOpen();
    void doSave();
    void doNewFolder();
    void doRemove();
    void rate (int stars);
    juce::String currentFolderForSave() const;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (LibraryDialog)
};
} // namespace ss
