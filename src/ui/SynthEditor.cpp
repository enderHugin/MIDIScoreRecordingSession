// SynthEditor.cpp
#include "SynthEditor.h"
#include "../audio/FactoryHooks.h"
#include "Style.h"
#include "../model/GeneralMidi.h"
#include "../audio/GmMap.h"

namespace ss
{
namespace
{
const juce::Colour faceColour { 0xffd4d0c8 }, screen { 0xff10241a }, trace { 0xff3dff6a };
// Nombres en inglés, los de siempre en los sintetizadores (las explicaciones, en las ayudas)
const char* groupNames[] = { "Tone", "FM", "Envelope", "Output", "Vibrato & Pitch", "Filter", "Noise & Space" };

struct KnobDef { const char* name; const char* tip; float SynthPatch::* member; double lo, hi, step, skewMid; const char* suffix; int group; };
const KnobDef defs[] = {
    { "Brightness", "Cuánto suenan los armónicos agudos (0 = onda senoidal pura)", &SynthPatch::brightness, 0, 1, 0.01, 0, "", 0 },
    { "Hollow", "Quita los armónicos pares: sonido hueco, como un clarinete", &SynthPatch::hollow, 0, 1, 0.01, 0, "", 0 },
    { "Detune", "Una segunda onda un poco desafinada (en cents): sonido más ancho", &SynthPatch::detune, 0, 25, 0.1, 0, " ct", 0 },
    { "Ratio", "Frecuencia del modulador respecto a la nota (1 = igual; 3,5 = campana)", &SynthPatch::fmRatio, 0.5, 8, 0.5, 0, "", 1 },
    { "Depth", "Cuánta FM: 0 = nada; más = sonido metálico", &SynthPatch::fmDepth, 0, 10, 0.05, 0, "", 1 },
    { "FM Decay", "Segundos que tarda la FM en apagarse (0 = no se apaga)", &SynthPatch::fmDecay, 0, 5, 0.01, 0.6, " s", 1 },
    { "Attack", "Tiempo hasta el volumen máximo", &SynthPatch::attack, 0.001, 3, 0.001, 0.15, " s", 2 },
    { "Decay", "Tiempo que tarda en bajar hasta el sostenido", &SynthPatch::decay, 0.02, 8, 0.01, 1.2, " s", 2 },
    { "Sustain", "Nivel mientras la tecla sigue pulsada (0 = se apaga sola, como un piano)", &SynthPatch::sustain, 0, 1, 0.01, 0, "", 2 },
    { "Release", "Tiempo que suena al soltar la tecla", &SynthPatch::release, 0.01, 5, 0.01, 0.4, " s", 2 },
    { "Key Track", "Las notas agudas caen antes, como en un piano", &SynthPatch::keyTrack, 0, 1, 0.01, 0, "", 2 },
    { "Volume", "", &SynthPatch::volume, 0, 1, 0.01, 0, "", 3 },
    { "Velocity", "Cuánto cambia el volumen con la fuerza de la nota (0 = siempre igual)", &SynthPatch::velocity, 0, 1, 0.01, 0, "", 3 },
    { "Vibrato", "Cuánto sube y baja la afinación (en cents): cuerdas, vientos, voz", &SynthPatch::vibDepth, 0, 60, 0.5, 0, " ct", 4 },
    { "Vib Rate", "Veces por segundo que oscila el vibrato", &SynthPatch::vibRate, 2, 9, 0.1, 0, " Hz", 4 },
    { "Vib Delay", "Segundos hasta que entra el vibrato (entra poco a poco)", &SynthPatch::vibDelay, 0, 2, 0.01, 0, " s", 4 },
    { "Scoop", "La nota empieza un poco baja y sube (en cents): metales, voz", &SynthPatch::scoop, 0, 100, 1, 0, " ct", 4 },
    { "Cutoff", "Armónicos que deja pasar (0 = sin filtro; poco = apagado, mucho = brillante)", &SynthPatch::cutoff, 0, 40, 0.1, 8, "", 5 },
    { "Filter Env", "Armónicos de más al empezar la nota, que luego se van (cuerda pulsada, metales)", &SynthPatch::filterEnv, 0, 40, 0.1, 8, "", 5 },
    { "Filter Decay", "Segundos que tarda en cerrarse el filtro", &SynthPatch::filterDecay, 0.01, 4, 0.01, 0.4, " s", 5 },
    { "Vel > Cutoff", "Cuánto abre el filtro tocar fuerte", &SynthPatch::filterVel, 0, 1, 0.01, 0, "", 5 },
    { "Noise", "Soplo, arco, púa o macillo: ruido filtrado junto a la nota", &SynthPatch::noise, 0, 1, 0.01, 0, "", 6 },
    { "Noise Decay", "Segundos que dura el ruido (0 = mientras suena la nota, como un soplo)", &SynthPatch::noiseDecay, 0, 2, 0.005, 0.1, " s", 6 },
    { "Punch", "Golpe inicial que cae deprisa (piano, guitarra)", &SynthPatch::punch, 0, 1, 0.01, 0, "", 6 },
    { "Stereo", "Abre el sonido: graves a un lado, agudos al otro", &SynthPatch::stereo, 0, 1, 0.01, 0, "", 6 },
};
} // namespace

SynthEditor::SynthEditor (BasicSynth& s) : juce::AudioProcessorEditor (s), synth (s), patch (s.getPatch())
{
    sounds.onChange = [this]
    {
        if (updating) return;
        if (sounds.getSelectedId() == 1000)
        {
            patch = SynthPatch::generalMidiPatch();
            pushToSynth();
            refreshKnobs();
            synth.auditionNote (60);
            return;
        }
        if (sounds.getSelectedId() >= 2000 && sounds.getSelectedId() < 2128)
        {
            // Uno de los 128 instrumentos General MIDI, como sonido fijo (para retocarlo y guardarlo)
            const int prog = sounds.getSelectedId() - 2000;
            patch = gmmap::patchFor (prog);
            pushToSynth();
            refreshKnobs();
            synth.auditionNote (60);
            return;
        }
        chooseSound (sounds.getSelectedId() - 1);
    };
    sounds.setTooltip (txt ("Sonidos de fábrica y los que guardes"));
    addAndMakeVisible (sounds);
    auto button = [this] (juce::TextButton& b, const juce::String& text, std::function<void()> fn, const juce::String& tip)
    {
        b.setButtonText (text);
        b.onClick = std::move (fn);
        b.setTooltip (tip);
        addAndMakeVisible (b);
    };
    button (saveAsButton, factory::mine() ? txt ("Guardar como... ▾") : txt ("Guardar como..."), [this]
    {
        if (! factory::mine()) { saveAs(); return; }
        juce::PopupMenu m; // el dueño de los de fábrica: en los suyos o en los de todos
        m.addItem (1, txt ("En tus sonidos..."));
        m.addSectionHeader (txt ("De fábrica, para todos"));
        m.addItem (2, txt ("Entre los sonidos FM de fábrica..."), ! patch.generalMidi);
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (saveAsButton), [safe = juce::Component::SafePointer<SynthEditor> (this)] (int r)
        {
            if (safe == nullptr) return;
            if (r == 1)      safe->saveAs();
            else if (r == 2) factory::hooks().saveFm (safe->patch);
        });
    }, txt ("Guardar este sonido con un nombre"));
    button (remove, "Eliminar", [this] { deleteSound(); }, txt ("Eliminar el sonido guardado elegido"));
    button (import, txt ("Importar..."), [this] { importSound(); }, txt ("Añadir un sonido desde un archivo .json"));
    button (exportButton, txt ("Exportar..."), [this] { exportSound(); }, txt ("Guardar este sonido en un archivo .json"));
    button (test, "Probar", [this] { synth.auditionNote (60); }, txt ("Toca un Do central"));
    button (gmMap, txt ("Mapa GM ▼"), [this]
    {
        if (auto& f = BasicSynth::onGmMapMenu()) f (synth, &gmMap, patch);
    }, txt ("El mapa General MIDI: usar este sonido para un instrumento GM, exportar o importar el mapa completo, SoundFont (.sf2)"));
    button (other, txt ("Otros instrumentos..."), [this]
    {
        if (auto& f = BasicSynth::onChooseOtherInstrument()) f (synth);
    }, txt ("Plugins y los 128 instrumentos General MIDI"));

