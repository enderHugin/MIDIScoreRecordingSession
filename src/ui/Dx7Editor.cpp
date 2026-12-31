// Dx7Editor.cpp
#include "Dx7Editor.h"
#include "../audio/InstrumentPreview.h"
#include "../audio/FactoryHooks.h"
#include "Style.h"
#include "../model/Song.h"

namespace ss
{
namespace
{
const juce::Colour screen (0xff10240f), trace (0xff7dff6a);
using V = Dx7Voice;

struct Param { const char* name; const char* tip; int index; const char* const* choices; };
const char* const kModes[]   = { "Razón", "Fija", nullptr };
const char* const kCurves[]  = { "-Lin", "-Exp", "+Exp", "+Lin", nullptr };
const char* const kWaves[]   = { "Triángulo", "Sierra ↓", "Sierra ↑", "Cuadrada", "Seno", "Al azar", nullptr };
const char* const kOffOn[]   = { "No", "Sí", nullptr };

// Los de cada operador, en tres filas de siete
const Param opParams[] = {
    { "Nivel", "Cuánto suena este operador; si modula a otro, cuánto le cambia el timbre", V::Level, nullptr },
    { "Fuerza", "Cuánto le afecta tocar fuerte. En un modulador, tocar fuerte abre el timbre", V::VelSens, nullptr },
    { "Frecuencia", "Razón: sigue a la nota. Fija: siempre la misma", V::Mode, kModes },
    { "Gruesa", "Cuántas veces la frecuencia de la nota (0 = la mitad)", V::Coarse, nullptr },
    { "Fina", "Un poco más, en centésimas", V::Fine, nullptr },
    { "Desafinar", "Muy poco: para que dos operadores batan entre sí (0 = afinado)", V::Detune, nullptr },
    { "Temblor", "Cuánto le afecta el temblor de volumen (LFO)", V::AmpMod, nullptr },
    { "Ritmo 1", "Lo deprisa que llega al nivel 1 (99 = al momento)", V::R1, nullptr },
    { "Ritmo 2", "Lo deprisa que va al nivel 2", V::R1 + 1, nullptr },
    { "Ritmo 3", "Lo deprisa que va al nivel 3, el de mientras se mantiene la tecla", V::R1 + 2, nullptr },
    { "Ritmo 4", "Lo deprisa que se apaga al soltar", V::R1 + 3, nullptr },
    { "Nivel 1", "El primero, el del ataque", V::L1, nullptr },
    { "Nivel 2", "", V::L1 + 1, nullptr },
    { "Nivel 3", "El de mientras se mantiene la tecla (0 = se apaga solo)", V::L1 + 2, nullptr },
    { "Nivel 4", "Donde acaba al soltar (casi siempre 0)", V::L1 + 3, nullptr },
    { "Agudos + rápido", "Las notas agudas caen antes, como en un piano", V::RateScaling, nullptr },
    { "Punto medio", "La tecla desde la que cambia el nivel hacia graves y agudos", V::BreakPoint, nullptr },
    { "Graves", "Cuánto cambia el nivel hacia los graves", V::LeftDepth, nullptr },
    { "Curva grave", "", V::LeftCurve, kCurves },
    { "Agudos", "Cuánto cambia el nivel hacia los agudos", V::RightDepth, nullptr },
    { "Curva aguda", "", V::RightCurve, kCurves },
};
// Los comunes, en tres filas de siete (el último, el volumen, no es del DX7: index -1)
const Param commonParams[] = {
    { "Algoritmo", "Cómo se conectan los seis operadores (32 formas)", V::Algorithm, nullptr },
    { "Realimentación", "Un operador que se modula a sí mismo: de seno a sierra y a ruido", V::Feedback, nullptr },
    { "Fase a la vez", "Todas las ondas empiezan a la vez con cada nota", V::KeySync, kOffOn },
    { "Transportar", "En semitonos (0 = la nota tal cual; -12 = una octava abajo)", V::Transpose, nullptr },
    { "Volumen", "El de este instrumento", -1, nullptr },
    { "LFO: onda", "", V::LfoWave, kWaves },
    { "LFO: velocidad", "", V::LfoSpeed, nullptr },
    { "LFO: espera", "Lo que tarda en entrar", V::LfoDelay, nullptr },
    { "LFO: vibrato", "Cuánto mueve la afinación", V::LfoPitch, nullptr },
    { "LFO: temblor", "Cuánto mueve el volumen (en los operadores con «Temblor»)", V::LfoAmp, nullptr },
    { "LFO: con la nota", "Empieza de nuevo con cada nota", V::LfoSync, kOffOn },
    { "Vibrato: sensible", "Cuánto le hace caso la afinación al LFO y a la rueda", V::PitchModSens, nullptr },
    { "Tono: ritmo 1", "La afinación también tiene su envolvente (nivel 50 = afinado)", V::PitchR1, nullptr },
    { "Tono: ritmo 2", "", V::PitchR1 + 1, nullptr },
    { "Tono: ritmo 3", "", V::PitchR1 + 2, nullptr },
    { "Tono: ritmo 4", "", V::PitchR1 + 3, nullptr },
    { "Tono: nivel 1", "50 = afinado", V::PitchL1, nullptr },
    { "Tono: nivel 2", "50 = afinado", V::PitchL1 + 1, nullptr },
    { "Tono: nivel 3", "50 = afinado", V::PitchL1 + 2, nullptr },
    { "Tono: nivel 4", "50 = afinado (aquí empieza y acaba cada nota)", V::PitchL1 + 3, nullptr },
};
} // namespace

//==============================================================================
struct Dx7Editor::Cell : public juce::Component
{
    Cell (const Param& p, std::function<void (int)> changedTo) : param (p), onChange (std::move (changedTo))
    {
        label.setText (txt (p.name), juce::dontSendNotification);
        label.setFont (juce::FontOptions (11.5f));
        label.setMinimumHorizontalScale (0.7f);
        label.setBorderSize ({ 0, 1, 0, 1 });
        label.setColour (juce::Label::textColourId, style::readable (juce::Colours::black, style::windowFace()));
        label.setInterceptsMouseClicks (false, false);
        addAndMakeVisible (label);
        const auto tip = p.tip[0] != 0 ? txt (p.name) + ": " + txt (p.tip) : txt (p.name);
        if (p.choices != nullptr)
        {
            for (int i = 0; p.choices[i] != nullptr; ++i)
                box.addItem (txt (p.choices[i]), i + 1);
            box.setTooltip (tip);
            box.onChange = [this] { onChange (box.getSelectedId() - 1); };
            addAndMakeVisible (box);
            return;
        }
        slider.setSliderStyle (juce::Slider::LinearBar);
        const int max = p.index < 0 ? 100 : V::maxOf (p.index);
        // (el algoritmo se cuenta de 1 a 32)
        const int first = p.index == V::Algorithm ? 1 : 0;
        slider.setRange (first, max + first, 1.0);
        slider.setTooltip (tip);
        // Como los enseña el DX7: el desafinado, a los dos lados del cero; el punto medio, con el nombre de la nota
        const int zero = p.index == V::Detune ? 7 : p.index == V::Transpose ? 24 : -1;
        if (zero >= 0)
        {
            slider.textFromValueFunction = [zero] (double v) { const int n = juce::roundToInt (v) - zero; return (n > 0 ? "+" : "") + juce::String (n); };
            slider.valueFromTextFunction = [zero] (const juce::String& t) { return (double) (t.getIntValue() + zero); };
        }
        else if (p.index == V::BreakPoint)
        {
            slider.textFromValueFunction = [] (double v) { return juce::MidiMessage::getMidiNoteName (juce::roundToInt (v) + 21, true, true, 4); };
            slider.valueFromTextFunction = [] (const juce::String& t) -> double
            {
                if (t.trim().containsOnly ("0123456789")) return t.getIntValue();
                for (int n = 0; n <= 99; ++n)
                    if (juce::MidiMessage::getMidiNoteName (n + 21, true, true, 4).equalsIgnoreCase (t.trim())) return n;
                return 39;
            };
        }
        slider.setColour (juce::Slider::trackColourId, style::markColour().withAlpha (0.45f));
        slider.onValueChange = [this, first] { onChange ((int) slider.getValue() - first); };
        addAndMakeVisible (slider);
    }
    void set (int v)
    {
        if (param.choices != nullptr) box.setSelectedId (v + 1, juce::dontSendNotification);
        else                          slider.setValue (param.index == V::Algorithm ? v + 1 : v, juce::dontSendNotification);
    }
    void resized() override
    {
        auto r = getLocalBounds().reduced (3, 0);
        label.setBounds (r.removeFromTop (15));
        r = r.withHeight (juce::jmin (24, r.getHeight()));
        slider.setBounds (r);
        box.setBounds (r);
    }
    const Param& param;
    std::function<void (int)> onChange;
    juce::Label label;
    juce::Slider slider;
    juce::ComboBox box;
};

//==============================================================================
Dx7Editor::Dx7Editor (Dx7Synth& s) : juce::AudioProcessorEditor (s), synth (s), voice (s.getVoice())
{
    auto button = [this] (juce::TextButton& b, const juce::String& text, std::function<void()> fn, const juce::String& tip)
    {
        b.setButtonText (text);
        b.onClick = std::move (fn);
        b.setTooltip (tip);
        addAndMakeVisible (b);
    };
    button (importButton, txt ("Importar .syx..."), [this] { importFiles(); }, txt ("Bancos y sonidos del DX7 (uno o varios archivos)"));
    button (exportButton, txt ("Exportar ▼"), [this]
    {
        juce::PopupMenu m;
        m.addItem (1, txt ("Este sonido (.syx)..."));
        m.addItem (2, txt ("El banco que se ve, 32 sonidos (.syx)..."));
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (exportButton), [safe = juce::Component::SafePointer<Dx7Editor> (this)] (int r)
        {
            if (safe != nullptr && r > 0) safe->exportVoice (r == 2);
        });
    }, txt ("Como mensaje del DX7: sirve para un DX7, un Volca FM, Dexed..."));
    button (saveButton, factory::mine() ? txt ("Guardar como... ▾") : txt ("Guardar como..."), [this] { if (factory::mine()) saveMenu(); else saveMine(); }, txt ("Guardar este sonido con un nombre, en «Los tuyos»"));
    button (removeButton, "Eliminar...", [this] { removeCurrent(); }, txt ("Quitar de la lista el banco importado, o el sonido tuyo elegido"));
    button (testButton, "Probar", [this] { synth.auditionInstrument(); }, txt ("Tres notas, en octavas distintas"));
    button (otherButton, txt ("Otros instrumentos..."), [this] { if (auto& f = Dx7Synth::onChooseOtherInstrument()) f (synth); },
            txt ("Muestras, plugins, General MIDI..."));

