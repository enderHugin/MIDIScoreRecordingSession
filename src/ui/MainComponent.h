// MainComponent.h
#pragma once
#include "../audio/SoundFontStore.h"
#include "Backups.h"
#include "ConfigPanel.h"
#include "SettingsSync.h"
#include "DeviceShare.h"
#include "ShareBadge.h"
#include "MidiTray.h"
#include "FactoryThemes.h"
#include <optional>
#include "../audio/AudioEngine.h"
#include "../audio/PluginManager.h"
#include "../model/Project.h"
#include "Dialogs.h"
#include "MusicFont.h"
#include "LiveUI.h"
#include "LibraryDialog.h"
#include "PreviewStream.h"
#include "PreviewView.h"
#include "LockBadge.h"
#include "ScreenView.h"
#include "Palette.h"
#include "PhoneBar.h"
#include "PluginWindow.h"
#include "ScoreCanvas.h"
#include "PianoRoll.h"
#include "Shortcuts.h"
#include "Theme.h"
#include "TrackPanels.h"
#include "TrackWindow.h"
#include "TransportBar.h"
#include "../update/UpdateUI.h"
#include <map>
#include <optional>

namespace ss::factorysounds { struct Content; }
namespace ss::factorystart { struct Content; }

namespace ss
{
struct SampleInstrument;
struct Dx7Voice;
struct AdditivePatch;
class MainComponent : public juce::Component,
                      public juce::MenuBarModel,
                      public juce::FileDragAndDropTarget,
                      private juce::ChangeListener,
                      private juce::ScrollBar::Listener,
                      private juce::Timer
{
public:
    MainComponent();
    ~MainComponent() override;

    std::function<void (const juce::String&)> onTitleChanged;

    void openFile (const juce::File& file);

    // Arrastrar archivos a la ventana: obras y MIDI se abren; temas, sonidos e imágenes se aplican
    bool isInterestedInFileDrag (const juce::StringArray& files) override;
    void filesDropped (const juce::StringArray& files, int x, int y) override;
    void fileDragEnter (const juce::StringArray&, int, int) override { dropHover = true; repaint(); }
    void fileDragExit (const juce::StringArray&) override { dropHover = false; repaint(); }
    void paintOverChildren (juce::Graphics&) override;
    bool dropHover = false;
    void openDroppedFile (const juce::File& file);
    void showNoteProperties (int trackIndex, uint32_t noteId);
    void showUnsureReview();
    std::unique_ptr<juce::DocumentWindow> reviewWindow;
    /** Mapa General MIDI: sonidos propios por instrumento, exportar/importar, SoundFont (.sf2). */
    void showGmMapMenu (juce::Component* target, const struct SynthPatch* shown, int shownProgram);
    /** Pregunta si hay que guardar y, si se puede continuar, llama a then(). */
    void maybeSave (std::function<void()> then);
    /** Al salir: si aún se está publicando algo en segundo plano, lo dice (con su progreso) y espera o sale. */
    void waitForPublish (std::function<void()> then);
    void focusScore();
    /** Coloca las ventanas flotantes como estaban la última vez. Llamar con la ventana ya visible. */
    void restoreFloatingWindows();
    /** Vuelve a poner los iconos elegidos en Ver (ventana; en Windows, accesos directos y archivos). */
    void restoreIcons();
    void setPaletteFloating (bool shouldFloat, std::optional<juce::Point<int>> at = {});
    /** Tras reiniciar por una actualización: vuelve a abrir el trabajo tal como estaba. */
    void openRecovered (const juce::File& recovered, const juce::File& original, bool wasDirty);

    /** Al arrancar: si la vez anterior el programa se cerró de golpe, ofrece recuperar el trabajo
        (guardado automático) y, si se cerró cargando un plugin, reintentarlo o abrir sin él. */
    void checkRecoveryAtStartup (bool restartedAfterCrash);
    /** Al arrancar, si está elegido en Configuración › Este equipo: vuelve a abrir la última obra con la que se trabajó
        aquí (la primera de «Abrir reciente»). Dice si ha abierto algo. */
    bool openLastAtStartup();
    /** Desde el aviso de cierre inesperado: guarda lo que se pueda, lo más rápido posible. */
    static void emergencySave (std::function<void()> afterNotesSaved);

    void resized() override;
    void paint (juce::Graphics&) override;
    bool keyPressed (const juce::KeyPress&) override;

    // MenuBarModel
    juce::StringArray getMenuBarNames() override;
    juce::PopupMenu getMenuForIndex (int index, const juce::String& name) override;
    void menuItemSelected (int itemId, int topLevelMenuIndex) override;

private:
    enum Command
    {
        // Archivo
        cmdNew = 1, cmdOpen, cmdSave, cmdSaveAs, cmdImportMidi, cmdExportMidi, cmdExportAudio, cmdExportPdf, cmdPrint, cmdQuit,
        // Edición
        cmdFullScreen, cmdCompactToolbar, cmdCompactMixer, cmdUndo, cmdRedo, cmdSelectAll, cmdSelectUnsure, cmdReviewUnsure, cmdSelectMeasures, cmdSelectTracks, cmdCut, cmdCopy, cmdPaste, cmdDelete, cmdPasteAsk, cmdPasteOver, cmdPasteNew, cmdBrowserText,
        // Opciones
        cmdAutoRewind, cmdPlayResume, cmdPlaySongStart, cmdPlayFollowsEdit, cmdModernKeys, cmdMetronome, cmdSplitInput, cmdShowStepEntry, cmdMidiThru, cmdLeadIn, cmdMemory,
        cmdFollowNotes, cmdShowMeters, cmdRelief, cmdKeyboardMode, cmdFloatingPalette, cmdShortcuts, cmdOwnChannel1, cmdThemes, cmdSongTheme, cmdMidiImportPort, cmdDrumsApart, cmdSongLayout,
        // Configuración
        cmdAudioSettings, cmdScanPlugins, cmdFileAssociations, cmdGmMap, cmdSettingsSync,
        // Ver
        cmdViewScore, cmdViewMixer, cmdViewMidiList,
        // Pista
        cmdTrackInsert, cmdTrackDelete, cmdTrackMove, cmdTrackCopy, cmdTrackCombine, cmdTrackRechannel, cmdTrackSplit, cmdPercussionSplit,
        cmdTrackSettings, cmdOpenEditor,
        // Música
        cmdInsertMeasure, cmdDeleteMeasure, cmdClef, cmdTimeSignature, cmdKeySignature, cmdTempo, cmdTempoFromRecording,
        cmdScaleVelocity, cmdTranspose, cmdQuantize, cmdLyrics, cmdFullLyrics, cmdLyricFont, cmdArticulation, cmdSlur, cmdGliss,
        // Ayuda
        cmdHelp, cmdReference, cmdUpdates, cmdKofi, cmdAbout, cmdShowLog,
        cmdLoopPlay, cmdLoopClear, cmdInputSettings, cmdTranscribePiano, cmdAutoOctaveClefs, cmdLibraryOpen, cmdLibrarySave, cmdLibraryMine, cmdCloudAccount, cmdCopyWorkLink, cmdKeepRendered, cmdCarryNone, cmdCarryUsed, cmdCarryWhole, cmdExportRendered, cmdListenLock, cmdSoundFromRecording, cmdLiveUsers, cmdLiveShare, cmdTouchAid, cmdImportScoreImage, cmdSoundOnAim, cmdGpuDrawing, cmdInstrumentChooser, cmdShowAgogics, cmdDefaultSizes, cmdCastToTv, cmdPaletteFigures, cmdMetronomeSettings, cmdAgogicTempoAlways, cmdAgogicTempoHover, cmdAgogicTempoNever, cmdMetricAccents, cmdDynamicsBlend, cmdPlayingRead, cmdWorksCache,
        cmdTrackCloseAsk, cmdTrackCloseApply, cmdTrackCloseDiscard, cmdOptions, cmdBackups, cmdConfigPlay, cmdConfigEdit, cmdConfigMidi, cmdConfigLook, cmdConfigComputer,
        // (las nuevas, al final: los números de las demás no cambian)
        cmdViewPianoRoll
    };

    struct ClassicLook : public juce::LookAndFeel_V4, public style::TintedLook
    {
        ClassicLook();
        /** Colores de los fondos de los controles con el tinte de la zona; textos legibles encima. */
        void applyTint (const style::Tint&);
        /** En las ventanas del programa (temas, avisos...), botones y pestañas con el color de «Ventanas». */
        const style::Tint& tintFor (const juce::Component& c) const
        {
            if (auto* top = c.getTopLevelComponent(); top != nullptr && top->getProperties()["ventanaConTema"])
                return style::windowTint();
            return tint;
        }
        // Textos que siempre se lean: si su color no contrasta con el fondo (p. ej. gris sobre un tema
        // oscuro), se dibujan en negro o en blanco
        void drawLabel (juce::Graphics&, juce::Label&) override;
        void drawToggleButton (juce::Graphics&, juce::ToggleButton&, bool highlighted, bool down) override;
        void drawTickBox (juce::Graphics&, juce::Component&, float x, float y, float w, float h,
                          bool ticked, bool enabled, bool highlighted, bool down) override;
        void drawButtonText (juce::Graphics&, juce::TextButton&, bool highlighted, bool down) override;
        void drawDocumentWindowTitleBar (juce::DocumentWindow&, juce::Graphics&, int w, int h,
                                         int titleSpaceX, int titleSpaceW, const juce::Image* icon, bool drawTitleTextOnLeft) override;
        // Con "Aspecto con relieve": botones con degradado y deslizadores con carril y mando metálico
        void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour& background,
                                   bool highlighted, bool down) override;
        // Listas desplegables: con el «Redondeo» del tema (con relieve o sin él)
        void drawComboBox (juce::Graphics&, int width, int height, bool isButtonDown, int buttonX, int buttonY,
                           int buttonW, int buttonH, juce::ComboBox&) override;
        void drawLinearSlider (juce::Graphics&, int x, int y, int width, int height, float sliderPos, float minSliderPos,
                               float maxSliderPos, juce::Slider::SliderStyle, juce::Slider&) override;
        void drawMenuBarBackground (juce::Graphics&, int width, int height, bool isMouseOverBar, juce::MenuBarComponent&) override;
        void drawPopupMenuBackground (juce::Graphics&, int width, int height) override;
        juce::Font getMenuBarFont (juce::MenuBarComponent&, int itemIndex, const juce::String& itemText) override;
        int getMenuBarItemWidth (juce::MenuBarComponent&, int itemIndex, const juce::String& itemText) override;
        void drawMenuBarItem (juce::Graphics&, int width, int height, int itemIndex, const juce::String& itemText,
                              bool isMouseOverItem, bool isMenuOpen, bool isMouseOverBar, juce::MenuBarComponent&) override;
        // Ventanas sueltas: con relieve, esquinas redondeadas
        void fillResizableWindowBackground (juce::Graphics&, int w, int h, const juce::BorderSize<int>&, juce::ResizableWindow&) override;
        void drawResizableWindowBorder (juce::Graphics&, int w, int h, const juce::BorderSize<int>&, juce::ResizableWindow&) override;
        void drawResizableFrame (juce::Graphics&, int w, int h, const juce::BorderSize<int>&) override;
        std::unique_ptr<juce::DropShadower> createDropShadowerForComponent (juce::Component&) override;
        // El botón de cerrar de las ventanas sueltas: sin cuadro claro detrás, como la barra
        juce::Button* createDocumentWindowButton (int buttonType) override;
        // Pestañas: con el color de la zona; con relieve, redondeadas por arriba
        void drawTabButton (juce::TabBarButton&, juce::Graphics&, bool isMouseOver, bool isMouseDown) override;
        int getTabButtonOverlap (int) override { return 1; } // entre dos pestañas, una línea: la de las dos
        void drawTabAreaBehindFrontButton (juce::TabbedButtonBar&, juce::Graphics&, int w, int h) override;
    };

