// MainComponent.cpp
#include "MainComponent.h"
#include "../model/Notation.h"
#include "../model/SongIO.h"
#include "HelpText.h"
#include <juce_audio_utils/juce_audio_utils.h>

namespace ss
{
namespace
{
juce::PropertiesFile& initSettings (juce::ApplicationProperties& props)
{
    juce::PropertiesFile::Options options;
    options.applicationName = "ScoreSession";
    options.filenameSuffix = ".settings";
    options.folderName = "ScoreSession";
    options.osxLibrarySubFolder = "Application Support";
    props.setStorageParameters (options);
    return *props.getUserSettings();
}

const juce::String projectExtension = ".sesion";
} // namespace

//==============================================================================
MainComponent::ClassicLook::ClassicLook()
{
    auto scheme = juce::LookAndFeel_V4::getLightColourScheme();
    scheme.setUIColour (ColourScheme::windowBackground, juce::Colour (0xffd9d5cc));
    scheme.setUIColour (ColourScheme::widgetBackground, juce::Colour (0xffefece5));
    scheme.setUIColour (ColourScheme::menuBackground, juce::Colour (0xfff4f1ea));
    scheme.setUIColour (ColourScheme::outline, juce::Colour (0xff9a958a));
    scheme.setUIColour (ColourScheme::defaultText, juce::Colours::black);
    scheme.setUIColour (ColourScheme::defaultFill, juce::Colour (0xff3d7fc4));
    scheme.setUIColour (ColourScheme::highlightedText, juce::Colours::white);
    scheme.setUIColour (ColourScheme::highlightedFill, juce::Colour (0xff3d7fc4));
    scheme.setUIColour (ColourScheme::menuText, juce::Colours::black);
    setColourScheme (scheme);
    setColour (juce::TextButton::buttonColourId, juce::Colour (0xffefece5));
    setColour (juce::TextButton::textColourOffId, juce::Colours::black);
    setColour (juce::ComboBox::backgroundColourId, juce::Colours::white);
    setColour (juce::Label::textColourId, juce::Colours::black);
    setColour (juce::Slider::textBoxTextColourId, juce::Colours::black);
    setColour (juce::Slider::textBoxBackgroundColourId, juce::Colours::white);
    setColour (juce::TooltipWindow::backgroundColourId, juce::Colour (0xfffff8d8));
    setColour (juce::TooltipWindow::textColourId, juce::Colours::black);
    setColour (juce::PopupMenu::backgroundColourId, juce::Colour (0xfff4f1ea));
}

MainComponent::MainComponent()
    : plugins (initSettings (settings)), engine (plugins)
{
    juce::LookAndFeel::setDefaultLookAndFeel (&look);
    auto audioState = settings.getUserSettings()->getXmlValue ("audioState");
    engine.initialise (audioState.get());

    actions.select = [this] (int i) { project.setCurrentTrack (i); focusScore(); };
    actions.chooseInstrument = [this] (int i, juce::Component& anchor) { chooseInstrument (i, anchor); };
    actions.openEditor = [this] (int i) { openEditor (i); };
    actions.instrumentName = [this] (int i)
    {
        return i < (int) project.song.tracks.size() ? engine.instrumentName (project.song.tracks[(size_t) i].id) : juce::String();
    };
    actions.level = [this] (int i)
    {
        return i < (int) project.song.tracks.size() ? engine.trackLevel (project.song.tracks[(size_t) i].id) : 0.0f;
    };

    transport.onNew = [this] { invoke (cmdNew); };
    transport.onOpen = [this] { invoke (cmdOpen); };
    transport.onSave = [this] { invoke (cmdSave); };
    transport.onRewind = [this] { project.setCursor (0); canvas.scrollTick = 0; updateScrollBar(); focusScore(); };
    transport.onStop = [this] { stopPlayback(); focusScore(); };
    transport.onPlay = [this] { if (! engine.isPlaying()) togglePlay(); focusScore(); };
    transport.onFocusScore = [this] { focusScore(); };
    transport.onZoom = [this] (double f) { canvas.zoom (f, (float) canvas.clefZoneWidth() + 10.0f); focusScore(); };
    addAndMakeVisible (transport);

    palette.onAction = [this] { focusScore(); };
    addAndMakeVisible (palette);

    canvas.onPreview = [this] (int pitch) { engine.previewNote (pitch); };
    canvas.getPlayhead = [this] { return engine.isPlaying() ? engine.positionTicks() : -1.0; };
    canvas.onTogglePlay = [this] { togglePlay(); };
    canvas.onViewChanged = [this] { updateScrollBar(); };
    tracksArea.addAndMakeVisible (canvas);

    viewport.setViewedComponent (&tracksArea, false);
    viewport.setScrollBarsShown (true, false);
    addAndMakeVisible (viewport);

    hScroll.addListener (this);
    hScroll.setAutoHide (false);
    addAndMakeVisible (hScroll);

    mixerViewport.setViewedComponent (&mixerContent, false);
    mixerViewport.setScrollBarsShown (false, true);
    addAndMakeVisible (mixerViewport);

    master.onVolume = [this] (float v) { engine.setMasterVolume (v); };
    master.level = [this] { return engine.masterLevel(); };
    addAndMakeVisible (master);

    status.setFont (juce::FontOptions (12.0f));
    status.setColour (juce::Label::backgroundColourId, juce::Colour (0xffd9d5cc));
    addAndMakeVisible (status);

    // Teclado MIDI: escritura paso a paso cuando no se está reproduciendo.
    engine.onMidiNoteOn = [this] (int pitch, int)
    {
        if (engine.isPlaying())
            return;
        const double now = juce::Time::getMillisecondCounterHiRes() * 0.001;
        const bool chord = now - lastMidiNoteTime < 0.06;
        lastMidiNoteTime = now;
        project.enterPitch (pitch, chord);
        canvas.ensureTickVisible (project.cursorTick);
    };

    project.addChangeListener (this);
    setSize (1280, 820);
    projectChanged();
    startTimerHz (30);
}

MainComponent::~MainComponent()
{
    stopTimer();
    if (paletteWindow != nullptr)
    {
        settings.getUserSettings()->setValue ("paletteX", paletteWindow->getX());
        settings.getUserSettings()->setValue ("paletteY", paletteWindow->getY());
        paletteWindow.reset();
    }
    project.removeChangeListener (this);
    hScroll.removeListener (this);
    editorWindows.clear();

    if (auto state = engine.deviceManager.createStateXml())
        settings.getUserSettings()->setValue ("audioState", state.get());
    settings.saveIfNeeded();

    engine.shutdown();
    juce::LookAndFeel::setDefaultLookAndFeel (nullptr);
}

//==============================================================================
void MainComponent::focusScore()
{
    if (canvas.isShowing())
        canvas.grabKeyboardFocus();
}

void MainComponent::restorePalette()
{
    setPaletteFloating (settings.getUserSettings()->getBoolValue ("paletteFloating", true));
}

void MainComponent::setPaletteFloating (bool shouldFloat)
{
    settings.getUserSettings()->setValue ("paletteFloating", shouldFloat);

    if (shouldFloat && paletteWindow == nullptr)
    {
        removeChildComponent (&palette);
        paletteWindow = std::make_unique<PaletteWindow> (palette);
        paletteWindow->onClose = [this] { juce::MessageManager::callAsync ([this] { setPaletteFloating (false); }); };

        // Posición guardada, o junto a la esquina superior izquierda de la partitura
        auto* props = settings.getUserSettings();
        const auto origin = viewport.getScreenPosition();
        juce::Point<int> pos (props->getIntValue ("paletteX", origin.x + TrackHeader::width + 12),
                              props->getIntValue ("paletteY", origin.y + 12));
        const auto& displays = juce::Desktop::getInstance().getDisplays();
        if (displays.getDisplayForPoint (pos) == nullptr)
            pos = { origin.x + TrackHeader::width + 12, origin.y + 12 };
        paletteWindow->setTopLeftPosition (pos);
        paletteWindow->setVisible (true);
    }
    else if (! shouldFloat && paletteWindow != nullptr)
    {
        settings.getUserSettings()->setValue ("paletteX", paletteWindow->getX());
        settings.getUserSettings()->setValue ("paletteY", paletteWindow->getY());
        paletteWindow.reset();
        addAndMakeVisible (palette);
    }

    resized();
    menuItemsChanged();
    focusScore();
}

void MainComponent::paint (juce::Graphics& g)
{
    g.fillAll (juce::Colour (0xffd9d5cc));
}

void MainComponent::resized()
{
    auto r = getLocalBounds();
    transport.setBounds (r.removeFromTop (46));
    status.setBounds (r.removeFromBottom (22));

    if (showMixer)
    {
        auto mixer = r.removeFromBottom (236);
        master.setBounds (mixer.removeFromRight (96));
        mixerViewport.setBounds (mixer);
    }
    mixerViewport.setVisible (showMixer);
    master.setVisible (showMixer);

    if (paletteWindow == nullptr)
        palette.setBounds (r.removeFromLeft (Palette::preferredWidth));
    auto scroll = r.removeFromBottom (14);
    hScroll.setBounds (scroll.withTrimmedLeft (TrackHeader::width));
    viewport.setBounds (r);
    layoutTracks();
}

void MainComponent::layoutTracks()
{
    const int width = viewport.getMaximumVisibleWidth();
    tracksArea.setSize (width, juce::jmax (canvas.totalHeight(), viewport.getMaximumVisibleHeight()));
    tracksArea.resized();

    int x = 0;
    for (auto* s : strips)
    {
        s->setBounds (x, 0, MixerStrip::width, juce::jmax (100, mixerViewport.getHeight() - 10));
        x += MixerStrip::width;
    }
    mixerContent.setSize (juce::jmax (x, 1), juce::jmax (100, mixerViewport.getHeight() - 10));
    updateScrollBar();
}

void MainComponent::TracksArea::resized()
{
    auto& o = owner;
    o.canvas.setBounds (TrackHeader::width, 0, getWidth() - TrackHeader::width, getHeight());
    int y = 0;
    for (int i = 0; i < o.headers.size() && i < (int) o.project.song.tracks.size(); ++i)
    {
        const int h = ScoreCanvas::rowHeight (o.project.song.tracks[(size_t) i]);
        o.headers[i]->setBounds (0, y, TrackHeader::width, h);
        y += h;
    }
}

//==============================================================================
void MainComponent::changeListenerCallback (juce::ChangeBroadcaster*)
{
    projectChanged();
}

void MainComponent::projectChanged()
{
    if (knownStructure != project.structureVersion)
    {
        knownStructure = project.structureVersion;
        engine.syncTracks (project.song);

        // Cierra ventanas de plugins de pistas que ya no existen
        for (auto it = editorWindows.begin(); it != editorWindows.end();)
        {
            if (project.song.findTrack (it->first) == nullptr) it = editorWindows.erase (it);
            else ++it;
        }
        rebuildTrackPanels();
    }

    engine.updateSequence (project.song);
    if (auto* t = project.track())
        engine.setLiveTrack (t->id, t->channel);

    for (auto* h : headers) h->refresh();
    for (auto* s : strips) s->refresh();
    palette.refresh();
    transport.refresh (engine.isPlaying());
    if (! engine.isPlaying())
        transport.setPosition (project.cursorTick);

    layoutTracks();
    canvas.repaint();
    updateTitle();
    updateStatus();
    menuItemsChanged();
}

void MainComponent::rebuildTrackPanels()
{
    headers.clear();
    strips.clear();
    for (int i = 0; i < (int) project.song.tracks.size(); ++i)
    {
        tracksArea.addAndMakeVisible (headers.add (new TrackHeader (project, actions, i)));
        mixerContent.addAndMakeVisible (strips.add (new MixerStrip (project, actions, i)));
    }
    layoutTracks();
}

void MainComponent::updateScrollBar()
{
    const double total = juce::jmax ((double) project.song.endTick() + project.song.ticksPerMeasure() * 8,
                                     canvas.scrollTick + canvas.visibleTicks() * 1.5);
    hScroll.setRangeLimits (0.0, total, juce::dontSendNotification);
    hScroll.setCurrentRange (canvas.scrollTick, canvas.visibleTicks(), juce::dontSendNotification);
}

void MainComponent::scrollBarMoved (juce::ScrollBar*, double start)
{
    canvas.scrollTick = juce::jmax (0.0, start);
    canvas.repaint();
}

void MainComponent::updateTitle()
{
    juce::String title ("ScoreSession - ");
    title << (project.file.existsAsFile() ? project.file.getFileName() : txt ("Sin título"));
    if (project.dirty)
        title << " *";
    if (onTitleChanged)
        onTitleChanged (title);
}

void MainComponent::updateStatus()
{
    const auto& song = project.song;
    juce::String text;
    if (auto* t = project.track())
        text << t->name << "  |  ";

    const int tpm = song.ticksPerMeasure();
    text << txt ("Cursor: compás ") << (project.cursorTick / tpm + 1)
         << ", tiempo " << ((project.cursorTick % tpm) / song.ticksPerBeat() + 1)
         << "  |  Figura: " << notation::durationName (project.inputLength());

    if (! project.selection.empty())
    {
        if (project.selection.size() == 1)
        {
            project.forEachSelected ([&] (Track&, Note& n)
            {
                text << txt ("  |  Selección: ") << notation::noteName (n.pitch, song.keyFifths, n.spelling)
                     << " (" << notation::durationName (n.length) << ")";
            });
        }
        else
        {
            text << txt ("  |  Selección: ") << (int) project.selection.size() << " notas";
        }
    }

    text << "  |  " << (project.pianoMode ? txt ("Teclado: piano, octava ") + juce::String (project.pianoOctave)
                                          : txt ("Teclado: letras (C D E F G A B)"))
         << txt ("  |  F1: atajos");
    status.setText (text, juce::dontSendNotification);
}

void MainComponent::timerCallback()
{
    const bool playing = engine.isPlaying();
    if (playing)
    {
        const double pos = engine.positionTicks();
        transport.setPosition (pos);
        if (pos > canvas.scrollTick + canvas.visibleTicks() * 0.9 || pos < canvas.scrollTick)
        {
            canvas.scrollTick = juce::jmax (0.0, pos - canvas.visibleTicks() * 0.1);
            updateScrollBar();
        }
        canvas.repaint();
    }

    if (playing != wasPlaying)
    {
        wasPlaying = playing;
        transport.refresh (playing);
        if (! playing)
        {
            transport.setPosition (project.cursorTick);
            canvas.repaint();
        }
    }

    for (auto* s : strips) s->updateMeter();
    master.updateMeter();

    // La paleta flotante se oculta cuando se usa otro programa (como en los programas clásicos)
    if (paletteWindow != nullptr)
    {
        const bool foreground = juce::Process::isForegroundProcess();
        if (paletteWindow->isVisible() != foreground)
            paletteWindow->setVisible (foreground);
    }
}

//==============================================================================
void MainComponent::togglePlay()
{
    if (engine.isPlaying())
        stopPlayback();
    else
    {
        engine.updateSequence (project.song);
        engine.play (project.cursorTick);
    }
}

void MainComponent::stopPlayback()
{
    engine.stop();
}

void MainComponent::chooseInstrument (int trackIndex, juce::Component& anchor)
{
    if (trackIndex >= (int) project.song.tracks.size())
        return;
    project.setCurrentTrack (trackIndex);
    const uint32_t trackId = project.song.tracks[(size_t) trackIndex].id;

    auto instruments = plugins.instruments();
    std::sort (instruments.begin(), instruments.end(), [] (const auto& a, const auto& b)
    {
        return a.manufacturerName + a.name < b.manufacturerName + b.name;
    });

    juce::PopupMenu menu;
    menu.addSectionHeader ("Instrumento de la pista");
    menu.addItem (1, txt ("Sintetizador básico (interno)"));
    menu.addSeparator();

    if (instruments.isEmpty())
        menu.addItem (-1, txt ("(No hay plugins: usa \"Buscar plugins...\")"), false);

    std::map<juce::String, juce::PopupMenu> byMaker;
    for (int i = 0; i < instruments.size(); ++i)
        byMaker[instruments[i].manufacturerName.isNotEmpty() ? instruments[i].manufacturerName : "Otros"]
            .addItem (100 + i, instruments[i].name + " (" + instruments[i].pluginFormatName + ")");
    for (auto& [maker, sub] : byMaker)
        menu.addSubMenu (maker, sub);

    menu.addSeparator();
    menu.addItem (2, "Buscar plugins...");

    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&anchor),
        [this, trackId, instruments] (int result)
        {
            if (result == 1)
            {
                closeEditor (trackId);
                engine.useBasicSynth (trackId);
                project.notifyChanged();
            }
            else if (result == 2)
            {
                plugins.showScanner();
            }
            else if (result >= 100 && result - 100 < instruments.size())
            {
                const auto desc = instruments[result - 100];
                closeEditor (trackId);
                engine.loadPlugin (trackId, desc, {}, [this, trackId, desc] (const juce::String& error)
                {
                    if (error.isNotEmpty())
                    {
                        showError ("No se pudo cargar el instrumento", error);
                        return;
                    }
                    project.notifyChanged();
                    const int index = project.song.indexOfTrack (trackId);
                    if (index >= 0)
                        openEditor (index);
                });
            }
            focusScore();
        });
}