    lit.setButtonText (txt ("Encendido"));
    {
        // (se lee sobre el panel, sea el tema que sea: antes, gris claro sobre gris claro)
        const auto ink = style::readable (juce::Colours::black, style::windowFace().brighter (0.10f));
        lit.setColour (juce::ToggleButton::textColourId, ink);
        lit.setColour (juce::ToggleButton::tickColourId, ink);
        lit.setColour (juce::ToggleButton::tickDisabledColourId, ink.withAlpha (0.5f));
    }
    lit.setTooltip (txt ("Apagarlo un momento para oír qué hace (o clic derecho en su cuadro)"));
    lit.onClick = [this] { switchOperator (op); };
    addAndMakeVisible (lit);

    bankBox.setTooltip (txt ("Los bancos: los de fábrica, los tuyos y los que importes"));
    bankBox.onChange = [this]
    {
        if (updating) return;
        bankIndex = juce::jmax (0, bankBox.getSelectedId() - 1);
        fillBanks();
    };
    addAndMakeVisible (bankBox);
    list.setModel (this);
    list.setRowHeight (20);
    list.setOutlineThickness (1);
    addAndMakeVisible (list);

    for (auto& p : opParams)
        addAndMakeVisible (opCells.add (new Cell (p, [this, &p] (int v)
        {
            if (updating) return;
            voice.data[(size_t) V::at (op, p.index)] = (std::uint8_t) v;
            changed();
        })));
    for (auto& p : commonParams)
        addAndMakeVisible (commonCells.add (new Cell (p, [this, &p] (int v)
        {
            if (updating) return;
            if (p.index < 0)
            {
                synth.volume = (float) v / 100.0f;
                if (auto& f = Dx7Synth::onEdited()) f (synth);
                return;
            }
            voice.data[(size_t) p.index] = (std::uint8_t) v;
            changed();
        })));

