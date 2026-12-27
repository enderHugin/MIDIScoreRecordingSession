// LibraryDialog.h
#pragma once
#include "Library.h"
#include <juce_gui_basics/juce_gui_basics.h>

namespace ss
{
/** Ventana de la biblioteca compartida, como un diálogo de abrir/guardar: a la izquierda los usuarios
    (tú primero), en medio sus carpetas, a la derecha los archivos con sus estrellas. Lo tuyo se puede
    cambiar; lo de los demás, solo abrir y valorar. */
class LibraryDialog : public juce::Component, private juce::Timer
{
public:
    void connectDialog();   // la cuenta (conectar, ver el token, QR...)
    enum class Mode { Open, Save };

    /** Cómo va lo que se escucha (o se precarga) sin abrir: para la barra de progreso. */
    struct PreviewInfo
    {
        bool active = false;      // hay algo bajándose o sonando
        double loaded = 0.0;      // de 0 a 1: lo bajado
        double buffered = 0.0;    // de 0 a 1: lo que ya puede sonar
        double played = 0.0;      // de 0 a 1: por dónde va
        juce::String text;        // «0:32 / 3:28 · su sonido grabado», «Bajando... 45 %»...
    };

    struct Host
    {
        std::function<juce::String()> loadToken;
        std::function<void (const juce::String&)> saveToken;
        /** Abrir un archivo descargado (después de preguntar si guardar lo actual). */
        std::function<void (const juce::File&)> open;
        /** Lo actual como archivo. kind: 0 = MIDI (.mid), 1 = sesión (.session), 2 = el tema actual (.tema),
            3 = el instrumento de la pista actual (ext dice cuál: .muestras, .sonidofm o .syx). error: por qué no. */
        std::function<bool (int kind, juce::MemoryBlock& out, juce::String& ext, juce::String& error)> exportCurrent;
        library::Category initialCategory = library::Category::Music;
        int startAt = 0;   // al abrir: 0 como venga, 1 en lo tuyo, 2 en lo de otros
        /** El nombre que se propone al guardar, según lo que se guarda (música, tema o instrumento). */
        std::function<juce::String (library::Category)> suggestedName;
        std::function<void()> close;
        juce::File tempFolder;
        /** Previsualizar al explorar: un tema se pone al momento (sin guardarlo); una obra o un
            instrumento suenan (una sesión, con su tema mientras suena). endPreview lo deja todo como estaba. */
        std::function<void (const juce::File&)> previewTheme;
        std::function<bool (const juce::File&, juce::String& error)> previewPlay;
        std::function<bool()> previewSounding;
        std::function<void()> endPreview;
        /** Una obra (.session) a trozos: prepare empieza a bajarla (al elegirla); listen la hace sonar en
            cuanto se pueda, enseñando su partitura; info dice cómo va; file, la ya bajada entera (o nada). */
        std::function<void (const library::Entry&, const juce::String& url, const juce::StringPairArray& headers, const juce::String& tailUrl)> previewPrepare;
        std::function<bool (const library::Entry&, juce::String& state)> previewListen;
        std::function<PreviewInfo()> previewInfo;
        /** Las obras ya bajadas se guardan en este equipo (hasta un tamaño): si está, su archivo; y guardarla. */
        std::function<juce::File (const library::Entry&)> cachedFile;
        std::function<void (const library::Entry&, const juce::File&)> cacheStore;
        /** Publicar sin esperar: la subida sigue en segundo plano (el aviso, en la barra de estado). */
        std::function<void (const juce::String& owner, const juce::String& path, const juce::MemoryBlock& data, const juce::String& sha)> publishInBackground;
        /** ¿Hay ya bastante de esa obra para que suene al momento? (hasta entonces, «Escuchar» no se puede pulsar) */
        std::function<bool (const library::Entry&)> previewReady;
        std::function<juce::File (const library::Entry&)> previewFile;
        /** Abrir la que se está precargando: cierra esta ventana y sigue esa misma descarga en otra pequeña, por donde va. */
        std::function<void (const library::Entry&, const juce::String& me, const juce::String& url, const juce::StringPairArray& headers)> openStreaming;
        /** Justo antes de open: de qué archivo del Escaparate viene, y quién es uno (vacío sin cuenta). */
        std::function<void (const library::Entry&, const juce::String& me)> openedEntry;
        /** Antes de guardar una sesión: con su sonido grabado (lo graba si hace falta); después, go. */
        std::function<void (bool withSound, int carrySounds, std::function<void()> go)> prepareSession; // carrySounds: Song::carrySounds; -1, no se ha preguntado
        bool withSoundDefault = true;
        juce::String soundFonts, soundFontsSize; // los SF2 de la obra que en otro equipo pueden no estar, y lo que ocupan (vacío: ninguno)
        int carryDefault = 1;
        /** Lo de fábrica (temas y sonidos de todos): su dueño, y dónde lo cambia. */
        std::vector<library::Entry> examples;   // las obras de ejemplo (de fábrica): dueño y ruta
        juce::String factoryOwner;
        std::function<void()> openFactory;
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
    class PreviewBar;

