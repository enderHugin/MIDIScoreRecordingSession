// AdditiveEditor.cpp
#include "AdditiveEditor.h"
#include "../audio/InstrumentPreview.h"
#include "Style.h"
#include "../model/Song.h"

namespace ss
{
namespace
{
using P = AdditivePatch;
constexpr float floorDb = -96.0f;
// Las pantallas, como las de los otros instrumentos del programa: fondo oscuro y trazo verde
const juce::Colour screen (0xff10240f), trace (0xff7dff6a);
const juce::Colour chosenTrace (0xfff4fff0);

void fillScreen (juce::Graphics& g, juce::Rectangle<int> r)
{
    g.setColour (screen);
    g.fillRoundedRectangle (r.toFloat(), 5.0f);
}

/** Un dato de todo el sonido: su nombre, entre qué valores va y dónde está. */
struct Param { const char* name; const char* tip; float lo, hi, step; float P::* member; const char* unit; };
const Param commonParams[] = {
    { "Nivel", "Lo fuerte que suena todo el sonido", -40.0f, 24.0f, 0.5f, &P::gainDb, " dB" },
    { "Afinación", "En centésimas de semitono", -100.0f, 100.0f, 1.0f, &P::tuneCents, " c" },
    { "Suelta", "Lo que tarda en apagarse al soltar la tecla", 0.01f, 5.0f, 0.01f, &P::release, " s" },
    { "Vibrato", "Cuánto sube y baja el tono, en centésimas de semitono", 0.0f, 100.0f, 0.5f, &P::vibratoCents, " c" },
    { "Vibrato: veces", "Veces por segundo", 0.5f, 12.0f, 0.1f, &P::vibratoHz, " Hz" },
    { "Vibrato: tarda", "Lo que tarda en empezar, desde que suena la nota", 0.0f, 2.0f, 0.01f, &P::vibratoDelay, " s" },
    { "Vibrato: sube en", "Lo que tarda en llegar a todo lo que da", 0.0f, 2.0f, 0.01f, &P::vibratoRise, " s" },
    { "Trémolo", "Cuánto sube y baja el nivel con el vibrato", 0.0f, 12.0f, 0.1f, &P::tremoloDb, " dB" },
    { "Deriva", "El tono que se va y vuelve despacio, sin orden (como una cinta)", 0.0f, 50.0f, 0.5f, &P::driftCents, " c" },
    { "Deriva: veces", "Veces por segundo", 0.05f, 5.0f, 0.05f, &P::driftHz, " Hz" },
    { "Fuerza: nivel", "0: siempre igual de fuerte; 1: mucho más flojo al tocar suave", 0.0f, 1.0f, 0.01f, &P::velocityLevel, "" },
    { "Fuerza: brillo", "Lo que pierden los parciales altos al tocar suave, por octava", 0.0f, 12.0f, 0.1f, &P::velocityBright, " dB" },
    { "Ruido a los lados", "0: el ruido, en el centro; 1: distinto en cada lado", 0.0f, 1.0f, 0.01f, &P::stereo, "" },
    { "Eco: cada", "0: sin eco", 0.0f, 1200.0f, 1.0f, &P::echoMs, " ms" },
    { "Eco: repite", "Cuánto vuelve de cada repetición", 0.0f, 0.9f, 0.01f, &P::echoFeedback, "" },
    { "Eco: nivel", "", 0.0f, 1.0f, 0.01f, &P::echoLevel, "" },
    { "Eco: tono", "Cada repetición, más apagada (0) o igual de clara (1)", 0.0f, 1.0f, 0.01f, &P::echoTone, "" },
};
} // namespace

namespace additiveview
{
bool& curve()
{
    static bool on = false;
    return on;
}

std::function<void (bool)>& onCurveChanged()
{
    static std::function<void (bool)> f;
    return f;
}
} // namespace additiveview

juce::String AdditiveEditor::timeText (float s)
{
    if (s <= 0.0f) return "0";
    if (s < 0.01f) return juce::String (s * 1000.0f, 1) + " ms";
    if (s < 1.0f)  return juce::String (juce::roundToInt (s * 1000.0f)) + " ms";
    return juce::String (s, 2) + " s";
}

juce::String AdditiveEditor::noteText (float note)
{
    const int n = juce::roundToInt (note);
    return juce::MidiMessage::getMidiNoteName (n, true, true, 4) + " (" + juce::String (n) + ")";
}

//==============================================================================
struct AdditiveEditor::Cell : public juce::Component
{
    Cell (const juce::String& name, const juce::String& tip, float lo, float hi, float step, const juce::String& unit, std::function<void (float)> changedTo)
        : onChange (std::move (changedTo))
    {
        label.setText (name, juce::dontSendNotification);
        label.setFont (juce::FontOptions (11.5f));
        label.setMinimumHorizontalScale (0.7f);
        label.setBorderSize ({ 0, 1, 0, 1 });
        label.setColour (juce::Label::textColourId, style::readable (juce::Colours::black, style::windowFace()));
        label.setInterceptsMouseClicks (false, false);
        addAndMakeVisible (label);
        slider.setSliderStyle (juce::Slider::LinearBar);
        slider.setRange (lo, hi, step);
        slider.setTextValueSuffix (unit);
        slider.setTooltip (tip.isNotEmpty() ? name + ": " + tip : name);
        slider.setColour (juce::Slider::trackColourId, style::markColour().withAlpha (0.45f));
        slider.onValueChange = [this] { onChange ((float) slider.getValue()); };
        addAndMakeVisible (slider);
    }
    void set (float v) { slider.setValue (v, juce::dontSendNotification); }
    /** El texto de ayuda: también en la casilla del número, que tapa la barra entera y se queda con el texto que
        hubiera al crearla (si no, lo que se añade después no llega a verse). */
    void setTip (const juce::String& tip)
    {
        slider.setTooltip (tip);
        for (auto* child : slider.getChildren())
            if (auto* box = dynamic_cast<juce::Label*> (child))
                box->setTooltip (tip);
    }
    void resized() override
    {
        auto r = getLocalBounds().reduced (3, 0);
        label.setBounds (r.removeFromTop (15));
        slider.setBounds (r.withHeight (juce::jmin (24, r.getHeight())));
    }
    std::function<void (float)> onChange;
    juce::Label label;
    juce::Slider slider;
};

//==============================================================================
/** Barras que se arrastran: una por parcial, o una por banda de ruido. */
struct AdditiveEditor::Bars : public juce::Component
{
    std::function<int()> count;
    std::function<float (int)> get;
    std::function<void (int, float, bool everyPoint)> set;
    std::function<juce::String (int)> caption;      // debajo de la barra
    std::function<juce::String (int)> describe;
    std::function<void (juce::String)> say;
    std::function<void (int)> menu;
    std::function<void (int)> touched, released;
    int marked = -1;