    // El banco donde está el sonido que tiene
    const auto& banks = dx7bank::all();
    for (int i = 0; i < (int) banks.size(); ++i)
        if (std::any_of (banks[(size_t) i].voices.begin(), banks[(size_t) i].voices.end(),
                         [this] (const V& v) { return v.sameSound (voice) && v.name() == voice.name(); }))
        {
            bankIndex = i;
            break;
        }
    fillBanks();
    refreshCells();
    factory::changes().addChangeListener (this);
    setSize (1000, 610);

    // Espacio = reproducir / parar también aquí: los mandos no se quedan el foco del teclado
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

Dx7Editor::~Dx7Editor() { factory::changes().removeChangeListener (this); }

const dx7bank::Bank& Dx7Editor::shownBank() const
{
    const auto& banks = dx7bank::all();
    return bankIndex >= (int) banks.size() ? percussion : banks[(size_t) juce::jmax (0, bankIndex)];
}

void Dx7Editor::fillBanks (const juce::File& select)
{
    const juce::ScopedValueSetter<bool> svs (updating, true);
    const auto& banks = dx7bank::all();
    if (select != juce::File())
        for (int i = 0; i < (int) banks.size(); ++i)
            if (banks[(size_t) i].file == select) bankIndex = i;
    percussion.name = txt ("Percusión");
    percussion.voices.clear();
    for (auto& b : banks)
        for (auto& v : b.voices)
            if (dx7bank::isPercussion (v)) percussion.voices.push_back (v);
    bankIndex = juce::jlimit (0, (int) banks.size() - (percussion.voices.empty() ? 1 : 0), bankIndex);
    bankBox.clear (juce::dontSendNotification);
    for (int i = 0; i < (int) banks.size(); ++i)
        bankBox.addItem (banks[(size_t) i].shownName() + " (" + juce::String (banks[(size_t) i].voices.size()) + ")", i + 1);
    if (! percussion.voices.empty())
    {
        bankBox.addSeparator();
        bankBox.addItem (txt ("Percusión, de todos (") + juce::String (percussion.voices.size()) + ")", (int) banks.size() + 1);
    }
    bankBox.setSelectedId (bankIndex + 1, juce::dontSendNotification);
    list.updateContent();
    list.deselectAllRows();
    const auto& voices = shownVoices();
    for (int i = 0; i < (int) voices.size(); ++i)
        if (voices[(size_t) i].sameSound (voice) && voices[(size_t) i].name() == voice.name())
        {
            list.selectRow (i, false, true);
            break;
        }
    removeButton.setEnabled (shownBank().file != juce::File() || (shownBank().factory && factory::mine()));
    list.repaint();
}

int Dx7Editor::getNumRows() { return (int) shownVoices().size(); }

void Dx7Editor::paintListBoxItem (int row, juce::Graphics& g, int w, int h, bool selected)
{
    const auto& voices = shownVoices();
    if (row < 0 || row >= (int) voices.size()) return;
    const auto back = selected ? style::selectionColour() : style::field();
    g.fillAll (back);
    g.setColour (style::readable (juce::Colours::black, back));
    g.setFont (juce::FontOptions (13.5f));
    g.drawText (juce::String (row + 1).paddedLeft (' ', 2) + "  " + juce::String (voices[(size_t) row].name()), 6, 0, w - 8, h, juce::Justification::centredLeft, true);
}

void Dx7Editor::listBoxItemClicked (int row, const juce::MouseEvent& e)
{
    if (e.mods.isPopupMenu())
    {
        // Si es percusión o no, dicho a mano (el nombre a veces engaña)
        if (row < 0 || row >= (int) shownVoices().size()) return;
        const auto v = shownVoices()[(size_t) row];
        juce::PopupMenu m;
        m.addItem (1, txt ("Es percusión"), true, dx7bank::isPercussion (v));
        m.showMenuAsync (juce::PopupMenu::Options().withMousePosition(), [safe = juce::Component::SafePointer<Dx7Editor> (this), v] (int r)
        {
            if (r != 1) return;
            dx7bank::setPercussion (v, ! dx7bank::isPercussion (v));
            if (safe != nullptr) safe->fillBanks();
        });
        return;
    }
    // (al elegirlo ya ha sonado; otro clic en el mismo lo vuelve a poner como estaba en el banco)
    const auto& voices = shownVoices();
    if (row >= 0 && row < (int) voices.size() && ! voices[(size_t) row].sameSound (voice))
        useVoice (voices[(size_t) row]);
}

void Dx7Editor::selectedRowsChanged (int row)
{
    const auto& voices = shownVoices();
    if (! updating && row >= 0 && row < (int) voices.size() && ! juce::ModifierKeys::currentModifiers.isPopupMenu())
        useVoice (voices[(size_t) row]);
}

void Dx7Editor::useVoice (const Dx7Voice& v)
{
    voice = v;
    synth.setVoice (voice, false);
    if (instrumentpreview::on()) synth.auditionInstrument();
    if (auto& f = Dx7Synth::onEdited()) f (synth);
    refreshCells();
}

void Dx7Editor::changed()
{
    synth.setVoice (voice, true);
    if (auto& f = Dx7Synth::onEdited()) f (synth);
    layoutOperators();
    repaint();
}

void Dx7Editor::refreshCells()
{
    const juce::ScopedValueSetter<bool> svs (updating, true);
    lit.setToggleState ((voice.data[V::Switches] & (1 << (6 - op))) != 0, juce::dontSendNotification);
    for (auto* c : opCells)     c->set (voice.data[(size_t) V::at (op, c->param.index)]);
    for (auto* c : commonCells) c->set (c->param.index < 0 ? juce::roundToInt (synth.volume.load() * 100.0f) : voice.data[(size_t) c->param.index]);
    layoutOperators();
    repaint();
}

void Dx7Editor::switchOperator (int which)
{
    voice.data[V::Switches] ^= (std::uint8_t) (1 << (6 - which));
    changed();
    refreshCells();
}

void Dx7Editor::selectOperator (int which)
{
    op = juce::jlimit (1, 6, which);
    refreshCells();
}

/** Coloca los operadores: los que suenan, abajo; encima de cada uno, los que lo modulan. */
void Dx7Editor::layoutOperators()
{
    const auto w = Dx7Engine::wiring (voice.data[V::Algorithm]);
    std::array<int, 7> level {};
    std::array<float, 7> x {};
    level.fill (-1);
    float next = 0.0f;
    for (int i = 1; i <= 6; ++i)
        if (w.carrier[i]) { level[(size_t) i] = 0; }
    for (int pass = 0; pass < 6; ++pass)
        for (int i = 1; i <= 6; ++i)
            if (level[(size_t) i] >= 0)
                for (int m : w.modulators[i])
                    level[(size_t) m] = juce::jmax (level[(size_t) m], level[(size_t) i] + 1);
    // Cada portadora ocupa el ancho de lo que tiene encima (lo compartido, solo con la primera)
    std::array<bool, 7> placed {};
    std::function<float (int)> place = [&] (int i) -> float
    {
        placed[(size_t) i] = true;
        float sum = 0.0f;
        int n = 0;
        for (auto it = w.modulators[i].rbegin(); it != w.modulators[i].rend(); ++it)
            if (! placed[(size_t) *it] && level[(size_t) *it] == level[(size_t) i] + 1)
            {
                sum += place (*it);
                ++n;
            }
        x[(size_t) i] = n > 0 ? sum / (float) n : next++;
        return x[(size_t) i];
    };
    for (int i = 1; i <= 6; ++i)
        if (w.carrier[i]) place (i);
    // Un modulador de varios, en medio de ellos
    for (int m = 1; m <= 6; ++m)
    {
        float sum = 0.0f;
        int n = 0;
        for (int i = 1; i <= 6; ++i)
            if (std::find (w.modulators[i].begin(), w.modulators[i].end(), m) != w.modulators[i].end()) { sum += x[(size_t) i]; ++n; }
        if (n > 1) x[(size_t) m] = sum / (float) n;
    }
    int top = 0;
    for (int i = 1; i <= 6; ++i) top = juce::jmax (top, level[(size_t) i]);
    const auto area = algorithmArea.toFloat().reduced (14.0f, 10.0f).withTrimmedTop (12.0f).withTrimmedBottom (8.0f);
    const float stepX = area.getWidth() / juce::jmax (1.0f, next), stepY = area.getHeight() / (float) juce::jmax (3, top + 1);
    const float bw = juce::jmin (34.0f, stepX * 0.72f), bh = juce::jmin (24.0f, stepY * 0.62f);
    for (int i = 1; i <= 6; ++i)
        opBoxes[(size_t) i] = juce::Rectangle<float> (bw, bh).withCentre ({ area.getX() + stepX * (x[(size_t) i] + 0.5f),
                                                                           area.getBottom() - stepY * ((float) level[(size_t) i] + 0.5f) });
}

juce::String Dx7Editor::frequencyText() const
{
    const int coarse = voice.data[(size_t) V::at (op, V::Coarse)], fine = voice.data[(size_t) V::at (op, V::Fine)];
    if (voice.data[(size_t) V::at (op, V::Mode)] != 0)
    {
        const double hz = std::pow (10.0, (coarse & 3) + fine / 100.0);
        return juce::String (hz, hz < 100.0 ? 2 : 0) + txt (" Hz (fija)");
    }
    return juce::String ((coarse == 0 ? 0.5 : (double) coarse) * (1.0 + fine / 100.0), 2) + txt (" veces la nota");
}

void Dx7Editor::mouseDown (const juce::MouseEvent& e)
{
    for (int i = 1; i <= 6; ++i)
        if (opBoxes[(size_t) i].expanded (5.0f).contains (e.position))
        {
            if (e.mods.isPopupMenu())
                switchOperator (i);
            else
                selectOperator (i);
            return;
        }
}

void Dx7Editor::paint (juce::Graphics& g)
{
    style::fillSurface (g, style::windowFace(), getLocalBounds());
    const auto panel = [&g] (juce::Rectangle<int> r, const juce::String& title)
    {
        const auto c = style::windowFace().brighter (0.10f);
        g.setColour (c);
        g.fillRoundedRectangle (r.toFloat(), style::rounded (6.0f));
        g.setColour (c.darker (0.35f));
        g.drawRoundedRectangle (r.toFloat(), style::rounded (6.0f), 1.0f);
        g.setColour (style::readable (juce::Colours::black, c));
        g.setFont (juce::FontOptions (13.0f, juce::Font::bold));
        g.drawText (title, r.withHeight (20).withTrimmedLeft (10), juce::Justification::centredLeft);
    };
    const bool on = (voice.data[V::Switches] & (1 << (6 - op))) != 0;
    const auto w = Dx7Engine::wiring (voice.data[V::Algorithm]);
    panel (opArea, txt ("Operador ") + juce::String (op) + (w.carrier[op] ? txt (": se oye") : txt (": modula a otro"))
                       + txt (" · ") + frequencyText() + (on ? juce::String() : txt (" (apagado)")));
    panel (commonArea, txt ("Todo el sonido"));

    // Cómo se conectan
    g.setColour (screen);
    g.fillRoundedRectangle (algorithmArea.toFloat(), 5.0f);
    g.setColour (trace.withAlpha (0.6f));
    g.setFont (juce::FontOptions (11.0f));
    g.drawText (txt ("Algoritmo ") + juce::String (voice.data[V::Algorithm] + 1) + txt (" · clic en un cuadro: ese operador"),
                algorithmArea.reduced (8, 4), juce::Justification::topLeft);
    g.setColour (trace.withAlpha (0.7f));
    float bottom = 0.0f;
    for (int i = 1; i <= 6; ++i) bottom = juce::jmax (bottom, opBoxes[(size_t) i].getBottom());
    const float bus = bottom + 7.0f;
    float busL = 1.0e6f, busR = 0.0f;
    for (int i = 1; i <= 6; ++i)
    {
        const auto b = opBoxes[(size_t) i];
        for (int m : w.modulators[i])
            g.drawLine ({ opBoxes[(size_t) m].getCentreX(), opBoxes[(size_t) m].getBottom(), b.getCentreX(), b.getY() }, 1.4f);
        if (w.carrier[i])
        {
            g.drawLine (b.getCentreX(), b.getBottom(), b.getCentreX(), bus, 1.4f);
            busL = juce::jmin (busL, b.getCentreX());
            busR = juce::jmax (busR, b.getCentreX());
        }
    }
    g.drawLine (busL - 4.0f, bus, busR + 4.0f, bus, 2.0f);
    if (w.feedbackTo > 0 && voice.data[V::Feedback] > 0)
    {
        // El lazo de la realimentación (a veces, de uno a otro más arriba)
        const auto from = opBoxes[(size_t) juce::jmax (1, w.feedbackFrom)], to = opBoxes[(size_t) w.feedbackTo];
        const float rx = juce::jmax (from.getRight(), to.getRight()) + 6.0f;
        juce::Path p;
        p.startNewSubPath (from.getCentreX(), from.getBottom());
        p.lineTo (from.getCentreX(), from.getBottom() + 4.0f);
        p.lineTo (rx, from.getBottom() + 4.0f);
        p.lineTo (rx, to.getY() - 4.0f);
        p.lineTo (to.getCentreX(), to.getY() - 4.0f);
        p.lineTo (to.getCentreX(), to.getY());
        g.strokePath (p, juce::PathStrokeType (1.2f));
    }
    for (int i = 1; i <= 6; ++i)
    {
        const auto b = opBoxes[(size_t) i];
        const bool lit = (voice.data[V::Switches] & (1 << (6 - i))) != 0;
        const float amount = (float) voice.data[(size_t) V::at (i, V::Level)] / 99.0f;
        g.setColour (screen);
        g.fillRoundedRectangle (b, 3.0f);
        g.setColour (trace.withAlpha (lit ? 0.35f : 0.08f));
        g.fillRoundedRectangle (b.withTrimmedTop (b.getHeight() * (1.0f - amount)), 3.0f); // cuánto nivel tiene
        g.setColour (i == op ? juce::Colours::white : trace.withAlpha (lit ? 0.9f : 0.3f));
        g.drawRoundedRectangle (b, 3.0f, i == op ? 2.0f : 1.0f);
        g.setFont (juce::FontOptions (13.0f, w.carrier[i] ? juce::Font::bold : juce::Font::plain));
        g.drawText (juce::String (i), b, juce::Justification::centred);
    }

    // Las envolventes: la del operador elegido, clara; las otras, apagadas
    g.setColour (screen);
    g.fillRoundedRectangle (envelopeArea.toFloat(), 5.0f);
    const auto r = envelopeArea.toFloat().reduced (10.0f, 12.0f).withTrimmedTop (8.0f);
    auto curve = [&] (int which)
    {
        auto rate  = [&] (int i) { return (float) voice.data[(size_t) V::at (which, V::R1 + i)]; };
        auto level = [&] (int i) { return (float) voice.data[(size_t) V::at (which, V::L1 + i)] / 99.0f * (float) voice.data[(size_t) V::at (which, V::Level)] / 99.0f; };
        // (el ancho de cada tramo es orientativo: cuanto más lento, más ancho)
        auto width = [&] (int i, float from, float to) { return 0.04f + (1.0f - rate (i) / 99.0f) * (0.25f + std::abs (to - from)); };
        const float l0 = level (3), l1 = level (0), l2 = level (1), l3 = level (2);
        const float w1 = width (0, l0, l1), w2 = width (1, l1, l2), w3 = width (2, l2, l3), hold = 0.35f, w4 = width (3, l3, l0);
        const float sx = r.getWidth() / juce::jmax (1.6f, w1 + w2 + w3 + hold + w4);
        auto y = [&] (float l) { return r.getBottom() - l * r.getHeight(); };
        juce::Path p;
        float x = r.getX();
        p.startNewSubPath (x, y (l0));
        p.lineTo (x += w1 * sx, y (l1));
        p.lineTo (x += w2 * sx, y (l2));
        p.lineTo (x += w3 * sx, y (l3));
        p.lineTo (x += hold * sx, y (l3));
        p.lineTo (x += w4 * sx, y (l0));
        return p;
    };
    g.setColour (trace.withAlpha (0.18f));
    for (int i = 1; i <= 6; ++i)
        if (i != op) g.strokePath (curve (i), juce::PathStrokeType (1.0f));
    g.setColour (trace);
    g.strokePath (curve (op), juce::PathStrokeType (1.8f));
    g.setColour (trace.withAlpha (0.6f));
    g.setFont (juce::FontOptions (11.0f));
    g.drawText (txt ("Envolvente del operador ") + juce::String (op), envelopeArea.reduced (8, 4), juce::Justification::topLeft);
}

void Dx7Editor::resized()
{
    auto r = getLocalBounds().reduced (10);
    auto top = r.removeFromTop (28);
    auto put = [&top] (juce::TextButton& b, bool right)
    {
        const int w = juce::GlyphArrangement::getStringWidthInt (juce::FontOptions (15.0f), b.getButtonText()) + 22;
        b.setBounds (right ? top.removeFromRight (w) : top.removeFromLeft (w));
        if (right) top.removeFromRight (5); else top.removeFromLeft (5);
    };
    for (auto* b : { &importButton, &exportButton, &saveButton, &removeButton }) put (*b, false);
    put (otherButton, true);
    put (testButton, true);
    r.removeFromTop (8);
    auto left = r.removeFromLeft (212);
    r.removeFromLeft (10);
    bankBox.setBounds (left.removeFromTop (26));
    left.removeFromTop (5);
    list.setBounds (left);

    const int rowH = 43;
    commonArea = r.removeFromBottom (rowH * 3 + 24);
    r.removeFromBottom (8);
    opArea = r.removeFromBottom (rowH * 3 + 24);
    r.removeFromBottom (8);
    algorithmArea = r.removeFromLeft (r.getWidth() * 48 / 100);
    r.removeFromLeft (8);
    envelopeArea = r;
    auto grid = [rowH] (juce::Rectangle<int> area, juce::OwnedArray<Cell>& cells)
    {
        area = area.withTrimmedTop (21).reduced (5, 0);
        const int w = area.getWidth() / 7;
        for (int i = 0; i < cells.size(); ++i)
            cells[i]->setBounds (area.getX() + (i % 7) * w, area.getY() + (i / 7) * rowH, w, rowH);
    };
    grid (opArea, opCells);
    lit.setBounds (opArea.withHeight (21).removeFromRight (104));
    grid (commonArea, commonCells);
    layoutOperators();
}

//==============================================================================
void Dx7Editor::importFiles()
{
    chooser = std::make_unique<juce::FileChooser> (txt ("Importar sonidos del DX7"), juce::File(), "*.syx");
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles | juce::FileBrowserComponent::canSelectMultipleItems,
                          [safe = juce::Component::SafePointer<Dx7Editor> (this)] (const juce::FileChooser& fc)
    {
        if (safe != nullptr) safe->addFiles (fc.getResults());
    });
}