void MainComponent::openEditor (int trackIndex)
{
    if (trackIndex < 0 || trackIndex >= (int) project.song.tracks.size())
        return;
    const auto& track = project.song.tracks[(size_t) trackIndex];

    if (auto it = editorWindows.find (track.id); it != editorWindows.end())
    {
        it->second->toFront (true);
        return;
    }

    auto* processor = engine.getProcessor (track.id);
    if (processor == nullptr || ! processor->hasEditor())
    {
        juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::InfoIcon, "Instrumento",
            txt ("El sintetizador básico no tiene ventana propia.\nElige un plugin (Pianoteq, Philharmonik...) "
                 "con el botón de instrumento del mezclador."));
        return;
    }

    const uint32_t id = track.id;
    auto window = std::make_unique<PluginWindow> (*processor, track.name + " - " + processor->getName());
    window->onClose = [this, id] { juce::MessageManager::callAsync ([this, id] { closeEditor (id); }); };
    editorWindows[id] = std::move (window);
}

void MainComponent::closeEditor (uint32_t trackId)
{
    editorWindows.erase (trackId);
}

void MainComponent::loadInstrumentsFromSong()
{
    engine.syncTracks (project.song);
    auto missing = std::make_shared<juce::StringArray>();

    for (auto& t : project.song.tracks)
    {
        if (t.pluginXml.isEmpty())
            continue;

        juce::PluginDescription desc;
        auto xml = juce::parseXML (t.pluginXml);
        if (xml == nullptr || ! desc.loadFromXml (*xml))
            continue;

        engine.loadPlugin (t.id, desc, t.pluginState, [this, missing, name = desc.name] (const juce::String& error)
        {
            if (error.isNotEmpty())
            {
                missing->addIfNotAlreadyThere (name);
                showError ("Faltan instrumentos",
                           txt ("No se pudieron cargar: ") + missing->joinIntoString (", ")
                               + txt (".\nEsas pistas usarán el sintetizador básico."));
            }
            project.notifyChanged (false);
        });
    }
}