    class TracksArea : public juce::Component
    {
    public:
        explicit TracksArea (MainComponent& o) : owner (o) {}
        void resized() override;
        MainComponent& owner;
    };

    void changeListenerCallback (juce::ChangeBroadcaster*) override;
    void scrollBarMoved (juce::ScrollBar*, double newRangeStart) override;
    void timerCallback() override;

    void projectChanged();
    void rebuildTrackPanels();
    void updateScrollBar();
    void updateTitle();
    void updateStatus();
    void updateFloatingWindows();
    /** Pegar: si pisaría notas o es de otro instrumento, pregunta (o hace lo que se eligió para siempre). */
    void pasteChecked();
    bool stepShownThisSession = false;
    void layoutTracks();
    void applyOptions();
    void saveOptions();

    // Transporte
    void togglePlay();
    void startPlayback();
    void applyPlaybackScale();
    void toggleLoopPlayback();
    bool loopPlaying = false;
    bool lastPlayWasLoop = false;               // Espacio reanuda en el último modo (normal o bucle)
    void stopPlayback();
    void pausePlayback();
    void moveByMeasures (int delta);
    void setPlayTick (int tick);
    void rewindToStart();
    void toggleRecord();
    void toggleStep();
    /** Los nombres puestos por el usuario a sus teclados MIDI (en los ajustes de este equipo). */
    juce::String midiAlias (const juce::String& device);
    void setMidiAlias (const juce::String& device, const juce::String& alias);
    void handleMidiInput (const juce::MidiMessage& message, double tick, const juce::String& device);
    void recordMidiNote (const juce::MidiMessage& message, double tick, int trackIndex, const juce::String& device);
    /** La transposición de un teclado (octavas y semitonos). Es de este equipo, no de la obra. */
    std::pair<int, int> inputShiftOf (const juce::String& device);
    void setInputShiftOf (const juce::String& device, int octaves, int semitones);
    void applyInputShifts();
    void showInputSettings();
    void finishRecording();
    /** «Preescucha»: tres notas al elegir un instrumento. Mientras suena la obra, apagada si no se enciende. */
    bool instrumentPreview();
    void setInstrumentPreview (bool on);
    bool previewWhilePlaying = false;
    TransportBar::State transportState() const;

