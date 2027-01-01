// PianoRoll.h
#pragma once
#include "ScoreCanvas.h"

namespace ss
{
/** Piano roll (editor de teclas), al estilo del de Nuendo: la misma música que la partitura, vista por teclas.
    A la izquierda, el teclado (suena al pulsarlo); cada nota es una barra tan larga como dura; debajo, un carril
    con la fuerza de cada nota. Enseña la pista en la que se está.

    Va en el sitio de la partitura y con su misma regla: una nota está a lo ancho en el mismo punto en los dos
    sitios (el mismo zoom y el mismo desplazamiento, que son los de la partitura). Y con sus mismas normas: las
    herramientas de la paleta, las figuras, las muescas, las teclas pulsadas después del clic (más fino, copiar),
    lo que hace la rueda sobre una nota, los menús, el teclado. Lo propio de aquí: tirar del final de una barra la
    alarga o la acorta, y la fuerza se dibuja en el carril de abajo. */
class PianoRoll : public juce::Component,
                  private juce::ChangeListener,
                  private juce::Timer,
                  private juce::ScrollBar::Listener
{
public:
    PianoRoll (Project&, ScoreCanvas&);
    ~PianoRoll() override;

    // --- Medidas ---
    /** Alto de cada tecla (un semitono), con el tamaño de la partitura. */
    float rowHeight() const noexcept;
    /** Ancho del teclado: el de la zona de claves de la partitura (así la regla vale para los dos). */
    int keysWidth() const noexcept;
    /** Alto del carril de la fuerza, y de lo que queda encima para las notas. */
    int laneHeight() const noexcept;
    int notesHeight() const noexcept { return juce::jmax (0, getHeight() - laneHeight()); }
    float yForPitch (int pitch) const noexcept;      // el borde de arriba de su fila
    int pitchAtY (float y) const noexcept;
    /** La barra de una nota (lo escrito) y hasta dónde suena. */
    juce::Rectangle<float> noteBounds (const Note&) const noexcept;
    float soundingRight (const Track&, const Note&) const noexcept;
    /** La pista que se ve (nullptr si no hay ninguna). */
    const Track* track() const noexcept;
    /** Lleva la vista, a lo alto, a donde están las notas de la pista (sin notas: alrededor del Do central). */
    void showTrackNotes();
    /** Al reproducir: vuelve a pintar solo la franja que cambia. */
    void repaintPlayhead (double tick);

    // --- El ratón, sin el ratón (lo llaman los de abajo, y las pruebas) ---
    void pressAt (juce::Point<float>, juce::ModifierKeys, bool touch = false, juce::Point<int> screen = {});
    void dragTo (juce::Point<float>, juce::ModifierKeys);
    void releaseAt (juce::Point<float>, juce::ModifierKeys);
    void hoverAt (juce::Point<float>, juce::ModifierKeys);
    /** La rueda: true si ha hecho algo. */
    bool wheelAt (juce::Point<float>, juce::ModifierKeys, float deltaX, float deltaY, bool touch = false);

    void paint (juce::Graphics&) override;
    void resized() override;
    void visibilityChanged() override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    void mouseMagnify (const juce::MouseEvent&, float scaleFactor) override;
    bool keyPressed (const juce::KeyPress&) override;
    void modifierKeysChanged (const juce::ModifierKeys&) override;
    juce::MouseCursor getMouseCursor() override;

private:
    enum class Drag { None, Pending, Move, Resize, Lasso, Scissors, Velocity, Keys, Pan, Gliss };
    /** Dónde cae un punto: en el teclado, en las notas, en el carril de la fuerza (o en su cabecera). */
    enum class Zone { Keys, Notes, Lane, LaneHeader };
    Zone zoneAt (juce::Point<float>) const noexcept;

    const Note* noteAt (juce::Point<float>) const;
    /** En el final de una barra (de ahí se tira para alargarla o acortarla). */
    bool onRightEdge (const Note&, juce::Point<float>) const;
    /** La muesca de la figura en la que cae ese tick: la casilla de la rejilla donde se ha pulsado. */
    int slotAt (double rawTick, int figure) const;
    /** Los colores salen todos del tema, de los mismos datos que usa la partitura: el papel (con su textura, su
        imagen y el velo de la pista en edición), el pentagrama (rejilla y rayas), las notas (barras y teclas negras),
        el texto (rótulos), lo elegido, lo que suena y la línea de la reproducción.
        base: el color de las barras de la pista (barColour), que se calcula una vez por pintada. */
    juce::Colour noteColour (const Note&, double playhead, juce::Colour base) const;
    /** Las barras: la tinta de las notas del tema; si la pista tiene color propio, su tono con la saturación y el
        brillo que el tema da a las pistas con color en la partitura (y, si hace falta, hasta distinguirse del papel). */
    juce::Colour barColour (const Track&) const;
    /** El teclado, con el papel y la tinta del tema: las teclas blancas, el más claro de los dos; las negras, el
        más oscuro (así siempre se lee como un piano, también con un papel oscuro y notas claras). */
    juce::Colour keyLight() const;
    juce::Colour keyDark() const;
    int soundingVelocity (const Note&) const;

    void paintLanes (juce::Graphics&, int firstTick, int lastTick);
    void paintNotes (juce::Graphics&, int firstTick, int lastTick, double playhead);
    void paintVelocityLane (juce::Graphics&, int firstTick, int lastTick, double playhead);
    void paintKeyboard (juce::Graphics&, double playhead);
    void paintWheelHint (juce::Graphics&);
    void showMenu (const Note* hit, juce::Point<float> at, juce::Point<int> screen);

    void startMove (const Note& grabbed, juce::Point<float> at);
    void moveTo (juce::Point<float>, juce::ModifierKeys);
    void resizeTo (juce::Point<float>, juce::ModifierKeys);
    void velocityTo (juce::Point<float> from, juce::Point<float> to);
    void endDrag();
    void setScrollY (float y);
    float maxScrollY() const noexcept;
    void updateVScroll();
    int measureAtX (float x) const noexcept;

    void changeListenerCallback (juce::ChangeBroadcaster*) override;
    void timerCallback() override;
    void scrollBarMoved (juce::ScrollBar*, double newRangeStart) override;

    Project& project;
    ScoreCanvas& canvas;
    juce::ScrollBar vScroll { true };

    float scrollY = -1.0f;                 // lo desplazado a lo alto, en puntos (-1: aún sin colocar)
    /** La fila que queda en medio de la vista (en teclas, desde arriba): al cambiar el tamaño de la ventana o el
        de las teclas, sigue en medio. -1: aún sin colocar. */
    float centreRow = -1.0f;
    Drag drag = Drag::None;
    juce::Point<float> downPos, lastPos;
    juce::ModifierKeys lastMods;
    bool swallowClick = false, scissorsCopy = false, velocityCheckpointed = false, resizeCheckpointed = false;
    bool downTouch = false; // lo pulsado es un dedo: arrastrar en un hueco desplaza (un toque sin arrastrar es un clic)
    uint32_t hoverNote = 0, pendingDeselectId = 0;
    int hoverPitch = -1;                   // la fila bajo el ratón (se marca en el teclado)
    int keyDown = -1;                      // la tecla del teclado que se está pulsando
    int anchorPitch = 60, anchorMeasure = 0;
    int lastSemis = 0;
    // El recuadro, anclado a la música (no a la pantalla): si la vista se desplaza, se queda donde empezó
    double lassoTick = 0.0;
    float lassoY = 0.0f;
    juce::Rectangle<float> lasso;
    // Alargar o acortar: cómo eran las elegidas y el final del que se tira
    std::vector<std::pair<uint32_t, int>> resizeOriginals;
    int resizeEnd = 0, resizeDownTick = 0;
    std::set<uint32_t> velocityTouched;
    /** Alt antes del clic y arrastrar desde una nota: glissando hasta otra (o hasta una nueva donde se suelta), con
        las condiciones de la partitura: a una nota posterior, solo hasta la siguiente y a otra altura. */
    struct GlissDrop { bool ok = false; uint32_t targetId = 0; int tick = 0, pitch = 0; juce::String why; };
    GlissDrop glissDropAt (juce::Point<float>) const;
    uint32_t glissFromId = 0;
    int liveMods = 0;
    bool mouseInside = false;
    juce::Point<float> hoverPos;
    uint32_t shownTrackId = 0;             // la pista a la que se llevó la vista la última vez
    int shownSong = -1;                    // ...y de qué obra (Project::songSerial)
    /** Lo elegido ha cambiado de tecla (escrito con el teclado, subido con las flechas): que se vea. */
    void showSelectionIfMoved();
    juce::int64 selectionSeen = 0;

    // Lo que cambia sin que nadie avise (la vista de la partitura, el cursor, la reproducción): se mira cada poco
    struct Seen
    {
        double scrollTick = -1.0, pxPerTick = 0.0, zoom = 0.0, playhead = -2.0;
        int track = -1, cursor = -1, playTick = -1, tool = -1, figure = 0, guide = -2, structure = -1;
        bool measures = false;
    } seen;
    double lastPlayhead = -1.0, lastSoundingFrom = -1.0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PianoRoll)
};
} // namespace ss
