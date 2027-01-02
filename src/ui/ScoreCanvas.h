// ScoreCanvas.h
#pragma once
#include <optional>
#include <map>
#include <set>
#include "../model/Project.h"
#include "../model/Notation.h"
#include "../model/Percussion.h"
#include "../model/Agogics.h"
#include "MusicFont.h"
#include "Shortcuts.h"
#include "Style.h"
#include "TouchAid.h"
#include <functional>

namespace ss
{
class PianoRoll;

/** Vista de partitura: un pentagrama (o gran pentagrama) por pista, con su nombre encima,
    editable con ratón y teclado, como el "Score View" de Midisoft. */
class ScoreCanvas : public juce::Component
{
    /** El piano roll es la misma música vista de otra manera: usa las reglas de aquí (muescas, teclas pulsadas
        después del clic, copiar con Alt, lo que hace la rueda) tal cual, para que en los dos sitios pase lo mismo. */
    friend class PianoRoll;
public:
    ScoreCanvas (Project& project, const MusicFont& font);
    ~ScoreCanvas() override;

    // Tamaño (Ctrl+rueda sobre la partitura cambia el zoom)
    float sp = 9.0f;            // espacio entre líneas del pentagrama
    int topMargin = 44;
    int grandGap = 62;
    double scoreZoom = 1.0;
    void setScoreZoom (double z);
    std::function<void (double)> onScoreZoomChanged;
    int rowHeight (const Track& t) const noexcept;
    /** Lo que cubre el audio grabado, señalado al pasar el ratón por el candado: esas pistas y por dónde va
        el reflejo (-1: entre pasada y pasada; vacío: nada). */
    std::set<uint32_t> lockSheenTracks;
    float lockSheen = -1.0f;
    juce::Rectangle<int> rowBounds (int trackIndex) const noexcept;
    int rowTop (int trackIndex) const noexcept;
    int totalHeight() const noexcept;
    int trackAtY (int y) const noexcept;

    // Vista horizontal
    double pxPerTick = 0.13;
    double scrollTick = 0.0;
    /** Solo para mirar (la partitura de otro usuario en directo): no se edita nada. */
    bool readOnly = false;
    /** Modo escucha (con readOnly): se navega como siempre (rueda: desplazar y zoom; clic: llevar ahí
        la reproducción), pero nada se cambia. */
    bool listenOnly = false;
    /** Doble clic en un cambio de tempo (♩ = 120): editarlo. */
    std::function<void (int tick)> onTempoMark;
    std::function<void (int tick)> onListenClick;
    /** Pantalla táctil: puntero desplazado o lupa (o nada: el dedo actúa donde toca). */
    TouchAid touchAid;
    /** Móvil: con la ayuda táctil, un dedo que se desliza nada más tocar desplaza la partitura (despacio o quieto, apunta);
        la lupa nunca se sale de lo que se ve; y pellizcar cambia el tamaño de toda la partitura. */
    bool phone = false;
    /** Al apuntar una nota nueva (ratón, puntero o lupa), hacerla sonar cada vez que cambia de altura. */
    bool soundOnAim = false;
    /** Hueco tras la cabecera: cabe la alteración (o el doble sostenido) de la primera nota. */
    float leftPad() const noexcept { return 6.0f + sp * 2.4f; }
    int clefZoneWidth() const noexcept;
    float xForTick (double tick) const noexcept;
    double tickForX (float x) const noexcept;
    double visibleTicks() const noexcept;
    void ensureTickVisible (double tick);
    void zoom (double factor, float anchorX);
    /** A esa escala, con ese punto de la obra debajo de esa x (arrastrar desde la regla). */
    void zoomTo (double pixelsPerTick, double anchorTick, float anchorX);
    /** La rueda, moviendo la partitura en el tiempo (en el sentido elegido en Configuración). */
    void wheelTime (float delta);

    // Conexiones con el resto de la aplicación
    std::function<void (int pitch)> onPreview;
    std::function<void (int pitch, int velocity)> onPreviewVelocity; // oír la nota con su fuerza
    std::function<void (const juce::String&)> onNotice;               // una frase en la barra de estado
    std::function<double()> getPlayhead;      // devuelve < 0 si no se está reproduciendo

