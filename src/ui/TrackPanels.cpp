// TrackPanels.cpp
#include "TrackPanels.h"
#include "Shortcuts.h"
#include "Style.h"
#include <juce_audio_basics/juce_audio_basics.h>

namespace ss
{
namespace
{
const juce::Colour face { 0xffd4d0c8 };

using style::bevel;

/** Medidor de LEDs vertical, como el de cada pista en Midisoft. */
void drawLeds (juce::Graphics& g, juce::Rectangle<float> r, float level, bool enabled)
{
    const int segments = 8;
    const float db = juce::Decibels::gainToDecibels (level, -60.0f);
    const int lit = enabled ? juce::jlimit (0, segments, (int) std::ceil ((db + 54.0f) / 6.0f)) : 0;
    const float h = r.getHeight() / segments;
    for (int i = 0; i < segments; ++i)
    {
        const auto seg = juce::Rectangle<float> (r.getX(), r.getBottom() - (i + 1) * h + 1.0f, r.getWidth(), h - 2.0f);
        const auto on = i >= segments - 1 ? juce::Colours::red : (i >= segments - 3 ? juce::Colours::yellow : juce::Colour (0xff30e040));
        style::led (g, seg, on, i < lit);
    }
}
} // namespace

//==============================================================================
Knob::Knob (const juce::String& l) : label (l)
{
    setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    setRotaryParameters (juce::MathConstants<float>::pi * 1.2f, juce::MathConstants<float>::pi * 2.8f, true);
    setWantsKeyboardFocus (false);
}

void Knob::paint (juce::Graphics& g)
{
    const style::TintScope scope (*this);
    auto r = getLocalBounds().toFloat();
    // Siempre redondo (cuadrado de lado fijo), un poco más grande con relieve
    const float d = juce::jmin (r.getHeight(), r.getWidth(), style::relief() ? 21.0f : 18.0f) - 2.0f;
    auto knob = r.removeFromLeft (d + 2.0f).withSizeKeepingCentre (d, d);
    const auto range = getRange();
    const double proportion = (getValue() - range.getStart()) / juce::jmax (1.0e-9, range.getLength());
    const auto params = getRotaryParameters();
    const float angle = params.startAngleRadians + (float) proportion * (params.endAngleRadians - params.startAngleRadians);
    style::knob (g, knob, angle);

    g.setColour (style::ink());
    g.setFont (monoLabel ? juce::FontOptions (juce::Font::getDefaultMonospacedFontName(), 9.5f, juce::Font::plain)
                         : juce::FontOptions (10.0f));
    g.drawText (label, r.withTrimmedLeft (2), juce::Justification::centredLeft);
}

//==============================================================================
class MixerStrip::SquareButton : public juce::Button
{
public:
    SquareButton (const juce::String& name, juce::Colour c, const juce::String& shortLabel)
        : juce::Button (name), colour (c), label (shortLabel)
    {
        setClickingTogglesState (true);
        setWantsKeyboardFocus (false);
    }

    /** El ancho de la columna del cuadrado (la de las ruedas, encima): 0 = el de siempre. Con él, la etiqueta
        corta y monoespaciada (Mut, Sol, Rec), en columna con las de las ruedas. */
    int boxColumn = 0;