    for (auto& d : defs)
    {
        auto* k = knobs.add (new Knob());
        k->member = d.member;
        k->slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        k->slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 66, 18);
        k->slider.setRange (d.lo, d.hi, d.step);
        if (d.skewMid > 0)
            k->slider.setSkewFactorFromMidPoint (d.skewMid);
        k->slider.setTextValueSuffix (d.suffix);
        k->slider.setTooltip (txt (d.tip));
        k->slider.setColour (juce::Slider::textBoxTextColourId, juce::Colours::black);
        k->slider.setColour (juce::Slider::textBoxBackgroundColourId, juce::Colours::white);
        k->slider.setColour (juce::Slider::rotarySliderFillColourId, style::markColour());
        k->slider.onValueChange = [this, k]
        {
            if (updating) return;
            if (patch.generalMidi)
            {
                // Retocar un sonido General MIDI lo convierte en un sonido propio (parte del de la pista)
                const int prog = synth.getGmProgram();
                patch = gmmap::patchFor (prog);
                patch.name = "GM " + juce::String (prog + 1) + ": " + gmInstrumentName (prog);
            }
            patch.*(k->member) = (float) k->slider.getValue();
            pushToSynth();
            fillSounds();
        };
        k->label.setText (txt (d.name), juce::dontSendNotification);
        k->label.setJustificationType (juce::Justification::centred);
        k->label.setFont (juce::FontOptions (13.0f, juce::Font::bold));
        k->label.setColour (juce::Label::textColourId, juce::Colours::black); // si no se lee sobre el tema, sale en blanco
        addAndMakeVisible (k->slider);
        addAndMakeVisible (k->label);
    }
    fillSounds();
    refreshKnobs();
    factory::changes().addChangeListener (this);
    setSize (960, 496);

    // Espacio = reproducir / parar también con esta ventana delante: los mandos no se quedan el
    // foco del teclado (un botón con el foco se pulsaría con Espacio); los cuadros de texto, sí
    std::function<void (juce::Component&)> noFocus = [&noFocus] (juce::Component& c)
    {
        for (auto* child : c.getChildren())
        {
            if (dynamic_cast<juce::TextEditor*> (child) == nullptr)
                child->setWantsKeyboardFocus (false);
            noFocus (*child);
        }
    };
    noFocus (*this);
    setWantsKeyboardFocus (true);
}

