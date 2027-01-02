// TrackWindow.cpp
#include "TrackWindow.h"
#include "../audio/MidiKeyboards.h"
#include "../model/Percussion.h"
#include "../model/GeneralMidi.h"
#include <juce_gui_extra/juce_gui_extra.h>

namespace ss
{
const std::vector<TrackColourChoice>& trackColourChoices()
{
    static const std::vector<TrackColourChoice> c {
        { "Rojo", 0xffd8473a }, { "Naranja", 0xffe8892c }, { "Amarillo", 0xffe8c832 }, { "Verde lima", 0xff8cc63e },
        { "Verde", 0xff3a9d5a }, { "Turquesa", 0xff2fb3a8 }, { "Azul cielo", 0xff4aa3df }, { "Azul", 0xff3b5fc9 },
        { "Violeta", 0xff7d55c7 }, { "Magenta", 0xffc94f9e }, { "Marr\xc3\xb3n", 0xff8d6239 }, { "Gris", 0xff8a8a8a } };
    return c;
}

//==============================================================================
// Los campos, por secciones (lo mismo en todas las operaciones de abajo)
#define SS_GENERAL(F)     F (name) F (clef) F (percussion) F (colour) F (colourBlend) F (colourAmount)
#define SS_INSTRUMENT(F)  F (channel) F (program) F (bank) F (gsBankSelect)
#define SS_PLAY(F)        F (midiInputs) F (inputOctaves) F (inputSemitones)
#define SS_PERFORMANCE(F) F (metricAccents) F (referenceVelocity) F (dynamicsOf)
#define SS_ALL(F) SS_GENERAL (F) SS_INSTRUMENT (F) SS_PLAY (F) SS_PERFORMANCE (F)

TrackSettings TrackSettings::of (const Track& t)
{
    TrackSettings s;
   #define SS_GET(x) s.x = t.x;
    SS_ALL (SS_GET)
   #undef SS_GET
    return s;
}

void TrackSettings::applyTo (Track& t) const
{
   #define SS_SET(x) t.x = x;
    SS_ALL (SS_SET)
   #undef SS_SET
}

bool TrackSettings::sameIn (Section s, const TrackSettings& o) const
{
    bool same = true;
   #define SS_EQ(x) same = same && x == o.x;
    switch (s)
    {
        case General:     SS_GENERAL (SS_EQ) break;
        case Instrument:  SS_INSTRUMENT (SS_EQ) break;
        case Play:        SS_PLAY (SS_EQ) break;
        case Performance: SS_PERFORMANCE (SS_EQ) break;
        case numSections: break;
    }
   #undef SS_EQ
    return same;
}

bool TrackSettings::operator== (const TrackSettings& o) const
{
    for (int s = 0; s < numSections; ++s)
        if (! sameIn ((Section) s, o))
            return false;
    return true;
}

void TrackSettings::takeSection (Section s, const TrackSettings& from)
{
   #define SS_TAKE(x) x = from.x;
    switch (s)
    {
        case General:     SS_GENERAL (SS_TAKE) break;
        case Instrument:  SS_INSTRUMENT (SS_TAKE) break;
        case Play:        SS_PLAY (SS_TAKE) break;
        case Performance: SS_PERFORMANCE (SS_TAKE) break;
        case numSections: break;
    }
   #undef SS_TAKE
}

void TrackSettings::takeChanges (const TrackSettings& before, const TrackSettings& after)
{
   #define SS_CHANGED(x) if (! (before.x == after.x)) x = after.x;
    SS_ALL (SS_CHANGED)
   #undef SS_CHANGED
}

#undef SS_ALL
#undef SS_GENERAL
#undef SS_INSTRUMENT
#undef SS_PLAY
#undef SS_PERFORMANCE

//==============================================================================
namespace
{
juce::Colour ink() { return style::readable (juce::Colours::black, style::windowFace()); }
juce::Colour softInk() { return ink().withAlpha (0.72f); }

void setupLabel (juce::Label& l, const juce::String& text, float size = 13.0f, bool bold = false)
{
    l.setText (text, juce::dontSendNotification);
    l.setFont (juce::FontOptions (size, bold ? juce::Font::bold : juce::Font::plain));
    l.setColour (juce::Label::textColourId, ink());
    l.setJustificationType (juce::Justification::centredLeft);
    l.setMinimumHorizontalScale (1.0f);
}

void setupNote (juce::Label& l, const juce::String& text)
{
    setupLabel (l, text, 12.5f);
    l.setColour (juce::Label::textColourId, softInk());
    l.setJustificationType (juce::Justification::topLeft);
}

/** Un cuadrito de color (o el de «sin color»). */
class Swatch : public juce::Button
{
public:
    Swatch (const juce::String& name, juce::uint32 c) : juce::Button (name), argb (c) { setTooltip (name); }
    const juce::uint32 argb; // 0: sin color
    void paintButton (juce::Graphics& g, bool over, bool down) override
    {
        auto r = getLocalBounds().toFloat().reduced (2.5f);
        if (getToggleState())
        {
            g.setColour (style::selectionColour());
            g.drawRoundedRectangle (getLocalBounds().toFloat().reduced (0.75f), 3.5f, 1.5f);
        }
        if (argb == 0)
        {
            g.setColour (juce::Colours::white);
            g.fillRoundedRectangle (r, 2.5f);
            g.setColour (juce::Colour (0xffc03030));
            g.drawLine (r.getX() + 2.0f, r.getBottom() - 2.0f, r.getRight() - 2.0f, r.getY() + 2.0f, 1.6f);
        }
        else
        {
            g.setColour (juce::Colour (argb).withMultipliedBrightness (down ? 0.85f : over ? 1.08f : 1.0f));
            g.fillRoundedRectangle (r, 2.5f);
        }
        g.setColour (juce::Colours::black.withAlpha (0.35f));
        g.drawRoundedRectangle (r, 2.5f, 1.0f);
    }
};

/** Selector de color para «Otro...»: cada cambio se ve al momento (provisional, como todo en la ventana). */
class ColourPick : public juce::ColourSelector, private juce::ChangeListener
{
public:
    explicit ColourPick (TrackWindow& w)
        : juce::ColourSelector (showColourAtTop | showSliders | showColourspace | editableColour), window (&w)
    {
        setName (txt ("Color de la pista"));
        if (auto* t = w.track())
            setCurrentColour (juce::Colour (t->hasColour() ? t->colour : 0xff4aa3dfu), juce::dontSendNotification);
        addChangeListener (this);
        setSize (300, 380);
    }
    ~ColourPick() override { removeChangeListener (this); }
private:
    void changeListenerCallback (juce::ChangeBroadcaster*) override
    {
        if (window != nullptr)
            window->edit ([c = getCurrentColour().withAlpha (1.0f).getARGB()] (Track& t) { t.colour = c; });
    }
    juce::Component::SafePointer<TrackWindow> window;
};
} // namespace

//==============================================================================
/** Una sección: su título, «Restablecer esta sección» y lo suyo debajo. */
struct TrackWindow::Page : public juce::Component
{
    Page (TrackWindow& tw, Section s, const juce::String& heading) : w (tw), section (s)
    {
        setupLabel (title, heading, 17.0f, true);
        addAndMakeVisible (title);
        reset.setTooltip (txt ("Dejar esta sección como estaba (al abrir la ventana, o al aplicar por última vez)"));
        reset.onClick = [this]
        {
            w.edit ([this] (Track& t)
            {
                auto now = TrackSettings::of (t);
                now.takeSection (section, w.base);
                now.applyTo (t);
            });
            refresh();
        };
        addAndMakeVisible (reset);
    }
    virtual void refresh() = 0;
    virtual void layout (juce::Rectangle<int> area) = 0;
    void resized() override
    {
        auto r = getLocalBounds();
        auto head = r.removeFromTop (26);
        reset.setBounds (head.removeFromRight (juce::jmin (180, reset.getBestWidthForHeight (24) + 24)).reduced (0, 1));
        title.setBounds (head);
        r.removeFromTop (6);
        layout (r);
    }
    void setChanged (bool changed) { reset.setEnabled (changed); }

