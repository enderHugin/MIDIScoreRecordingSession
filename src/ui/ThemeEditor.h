// ThemeEditor.h
#pragma once
#include "Theme.h"

namespace ss
{
/** Ventana de temas: de fábrica y guardados, tinte (tono, saturación, brillo) de cada zona,
    colores de fondo e imagen tras la partitura. Los cambios se ven al momento. */
class ThemeEditor : public juce::Component,
                    private juce::ListBoxModel
{
public:
    ThemeEditor (Theme& theme, juce::File themesFolder, juce::File imagesFolder, std::function<void()> onChange);
    ~ThemeEditor() override;
    void resized() override;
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
    void selectedRowsChanged (int) override;

    void fillList();
    void useSelected();
    void saveAs();
    void deleteSelected();
    void importTheme();
    void exportTheme();
    void chooseImage();
    void refreshControls();
    void changed();
    bool isBuiltIn (int row) const { return row >= 0 && row < (int) Theme::builtIns().size(); }

    Theme& theme;
    juce::File folder, images;
    std::function<void()> onChange;
    juce::Array<juce::File> saved;

    juce::Label linkHead;
    juce::Label listTitle, zonesTitle, hueHead, satHead, briHead, conHead, backTitle, windowLabel, paperLabel, scoreLabel, staffLabel, notesLabel, textLabel, imageLabel, imageName,
        opacityLabel, modeLabel, hint;
    juce::ListBox list;
    juce::TextButton use, saveAsButton, remove, import, exportButton, chooseImageButton, clearImage, classic;
    std::array<ZoneRow, kNumThemeZones> rows;
    std::unique_ptr<Swatch> windowSwatch, paperSwatch, iconSwatch, staffSwatch, notesSwatch, textSwatch;
    juce::Label iconsLabel;
    juce::ComboBox iconSet;
    juce::ToggleButton iconLabels;
    juce::Label shapeTitle;
    std::array<juce::Label, 5> shapeLabels;
    std::array<juce::Slider, 5> shapeSliders;
    juce::Slider opacity;
    juce::ComboBox mode;
    std::unique_ptr<juce::FileChooser> chooser;
    bool updating = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ThemeEditor)
};
} // namespace ss