bool Dx7Editor::isInterestedInFileDrag (const juce::StringArray& files)
{
    for (auto& f : files)
        if (juce::File (f).hasFileExtension (".syx")) return true;
    return false;
}

void Dx7Editor::filesDropped (const juce::StringArray& files, int, int)
{
    juce::Array<juce::File> list;
    for (auto& f : files)
        if (juce::File (f).hasFileExtension (".syx")) list.add (juce::File (f));
    addFiles (list);
}

void Dx7Editor::addFiles (const juce::Array<juce::File>& files)
{
    juce::StringArray failed;
    juce::File last;
    for (auto& f : files)
    {
        juce::String why;
        if (dx7bank::addFile (f, why) > 0) last = f;
        else failed.add (f.getFileName() + ": " + why);
    }
    if (last != juce::File())
    {
        juce::File shown;
        for (auto& b : dx7bank::all())
            if (b.name == juce::File::createLegalFileName (last.getFileNameWithoutExtension())) shown = b.file;
        fillBanks (shown);
    }
    if (! failed.isEmpty())
        juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, txt ("Importar .syx"),
            failed.size() > 6 ? juce::String (failed.size()) + txt (" archivos no se pudieron abrir. El primero, ") + failed[0]
                              : failed.joinIntoString ("\n\n"));
}