    TrackWindow& w;
    const Section section;
    juce::Label title;
    juce::TextButton reset { txt ("Restablecer esta secci\xc3\xb3n") };
};

namespace
{
//==============================================================================
struct GeneralPage : public TrackWindow::Page
{
    explicit GeneralPage (TrackWindow& tw) : Page (tw, TrackSettings::General, txt ("General"))
    {
        setupLabel (nameL, txt ("Nombre"));
        setupLabel (clefL, txt ("Clave"));
        setupLabel (colourL, txt ("Color"));
        setupLabel (mixL, txt ("En el mezclador"));
        setupNote (note, txt ("Los cambios de clave a mitad de la obra se ponen en la partitura (con la clave de la paleta, "
                              "o con clic derecho en una clave)."));
        for (auto* l : { &nameL, &clefL, &colourL, &mixL, &note })
            addAndMakeVisible (l);

        name.setFont (juce::FontOptions (14.0f));
        name.onTextChange = [this] { w.edit ([this] (Track& t) { t.name = name.getText(); }); };
        addAndMakeVisible (name);

        const char* clefs[] = { "Clave de sol", "Clave de fa", "Piano (sol + fa)", "Clave de sol 8va", "Clave de fa 8va",
                                "Clave de do en 3.\xc2\xaa (contralto)", "Clave de do en 4.\xc2\xaa (tenor)", "Clave de sol 8vb", "Clave de fa 8vb", "Percusión (cinco líneas)", "Percusión (una línea)" };
        for (int i = 0; i < (int) std::size (clefs); ++i)
            clef.addItem (txt (clefs[i]), i + 1);
        clef.onChange = [this] 
        {
            w.edit ([this] (Track& t)
            {
                t.setShownClef ((Clef) (clef.getSelectedId() - 1));
                if (t.percussion != 0) percussion::markHits (t);
            });
        };
        addAndMakeVisible (clef);

        swatches.add (new Swatch (txt ("Sin color"), 0));
        for (auto& c : trackColourChoices())
            swatches.add (new Swatch (txt (c.name), c.argb));
        for (auto* s : swatches)
        {
            s->onClick = [this, argb = s->argb] { w.edit ([argb] (Track& t) { t.colour = argb; }); refresh(); };
            addAndMakeVisible (s);
        }
        other.setTooltip (txt ("Cualquier otro color"));
        other.onClick = [this] { w.pickColour(); };
        addAndMakeVisible (other);

        for (int b = 0; b < (int) style::Blend::Count; ++b)
            blend.addItem (txt (style::blendName ((style::Blend) b)), b + 1);
        blend.setTooltip (txt ("Cómo se funde el color de la pista con el del tema, en su tira del mezclador"));
        blend.onChange = [this] { w.edit ([this] (Track& t) { t.colourBlend = juce::jmax (0, blend.getSelectedId() - 1); }); };
        amount.setTooltip (txt ("Cuánto se nota el color de la pista en su tira del mezclador"));
        amount.onChange = [this] { if (amount.getSelectedId() > 0) w.edit ([this] (Track& t) { t.colourAmount = amount.getSelectedId() - 1; }); };
        addAndMakeVisible (blend);
        addAndMakeVisible (amount);
        refresh();
    }

    void refresh() override
    {
        auto* t = w.track();
        if (t == nullptr) return;
        if (! name.hasKeyboardFocus (true) && name.getText() != t->name)
            name.setText (t->name, false);
        clef.setSelectedId ((int) t->shownClef() + 1, juce::dontSendNotification);
        bool known = ! t->hasColour();
        for (auto* s : swatches)
        {
            const bool on = s->argb == 0 ? ! t->hasColour() : (t->hasColour() && t->colour == s->argb);
            s->setToggleState (on, juce::dontSendNotification);
            known = known || on;
        }
        // Un color propio (de «Otro...»): se ve en el botón
        if (known)
        {
            other.removeColour (juce::TextButton::buttonColourId);
            other.removeColour (juce::TextButton::textColourOffId);
        }
        else
        {
            other.setColour (juce::TextButton::buttonColourId, juce::Colour (t->colour));
            other.setColour (juce::TextButton::textColourOffId, juce::Colour (t->colour).contrasting (1.0f));
        }
        blend.setSelectedId (t->colourBlend + 1, juce::dontSendNotification);
        juce::Array<int> amounts { 15, 30, 45, 60, 80, 100 };
        amounts.addIfNotAlreadyThere (t->colourAmount);
        amounts.sort();
        if (amount.getNumItems() != amounts.size())
        {
            amount.clear (juce::dontSendNotification);
            for (int a : amounts)
                amount.addItem (juce::String (a) + " %", a + 1);
        }
        amount.setSelectedId (t->colourAmount + 1, juce::dontSendNotification);
        blend.setEnabled (t->hasColour());
        amount.setEnabled (t->hasColour());
        mixL.setAlpha (t->hasColour() ? 1.0f : 0.5f);
    }

    void layout (juce::Rectangle<int> r) override
    {
        const int labelW = 116, rowH = 26, gap = 10;
        auto row = [&] (juce::Label& l)
        {
            auto line = r.removeFromTop (rowH);
            r.removeFromTop (gap);
            l.setBounds (line.removeFromLeft (labelW));
            return line;
        };
        name.setBounds (row (nameL));
        clef.setBounds (row (clefL).removeFromLeft (240));
        {
            auto line = r.removeFromTop (rowH);
            colourL.setBounds (line.removeFromLeft (labelW));
            auto rest = line;
            // Si no caben en una fila, en dos
            const int size = 24, perRow = juce::jmax (1, (rest.getWidth() - 70) / size);
            const bool twoRows = swatches.size() > perRow;
            int x = rest.getX(), y = rest.getY(), n = 0;
            for (auto* s : swatches)
            {
                if (twoRows && n == (swatches.size() + 1) / 2) { x = rest.getX(); y += size + 2; }
                s->setBounds (x, y, size, size);
                x += size;
                ++n;
            }
            other.setBounds (x + 6, y, 64, size);
            if (twoRows) r.removeFromTop (size + 2);
            r.removeFromTop (gap);
        }
        {
            auto line = row (mixL);
            blend.setBounds (line.removeFromLeft (200));
            line.removeFromLeft (8);
            amount.setBounds (line.removeFromLeft (90));
        }
        r.removeFromTop (6);
        note.setBounds (r.removeFromTop (40));
    }

    juce::Label nameL, clefL, colourL, mixL, note;
    juce::TextEditor name;
    juce::ComboBox clef, blend, amount;
    juce::OwnedArray<Swatch> swatches;
    juce::TextButton other { txt ("Otro...") };
};

//==============================================================================
struct InstrumentPage : public TrackWindow::Page
{
    explicit InstrumentPage (TrackWindow& tw) : Page (tw, TrackSettings::Instrument, txt ("Instrumento"))
    {
        auto src = w.host.instruments ? w.host.instruments (w.trackId) : InstrumentChooser::Source();
        // Elegir otro instrumento queda hecho (con su paso de deshacer); lo demás de la ventana, como esté
        auto inner = src.choose;
        src.choose = [this, inner] (InstrumentChooser::Kind k, int row)
        {
            if (inner)
                w.definitive ([&] { inner (k, row); });
            refresh();
        };
        src.close = [this] { w.instrumentChosen(); };
        chooser = std::make_unique<InstrumentChooser> (std::move (src));
        chooser->setCompact (true);
        addAndMakeVisible (*chooser);

        setupLabel (programL, txt ("Programa"));
        setupLabel (bankL, txt ("Banco"));
        for (auto* l : { &programL, &bankL })
            addAndMakeVisible (l);

        program.setTooltip (txt ("El instrumento General MIDI que se pide al aparato"));
        program.onChange = [this]
        {
            const int p = program.getSelectedId() - 1;
            if (p >= 0) w.edit ([p] (Track& t) { t.program = p; });
        };
        addAndMakeVisible (program);

        bank.setSliderStyle (juce::Slider::IncDecButtons);
        bank.setTextBoxStyle (juce::Slider::TextBoxLeft, false, 50, 22);
        bank.setRange (0, 127, 1);
        bank.onValueChange = [this] { w.edit ([v = (int) bank.getValue()] (Track& t) { t.bank = v; }); };
        addAndMakeVisible (bank);
        gs.setTooltip (txt ("Mandar el banco como lo entienden los aparatos GS (Roland, el de Windows...)"));
        gs.onClick = [this] { w.edit ([on = gs.getToggleState()] (Track& t) { t.gsBankSelect = on; }); };
        addAndMakeVisible (gs);
        refresh();
    }