    // --- En directo: el puntero de quien compone, para quien mira ---
    /** El puntero en p, en medidas de la partitura (pista, tick, altura en espacios), con el botón
        pulsado o no y la nota bajo el ratón; vacío si p no está sobre ninguna pista. */
    juce::String gestureJson (juce::Point<float> p, bool down) const;
    /** Muestra el puntero de otro (lo que manda gestureJson); var vacío = no mostrarlo. */
    void setRemoteGesture (const juce::var&);
    /** Tick donde está el puntero de otro (< 0 si no se ve), para seguirlo. */
    double remoteGestureTick() const noexcept { return remote.visible ? remote.tick : -1.0; }
    std::function<void()> onTogglePlay;
    std::function<void()> onPaste;           // pegar con la pregunta de si pisa notas (la ventana principal)
    std::function<void()> onViewChanged;      // desplazamiento o zoom
    std::function<void()> onLayoutChanged;    // cambia el alto de alguna pista (p. ej., al escribir letra)
    std::function<void (int trackIndex)> onTrackSettings;
    /** Menú de la pista (clic derecho en su nombre), y sus opciones dentro de otros menús (ids >= 1000). */
    std::function<void (int trackIndex)> onTrackMenu;
    std::function<void (juce::PopupMenu&, int trackIndex)> addTrackMenuItems;
    std::function<void (int result, int trackIndex)> onTrackMenuItem;
    /** Doble clic en el papel vacío, debajo de la última pista: ofrecer una pista nueva. */
    std::function<void()> onEmptyPaperDoubleClick;
    std::function<void (int trackIndex, uint32_t noteId)> onNoteProperties; // doble clic en una nota
    /** Menús de las marcas (claves, dinámicas, pedal, barras); los pone la ventana principal. */
    std::function<void (int trackIndex, int staff, int measure)> onClefMenu;
    std::function<void (int trackIndex, uint32_t markId)> onMarkMenu;
    std::function<void (int barlineMeasure)> onBarlineMenu;
    std::function<void (int trackIndex, uint32_t eventId)> onProgramMenu;
    std::function<void (int measure)> onMeterMenu;     // -1 = el compás del principio
    std::function<void (int trackIndex, int tick)> onFullLyrics; // "Poner letra completa" desde esa nota
    std::function<void()> onKeySignature;
    std::function<juce::String (int trackIndex, int program)> programName;

    /** Al reproducir: vuelve a pintar solo la franja que cambia (el cursor y las notas que suenan). */
    void repaintPlayhead (double tick);

    /** Colores de la partitura (del tema). */
    struct Colours
    {
        juce::Colour line    { 0xff505050 };  // pentagrama, barras, líneas adicionales
        juce::Colour ink     { 0xff000000 };  // notas, claves, armaduras, compases, marcas
        juce::Colour rest    { 0xff202020 };  // silencios
        juce::Colour text    { 0xff000000 };  // nombres de pista, letra
        // Los tres estados de una nota o un símbolo (del tema): seleccionado, bajo el ratón y sonando
        juce::Colour accent  { 0xff0a5fd0 };  // lo seleccionado (y el cursor, la guía y el recuadro)
        juce::Colour hover   { 0xffd81e1e };  // lo que está bajo el ratón (el mío o el de quien miro)
        juce::Colour sounding{ 0xffd3202c };  // la nota que suena
        juce::Colour play    { 0xffd3202c };  // la línea de la reproducción
        juce::Colour warn    { 0xffd3202c };  // lo que no se puede (soltar algo donde no cabe)
        juce::Colour faint   { 0x12000000 };
        juce::Colour cut     { 0x3300a0c0 };
        juce::Colour markEffect { 0xff000000 }, markShown { 0xff8c8c8c }; // dinámicas y reguladores: los que mandan y los que solo representan
        float markEffectWeight = 1.0f, markShownWeight = 1.0f;            // (y su grosor)
    };
    Colours colours;
    /** staff: pentagrama; notes: notas y símbolos; text: textos. */
    void setScoreColours (juce::Colour staff, juce::Colour notes, juce::Colour text);
    /** Los tres estados de una nota o un símbolo, con sus colores del tema: seleccionado, bajo el ratón y sonando. */
    void setStateColours (juce::Colour selected, juce::Colour hover, juce::Colour sounding);