    // Pistas e instrumentos
    /** La ventana de la pista (por la sección dada; si ya está abierta, pasa a esa sección). */
    void showTrackSettings (int trackIndex, TrackSettings::Section section = TrackSettings::General);
    TrackWindow::Host trackWindowHost();
    juce::Component::SafePointer<TrackWindow> trackWindow;
    juce::String instrumentLabel (int trackIndex) const;
    /** ¿Suena con el SF2? */
    bool usesSoundFont (const Track&) const;
    // Separar la percusión en pistas, y unir pistas (TracksUI.cpp)
    bool canSplitPercussion (int track) const;
    void splitPercussion (int track, bool sure = false);
    void copyInstrument (uint32_t fromTrack, const std::vector<uint32_t>& toTracks); // su sonido y sus efectos (cada una, los suyos)
    static constexpr int joinMenuBase = 700000; // + el número de la pista que se une; joinMenuBase: toda la percusión
    juce::PopupMenu joinMenu (int track) const;
    void joinInto (int track, int menuId);
    std::vector<int> joinable (int track) const; // si es de percusión, las de percusión; si no, las demás
    // Un SF2 por pista, y los sonidos que van dentro del archivo de la obra (SoundFontUI.cpp)
    soundfonts::Ref trackSoundFont (uint32_t trackId) const;                       // vacío: el de Configuración
    std::vector<gmmap::SoundFontPreset> soundFontPresetsOf (uint32_t trackId, bool drums) const; // lo que trae el suyo
    juce::String soundFontPresetNameOf (uint32_t trackId, int program, bool drums) const;
    juce::String soundFontFileNameOf (uint32_t trackId) const;
    juce::String soundFontStatusOf (uint32_t trackId) const;                       // abriéndose, o que aquí no está
    void chooseTrackSoundFont (uint32_t trackId);                                   // el menú
    void importTrackSoundFont (std::vector<uint32_t> trackIds);
    void setTrackSoundFont (const std::vector<uint32_t>& trackIds, const soundfonts::Ref&, bool again = false);
    std::vector<uint32_t> otherGeneralMidiTracks (uint32_t trackId) const;
    void spreadSoundFont (uint32_t trackId, bool sure = false);                                        // «Aplicar a las otras pistas»
    void tellMissingSoundFonts (bool evenShared = false);                           // (con el trabajo compartido, primero se ve si viene de otro equipo)
    std::vector<DeviceShare::Sound> sharedSounds() const;                           // los SF2 de lo que hay abierto: los que otros equipos pueden no tener
    void pinConfiguredSoundFont (Song&) const;                                      // que el otro equipo sepa cuál es el de Configuración de aquí
    void showSoundStep (DeviceShare::SoundStep, const DeviceShare::Sound&, double part);
    juce::String soundStepShown;
    std::vector<CarriedSoundFont> packSounds (Song&) const;                         // antes de escribir una obra en un archivo
    void setCarrySounds (int);
    std::pair<juce::StringArray, juce::int64> outsideSoundFonts() const;            // los que no son el de serie: nombres y lo que ocupan
    static juce::String soundFontsSize (juce::int64 bytes);
    bool askCarryingSounds (std::function<void (bool go)> then);                    // al guardar, si no se ha decidido (falso: no hay nada que preguntar)
    std::shared_ptr<const std::vector<CarriedSoundFont>> guestCarried;              // los de la obra ajena que se escucha, ya guardados
    /** El nombre de un instrumento de esa pista: el que le pone el SF2 si suena con él; si no, el del estándar. */
    juce::String programLabel (const Track&, int program) const;
    void openEditor (int trackIndex);
    /** Un aviso con un botón que lleva a donde se arregla. */
    void offerPlace (const juce::String& title, const juce::String& text, const juce::String& where, std::function<void()> go);
    /** Ha cambiado el sonido de esa pista: si está en el audio grabado, ese audio ya no corresponde. */
    void soundTouched (uint32_t trackId);
    /** Se ha retocado un instrumento del programa desde su ventana. */
    void instrumentEdited (juce::AudioProcessor&);
    void closeEditor (uint32_t trackId);
    void loadInstrument (uint32_t trackId, const juce::PluginDescription* desc); // nullptr = sintetizador interno

    // Marcas de la partitura: claves, dinámicas, reguladores, pedal y barras (menús con sus símbolos)
    std::unique_ptr<juce::Drawable> glyphIcon (juce::juce_wchar symbol, float staffSpace) const;
    juce::PopupMenu::Options menuOptions (juce::Component* target) const;
    void showClefMenu (int trackIndex, int staff, int measure, juce::Component* target);
    /** Menú de una pista (clic derecho en su nombre o en su franja del mezclador): duplicar, color, ajustes. */
    void showTrackMenu (int trackIndex);
    void addTrackMenuItems (juce::PopupMenu& m, int trackIndex);
    void trackMenuChosen (int result, int trackIndex);
    void pickTrackColour (int trackIndex);
    int lastHueTrack = -1;
    juce::uint32 lastHueTime = 0;
    void showDynamicMenu (int trackIndex, uint32_t markId, juce::Component* target);
    void showHairpinMenu (int trackIndex, uint32_t markId, juce::Component* target);
    void showPedalMenu (int trackIndex, uint32_t markId, juce::Component* target);
    void showArticulationMenu (juce::Component* target);
    void showSlurMenu (int ti, uint32_t markId);
    void showBarlineMenu (int measure, juce::Component* target);
    void showMeterMenu (int measure, juce::Component* target);

    // Atajos personalizables (teclado y rueda): MainShortcuts.cpp
    Shortcuts shortcuts;
    void registerShortcuts();
    void applyClipboardDefaults (bool dropOverrides);
    bool handleShortcut (const juce::KeyPress&);
    /** Las de cada cosa que se puede cambiar (notas, símbolos, mezclador, tempo, vistas...): MainActions.cpp. */
    void registerValueActions();
    /** ¿Esa rueda o ese clic es un atajo? Lo hace una sola vez, aunque pregunten varios por lo mismo. */
    bool handleMouseShortcut (const juce::MouseEvent&, const juce::MouseWheelDetails* wheel);
    bool runMouseShortcut (int code, juce::ModifierKeys mods);
    juce::Time lastMouseShortcut;
    bool lastMouseShortcutRan = false, lastMouseShortcutWheel = false;
    float smoothWheel = 0.0f;
    struct ExtraButtons;                       // los botones laterales del ratón (Windows)
    std::shared_ptr<ExtraButtons> extraButtons; // (shared: su tipo solo se conoce en MouseButtons.cpp)
    void listenToExtraButtons (bool on);
    /** Un paso de deshacer por cada tanda seguida del mismo atajo (la rueda, una tecla mantenida). */
    void checkpointOnce (const juce::String& what);
    juce::String lastStepped;
    uint32_t lastSteppedAt = 0;
    void stepTheme (int dir);
    /** La tecla de un atajo que alterna (Espacio: reproducir / parar; grabar, pausa, paso a paso) que sigue
        pulsada desde que hizo lo suyo: mantenerla no lo repite (antes, Espacio pulsado arrancaba y paraba sin fin). */
    int heldToggleKey = 0;