    int indexAt (int x) const
    {
        const int n = count();
        return n > 0 ? juce::jlimit (0, n - 1, x * n / juce::jmax (1, getWidth())) : -1;
    }
    float valueAt (int y) const
    {
        const float h = (float) juce::jmax (1, getHeight() - 14);
        const float v = floorDb * juce::jlimit (0.0f, 1.0f, (float) y / h);
        return v <= floorDb + 0.5f ? P::silence : v;
    }
    void paint (juce::Graphics& g) override
    {
        fillScreen (g, getLocalBounds());
        const auto ink = trace;
        const int n = count();
        const float h = (float) (getHeight() - 14), w = n > 0 ? (float) getWidth() / (float) n : 0.0f;
        for (int db = -12; db > floorDb; db -= 12)     // una raya cada 12 dB: la misma línea, más o menos tenue
        {
            const float y = h * (float) db / floorDb;
            g.setColour (ink.withAlpha (db % 24 == 0 ? 0.22f : 0.10f));
            g.fillRect (0.0f, y, (float) getWidth(), 1.0f);
        }
        g.setFont (juce::FontOptions (9.5f));
        if (additiveview::curve() && n > 0)
        {
            // Una curva por los valores (cada uno, un punto que se arrastra), con lo de debajo relleno
            std::vector<juce::Point<float>> points;
            for (int i = 0; i < n; ++i)
                points.push_back ({ w * ((float) i + 0.5f), h * juce::jmax (floorDb, get (i)) / floorDb });
            juce::Path line;
            line.startNewSubPath (points.front());
            for (size_t i = 1; i < points.size(); ++i)
            {
                // (suave, y sin pasarse de un punto al siguiente: las tangentes, a lo ancho)
                const float third = (points[i].x - points[i - 1].x) / 3.0f;
                const float before = i >= 2 ? (points[i].y - points[i - 2].y) / 6.0f : 0.0f;
                const float after = i + 1 < points.size() ? (points[i + 1].y - points[i - 1].y) / 6.0f : 0.0f;
                line.cubicTo (points[i - 1].x + third, juce::jlimit (0.0f, h, points[i - 1].y + before),
                              points[i].x - third, juce::jlimit (0.0f, h, points[i].y - after), points[i].x, points[i].y);
            }
            juce::Path area (line);
            area.lineTo (points.back().x, h);
            area.lineTo (points.front().x, h);
            area.closeSubPath();
            g.setColour (trace.withAlpha (0.20f));
            g.fillPath (area);
            g.setColour (trace);
            g.strokePath (line, juce::PathStrokeType (1.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            const float dot = juce::jlimit (2.0f, 4.0f, w * 0.22f);
            for (int i = 0; i < n; ++i)
            {
                if (get (i) <= floorDb && i != marked) continue;
                g.setColour (i == marked ? chosenTrace : trace);
                g.fillEllipse (points[(size_t) i].x - dot, points[(size_t) i].y - dot, dot * 2.0f, dot * 2.0f);
            }
        }
        for (int i = 0; i < n; ++i)
        {
            const float v = get (i), x = w * (float) i;
            if (v > floorDb && ! additiveview::curve())
            {
                const float y = h * v / floorDb;
                g.setColour (i == marked ? chosenTrace : trace.withAlpha (0.72f));
                g.fillRect (x + 1.0f, y, juce::jmax (1.0f, w - 2.0f), h - y);
            }
            if (caption && w >= 15.0f)
            {
                g.setColour (i == marked ? chosenTrace : ink.withAlpha (0.6f));
                g.drawText (caption (i), juce::Rectangle<float> (x, h + 1.0f, w, 12.0f), juce::Justification::centred, false);
            }
        }
    }
    void drag (const juce::MouseEvent& e)
    {
        const int i = indexAt (e.x);
        if (i < 0) return;
        // Al arrastrar de lado se dibuja: también las que quedan entre la de antes y esta, cada una a su altura
        const int from = lastIndex < 0 ? i : lastIndex;
        const int step = i >= from ? 1 : -1;
        for (int k = from; k != i; k += step)
            if (k != lastIndex)
                set (k, valueAt (juce::roundToInt ((float) lastY + (float) (e.y - lastY) * (float) (k - from) / (float) (i - from))), e.mods.isShiftDown());
        set (i, valueAt (e.y), e.mods.isShiftDown());
        lastIndex = i;
        lastY = e.y;
        if (say && describe) say (describe (i));
    }
    void mouseDown (const juce::MouseEvent& e) override
    {
        const int i = indexAt (e.x);
        if (i < 0) return;
        if (touched) touched (i);
        if (e.mods.isPopupMenu()) { if (menu) menu (i); return; }
        lastIndex = -1;
        drag (e);
    }
    int lastIndex = -1, lastY = 0;
    void mouseDrag (const juce::MouseEvent& e) override { if (! e.mods.isPopupMenu()) drag (e); }
    void mouseUp (const juce::MouseEvent& e) override { if (! e.mods.isPopupMenu() && released) released (indexAt (e.x)); }
    void mouseMove (const juce::MouseEvent& e) override { if (const int i = indexAt (e.x); i >= 0 && say && describe) say (describe (i)); }
};

//==============================================================================
/** Los momentos, repartidos a lo ancho, y cómo va de uno a otro el parcial elegido. */
struct AdditiveEditor::Timeline : public juce::Component
{
    explicit Timeline (AdditiveEditor& e) : editor (e) {}
    float xOf (int i) const
    {
        const int n = editor.patch.numPoints();
        return n <= 1 ? (float) getWidth() * 0.5f : 14.0f + (float) (getWidth() - 28) * (float) i / (float) (n - 1);
    }
    int pointAt (int x) const
    {
        int best = 0;
        for (int i = 1; i < editor.patch.numPoints(); ++i)
            if (std::abs (xOf (i) - (float) x) < std::abs (xOf (best) - (float) x)) best = i;
        return best;
    }
    void paint (juce::Graphics& g) override
    {
        fillScreen (g, getLocalBounds());
        const auto ink = trace;
        const auto& p = editor.patch;
        const auto& z = p.zones[(size_t) editor.zoneIndex];
        const float h = (float) getHeight() - 16.0f;
        // Cómo va el parcial elegido
        if (editor.partial >= 0 && editor.partial < z.numPartials())
        {
            juce::Path path;
            for (int i = 0; i < p.numPoints(); ++i)
            {
                const float y = 3.0f + (h - 6.0f) * juce::jlimit (0.0f, 1.0f, p.dbAt (z, editor.partial, i) / floorDb);
                if (i == 0) path.startNewSubPath (xOf (i), y); else path.lineTo (xOf (i), y);
            }
            g.setColour (trace);
            g.strokePath (path, juce::PathStrokeType (1.5f));
        }
        g.setFont (juce::FontOptions (10.0f));
        for (int i = 0; i < p.numPoints(); ++i)
        {
            const float x = xOf (i);
            const bool chosen = i == editor.point;
            g.setColour (chosen ? chosenTrace : ink.withAlpha (0.3f));
            g.fillRect (x - 0.5f, 0.0f, 1.0f, h);
            if (chosen) g.fillEllipse (x - 3.5f, h - 3.5f, 7.0f, 7.0f);
            if (p.sustained && ! p.oneShot && i == p.loopPoint)
            {
                g.setColour (juce::Colour (0xffffc24a));
                g.fillRect (x - 5.0f, 0.0f, 10.0f, 4.0f);     // aquí se queda mientras la tecla está pulsada
            }
            g.setColour (chosen ? chosenTrace : ink.withAlpha (0.6f));
            g.drawText (timeText (p.times[(size_t) i]), juce::Rectangle<float> (x - 30.0f, h + 2.0f, 60.0f, 12.0f), juce::Justification::centred, false);
        }
    }
    void mouseDown (const juce::MouseEvent& e) override
    {
        const int i = pointAt (e.x);
        editor.point = i;
        editor.refresh();
        if (e.mods.isPopupMenu()) editor.pointMenu (i);
    }
    AdditiveEditor& editor;
};

//==============================================================================
/** Las zonas sobre las teclas: de dónde a dónde vale cada una, y su nota. */
struct AdditiveEditor::ZoneStrip : public juce::Component
{
    explicit ZoneStrip (AdditiveEditor& e) : editor (e) {}
    static constexpr int first = 12, last = 120;
    float xOf (float note) const { return (float) getWidth() * (note - (float) first) / (float) (last - first); }
    void paint (juce::Graphics& g) override
    {
        fillScreen (g, getLocalBounds());
        const auto ink = trace;
        const auto& zones = editor.patch.zones;
        const float keys = 15.0f, h = (float) getHeight() - keys;
        const int rows = editor.patch.percussion ? 1 : 3;
        for (int i = 0; i < (int) zones.size(); ++i)
        {
            const auto& z = zones[(size_t) i];
            const bool chosen = i == editor.zoneIndex;
            const float y = h * (float) (i % rows) / (float) rows, rh = h / (float) rows;
            const float x1 = xOf ((float) z.low - 0.5f), x2 = xOf ((float) z.high + 0.5f);
            g.setColour (trace.withAlpha (chosen ? 0.75f : 0.22f));
            g.fillRect (juce::Rectangle<float> (x1, y + 1.0f, juce::jmax (2.0f, x2 - x1), rh - 2.0f));
            g.setColour (chosen ? chosenTrace : ink.withAlpha (0.7f));
            g.fillRect (xOf (z.root) - 0.5f, y, 1.0f, rh);
        }
        // Abajo, las teclas: la que se pulsa, suena
        for (int n = first; n < last; ++n)
        {
            const bool black = juce::MidiMessage::isMidiNoteBlack (n);
            const float x1 = xOf ((float) n - 0.5f), x2 = xOf ((float) n + 0.5f);
            g.setColour (n == played ? chosenTrace : black ? screen.brighter (0.05f) : trace.withAlpha (n % 12 == 0 ? 0.62f : 0.42f));
            g.fillRect (juce::Rectangle<float> (x1 + 0.5f, h + 2.0f, juce::jmax (1.0f, x2 - x1 - 0.5f), keys - 3.0f));
        }
    }
    int played = -1;
    void mouseUp (const juce::MouseEvent&) override { played = -1; repaint(); }
    void mouseDown (const juce::MouseEvent& e) override
    {
        const float note = (float) first + (float) e.x * (float) (last - first) / (float) juce::jmax (1, getWidth());
        // La zona de esa tecla: la que la tiene dentro y con la nota más cerca; si ninguna, la más cercana
        int best = 0;
        float bestDistance = 1.0e9f;
        const auto& zones = editor.patch.zones;
        for (int i = 0; i < (int) zones.size(); ++i)
        {
            const auto& z = zones[(size_t) i];
            const bool inside = note >= (float) z.low - 0.5f && note <= (float) z.high + 0.5f;
            const float d = std::abs (z.root - note) + (inside ? 0.0f : 1000.0f);
            if (d < bestDistance) { bestDistance = d; best = i; }
        }
        editor.zoneIndex = best;
        played = juce::jlimit (0, 127, juce::roundToInt (note));
        editor.refresh();
        // Suena la tecla que se ha pulsado (en una batería, si ahí no hay golpe, el de la zona)
        if (instrumentpreview::on())
            editor.synth.auditionNote (editor.patch.percussion && bestDistance >= 1000.0f ? zones[(size_t) best].low : played,
                                       editor.patch.sustained && ! editor.patch.oneShot ? 0.7 : 0.25);
    }
    AdditiveEditor& editor;
};

//==============================================================================
AdditiveEditor::AdditiveEditor (AdditiveSynth& s) : juce::AudioProcessorEditor (s), synth (s), patch (s.getPatch())
{
    auto button = [this] (juce::TextButton& b, const juce::String& text, std::function<void()> fn, const juce::String& tip)
    {
        b.setButtonText (text);
        b.onClick = std::move (fn);
        b.setTooltip (tip);
        addAndMakeVisible (b);
    };
    button (importButton, txt ("Importar..."), [this] { importFiles(); }, txt ("Sonidos y bancos aditivos (.aditivo), uno o varios archivos"));
    button (exportButton, txt ("Exportar ▼"), [this]
    {
        juce::PopupMenu m;
        m.addItem (1, txt ("Este sonido (.aditivo)..."));
        m.addItem (2, txt ("El banco que se ve, entero (.aditivo)..."));
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (exportButton), [safe = juce::Component::SafePointer<AdditiveEditor> (this)] (int r)
        {
            if (safe != nullptr && r > 0) safe->exportPatch (r == 2);
        });
    }, txt ("A un archivo, para llevarlo a otro equipo o guardarlo aparte"));
    button (saveButton, txt ("Guardar como..."), [this] { saveMine(); }, txt ("Guardar este sonido con un nombre, en «Los tuyos»"));
    button (removeButton, "Eliminar...", [this] { removeCurrent(); }, txt ("Quitar de la lista el banco importado, o el sonido tuyo elegido"));
    button (testButton, "Probar", [this] { synth.auditionInstrument(); }, txt ("Tres de las notas que tiene medidas (o sus primeros golpes)"));
    button (otherButton, txt ("Otros instrumentos..."), [this] { if (auto& f = AdditiveSynth::onChooseOtherInstrument()) f (synth); },
            txt ("Muestras, FM, plugins, General MIDI..."));
    button (undoButton, "Deshacer", [this] { undo (false); }, txt ("Deja el sonido como estaba antes del último cambio (Ctrl+Z)"));
    button (redoButton, "Rehacer", [this] { undo (true); }, txt ("Vuelve a hacer lo deshecho (Ctrl+Y)"));
    {
        // Retoques de una vez: lo que se suele querer, sin ir barra por barra
        struct Retouch { const char* name; const char* tip; };
        static const Retouch retouches[] = {
            { "Más brillante", "Sube los parciales altos (y baja un poco los bajos): suena más claro" },
            { "Más apagado", "Baja los parciales altos: suena más oscuro, más redondo" },
            { "Suavizar", "Iguala cada parcial con sus vecinos: quita picos y huecos" },
            { "Más larga", "Todo lo que pasa en la nota, más despacio: tarda más en apagarse" },
            { "Más corta", "Todo lo que pasa en la nota, más deprisa: se apaga antes" },
            { "Más ruido", "Sube el ruido (soplo, golpe, roce) de esta zona" },
            { "Menos ruido", "Baja el ruido de esta zona" } };
        for (int i = 0; i < (int) std::size (retouches); ++i)
        {
            auto* b = retouchButtons.add (new juce::TextButton());
            button (*b, txt (retouches[i].name), [this, i] { retouch (i); }, txt (retouches[i].tip));
        }
        retouchLabel.setText (txt ("Retocar:"), juce::dontSendNotification);
        retouchLabel.setFont (juce::FontOptions (13.0f, juce::Font::bold));
        retouchLabel.setColour (juce::Label::textColourId, style::readable (juce::Colours::black, style::windowFace()));
        addAndMakeVisible (retouchLabel);
    }
    button (addZoneButton, "+", [this]
    {
        if ((int) patch.zones.size() >= P::maxZones) return;
        remember();
        auto z = zone();
        z.root = juce::jlimit (0.0f, 127.0f, z.root + (patch.percussion ? 1.0f : 5.0f));
        if (patch.percussion) z.low = z.high = juce::roundToInt (z.root);
        patch.zones.push_back (z);
        zoneIndex = (int) patch.zones.size() - 1;
        changed();
        refresh();
    }, txt ("Otra zona, copia de la elegida (luego se le pone su nota y sus teclas)"));
    button (removeZoneButton, juce::String::fromUTF8 ("−"), [this]
    {
        if (patch.zones.size() <= 1) return;
        remember();
        patch.zones.erase (patch.zones.begin() + zoneIndex);
        zoneIndex = juce::jmin (zoneIndex, (int) patch.zones.size() - 1);
        changed();
        refresh();
    }, txt ("Quitar la zona elegida"));
    button (addPointButton, "+", [this]
    {
        ask (txt ("Otro momento"), txt ("A cuántos milisegundos del principio de la nota:"),
             juce::String (juce::roundToInt (patch.times[(size_t) point] * 1000.0f + 20.0f)), [this] (const juce::String& text)
        {
            remember();
            const int at = patch.addPoint (juce::jlimit (0.0f, 60.0f, (float) text.replaceCharacter (',', '.').getDoubleValue() / 1000.0f));
            if (at < 0) return;
            point = at;
            changed();
            refresh();
        });
    }, txt ("Otro momento: cada dato empieza valiendo lo que le toca entre sus vecinos"));
    button (removePointButton, juce::String::fromUTF8 ("−"), [this]
    {
        if (patch.numPoints() <= 1) return;
        remember();
        patch.removePoint (point);
        point = juce::jmin (point, patch.numPoints() - 1);
        changed();
        refresh();
    }, txt ("Quitar el momento elegido"));
    button (addPartialButton, txt ("+ parcial"), [this]
    {
        ask (txt ("Otro parcial"), txt ("Cuántas veces la frecuencia de la nota (1: la nota; 2: su octava; 2.76: lo que sea):"),
             juce::String (zone().numPartials() + 1), [this] (const juce::String& text)
        {
            const float ratio = (float) text.replaceCharacter (',', '.').getDoubleValue();
            if (ratio <= 0.0f) return;
            remember();
            patch.addPartial (zone(), ratio, -30.0f);
            changed();
            refresh();
        });
    }, txt ("Añadir un parcial a esta zona (empieza a -30 dB en todos los momentos)"));

    auto view = [this] (juce::TextButton& b, const juce::String& text, const juce::String& tip, bool curve)
    {
        b.setButtonText (text);
        b.setTooltip (tip);
        b.setClickingTogglesState (true);
        b.setRadioGroupId (71);
        b.setConnectedEdges (curve ? juce::Button::ConnectedOnLeft : juce::Button::ConnectedOnRight);
        b.setToggleState (additiveview::curve() == curve, juce::dontSendNotification);
        b.onClick = [this, &b, curve]
        {
            if (! b.getToggleState() || additiveview::curve() == curve) return;
            additiveview::curve() = curve;
            if (auto& f = additiveview::onCurveChanged()) f (curve);
            partialBars->repaint();
            noiseBars->repaint();
        };
        addAndMakeVisible (b);
    };
    view (barsButton, txt ("Barras"), txt ("Los parciales y el ruido, como barras"), false);
    view (curveButton, txt ("Curva"), txt ("Los parciales y el ruido, como una curva que se dibuja arrastrando"), true);

    auto toggle = [this] (juce::ToggleButton& b, const juce::String& text, const juce::String& tip, bool P::* member)
    {
        b.setButtonText (text);
        b.setTooltip (tip);
        const auto ink = style::readable (juce::Colours::black, style::windowFace().brighter (0.10f));
        b.setColour (juce::ToggleButton::textColourId, ink);
        b.setColour (juce::ToggleButton::tickColourId, ink);
        b.setColour (juce::ToggleButton::tickDisabledColourId, ink.withAlpha (0.5f));
        b.onClick = [this, &b, member]
        {
            if (updating) return;
            remember();
            patch.*member = b.getToggleState();
            changed();
            refresh();
        };
        addAndMakeVisible (b);
    };
    {
        allZonesBox.setButtonText (txt ("Todas las zonas"));
        allZonesBox.setTooltip (txt ("Los retoques (más brillante, suavizar...) se hacen en todas las zonas a la vez, no solo en la elegida"));
        const auto ink = style::readable (juce::Colours::black, style::windowFace());
        allZonesBox.setColour (juce::ToggleButton::textColourId, ink);
        allZonesBox.setColour (juce::ToggleButton::tickColourId, ink);
        allZonesBox.setColour (juce::ToggleButton::tickDisabledColourId, ink.withAlpha (0.5f));
        addAndMakeVisible (allZonesBox);
    }
    toggle (sustainedBox, txt ("Sostenido"), txt ("Mientras la tecla está pulsada se queda en el momento marcado (clic derecho en un momento: «Sostener aquí»)"), &P::sustained);
    toggle (oneShotBox, txt ("No atiende a soltar"), txt ("Suena entero aunque se suelte la tecla (golpes, campanas)"), &P::oneShot);
    toggle (blendBox, txt ("Fundir zonas"), txt ("Entre dos notas medidas, la mezcla de las dos"), &P::blend);
    toggle (percussionBox, juce::String::fromUTF8 ("Batería"), txt ("Cada tecla, su golpe; las teclas sin zona no suenan"), &P::percussion);

    status.setFont (juce::FontOptions (12.0f));
    status.setColour (juce::Label::textColourId, style::readable (juce::Colours::black, style::windowFace()));
    status.setMinimumHorizontalScale (0.7f);
    addAndMakeVisible (status);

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

    partialBars = std::make_unique<Bars>();
    partialBars->count = [this] { return zone().numPartials(); };
    partialBars->get = [this] (int i) { return patch.dbAt (zone(), i, point); };
    partialBars->set = [this] (int i, float v, bool everyPoint)
    {
        auto& z = zone();
        const float delta = v - patch.dbAt (z, i, point);
        for (int k = 0; k < patch.numPoints(); ++k)
            if (everyPoint && k != point && patch.dbAt (z, i, k) > P::silence)
                patch.dbAt (z, i, k) = juce::jlimit (P::silence, 0.0f, patch.dbAt (z, i, k) + delta);
        patch.dbAt (z, i, point) = v;
        changed();
    };
    partialBars->caption = [this] (int i)
    {
        const float r = zone().ratios[(size_t) i];
        return std::abs (r - std::round (r)) < 0.005f ? juce::String (juce::roundToInt (r)) : juce::String (r, 2);
    };
    partialBars->describe = [this] (int i)
    {
        const auto& z = zone();
        const float r = z.ratios[(size_t) i], v = patch.dbAt (z, i, point);
        const double hz = 440.0 * std::pow (2.0, ((double) z.root - 69.0) / 12.0) * r;
        return txt ("Parcial ") + juce::String (i + 1) + juce::String::fromUTF8 (" (×") + juce::String (r, 2) + ", " + juce::String (juce::roundToInt (hz)) + " Hz): "
             + (v <= P::silence ? txt ("callado") : juce::String (v, 1) + " dB") + txt (" en ") + timeText (patch.times[(size_t) point])
             + txt ("   ·   arrastrar de lado: dibujar; con Mayús, en todos los momentos a la vez; clic derecho, más");
    };
    partialBars->say = [this] (juce::String t) { say (t); };
    partialBars->menu = [this] (int i) { partialMenu (i); };
    partialBars->touched = [this] (int i) { remember(); partial = partialBars->marked = i; timeline->repaint(); };
    partialBars->released = [this] (int) { audition(); };
    addAndMakeVisible (*partialBars);

    noiseBars = std::make_unique<Bars>();
    noiseBars->count = [] { return P::numBands; };
    noiseBars->get = [this] (int b) { const auto& z = zone(); return z.noise.empty() ? P::silence : z.noise[(size_t) (b * patch.numPoints() + point)]; };
    noiseBars->set = [this] (int b, float v, bool everyPoint)
    {
        auto& z = zone();
        patch.ensureNoise (z);
        const int points = patch.numPoints();
        const float delta = v - z.noise[(size_t) (b * points + point)];
        for (int k = 0; k < points; ++k)
            if (everyPoint && k != point && z.noise[(size_t) (b * points + k)] > P::silence)
                z.noise[(size_t) (b * points + k)] = juce::jlimit (P::silence, 0.0f, z.noise[(size_t) (b * points + k)] + delta);
        z.noise[(size_t) (b * points + point)] = v;
        changed();
    };
    noiseBars->caption = [] (int b)
    {
        const float hz = P::bandEdges()[(size_t) b];
        return hz < 1000.0f ? juce::String (juce::roundToInt (hz)) : juce::String (hz / 1000.0f, 1) + "k";
    };
    noiseBars->describe = [this] (int b)
    {
        const auto& e = P::bandEdges();
        const float v = noiseBars->get (b);
        return txt ("Ruido de ") + juce::String (juce::roundToInt (e[(size_t) b])) + txt (" a ") + juce::String (juce::roundToInt (e[(size_t) b + 1])) + " Hz: "
             + (v <= P::silence ? txt ("nada") : juce::String (v, 1) + " dB") + txt (" en ") + timeText (patch.times[(size_t) point]);
    };
    noiseBars->say = [this] (juce::String t) { say (t); };
    noiseBars->menu = [this] (int b) { noiseMenu (b); };
    noiseBars->touched = [this] (int) { remember(); };
    noiseBars->released = [this] (int) { audition(); };
    addAndMakeVisible (*noiseBars);

    timeline = std::make_unique<Timeline> (*this);
    addAndMakeVisible (*timeline);
    zoneStrip = std::make_unique<ZoneStrip> (*this);
    addAndMakeVisible (*zoneStrip);

    for (auto& p : commonParams)
        addAndMakeVisible (commonCells.add (new Cell (txt (p.name), txt (p.tip), p.lo, p.hi, p.step, p.unit, [this, &p] (float v)
        {
            if (updating) return;
            patch.*(p.member) = v;
            changed();
        })));
    addAndMakeVisible (commonCells.add (new Cell (txt ("Volumen"), txt ("El de este instrumento en la pista"), 0.0f, 100.0f, 1.0f, "", [this] (float v)
    {
        if (updating) return;
        synth.volume = v / 100.0f;
        if (auto& f = AdditiveSynth::onEdited()) f (synth);
    })));
    auto zoneCell = [this] (const char* name, const char* tip, float lo, float hi, float step, std::function<void (P::Zone&, float)> apply)
    {
        addAndMakeVisible (zoneCells.add (new Cell (txt (name), txt (tip), lo, hi, step, "", [this, apply] (float v)
        {
            if (updating) return;
            apply (zone(), v);
            patch.clamp();
            changed();
            zoneStrip->repaint();
            repaint();
        })));
    };
    zoneCell ("Nota medida", "La nota a la que suena esta zona tal cual", 0.0f, 127.0f, 1.0f, [] (P::Zone& z, float v) { z.root = v; });
    zoneCell ("Desde la tecla", "", 0.0f, 127.0f, 1.0f, [] (P::Zone& z, float v) { z.low = juce::roundToInt (v); z.high = juce::jmax (z.high, z.low); });
    zoneCell ("Hasta la tecla", "", 0.0f, 127.0f, 1.0f, [] (P::Zone& z, float v) { z.high = juce::roundToInt (v); z.low = juce::jmin (z.low, z.high); });
    zoneCell ("Sigue a la tecla", "1: el tono es el de la tecla; 0: siempre el de la nota medida (percusión)", 0.0f, 1.0f, 0.01f, [] (P::Zone& z, float v) { z.track = v; });
    {
        const P fresh;
        int i = 0;
        for (auto& p : commonParams)
        {
            auto* cell = commonCells[i++];
            cell->slider.setDoubleClickReturnValue (true, fresh.*(p.member));
            cell->setTip (cell->slider.getTooltip() + txt ("  ·  Doble clic: como viene de fábrica. Con Ctrl, más fino."));
        }
        commonCells[i]->slider.setDoubleClickReturnValue (true, 80.0);
        commonCells[i]->setTip (commonCells[i]->slider.getTooltip() + txt ("  ·  Doble clic: 80. Con Ctrl, más fino."));
        for (auto* cell : commonCells) cell->slider.onDragStart = [this] { remember(); };
        for (auto* cell : zoneCells)   cell->slider.onDragStart = [this] { remember(); };
    }
    for (int i = 0; i < 3; ++i)
    {
        auto& slider = zoneCells[i]->slider;
        slider.textFromValueFunction = [] (double v) { return noteText ((float) v); };
        slider.valueFromTextFunction = [] (const juce::String& t) -> double
        {
            if (t.trim().containsOnly ("0123456789")) return t.getIntValue();
            for (int n = 0; n <= 127; ++n)
                if (juce::MidiMessage::getMidiNoteName (n, true, true, 4).equalsIgnoreCase (t.upToFirstOccurrenceOf ("(", false, false).trim())) return n;
            return 60;
        };
        slider.updateText();
    }

    // El banco donde está el sonido que tiene
    const auto& banks = additivebank::all();
    for (int i = 0; i < (int) banks.size(); ++i)
        if (std::any_of (banks[(size_t) i].patches.begin(), banks[(size_t) i].patches.end(), [this] (const P& p) { return p == patch; }))
        {
            bankIndex = i;
            break;
        }
    point = patch.sustained ? patch.loopPoint : 0;
    fillBanks();
    refresh();
    undoButton.setEnabled (false);
    redoButton.setEnabled (false);
    setSize (1040, 720);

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

AdditiveEditor::~AdditiveEditor() = default;

P::Zone& AdditiveEditor::zone()
{
    zoneIndex = juce::jlimit (0, (int) patch.zones.size() - 1, zoneIndex);
    return patch.zones[(size_t) zoneIndex];
}

void AdditiveEditor::say (const juce::String& text) { status.setText (text, juce::dontSendNotification); }

void AdditiveEditor::ask (const juce::String& title, const juce::String& question, const juce::String& value, std::function<void (const juce::String&)> then)
{
    auto* w = new juce::AlertWindow (title, question, juce::MessageBoxIconType::NoIcon);
    w->addTextEditor ("value", value);
    w->addButton ("Aceptar", 1, juce::KeyPress (juce::KeyPress::returnKey));
    w->addButton ("Cancelar", 0, juce::KeyPress (juce::KeyPress::escapeKey));
    w->enterModalState (true, juce::ModalCallbackFunction::create ([safe = juce::Component::SafePointer<AdditiveEditor> (this), w, then] (int r)
    {
        const auto text = w->getTextEditorContents ("value").trim();
        if (r == 1 && text.isNotEmpty() && safe != nullptr) then (text);
    }), true);
    if (auto* ed = w->getTextEditor ("value")) { ed->grabKeyboardFocus(); ed->selectAll(); }
}

const additivebank::Bank& AdditiveEditor::shownBank() const
{
    const auto& banks = additivebank::all();
    return banks[(size_t) juce::jlimit (0, (int) banks.size() - 1, bankIndex)];
}

void AdditiveEditor::fillBanks (const juce::File& select)
{
    const juce::ScopedValueSetter<bool> svs (updating, true);
    const auto& banks = additivebank::all();
    if (select != juce::File())
        for (int i = 0; i < (int) banks.size(); ++i)
            if (banks[(size_t) i].file == select) bankIndex = i;
    bankIndex = juce::jlimit (0, (int) banks.size() - 1, bankIndex);
    bankBox.clear (juce::dontSendNotification);
    for (int i = 0; i < (int) banks.size(); ++i)
        bankBox.addItem (banks[(size_t) i].shownName() + " (" + juce::String (banks[(size_t) i].patches.size()) + ")", i + 1);
    bankBox.setSelectedId (bankIndex + 1, juce::dontSendNotification);
    list.updateContent();
    list.deselectAllRows();
    const auto& patches = shownBank().patches;
    for (int i = 0; i < (int) patches.size(); ++i)
        if (patches[(size_t) i] == patch)
        {
            list.selectRow (i, false, true);
            break;
        }
    removeButton.setEnabled (shownBank().file != juce::File());
    list.repaint();
}

int AdditiveEditor::getNumRows() { return (int) shownBank().patches.size(); }

void AdditiveEditor::paintListBoxItem (int row, juce::Graphics& g, int w, int h, bool selected)
{
    const auto& patches = shownBank().patches;
    if (row < 0 || row >= (int) patches.size()) return;
    const auto back = selected ? style::selectionColour() : style::field();
    g.fillAll (back);
    g.setColour (style::readable (juce::Colours::black, back));
    g.setFont (juce::FontOptions (13.5f));
    g.drawText (patches[(size_t) row].name, 6, 0, w - 8, h, juce::Justification::centredLeft, true);
}

void AdditiveEditor::listBoxItemClicked (int row, const juce::MouseEvent&)
{
    // (al elegirlo ya ha sonado; otro clic en el mismo lo vuelve a poner como estaba en el banco)
    const auto& patches = shownBank().patches;
    if (row >= 0 && row < (int) patches.size() && ! (patches[(size_t) row] == patch))
        usePatch (patches[(size_t) row]);
}

void AdditiveEditor::selectedRowsChanged (int row)
{
    const auto& patches = shownBank().patches;
    if (! updating && row >= 0 && row < (int) patches.size())
        usePatch (patches[(size_t) row]);
}

void AdditiveEditor::remember()
{
    if (! undoStack.empty() && undoStack.back() == patch) return;
    undoStack.push_back (patch);
    if (undoStack.size() > 60) undoStack.erase (undoStack.begin());
    redoStack.clear();
    undoButton.setEnabled (true);
    redoButton.setEnabled (false);
}

void AdditiveEditor::undo (bool redo)
{
    auto& from = redo ? redoStack : undoStack;
    auto& to = redo ? undoStack : redoStack;
    if (from.empty()) return;
    to.push_back (patch);
    patch = from.back();
    from.pop_back();
    synth.setPatch (patch, false);
    if (auto& f = AdditiveSynth::onEdited()) f (synth);
    fillBanks();
    refresh();
    audition();
}

bool AdditiveEditor::keyPressed (const juce::KeyPress& key)
{
    if (key == juce::KeyPress ('z', juce::ModifierKeys::commandModifier, 0)) { undo (false); return true; }
    if (key == juce::KeyPress ('y', juce::ModifierKeys::commandModifier, 0)
        || key == juce::KeyPress ('z', juce::ModifierKeys::commandModifier | juce::ModifierKeys::shiftModifier, 0)) { undo (true); return true; }
    return false;
}

void AdditiveEditor::retouch (int what)
{
    remember();
    const bool all = allZonesBox.getToggleState();
    const int points = patch.numPoints();
    for (int zi = 0; zi < (int) patch.zones.size(); ++zi)
    {
        if (! all && zi != zoneIndex) continue;
        auto& z = patch.zones[(size_t) zi];
        const int n = z.numPartials();
        if (what == 0 || what == 1)
        {
            // Más brillante o más apagado: 1,5 dB por octava, girando sobre el parcial del medio (el nivel de todo se queda)
            const float sign = what == 0 ? 1.0f : -1.0f;
            const float pivot = n > 0 ? std::log2 (juce::jmax (0.01f, z.ratios[(size_t) (n / 2)])) : 0.0f;
            for (int k = 0; k < n; ++k)
                for (int i = 0; i < points; ++i)
                    if (auto& v = patch.dbAt (z, k, i); v > P::silence)
                        v = juce::jlimit (floorDb + 1.0f, 0.0f, v + sign * 1.5f * (std::log2 (juce::jmax (0.01f, z.ratios[(size_t) k])) - pivot));
        }
        else if (what == 2)
        {
            // Suavizar: cada parcial, a medias con sus vecinos
            for (int i = 0; i < points; ++i)
            {
                std::vector<float> before;
                for (int k = 0; k < n; ++k) before.push_back (juce::jmax (floorDb, patch.dbAt (z, k, i)));
                for (int k = 0; k < n; ++k)
                {
                    const float a = before[(size_t) juce::jmax (0, k - 1)], b = before[(size_t) k], c = before[(size_t) juce::jmin (n - 1, k + 1)];
                    const float v = 0.25f * a + 0.5f * b + 0.25f * c;
                    patch.dbAt (z, k, i) = v <= floorDb + 0.5f ? P::silence : v;
                }
            }
        }
        else if ((what == 5 || what == 6) && ! z.noise.empty())
        {
            for (auto& v : z.noise)
                if (v > P::silence) v = juce::jlimit (floorDb + 1.0f, 0.0f, v + (what == 5 ? 3.0f : -3.0f));
        }
    }
    if (what == 3 || what == 4)
    {
        // Más larga o más corta: los momentos, más separados o más juntos (son los mismos para todas las zonas)
        for (auto& t : patch.times) t *= what == 3 ? 1.25f : 0.8f;
        patch.clamp();
    }
    if ((what == 5 || what == 6) && zone().noise.empty() && ! all)
        say (txt ("Esta zona no tiene ruido: arrastra una banda en «Ruido» para ponérselo."));
    changed();
    refresh();
    audition();
}

void AdditiveEditor::usePatch (const P& p)
{
    remember();
    patch = p;
    zoneIndex = 0;
    partial = 0;
    point = patch.sustained ? patch.loopPoint : 0;
    synth.setPatch (patch, false);
    if (instrumentpreview::on()) synth.auditionInstrument();
    if (auto& f = AdditiveSynth::onEdited()) f (synth);
    refresh();
}

void AdditiveEditor::changed()
{
    synth.setPatch (patch, true);
    if (auto& f = AdditiveSynth::onEdited()) f (synth);
    partialBars->repaint();
    noiseBars->repaint();
    timeline->repaint();
}

void AdditiveEditor::audition()
{
    if (! instrumentpreview::on()) return;
    const auto& z = zone();
    synth.auditionNote (patch.percussion ? z.low : juce::roundToInt (z.root), patch.sustained && ! patch.oneShot ? 0.7 : 0.25);
}

void AdditiveEditor::refresh()
{
    const juce::ScopedValueSetter<bool> svs (updating, true);
    point = juce::jlimit (0, patch.numPoints() - 1, point);
    auto& z = zone();
    partial = juce::jlimit (0, juce::jmax (0, z.numPartials() - 1), partial);
    partialBars->marked = partial;
    int i = 0;
    for (auto& p : commonParams)
        commonCells[i++]->set (patch.*(p.member));
    commonCells[i]->set (synth.volume.load() * 100.0f);
    zoneCells[0]->set (z.root);
    zoneCells[1]->set ((float) z.low);
    zoneCells[2]->set ((float) z.high);
    zoneCells[3]->set (z.track);
    sustainedBox.setToggleState (patch.sustained, juce::dontSendNotification);
    oneShotBox.setToggleState (patch.oneShot, juce::dontSendNotification);
    blendBox.setToggleState (patch.blend, juce::dontSendNotification);
    percussionBox.setToggleState (patch.percussion, juce::dontSendNotification);
    removeZoneButton.setEnabled (patch.zones.size() > 1);
    removePointButton.setEnabled (patch.numPoints() > 1);
    undoButton.setEnabled (! undoStack.empty());
    redoButton.setEnabled (! redoStack.empty());
    repaint();
}

//==============================================================================
void AdditiveEditor::partialMenu (int i)
{
    juce::PopupMenu m;
    m.addItem (1, txt ("Cuántas veces la nota..."));
    m.addItem (2, txt ("Igual en todos los momentos"));
    m.addItem (3, txt ("Callado desde este momento"));
    m.addSeparator();
    m.addItem (4, txt ("Quitar este parcial"));
    m.showMenuAsync (juce::PopupMenu::Options().withMousePosition(), [safe = juce::Component::SafePointer<AdditiveEditor> (this), i] (int r)
    {
        if (safe == nullptr || r == 0) return;
        auto& self = *safe;
        auto& z = self.zone();
        if (i >= z.numPartials()) return;
        self.remember();
        if (r == 1)
        {
            self.ask (txt ("Parcial ") + juce::String (i + 1), txt ("Cuántas veces la frecuencia de la nota:"), juce::String (z.ratios[(size_t) i], 3),
                      [safe, i] (const juce::String& text)
            {
                const float ratio = (float) text.replaceCharacter (',', '.').getDoubleValue();
                if (safe == nullptr || ratio <= 0.0f || i >= safe->zone().numPartials()) return;
                safe->zone().ratios[(size_t) i] = ratio;
                safe->patch.clamp();
                safe->changed();
                safe->refresh();
            });
            return;
        }
        if (r == 2) for (int k = 0; k < self.patch.numPoints(); ++k) self.patch.dbAt (z, i, k) = self.patch.dbAt (z, i, self.point);
        if (r == 3) for (int k = self.point; k < self.patch.numPoints(); ++k) self.patch.dbAt (z, i, k) = P::silence;
        if (r == 4) self.patch.removePartial (z, i);
        self.changed();
        self.refresh();
    });
}

void AdditiveEditor::noiseMenu (int b)
{
    juce::PopupMenu m;
    m.addItem (1, txt ("Igual en todos los momentos"));
    m.addItem (2, txt ("Sin ruido en esta banda"));
    m.addItem (3, txt ("Sin ruido en ninguna (esta zona)"));
    m.showMenuAsync (juce::PopupMenu::Options().withMousePosition(), [safe = juce::Component::SafePointer<AdditiveEditor> (this), b] (int r)
    {
        if (safe == nullptr || r == 0) return;
        auto& self = *safe;
        auto& z = self.zone();
        const int points = self.patch.numPoints();
        self.remember();
        if (r == 3) z.noise.clear();
        else
        {
            self.patch.ensureNoise (z);
            for (int k = 0; k < points; ++k)
                z.noise[(size_t) (b * points + k)] = r == 1 ? z.noise[(size_t) (b * points + self.point)] : P::silence;
        }
        self.changed();
        self.refresh();
    });
}

void AdditiveEditor::pointMenu (int i)
{
    juce::PopupMenu m;
    m.addItem (1, txt ("Sostener aquí (mientras la tecla está pulsada)"), true, patch.sustained && patch.loopPoint == i);
    m.addItem (2, txt ("Cambiar el tiempo..."));
    m.addItem (3, txt ("Quitar este momento"), patch.numPoints() > 1);
    m.showMenuAsync (juce::PopupMenu::Options().withMousePosition(), [safe = juce::Component::SafePointer<AdditiveEditor> (this), i] (int r)
    {
        if (safe == nullptr || r == 0 || i >= safe->patch.numPoints()) return;
        auto& self = *safe;
        self.remember();
        if (r == 1)
        {
            self.patch.sustained = true;
            self.patch.oneShot = false;
            self.patch.loopPoint = i;
        }
        else if (r == 2)
        {
            self.ask (txt ("Momento ") + juce::String (i + 1), txt ("A cuántos milisegundos del principio de la nota:"),
                      juce::String (self.patch.times[(size_t) i] * 1000.0f, 1), [safe, i] (const juce::String& text)
            {
                if (safe == nullptr || i >= safe->patch.numPoints()) return;
                safe->patch.times[(size_t) i] = (float) text.replaceCharacter (',', '.').getDoubleValue() / 1000.0f;
                std::sort (safe->patch.times.begin(), safe->patch.times.end());   // (los datos no cambian de sitio: solo cuándo)
                safe->patch.clamp();
                safe->changed();
                safe->refresh();
            });
            return;
        }
        else
        {
            self.patch.removePoint (i);
            self.point = juce::jmin (self.point, self.patch.numPoints() - 1);
        }
        self.changed();
        self.refresh();
    });
}

//==============================================================================
void AdditiveEditor::paint (juce::Graphics& g)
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
    const auto& z = patch.zones[(size_t) juce::jlimit (0, (int) patch.zones.size() - 1, zoneIndex)];
    panel (zoneArea, txt ("Zona ") + juce::String (zoneIndex + 1) + txt (" de ") + juce::String ((int) patch.zones.size())
                         + (z.name.isNotEmpty() ? juce::String::fromUTF8 (": «") + z.name + juce::String::fromUTF8 ("»") : juce::String())
                         + txt (" · nota ") + noteText (z.root));
    panel (timeArea, txt ("Momentos: ") + juce::String (point + 1) + txt (" de ") + juce::String (patch.numPoints()) + txt (", a ")
                         + timeText (patch.times[(size_t) juce::jlimit (0, patch.numPoints() - 1, point)]) + txt (" del principio"));
    panel (partialArea, txt ("Parciales en ese momento: ") + juce::String (z.numPartials()) + txt (" · lo fuerte que suena cada uno"));
    panel (noiseArea, txt ("Ruido en ese momento, por bandas") + (z.noise.empty() ? txt (" (esta zona no tiene)") : juce::String()));
    panel (commonArea, txt ("Todo el sonido: «") + patch.name + juce::String::fromUTF8 ("»"));
}

void AdditiveEditor::resized()
{
    auto r = getLocalBounds().reduced (10);
    auto top = r.removeFromTop (28);
    auto put = [] (juce::Rectangle<int>& row, juce::Button& b, bool right, int extra = 22)
    {
        const int w = juce::GlyphArrangement::getStringWidthInt (juce::FontOptions (15.0f), b.getButtonText()) + extra;
        b.setBounds (right ? row.removeFromRight (w) : row.removeFromLeft (w));
        if (right) row.removeFromRight (5); else row.removeFromLeft (5);
    };
    for (auto* b : { &importButton, &exportButton, &saveButton, &removeButton }) put (top, *b, false);
    put (top, otherButton, true);
    put (top, testButton, true);
    top.removeFromRight (10);
    put (top, redoButton, true);
    put (top, undoButton, true);
    r.removeFromTop (8);
    auto left = r.removeFromLeft (212);
    r.removeFromLeft (10);
    bankBox.setBounds (left.removeFromTop (26));
    left.removeFromTop (5);
    list.setBounds (left);

    const int rowH = 43;
    commonArea = r.removeFromBottom (rowH * 2 + 24 + 28);
    r.removeFromBottom (6);
    retouchArea = r.removeFromBottom (26);
    {
        auto row = retouchArea;
        retouchLabel.setBounds (row.removeFromLeft (66));
        for (auto* b : retouchButtons) put (row, *b, false, 16);
        allZonesBox.setBounds (row);
    }
    r.removeFromBottom (4);
    status.setBounds (r.removeFromBottom (18));
    r.removeFromBottom (4);
    zoneArea = r.removeFromTop (96);
    r.removeFromTop (8);
    timeArea = r.removeFromTop (92);
    r.removeFromTop (8);
    noiseArea = r.removeFromBottom (juce::jmax (90, r.getHeight() * 36 / 100));
    r.removeFromBottom (8);
    partialArea = r;

    {
        auto a = zoneArea;
        auto head = a.removeFromTop (22).reduced (6, 1);
        removeZoneButton.setBounds (head.removeFromRight (26));
        head.removeFromRight (4);
        addZoneButton.setBounds (head.removeFromRight (26));
        a = a.reduced (8, 0);
        a.removeFromBottom (5);
        auto cells = a.removeFromRight (4 * 104);
        for (int i = 0; i < zoneCells.size(); ++i)
            zoneCells[i]->setBounds (cells.removeFromLeft (104).withHeight (rowH));
        a.removeFromRight (8);
        zoneStrip->setBounds (a);
    }
    {
        auto a = timeArea;
        auto head = a.removeFromTop (22).reduced (6, 1);
        removePointButton.setBounds (head.removeFromRight (26));
        head.removeFromRight (4);
        addPointButton.setBounds (head.removeFromRight (26));
        timeline->setBounds (a.reduced (8, 0).withTrimmedBottom (6));
    }
    {
        auto a = partialArea;
        auto head = a.removeFromTop (22).reduced (6, 1);
        put (head, addPartialButton, true, 16);
        head.removeFromRight (8);
        curveButton.setBounds (head.removeFromRight (58));
        barsButton.setBounds (head.removeFromRight (58));
        partialBars->setBounds (a.reduced (8, 0).withTrimmedBottom (6));
    }
    noiseBars->setBounds (noiseArea.withTrimmedTop (22).reduced (8, 0).withTrimmedBottom (6));
    {
        auto a = commonArea.withTrimmedTop (21).reduced (5, 0);
        const int w = a.getWidth() / 9;
        for (int i = 0; i < commonCells.size(); ++i)
            commonCells[i]->setBounds (a.getX() + (i % 9) * w, a.getY() + (i / 9) * rowH, w, rowH);
        auto toggles = a.removeFromBottom (26);
        for (auto* t : { &sustainedBox, &oneShotBox, &blendBox, &percussionBox })
            put (toggles, *t, false, 40);
    }
}

//==============================================================================
void AdditiveEditor::importFiles()
{
    chooser = std::make_unique<juce::FileChooser> (txt ("Importar sonidos aditivos"), juce::File(), "*.aditivo;*.json");
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles | juce::FileBrowserComponent::canSelectMultipleItems,
                          [safe = juce::Component::SafePointer<AdditiveEditor> (this)] (const juce::FileChooser& fc)
    {
        if (safe != nullptr) safe->addFiles (fc.getResults());
    });
}

bool AdditiveEditor::isInterestedInFileDrag (const juce::StringArray& files)
{
    for (auto& f : files)
        if (juce::File (f).hasFileExtension (".aditivo")) return true;
    return false;
}

void AdditiveEditor::filesDropped (const juce::StringArray& files, int, int)
{
    juce::Array<juce::File> found;
    for (auto& f : files)
        if (juce::File (f).hasFileExtension (".aditivo")) found.add (juce::File (f));
    addFiles (found);
}

void AdditiveEditor::addFiles (const juce::Array<juce::File>& files)
{
    juce::StringArray failed;
    juce::File last;
    for (auto& f : files)
    {
        juce::String why;
        if (additivebank::addFile (f, why) > 0) last = f;
        else failed.add (f.getFileName() + ": " + why);
    }
    if (last != juce::File())
    {
        juce::File shown;
        const auto name = juce::File::createLegalFileName (last.getFileNameWithoutExtension()) + ".aditivo";
        for (auto& b : additivebank::all())
            if (b.file.getFileName() == name) shown = b.file;
        fillBanks (shown);
    }
    if (! failed.isEmpty())
        juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, txt ("Importar sonidos aditivos"), failed.joinIntoString ("\n\n"));
}