    /** Para imprimir: sin cursor, selección ni resaltados; papel blanco; spacing = espacio entre líneas. */
    void configureForPrint (float spacing);
    bool printing = false;
    bool printLabels = true;   // nombres de pista (en el primer sistema)

    /** Fondo (del tema): color del papel e imagen detrás de la partitura. */
    void setBackground (juce::Colour paper, const juce::Image& image, float opacity, int mode, int alignX = 1, int alignY = 1);

    // --- Letra ---
    /** Empieza a escribir la letra en la pista, en la nota de ese tick (o la siguiente). */
    void startLyrics (int trackIndex, int tick);
    bool isEditingLyrics() const noexcept { return lyricEditor != nullptr; }
    juce::Font lyricFont() const;

    /** Atajos (teclado y rueda) personalizables; si no hay, los de fábrica. */
    const Shortcuts* shortcuts = nullptr;
    /** Atajos personalizables: los resuelve la ventana principal (devuelve true si era uno). */
    std::function<bool (const juce::KeyPress&)> onShortcutKey;
    /** Acciones de edición del teclado (figuras, alteraciones, herramientas...). */
    bool runAction (const juce::String& id);
    /** Lo que hace la rueda sobre una nota o un símbolo, a lo elegido (para los atajos). dir: 1 más, -1 menos. */
    void changeSelected (WheelAction, int dir);
    /** Mover la vista en el tiempo: 1, una pantalla hacia delante. */
    void scrollBy (double screens);
    void editedFromKeyboard (int previewPitch = -1) { afterKeyboardEdit (previewPitch); }
    /** Teclas fijas (letras de las notas, flechas, Inicio/Fin...). */
    bool fixedKeyPressed (const juce::KeyPress&);

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void focusGained (FocusChangeType) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;

    /** Arrastrando cerca de un borde de la partitura, la vista se desplaza sola: cuanto más
        pegado al borde (o más allá), más rápido; al empezar la franja, muy despacio. */
    struct EdgeScroll;
    std::unique_ptr<EdgeScroll> edgeScroll;
    std::optional<juce::MouseEvent> lastDrag;   // el último arrastre, para repetirlo mientras se desplaza
    double lassoAnchorTick = 0.0;
    bool dropToNewTrack = false;
    // Clic en la clave y Alt: la pista entera se arrastra (azul, transparente) para duplicarla
    int trackGrab = -1;                         // pista cuya clave se ha pulsado (botón aún pulsado)
    float trackGrabOffset = 0.0f;
    bool pendingFromHeader = false;             // el clic empezó en la zona de claves (lazo si se arrastra)
    juce::Image trackGhost;
    float trackGhostY = 0.0f;
    void startTrackCopy (float mouseY);
    int trackDropIndex (float mouseY) const;                // arrastrando notas sobre el papel de debajo: pistas nuevas               // el lazo sigue anclado a su compás aunque se desplace la vista
    void dragAt (const juce::MouseEvent&);       // lo que hace mouseDrag
    bool edgeScrollStep (double seconds);        // false si ya no está en ninguna franja
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    /** Pellizcar (pantalla táctil o trackpad): zoom a lo ancho. */
    void mouseMagnify (const juce::MouseEvent&, float scaleFactor) override;
    bool keyPressed (const juce::KeyPress&) override;
    void modifierKeysChanged (const juce::ModifierKeys&) override;
    juce::MouseCursor getMouseCursor() override;

private:
    struct StaffPos
    {
        float bottomY;
        int bottomStep;
        float s;            // espacio entre líneas
        Clef clef;          // la clave de ese tramo
        int offset;         // octava (claves 8va)
        float lineY (int line) const noexcept { return bottomY - (float) line * s; }
        float yForStep (int step) const noexcept { return bottomY - (float) (step - bottomStep) * s * 0.5f; }
        int stepForY (float y) const noexcept { return bottomStep + juce::roundToInt ((bottomY - y) / (s * 0.5f)); }
        /** Las líneas que se ven: las cinco (0 a 4), o solo la de en medio en la percusión de una línea; y hasta
            dónde llegan las barras de compás. */
        bool oneLine() const noexcept { return clef == Clef::PercussionLine; }
        float barTop() const noexcept { return lineY (oneLine() ? 3 : 4); }
        float barBottom() const noexcept { return lineY (oneLine() ? 1 : 0); }
    };