//==============================================================================
void MainComponent::maybeSave (std::function<void()> then)
{
    if (! project.dirty)
    {
        then();
        return;
    }

    auto options = juce::MessageBoxOptions()
                       .withIconType (juce::MessageBoxIconType::QuestionIcon)
                       .withTitle ("Cambios sin guardar")
                       .withMessage (txt ("¿Quieres guardar los cambios?"))
                       .withButton ("Guardar")
                       .withButton ("No guardar")
                       .withButton ("Cancelar")
                       .withAssociatedComponent (this);

    juce::AlertWindow::showAsync (options, [this, then] (int result)
    {
        if (result == 1)
            save ([then] (bool ok) { if (ok) then(); });
        else if (result == 2)
            then();
    });
}

void MainComponent::newProject()
{
    maybeSave ([this]
    {
        stopPlayback();
        editorWindows.clear();
        project.newSong();
        engine.syncTracks (project.song);
        canvas.scrollTick = 0;
        focusScore();
    });
}

void MainComponent::openFile (const juce::File& file)
{
    Song song;
    juce::String error;
    const bool isMidi = file.hasFileExtension ("mid;midi;kar;rmi");
    const bool ok = isMidi ? io::importMidi (file, song, error) : io::loadProject (file, song, error);
    if (! ok)
    {
        showError ("No se pudo abrir el archivo", error);
        return;
    }

    stopPlayback();
    editorWindows.clear();
    project.setSong (std::move (song), isMidi ? juce::File() : file);
    canvas.scrollTick = 0;
    loadInstrumentsFromSong();
    settings.getUserSettings()->setValue ("lastFolder", file.getParentDirectory().getFullPathName());
    focusScore();
}