    void paintButton (juce::Graphics& g, bool, bool down) override
    {
        const style::TintScope scope (*this);
        auto r = getLocalBounds().toFloat();
        const float side = style::relief() ? 14.0f : 10.0f;
        auto box = r.removeFromLeft (boxColumn > 0 ? (float) boxColumn : side + (style::relief() ? 1.0f : 2.0f))
                    .withSizeKeepingCentre (side, side);
        style::colourButton (g, box, colour, getToggleState(), down);
        g.setColour (style::ink());
        if (boxColumn > 0)
        {
            g.setFont (juce::FontOptions (juce::Font::getDefaultMonospacedFontName(), 9.5f, juce::Font::plain));
            g.drawText (label, r.withTrimmedLeft (2), juce::Justification::centredLeft, false);
        }
        else
        {
            g.setFont (juce::FontOptions (10.0f));
            g.drawFittedText (getName(), r.withTrimmedLeft (2).toNearestInt(), juce::Justification::centredLeft, 1, 0.8f);
        }
    }

private:
    juce::Colour colour;
    juce::String label;
};

MixerStrip::MixerStrip (Project& p, TrackActions& a, int i) : project (p), actions (a), index (i)
{
    mute = std::make_unique<SquareButton> ("Mute", juce::Colour (0xffffe000), "Mut");
    solo = std::make_unique<SquareButton> ("Solo", juce::Colour (0xff2060ff), "Sol");
    rec = std::make_unique<SquareButton> ("Rec", juce::Colour (0xffff2020), "Rec");
    for (auto* k : { &chorus, &reverb, &pan })
        k->monoLabel = true;
    mute->setTooltip ("Silenciar la pista");
    solo->setTooltip ("Escuchar solo esta pista");
    rec->setTooltip (txt ("Grabar en esta pista al pulsar Grabar"));

    auto onTrack = [this] (std::function<void (Track&)> fn)
    {
        return [this, fn]
        {
            if (auto* t = track())
            {
                fn (*t);
                project.notifyChanged();
            }
        };
    };
    // Las pistas a las que va un cambio: Alt+Mayús (Q-Link) = todas; si esta está entre varias
    // elegidas, todas las elegidas; si no, solo esta
    auto targets = [this] (bool includeSelf)
    {
        std::vector<Track*> out;
        auto* me = track();
        if (me == nullptr) return out;
        const auto mods = juce::ModifierKeys::currentModifiers;
        const bool qlink = mods.isAltDown() && mods.isShiftDown();
        const bool gang = project.selectedTracks.size() > 1 && project.selectedTracks.count (me->id) > 0;
        for (auto& t : project.song.tracks)
            if ((&t != me || includeSelf) && (&t == me || qlink || (gang && project.selectedTracks.count (t.id) > 0)))
                out.push_back (&t);
        return out;
    };
    // Mandos continuos: lo que se mueve en esta, lo mismo (sumado) en las demás
    auto onLevel = [this, targets] (std::function<float& (Track&)> field, float lo, float hi, juce::Slider& slider)
    {
        return [this, targets, field, lo, hi, &slider]
        {
            auto* me = track();
            if (me == nullptr) return;
            const float now = (float) slider.getValue();
            const float delta = now - field (*me);
            field (*me) = now;
            for (auto* t : targets (false))
                field (*t) = juce::jlimit (lo, hi, field (*t) + delta);
            project.notifyLevels();
        };
    };
    // Mute / Solo / Rec: Ctrl+clic = a todas las pistas; Alt+clic = solo en esta (las demás, quitado);
    // entre varias elegidas, a todas ellas
    auto onSwitch = [this, targets] (std::function<bool& (Track&)> field, juce::Button& button)
    {
        return [this, targets, field, &button]
        {
            auto* me = track();
            if (me == nullptr) return;
            const bool on = button.getToggleState();
            const auto mods = juce::ModifierKeys::currentModifiers;
            if (mods.isCommandDown() || mods.isCtrlDown())
                for (auto& t : project.song.tracks) field (t) = on;
            else if (mods.isAltDown() && ! mods.isShiftDown())
                for (auto& t : project.song.tracks) field (t) = (&t == me) ? on : false;
            else
            {
                field (*me) = on;
                for (auto* t : targets (false)) field (*t) = on;
            }
            project.notifyChanged();
        };
    };

    chorus.setRange (0, 127, 1);
    reverb.setRange (0, 127, 1);
    pan.setRange (-1.0, 1.0, 0.01);
    pan.setDoubleClickReturnValue (true, 0.0);
    chorus.setTooltip ("Chorus (efecto de coro)");
    reverb.setTooltip ("Reverb (efecto de sala)");
    pan.setTooltip ("Panorama: izquierda / derecha (doble clic = centro)");
    // (chorus y reverb son enteros: se llevan como enteros, con el mismo salto en todas)
    chorus.onValueChange = [this, targets]
    {
        auto* me = track();
        if (me == nullptr) return;
        const int now = (int) chorus.getValue(), delta = now - me->chorus;
        me->chorus = now;
        for (auto* t : targets (false)) t->chorus = juce::jlimit (0, 127, t->chorus + delta);
        project.notifyLevels();
    };
    reverb.onValueChange = [this, targets]
    {
        auto* me = track();
        if (me == nullptr) return;
        const int now = (int) reverb.getValue(), delta = now - me->reverb;
        me->reverb = now;
        for (auto* t : targets (false)) t->reverb = juce::jlimit (0, 127, t->reverb + delta);
        project.notifyLevels();
    };
    pan.onValueChange = onLevel ([] (Track& t) -> float& { return t.pan; }, -1.0f, 1.0f, pan);
    mute->onClick = onSwitch ([] (Track& t) -> bool& { return t.mute; }, *mute);
    solo->onClick = onSwitch ([] (Track& t) -> bool& { return t.solo; }, *solo);
    rec->onClick = onSwitch ([] (Track& t) -> bool& { return t.record; }, *rec);

    volume.setSliderStyle (juce::Slider::LinearVertical);
    volume.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    volume.setRange (0.0, 1.2, 0.01);
    volume.setDoubleClickReturnValue (true, 0.8);
    volume.setTooltip ("Volumen");
    volume.setWantsKeyboardFocus (false);
    volume.onValueChange = onLevel ([] (Track& t) -> float& { return t.volume; }, 0.0f, 1.2f, volume);
    juce::ignoreUnused (onTrack);

    for (auto* c : std::initializer_list<juce::Component*> { &chorus, &reverb, &pan, mute.get(), solo.get(), rec.get(), &volume })
        addAndMakeVisible (c);

    setTooltip (txt ("Instrumento: clic = elegirlo; doble clic = su ventana; clic derecho = su menú. "
                     "FX: clic = opciones; doble clic = sus ventanas; clic derecho = añadir otro. "
                     "Doble clic en el nombre: ajustes de la pista (salida, canal)"));
    refresh();
}

MixerStrip::~MixerStrip() { stopTimer(); }

Track* MixerStrip::track()
{
    return index < (int) project.song.tracks.size() ? &project.song.tracks[(size_t) index] : nullptr;
}

void MixerStrip::refreshLevels()
{
    if (auto* t = track(); t != nullptr && shownLevels != std::make_tuple (t->volume, t->pan, t->chorus, t->reverb))
        refresh();
}

void MixerStrip::refresh()
{
    auto* t = track();
    if (t == nullptr)
        return;
    shownLevels = std::make_tuple (t->volume, t->pan, t->chorus, t->reverb);
    chorus.setValue (t->chorus, juce::dontSendNotification);
    reverb.setValue (t->reverb, juce::dontSendNotification);
    pan.setValue (t->pan, juce::dontSendNotification);
    volume.setValue (t->volume, juce::dontSendNotification);
    mute->setToggleState (t->mute, juce::dontSendNotification);
    solo->setToggleState (t->solo, juce::dontSendNotification);
    rec->setToggleState (t->record, juce::dontSendNotification);
    // Color propio de la pista: se funde con el del tema en toda la franja (y sus mandos y botones)
    auto& props = getProperties();
    if (t->hasColour())
    {
        props.set ("tintOver", (juce::int64) t->colour);
        props.set ("tintOverMode", t->colourBlend);
        props.set ("tintOverAmount", t->colourAmount / 100.0);
    }
    else
    {
        props.remove ("tintOver");
    }
    repaint();
    for (auto* c : getChildren())
        c->repaint();
}

void MixerStrip::updateMeter()
{
    const float l = actions.level ? actions.level (index) : 0.0f;
    if (std::abs (l - meter) > 0.002f)
    {
        meter = l;
        repaint (meterArea);
    }
}

void MixerStrip::paint (juce::Graphics& g)
{
    const style::TintScope scope (*this);
    // Cada pista, una pieza con relieve como los botones de arriba (pegadas: entre una y otra, solo
    // su borde); sin relieve, un panel con bisel. La pista elegida se ve en el nombre
    if (style::relief())
    {
        // Cada pista, una pieza entera como la del Master: con sus cuatro esquinas redondeadas y sus
        // dos bordes, y un píxel de aire a cada lado (antes ocupaba la columna entera, de arriba abajo
        // y de lado a lado: las esquinas de abajo y el borde derecho se salían y se veían cortados)
        // Sin nada detrás: por fuera de las esquinas se ve el fondo del mezclador
        style::joinedButton (g, getLocalBounds().toFloat().reduced (1.0f, 0.0f), style::face, false, false);
    }
    else if (style::rounded (5.0f) >= 0.5f) // plana, con el «Redondeo» del tema: también una pieza
        style::joinedButton (g, getLocalBounds().toFloat().reduced (1.0f, 0.0f), style::face, false, false);
    else
    {
        style::panel (g, getLocalBounds().toFloat());
        bevel (g, getLocalBounds().toFloat(), false);
    }

    if (small())
    {
        // Medidor en una línea
        g.setColour (juce::Colours::black.withAlpha (0.5f));
        g.fillRect (meterArea);
        if (! actions.showMeters || actions.showMeters())
        {
            g.setColour (meter > 0.9f ? juce::Colour (0xffe03020) : juce::Colour (0xff30d050));
            g.fillRect (meterArea.withWidth (juce::roundToInt ((float) meterArea.getWidth() * juce::jmin (1.0f, meter))));
        }
    }
    else
    {
        drawLeds (g, meterArea.toFloat(), meter, ! actions.showMeters || actions.showMeters());
    }

    auto* t = track();
    if (t == nullptr)
        return;
    // Elegida entre varias: el nombre del instrumento con el color de la selección, y el nombre de
    // la pista y los FX (sus vecinos) un poco más oscuros
    const bool picked = project.selectedTracks.size() > 1 && project.selectedTracks.count (t->id) > 0;

    if (small())
    {
        g.setFont (juce::FontOptions (11.0f));
        g.setColour (index == project.currentTrack ? style::selectionColour() : juce::Colours::white);
        g.fillRect (nameArea);
        bevel (g, nameArea.toFloat(), true);
        if (t->hasColour())
        {
            g.setColour (juce::Colour (t->colour));
            g.fillRect (nameArea.withWidth (4));
        }
        g.setColour (index == project.currentTrack ? juce::Colours::white : juce::Colours::black);
        g.drawText (juce::String (index + 1) + " " + t->name, nameArea.reduced (2, 0).withTrimmedLeft (t->hasColour() ? 3 : 0), juce::Justification::centredLeft, true);
        return;
    }

    // Nombre de la pista: en vertical (de abajo arriba), suelto como Chr / Mut (sin caja), en negrita y
    // grabado en la franja (hundido), con el relieve del tema
    {
        const juce::Graphics::ScopedSaveState state (g);
        const auto a = nameArea.toFloat();
        const float angle = -juce::MathConstants<float>::halfPi;
        g.addTransform (juce::AffineTransform::rotation (angle, a.getCentreX(), a.getCentreY()));
        const auto box = juce::Rectangle<float> (a.getHeight(), a.getWidth()).withCentre (a.getCentre()).reduced (2.0f, 0.0f);
        g.setFont (juce::FontOptions (11.0f, juce::Font::bold));
        style::engravedText (g, juce::String (index + 1) + " " + t->name, box, juce::Justification::centredLeft,
                             style::bg (style::face), angle);
    }

    // Instrumento, con la marca y el color de su tipo: SoundFont (General MIDI), FM interno,
    // plugin VST o puerto MIDI
    {
        using Kind = TrackActions::InstrumentKind;
        const auto kind = actions.instrumentKind ? actions.instrumentKind (index) : Kind::Opl;
        const auto mark = TrackActions::kindColour (kind);
        const auto tag = TrackActions::kindTag (kind);
        // La pista elegida (o las elegidas a la vez): el fondo del instrumento con el color de la selección
        const bool chosen = picked || index == project.currentTrack;
        const auto back = chosen ? style::selectionColour() : juce::Colours::white.interpolatedWith (mark, 0.16f);
        style::well (g, instrumentArea.toFloat(), back);
        // La marca del tipo y el nombre, de izquierda a derecha (en la banda vertical, de abajo arriba)
        auto drawInstrument = [&] (juce::Rectangle<float> r, float fontSize)
        {
            g.setFont (juce::FontOptions (8.5f, juce::Font::bold));
            const float tagW = juce::GlyphArrangement::getStringWidth (g.getCurrentFont(), tag) + 5.0f;
            const auto badge = r.removeFromLeft (tagW);
            g.setColour (mark);
            g.fillRoundedRectangle (badge, 2.5f);
            g.setColour (juce::Colours::white);
            g.drawText (tag, badge, juce::Justification::centred, false);
            r.removeFromLeft (3.0f);
            g.setFont (juce::FontOptions (fontSize));
            g.setColour (chosen ? style::readable (juce::Colours::white, back) : juce::Colours::black);
            g.drawText (actions.instrumentName ? actions.instrumentName (index) : juce::String(), r, juce::Justification::centredLeft, true);
        };
        if (instrumentVertical)
        {
            const juce::Graphics::ScopedSaveState state (g);
            const auto a = instrumentArea.toFloat();
            g.addTransform (juce::AffineTransform::rotation (-juce::MathConstants<float>::halfPi, a.getCentreX(), a.getCentreY()));
            drawInstrument (juce::Rectangle<float> (a.getHeight(), a.getWidth()).withCentre (a.getCentre()).reduced (3.0f, 1.5f), 10.0f);
        }
        else
            drawInstrument (instrumentArea.reduced (2, 2).toFloat(), 11.0f);
    }

    // El volumen, en números: abajo, a la altura del final del fader
    if (! volumeArea.isEmpty())
    {
        const auto text = juce::String (juce::roundToInt (volume.getValue() * 100.0)) + " %";
        g.setFont (juce::FontOptions (juce::Font::getDefaultMonospacedFontName(), 9.0f, juce::Font::plain));
        const float w = juce::GlyphArrangement::getStringWidth (g.getCurrentFont(), text) + 6.0f;
        const auto box = volumeArea.toFloat().withWidth (juce::jmin ((float) volumeArea.getWidth(), w));
        style::well (g, box, juce::Colours::white.withAlpha (0.55f));
        g.setColour (style::ink());
        g.drawText (text, box, juce::Justification::centred, false);
    }

    // Efectos de inserción (los últimos)
    g.setFont (juce::FontOptions (11.0f));
    style::well (g, fxArea.toFloat(), style::bg (juce::Colour (0xffe8e6e0)));
    {
        const auto summary = actions.insertSummary ? actions.insertSummary (index) : juce::String();
        g.setColour (style::ink (summary.isEmpty() ? juce::Colour (0xff707070) : juce::Colours::black));
        g.drawText (summary.isEmpty() ? juce::String ("FX: -") : summary, fxArea.reduced (2, 0),
                    juce::Justification::centredLeft, true);
    }
    if (picked)
    {
        g.setColour (juce::Colours::black.withAlpha (0.18f));
        g.fillRect (fxArea);
    }
}

/** Lo que queda libre al pie de las pistas y del Master: 3 puntos de sombra y 6 dentro de la pieza, como a los lados. */
static constexpr int footRoom = 9;

void MixerStrip::resized()
{
    for (auto* k : { &chorus, &reverb, &pan })
        k->setVisible (! small());
    if (small())
    {
        auto r = getLocalBounds().reduced (3);
        nameArea = r.removeFromTop (16);
        r.removeFromTop (2);
        auto row = r.removeFromTop (18);
        const int bw = (row.getWidth() - 4) / 3;
        mute->setBounds (row.removeFromLeft (bw));
        row.removeFromLeft (2);
        solo->setBounds (row.removeFromLeft (bw));
        row.removeFromLeft (2);
        rec->setBounds (row);
        meterArea = r.removeFromBottom (4);
        instrumentArea = fxArea = volumeArea = {};
        instrumentVertical = false;
        for (auto* b : { mute.get(), solo.get(), rec.get() })
            b->boxColumn = 0;
        volume.setSliderStyle (juce::Slider::LinearHorizontal);
        volume.setBounds (r);
        return;
    }
    volume.setSliderStyle (juce::Slider::LinearVertical);
    instrumentVertical = false;
    // (por abajo, el mismo aire que la fila de FX del Master: el volumen en números no pisa el borde de la pieza)
    auto r = getLocalBounds().reduced (3, 4).withTrimmedBottom (footRoom - 4);
    // Arriba, el instrumento (con la marca de su tipo) y, justo debajo, los efectos (FX: lo primero por lo
    // que pasa el sonido del instrumento)
    instrumentArea = r.removeFromTop (16);
    r.removeFromTop (2);
    fxArea = r.removeFromTop (16);
    r.removeFromTop (6);

    // Columnas: el nombre de la pista (en vertical, letras sueltas como las de Chr / Mut) | vúmetro y, debajo,
    // el fader | ruedas y, debajo, Mute / Solo / Rec | sus nombres (tres letras). Filas: las tres ruedas, un
    // respiro y los tres botones; lo que sobra alarga el fader, y abajo, a su altura, el volumen en números
    nameArea = r.removeFromLeft (13);
    r.removeFromLeft (3);
    const auto meterCol = r.removeFromLeft (16);
    r.removeFromLeft (3);
    const int knobCol = 18;
    const int rowH = juce::jlimit (knobCol, 26, r.getHeight() / 9);
    const int top = r.getY();
    const int buttonsTop = top + rowH * 3 + rowH / 2;

    meterArea = { meterCol.getCentreX() - 5, top + 2, 10, rowH * 3 - 4 };
    int y = top;
    for (auto* k : { &chorus, &reverb, &pan })
    {
        k->setBounds (r.getX(), y + (rowH - knobCol) / 2, r.getWidth(), knobCol); // la rueda, de knobCol de lado
        y += rowH;
    }
    y = buttonsTop;
    for (auto* b : { mute.get(), solo.get(), rec.get() })
    {
        b->boxColumn = knobCol;
        b->setBounds (r.getX(), y, r.getWidth(), rowH);
        y += rowH;
    }
    volume.setBounds (meterCol.getX() - 2, buttonsTop, meterCol.getWidth() + 4, r.getBottom() - buttonsTop);
    volumeArea = juce::Rectangle<int> (r.getX(), r.getBottom() - 13, r.getWidth(), 13);
}

void MixerStrip::mouseDown (const juce::MouseEvent& e)
{
    if (mouseShortcut && mouseShortcut (e, nullptr))
        return;
    // Elegir varias pistas: Ctrl+clic añade o quita esta; Mayús+clic, de la actual a esta
    if (auto* me = track(); me != nullptr && ! e.mods.isPopupMenu() && ! embedded) // (en la ventana de la pista: solo esa)
    {
        auto& sel = project.selectedTracks;
        if (e.mods.isCommandDown() || e.mods.isCtrlDown())
        {
            if (sel.empty() && project.track() != nullptr) sel.insert (project.track()->id);
            if (sel.count (me->id) > 0 && sel.size() > 1) sel.erase (me->id);
            else sel.insert (me->id);
        }
        else if (e.mods.isShiftDown())
        {
            const int from = juce::jmin (project.currentTrack, index), to = juce::jmax (project.currentTrack, index);
            sel.clear();
            for (int i = from; i <= to && i < (int) project.song.tracks.size(); ++i)
                sel.insert (project.song.tracks[(size_t) i].id);
        }
        else if (sel.count (me->id) == 0)
            sel.clear(); // un clic normal fuera de las elegidas: vuelve a ser solo una
    }
    if (actions.select) actions.select (index);
    if (auto* p = getParentComponent()) p->repaint();
    const bool onInstrument = instrumentArea.contains (e.getPosition()), onFx = fxArea.contains (e.getPosition());
    if (! onInstrument && ! onFx)
    {
        // Clic derecho en el resto de la franja: menú de la pista (duplicar, color...)
        if (e.mods.isPopupMenu() && actions.trackMenu)
            actions.trackMenu (index);
        return;
    }
    if (e.mods.isPopupMenu())
    {
        // Clic derecho: elegir otro instrumento / añadir un efecto
        stopTimer();
        pending = Pending::None;
        if (onInstrument && actions.instrumentMenu) actions.instrumentMenu (index, true);
        if (onFx && actions.insertMenu) actions.insertMenu (index, true);
        return;
    }
    if (e.getNumberOfClicks() > 1)
        return; // lo resuelve mouseDoubleClick
    // Clic: las opciones, si no llega un segundo clic
    pending = onInstrument ? Pending::Instrument : Pending::Fx;
    startTimer (juce::jlimit (150, 450, juce::MouseEvent::getDoubleClickTimeout()));
}

void WheelSlider::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel)
{
    if (! mouseShortcut || ! mouseShortcut (e, &wheel))
        juce::Slider::mouseWheelMove (e, wheel);
}