void Dx7Editor::exportVoice (bool wholeBank)
{
    auto name = juce::File::createLegalFileName (wholeBank ? shownBank().name : juce::String (voice.name()));
    chooser = std::make_unique<juce::FileChooser> (txt ("Exportar .syx"),
        juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ((name.isNotEmpty() ? name : juce::String ("sonido")) + ".syx"), "*.syx");
    auto bytes = wholeBank ? std::vector<std::uint8_t>() : voice.toSysex();
    if (wholeBank)
        for (size_t from = 0; from < shownVoices().size(); from += 32) // (un banco del DX7 son 32: si hay más, varios seguidos)
        {
            const auto& all = shownVoices();
            const auto part = V::bankToSysex ({ all.begin() + (std::ptrdiff_t) from, all.begin() + (std::ptrdiff_t) juce::jmin (all.size(), from + 32) });
            bytes.insert (bytes.end(), part.begin(), part.end());
        }
    chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::warnAboutOverwriting, [bytes] (const juce::FileChooser& fc)
    {
        if (const auto f = fc.getResult(); f != juce::File())
            f.withFileExtension (".syx").replaceWithData (bytes.data(), bytes.size());
    });
}

void Dx7Editor::saveMenu()
{
    juce::PopupMenu m;
    m.addItem (1, txt ("En «Los tuyos»..."));
    m.addSectionHeader (txt ("De fábrica, para todos"));
    const auto banks = dx7bank::factoryBanks();
    for (int i = 0; i < (int) banks.size(); ++i)
        m.addItem (100 + i, txt ("En el banco «") + banks[(size_t) i].name + txt ("»..."));
    m.addItem (2, txt ("En un banco nuevo..."));
    const auto now = shownBank();
    if (! now.factory)
        m.addItem (3, txt ("El banco que se ve, entero: «") + now.name + txt ("»..."));
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (saveButton), [safe = juce::Component::SafePointer<Dx7Editor> (this), now] (int r)
    {
        if (safe == nullptr || r == 0) return;
        if (r == 1)      safe->saveMine();
        else if (r == 3) factory::hooks().saveFm6Bank (now.name, now.voices);
        else             factory::hooks().saveFm6 (safe->voice, r == 2 ? -1 : r - 100);
    });
}