    // Temas (colores de las zonas, fondo e imagen tras la partitura)
    Theme theme;
    juce::String loadedImageName;
    juce::String loadedTextureName;
    juce::Image loadedImage;
    juce::File themesFolder() const { return stateFile ("temas"); }
public:
    /** Pone el tema por defecto (si hay uno elegido): al empezar de cero, importar un MIDI o arrancar sin obra. */
    void applyDefaultTheme();
private:
    bool findTheme (const juce::String& key, Theme& out) const;
    void setDefaultTheme (const juce::String& key);
    juce::File themeImagesFolder() const { return themesFolder().getChildFile ("imagenes"); }
    /** Un tema de un archivo (de la biblioteca compartida): a la lista de temas, y se pone. */
    void importThemeFile (const juce::File&);
    /** FM de seis operadores (compatible con el DX7) en la pista, con ese sonido (nullptr: el que tenga). */
    void useFm6 (int trackIndex, const Dx7Voice* voice, bool openWindow);
    void importFm6 (int trackIndex);
    void importFm6Files (int trackIndex, const juce::Array<juce::File>&);
    void useAdditive (int trackIndex, const AdditivePatch* patch, bool openWindow);
    void importAdditive (int trackIndex);
    void importAdditiveFiles (int trackIndex, const juce::Array<juce::File>&);
    /** Un instrumento de la biblioteca (.muestras, .sonidofm, .syx o un sonido) para la pista elegida. */
    void openInstrumentFile (const juce::File&);
    int libraryFormat = 0; // con qué formato se abre la biblioteca al guardar (2 = tema)
    void requestApplyTheme();
    /** Windows: dibujar con la tarjeta gráfica (Direct2D) o sin ella (GDI); según el ajuste. */
    void applyRenderingEngine();
    bool themeApplyDue = false;
    static constexpr int slowTheme = 60; // ms: si dibujar la ventana entera cuesta más, un tema no se aplica en cada paso de un deslizador
    int themeApplyCost = 0;
    bool themeJustApplied = false;
    double fullPaintStart = 0.0;
    juce::uint32 lastThemeRequest = 0, fullRefreshDue = 0;
    void levelsChanged();
    int renderCheckTicks = 0;
    juce::uint32 lastThemeApply = 0;
    /** Lee una imagen de un tema (reducida a maxSide, si no es 0). done (imagen, si ha llegado después). */
    void loadThemeImage (const juce::File& file, int maxSide, std::function<void (const juce::Image&, bool)> done);
    void applyTheme();
    class ThemeEditor* themeEditor = nullptr; // la ventana de temas, si está abierta
    void applyMixerTint();
    std::unique_ptr<juce::DocumentWindow> themeWindow;
    std::unique_ptr<juce::DocumentWindow> libraryWindow;
    std::unique_ptr<class OpeningWindow> openingWindow; // una obra de la nube, bajando o abriéndose
    OpeningWindow& showOpeningWindow (const juce::String& workName);
    void openStreaming (const library::Entry&, const juce::String& me, const juce::String& url, const juce::StringPairArray& headers);
    void openFromCloud (const juce::File&);
    // Previsualizar desde la biblioteca: el tema que había (para volver a él) y si suena una prueba
    std::unique_ptr<Theme> previewSavedTheme;
    juce::var previewSavedLayout; // tu disposición, mientras se escucha una obra con la suya
    bool previewSounding = false;
    double previewEndTick = 0.0;  // donde acaba lo que suena de prueba (la última nota)
    double previewEndPerf = 0.0;  // o, si suena su sonido grabado, donde acaba la grabación (ticks de reproducción)
    bool previewPreparing = false;                          // preparando su sonido grabado (aún no suena)
    std::shared_ptr<std::atomic<bool>> previewDecodeCancel;
    void previewThemeFile (const juce::File&);
    bool previewPlayFile (const juce::File&, juce::String& error);
    void endPreview();
    // Escuchar una obra de Explorar a trozos (PreviewUI.cpp): se precarga al elegirla, suena en cuanto
    // hay bastante (y se espera si la descarga no llega) y, mientras, se ve su partitura con su tema
    std::unique_ptr<PreviewStream> previewLoad;
    std::unique_ptr<PreviewView> previewView;
    enum class PreviewPhase { off, waiting, playing, buffering };
    PreviewPhase previewPhase = PreviewPhase::off;
    double previewResumeTick = 0.0, previewResumePerf = 0.0;
    juce::String previewThemeShown;
    bool previewScoreShown = false;
    juce::String previewProblem;
    juce::Rectangle<int> previewArea;
    void previewShowLayout (const juce::String& json);
    juce::Component::SafePointer<LibraryDialog> libraryDialog;
    void previewPrepareEntry (const library::Entry&, const juce::String& url, const juce::StringPairArray& headers, const juce::String& tailUrl);
    bool previewListenEntry (const library::Entry&, juce::String& state);
    void previewTick();
    void previewShowTheme (const juce::String& json);
    bool previewStillSounding();
    LibraryDialog::PreviewInfo previewInfo();
    juce::String previewStateText();
    void styleCanvas (ScoreCanvas&);
    void loadOptionsFromSettings();
    void applySyncedSettings();
    std::unique_ptr<SettingsSync> settingsSync;
    // El trabajo abierto y las copias de seguridad, entre tus equipos: DeviceShareUI.cpp
    std::unique_ptr<DeviceShare> deviceShare;
    ShareBadge shareBadge;
    // Los aparatos MIDI: su icono en la barra de estado, el globo al conectarse o irse uno, y los de esta sesión
    MidiBadge midiBadge;
    MidiNotice midiNotice;
    struct SeenMidi { juce::String id, name; bool input, connected; juce::String since; };
    std::vector<SeenMidi> seenMidi;
    void setupMidiTray();
    void updateSeenMidi (bool notify);
    void showMidiDevicesMenu();
    std::vector<MidiDeviceRow> midiDeviceRows();
    bool applyingShared = false, shownIsShared = false; // (lo abierto ha llegado de otro equipo)
    /** Lo abierto está de cero y sin tocar: ni un archivo, ni una nota, ni un símbolo, ni un cambio. */
    bool workUntouched() const;
    /** De cuándo es lo abierto, para «gana lo último que se tocó» entre equipos: el último cambio si los hay sin guardar;
        si no, cuándo se abrió a mano (o, si se abrió sola al iniciar, cuándo se guardó). 0: de cero y sin tocar. */
    juce::int64 workStamp() const;
    juce::int64 workSince = 0;
    bool restoringLast = false; // se está abriendo sola la última obra, al iniciar
    /** Está elegido «Abrir la última obra al iniciar», y la vez anterior no se quedó a medias al hacerlo (si se quedó: esta vez no). */
    bool mayReopenLast();
    /** Antes y después de abrirla sola: si el programa se cierra mientras tanto, la próxima vez no se vuelve a intentar. */
    void reopeningLast (bool begin);