    void refresh() override
    {
        auto* t = w.track();
        if (t == nullptr) return;
        chooser->refresh();
        // Programa (solo con un aparato MIDI: con lo de dentro del programa se elige en la lista de arriba)
        const bool port = t->usesMidiOutput();
        const bool drums = t->channel == 10;
        if (port && (program.getNumItems() == 0 || drums != programIsDrums))
        {
            program.clear (juce::dontSendNotification);
            if (drums)
                for (auto& k : gmDrumKits()) program.addItem (juce::String (k.program + 1) + "  " + txt (k.name), k.program + 1);
            else
                for (int p = 0; p < 128; ++p) program.addItem (juce::String (p + 1) + "  " + txt (gmInstrumentName (p)), p + 1);
            programIsDrums = drums;
        }
        program.setSelectedId (juce::jmax (0, t->program) + 1, juce::dontSendNotification);
        if (! bank.isMouseButtonDown())
            bank.setValue (t->bank, juce::dontSendNotification);
        gs.setToggleState (t->gsBankSelect, juce::dontSendNotification);
        for (auto* c : std::initializer_list<juce::Component*> { &programL, &program, &bankL, &bank, &gs })
            c->setVisible (port);
        if (port != laidOutForPort)
            resized();
    }

    void layout (juce::Rectangle<int> r) override
    {
        // Con un aparato MIDI de fuera, debajo de la lista: programa, banco y Bank Select GS (en una fila)
        laidOutForPort = port();
        if (laidOutForPort)
        {
            auto line = r.removeFromBottom (26);
            r.removeFromBottom (8);
            programL.setBounds (line.removeFromLeft (66));
            program.setBounds (line.removeFromLeft (juce::jmax (120, line.getWidth() - 66 - 116 - 130)));
            line.removeFromLeft (12);
            bankL.setBounds (line.removeFromLeft (50));
            bank.setBounds (line.removeFromLeft (100));
            line.removeFromLeft (10);
            gs.setBounds (line);
        }
        chooser->setBounds (r);
    }

    bool port() { auto* t = w.track(); return t != nullptr && t->usesMidiOutput(); }

    std::unique_ptr<InstrumentChooser> chooser;
    juce::Label programL, bankL;
    juce::ComboBox program;
    juce::Slider bank;
    juce::ToggleButton gs { txt ("Bank Select GS") };
    bool programIsDrums = false, laidOutForPort = false;
};

//==============================================================================
/** Un teclado de la lista: su casilla, su piloto (encendido mientras se toca), el nombre que le ha puesto el
    usuario (con el suyo al lado, apagado) y el lápiz para cambiarlo. */
class KeyboardRow : public juce::Component
{
public:
    KeyboardRow (const juce::StringArray& itsPorts, bool isConnected) : ports (itsPorts), device (itsPorts[0]), connected (isConnected)
    {
        addAndMakeVisible (tick);
        pencil.setTooltip (txt ("Ponerle otro nombre (en blanco: el suyo)"));
        pencil.onClick = [this] { startEdit(); };
        addAndMakeVisible (pencil);
    }

    std::function<void (const juce::String&)> onAlias;
    juce::ToggleButton tick;
    const juce::StringArray ports; // por los que entra (casi siempre, uno)
    const juce::String device;

    /** La otra pista que toca, si toca otra. */
    void setElsewhere (const juce::String& where)
    {
        if (std::exchange (elsewhere, where) != where) repaint();
    }

    void setAlias (const juce::String& a)
    {
        alias = a;
        tick.setTitle (alias.isNotEmpty() ? alias : device); // (lectores de pantalla)
        repaint();
    }

    /** Lo que ha llegado de él hasta ahora y si tiene teclas apretadas. */
    void activity (int count, bool held)
    {
        const auto now = juce::Time::getMillisecondCounter();
        if (lastCount >= 0 && count != lastCount)
            litUntil = now + 140;
        lastCount = count;
        if (const bool on = held || now < litUntil; on != lit)
        {
            lit = on;
            repaint();
        }
    }

    void paint (juce::Graphics& g) override
    {
        const auto dot = juce::Rectangle<float> (10.0f, 10.0f).withCentre ({ 34.0f, (float) getHeight() * 0.5f });
        const auto on = juce::Colour (0xff3cff5a), off = juce::Colour (0xff1d3a22);
        if (lit)
        {
            g.setColour (on.withAlpha (0.35f));
            g.fillEllipse (dot.expanded (3.0f));
        }
        g.setColour (lit ? on : off.withAlpha (connected ? 1.0f : 0.35f));
        g.fillEllipse (dot);
        g.setColour (style::fieldInk().withAlpha (0.6f));
        g.drawEllipse (dot, 0.8f);
        if (editor != nullptr)
            return;
        const auto ink = style::fieldInk(); // (la lista es un campo: con su letra, no con la de la ventana)
        auto r = getLocalBounds().withTrimmedLeft (46).withTrimmedRight (26);
        const juce::Font font (juce::FontOptions (14.0f));
        const auto name = alias.isNotEmpty() ? alias : device;
        g.setColour (ink.withMultipliedAlpha (connected ? 1.0f : 0.6f));
        g.setFont (font);
        g.drawText (name, r, juce::Justification::centredLeft);
        r.removeFromLeft (juce::roundToInt (juce::GlyphArrangement::getStringWidth (font, name)) + 8);
        juce::String aside (alias.isNotEmpty() ? device : juce::String());
        int own = 1; // (los puertos del propio aparato se cuentan; los de otro, por su nombre)
        for (int i = 1; i < ports.size(); ++i)
            if (ports[i].startsWith (device + " (puerto ")) ++own;
            else aside << (aside.isEmpty() ? "+ " : " + ") << ports[i];
        if (own > 1) aside << (aside.isEmpty() ? "" : ", ") << own << txt (" puertos");
        if (! connected) aside << (aside.isEmpty() ? "" : ", ") << txt ("no conectado");
        if (elsewhere.isNotEmpty()) aside << (aside.isEmpty() ? "" : ", ") << txt ("ahora en ") << elsewhere;
        if (aside.isNotEmpty() && r.getWidth() > 20)
        {
            g.setColour (ink.withMultipliedAlpha (0.55f));
            g.setFont (juce::FontOptions (12.0f));
            g.drawText (aside, r, juce::Justification::centredLeft);
        }
    }

    void resized() override
    {
        tick.setBounds (0, 0, 24, getHeight());
        pencil.setBounds (getWidth() - 24, 0, 24, getHeight());
        if (editor != nullptr)
            editor->setBounds (getLocalBounds().withTrimmedLeft (44).withTrimmedRight (26).reduced (0, 1));
    }

    // El nombre es también la casilla
    void mouseUp (const juce::MouseEvent& e) override
    {
        if (e.mouseWasClicked() && e.getNumberOfClicks() == 1 && e.x > 42 && tick.isEnabled())
            tick.triggerClick();
    }

private:
    struct Pencil : juce::Button
    {
        Pencil() : juce::Button (txt ("Cambiar el nombre")) {}
        void paintButton (juce::Graphics& g, bool over, bool down) override
        {
            // Un lápiz inclinado: el cuerpo, la punta y la goma
            juce::Path p;
            p.addRectangle (-2.0f, -5.0f, 4.0f, 8.5f);
            p.addTriangle (-2.0f, 4.5f, 2.0f, 4.5f, 0.0f, 8.0f);
            p.addRectangle (-2.0f, -8.0f, 4.0f, 2.0f);
            g.setColour (style::fieldInk().withMultipliedAlpha (down ? 1.0f : over ? 0.9f : 0.5f));
            g.fillPath (p, juce::AffineTransform::rotation (juce::MathConstants<float>::pi * 0.25f)
                               .translated (getLocalBounds().toFloat().getCentre()));
        }
    };