SynthEditor::~SynthEditor() { factory::changes().removeChangeListener (this); }

void SynthEditor::fillSounds()
{
    const juce::ScopedValueSetter<bool> svs (updating, true);
    saved = BasicSynth::soundsFolder().findChildFiles (juce::File::findFiles, false, "*.json");
    saved.sort();
    sounds.clear (juce::dontSendNotification);
    int id = 1;
    sounds.addItem (SynthPatch::generalMidiPatch().name, 1000); // los 128 instrumentos, según la pista
    {
        // El mapa General MIDI completo, por familias (cada uno, como un sonido más)
        static const char* families[] = { "Pianos", "Percusi\xc3\xb3n afinada", "\xc3\x93rganos", "Guitarras", "Bajos", "Cuerdas",
                                          "Conjuntos y coros", "Metales", "Leng\xc3\xbc" "etas", "Flautas", "Sintes solistas",
                                          "Sintes de fondo", "Efectos de sinte", "\xc3\x89tnicos", "Percusi\xc3\xb3n", "Efectos" };
        juce::PopupMenu gm;
        for (int f = 0; f < 16; ++f)
        {
            juce::PopupMenu fam;
            for (int k = 0; k < 8; ++k)
                fam.addItem (2000 + f * 8 + k, juce::String (f * 8 + k + 1) + ": " + gmInstrumentName (f * 8 + k));
            gm.addSubMenu (txt (families[f]), fam);
        }
        sounds.getRootMenu()->addSubMenu (txt ("General MIDI: un instrumento"), gm);
    }
    sounds.addSeparator();
    for (auto& p : SynthPatch::builtIns())
        sounds.addItem (p.name, id++);
    if (! saved.isEmpty())
        sounds.addSeparator();
    for (auto& f : saved)
        sounds.addItem (f.getFileNameWithoutExtension(), id++);
    sounds.setText (patch.name.isNotEmpty() ? patch.name : txt ("(sin nombre)"), juce::dontSendNotification);
    for (int i = 0; i < sounds.getNumItems(); ++i)
        if (sounds.getItemText (i) == patch.name)
            sounds.setSelectedItemIndex (i, juce::dontSendNotification);
}