void MixerStrip::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel)
{
    if (mouseShortcut && mouseShortcut (e, &wheel))
        return;
    // Alt+rueda (configurable) sobre el fondo de la franja: gira el tono del color de la pista
    if (e.eventComponent == this && actions.isHueResetWheel && actions.isHueResetWheel (e.mods) && actions.resetHue)
    {
        actions.resetHue (index);
        return;
    }
    if (e.eventComponent == this && actions.isHueWheel && actions.isHueWheel (e.mods) && actions.shiftHue)
    {
        const float d = ! juce::exactlyEqual (wheel.deltaY, 0.0f) ? wheel.deltaY : wheel.deltaX;
        if (! juce::exactlyEqual (d, 0.0f))
            actions.shiftHue (index, (wheel.isReversed ? -1 : 1) * (d > 0 ? 1 : -1));
        return;
    }
    // Sobre el volumen en números: como sobre su fader
    if (e.eventComponent == this && ! e.mods.isAnyModifierKeyDown() && volumeArea.contains (e.getPosition()) && volume.isEnabled())
    {
        volume.mouseWheelMove (e.getEventRelativeTo (&volume), wheel);
        return;
    }
    juce::Component::mouseWheelMove (e, wheel);
}

void MixerStrip::timerCallback()
{
    stopTimer();
    const auto p = pending;
    pending = Pending::None;
    if (p == Pending::Instrument && actions.instrumentMenu) actions.instrumentMenu (index, false);
    if (p == Pending::Fx && actions.insertMenu) actions.insertMenu (index, false);
}