void Dx7Editor::saveMine()
{
    auto* w = new juce::AlertWindow (txt ("Guardar sonido"), txt ("Nombre (hasta 10 letras, sin acentos, como en el DX7):"), juce::MessageBoxIconType::NoIcon);
    w->addTextEditor ("name", juce::String (voice.name()));
    if (auto* t = w->getTextEditor ("name")) t->setInputRestrictions (10, {});
    w->addButton ("Guardar", 1, juce::KeyPress (juce::KeyPress::returnKey));
    w->addButton ("Cancelar", 0, juce::KeyPress (juce::KeyPress::escapeKey));
    w->enterModalState (true, juce::ModalCallbackFunction::create ([safe = juce::Component::SafePointer<Dx7Editor> (this), w] (int r)
    {
        const auto name = w->getTextEditorContents ("name").trim();
        if (r != 1 || name.isEmpty() || safe == nullptr) return;
        safe->voice.setName (name.retainCharacters ("ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789 .,-+*/()&!?#'").toStdString());
        safe->synth.setVoice (safe->voice, true);
        dx7bank::saveMine (safe->voice);
        if (auto& f = Dx7Synth::onEdited()) f (safe->synth);
        safe->fillBanks (dx7bank::mineFolder());
    }), true);
    if (auto* ed = w->getTextEditor ("name")) { ed->grabKeyboardFocus(); ed->selectAll(); }
}