void AdditiveEditor::exportPatch (bool wholeBank)
{
    const auto name = juce::File::createLegalFileName (wholeBank ? shownBank().name : patch.name);
    chooser = std::make_unique<juce::FileChooser> (txt ("Exportar sonidos aditivos"),
        juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ((name.isNotEmpty() ? name : juce::String ("sonido")) + ".aditivo"), "*.aditivo");
    const auto text = wholeBank ? P::bankToJson (shownBank().name, shownBank().patches) : patch.toJson();
    chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::warnAboutOverwriting, [text] (const juce::FileChooser& fc)
    {
        if (const auto f = fc.getResult(); f != juce::File())
            f.withFileExtension (".aditivo").replaceWithText (text);
    });
}

void AdditiveEditor::saveMine()
{
    ask (txt ("Guardar sonido"), txt ("Nombre:"), patch.name, [this] (const juce::String& name)
    {
        patch.name = name;
        synth.setPatch (patch, true);
        additivebank::saveMine (patch);
        if (auto& f = AdditiveSynth::onEdited()) f (synth);
        fillBanks (additivebank::mineFolder());
        repaint();
    });
}

void AdditiveEditor::removeCurrent()
{
    const auto bank = shownBank();
    if (bank.file == juce::File()) return;
    juce::File target = bank.file;
    juce::String what = txt ("el banco «") + bank.name + juce::String::fromUTF8 ("»");
    if (bank.file == additivebank::mineFolder())
    {
        const int row = list.getSelectedRow();
        if (row < 0 || row >= (int) bank.patches.size()) return;
        const auto name = juce::File::createLegalFileName (bank.patches[(size_t) row].name);
        target = bank.file.getChildFile ((name.isNotEmpty() ? name : juce::String ("sonido")) + ".aditivo");
        what = txt ("el sonido «") + bank.patches[(size_t) row].name + juce::String::fromUTF8 ("»");
    }
    juce::AlertWindow::showOkCancelBox (juce::MessageBoxIconType::QuestionIcon, "Eliminar", txt ("¿Eliminar de la lista ") + what
                                        + txt ("?\n(Las pistas que lo usan lo conservan.)"), "Eliminar", "Cancelar", nullptr,
        juce::ModalCallbackFunction::create ([safe = juce::Component::SafePointer<AdditiveEditor> (this), target] (int r)
        {
            if (r != 1) return;
            target.deleteFile();
            additivebank::forget();
            if (safe != nullptr) safe->fillBanks();
        }));
}
} // namespace ss