void MixerStrip::mouseDoubleClick (const juce::MouseEvent& e)
{
    stopTimer();
    pending = Pending::None;
    if (e.mods.isPopupMenu())
        return;
    // Doble clic en el instrumento: su ventana; en FX: las ventanas de los efectos
    if (instrumentArea.contains (e.getPosition()))
    {
        if (actions.openEditor) actions.openEditor (index);
        return;
    }
    if (fxArea.contains (e.getPosition()))
    {
        if (actions.openInserts) actions.openInserts (index);
        return;
    }
    // En el nombre: los ajustes de la pista; en el fondo de la columna: verla en la partitura
    if (nameArea.contains (e.getPosition()) || ! actions.showInScore)
    {
        if (actions.trackSettings)
            actions.trackSettings (index);
        return;
    }
    actions.showInScore (index);
}

//==============================================================================
MasterStrip::MasterStrip()
{
    for (auto* k : { &reverb, &chorus })
    {
        k->setRange (0.0, 1.0, 0.01);
        k->setValue (1.0, juce::dontSendNotification);
        k->onValueChange = [this] { if (onEffects) onEffects ((float) reverb.getValue(), (float) chorus.getValue()); };
        addAndMakeVisible (k);
    }
    reverb.setTooltip ("Reverb general");
    chorus.setTooltip ("Chorus general");

    volume.setSliderStyle (juce::Slider::LinearVertical);
    volume.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    volume.setRange (0.0, 1.2, 0.01);
    volume.setValue (1.0, juce::dontSendNotification);
    volume.setDoubleClickReturnValue (true, 1.0);
    volume.setWantsKeyboardFocus (false);
    volume.setTooltip ("Volumen general (Master)");
    volume.onValueChange = [this] { if (onVolume) onVolume ((float) volume.getValue()); };
    addAndMakeVisible (volume);
}

