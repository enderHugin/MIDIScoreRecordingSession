// ThemeEditor.h
#pragma once
#include <map>
#include "Theme.h"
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
    /** La biblioteca compartida: guardar el tema actual en ella (true) o abrir uno de allí (false). */
    std::function<void (bool save)> onLibrary;
    /** Compartir en el Escaparate (la casilla de cada tema tuyo): cuáles están (nombre -> sha), y
        ponerlo o quitarlo. connected = falso si no hay cuenta. */
    std::function<void (std::function<void (bool connected, std::map<juce::String, juce::String> shared)>)> loadShared;
    std::function<void (const juce::File& themeFile, bool share, const juce::String& sha,
                        std::function<void (bool ok, juce::String newSha, juce::String error)>)> setShared;
    void refreshShared();
    /** La disposición de la ventana: se guarda con cada tema nuevo y se aplica al usar un tema que la tenga. */
    std::function<juce::var()> captureLayout;
    std::function<void (const juce::var&)> applyLayout;
    /** El tema que se guarda: el elegido (no el que se está probando). */
    const Theme& chosenTheme() const { return committed ? *committed : theme; }
    ~ThemeEditor() override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void paintOverChildren (juce::Graphics&) override;
    void paint (juce::Graphics&) override;

private:
    class Swatch;
    class LinkButton;
    struct ZoneRow
    {
        juce::Label label;
        juce::Slider hue, sat, bri, con;
        std::unique_ptr<juce::Button> link;
    };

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

    void fillList();
    void useSelected();
    void saveAs();
    /** Diálogo «Guardar tema» con un nombre propuesto; done (true) si se guardó. */
    void saveDialog (const juce::String& suggested, std::function<void (bool)> done);
    /** Nombre libre basado en el tema de partida: «Bosque 2», «Bosque 3»... */
    juce::String autoName() const;
    void deleteSelected();
    void importTheme();
    void exportTheme();
    void chooseImage();
    /** La imagen de la textura propia; done: si se eligió una. */
    void chooseTextureImage (std::function<void (bool chosen)> done);
    void refreshControls();
    /** edit = true: se ha tocado un parámetro (queda modificado); false: se ha cargado un tema entero. */
    void changed (bool edit = true);
    bool isBuiltIn (int row) const { return row >= 0 && row < (int) Theme::builtIns().size(); }

    Theme& theme;
    juce::File folder, images;
    std::function<void()> onChange, onPreview;
    juce::Array<juce::File> saved;
    std::optional<Theme> committed; // el tema elegido, mientras se prueba otro
    Theme entryTheme;                // el de antes de abrir el editor
    bool modified = false;           // parámetros tocados desde el último tema cargado o guardado

    juce::Label linkHead;
    juce::Label listTitle, zonesTitle, hueHead, satHead, briHead, conHead, backTitle, windowLabel, paperLabel, scoreLabel, staffLabel, notesLabel, textLabel, imageLabel, imageName,
        opacityLabel, modeLabel, hint;
    juce::ListBox list;
    juce::TextButton use, saveAsButton, remove, import, exportButton, chooseImageButton, clearImage, classic, shareButton, fromLibraryButton;
    std::array<ZoneRow, kNumThemeZones> rows;
    // Copiar los ajustes de una zona a otra: clic derecho (copiar / pegar) o arrastrando su nombre
    int zoneAt (juce::Point<int>) const;
    void copyZone (int from, int to);
    void zoneMenu (int zone);
    std::optional<ZoneTint> zoneClipboard;
    int dragZone = -1, dropZone = -1;
    juce::Point<int> dragPos;
    juce::Label paperTextureLabel, paperTextureAmountLabel;
    juce::ComboBox paperTextureBox;
    juce::ToggleButton textureInvert, paperTextureInvert;
    juce::TextButton textureImageButton, paperTextureImageButton;
    juce::Label fileLabel, showcaseLabel, shareHeader;
    bool sharingConnected = false, sharingBusy = false;
    std::map<juce::String, juce::String> sharedThemes; // nombre del tema (sin extensión) -> sha en el Escaparate
    void toggleShared (int row);
    juce::Slider paperTextureAmount;
    std::unique_ptr<Swatch> windowSwatch, paperSwatch, iconSwatch, staffSwatch, notesSwatch, textSwatch, selectionSwatch, activeSwatch;
    juce::Label accentLabel, selectionLabel, activeLabel;
    juce::Label iconsLabel;
    juce::ComboBox iconSet;
    juce::ToggleButton iconLabels;
    juce::Label shapeTitle;
    std::array<juce::Label, 5> shapeLabels;
    std::array<juce::Slider, 5> shapeSliders;
    juce::Label volumeStyleLabel, glossStyleLabel;
    juce::ComboBox volumeStyleBox, glossStyleBox;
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
    juce::ComboBox mode;
    std::unique_ptr<juce::FileChooser> chooser;
    bool updating = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ThemeEditor)
};
} // namespace ss