    struct Hit
    {
        int track = -1;
        uint32_t noteId = 0;
    };

    /** measure < 0: la clave en la posición de desplazamiento (la que se ve a la izquierda). */
    StaffPos staffPos (int trackIndex, int staff, int measure = -1) const noexcept;
    int measureOf (double tick) const noexcept { return project.song.measureAt ((int) tick); }
    struct MarkHit { int track = -1; uint32_t markId = 0; };
    MarkHit markAt (juce::Point<float> p) const;
    juce::Rectangle<float> markBounds (int trackIndex, const Mark& m) const;
    float marksBaseline (int trackIndex) const;
    void paintMarks (juce::Graphics&, int trackIndex, int firstTick, int lastTick);
    void paintBarlines (juce::Graphics&, int trackIndex, int firstTick, int lastTick);
    void paintClefChanges (juce::Graphics&, int trackIndex, int firstTick, int lastTick);
    void paintProgramChanges (juce::Graphics&, int trackIndex, int firstTick, int lastTick);
    /** Los cambios de tempo escritos (♩ = 120), encima de la primera pista. */
    void paintTempoMarks (juce::Graphics&, int firstTick, int lastTick);
    juce::Rectangle<float> tempoMarkBounds (int tick, double bpm) const;
    int tempoMarkAt (juce::Point<float> p) const; // el tick del cambio de tempo bajo el puntero, o -1
    void paintMeterChanges (juce::Graphics&, int trackIndex, int firstTick, int lastTick);
    void paintKeySignature (juce::Graphics&, const StaffPos&, float x, float step);
    void paintTimeSig (juce::Graphics&, const StaffPos&, TimeSig ts, float x);
    float timeSigWidth (TimeSig ts) const;
    struct HeaderLayout { float clefX, keyX, keyStep, timeX; };
    HeaderLayout headerLayout() const noexcept;