void MainComponent::openDialog()
{
    maybeSave ([this]
    {
        chooser = std::make_unique<juce::FileChooser> ("Abrir",
            juce::File (settings.getUserSettings()->getValue ("lastFolder")), "*.sesion;*.mid;*.midi;*.kar");
        chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                              [this] (const juce::FileChooser& fc)
                              {
                                  const auto file = fc.getResult();
                                  if (file.existsAsFile())
                                      openFile (file);
                              });
    });
}

void MainComponent::save (std::function<void (bool)> done)
{
    if (! project.file.getFullPathName().endsWith (projectExtension))
    {
        saveAs (std::move (done));
        return;
    }

    engine.storeInstrumentStates (project.song);
    juce::String error;
    const bool ok = io::saveProject (project.song, project.file, error);
    if (ok)
    {
        project.dirty = false;
        project.notifyChanged (false);
    }
    else
        showError ("No se pudo guardar", error);

    if (done) done (ok);
}

void MainComponent::saveAs (std::function<void (bool)> done)
{
    auto start = project.file.existsAsFile() ? project.file
                                             : juce::File (settings.getUserSettings()->getValue ("lastFolder"))
                                                   .getChildFile ("Sin titulo" + projectExtension);
    chooser = std::make_unique<juce::FileChooser> ("Guardar como", start, "*" + projectExtension);
    chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::warnAboutOverwriting,
                          [this, done] (const juce::FileChooser& fc)
                          {
                              auto file = fc.getResult();
                              if (file == juce::File())
                              {
                                  if (done) done (false);
                                  return;
                              }
                              project.file = file.withFileExtension (projectExtension);
                              settings.getUserSettings()->setValue ("lastFolder", file.getParentDirectory().getFullPathName());
                              save (done);
                          });
}