    void startEdit()
    {
        editor = std::make_unique<juce::TextEditor>();
        editor->setText (alias.isNotEmpty() ? alias : device, false);
        editor->setInputRestrictions (60);
        editor->onReturnKey = [this] { finishEdit (true); };
        editor->onEscapeKey = [this] { finishEdit (false); };
        editor->onFocusLost = [this] { finishEdit (true); };
        addAndMakeVisible (*editor);
        resized();
        editor->grabKeyboardFocus();
        editor->selectAll();
        repaint();
    }

    void finishEdit (bool keep)
    {
        if (editor == nullptr)
            return;
        auto text = editor->getText().trim();
        // (fuera del aviso del propio campo antes de quitarlo)
        std::shared_ptr<juce::TextEditor> old (editor.release());
        old->onFocusLost = nullptr;
        old->setVisible (false);
        juce::MessageManager::callAsync ([old] {});
        if (keep)
        {
            if (text == device) text.clear();
            setAlias (text);
            if (onAlias) onAlias (text);
        }
        repaint();
    }

    const bool connected;
    juce::String alias, elsewhere;
    Pencil pencil;
    std::unique_ptr<juce::TextEditor> editor;
    int lastCount = -1;
    juce::uint32 litUntil = 0;
    bool lit = false;
};

//==============================================================================
struct PlayPage : public TrackWindow::Page,
                  private juce::Timer
{
    explicit PlayPage (TrackWindow& tw) : Page (tw, TrackSettings::Play, txt ("Tocar y grabar"))
    {
        setupLabel (keyboardsL, txt ("Qué teclados escucha"), 13.0f, true);
        setupLabel (channelL, txt ("Suena por el canal"));
        setupLabel (channelText, {});
        setupNote (hint, {});
        setupNote (noDevices, txt ("(no hay teclados MIDI conectados)"));
        setupLabel (shiftL, txt ("Transposición de lo que se toca"), 13.0f, true);
        setupLabel (octavesL, txt ("Octavas"));
        setupLabel (semitonesL, txt ("Semitonos"));
        setupNote (shiftNote, {});
        for (auto* l : { &keyboardsL, &channelL, &channelText, &hint, &shiftL, &octavesL, &semitonesL, &shiftNote })
            addAndMakeVisible (l);
        for (int i = 4; i >= -4; --i)   octaves.addItem (i > 0 ? "+" + juce::String (i) : juce::String (i), i + 5);
        for (int i = 11; i >= -11; --i) semitones.addItem (i > 0 ? "+" + juce::String (i) : juce::String (i), i + 12);
        octaves.onChange = semitones.onChange = [this]
        {
            w.edit ([this] (Track& t) { t.inputOctaves = octaves.getSelectedId() - 5; t.inputSemitones = semitones.getSelectedId() - 12; });
        };
        shiftButton.onClick = [this] { if (w.host.inputSettings) w.host.inputSettings(); };
        for (auto* c : std::initializer_list<juce::Component*> { &octaves, &semitones, &shiftButton })
            addAndMakeVisible (c);
        addChildComponent (noDevices);
        all.setRadioGroupId (7301);
        some.setRadioGroupId (7301);
        all.onClick = [this]
        {
            choosing = false;
            if (all.getToggleState())
                w.edit ([] (Track& t) { t.midiInputs.clear(); });
            refresh();
        };
        some.onClick = [this]
        {
            // Cuáles, lo dice quien toca (antes se marcaba solo el primero de la lista, que podía ser el de otra pista).
            // Si solo hay uno, ese
            choosing = some.getToggleState();
            if (choosing && toggles.size() == 1)
                w.edit ([ports = toggles[0]->ports] (Track& t) { if (t.midiInputs.isEmpty()) t.midiInputs = ports; });
            refresh();
        };
        addAndMakeVisible (all);
        addAndMakeVisible (some);
        box.setInterceptsMouseClicks (false, true);
        style::markField (box); // (se pinta como una lista: sus casillas, con la letra de los campos)
        addAndMakeVisible (box);
        devicesButton.setTooltip (txt ("Qué entradas MIDI se usan y qué llega de cada una (Configuración › Audio y dispositivos)"));
        devicesButton.onClick = [this] { if (w.host.midiDevices) w.host.midiDevices(); };
        addAndMakeVisible (devicesButton);
        refresh();
        startTimerHz (30);
    }

    void timerCallback() override
    {
        if (isShowing() && w.host.inputActivity)
            for (auto* row : toggles)
            {
                int total = 0;
                bool any = false;
                for (auto& port : row->ports)
                {
                    const auto [count, held] = w.host.inputActivity (port);
                    total += count;
                    any = any || held;
                }
                row->activity (total, any);
            }
        // Se acaba de saber que dos puertos son el mismo teclado: en una sola línea
        if (isShowing() && ++ticks % 10 == 0 && groupsOf (devices) != groups)
            refresh();
    }

    /** Los puertos, juntos los del mismo teclado: un texto por línea de la lista. */
    juce::StringArray groupsOf (const juce::StringArray& shown) const
    {
        juce::StringArray out, seen;
        for (auto& d : shown)
        {
            if (seen.contains (d)) continue;
            juce::StringArray ports (d);
            if (w.host.portsOf)
                for (auto& p : w.host.portsOf (d))
                    if (shown.contains (p) && ! seen.contains (p)) ports.addIfNotAlreadyThere (p);
            seen.addArray (ports);
            out.add (ports.joinIntoString ("\n"));
        }
        return out;
    }

    void refresh() override
    {
        auto* t = w.track();
        if (t == nullptr) return;
        // Los conectados y, si alguno elegido no lo está, también ese
        juce::StringArray shown (w.host.inputDevices ? w.host.inputDevices() : juce::StringArray());
        juce::StringArray connected (shown);
        for (auto& d : t->midiInputs)
            // (un puerto con el nombre que le daba el sistema, si está el aparato: ya va con él)
            if (! d.startsWith ("MIDIIN") || std::none_of (t->midiInputs.begin(), t->midiInputs.end(), [&d] (const auto& o) { return o != d && ! o.startsWith ("MIDIIN") && MidiKeyboards::modelOf (o) == MidiKeyboards::modelOf (d); }))
                shown.addIfNotAlreadyThere (d);
        if (const auto now = groupsOf (shown); shown != devices || connected != connectedDevices || now != groups)
        {
            devices = shown;
            connectedDevices = connected;
            groups = now;
            toggles.clear();
            for (auto& group : groups)
            {
                const auto ports = juce::StringArray::fromLines (group);
                auto* b = toggles.add (new KeyboardRow (ports, std::any_of (ports.begin(), ports.end(), [&] (const auto& p) { return connected.contains (p); })));
                b->tick.onClick = [this, ports, b]
                {
                    const bool on = b->tick.getToggleState();
                    choosing = ticked = true; // (sin ninguno marcado, sigue en «Solo estos»)
                    w.edit ([ports, on] (Track& t) { for (auto& p : ports) if (on) t.midiInputs.addIfNotAlreadyThere (p); else t.midiInputs.removeString (p); });
                    juce::MessageManager::callAsync ([safe = juce::Component::SafePointer<PlayPage> (this)] { if (safe != nullptr) safe->refresh(); });
                };
                if (w.host.inputAlias) b->setAlias (w.host.inputAlias (ports[0]));
                b->onAlias = [this, d = ports[0]] (const juce::String& alias) { if (w.host.setInputAlias) w.host.setInputAlias (d, alias); };
                box.addAndMakeVisible (b);
            }
            resized();
        }
        const bool own = ! t->midiInputs.isEmpty();
        if (wasOwn && ! own && ! ticked) choosing = false; // (restablecida, descartada)
        wasOwn = own;
        ticked = false;
        all.setToggleState (! own && ! choosing, juce::dontSendNotification);
        some.setToggleState (own || choosing, juce::dontSendNotification);
        some.setEnabled (! devices.isEmpty());
        noDevices.setVisible (devices.isEmpty());
        for (auto* row : toggles)
        {
            const bool here = std::any_of (row->ports.begin(), row->ports.end(), [t] (const auto& p) { return t->midiInputs.contains (p); });
            row->tick.setToggleState (here, juce::dontSendNotification);
            row->setElsewhere (here ? juce::String() : w.trackListeningTo (row->ports));
        }
        octaves.setSelectedId (t->inputOctaves + 5, juce::dontSendNotification);
        semitones.setSelectedId (t->inputSemitones + 12, juce::dontSendNotification);
        for (auto* c : std::initializer_list<juce::Component*> { &octaves, &semitones, &octavesL, &semitonesL })
            c->setEnabled (t->transposesInput());
        shiftNote.setText (t->transposesInput() ? txt ("Suena y se escribe ya transpuesto. Se suma a la transposición del teclado, si tiene.")
                                                : txt ("En una pista de percusión cada tecla es un sonido: no se transpone."), juce::dontSendNotification);
        channelText.setText (juce::String (t->channel) + (t->channel == 10 ? txt (" (percusión)") : juce::String())
                             + txt (", el de la pista (abajo), sea cual sea el del teclado"), juce::dontSendNotification);
        hint.setText (own ? txt ("Esta pista suena y graba solo con esos teclados, esté elegida o no, y ellos no tocan ninguna otra. Un teclado "
                                 "que se marca aquí deja la pista que tuviera. Si alguna pista tiene Rec, solo graban las que lo tienen.")
                      : choosing ? txt ("Marca el teclado de esta pista: al tocar una tecla se enciende su piloto. Si toca otra pista, deja aquella.")
                                 : txt ("Lo que se toca va a la pista elegida, menos lo de los teclados que tienen la suya. Con «Solo estos», esta "
                                        "pista suena solo con ellos, esté elegida o no."),
                      juce::dontSendNotification);
    }

    void layout (juce::Rectangle<int> r) override
    {
        auto head = r.removeFromTop (26);
        devicesButton.setBounds (head.removeFromRight (140));
        keyboardsL.setBounds (head);
        r.removeFromTop (4);
        all.setBounds (r.removeFromTop (24));
        some.setBounds (r.removeFromTop (24));
        const int rows = juce::jmax (1, juce::jmin (10, toggles.size()));
        auto list = r.removeFromTop (rows * 24 + 8);
        box.setBounds (list.withTrimmedLeft (24).withWidth (juce::jmin (480, list.getWidth() - 24)));
        noDevices.setBounds (list.withTrimmedLeft (28).removeFromTop (24));
        auto inside = box.getLocalBounds().reduced (6, 4);
        for (auto* b : toggles)
            b->setBounds (inside.removeFromTop (24));
        r.removeFromTop (12);
        auto line = r.removeFromTop (24);
        channelL.setBounds (line.removeFromLeft (150));
        channelText.setBounds (line);
        r.removeFromTop (12);
        auto shiftHead = r.removeFromTop (26);
        shiftButton.setBounds (shiftHead.removeFromRight (140));
        shiftL.setBounds (shiftHead);
        r.removeFromTop (2);
        auto shiftLine = r.removeFromTop (26);
        octavesL.setBounds (shiftLine.removeFromLeft (64));
        octaves.setBounds (shiftLine.removeFromLeft (80).reduced (0, 1));
        shiftLine.removeFromLeft (18);
        semitonesL.setBounds (shiftLine.removeFromLeft (80));
        semitones.setBounds (shiftLine.removeFromLeft (80).reduced (0, 1));
        shiftNote.setBounds (r.removeFromTop (24));
        r.removeFromTop (10);
        hint.setBounds (r.removeFromTop (64));
    }

    void paint (juce::Graphics& g) override
    {
        if (! devices.isEmpty())
        {
            g.setColour (style::field());
            g.fillRect (box.getBounds());
            g.setColour (juce::Colour (0xff8797a9));
            g.drawRect (box.getBounds(), 1);
        }
    }

    juce::Label keyboardsL, channelL, channelText, hint, noDevices, shiftL, octavesL, semitonesL, shiftNote;
    juce::ComboBox octaves, semitones;
    juce::TextButton shiftButton { txt ("Los teclados...") };
    juce::TextButton devicesButton { txt ("Aparatos MIDI...") };
    juce::ToggleButton all { txt ("Todos (lo que se toca va a la pista elegida)") },
                       some { txt ("Solo estos, siempre a esta pista:") };
    juce::Component box;
    juce::OwnedArray<KeyboardRow> toggles;
    juce::StringArray devices, connectedDevices, groups;
    bool choosing = false; // «Solo estos», sin haber marcado todavía ninguno
    bool ticked = false, wasOwn = false;
    int ticks = 0;
};

//==============================================================================
struct PerformancePage : public TrackWindow::Page
{
    explicit PerformancePage (TrackWindow& tw) : Page (tw, TrackSettings::Performance, txt ("Interpretación"))
    {
        setupNote (intro, txt ("Cómo suenan las notas escritas: la fuerza de cada una sale de las dinámicas y de estos ajustes."));
        setupLabel (accentsL, txt ("Acentos del compás"));
        setupLabel (refL, txt ("Fuerza de referencia"));
        setupLabel (dynL, txt ("Sus dinámicas"));
        setupNote (refNote, {});
        for (auto* l : { &intro, &accentsL, &refL, &dynL, &refNote })
            addAndMakeVisible (l);

        accents.onChange = [this]
        {
            const int id = accents.getSelectedId();
            if (id > 0) w.edit ([v = id == 1 ? -1 : id == 2 ? 1 : 0] (Track& t) { t.metricAccents = v; });
        };
        accents.setTooltip (txt ("Si al tocar se acentúan los tiempos fuertes del compás en esta pista"));
        addAndMakeVisible (accents);
        howMuch.setTooltip (txt ("Cuánto se acentúa cada tiempo y en qué pistas por defecto (para todas las obras; también en Reproducir › Acentos del compás)"));
        howMuch.onClick = [this] { if (w.host.metricSettings) w.host.metricSettings(); };
        addAndMakeVisible (howMuch);

        ref.setSliderStyle (juce::Slider::LinearHorizontal);
        ref.setTextBoxStyle (juce::Slider::TextBoxRight, false, 44, 20);
        ref.setTooltip (txt ("La fuerza de las notas que suena justo a la dinámica escrita: las más fuertes, algo por encima; las más suaves, por debajo"));
        ref.onValueChange = [this] { w.edit ([v = juce::roundToInt (ref.getValue())] (Track& t) { t.referenceVelocity = v; }); };
        addAndMakeVisible (ref);
        median.setTooltip (txt ("Fijarla en la fuerza más habitual de sus notas (la mediana)"));
        mean.setTooltip (txt ("Fijarla en la media de sus notas"));
        loose.setTooltip (txt ("Sin fijar: la mediana de sus notas en cada momento (se mueve si cambias muchas)"));
        median.onClick = [this] { w.edit ([] (Track& t) { t.referenceVelocity = t.deducedVelocity (false); }); refresh(); };
        mean.onClick = [this] { w.edit ([] (Track& t) { t.referenceVelocity = t.deducedVelocity (true); }); refresh(); };
        loose.onClick = [this] { w.edit ([] (Track& t) { t.referenceVelocity = -1; }); refresh(); };
        for (auto* b : { &median, &mean, &loose })
            addAndMakeVisible (b);

        dynamics.setTooltip (txt ("La mano izquierda de un piano puede seguir las dinámicas de la derecha, escritas una sola vez entre los dos pentagramas"));
        dynamics.onChange = [this]
        {
            const int id = dynamics.getSelectedId();
            if (id <= 0) return;
            uint32_t of = 0;
            if (id >= 2 && id - 2 < (int) w.project.song.tracks.size())
                of = w.project.song.tracks[(size_t) (id - 2)].id;
            w.edit ([of] (Track& t) { t.dynamicsOf = of; });
        };
        addAndMakeVisible (dynamics);
        refresh();
    }