    /** Qué hay bajo el ratón en la cabecera o en un cambio a mitad de partitura. */
    enum class Part { None, Clef, Key, TimeNum, TimeDen };
    struct PartHit { Part part = Part::None; int track = -1, staff = 0, measure = 0; bool header = false; };
    void applyClef (const PartHit& part, Clef c);
    void applyMeter (const PartHit& part, TimeSig ts);
    PartHit partAt (juce::Point<float> p) const;
    juce::Rectangle<float> programBounds (int trackIndex, const MidiEvent& e) const;
    MarkHit programAt (juce::Point<float> p) const; // markId = id del evento
    int staffAtY (int trackIndex, float y) const noexcept;
    juce::Rectangle<float> labelArea (int trackIndex) const;
    juce::Rectangle<float> labelHitArea (int trackIndex) const;
    Hit noteAt (juce::Point<float> p) const;
    int snapTick (double tick) const noexcept;
    /** La muesca más cercana para una figura (también: un sitio que vale siempre, p. ej. donde ya estaba). */
    int slotNear (double rawTick, int figure, int also = -1) const;
public:
    /** Las muescas de un compás para una figura, desde su principio: los sitios donde se puede poner. Ninguna es más
        pequeña que lo que dura la figura (como en Recording Session y Studio 4), y siempre cabe entera. Con puntillo
        van de dos en dos (puntillo más la mitad que lo completa); en 6/8, 9/8..., se cuentan en cada grupo de tres. */
    std::vector<int> slotsFor (int measure, int figure) const;
    /** La figura que manda en la regla: la elegida o, arrastrando notas, la de la nota agarrada (o su parte, con Mayús). */
    int rulerFigure() const;
    /** La figura escrita (con puntillo o de tresillo) más parecida a una duración. */
    static int figureOf (int ticks);
    /** Lo más fino que se distingue con este zoom (medio pulso, o hasta fusas): por ahí se arrastran los símbolos. */
    int fineStep (int tick) const;
    /** Resolución del arrastre que está en curso (0 si no se arrastra): las notas, por las muescas de su figura;
        más fina con Mayús (1/2), Ctrl+Mayús (1/4), Mayús+Alt (tresillo), Mayús+Alt+Ctrl (tresillo / 2); Alt sola
        = copiar. Solo cuentan las teclas pulsadas después del clic: las de antes eligen qué hace el arrastre. */
    int activeDragGrid = 0;
    bool activeDragCopy = false;   // Alt después del clic: copiar lo arrastrado
    juce::String dragInfo;         // lo que hace el arrastre, si no es mover (p. ej. "Transponer: +2 semitonos")
    std::function<void()> onDragGridChanged;
    static juce::String gridName (int ticks);
    /** Dónde va a quedar lo que se coloca o se arrastra (nota nueva, nota o símbolo arrastrado,
        destino del glissando); -1 si no hay nada. Se marca con una línea fina en la partitura y en la regla. */
    int placementTick() const;
    int guideTick() const noexcept { return lastGuideTick; }
    /** El tick cae en un tiempo (pulso) de su compás. */
    bool isOnBeat (int tick) const;
private:
    int dragGrid (const juce::ModifierKeys& now, int tick) const;
    bool dragCopies (const juce::ModifierKeys& now) const;
    void setDragCopy (bool on);
    void updateGuide();
    struct GuideRefresh;
    int lastGuideTick = -1;
    bool dragCopyActive = false;
    std::map<uint32_t, int> dragOrigTrack;      // pista de cada nota arrastrada al empezar
    Note dragAnchorNote;                       // la nota agarrada, como estaba
    int dragAnchorTrack = -1, dragAnchorOffset = 0, lastDragShift = 0;
    /** Busca una nota en cualquier pista (track: dónde está). */
    Note* findAnyNote (uint32_t id, int* track = nullptr);
    /** La lleva a otra pista (si no está ya) y devuelve dónde ha quedado. */
    Note* moveNoteTo (uint32_t id, int track);
    std::map<uint32_t, uint32_t> dragCopyIds;   // nota original -> su copia, mientras se arrastra una copia
    uint32_t dragMarkOriginalId = 0;
    int snapToGrid (int tick, int grid) const;
    /** Dónde empieza una línea vertical de un punto en ese tick, encajada en los puntos de la pantalla, y su grosor. */
    float crispX (juce::Graphics& g, double tick) const;
public:
    static float crispX (const juce::Component& c, juce::Graphics& g, float x);
private:
    static float crispWidth (juce::Graphics& g);
    /** Imán hacia los tiempos del compás (a pocos píxeles de uno, va a él). */
    int magnet (double rawTick, int snapped) const;
    void updateDragGrid (const juce::ModifierKeys& now);
    uint32_t pendingDeselectId = 0;
    juce::ModifierKeys downMods;
    int dragAnchorStart = 0;
    int dragFigure = 0; // la de la nota agarrada
    int pitchForStaffStep (int trackIndex, int step, int staff = 0, int tick = 0) const noexcept;
    int displayStep (const Track& t, const Note& n) const;
    /** El pentagrama de percusión de una pista (dónde va cada sonido): se calcula al pintar y se guarda. */
    const percussion::Staff& drumStaff (const Track& t) const;
    mutable std::map<uint32_t, std::pair<std::array<int, 4>, percussion::Staff>> drumStaffs;
    int endMeasure() const noexcept;
    int measureAtX (float x) const noexcept;

    void paintTrackLabel (juce::Graphics&, int trackIndex);
    void paintHeaderZone (juce::Graphics&, int trackIndex);
    void paintStaffMusic (juce::Graphics&, int trackIndex, int staff, int firstTick, int lastTick, double playhead, const StaffPos& pos);
    void paintRests (juce::Graphics&, const StaffPos&, const std::vector<const Note*>& notes, int firstTick, int lastTick);
    void paintLedgerLines (juce::Graphics&, const StaffPos&, float x, float width, int step);
    void paintMeasureSelection (juce::Graphics&);
    void paintLyrics (juce::Graphics&, int trackIndex, int firstTick, int lastTick);
    float lyricBand (const Track& t) const;
    float lyricsTop (int trackIndex) const;
    std::vector<int> onsetsOf (int trackIndex) const;
    juce::Rectangle<float> lyricBounds (int trackIndex, const Lyric& l) const;
    int lyricAt (juce::Point<float> p, int& trackIndex) const; // tick, o -1