    Mode mode;
    Host host;
    library::Category category = library::Category::Music;
    juce::StringArray categoryFolders;      // las carpetas de la clase que se ve
    juce::Array<int> formatKinds;           // lo que guarda cada opción de «format»
    int shownFormatsFor = -1;
    std::map<juce::String, juce::Image> avatars;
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
    juce::uint32 myRatingsSavedAt = 0;   // GitHub tarda un poco en dar lo recién guardado: mientras, manda lo nuestro
    int busy = 0;

    juce::String accountProblem; // hay token, pero ahora no se ha podido comprobar de quién es: por qué
    juce::Label title, account, usersHead, foldersHead, filesHead, status, nameLabel, starsLabel;
    juce::TextButton playButton, linkButton;
    bool playing = false;
    bool reclaimAsked = false;
    bool listenReady = true;                 // la obra elegida ya puede sonar (ver Host::previewReady)
    int previewToken = 0;                    // la elección más reciente (las descargas viejas no se aplican)
    std::map<juce::String, juce::String> downloadedSha; // ruta local -> sha descargado (no se baja dos veces)
    void timerCallback() override;
    void selectionChangedForPreview();
    void fetch (const library::Entry& e, std::function<void (bool ok, juce::File, juce::String error)> done);
    void togglePlay();
    void stopPreview();
    juce::TextButton factoryButton;          // solo en tu área, si eres quien pone lo de fábrica
    juce::TextButton connect, refresh, newFolder, renameButton, removeButton, action, cancel;
    juce::OwnedArray<juce::TextButton> categoryTabs;
    juce::TextEditor nameEditor;
    juce::ComboBox format;
    juce::ToggleButton withSound;
    juce::ComboBox carrySounds;
    std::unique_ptr<UsersModel> usersModel;
    std::unique_ptr<FoldersModel> foldersModel;
    std::unique_ptr<FilesModel> filesModel;
    juce::ListBox usersList, foldersList, filesList;
    std::unique_ptr<Stars> stars;
    std::unique_ptr<PreviewBar> previewBar;
    int prepareToken = 0;
    void prepareSelected();
    void showUpload (const juce::String& path, juce::int64 sent, juce::int64 total);
    bool streams (const library::Entry&) const;
public:
    /** Abrir la obra elegida (la que suena sin abrir, p. ej.). */
    void openSelected() { doOpen(); }
private:

    bool mine() const { return lib.canWrite() && user == lib.me; }
    const library::Entry* selectedFile() const;
    void setStatus (const juce::String& text, bool error = false);
    void loadUsers();
    void loadFiles();
    void loadRatings();
    void filter();
    void updateButtons();
    void doOpen();
    void doSave();
    void doSaveNow();
    void doNewFolder();
    void doRemove();
    void doRename();
    void showCategory (library::Category);
    void applyLocally (const std::function<bool (juce::String&)>& change);
    juce::String baseFolder() const;                      // donde se guarda / se crea: la carpeta elegida o la raíz de la clase
    juce::String shownFolderName (const juce::String& full) const;
    bool folderIsEmpty (const juce::String& folder) const;
    const juce::Image* avatarOf (const juce::String& login);
    void askName (const juce::String& title, const juce::String& message, const juce::String& initial, std::function<void (juce::String)> done);
    void rate (int stars);
    void saveRatings (std::map<juce::String, int> mine, bool retry);
    juce::String currentFolderForSave() const;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (LibraryDialog)
};
} // namespace ss