    //======================================================= Archivo › Abrir reciente
    static constexpr int recentMenuBase = 0x6000, recentMenuClear = recentMenuBase + 99, maxRecent = 10;
    /** Las últimas obras abiertas o guardadas en este equipo que siguen en su sitio, la más reciente primero. */
    juce::Array<juce::File> recentFiles() const;
    void noteRecent (const juce::File&);
    void openRecent (const juce::File&);
    void missingPlugins (const juce::String& title, const juce::String& text);
    void createDeviceShare (std::function<void (library::Client&)> configure);
    void refreshShareBadge();
    void toggleWorkSharing();
    /** Se acaba de conectar la cuenta en este equipo: se trae lo que comparten los demás. */
    void accountConnected();
    void offerSharedWork (bool justConnected);
    void showShareNotice (DeviceShare::Step, const DeviceShare::Work*);
    juce::String offeredWorkText() const;
    void openOfferedWork();
    void leaveSharedWork();
    Theme themeBeforeShared;       // el que había aquí antes de que llegara el del trabajo compartido
    juce::String themeFromShared;  // y la huella de ese: si se ha cambiado después, no se toca
    void restoreOwnTheme();
    bool shareNoticeIsPut = false, sharedOverBlank = false; // sharedOverBlank: lo que llegó se puso donde no había nada
    /** Los teclados que no se han dejado abrir: se dice, y se reintenta al volver al programa. */
    void tellRefusedMidi();
    void retryRefusedMidi();
    bool wasInFront = true;
    juce::String refusedMidiNotice; // lo que dice el aviso, para quitarlo cuando ya no toque
    void placeNotices();
    void keepMidiOpen();            // (a cada momento) insiste con los teclados que no se dejaron, y los reabre si el equipo ha estado suspendido
    juce::StringArray midiWasRefused;
    juce::int64 midiLastLook = 0, midiRefusedSince = 0, midiNextTry = 0, midiWakeAt = 0;
    bool applySharedWork (const DeviceShare::Work&, bool sameWork);
    int accountTicks = 0;
    library::Client themeShareClient; // la casilla «Compartir» de la ventana de temas
    library::Client factoryThemesClient; // solo para leer lo de fábrica (sin cuenta)
    // Los sonidos de fábrica, para su dueño (FactoryUI.cpp)
    library::Client factorySoundsClient;
    bool factoryBusy = false;
    juce::String factoryState;
    bool isFactoryOwner();
    void checkFactoryOwner();
    void setupFactorySounds();
    void editFactorySounds (std::function<void (factorysounds::Content&)> change, const juce::String& message, std::function<void()> then = {});
    std::unique_ptr<juce::Component> createFactoryPage();
    void editFactoryStart (std::function<void (factorystart::Content&)> change, const juce::String& message, std::function<void()> then = {});
    bool beginFactoryEdit();                     // false si aún se guarda el anterior
    std::function<void (bool, juce::String)> factoryEditDone (std::function<void()> then);
    void setFactorySoundFont (const juce::File&);
    void factoryStartChanged();                  // el SF2 de serie y los atajos de fábrica, los que digan ahora
    juce::String stockSoundFontName() const;
    void refreshFactory();
    // Quien abre el programa por primera vez (FactoryUI.cpp): con el tema, los atajos y la obra que diga lo de fábrica
    bool firstStart = false;
    bool keepThemeOnce = false;                  // abrir una obra sin ponerle su tema
    void noteFirstStart();
    void applyFactoryStart();
    // La obra abierta de la nube: de quién es y dónde está (Guardar la actualiza allí si es tuya)
    library::Entry cloudWork;
    // Abierta con un enlace (?obra=...): se descarga y se abre, en modo escucha
    void openLinkedWork (const library::Entry& e, bool autoplay, bool quiet = false);
    bool openedFromLink = false;