void MasterStrip::updateMeter()
{
    const float l = level ? level() : 0.0f;
    if (std::abs (l - meter) > 0.002f)
    {
        meter = l;
        // Solo los pilotos (antes, todo el panel 30 veces por segundo al sonar)
        repaint (meterBounds().getSmallestIntegerContainer().expanded (4));
    }
}

juce::Rectangle<int> MasterStrip::content() const
{
    auto r = getLocalBounds().reduced (6);
    if (! MixerStrip::compact)
        r.removeFromBottom (footRoom - 6 + 19); // la fila de FX
    return r;
}

void MasterStrip::mouseDown (const juce::MouseEvent& e)
{
    if (! fxArea.contains (e.getPosition()))
        return;
    if (e.mods.isPopupMenu())
    {
        stopTimer();
        if (onFxMenu) onFxMenu (true);
        return;
    }
    if (e.getNumberOfClicks() > 1)
        return; // lo resuelve mouseDoubleClick
    startTimer (juce::jlimit (150, 450, juce::MouseEvent::getDoubleClickTimeout()));
}

void MasterStrip::timerCallback()
{
    stopTimer();
    if (onFxMenu) onFxMenu (false);
}

void MasterStrip::mouseDoubleClick (const juce::MouseEvent& e)
{
    stopTimer();
    if (fxArea.contains (e.getPosition()) && ! e.mods.isPopupMenu() && onOpenFx)
        onOpenFx();
}