void Dx7Editor::removeCurrent()
{
    const auto bank = shownBank();
    if (bank.factory && factory::mine()) // (los de fábrica van los primeros)
    {
        factory::hooks().removeFm6 (bankIndex, list.getSelectedRow());
        return;
    }
    if (bank.file == juce::File()) return;
    juce::File target = bank.file;
    juce::String what = txt ("el banco «") + bank.name + txt ("»");
    if (bank.file == dx7bank::mineFolder())
    {
        const int row = list.getSelectedRow();
        auto files = bank.file.findChildFiles (juce::File::findFiles, false, "*.syx");
        files.sort();
        if (row < 0 || row >= files.size()) return;
        target = files[row];
        what = txt ("el sonido «") + target.getFileNameWithoutExtension() + txt ("»");
    }
    juce::AlertWindow::showOkCancelBox (juce::MessageBoxIconType::QuestionIcon, "Eliminar", txt ("¿Eliminar de la lista ") + what
                                        + txt ("?\n(Las pistas que lo usan lo conservan.)"), "Eliminar", "Cancelar", nullptr,
        juce::ModalCallbackFunction::create ([safe = juce::Component::SafePointer<Dx7Editor> (this), target] (int r)
        {
            if (r != 1) return;
            target.deleteFile();
            dx7bank::forget();
            if (safe != nullptr) safe->fillBanks();
        }));
}
} // namespace ss