void MainComponent::exportMidiDialog()
{
    auto start = juce::File (settings.getUserSettings()->getValue ("lastFolder"))
                     .getChildFile ((project.file.existsAsFile() ? project.file.getFileNameWithoutExtension() : "cancion") + ".mid");
    chooser = std::make_unique<juce::FileChooser> ("Exportar MIDI", start, "*.mid");
    chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::warnAboutOverwriting,
                          [this] (const juce::FileChooser& fc)
                          {
                              auto file = fc.getResult();
                              if (file == juce::File()) return;
                              juce::String error;
                              if (! io::exportMidi (project.song, file.withFileExtension (".mid"), error))
                                  showError ("No se pudo exportar", error);
                          });
}

void MainComponent::showAudioSettings()
{
    auto* selector = new juce::AudioDeviceSelectorComponent (engine.deviceManager, 0, 0, 2, 2, true, false, true, false);
    selector->setSize (560, 480);

    juce::DialogWindow::LaunchOptions options;
    options.content.setOwned (selector);
    options.dialogTitle = "Audio y MIDI";
    options.dialogBackgroundColour = juce::Colour (0xff3a3a3a);
    options.escapeKeyTriggersCloseButton = true;
    options.useNativeTitleBar = true;
    options.resizable = true;
    options.launchAsync();
}

