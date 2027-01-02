// TrackWindow.h
#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include "../model/Project.h"
#include "TrackPanels.h"
#include "InstrumentChooser.h"
#include "Style.h"
#include <array>

namespace ss
{
/** Los colores de pista que se ofrecen (en la ventana de la pista y en su menú). */
struct TrackColourChoice { const char* name; juce::uint32 argb; };
const std::vector<TrackColourChoice>& trackColourChoices();

/** Lo de una pista que se cambia en su ventana y no queda hasta Aplicar o Aceptar: se oye y se ve al
    momento, pero Cancelar (o Esc, o la X) lo deja como estaba. No van aquí ni las notas ni la mezcla
    (volumen, pan, reverb, chorus, Mute, Solo, Rec: al momento y sin deshacer), ni, por ahora, el
    instrumento (elegir otro es definitivo) ni la salida. */
struct TrackSettings
{
    enum Section { General = 0, Instrument, Play, Performance, numSections };

    juce::String name;
    Clef clef = Clef::Treble;
    int percussion = 0;
    juce::uint32 colour = 0;
    int colourBlend = 0, colourAmount = 60;
    int channel = 1, program = 0, bank = 0;
    bool gsBankSelect = true;
    juce::StringArray midiInputs;
    int inputOctaves = 0, inputSemitones = 0;
    int metricAccents = -1, referenceVelocity = -1;
    uint32_t dynamicsOf = 0;

    static TrackSettings of (const Track&);
    void applyTo (Track&) const;
    bool sameIn (Section, const TrackSettings&) const;
    bool operator== (const TrackSettings&) const;
    bool operator!= (const TrackSettings& o) const { return ! operator== (o); }
    /** Los de esa sección, de 'from'. */
    void takeSection (Section, const TrackSettings& from);
    /** Lo que cambió de 'before' a 'after', de 'after'; lo demás, como está. */
    void takeChanges (const TrackSettings& before, const TrackSettings& after);
};

/** La ventana de una pista: a la izquierda, sus secciones (General, Instrumento, Tocar y grabar,
    Interpretación) y debajo su tira del mezclador; a la derecha, la sección elegida. Aceptar aplica y
    cierra; Aplicar aplica y sigue; Cancelar, Esc y la X deshacen lo no aplicado (preguntando, o como
    se haya dicho que se haga siempre). Cada Aplicar es un paso de deshacer. */
class TrackWindow : public juce::Component,
                    public style::DialogContent,
                    private juce::ChangeListener,
                    private juce::Timer
{
public:
    using Section = TrackSettings::Section;
    struct Host
    {
        /** Tras cambiar a mano lo de la pista ('before': como estaba): que se oiga y se vea ya. */
        std::function<void (uint32_t trackId, const TrackSettings& before)> changed;
        /** El elegidor de instrumentos de esa pista, para ponerlo dentro de la ventana. */
        std::function<InstrumentChooser::Source (uint32_t trackId)> instruments;
        std::function<juce::StringArray()> inputDevices;
        /** Un teclado: cuánto ha llegado de él (cambia al tocarlo) y si tiene alguna tecla apretada. */
        std::function<std::pair<int, bool> (const juce::String& device)> inputActivity;
        /** Los puertos por los que entra ese mismo teclado (al menos, él). */
        std::function<juce::StringArray (const juce::String& device)> portsOf;
        /** El nombre que le ha puesto el usuario (vacío: ninguno). Es de este equipo, no de la obra. */
        std::function<juce::String (const juce::String& device)> inputAlias;
        std::function<void (const juce::String& device, const juce::String& alias)> setInputAlias;
        std::function<void()> metricSettings;     // «Cuánto...» de los acentos del compás (Reproducir)
        std::function<void()> midiDevices;        // los aparatos MIDI (Configuración)
        std::function<void()> inputSettings;      // la transposición de los teclados y cuantizar al grabar
        /** Las ventanas de la pista que se pueden usar con esta abierta (su sonido, sus FX...). */
        std::function<bool (uint32_t trackId, const juce::Component& topLevel)> isTrackWindow;
        /** Al cerrar con cambios sin aplicar: 0 preguntar, 1 aplicarlos, 2 descartarlos. */
        std::function<int()> closeChoice;
        std::function<void (int)> setCloseChoice;
        /** Los de la tira del mezclador (los que abrirían otra vez esta ventana o tocarían otras pistas, no se usan). */
        TrackActions mixer;
    };

    TrackWindow (Project&, Host, uint32_t trackId, Section first);
    ~TrackWindow() override;

    /** La abre (por encima de todo, hasta cerrarla) por la sección dada. */
    static TrackWindow* show (Project&, Host, int trackIndex, Section first, juce::Component* centreAround);
    void showSection (Section);
    /** La sección Instrumento, con la lista de ese tipo. */
    void showInstrumentKind (TrackActions::InstrumentKind);
    /** Intro o doble clic en la lista de instrumentos: si se abrió para eso y no hay más cambios, se cierra. */
    void instrumentChosen();
    /** Se ha enchufado o desenchufado algo MIDI: sus listas, al día. */
    void devicesChanged();
    /** El selector de color (lo de «Otro color...»). */
    void pickColour();

    void paint (juce::Graphics&) override;
    bool keyPressed (const juce::KeyPress&) override;
    void resized() override;
    bool tryToClose() override;
    bool allowsWindow (const juce::Component& topLevel) override;
    /** Cómo va el SF2 que se prepara en segundo plano (en la página del instrumento). */
    void soundsChanged();

    // Para las secciones
    Track* track();
    /** Un cambio a mano (provisional, hasta Aplicar). */
    void edit (const std::function<void (Track&)>&);
    /** La otra pista que tiene ese teclado («2 - Pista 2»); vacío, ninguna. */
    juce::String trackListeningTo (const juce::StringArray& ports) const;
    /** Algo que queda hecho al momento, con su paso de deshacer (elegir otro instrumento): se hace con
        lo de antes de esta ventana, y lo que ya se había cambiado en ella sigue cambiado. */
    void definitive (const std::function<void()>&);
    Project& project;
    Host host;
    const uint32_t trackId;
    /** Lo que había al abrir (o al aplicar por última vez). */
    TrackSettings base;

    struct Page;
private:
    class NavButton;
    void changeListenerCallback (juce::ChangeBroadcaster*) override;
    void timerCallback() override;
    bool hasChanges();
    void apply();
    void discard();
    void close();
    void askBeforeClosing();
    void updateMarkers();
    void refreshPages();

    std::array<std::unique_ptr<Page>, TrackSettings::numSections> pages;
    juce::OwnedArray<NavButton> nav;
    Section current = Section::General;
    std::unique_ptr<MixerStrip> strip;
    juce::Rectangle<int> navArea, stripFrame, footer;
    juce::TextButton okButton, cancelButton, applyButton;
    // El canal de la pista, abajo junto a Aceptar (es de la sección Instrumento)
    juce::Label channelLabel;
    juce::ComboBox channel;
    void refreshChannel();
    bool closing = false;
    const bool openedToChoose; // se abrió por la sección Instrumento
    bool focusGiven = false;   // el teclado, a la lista de instrumentos la primera vez que se ve
};
} // namespace ss