    class LyricEditor;
    friend class LyricEditor;
    std::unique_ptr<LyricEditor> lyricEditor;
    uint32_t lyricTrackId = 0;
    int lyricTick = -1;
    bool lyricCheckpointed = false;
    void placeLyricEditor();
    void commitLyric (const juce::String& text);
    void lyricStep (int direction, const juce::String& text); // guarda y pasa a la nota siguiente o anterior
    void endLyrics (bool keepText);
    /** Cambia la letra de una pista (con deshacer) y vuelve a dibujar. */
    void editLyrics (int trackIndex, const std::function<void (Track&)>& change);
    /** Corre la letra desde la sílaba que se está escribiendo (con lo escrito guardado). */
    void lyricRipple (int steps, bool deleteCurrent);
    int nearestOnsetSlot (int trackIndex, float x) const;
    void showLyricMenu (int trackIndex, int tick);
    void paintGhost (juce::Graphics&);

    // Rueda del ratón: sobre qué está, qué hace y la etiqueta con el resaltado
    struct WheelHit
    {
        WheelTarget target = WheelTarget::None;
        PartHit part;
        Hit note;
        MarkHit mark;
        juce::Rectangle<float> bounds;
    };
    WheelHit wheelTargetAt (juce::Point<float> p) const;
    juce::Rectangle<float> partBounds (const PartHit& part) const;
    void doWheel (WheelAction a, const WheelHit& hit, int dir, float anchorX, float delta);
    bool swallowClick = false; // el clic era un atajo: ni se arrastra ni se suelta nada
    void paintWheelHint (juce::Graphics&);
    /** Mayús (o la combinación de la fuerza) pulsada sobre la partitura: las notas se ven más o menos
        transparentes según su fuerza. */
    bool showingVelocity() const;
    /** Alt (la combinación de la dinámica o del regulador) sobre una dinámica o un regulador de esa
        pista: sus notas se ven igual que con Mayús, pero con la fuerza con que suenan (la de la nota
        por su dinámica), para ver lo que cambia al pasar de p a f. */
    bool showingDynamicsOf (int trackIndex) const;
    const Shortcuts& keys() const;
    double lastPlayhead = -1.0, lastSoundingFrom = -1.0;
    juce::Colour paperColour { juce::Colours::white };
    juce::Image backgroundImage, scaledBackground;
    juce::Rectangle<int> scaledFor;
    float backgroundOpacity = 0.35f;
    int backgroundMode = 0, backgroundAlignX = 1, backgroundAlignY = 1; // (0 izquierda / arriba, 1 en medio, 2 derecha / abajo)
    style::TextureLook paperTexture;
    /** Lo que se ve de la partitura (en la ventana con desplazamiento vertical): ahí van la imagen y el degradado de la textura. */
    juce::Rectangle<int> viewArea() const;
public:
    void setPaperTexture (const style::TextureLook& t) { if (! (t == paperTexture)) { paperTexture = t; repaint(); } }
    /** El color de la franja de la pista en edición: el papel con el velo de lo elegido o, si la pista tiene color
        propio, con el suyo (como diga el tema). */
    juce::Colour rowColour() const;
    /** Cómo se ve, en la pista en edición, el color propio de la pista (del tema). */
    style::TrackLook trackScoreLook;
private:
    /** Papel + imagen (fija respecto a lo visible) + franja de la pista actual. */
    /** view: lo que se ve (la imagen lo ocupa y la textura se reparte por ello); si no se da, lo que se ve de la
        partitura. El piano roll da el suyo: pinta este mismo fondo en su sitio. */
    void paintBackdrop (juce::Graphics& g, juce::Rectangle<int> area, bool currentRow, const juce::Rectangle<int>* view = nullptr);
    juce::Point<float> hoverPos;
    bool mouseInside = false;
    int liveMods = 0;