juce::Rectangle<float> MasterStrip::meterBounds() const
{
    auto r = content();
    if (MixerStrip::compact)
        return r.removeFromBottom (4).toFloat();
    r.removeFromRight (26);
    return { (float) r.getX() + 94, (float) r.getY() + 54, 10.0f, (float) r.getHeight() - 70 };
}

void MasterStrip::paint (juce::Graphics& g)
{
    const style::TintScope scope (*this);
    if (style::relief())
        style::joinedButton (g, getLocalBounds().toFloat(), style::face, false, false); // como las pistas
    else
    {
        if (style::rounded (5.0f) >= 0.5f)
            style::joinedButton (g, getLocalBounds().toFloat(), style::face, false, false);
        else
        {
            style::panel (g, getLocalBounds().toFloat());
            bevel (g, getLocalBounds().toFloat().reduced (1.0f), false);
        }
    }

    if (MixerStrip::compact)
    {
        auto r = getLocalBounds().reduced (6);
        g.setColour (style::ink());
        g.setFont (juce::FontOptions (11.0f));
        g.drawText ("Master", r.removeFromTop (16), juce::Justification::centredLeft);
        auto m = r.removeFromBottom (4).toFloat();
        g.setColour (juce::Colours::black.withAlpha (0.5f));
        g.fillRect (m);
        g.setColour (meter > 0.9f ? juce::Colour (0xffe03020) : juce::Colour (0xff30d050));
        g.fillRect (m.withWidth (m.getWidth() * juce::jmin (1.0f, meter)));
        return;
    }
    // La fila de FX, abajo, como la de las pistas
    {
        const auto summary = fxSummary ? fxSummary() : juce::String();
        style::well (g, fxArea.toFloat(), style::bg (juce::Colour (0xffe8e6e0)));
        g.setFont (juce::FontOptions (11.0f));
        g.setColour (style::ink (summary.isEmpty() ? juce::Colour (0xff707070) : juce::Colours::black));
        g.drawText (summary.isEmpty() ? juce::String ("FX: -") : summary, fxArea.reduced (3, 0),
                    juce::Justification::centredLeft, true);
    }
    auto r = content();
    auto logo = r.removeFromRight (26);
    g.setColour (style::ink());
    g.setFont (juce::FontOptions (juce::Font::getDefaultSerifFontName(), 15.0f, juce::Font::bold));
    const juce::String letters ("SCORE");
    const float lh = (float) logo.getHeight() / (float) (letters.length() + 1);
    for (int i = 0; i < letters.length(); ++i)
        g.drawText (juce::String::charToString (letters[i]), logo.getX(), (int) (logo.getY() + i * lh), logo.getWidth(), (int) lh,
                    juce::Justification::centred);
    g.setColour (juce::Colour (0xff00b0c0));
    g.fillEllipse ((float) logo.getCentreX() - 6.0f, logo.getY() + letters.length() * lh + 2.0f, 12.0f, 12.0f);

    g.setColour (style::ink());
    g.setFont (juce::FontOptions (11.0f));
    g.drawText ("Master", juce::Rectangle<int> (r.getX() + 40, r.getBottom() - 14, 50, 14), juce::Justification::centred);
    drawLeds (g, juce::Rectangle<float> ((float) r.getX() + 94, (float) r.getY() + 54, 10.0f, (float) r.getHeight() - 70), meter, true);
}