void SynthEditor::chooseSound (int index)
{
    const int builtIn = (int) SynthPatch::builtIns().size();
    if (index < 0)
        return;
    if (index < builtIn)
        patch = SynthPatch::builtIns()[(size_t) index];
    else if (index - builtIn < saved.size())
    {
        SynthPatch p;
        if (! SynthPatch::loadFrom (saved[index - builtIn], p))
            return;
        patch = p;
    }
    pushToSynth();
    refreshKnobs();
    synth.auditionNote (60);
}

void SynthEditor::pushToSynth()
{
    synth.setPatch (patch);
    if (auto& f = BasicSynth::onPatchEdited()) f (synth); // la obra queda con cambios
    repaint (waveArea);
    repaint (envArea);
}

void SynthEditor::refreshKnobs()
{
    const juce::ScopedValueSetter<bool> svs (updating, true);
    for (auto* k : knobs)
        k->slider.setValue (patch.*(k->member), juce::dontSendNotification);
    remove.setEnabled (sounds.getSelectedId() > (int) SynthPatch::builtIns().size() && sounds.getSelectedId() != 1000);
    repaint();
}

void SynthEditor::paint (juce::Graphics& g)
{
    style::fillSurface (g, style::windowFace(), getLocalBounds());
    // Recuadros de cada grupo
    g.setFont (juce::FontOptions (13.0f, juce::Font::bold));
    for (int i = 0; i < (int) groups.size(); ++i)
    {
        const auto r = groups[(size_t) i].toFloat();
        // Con el color y el redondeo del tema (un poco más claro que el fondo de la ventana)
        const auto panelColour = style::windowFace().brighter (0.10f);
        const float radius = style::rounded (6.0f);
        g.setColour (panelColour);
        g.fillRoundedRectangle (r, radius);
        g.setColour (panelColour.darker (0.35f));
        g.drawRoundedRectangle (r, radius, 1.0f);
        g.setColour (style::readable (juce::Colours::black, panelColour));
        g.drawText (txt (groupNames[i]), groups[(size_t) i].withHeight (22).withTrimmedLeft (10), juce::Justification::centredLeft);
    }

    // Un ciclo de la onda (con la FM del principio de la nota)
    auto drawScreen = [&g] (juce::Rectangle<int> area)
    {
        g.setColour (screen);
        g.fillRoundedRectangle (area.toFloat(), 5.0f);
    };
    drawScreen (waveArea);
    {
        const auto table = patch.buildTable (512);
        juce::Path wave;
        const auto r = waveArea.toFloat().reduced (8.0f, 10.0f);
        for (int i = 0; i <= 256; ++i)
        {
            const double ph = (double) i / 256.0 * 2.0; // dos ciclos
            const double mod = std::sin (juce::MathConstants<double>::twoPi * ph * patch.fmRatio) * patch.fmDepth / juce::MathConstants<double>::twoPi;
            double p = ph + mod;
            p -= std::floor (p);
            const float v = table[(size_t) ((int) (p * 512) & 511)];
            const float x = r.getX() + r.getWidth() * (float) i / 256.0f, y = r.getCentreY() - v * r.getHeight() * 0.48f;
            if (i == 0) wave.startNewSubPath (x, y); else wave.lineTo (x, y);
        }
        g.setColour (trace);
        g.strokePath (wave, juce::PathStrokeType (1.6f));
        g.setColour (trace.withAlpha (0.6f));
        g.setFont (juce::FontOptions (11.0f));
        g.drawText ("Wave", waveArea.reduced (8, 4), juce::Justification::topLeft);
    }

    // La envolvente ADSR
    drawScreen (envArea);
    {
        const auto r = envArea.toFloat().reduced (8.0f, 10.0f);
        const float a = std::sqrt (patch.attack), d = std::sqrt (patch.decay), rel = std::sqrt (patch.release), hold = 0.7f;
        const float total = a + d + hold + rel;
        const float sx = r.getWidth() / total, top = r.getY(), bottom = r.getBottom();
        const float sy = bottom - (bottom - top) * patch.sustain;
        juce::Path env;
        float x = r.getX();
        env.startNewSubPath (x, bottom);
        x += a * sx; env.lineTo (x, top);
        // caída exponencial
        for (int i = 1; i <= 20; ++i)
        {
            const float t = (float) i / 20.0f;
            env.lineTo (x + d * sx * t, sy + (top - sy) * std::pow (0.001f, t));
        }
        x += d * sx;
        env.lineTo (x + hold * sx, patch.sustain > 0.0f ? sy : bottom);
        x += hold * sx;
        env.lineTo (x + rel * sx, bottom);
        g.setColour (trace);
        g.strokePath (env, juce::PathStrokeType (1.6f));
        g.setColour (trace.withAlpha (0.6f));
        g.setFont (juce::FontOptions (11.0f));
        g.drawText ("Envelope", envArea.reduced (8, 4), juce::Justification::topLeft);
    }
}