    bool handlePianoKey (const juce::KeyPress&);
    void afterKeyboardEdit (int previewPitch);

    Project& project;
    const MusicFont& music;

    enum class Drag { None, Pending, Move, Lasso, Scissors, Mark, Lyric, Gliss, Pan, TrackCopy, Hairpin };
    // Puntero de precisión (pantalla táctil)
    int lastAimPitch = -1;
    bool aimSwipe = false;      // ese dedo desplaza
    juce::uint32 aimStart = 0;
    juce::Point<float> aimStartScreen;
    bool aiming = false, aimHeld = false, aimForwarding = false, lensPainting = false;
    juce::Point<float> aimFinger, aimPoint, aimStillAt;
    juce::uint32 aimStillSince = 0;
    std::unique_ptr<juce::MouseEvent> aimEvent, aimDownEvent;
    struct AimTimer : juce::Timer { ScoreCanvas* owner = nullptr; void timerCallback() override { owner->aimHoldCheck(); } } aimTimer;
    /** phase: 0 pulsar, 1 arrastrar, 2 soltar. true = lo ha tomado el puntero de precisión. */
    bool aimIntercept (const juce::MouseEvent&, int phase);
    void aimForward (juce::Point<float> at, int phase);
    void aimHoldCheck();
    void paintOverChildren (juce::Graphics&) override;
    bool scissorsCopy = false; // Drag::Scissors con la herramienta de copiar
    juce::Point<float> panLast;
    /** Alt+arrastrar desde una nota: glissando hasta otra nota (o hasta una nota nueva donde se suelta). */
    struct GlissDrop { bool ok = false; uint32_t targetId = 0; int tick = 0, pitch = 0; juce::String why; };
    GlissDrop glissDropAt (juce::Point<float> p) const;
    void paintGlissDrag (juce::Graphics&);
    uint32_t glissFromId = 0;
    int glissTrack = -1;
    juce::Point<float> glissPos;
    /** Herramienta de reguladores: se arrastra de donde empieza a donde acaba. El tipo sale de hacia
        dónde: a la derecha o hacia arriba, crescendo; a la izquierda o hacia abajo, diminuendo (lo
        vertical manda cuando se mueve claramente). Mientras se arrastra ya está puesto (se ve y se ve la
        fuerza de las notas); Esc lo quita; un clic sin arrastrar no pone nada. */
    int hairpinTrack = -1, hairpinEnd = -1;
    uint32_t hairpinId = 0;
    juce::Point<float> hairpinPos;
    void hairpinDragTo (juce::Point<float> p);
    void cancelHairpinDrag();
    void endHairpinDrag (bool placed);
    void paintHairpinDrag (juce::Graphics&);
    juce::String hairpinSummary() const;
    int dragLyricTrack = -1, dragLyricTick = -1;
    float dragLyricX = 0.0f;
    uint32_t dragMarkId = 0;
    int dragMarkTrack = -1, dragMarkOrigTick = 0;
    struct MarkOrig { int track; uint32_t id; int tick; };
    std::vector<MarkOrig> dragMarkOrigs;      // marcas seleccionadas que se mueven con el arrastre
    void collectSelectedMarks();
    void shiftSelectedMarks (int dTicks, uint32_t except = 0);
    Drag drag = Drag::None;
    juce::Point<float> downPos;
    int anchorTick = 0, anchorStep = 0, anchorTrack = -1, anchorMeasure = 0;
    bool dragCheckpointed = false;
    int lastDragTicks = 0, lastDragSteps = 0;
    std::vector<std::pair<uint32_t, Note>> dragOriginals;
    std::map<uint32_t, percussion::Staff> dragStaffs; // los pentagramas de percusión al empezar a arrastrar
    std::map<uint32_t, int> dragDrumSteps;            // y el sitio de cada golpe arrastrado
    bool dragDrums = false;
    juce::Rectangle<float> lasso;