    void refresh() override
    {
        auto* t = w.track();
        if (t == nullptr) return;
        const int mode = w.project.options.metricMode;
        const bool byOptions = mode == 2 || (mode == 1 && t->handWritten());
        accents.clear (juce::dontSendNotification);
        accents.addItem (txt ("Como en las demás (aquí: ") + (byOptions ? txt ("sí") : txt ("no")) + ")", 1);
        accents.addItem (txt ("Sí"), 2);
        accents.addItem (txt ("No"), 3);
        accents.setSelectedId (t->metricAccents < 0 ? 1 : t->metricAccents == 1 ? 2 : 3, juce::dontSendNotification);

        ref.setRange (1.0, juce::jmax (127.0, (double) t->typicalVelocity()), 1.0);
        if (! ref.isMouseButtonDown())
            ref.setValue (t->typicalVelocity(), juce::dontSendNotification);
        ref.setAlpha (t->referenceVelocity > 0 ? 1.0f : 0.6f);
        refNote.setText (t->referenceVelocity > 0
                             ? txt ("Fijada: la que suena justo a la dinámica escrita.")
                             : txt ("Sin fijar: la mediana de sus notas en cada momento (al abrir un MIDI se fija la suya)."),
                         juce::dontSendNotification);

        dynamics.clear (juce::dontSendNotification);
        dynamics.addItem (txt ("Las suyas"), 1);
        int selected = 1;
        const auto& tracks = w.project.song.tracks;
        for (int i = 0; i < (int) tracks.size(); ++i)
        {
            if (tracks[(size_t) i].id == t->id) continue;
            dynamics.addItem (txt ("Las de la pista ") + juce::String (i + 1) + " «" + tracks[(size_t) i].name + "»", i + 2);
            if (tracks[(size_t) i].id == t->dynamicsOf) selected = i + 2;
        }
        dynamics.setSelectedId (selected, juce::dontSendNotification);
    }