void SynthEditor::resized()
{
    auto r = getLocalBounds().reduced (12);
    auto top = r.removeFromTop (28);
    sounds.setBounds (top.removeFromLeft (factory::mine() ? 196 : 220));
    top.removeFromLeft (8);
    for (auto* b : { &saveAsButton, &remove, &import, &exportButton })
    {
        b->setBounds (top.removeFromLeft (juce::GlyphArrangement::getStringWidthInt (juce::FontOptions (15.0f), b->getButtonText()) + 20));
        top.removeFromLeft (4);
    }
    other.setBounds (top.removeFromRight (150));
    top.removeFromRight (6);
    test.setBounds (top.removeFromRight (78));
    top.removeFromRight (6);
    gmMap.setBounds (top.removeFromRight (100));
    r.removeFromTop (10);

    // Cada gráfico al lado de sus mandos: la onda junto a Tone y FM, la envolvente junto a Envelope
    const int knobH = 108, screenW = 220;
    auto row1 = r.removeFromTop (knobH + 30);
    r.removeFromTop (8);
    auto row2 = r.removeFromTop (knobH + 30);
    waveArea = row1.removeFromLeft (screenW);
    row1.removeFromLeft (10);
    groups[0] = row1.removeFromLeft (row1.getWidth() / 2 - 5);
    row1.removeFromLeft (10);
    groups[1] = row1;
    envArea = row2.removeFromLeft (screenW);
    row2.removeFromLeft (10);
    groups[2] = row2.removeFromLeft ((row2.getWidth() - 10) * 5 / 7);
    row2.removeFromLeft (10);
    groups[3] = row2;
    // Tercera fila: lo que lo hace sonar a instrumento de verdad
    r.removeFromTop (8);
    auto row3 = r.removeFromTop (knobH + 30);
    const int third = (row3.getWidth() - 20) / 3;
    groups[4] = row3.removeFromLeft (third);
    row3.removeFromLeft (10);
    groups[5] = row3.removeFromLeft (third);
    row3.removeFromLeft (10);
    groups[6] = row3;
    const int knobW = 76;

    std::array<int, 7> used {};
    for (int i = 0; i < knobs.size(); ++i)
    {
        const int gIndex = defs[i].group;
        auto area = groups[(size_t) gIndex].withTrimmedTop (24).reduced (6, 2);
        int count = 0;
        for (auto& d : defs) if (d.group == gIndex) ++count;
        const int w = juce::jmin (knobW + 30, area.getWidth() / count);
        auto cell = juce::Rectangle<int> (area.getX() + (area.getWidth() - w * count) / 2 + w * used[(size_t) gIndex]++, area.getY(), w, area.getHeight());
        knobs[i]->label.setBounds (cell.removeFromTop (18));
        knobs[i]->slider.setBounds (cell.reduced (4, 0));
    }
}