void MasterStrip::resized()
{
    reverb.setVisible (! MixerStrip::compact);
    chorus.setVisible (! MixerStrip::compact);
    if (MixerStrip::compact)
    {
        fxArea = {};
        auto r = getLocalBounds().reduced (6);
        r.removeFromTop (18);
        r.removeFromBottom (6);
        volume.setSliderStyle (juce::Slider::LinearHorizontal);
        volume.setBounds (r);
        return;
    }
    volume.setSliderStyle (juce::Slider::LinearVertical);
    fxArea = getLocalBounds().reduced (6, footRoom).removeFromBottom (16);
    auto r = content();
    r.removeFromRight (26);
    reverb.setBounds (r.getX(), r.getY() + 2, 90, 22);
    chorus.setBounds (r.getX(), r.getY() + 26, 90, 22);
    volume.setBounds (r.getX() + 52, r.getY() + 52, 26, r.getHeight() - 68);
}
juce::String TrackActions::kindTag (InstrumentKind k)
{
    switch (k)
    {
        case InstrumentKind::SoundFont: return "SF2";
        case InstrumentKind::Fm:        return "FM";
        case InstrumentKind::Plugin:    return "VST";
        case InstrumentKind::MidiPort:  return "MIDI";
        case InstrumentKind::Samples:   return "SMP";
        case InstrumentKind::Fm6:       return "FM6";
        case InstrumentKind::Additive:  return "ADT";
        case InstrumentKind::Opl:       return "OPL";
    }
    return {};
}

juce::Colour TrackActions::kindColour (InstrumentKind k)
{
    switch (k)
    {
        case InstrumentKind::SoundFont: return juce::Colour (0xff2e9d57);
        case InstrumentKind::Fm:        return juce::Colour (0xffd9822b);
        case InstrumentKind::Plugin:    return juce::Colour (0xff7a4fc4);
        case InstrumentKind::MidiPort:  return juce::Colour (0xff3f6fb5);
        case InstrumentKind::Samples:   return juce::Colour (0xff1b8f96);
        case InstrumentKind::Fm6:       return juce::Colour (0xffc2456b);
        case InstrumentKind::Additive:  return juce::Colour (0xff4a7fd6);
        case InstrumentKind::Opl:       return juce::Colour (0xff7d8221);
    }
    return juce::Colours::grey;
}
} // namespace ss