    void layout (juce::Rectangle<int> r) override
    {
        intro.setBounds (r.removeFromTop (36));
        r.removeFromTop (8);
        const int labelW = 150;
        auto line = r.removeFromTop (26);
        accentsL.setBounds (line.removeFromLeft (labelW));
        accents.setBounds (line.removeFromLeft (juce::jmin (220, line.getWidth() - 90)));
        line.removeFromLeft (8);
        howMuch.setBounds (line.removeFromLeft (80));
        r.removeFromTop (14);
        line = r.removeFromTop (26);
        refL.setBounds (line.removeFromLeft (labelW));
        ref.setBounds (line);
        r.removeFromTop (4);
        line = r.removeFromTop (26).withTrimmedLeft (labelW);
        median.setBounds (line.removeFromLeft (80));
        line.removeFromLeft (6);
        mean.setBounds (line.removeFromLeft (70));
        line.removeFromLeft (6);
        loose.setBounds (line.removeFromLeft (86));
        r.removeFromTop (2);
        refNote.setBounds (r.removeFromTop (34).withTrimmedLeft (labelW));
        r.removeFromTop (10);
        line = r.removeFromTop (26);
        dynL.setBounds (line.removeFromLeft (labelW));
        dynamics.setBounds (line.removeFromLeft (juce::jmin (300, line.getWidth())));
    }

    juce::Label intro, accentsL, refL, dynL, refNote;
    juce::ComboBox accents, dynamics;
    juce::TextButton howMuch { txt ("Cuánto...") }, median { txt ("Mediana") }, mean { txt ("Media") }, loose { txt ("Sin fijar") };
    juce::Slider ref;
};
} // namespace

//==============================================================================
/** Una sección en la columna de la izquierda: su dibujo, su nombre y ● si tiene cambios sin aplicar. */
class TrackWindow::NavButton : public juce::Button
{
public:
    NavButton (const juce::String& label, Section s) : juce::Button (label), section (s)
    {
        setClickingTogglesState (false);
        setTriggeredOnMouseDown (true);
        // Los dibujos, en 16 x 16 (los del diseño)
        switch (s)
        {
            case Section::General:
                icon.addRoundedRectangle (2.0f, 2.5f, 12.0f, 11.0f, 1.5f);
                icon.startNewSubPath (5.0f, 6.0f); icon.lineTo (11.0f, 6.0f);
                icon.startNewSubPath (5.0f, 9.0f); icon.lineTo (9.0f, 9.0f);
                break;
            case Section::Instrument:
                icon.addRoundedRectangle (1.5f, 4.0f, 13.0f, 8.0f, 1.0f);
                for (float x : { 5.0f, 8.0f, 11.0f }) { icon.startNewSubPath (x, 4.0f); icon.lineTo (x, 9.0f); }
                break;
            case Section::Play:
                icon.addEllipse (2.5f, 2.5f, 11.0f, 11.0f);
                dot = true;
                break;
            case Section::Performance:
                icon.startNewSubPath (2.0f, 12.0f);
                icon.cubicTo (5.0f, 4.0f, 7.0f, 4.0f, 8.0f, 8.0f);
                icon.cubicTo (9.0f, 12.0f, 11.0f, 12.0f, 14.0f, 4.0f);
                break;
            case Section::numSections: break;
        }
    }
    const Section section;
    bool pending = false;