    int hoverTrack = -1, hoverStaff = 0, hoverStep = 0, hoverTick = 0;
    uint32_t hoverMark = 0;
    int hoverTempoTick = -1;
    juce::int64 agogicsFor = 0;                 // de qué mapa de tempo son (su huella)
    std::vector<agogics::Mark> agogicMarks;
    /** El «♩≈ N» del tempo tocado es el resultado, no una indicación: con «al pasar el ratón», aparece
        (fundido) sobre la palabra que lleva a él (rit., accel., a tempo...) o sobre su sitio, y se va. */
    int agogicHotTick = -1;                     // el «♩≈» que se está enseñando (su tick)
    std::map<int, float> agogicAlpha;           // cómo de visible está cada uno (0 a 1)
    juce::uint32 agogicFadeLast = 0;
    /** Lo que cambia al pasar el ratón (el «♩≈», la fuerza de las notas de una pista al pasar por una
        dinámica o un regulador) no aparece enseguida: el ratón tiene que quedarse un momento encima
        (pasar deprisa por la partitura no hace parpadear nada), y aparece y se va con un fundido lento. */
    static constexpr int hoverDelayMs = 350;
    static constexpr float fadeInSeconds = 0.45f, fadeOutSeconds = 0.7f;
    int agogicPending = -1;                     // donde está el ratón (aún sin el retraso cumplido)
    juce::uint32 agogicPendingSince = 0;
    int dynamicsPending = -1, dynamicsHot = -1; // la pista de la dinámica o el regulador bajo el ratón
    juce::uint32 dynamicsPendingSince = 0;
    std::map<int, float> dynamicsAlpha;         // cuánto se ve la fuerza en cada pista (0 a 1)
    void hoverTargetsAt (juce::Point<float> p);
    float dynamicsAmount (int trackIndex) const;
    juce::Rectangle<float> agogicWordBounds (const agogics::Mark&) const;
    int agogicTempoAt (juce::Point<float> p) const;
    const agogics::Mark* readTempoMarkAt (juce::Point<float> p) const; // un símbolo del tempo leído (guardado en la obra)
    void agogicFadeStep();
    struct FadeTimer : juce::Timer { ScoreCanvas* owner = nullptr; void timerCallback() override { owner->agogicFadeStep(); } } agogicFade;
    uint32_t hoverNote = 0;                     // nota bajo el ratón: se ve en rojo
    /** Cómo suena cada nota (la fuerza típica de cada pista y sus acentos del compás): se calcula una
        vez por pista en cada pintado (se vacía al empezar). */
    std::map<int, Song::PlayContext> playContexts;
    const Song::PlayContext& playContextOf (int trackIndex);
    /** La fuerza con que suena una nota (con las dinámicas, los reguladores, el acento...). */
    int soundingVelocity (int trackIndex, const Note& n);
    struct Remote
    {
        bool visible = false, down = false;
        int track = -1, tool = -1;
        double tick = 0.0;
        float y = 0.0f;                         // desde arriba de la pista, en espacios
        int hoverStart = -1, hoverPitch = -1;   // nota bajo su ratón
    } remote;
    void paintRemote (juce::Graphics&);

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ScoreCanvas)
};

/** Regla de compases sobre la partitura (como en Midisoft): números de compás y marcas de pulso.
    Un clic coloca el cursor en ese punto. */
class Ruler : public juce::Component
{
public:
    Ruler (Project& project, ScoreCanvas& canvas);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    std::function<double()> getPlayhead;
    std::function<void (int tick)> onSetPlayTick;
    /** El bucle cambió (Ctrl+clic: principio; Alt+clic: final; Ctrl+arrastrar: los dos; Ctrl+doble clic: quitarlo). */
    std::function<void()> onLoopChanged;
    int leftInset = 0; // ancho de lo que haya a la izquierda de la partitura

private:
    Project& project;
    ScoreCanvas& canvas;
    int snappedTick (float x) const;
    bool loopGesture = false, loopDragging = false, swallowClick = false;
    int loopDownTick = 0;
    // Arrastrar sin teclas: zoom (abajo, ampliar; arriba, reducir) y mover (a los lados), como en Nuendo
    bool zoomGesture = false, zoomDragging = false;
    double zoomDownScale = 0.0, zoomDownTick = 0.0;
    void setLoop (int a, int b);
};
} // namespace ss