    // --- Sonido grabado de la obra (el de quien la hizo, con sus instrumentos) ---
    LockBadge lockBadge;                       // candado: modo escucha / modo edición
    bool listeningMode = false;                // candado cerrado: suena lo grabado y la partitura no se cambia
    bool insideRenderRefresh = false;          // (refreshRenderedSound en curso: que el candado no la vuelva a llamar)
    bool renderFromOthers = false;             // la obra es de otro (al cambiar lo grabado, se avisa)
    bool renderInstrumentTouched = false;      // se abrió el instrumento de una pista grabada: ya no vale
    bool renderWasUsed = false;
    bool playWhenRenderReady = false;
    int renderCheckedChange = -1;
    std::shared_ptr<const AudioEngine::RenderPlayback> renderDecoded, renderInEngine;
    std::shared_ptr<std::atomic<bool>> renderDecodeCancel;
    const RenderedSound* renderDecodingFor = nullptr;
    double renderDecodingRate = 0.0;
    /** Huella de lo que suena ahora en esas pistas (con los instrumentos del motor). */
    juce::String currentSoundSignature (const std::vector<uint32_t>& tracks, bool external = false);
    /** Las pistas que se graban: todas menos las que suenan por un puerto MIDI. */
    std::vector<uint32_t> recordableTracks() const;
    bool renderUpToDate();
    bool shouldRecordSound();
    /** ¿Suena lo grabado? Lo prepara (en otro hilo) si hace falta. */
    void refreshRenderedSound();
    void setListeningMode (bool on);
    /** En modo escucha: ofrece abrir el candado; si se abre, then (declarada arriba). */
    /** Graba el sonido de la obra (fuera de tiempo real, con progreso) y sigue con then (ok = grabado). */
    void recordSoundThen (std::function<void (bool ok)> then);
    void recordSoundNow (std::function<void (bool ok)> then);
    /** Antes de guardar: si se guarda con su sonido y no está al día, se graba primero. */
    void exportRenderedMp3();
    /** Una grabación de la obra (de MuseScore, de un intérprete) como su sonido, de la mano de la partitura. */
    void soundFromRecording();
    void useRecordingAsSound (const juce::File& audio, double offset, const juce::String& how,
                              const std::vector<std::pair<double, double>>* map = nullptr);
    bool renderCovers (uint32_t trackId) const;
    void resetRenderedSoundState();
    bool skipSoundCheck = false;
    bool saveLosesSoundConfirmed = false; // (ya se avisó de que al guardar se pierde el audio original)
    bool renderValidNow = false;
    bool renderBroken = false;
    /** Candado: se avisó ya de que lo grabado no corresponde (hasta que vuelva a corresponder); y la obra tal
        como estaba cuando correspondía (para «Deshacer» y para descartar los cambios al cerrarlo). */
    bool soundBrokenAsked = false;
    bool soundBrokeLocked = false; // (y si el candado estaba cerrado: el cambio lo ha abierto)
    std::unique_ptr<Song> soundValidState;
    bool renderMatchesNow();
    void askSoundBroken();
    void toggleListenLock();
    /** Instrumentos y efectos de lo grabado que en este equipo no están (sonarían con un sustituto). */
    juce::StringArray missingForRecording();
    /** Al pasar el ratón por el candado, lo que cubre lo grabado brilla (un reflejo que pasa). */
    bool lockHovered = false;
    juce::uint32 lockHoverSince = 0;
    void updateLockSheen();
    /** Mientras se está encima del candado: un paso del reflejo por cada refresco de la pantalla. */
    std::unique_ptr<juce::VBlankAttachment> lockSheenFrames;
    juce::String cloudWorkMe;
    bool cloudUploading = false, cloudPending = false;
    void uploadCloudWork (bool retried = false);
    void configureShareClient();
    library::Entry pendingOrigin;      // el tema que se está abriendo del Escaparate (de quién es)
    void cleanLimbo (const juce::String& me, const std::vector<library::Entry>& limbo);
    void showZoomNotice (const juce::String& zone, double zoom);
    double zoneZoom (const juce::String& key) const;     // "barra", "mezclador", "paleta", "partitura"
    void setZoneZoom (const juce::String& key, double zoom);
    juce::String pendingOriginMe;
    const Theme& themeToKeep() const { return previewSavedTheme != nullptr ? *previewSavedTheme : theme; }
    // En directo: quién comparte lo que compone (servidor público de mensajes)
    net::Live live;
    Toast toast, shareNotice, soundNotice, workNotice; // workNotice: lo que el programa está haciendo ahora (cargar plugins...)
    std::unique_ptr<juce::DocumentWindow> liveWindow;
    LiveDialog* liveDialog = nullptr;
    std::map<juce::String, std::unique_ptr<juce::DocumentWindow>> watchWindows;
    std::map<juce::String, ScreenView*> watchViews;
    std::unique_ptr<net::ScreenSender> screenSender;   // emitir la ventana y el sonido a quien mira
public:
    void webSignal (const juce::String& to, const juce::String& json);   // la web (mirar con el navegador)
    void webWatchClosed (const juce::String& id);
    // Mirar a alguien que comparte desde más de un sitio a la vez (la misma cuenta en el PC y el iPad):
    // cuál de sus sesiones, y seguirle sola a la última en que ha hecho algo
    struct Watched { juce::String account, name; };
    std::map<juce::String, Watched> watchedWho;   // id de la sesión que se mira → de quién es
    juce::String webWatchingId;
    void refreshWatchSessions();
    void switchWatch (const juce::String& from, const juce::String& to);
    bool followSessions();
public:
    void webChooseSession (const juce::String& id)
    {
        // Elegida a mano: se deja de seguirle solo (si no, volvería enseguida a la otra)
        settings.getUserSettings()->setValue ("directoSeguir", false);
        if (webWatchingId.isNotEmpty() && id != webWatchingId) switchWatch (webWatchingId, id);
    }
    void setFollowSessions (bool on);
private:
private:
    bool liveScoreDue = false;
    LiveBadge liveBadge;                        // «● EN DIRECTO» y cuántos miran
    juce::String lastGestureSent;
    bool livePlayingSent = false;
    juce::uint32 livePlaybackSentAt = 0;
    void sendLiveGestureAndPlayback();
    void showWatchersMenu();
    // Oír lo que reproduce quien miro: sus pistas se añaden al motor (sin quitar las mías) un rato
    bool guestPlaying = false;
    double guestSavedTempoScale = 1.0;
    /** Suena otra obra (la de quien miro, o la que se escucha sin abrir): sus pistas, o su sonido
        grabado (render, con las pistas ya renumeradas como guestSong). Lo grabado de la obra abierta,
        mientras, calla. */
    bool startGuestPlayback (const Song&, double tick, std::shared_ptr<const AudioEngine::RenderPlayback> render = nullptr);
    void updateGuestSequence (const Song&);
    void stopGuestPlayback();
    static constexpr uint32_t guestTrackFlag = 0x40000000u; // sus pistas, renumeradas (junto a las mías en el motor)
    static Song guestSong (const Song&);
    Song guestSequence (const Song& guest) const;
    void loadGuestInstruments (const Song&);
    std::map<uint32_t, juce::String> guestInstrumentKeys;
    void setupLive();
    void showLiveWindow();
    void setLiveSharing (bool);
    void watchUser (const juce::String& id);
    void sendLiveScore();
    juce::String liveTitle() const;
    /** Biblioteca compartida (GitHub): abrir (save = false) o guardar lo actual. */
    void showLibrary (bool save, int start = 0);   // start: 1 = en lo mío, 2 = en lo de otros
    void showCloudAccount();
    /** Disposición de la ventana (para temas y obras): paleta anclada o flotante, mezclador y barra
        encogidos o no, mezclador visible y, solo si se guardó en el mismo tipo de aparato, los tamaños. */
    juce::var captureLayout() const;
    /** Con anySizes, también los tamaños guardados en otro tipo de equipo (los de una obra; los de un tema, no). */
    void applyLayout (const juce::var&, bool anySizes = false);
    /** ¿La barra, el mezclador y la paleta, como se guardaron en la obra? (Configuración). */
    bool usesSongLayout();
    static juce::String deviceType();
    /** Importar una partitura desde una foto, un escaneo o un PDF (con Audiveris, en el escritorio). */
    void importScoreImage();
    std::function<void()> omrCancel;
    std::unique_ptr<juce::MouseListener> comboWheel; // la rueda cambia los desplegables de todo el programa
    juce::uint32 themeSaveDue = 0;
    void showThemeEditor();
    void showMarkMenu (int trackIndex, uint32_t markId);
    void showProgramMenu (int trackIndex, uint32_t eventId, juce::Component* target);
    /** selector = false: opciones del instrumento; true: elegir otro (clic derecho). */
    /** Instrumento de muestras en la pista (chooseFile: primero elegir un archivo). */
    /** Cambiar el instrumento de una pista (los números del menú del instrumento). */
    void applyInstrumentChoice (uint32_t trackId, int result);
    void useSamples (int trackIndex, bool chooseFile, std::shared_ptr<SampleInstrument> preloaded = nullptr);
    void useSamplesFile (int trackIndex, const juce::File&);
    void rememberSampleFile (const juce::File&);
    /** La ventana para elegir el instrumento de una pista, por tipos. */
    void showInstrumentChooser (int trackIndex, std::optional<TrackActions::InstrumentKind> kind = {});
    /** Lo que muestra y hace el elegidor de instrumentos de una pista. closeLater: cerrar su ventana
        (sin él, va dentro de la ventana de la pista: sin los botones que llevarían a ella). */
    InstrumentChooser::Source instrumentSource (uint32_t trackId);
    void showInstrumentMenu (int trackIndex);
    void showInsertMenu (int trackIndex, bool selector);
    void showInsertMenuFor (uint32_t id, bool selector);       // una pista o el master (AudioEngine::masterId)
    /** La ventana para elegir qué efecto va en esa ranura. */
    void showEffectChooser (uint32_t id, int slot, const juce::String& title);
    void removeInsertAt (uint32_t id, int slot);
    juce::String monoNotice; // el último aviso de «trabaja en mono» (se quita al quitar o cambiar ese efecto)
    /** La misma familia, en estéreo (Waves trae cada efecto en Mono, Mono/Stereo y Stereo): si está instalada. */
    std::optional<juce::PluginDescription> stereoVariant (const juce::String& name) const;
    bool insertTargetExists (uint32_t id) const;
    juce::String insertTargetName (uint32_t id) const;
    juce::String insertSummaryFor (uint32_t id) const;
    void openAllInsertsFor (uint32_t id);
    void loadInsertAt (uint32_t trackId, int slot, const juce::PluginDescription& desc);
    void openAllInserts (int trackIndex);
    void openInsertEditor (uint32_t trackId, int slot);
    juce::String insertSummary (int trackIndex) const;
    void loadInstrumentsFromSong();

    // Diálogos de menú
    juce::StringArray trackNames() const;
    void dialogSelectMeasures();
    void dialogSelectTracks();
    void dialogClef();
    void dialogTimeSignature();
    void dialogKeySignature();
    void dialogTempo();
    void showAbout();
    void dialogTempoAt (int tick);
    void dialogLyricFont();
    void dialogFullLyrics (int trackIndex, int tick);
    int lyricStartTick() const;
    void startLyricsHere();
    void dialogScaleVelocity();
    void dialogTranspose();
    void dialogQuantize();
    void dialogInsertMeasure();
    void dialogDeleteMeasure();
    void dialogTrackInsert();
    void dialogTrackDelete();
    void dialogTrackMove();
    void dialogTrackCopy();
    void dialogTrackCombine();
    void dialogTrackRechannel();
    void dialogTrackSplit();

