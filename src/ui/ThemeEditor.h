// ThemeEditor.h
#pragma once
#include <map>
#include "Theme.h"
#include "Style.h"
#include "Library.h"
#include <set>
#include <optional>

namespace ss
{
/** Ventana de temas: de fábrica y guardados, tinte (tono, saturación, brillo) de cada zona,
    colores de fondo e imagen tras la partitura. Los cambios se ven al momento. */
class ThemeEditor : public juce::Component,
                    private juce::ListBoxModel
{
public:
    /** onChange: aplicar y guardar; onPreview: solo aplicar (un clic en la lista prueba un tema). */
    ThemeEditor (Theme& theme, juce::File themesFolder, juce::File imagesFolder, std::function<void()> onChange,
                 std::function<void()> onPreview = {});
    /** Al cerrar sin elegir el tema que se estaba probando: vuelve el de antes. */
    void revertPreview();
    /** Cerrar la ventana: si se cambió algo, ofrece guardarlo como tema nuevo o descartarlo
        (vuelve el tema de antes de abrir el editor). close() se llama si de verdad se cierra. */
    void requestClose (std::function<void()> close);
    /** Cerrar la ventana sin preguntar (tras «Usar»). */
    std::function<void()> onClose;
    /** El tema por defecto (al empezar de cero o importar un MIDI): «tuyo:nombre», «fabrica:nombre» o vacío. */
    std::function<juce::String()> defaultThemeKey;
    std::function<void (const juce::String&)> setDefaultThemeKey;
    juce::String keyForRow (int row) const;
    /** La biblioteca compartida: guardar el tema actual en ella (true) o abrir uno de allí (false). */
    std::function<void (bool save)> onLibrary;
    /** Compartir en el Escaparate (la casilla de cada tema tuyo): cuáles están (nombre -> sha), y
        ponerlo o quitarlo. connected = falso si no hay cuenta. */
    std::function<void (std::function<void (bool connected, std::map<juce::String, juce::String> shared)>)> loadShared;
    /** Trae a este aparato un tema tuyo compartido (desde otro aparato) que aquí no está: "sha|ruta" -> dest. */
    std::function<void (const juce::String& shaAndPath, const juce::File& dest, std::function<void (bool ok)>)> fetchShared;
    std::function<void (const juce::File& themeFile, bool share, const juce::String& sha,
                        std::function<void (bool ok, juce::String newSha, juce::String error)>)> setShared;
    void refreshShared();
    /** El tamaño de cada zona (se guarda con el tema): "barra", "mezclador", "paleta", "partitura". */
    std::function<double (const juce::String& key)> getZoom;
    std::function<void (const juce::String& key, double zoom)> setZoom;
    void refreshZooms();
    /** El tamaño de una zona cambió desde fuera (Ctrl+rueda): se ve aquí y cuenta como cambio. */
    void zoomChangedOutside() { refreshZooms(); modified = true; showKeepState(); }
    /** La foto de un usuario (para los temas que vienen de otros). */
    std::function<void (const juce::String& login, std::function<void (juce::Image)>)> loadAvatar;
    /** Los temas de otros que tienes (de dónde vienen): si hay versión nueva (nombre -> archivo del
        Escaparate) y cuáles ya no tienen dueño. */
    struct Origin { juce::String name, owner, path, sha, skipped; };
    std::function<void (std::vector<Origin>, std::function<void (std::map<juce::String, library::Entry> updates, std::set<juce::String> orphans)>)> checkOrigins;
    std::function<void (const library::Entry&, std::function<void (bool ok, juce::File)>)> fetchEntry;
    /** Un tema tuyo expuesto que quitas de tu lista: deja de ser tuyo y pasa al limbo. */
    std::function<void (const juce::String& shaAndPath, std::function<void (bool ok, juce::String error)>)> moveToLimbo;
    /** Un tema tuyo expuesto que renombras: también en el Escaparate. */
    std::function<void (const juce::String& shaAndPath, const juce::String& newName, std::function<void (bool ok, juce::String newShaAndPath)>)> renameShared;
    /** La disposición de la ventana: se guarda con cada tema nuevo y se aplica al usar un tema que la tenga. */
    std::function<juce::var()> captureLayout;
    /** Los de fábrica: si esta cuenta los puede cambiar, y cambiarlos (para todo el mundo). */
    std::function<bool()> canEditFactory;
    std::function<void (std::function<void (std::vector<Theme>&)> change, juce::String message, std::function<void (bool ok, juce::String error)>)> editFactory;
    /** Los de fábrica han cambiado: la lista de nuevo, con lo elegido en su sitio. */
    void factoryChanged();
    std::function<void (const juce::var&)> applyLayout;
    /** El tema que se guarda: el elegido (no el que se está probando). */
    const Theme& chosenTheme() const { return committed ? *committed : theme; }
    ~ThemeEditor() override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void paintTabPage (juce::Graphics&);
    void paintOverChildren (juce::Graphics&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void paint (juce::Graphics&) override;

private:
    class Swatch;
    class TextureExtras;
    std::unique_ptr<TextureExtras> shapeExtras, paperExtras; // zoom y degradado de cada textura (piezas y papel)
    class LinkButton;
    struct ZoneRow
    {
        juce::Label label;
        juce::Slider hue, sat, bri, con;
        std::unique_ptr<juce::Button> link;
        juce::Slider zoom;          // el tamaño de la zona (%), si tiene (paletas, mezclador, botones)
        juce::String zoomKey;
        int weightIndex = -1;       // las dinámicas: en esa columna, su grosor (0 con efecto, 1 solo leídas)
    };
    juce::Label zoomHead, scoreZoomLabel;
    juce::Slider scoreZoom;

    // Lista de temas
    int getNumRows() override;
    void paintListBoxItem (int row, juce::Graphics&, int width, int height, bool selected) override;
    void listBoxItemDoubleClicked (int row, const juce::MouseEvent&) override;
    void listBoxItemClicked (int row, const juce::MouseEvent&) override;
    bool loadRow (int row, Theme& out);
    void previewRow (int row);
    void selectQuietly (int row);
    int previewedRow = -1;
    bool quietSelection = false, asking = false;
    void selectedRowsChanged (int) override;
    void deleteKeyPressed (int) override { deleteSelected(); } // Supr (o Retroceso), como el botón «Eliminar»

    void fillList();
    void useSelected();
    void saveAs();
    void saveAsFactory();
    /** Diálogo «Guardar tema» con un nombre propuesto; done (true) si se guardó. */
    bool ownsFactory() const { return canEditFactory && canEditFactory(); }
    void changeFactory (std::function<void (std::vector<Theme>&)> change, const juce::String& message, const juce::String& selectAfter);
    void updateFactory();
    void renameFactory (const juce::String& name);
    void addToFactory (int row);
    void updateListButtons();
    void saveDialog (const juce::String& suggested, std::function<void (bool)> done);
    /** Nombre libre basado en el tema de partida: «Bosque 2», «Bosque 3»... */
    juce::String autoName() const;
    void deleteSelected();
    void importTheme();
    void exportTheme();
    void chooseImage();
    void chooseOwnImage();
    /** La imagen de la textura propia; done: si se eligió una. */
    void chooseTextureImage (std::function<void (bool chosen)> done);
    void refreshControls (bool redraw = true); // redraw: la ventana entera; si no, solo lo que cambia
    /** edit = true: se ha tocado un parámetro (queda modificado); false: se ha cargado un tema entero. */
    void changed (bool edit = true);
    // La lista, por grupos plegables: los tuyos, los de otros, los de fábrica (plegados: se recuerda)
    struct ListItem { int group = 0; int header = -1; int builtIn = -1; int savedIndex = -1; };
    std::vector<ListItem> items;
    std::set<int> folded;
    bool foldedLoaded = false;
    void buildItems();
    void toggleGroup (int group);
    int savedIndexOf (int row) const { return row >= 0 && row < (int) items.size() ? items[(size_t) row].savedIndex : -1; }
    int builtInIndexOf (int row) const { return row >= 0 && row < (int) items.size() ? items[(size_t) row].builtIn : -1; }
    bool isHeader (int row) const { return row >= 0 && row < (int) items.size() && items[(size_t) row].header >= 0; }
    bool isBuiltIn (int row) const { return builtInIndexOf (row) >= 0; }
    int rowOfSaved (int i);      // (despliega su grupo si hace falta)
    int rowOfBuiltIn (int i);

    Theme& theme;
    juce::File folder, images;
    std::function<void()> onChange, onPreview;
    juce::Array<juce::File> saved;
    std::optional<Theme> committed; // el tema elegido, mientras se prueba otro
    Theme entryTheme;                // el de antes de abrir el editor
    bool modified = false;           // parámetros tocados desde el último tema cargado o guardado

    juce::Label linkHead;
    juce::Label listTitle, zonesTitle, hueHead, satHead, briHead, conHead, backTitle, windowLabel, paperLabel, scoreLabel, staffLabel, notesLabel, textLabel, imageLabel, imageName,
        opacityLabel, modeLabel, alignLabel, hint;
    juce::ListBox list;
    juce::TextButton use, saveAsButton, updateButton, remove, import, exportButton, chooseImageButton, clearImage, classic, shareButton;
    style::SocialButton fromLibraryButton;
    void updateSelected();
    std::array<ZoneRow, kNumThemeZones> rows;
    // El brillo del candado, de muestra: recorre su fila al pasar el ratón por ella y al tocar sus mandos
    juce::Rectangle<int> glowRow() const;
    void showGlow (const juce::MouseEvent*);
    std::unique_ptr<juce::VBlankAttachment> glowFrames;
    juce::uint32 glowSince = 0, glowUntil = 0;
    float glowProgress = -1.0f;
    // Copiar los ajustes de una zona a otra: clic derecho (copiar / pegar) o arrastrando su nombre
    int zoneAt (juce::Point<int>) const;
    void copyZone (int from, int to);
    void zoneMenu (int zone);
    std::optional<ZoneTint> zoneClipboard;
    int dragZone = -1, dropZone = -1;
    juce::Point<int> dragPos;
    juce::Label paperTextureAmountLabel;
    /** Qué textura propia se edita (papel, fondo de la ventana o menú: Theme::Surface). */
    juce::ComboBox surfaceBox;
    int surfaceEditing = 0;
    style::TextureLook& editedSurface() { return theme.surfaces[(size_t) surfaceEditing]; }
    static void fillTextureList (juce::ComboBox&);
    juce::ComboBox paperTextureBox;
    juce::ToggleButton textureInvert, paperTextureInvert, ledInvert;
    juce::Label ledLabel;
    juce::Slider ledHue;
    juce::TextButton textureImageButton, paperTextureImageButton;
    juce::Label fileLabel, showcaseLabel, shareHeader;
    bool sharingConnected = false, sharingBusy = false;
    std::map<juce::String, juce::String> sharedThemes; // nombre del tema (sin extensión) -> sha en el Escaparate
    void toggleShared (int row);
    std::map<juce::String, Origin> origins;              // nombre -> de dónde viene (los de otros)
    std::map<juce::String, library::Entry> updates;      // nombre -> su versión nueva
    std::set<juce::String> orphans;                      // nombre -> su autor lo quitó (sin dueño)
    std::map<juce::String, juce::Image> avatars;         // usuario -> su foto (vacía mientras llega)
    void tryUpdate (int row);
    void publishVersion (const juce::String& name);
    // Renombrar: clic en el tema ya elegido (sin doble clic) abre el nombre para escribir
    std::unique_ptr<juce::TextEditor> renamer;
    int renameToken = 0;
    juce::uint32 selectionChangedAt = 0;
    void startRename (int row);
    void finishRename (bool commit);
    juce::Slider paperTextureAmount;
    std::unique_ptr<Swatch> windowSwatch, paperSwatch, iconSwatch, staffSwatch, notesSwatch, textSwatch, selectionSwatch, activeSwatch,
                            selectedSwatch, hoverSwatch, soundingSwatch, playheadSwatch, // (los tres estados de una nota, y la línea)
                            glossSwatch, edgeSwatch; // el color del brillo y el del contorno (cada uno por su lado)
    juce::Label stateLabel, selectedLabel, hoverLabel, soundingLabel; // una nota o un símbolo: seleccionado, bajo el ratón, sonando
    juce::Label playingLabel, playheadLabel;
    juce::Label accentLabel, selectionLabel, activeLabel;
    juce::Label iconsLabel;
    juce::ComboBox iconSet;
    juce::ToggleButton iconLabels;
    juce::Label shapeTitle;
    std::array<juce::Label, 5> shapeLabels;
    std::array<juce::Slider, 5> shapeSliders;
    juce::Label volumeStyleLabel, glossStyleLabel, edgeStyleLabel;
    juce::ComboBox volumeStyleBox, glossStyleBox, edgeStyleBox;
    // Punto de luz (solo con ese tipo de brillo): tamaño, anclaje y desplazamiento
    juce::Label spotSizeLabel, spotAnchorLabel, spotXLabel, spotYLabel;
    // Líneas del bisel y textura
    juce::Label bevelWidthLabel, bevelOpacityLabel, bevelFadeLabel, textureLabel, textureAmountLabel;
    juce::Slider bevelWidth, bevelOpacity, bevelFade, textureAmount;
    juce::ComboBox textureBox;
    juce::Slider spotSize, spotX, spotY;
    juce::ComboBox spotAnchor;
    void showSpotControls();
    juce::Rectangle<int> pageArea, trackPreview;
    void paintTrackPreview (juce::Graphics&);
    // Pistas con color propio: saturación, brillo y contraste en el mezclador y en la partitura
    juce::Label trackTitle, trackSatHead, trackBriHead, trackConHead;
    juce::ToggleButton reliefToggle;
    // Pestañas: Zonas, Relieve y forma, Partitura y fondo, Pistas con color
    class Tabs;
    std::unique_ptr<Tabs> tabs;
    int page = 0;
    std::array<std::vector<juce::Component*>, 4> pages;
    void showPage (int p);
    struct TrackRow { juce::Label label, hueNote; juce::Slider sat, bri, con; };
    std::array<TrackRow, 2> trackRows;
    // Mezclador: conservar el brillo y el contraste del tema (y no dejar moverlos)
    juce::ToggleButton keepBri, keepCon;
    void showKeepState();
    juce::Slider opacity;
    juce::ComboBox mode, alignX, alignY;
    std::unique_ptr<juce::FileChooser> chooser;
    bool updating = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ThemeEditor)
};
} // namespace ss