void MainComponent::showHelp()
{
    auto* text = new juce::TextEditor();
    text->setMultiLine (true);
    text->setReadOnly (true);
    text->setFont (juce::FontOptions (juce::Font::getDefaultMonospacedFontName(), 14.0f, juce::Font::plain));
    text->setText (txt (helpText()));
    text->setSize (720, 640);

    juce::DialogWindow::LaunchOptions options;
    options.content.setOwned (text);
    options.dialogTitle = "Atajos de teclado";
    options.dialogBackgroundColour = juce::Colours::white;
    options.escapeKeyTriggersCloseButton = true;
    options.useNativeTitleBar = true;
    options.resizable = true;
    options.launchAsync();
}

void MainComponent::showError (const juce::String& title, const juce::String& message)
{
    juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, title, message);
}

//==============================================================================
juce::StringArray MainComponent::getMenuBarNames()
{
    return { "Archivo", "Editar", "Pistas", "Instrumentos", "Opciones", "Ayuda" };
}

juce::PopupMenu MainComponent::getMenuForIndex (int index, const juce::String&)
{
    juce::PopupMenu m;
    auto item = [&m] (int id, const char* text, const char* shortcut = "", bool enabled = true, bool ticked = false)
    {
        juce::PopupMenu::Item it (txt (text));
        it.itemID = id;
        it.shortcutKeyDescription = txt (shortcut);
        it.isEnabled = enabled;
        it.isTicked = ticked;
        m.addItem (it);
    };

    switch (index)
    {
        case 0:
            item (cmdNew, "Nuevo", "Ctrl+N");
            item (cmdOpen, "Abrir... (proyecto o MIDI)", "Ctrl+O");
            item (cmdSave, "Guardar", "Ctrl+S");
            item (cmdSaveAs, "Guardar como...", "Ctrl+Mayús+S");
            m.addSeparator();
            item (cmdImportMidi, "Importar MIDI...");
            item (cmdExportMidi, "Exportar MIDI...");
            m.addSeparator();
            item (cmdQuit, "Salir");
            break;
        case 1:
            item (cmdUndo, "Deshacer", "Ctrl+Z", project.canUndo());
            item (cmdRedo, "Rehacer", "Ctrl+Y", project.canRedo());
            m.addSeparator();
            item (cmdCut, "Cortar", "Ctrl+X", ! project.selection.empty());
            item (cmdCopy, "Copiar", "Ctrl+C", ! project.selection.empty());
            item (cmdPaste, "Pegar en el cursor", "Ctrl+V");
            item (cmdDelete, "Borrar", "Supr", ! project.selection.empty());
            m.addSeparator();
            item (cmdSelectAll, "Seleccionar toda la pista", "Ctrl+A");
            break;
        case 2:
            item (cmdAddTrack, "Nueva pista", "Ctrl+T");
            item (cmdRemoveTrack, "Eliminar pista actual...", "", project.song.tracks.size() > 1);
            break;
        case 3:
            item (cmdOpenEditor, "Abrir ventana del instrumento", "Ctrl+I");
            item (cmdScanPlugins, "Buscar plugins (VST3)...");
            break;
        case 4:
            item (cmdAudioSettings, "Audio y MIDI...");
            item (cmdToggleKeyboardMode, "Teclado en modo piano", "F2", true, project.pianoMode);
            item (cmdToggleMixer, "Mostrar mezclador", "", true, showMixer);
            item (cmdTogglePalette, "Paleta flotante", "", true, paletteWindow != nullptr);
            break;
        case 5:
            item (cmdHelp, "Atajos de teclado", "F1");
            item (cmdAbout, "Acerca de ScoreSession");
            break;
        default:
            break;
    }

    return m;
}