    // Archivo
    void newProject();
    void openDialog();
    void save (std::function<void (bool)> done = {});
    void saveAs (std::function<void (bool)> done = {});
    void exportMidiDialog();
    void exportAudioDialog();
    /** Imprimir o guardar la partitura en PDF (toPrinter: se abre en el visor para imprimirla). */
    void printDialog (bool toPrinter);
    juce::File importedFrom; // MIDI del que viene la obra (para el título al imprimir)
    void exportAudio (const juce::File& file, int formatIndex, double rate, bool avoidClipping);
    /** El metrónomo: encender, cuándo (siempre o solo al grabar), sonido, volumen, acento. */
    void showMetronomeSettings();
    void showMetricAccentsSettings();
    /** El panel de Configuración, por esa sección (si ya está abierto, va a ella). */
    void showConfig (const juce::String& section);
    /** Cierra la configuración y va a otro sitio (donde se ajusta de verdad lo que se buscaba en ella). */
    void leaveConfigFor (std::function<void()> then);
    std::vector<ConfigPanel::Section> configSections();
    juce::Component::SafePointer<ConfigPanel> configPanel;
    std::unique_ptr<juce::Component> createAudioPanel();
    std::unique_ptr<juce::Component> createTouchAidPanel();
    /** Lo que se puede hacer con los sonidos General MIDI (los números, los de su menú). */
    void gmMapAction (int what, int program, std::shared_ptr<SynthPatch> patch);
    void showDynamicsBlend (int focusTrack = -1);
    void showPlayingRead();
    void updateMetronome();
    /** El sonido, a la tele: Chromecast (sin dar de alta nada, como cam-ui) o DLNA. */
    void showCastToTv();
    /** Lo que va retrasado el cursor porque suena en la tele (0 si no). */
    double castDelay() const;
    double castDelayAdjust = 0.0; // ajuste a mano (se suma al medido)
    void showHelp();
    void invoke (int command);
    void showError (const juce::String& title, const juce::String& message);

    ClassicLook look;
    std::array<ClassicLook, kNumThemeZones> zoneLooks; // una por zona del tema: la heredan sus controles
    juce::ApplicationProperties settings;
    PluginManager plugins;
    AudioEngine engine;
    MusicFont music;
    Project project;
    TrackActions actions;

    TransportBar transport { project };
    Palette palette { project, music };
    /** La paleta a su tamaño (Ctrl+rueda encima): acoplada o en su ventana. */
    /** Franja que anuncia, mientras se arrastra la paleta flotante, que al soltarla se acopla. */
    struct DockHint : public juce::Component
    {
        DockHint() { setInterceptsMouseClicks (false, false); }
        void paint (juce::Graphics& g) override
        {
            // El hueco que ocupará la paleta: relleno azul suave y borde discontinuo
            auto r = getLocalBounds().toFloat().reduced (1.5f);
            g.setColour (juce::Colour (0x402f7fe0));
            g.fillRoundedRectangle (r, 4.0f);
            juce::Path outline;
            outline.addRoundedRectangle (r, 4.0f);
            juce::Path dashed;
            const float dashes[] = { 7.0f, 4.0f };
            juce::PathStrokeType (2.0f).createDashedStroke (dashed, outline, dashes, 2);
            g.setColour (juce::Colour (0xff2f7fe0));
            g.fillPath (dashed);
            g.setFont (juce::FontOptions (13.0f, juce::Font::bold));
            g.drawFittedText (juce::String::fromUTF8 ("Suelta aquí para acoplar"), getLocalBounds().reduced (6), juce::Justification::centred, 4);
        }
    } dockHint;
    bool paletteWouldDock() const;
    void showDockHint (bool show);

    //======================================================= en un móvil (ver PhoneBar.h)
    PhoneBar phoneBar { palette };
    bool phone = false, phoneTools = true, phoneChannel = true, phoneKeys = false;
    /** ¿Pantalla táctil del tamaño de un móvil, y no se ha pedido verlo como en el PC? */
    bool wantsPhone() const;
    void setPhone (bool on);
    void phoneTap (PhoneBar::Button, juce::Component&);
    void phoneHold (PhoneBar::Button, juce::Component&);
    /** Un menú para el dedo: los submenús no salen al lado (había que pasar por encima, y no cabían), sino en su sitio. */
    void showPhoneMenu (std::shared_ptr<juce::PopupMenu>, std::vector<std::shared_ptr<juce::PopupMenu>> from = {});
    void refreshPhoneBar();
    void layoutPhone (juce::Rectangle<int>);
    static constexpr int phoneMenuItem = recentMenuClear + 1;

    struct PaletteHolder : public juce::Component
    {
        explicit PaletteHolder (MainComponent& o) : owner (o) {}
        void resized() override;
        void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
        MainComponent& owner;
    } paletteHolder { *this };
    double paletteZoom = DefaultSizes::palette; // el tamaño que se ve como «100 %», «90 %»... (Ctrl+rueda)
    /** El tamaño de verdad de la paleta: su 100 % es más pequeño que el dibujo de partida (38 px por botón)
        en Windows y Linux; ver Palette::baseScale. */
    double paletteScale() const { return phone ? 1.0 : paletteZoom * Palette::baseScale; }
    void fitPaletteWindow();
    StepEntryPanel stepPanel { project };
    ScoreCanvas canvas { project, music };
    Ruler ruler { project, canvas };
    /** El piano roll: la misma música que la partitura, vista por teclas. Va en su sitio (se ve una cosa o la
        otra) y con su misma regla. */
    PianoRoll pianoRoll { project, canvas };
    bool pianoRollView = false;
    void setPianoRollView (bool on);
    /** Las dos pestañas de encima de la partitura: «Partitura» y «Piano roll»; con el piano roll, también el
        nombre de la pista que enseña. */
    struct ViewTabs : public juce::Component
    {
        explicit ViewTabs (MainComponent& m) : owner (m) { setWantsKeyboardFocus (false); }
        void paint (juce::Graphics&) override;
        void mouseDown (const juce::MouseEvent&) override;
        void mouseMove (const juce::MouseEvent&) override;
        void mouseExit (const juce::MouseEvent&) override;
        juce::Rectangle<int> tabBounds (int index) const;
        MainComponent& owner;
        int hover = -1;
    } viewTabs { *this };
    TracksArea tracksArea { *this };
    juce::Viewport viewport;
    juce::ScrollBar hScroll { false };
    juce::Viewport mixerViewport;
    juce::Component mixerContent;
    MasterStrip master;
    juce::Label status;
    juce::String statusNotice;           // aviso temporal en la barra de estado (p. ej. actualizaciones)
    juce::uint32 statusNoticeUntil = 0;
    std::unique_ptr<UpdateController> updates;
    double toolbarZoom = DefaultSizes::toolbar, mixerZoom = DefaultSizes::mixer;
    /** Barra de botones y mezclador encogidos (para pantallas pequeñas), cada uno con su botón. */
    bool toolbarCompact = false, mixerCompact = false;
    /** Botón de encoger / desplegar el mezclador, a la derecha de su título. */
    struct ChevronButton : public juce::Button
    {
        ChevronButton() : juce::Button ("mezclador") { setWantsKeyboardFocus (false); }
        bool pointsUp = false;
        std::function<juce::Colour()> ink;
        void paintButton (juce::Graphics&, bool over, bool down) override;
    } mixerCompactButton;
    void setToolbarCompact (bool);
    void setMixerCompact (bool);
    void toggleFullScreen();
    /** El SF2 de serie, en segundo plano: se abre en otro hilo y, si falta (la web, la primera vez), se baja solo. */
    void prepareSoundFont();
    /** Cómo va, para la lista de instrumentos y Configuración; vacío si ya está. */
    juce::String soundFontStatus() const;
    void soundFontProgress (double fraction);
    /** Antes de grabar o exportar: esperar a que las pistas SF2 tengan ya su sonido. */
    void whenSoundsReady (std::function<void (bool go)> then);
    double soundFontFetched = -1.0;  // 0-1 mientras se baja
    bool soundFontFailed = false;    // no se pudo: se vuelve a intentar más tarde
    void chooseGeneralMidi (uint32_t trackId, int program, bool recorded);
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    void mouseDown (const juce::MouseEvent& e) override { handleMouseShortcut (e, nullptr); }
    void mouseUp (const juce::MouseEvent&) override;