    void paintButton (juce::Graphics& g, bool over, bool down) override
    {
        auto r = getLocalBounds().toFloat();
        const bool on = getToggleState();
        const auto bg = on ? style::selectionColour() : style::windowFace().darker (0.06f);
        if (on || over)
        {
            g.setColour (on ? bg : ink().withAlpha (down ? 0.14f : 0.07f));
            g.fillRoundedRectangle (r, 3.0f);
        }
        const auto fg = on ? style::readable (juce::Colours::white, bg) : ink();
        auto content = getLocalBounds().reduced (10, 0);
        auto iconArea = content.removeFromLeft (16).withSizeKeepingCentre (16, 16).toFloat();
        content.removeFromLeft (10);
        g.setColour (fg);
        g.strokePath (icon, juce::PathStrokeType (1.4f), juce::AffineTransform::translation (iconArea.getX(), iconArea.getY()));
        if (dot)
            g.fillEllipse (iconArea.getX() + 8.0f - 2.2f, iconArea.getY() + 8.0f - 2.2f, 4.4f, 4.4f);
        if (pending)
        {
            auto mark = content.removeFromRight (14).toFloat().withSizeKeepingCentre (9.0f, 9.0f);
            g.setColour (on ? juce::Colour (0xffffd166) : juce::Colour (0xffd08a00));
            g.fillEllipse (mark);
        }
        g.setColour (fg);
        g.setFont (juce::FontOptions (13.5f, on ? juce::Font::bold : juce::Font::plain));
        g.drawText (getButtonText(), content, juce::Justification::centredLeft, true);
    }
private:
    juce::Path icon;
    bool dot = false;
};

//==============================================================================
TrackWindow::TrackWindow (Project& p, Host h, uint32_t id, Section first)
    : project (p), host (std::move (h)), trackId (id), openedToChoose (first == Section::Instrument)
{
    if (auto* t = track())
        base = TrackSettings::of (*t);

    const char* names[] = { "General", "Instrumento", "Tocar y grabar", "Interpretaci\xc3\xb3n" };
    for (int s = 0; s < TrackSettings::numSections; ++s)
    {
        auto* b = nav.add (new NavButton (txt (names[s]), (Section) s));
        b->onClick = [this, s] { showSection ((Section) s); };
        addAndMakeVisible (b);
    }
    pages[TrackSettings::General] = std::make_unique<GeneralPage> (*this);
    pages[TrackSettings::Instrument] = std::make_unique<InstrumentPage> (*this);
    pages[TrackSettings::Play] = std::make_unique<PlayPage> (*this);
    pages[TrackSettings::Performance] = std::make_unique<PerformancePage> (*this);
    for (auto& pg : pages)
        addChildComponent (*pg);

    // La tira del mezclador de la pista (lo de la mezcla va al momento, como en el mezclador). Lo que
    // abriría otra vez esta ventana o tocaría otras pistas, aquí lleva a su sección o no hace nada.
    host.mixer.select = nullptr;
    host.mixer.showInScore = nullptr;
    host.mixer.trackMenu = nullptr;
    host.mixer.isHueWheel = nullptr;
    host.mixer.isHueResetWheel = nullptr;
    host.mixer.trackSettings = [this] (int) { showSection (Section::General); };
    host.mixer.instrumentMenu = [this] (int, bool) { showSection (Section::Instrument); };
    const int index = project.song.indexOfTrack (trackId);
    strip = std::make_unique<MixerStrip> (project, host.mixer, juce::jmax (0, index));
    strip->embedded = true;
    addAndMakeVisible (*strip);
    strip->refresh();

    okButton.setButtonText (txt ("Aceptar"));
    cancelButton.setButtonText (txt ("Cancelar"));
    applyButton.setButtonText (txt ("Aplicar"));
    okButton.setTooltip (txt ("Aplicar los cambios y cerrar"));
    cancelButton.setTooltip (txt ("Cerrar sin aplicar: lo cambiado vuelve a como estaba (la mezcla no: va al momento)"));
    applyButton.setTooltip (txt ("Aplicar los cambios sin cerrar (se pueden deshacer luego con Ctrl+Z)"));
    okButton.onClick = [this] { apply(); close(); };
    cancelButton.onClick = [this] { discard(); close(); };
    applyButton.onClick = [this] { apply(); };
    for (auto* b : { &okButton, &cancelButton, &applyButton })
        addAndMakeVisible (b);

    setupLabel (channelLabel, txt ("Canal"));
    channelLabel.setJustificationType (juce::Justification::centredRight);
    addAndMakeVisible (channelLabel);
    for (int c = 1; c <= 16; ++c)
        channel.addItem (juce::String (c) + (c == 10 ? txt (" (percusión)") : juce::String()), c);
    channel.setTooltip (txt ("El canal MIDI de la pista: por él suena (el 10, batería) y por él se toca lo que llega de los teclados"));
    channel.onChange = [this]
    {
        const int c = channel.getSelectedId();
        if (c <= 0) return;
        edit ([c] (Track& t)
        {
            Project::setTrackChannel (t, c); // (en el 10, su pentagrama de percusión)
            if (c == 10) t.program = validDrumKit (t.program); // en el 10, un juego de batería
        });
        refreshPages();
    };
    addAndMakeVisible (channel);
    refreshChannel();

    project.addChangeListener (this);
    startTimerHz (30);
    setSize (760, 600);
    showSection (first);
    updateMarkers();
}

TrackWindow::~TrackWindow()
{
    stopTimer();
    project.removeChangeListener (this);
    for (auto& pg : pages)
        pg.reset(); // (antes que la tira y la ventana: sus botones llaman a esta)
}

TrackWindow* TrackWindow::show (Project& project, Host host, int trackIndex, Section first, juce::Component* centreAround)
{
    if (trackIndex < 0 || trackIndex >= (int) project.song.tracks.size())
        return nullptr;
    const auto& t = project.song.tracks[(size_t) trackIndex];
    auto* w = new TrackWindow (project, std::move (host), t.id, first);
    juce::DialogWindow::LaunchOptions o;
    o.content.setOwned (w);
    o.dialogTitle = txt ("Pista ") + juce::String (trackIndex + 1) + txt (" \xc2\xb7 ") + t.name;
    o.dialogBackgroundColour = style::windowBackground();
    o.escapeKeyTriggersCloseButton = true;
    o.useNativeTitleBar = false;
    o.resizable = true;
    o.componentToCentreAround = centreAround;
    if (auto* dw = style::launchDialog (o))
        dw->setResizeLimits (juce::jmin (660, dw->getWidth()), juce::jmin (520, dw->getHeight()), 1600, 1200);
    return w;
}

Track* TrackWindow::track()
{
    return project.song.findTrack (trackId);
}

void TrackWindow::showSection (Section s)
{
    current = s;
    for (int i = 0; i < TrackSettings::numSections; ++i)
    {
        nav[i]->setToggleState (i == (int) s, juce::dontSendNotification);
        pages[(size_t) i]->setVisible (i == (int) s);
    }
    pages[(size_t) s]->refresh();
    resized();
    repaint();
    if (s == Section::Instrument)
        static_cast<InstrumentPage*> (pages[(size_t) s].get())->chooser->takeFocus();
}

bool TrackWindow::keyPressed (const juce::KeyPress& key)
{
    // En Instrumento, lo que se teclea busca, esté donde esté el cursor
    return current == Section::Instrument
           && static_cast<InstrumentPage*> (pages[TrackSettings::Instrument].get())->chooser->keyPressed (key);
}

void TrackWindow::showInstrumentKind (TrackActions::InstrumentKind k)
{
    showSection (Section::Instrument);
    static_cast<InstrumentPage*> (pages[TrackSettings::Instrument].get())->chooser->showKind (k);
}

void TrackWindow::instrumentChosen()
{
    if (openedToChoose && ! hasChanges())
        juce::MessageManager::callAsync ([safe = juce::Component::SafePointer<TrackWindow> (this)] { if (safe != nullptr) safe->close(); });
}

void TrackWindow::devicesChanged()
{
    pages[(size_t) current]->refresh(); // (las demás, al enseñarlas)
}

void TrackWindow::pickColour()
{
    showSection (Section::General);
    auto* page = static_cast<GeneralPage*> (pages[TrackSettings::General].get());
    juce::CallOutBox::launchAsynchronously (std::make_unique<ColourPick> (*this), page->other.getScreenBounds(), nullptr);
}

juce::String TrackWindow::trackListeningTo (const juce::StringArray& ports) const
{
    for (size_t i = 0; i < project.song.tracks.size(); ++i)
        if (const auto& t = project.song.tracks[i]; t.id != trackId)
            for (auto& p : ports)
                if (t.midiInputs.contains (p))
                    return juce::String ((int) i + 1) + " - " + t.name;
    return {};
}

void TrackWindow::edit (const std::function<void (Track&)>& fn)
{
    auto* t = track();
    if (t == nullptr)
        return;
    const auto before = TrackSettings::of (*t);
    fn (*t);
    if (TrackSettings::of (*t) == before)
        return;
    if (t->midiInputs != before.midiInputs)
        t->claimsInputs = true; // (sus teclados, suyos ya, aunque los tenga otra: se quitan de allí al aplicar)
    if (host.changed)
        host.changed (trackId, before);
    updateMarkers();
}

void TrackWindow::definitive (const std::function<void()>& fn)
{
    auto* t = track();
    if (t == nullptr)
    {
        fn();
        return;
    }
    // Se hace (y se guarda para deshacer) sobre lo de antes de esta ventana; luego vuelve lo cambiado
    // aquí, con lo que haya cambiado eso encima
    const auto mine = TrackSettings::of (*t);
    const bool claims = std::exchange (t->claimsInputs, false);
    base.applyTo (*t);
    fn();
    t = track();
    if (t == nullptr)
        return;
    const auto after = TrackSettings::of (*t);
    auto merged = mine;
    merged.takeChanges (base, after);
    base = after;
    merged.applyTo (*t);
    t->claimsInputs = claims;
    if (host.changed)
        host.changed (trackId, after);
    updateMarkers();
}

bool TrackWindow::hasChanges()
{
    auto* t = track();
    return t != nullptr && TrackSettings::of (*t) != base;
}

void TrackWindow::apply()
{
    auto* t = track();
    if (t == nullptr)
        return;
    auto now = TrackSettings::of (*t);
    if (now.name.trim().isEmpty())
        now.name = base.name; // sin nombre no se queda
    if (now == base)
    {
        base.applyTo (*t);
        updateMarkers();
        return;
    }
    // Un paso de deshacer: con lo de antes, y encima lo nuevo
    base.applyTo (*t);
    t->claimsInputs = false;
    project.checkpoint();
    t = track();
    now.applyTo (*t);
    if (now.midiInputs != base.midiInputs) // un teclado, una pista: el que se pone en esta deja la que tuviera
        for (auto& device : now.midiInputs)
            for (auto& port : host.portsOf ? host.portsOf (device) : juce::StringArray (device))
                for (auto& other : project.song.tracks)
                    if (other.id != trackId)
                        other.midiInputs.removeString (port);
    base = now;
    project.notifyChanged(); // (cambia la obra)
    updateMarkers();
}

void TrackWindow::discard()
{
    auto* t = track();
    if (t == nullptr)
        return;
    const auto now = TrackSettings::of (*t);
    if (now == base)
        return;
    base.applyTo (*t);
    t->claimsInputs = false;
    if (host.changed)
        host.changed (trackId, now);
    updateMarkers();
    refreshPages();
}

void TrackWindow::close()
{
    closing = true;
    if (auto* dw = findParentComponentOfClass<juce::DialogWindow>())
        dw->exitModalState (0);
}

bool TrackWindow::tryToClose()
{
    if (closing || ! hasChanges())
        return true;
    const int choice = host.closeChoice ? host.closeChoice() : 0;
    if (choice == 1) { apply(); return true; }
    if (choice == 2) { discard(); return true; }
    askBeforeClosing();
    return false;
}

void TrackWindow::askBeforeClosing()
{
    struct Question : public juce::Component
    {
        Question()
        {
            setupLabel (text, txt ("Hay cambios en esta pista sin aplicar. ¿Qué hago con ellos?"), 14.0f);
            addAndMakeVisible (text);
            always.setTooltip (txt ("Se cambia en Configuración › Edición"));
            addAndMakeVisible (always);
            applyB.onClick = [this] { finish (1); };
            discardB.onClick = [this] { finish (2); };
            keepB.onClick = [this] { finish (0); };
            for (auto* b : { &applyB, &discardB, &keepB })
                addAndMakeVisible (b);
            setSize (480, 128);
        }
        void paint (juce::Graphics& g) override { style::fillSurface (g, style::windowFace(), getLocalBounds()); }
        void resized() override
        {
            auto r = getLocalBounds().reduced (16, 12);
            text.setBounds (r.removeFromTop (24));
            r.removeFromTop (4);
            always.setBounds (r.removeFromTop (24));
            auto buttons = r.removeFromBottom (30);
            keepB.setBounds (buttons.removeFromRight (140));
            buttons.removeFromRight (8);
            discardB.setBounds (buttons.removeFromRight (100));
            buttons.removeFromRight (8);
            applyB.setBounds (buttons.removeFromRight (100));
        }
        void finish (int choice)
        {
            const auto cb = done;
            const bool remember = always.getToggleState() && choice != 0;
            if (auto* dw = findParentComponentOfClass<juce::DialogWindow>())
                dw->exitModalState (0);
            if (cb) cb (choice, remember);
        }
        juce::Label text;
        juce::ToggleButton always { txt ("Hacer esto siempre de aquí en adelante") };
        juce::TextButton applyB { txt ("Aplicar") }, discardB { txt ("Descartar") }, keepB { txt ("Seguir editando") };
        std::function<void (int, bool)> done;
    };
    auto* q = new Question();
    q->done = [safe = juce::Component::SafePointer<TrackWindow> (this)] (int choice, bool remember)
    {
        if (safe == nullptr || choice == 0)
            return;
        if (remember && safe->host.setCloseChoice)
            safe->host.setCloseChoice (choice);
        if (choice == 1) safe->apply();
        else safe->discard();
        safe->close();
    };
    juce::DialogWindow::LaunchOptions o;
    o.content.setOwned (q);
    o.dialogTitle = txt ("Cambios sin aplicar");
    o.dialogBackgroundColour = style::windowBackground();
    o.escapeKeyTriggersCloseButton = true; // (Esc o la X: seguir editando)
    o.useNativeTitleBar = false;
    o.resizable = false;
    o.componentToCentreAround = this;
    style::launchDialog (o);
}

bool TrackWindow::allowsWindow (const juce::Component& topLevel)
{
    return host.isTrackWindow && host.isTrackWindow (trackId, topLevel);
}

void TrackWindow::updateMarkers()
{
    auto* t = track();
    if (t == nullptr)
        return;
    const auto now = TrackSettings::of (*t);
    for (int s = 0; s < TrackSettings::numSections; ++s)
    {
        const bool pending = ! now.sameIn ((Section) s, base);
        if (nav[s]->pending != pending)
        {
            nav[s]->pending = pending;
            nav[s]->repaint();
        }
        pages[(size_t) s]->setChanged (pending);
    }
    applyButton.setEnabled (now != base);
}

void TrackWindow::soundsChanged()
{
    if (auto* page = static_cast<InstrumentPage*> (pages[TrackSettings::Instrument].get()))
    {
        page->chooser->refresh(); // (con otro SF2, otra lista)
        page->chooser->refreshStatus();
    }
}

void TrackWindow::refreshChannel()
{
    if (auto* t = track())
        channel.setSelectedId (t->channel, juce::dontSendNotification);
}

void TrackWindow::refreshPages()
{
    refreshChannel();
    if (auto* t = track())
        if (auto* dw = findParentComponentOfClass<juce::DialogWindow>())
            dw->setName (txt ("Pista ") + juce::String (project.song.indexOfTrack (trackId) + 1) + txt (" \xc2\xb7 ") + t->name);
    pages[(size_t) current]->refresh();
}

void TrackWindow::changeListenerCallback (juce::ChangeBroadcaster*)
{
    if (track() == nullptr)
    {
        // La pista ya no está (no debería pasar con la ventana abierta)
        closing = true;
        close();
        return;
    }
    refreshPages();
    strip->refresh();
    updateMarkers();
}

void TrackWindow::timerCallback()
{
    if (! focusGiven && isShowing()) // (al crearse aún no se ve, y el teclado se queda en el marco)
    {
        focusGiven = true;
        if (current == Section::Instrument)
            static_cast<InstrumentPage*> (pages[TrackSettings::Instrument].get())->chooser->takeFocus();
    }
    strip->updateMeter();
}

//==============================================================================
void TrackWindow::paint (juce::Graphics& g)
{
    style::fillSurface (g, style::windowFace(), getLocalBounds());
    // La columna de las secciones, un poco más oscura
    g.setColour (juce::Colours::black.withAlpha (0.06f));
    g.fillRect (navArea);
    g.setColour (juce::Colours::black.withAlpha (0.25f));
    g.drawVerticalLine (navArea.getRight(), (float) navArea.getY(), (float) navArea.getBottom());
    g.drawHorizontalLine (footer.getY(), 0.0f, (float) getWidth());
    // El marco de la tira
    g.setColour (juce::Colours::black.withAlpha (0.08f));
    g.fillRoundedRectangle (stripFrame.toFloat(), 3.0f);
    g.setColour (juce::Colours::black.withAlpha (0.3f));
    g.drawRoundedRectangle (stripFrame.toFloat().reduced (0.5f), 3.0f, 1.0f);
}

void TrackWindow::resized()
{
    auto r = getLocalBounds();
    footer = r.removeFromBottom (44);
    navArea = r.removeFromLeft (196);
    {
        auto f = footer.reduced (10, 7);
        applyButton.setBounds (f.removeFromRight (96));
        f.removeFromRight (6);
        cancelButton.setBounds (f.removeFromRight (96));
        f.removeFromRight (6);
        okButton.setBounds (f.removeFromRight (96));
        f.removeFromRight (14);
        channel.setBounds (f.removeFromRight (124));
        f.removeFromRight (6);
        channelLabel.setBounds (f.removeFromRight (46));
    }
    {
        auto n = navArea.reduced (6, 6);
        for (auto* b : nav)
        {
            b->setBounds (n.removeFromTop (32));
            n.removeFromTop (2);
        }
        n.removeFromTop (6);
        stripFrame = n;
        // La tira entera, todo lo grande que quepa en su marco, a lo ancho y a lo alto (si no llega a lo ancho, centrada)
        auto inner = stripFrame.reduced (3);
        const float scale = juce::jmin ((float) inner.getWidth() / (float) MixerStrip::width, (float) inner.getHeight() / (float) MixerStrip::fullHeight);
        inner = inner.withSizeKeepingCentre (juce::roundToInt (scale * (float) MixerStrip::width), inner.getHeight());
        const int h = juce::roundToInt ((float) inner.getHeight() / scale);
        strip->setTransform ({});
        strip->setBounds (0, 0, MixerStrip::width, h);
        strip->setTransform (juce::AffineTransform::scale (scale).translated ((float) inner.getX(), (float) inner.getY()));
    }
    const auto pageArea = r.reduced (12, 8);
    for (auto& pg : pages)
        pg->setBounds (pageArea);
}
} // namespace ss