void MainComponent::menuItemSelected (int itemId, int)
{
    invoke (itemId);
}

void MainComponent::invoke (int command)
{
    switch (command)
    {
        case cmdNew:        newProject(); break;
        case cmdOpen:
        case cmdImportMidi: openDialog(); break;
        case cmdSave:       save(); break;
        case cmdSaveAs:     saveAs(); break;
        case cmdExportMidi: exportMidiDialog(); break;
        case cmdQuit:       juce::JUCEApplication::getInstance()->systemRequestedQuit(); break;
        case cmdUndo:       project.undo(); break;
        case cmdRedo:       project.redo(); break;
        case cmdCut:        project.cutSelection(); break;
        case cmdCopy:       project.copySelection(); break;
        case cmdPaste:      project.paste(); break;
        case cmdDelete:     project.deleteSelection(); break;
        case cmdSelectAll:  project.selectAllInTrack(); break;
        case cmdAddTrack:   project.addTrack(); break;
        case cmdRemoveTrack:
        {
            auto* t = project.track();
            if (t == nullptr) break;
            auto options = juce::MessageBoxOptions()
                               .withIconType (juce::MessageBoxIconType::WarningIcon)
                               .withTitle ("Eliminar pista")
                               .withMessage (txt ("¿Eliminar la pista \"") + t->name + txt ("\" y todas sus notas?"))
                               .withButton ("Eliminar")
                               .withButton ("Cancelar");
            juce::AlertWindow::showAsync (options, [this] (int r)
            {
                if (r == 1)
                {
                    if (auto* tr = project.track()) closeEditor (tr->id);
                    project.removeCurrentTrack();
                }
            });
            break;
        }
        case cmdOpenEditor: openEditor (project.currentTrack); break;
        case cmdScanPlugins: plugins.showScanner(); break;
        case cmdAudioSettings: showAudioSettings(); break;
        case cmdToggleKeyboardMode: project.pianoMode = ! project.pianoMode; project.notifyChanged (false); break;
        case cmdToggleMixer: showMixer = ! showMixer; resized(); break;
        case cmdTogglePalette: setPaletteFloating (paletteWindow == nullptr); break;
        case cmdHelp: showHelp(); break;
        case cmdAbout:
            juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::InfoIcon, "ScoreSession",
                txt ("Secuenciador MIDI con partitura, inspirado en los clásicos Midisoft\n"
                     "Recording Session y Studio. Versión " JUCE_APPLICATION_VERSION_STRING ".\n\n"
                     "Notación: fuente Bravura (SIL Open Font License).\nAudio y plugins: JUCE."));
            break;
        default: break;
    }
    focusScore();
}

