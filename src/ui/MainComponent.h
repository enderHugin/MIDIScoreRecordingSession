// MainComponent.h
#pragma once
#include "../audio/AudioEngine.h"
#include "../audio/PluginManager.h"
#include "../model/Project.h"
#include "MusicFont.h"
#include "Palette.h"
#include "PluginWindow.h"
#include "ScoreCanvas.h"
#include "TrackPanels.h"
#include "TransportBar.h"
#include <map>

namespace ss
{
class MainComponent : public juce::Component,
                      public juce::MenuBarModel,
                      private juce::ChangeListener,
                      private juce::ScrollBar::Listener,
                      private juce::Timer
{
public:
    MainComponent();
    ~MainComponent() override;

    std::function<void (const juce::String&)> onTitleChanged;

    void openFile (const juce::File& file);
    /** Pregunta si hay que guardar y, si se puede continuar, llama a then(). */
    void maybeSave (std::function<void()> then);
    void focusScore();
    /** Coloca la paleta como estaba la última vez (flotante o acoplada). Llamar con la ventana ya visible. */
    void restorePalette();
    void setPaletteFloating (bool shouldFloat);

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
        cmdNew = 1, cmdOpen, cmdSave, cmdSaveAs, cmdImportMidi, cmdExportMidi, cmdQuit,
        cmdUndo, cmdRedo, cmdCut, cmdCopy, cmdPaste, cmdDelete, cmdSelectAll,
        cmdAddTrack, cmdRemoveTrack, cmdScanPlugins, cmdOpenEditor,
        cmdAudioSettings, cmdToggleKeyboardMode, cmdToggleMixer, cmdTogglePalette,
        cmdHelp, cmdAbout
    };

    /** Contenedor desplazable verticalmente: cabeceras de pista + partitura. */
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
    void layoutTracks();

    void togglePlay();
    void stopPlayback();
    void chooseInstrument (int trackIndex, juce::Component& anchor);
    void openEditor (int trackIndex);
    void closeEditor (uint32_t trackId);
    void loadInstrumentsFromSong();

    void newProject();
    void openDialog();
    void save (std::function<void (bool)> done = {});
    void saveAs (std::function<void (bool)> done = {});
    void exportMidiDialog();
    void showAudioSettings();
    void showHelp();
    void invoke (int command);
    void showError (const juce::String& title, const juce::String& message);

    /** Tema claro, con tonos beige parecidos a los programas de Windows de los 90. */
    struct ClassicLook : public juce::LookAndFeel_V4
    {
        ClassicLook();
    };
    ClassicLook look;
    juce::ApplicationProperties settings;
    PluginManager plugins;
    AudioEngine engine;
    MusicFont music;
    Project project;
    TrackActions actions;

    TransportBar transport { project };
    Palette palette { project, music };
    ScoreCanvas canvas { project, music };
    TracksArea tracksArea { *this };
    juce::Viewport viewport;
    juce::ScrollBar hScroll { false };
    juce::Viewport mixerViewport;
    juce::Component mixerContent;
    MasterStrip master;
    juce::Label status;
    juce::TooltipWindow tooltips { this, 600 };

    juce::OwnedArray<TrackHeader> headers;
    juce::OwnedArray<MixerStrip> strips;
    std::map<uint32_t, std::unique_ptr<PluginWindow>> editorWindows;
    std::unique_ptr<juce::FileChooser> chooser;
    std::unique_ptr<PaletteWindow> paletteWindow;

    bool showMixer = true;
    int knownStructure = -1;
    bool wasPlaying = false;
    double lastMidiNoteTime = 0.0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MainComponent)
};
} // namespace ss