    // Recuperación del trabajo y plugins que hacen que se cierre
    juce::File stateFile (const char* name) const;
    /** Las obras publicadas ya bajadas (al abrirlas o escucharlas) se guardan en este equipo, hasta un tamaño
        (se quitan las que hace más que no se usan): la próxima vez no hay que bajarlas. */
    juce::File worksCacheFolder() const;
    juce::File cachedWork (const library::Entry& e);
    void storeCachedWork (const library::Entry& e, const juce::File& downloaded);
    void trimWorksCache();
    void showWorksCacheSettings();
    void publishInBackground (const juce::String& owner, const juce::String& path, const juce::MemoryBlock& data, const juce::String& sha);
    bool previewStored = false; // la que se escucha ya se guardó entre las bajadas
    /** Lo que se publica en segundo plano: de uno en uno; cada cosa se guarda antes en este equipo
        (carpeta «por-publicar») y se quita al subirse, así que de lo que falle se pregunta al volver si subirlo. */
    struct PublishJob { juce::String id, owner, path, sha; juce::MemoryBlock data; bool retry = false; };
    std::vector<PublishJob> publishQueue;
    bool publishActive = false;
    juce::String publishPath;
    double publishFraction = 0.0;
    juce::Component::SafePointer<juce::AlertWindow> publishExitDialog;
    void startNextPublish();
    void retryPendingPublishes();
    void writeSessionMarker();
    void autosaveIfNeeded();
    void clearAutosaves();
    /** Las copias con fecha y hora (Archivo > Copias de seguridad). */
    backups::Store backupStore() const { return backups::Store (stateFile ("copias-de-seguridad")); }
    /** Con qué nombre se guardan las copias de la obra abierta. */
    juce::String backupName() const;
    juce::String workName; // sin archivo propio: de dónde salió (el MIDI importado, la copia abierta)
    /** El sonido grabado de la obra, a un archivo aparte (una vez), para los guardados automáticos; wait: esperar
        a que esté escrito (al salir). */
    void keepSoundForBackups (bool wait);
    juce::String backupSoundRef();
    const void* backupSoundOf = nullptr;
    juce::String backupSoundSignature, backupSoundName, backupSoundKept;
    /** Lo que hay ahora mismo sin guardar, a una copia nueva (antes de descartarlo). */
    void backupNow (bool evenIfSaved = false);
    /** Guardados automáticos que quedaron de un cierre de golpe: cada uno a su copia, antes de tocar nada. */
    void keepLeftoverAutosaves (const juce::String& work);
    void showBackups();
    void keepSkippedPlugins (Song& song) const;
    void storeSongForSaving (Song& song);
    juce::StringArray loadingPlugins;      // plugins cargándose ahora mismo
    juce::StringArray skipPluginNames;     // no cargar en esta sesión (se cerró al cargarlos)
    std::map<uint32_t, std::pair<juce::String, juce::MemoryBlock>> skippedInstruments;
    std::map<uint32_t, std::vector<Track::InsertEffect>> skippedInserts;
    int changeCount = 0, autosavedChangeCount = 0;
    juce::uint32 nextBackup = 0; // cuándo toca la siguiente copia con fecha (0: al próximo cambio se pone)
    juce::uint32 lastAutosaveCheck = 0, lastChangeTime = 0, firstUnsavedChangeTime = 0;
    /** El estado de los plugins del último guardado completo: mientras suena se reutiliza
        (pedírselo a un plugin en plena reproducción podría cortar el sonido). */
    std::map<uint32_t, Track> pluginStateCache;
    std::vector<Track::InsertEffect> masterInsertCache;
    int instrumentsLoad = 0; // qué carga de instrumentos es la de ahora (lo que llegue de otra no cuenta)
    // Los plugins cuya ventana se ha abierto, y cómo estaban al abrirla: solo a esos se les ha podido cambiar el sonido
    std::map<std::pair<uint32_t, int>, juce::String> openedPlugins;
    juce::String pluginStatePrint (uint32_t trackId, int slot);
    void notePluginOpened (uint32_t trackId, int slot);
    juce::String pluginsPrint (const Song& withPlugins);
    void songForAutosave (Song& copy, bool full);
    bool sessionMarkerActive = false;
    bool previousMarkerExisted = false;   // la marca de la vez anterior, leída al arrancar
    juce::var previousMarker;
    /** Abierta por un enlace (?obra=...): una sesión aparte, que no se recupera ni toca la de siempre
        (ni la marca de sesión abierta, ni los guardados automáticos, ni el tema ni las opciones). */
    bool ephemeralSession = false;
    juce::String autoChosenOutput;
    struct { juce::int64 mouse = -1; int change = 0; int midi = 0; bool playing = false; } activitySeen; // para «hizo algo aquí» (En directo) // la salida de audio elegida sola (la tuya no estaba): no se guarda como tuya
    /** El tema que se ve es el que trae la obra abierta (tal cual: su huella), y su disposición: lo que
        llega de tus otros equipos (sincronizar) no los cambia mientras siga abierta. */
    juce::String songThemeShown;
    bool songLayoutShown = false;
    juce::String themeSignature() const;
    bool recoveryPending = true; // hasta comprobar al arrancar si hay algo que recuperar
    static MainComponent* instance;
    juce::TooltipWindow tooltips { this, 600 };

    juce::OwnedArray<MixerStrip> strips;
    std::map<uint32_t, std::unique_ptr<PluginWindow>> editorWindows;
    std::map<std::pair<uint32_t, int>, std::unique_ptr<PluginWindow>> insertWindows; // (pista, ranura de efecto)
    std::unique_ptr<juce::FileChooser> chooser;
    std::unique_ptr<ToolWindow> paletteWindow, stepWindow, midiListWindow;
    std::unique_ptr<MidiListPanel> midiListPanel;

    bool showScore = true, showMixer = true, showMidiList = false;
    juce::Rectangle<int> scoreTitle, mixerTitle;
    int knownStructure = -1;
    bool wasPlaying = false;

    // Transporte y grabación
    bool recording = false, stepMode = false, paused = false;
    int playStartTick = 0;
    int lastCursorTick = 0;
    double pausedAt = -1.0;
    double lastMidiNoteTime = 0.0;
    struct PendingNote { double start; int velocity; int track; int pitch; };
    /** Las notas que se están tocando al grabar: por teclado y tecla (la nota que escriben, transpuesta, dentro). */
    std::map<std::pair<juce::String, int>, PendingNote> pendingNotes;
    void writeRecordedNote (const PendingNote&, double end);
    bool recordCheckpointed = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MainComponent)
};
} // namespace ss