bool MainComponent::keyPressed (const juce::KeyPress& k)
{
    const auto mods = k.getModifiers();
    const int code = k.getKeyCode();

    if (code == juce::KeyPress::F1Key) { invoke (cmdHelp); return true; }
    if (code == juce::KeyPress::F2Key) { invoke (cmdToggleKeyboardMode); return true; }

    if (mods.isCommandDown())
    {
        const auto ch = juce::CharacterFunctions::toLowerCase ((juce::juce_wchar) code);
        switch (ch)
        {
            case 'z': invoke (mods.isShiftDown() ? cmdRedo : cmdUndo); return true;
            case 'y': invoke (cmdRedo); return true;
            case 'x': invoke (cmdCut); return true;
            case 'c': invoke (cmdCopy); return true;
            case 'v': invoke (cmdPaste); return true;
            case 'a': invoke (cmdSelectAll); return true;
            case 'n': invoke (cmdNew); return true;
            case 'o': invoke (cmdOpen); return true;
            case 's': invoke (mods.isShiftDown() ? cmdSaveAs : cmdSave); return true;
            case 't': invoke (cmdAddTrack); return true;
            case 'i': invoke (cmdOpenEditor); return true;
            default: break;
        }
        return false;
    }

    // Si la partitura no tiene el foco, le pasamos la tecla.
    if (! canvas.hasKeyboardFocus (false))
        return canvas.keyPressed (k);
    return false;
}
} // namespace ss