//==============================================================================
void SynthEditor::saveAs()
{
    auto* w = new juce::AlertWindow (txt ("Guardar sonido"), txt ("Nombre del sonido:"), juce::MessageBoxIconType::NoIcon);
    w->addTextEditor ("name", patch.name);
    w->addButton ("Guardar", 1, juce::KeyPress (juce::KeyPress::returnKey));
    w->addButton ("Cancelar", 0, juce::KeyPress (juce::KeyPress::escapeKey));
    w->enterModalState (true, juce::ModalCallbackFunction::create ([this, w] (int r)
    {
        const auto name = w->getTextEditorContents ("name").trim();
        const auto fileName = juce::File::createLegalFileName (name);
        if (r != 1 || fileName.isEmpty())
            return;
        BasicSynth::soundsFolder().createDirectory();
        patch.name = name;
        patch.saveTo (BasicSynth::soundsFolder().getChildFile (fileName + ".json"));
        pushToSynth();
        fillSounds();
        refreshKnobs();
    }), true);
    if (auto* ed = w->getTextEditor ("name")) { ed->grabKeyboardFocus(); ed->selectAll(); }
}

void SynthEditor::deleteSound()
{
    const int i = sounds.getSelectedId() - 1 - (int) SynthPatch::builtIns().size();
    if (i < 0 || i >= saved.size())
        return;
    const auto file = saved[i];
    juce::AlertWindow::showOkCancelBox (juce::MessageBoxIconType::QuestionIcon, txt ("Eliminar sonido"),
        txt ("¿Eliminar el sonido «") + file.getFileNameWithoutExtension() + txt ("»?\n(Las pistas que lo usan lo conservan.)"),
        "Eliminar", "Cancelar", nullptr,
        juce::ModalCallbackFunction::create ([this, file] (int r)
        {
            if (r == 1)
            {
                file.deleteFile();
                fillSounds();
                refreshKnobs();
            }
        }));
}

void SynthEditor::importSound()
{
    chooser = std::make_unique<juce::FileChooser> (txt ("Importar sonido"), juce::File(), "*.json");
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                          [this] (const juce::FileChooser& fc)
    {
        const auto f = fc.getResult();
        SynthPatch p;
        if (! f.existsAsFile())
            return;
        if (! SynthPatch::loadFrom (f, p))
        {
            juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, txt ("Importar"), txt ("Ese archivo no es un sonido."));
            return;
        }
        BasicSynth::soundsFolder().createDirectory();
        auto target = BasicSynth::soundsFolder().getChildFile (juce::File::createLegalFileName (p.name) + ".json");
        if (target.existsAsFile())
            target = target.getNonexistentSibling (false);
        p.saveTo (target);
        patch = p;
        pushToSynth();
        fillSounds();
        refreshKnobs();
    });
}

void SynthEditor::exportSound()
{
    const auto name = juce::File::createLegalFileName (patch.name.isNotEmpty() ? patch.name : "sonido");
    chooser = std::make_unique<juce::FileChooser> (txt ("Exportar sonido"),
                                                   juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile (name + ".json"), "*.json");
    chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::warnAboutOverwriting,
                          [this] (const juce::FileChooser& fc)
    {
        const auto f = fc.getResult();
        if (f != juce::File())
            patch.saveTo (f.withFileExtension (".json"));
    });
}
} // namespace ss
