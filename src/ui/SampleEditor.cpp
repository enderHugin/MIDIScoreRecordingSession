// SampleEditor.cpp
#include "SampleEditor.h"
#include "Working.h"
#include "Style.h"
#include "../model/Song.h"
#include "../audio/AudioInput.h"
#include <atomic>
#include <map>

namespace ss
{
namespace
{
const juce::Colour screen { 0xff10241a }, trace { 0xff3dff6a }, loopColour { 0xffffc23d }, susColour { 0xff45d6ff },
                   startColour { 0xff6dff8f }, endColour { 0xffff6060 };

juce::String noteText (int n) { return juce::MidiMessage::getMidiNoteName (juce::jlimit (0, 127, n), true, true, 4); }

/** Color de cada muestra (en el teclado y en la lista). */
juce::Colour sampleColour (int i)
{
    static const juce::uint32 c[] = { 0xff2e9d57, 0xff3f6fb5, 0xffd9822b, 0xff7a4fc4, 0xff1b8f96, 0xffc0392b, 0xff8e7d1f, 0xffb0479a };
    return juce::Colour (c[(size_t) juce::jmax (0, i) % 8]);
}

juce::String loopNames (int i)
{
    static const char* n[] = { "no", "hacia delante", "ida y vuelta", "hacia atr\xc3\xa1s" };
    return juce::String::fromUTF8 (n[juce::jlimit (0, 3, i)]);
}
} // namespace

//==============================================================================
/** La forma de onda de una muestra, con sus marcas (principio, final, bucle, bucle de sostenido) que se
    arrastran. La rueda acerca y aleja; con Mayúsculas, desplaza. */
class SampleEditor::WaveView : public juce::Component
{
public:
    std::function<SampleInstrument::Sample*()> sample;
    std::function<void()> onEdit;            // se ha movido una marca
    std::function<std::vector<double>()> playing;
    double viewStart = 0, viewEnd = 0;
    bool loopGesture = false;   // Ctrl+clic en la onda: se está marcando el bucle
    int loopDown = 0;
    juce::uint32 version = 0;                 // cambia con cada edición del sonido (para rehacer el dibujo)
    juce::String highlight;                   // la marca que se está cambiando (nombre del mando), iluminada

    void fit()
    {
        if (auto* s = sample ? sample() : nullptr)
        {
            viewStart = 0;
            viewEnd = juce::jmax (1, s->length());
        }
        cacheKey.clear();
        repaint();
    }

    void paint (juce::Graphics& g) override
    {
        const auto r = getLocalBounds().toFloat();
        g.setColour (screen);
        g.fillRoundedRectangle (r, 5.0f);
        auto* s = sample ? sample() : nullptr;
        if (s == nullptr || s->length() == 0)
        {
            g.setColour (trace.withAlpha (0.7f));
            g.setFont (juce::FontOptions (15.0f));
            g.drawText (txt ("Abre un archivo de sonido (WAV, AIFF, FLAC, IFF/8SVX, S3I, XI, ITS, ITI...) o arrástralo aquí"),
                        getLocalBounds(), juce::Justification::centred);
            return;
        }
        if (viewEnd <= viewStart)
            fit();
        // Zonas: lo que suena, el bucle y el de sostenido
        auto shade = [&] (int a, int b, juce::Colour c)
        {
            const float x0 = xFor (a), x1 = xFor (b);
            if (x1 > x0)
            {
                g.setColour (c);
                g.fillRect (juce::Rectangle<float> (x0, r.getY(), x1 - x0, r.getHeight()));
            }
        };
        shade (0, s->start, juce::Colours::black.withAlpha (0.35f));
        shade (s->playEnd(), s->length(), juce::Colours::black.withAlpha (0.35f));
        const bool loopLit = highlight.startsWith ("Loop"), susLit = highlight.startsWith ("Sus");
        if (s->loop != SampleInstrument::Loop::Off)
            shade (s->loopStart, juce::jmin (s->loopEnd, s->playEnd()), loopColour.withAlpha (loopLit ? 0.32f : 0.13f));
        if (s->sustainLoop != SampleInstrument::Loop::Off)
            shade (s->sustainStart, juce::jmin (s->sustainEnd, s->playEnd()), susColour.withAlpha (susLit ? 0.32f : 0.13f));
        // Lo de un bucle que queda después del Fin no suena: rayado
        auto beyond = [&] (int a, int b, juce::Colour c)
        {
            const int from = juce::jmax (a, s->playEnd());
            if (b <= from) return;
            const float x0 = xFor (from), x1 = xFor (b);
            g.setColour (c.withAlpha (0.5f));
            for (float x = x0 - r.getHeight(); x < x1; x += 8.0f)
            {
                juce::Graphics::ScopedSaveState save (g);
                g.reduceClipRegion (juce::Rectangle<float> (x0, r.getY(), x1 - x0, r.getHeight()).toNearestInt());
                g.drawLine (x, r.getBottom(), x + r.getHeight(), r.getY(), 1.0f);
            }
        };
        if (s->loop != SampleInstrument::Loop::Off) beyond (s->loopStart, s->loopEnd, loopColour);
        if (s->sustainLoop != SampleInstrument::Loop::Off) beyond (s->sustainStart, s->sustainEnd, susColour);

        // La onda (mínimo y máximo de cada columna), guardada mientras no cambie
        const juce::String key = juce::String ((juce::pointer_sized_int) s) + "|" + juce::String (version) + "|" + juce::String (viewStart) + "|"
                               + juce::String (viewEnd) + "|" + juce::String (getWidth()) + "|" + juce::String (getHeight());
        if (key != cacheKey)
        {
            cacheKey = key;
            cache.clear();
            const int chs = s->data.getNumChannels();
            const float laneH = r.getHeight() / (float) chs;
            for (int ch = 0; ch < chs; ++ch)
            {
                const float mid = r.getY() + laneH * ((float) ch + 0.5f), half = laneH * 0.46f;
                const float* d = s->data.getReadPointer (ch);
                juce::Path p;
                const int w = getWidth();
                const double perPixel = (viewEnd - viewStart) / juce::jmax (1, w);
                if (perPixel < 3.0)
                {
                    // De cerca: la línea, muestra a muestra
                    juce::Path line;
                    const int a = juce::jmax (0, (int) viewStart - 1), b = juce::jmin (s->length(), (int) viewEnd + 2);
                    for (int i = a; i < b; ++i)
                    {
                        const float x = xFor (i), y = mid - d[i] * half;
                        if (i == a) line.startNewSubPath (x, y); else line.lineTo (x, y);
                    }
                    juce::PathStrokeType (1.2f).createStrokedPath (p, line);
                    cache.addPath (p);
                    continue;
                }
                for (int x = 0; x < w; ++x)
                {
                    const int a = juce::jlimit (0, s->length() - 1, (int) (viewStart + (viewEnd - viewStart) * x / w));
                    const int b = juce::jlimit (a + 1, s->length(), (int) (viewStart + (viewEnd - viewStart) * (x + 1) / w));
                    float lo = d[a], hi = d[a];
                    for (int i = a; i < b; ++i) { lo = juce::jmin (lo, d[i]); hi = juce::jmax (hi, d[i]); }
                    p.addRectangle ((float) x, mid - hi * half, 1.0f, juce::jmax (1.0f, (hi - lo) * half));
                }
                cache.addPath (p);
            }
        }
        g.setColour (trace);
        g.fillPath (cache);

        // Marcas
        auto mark = [&] (int at, juce::Colour c, const juce::String& label, bool top, bool lit)
        {
            const float x = xFor (at);
            if (x < -2 || x > r.getRight() + 2) return;
            if (lit)
            {
                // La que se está cambiando (o sobre cuyo mando está el ratón): más gruesa, con halo
                g.setColour (c.withAlpha (0.35f));
                g.fillRect (x - 5.0f, r.getY(), 10.0f, r.getHeight());
                c = c.brighter (0.5f);
            }
            g.setColour (c);
            g.fillRect (x - (lit ? 1.5f : 0.5f), r.getY(), lit ? 3.0f : 1.5f, r.getHeight());
            // La banderita, dentro de la vista (la del final, a la izquierda de su línea)
            const float fx = x + 20.0f > r.getRight() ? x - 19.0f : x - 1.0f;
            const juce::Rectangle<float> flag (fx, top ? r.getY() : r.getBottom() - 14.0f, 20.0f, 14.0f);
            g.fillRect (flag);
            g.setColour (juce::Colours::black);
            g.setFont (juce::FontOptions (11.0f, juce::Font::bold));
            g.drawText (label, flag, juce::Justification::centred);
        };
        mark (s->start, startColour, "I", true, highlight == "Start");
        mark (s->playEnd(), endColour, "F", true, highlight == "End");
        if (s->loop != SampleInstrument::Loop::Off)
        {
            mark (s->loopStart, loopColour, "B", false, highlight == "Loop Start" || highlight == "Loop");
            mark (s->loopEnd, loopColour, "B", false, highlight == "Loop End" || highlight == "Loop");
        }
        if (s->sustainLoop != SampleInstrument::Loop::Off)
        {
            mark (s->sustainStart, susColour, "M", false, highlight == "Sus Start" || highlight == "Sus");
            mark (s->sustainEnd, susColour, "M", false, highlight == "Sus End" || highlight == "Sus");
        }
        // Lo que suena ahora
        if (playing)
        {
            g.setColour (juce::Colours::white.withAlpha (0.85f));
            for (auto p : playing())
                g.fillRect (xFor ((int) p) - 0.5f, r.getY(), 1.0f, r.getHeight());
        }
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        dragging = nullptr;
        loopGesture = false;
        auto* s = sample ? sample() : nullptr;
        if (s == nullptr) return;
        // Como en la regla de la partitura: Ctrl+clic, principio del bucle; Alt+clic, final (si queda
        // antes del principio, se cambian); Ctrl+arrastrar, el bucle entero; Ctrl+doble clic, quitarlo
        const bool ctrl = e.mods.isCtrlDown() || e.mods.isCommandDown();
        const bool alt = e.mods.isAltDown() && ! ctrl;
        if (ctrl || alt)
        {
            if (s->end <= s->start) s->end = s->length();
            const int at = juce::jlimit (s->start, s->playEnd(), (int) std::round (sampleFor ((float) e.x)));
            const bool wasOff = s->loop == SampleInstrument::Loop::Off;
            if (ctrl && e.getNumberOfClicks() >= 2)
                s->loop = SampleInstrument::Loop::Off;
            else
            {
                if (wasOff)
                {
                    // Sin bucle aún: el que se marca, con lo que falte hasta el final (o desde el principio)
                    s->loop = SampleInstrument::Loop::Forward;
                    s->loopStart = s->start;
                    s->loopEnd = s->playEnd();
                }
                if (ctrl)
                {
                    loopGesture = true;
                    loopDown = at;
                    s->loopStart = juce::jmin (at, s->loopEnd - 2);
                }
                else if (at < s->loopStart)
                {
                    s->loopEnd = s->loopStart;
                    s->loopStart = at;
                }
                else
                    s->loopEnd = juce::jmax (at, s->loopStart + 2);
            }
            highlight = "Loop";
            repaint();
            if (onEdit) onEdit();
            return;
        }
        int* best = nullptr;
        float bestDist = 7.0f;
        auto consider = [&] (int& v, bool visible)
        {
            if (! visible) return;
            const float d = std::abs (xFor (v) - (float) e.x);
            if (d < bestDist) { bestDist = d; best = &v; }
        };
        if (s->end <= s->start) s->end = s->length();
        consider (s->start, true);
        consider (s->end, true);
        consider (s->loopStart, s->loop != SampleInstrument::Loop::Off);
        consider (s->loopEnd, s->loop != SampleInstrument::Loop::Off);
        consider (s->sustainStart, s->sustainLoop != SampleInstrument::Loop::Off);
        consider (s->sustainEnd, s->sustainLoop != SampleInstrument::Loop::Off);
        dragging = best;
        panFrom = viewStart;
        // La marca que se arrastra, iluminada
        highlight = best == &s->start ? "Start" : best == &s->end ? "End" : best == &s->loopStart ? "Loop Start" : best == &s->loopEnd ? "Loop End"
                  : best == &s->sustainStart ? "Sus Start" : best == &s->sustainEnd ? "Sus End" : "";
        repaint();
    }

    void mouseDrag (const juce::MouseEvent& e) override
    {
        auto* s = sample ? sample() : nullptr;
        if (s == nullptr) return;
        if (loopGesture)
        {
            // Ctrl+arrastrar: el bucle entero de una vez
            if (e.getDistanceFromDragStart() < 4) return;
            const int at = juce::jlimit (s->start, s->playEnd(), (int) std::round (sampleFor ((float) e.x)));
            s->loopStart = juce::jmin (loopDown, at);
            s->loopEnd = juce::jmax (s->loopStart + 2, juce::jmax (loopDown, at));
            repaint();
            if (onEdit) onEdit();
            return;
        }
        if (dragging == nullptr)
        {
            // Arrastrar el fondo: desplazar la vista
            const double span = viewEnd - viewStart;
            const double shift = -(double) e.getDistanceFromDragStartX() / juce::jmax (1, getWidth()) * span;
            viewStart = juce::jlimit (0.0, juce::jmax (0.0, s->length() - span), panFrom + shift);
            viewEnd = viewStart + span;
            repaint();
            return;
        }
        int v = juce::jlimit (0, s->length(), (int) std::round (sampleFor ((float) e.x)));
        // Cada pareja, en orden (el principio antes que el final)
        auto keep = [&] (int& a, int& b) { if (dragging == &a) v = juce::jmin (v, b - 2); if (dragging == &b) v = juce::jmax (v, a + 2); };
        keep (s->start, s->end);
        keep (s->loopStart, s->loopEnd);
        keep (s->sustainStart, s->sustainEnd);
        *dragging = juce::jlimit (0, s->length(), v);
        repaint();
        if (onEdit) onEdit();
    }

    void mouseUp (const juce::MouseEvent&) override { dragging = nullptr; loopGesture = false; highlight.clear(); repaint(); }

    void mouseMove (const juce::MouseEvent& e) override
    {
        auto* s = sample ? sample() : nullptr;
        bool near = false;
        if (s != nullptr)
            for (int v : { s->start, s->playEnd(), s->loopStart, s->loopEnd, s->sustainStart, s->sustainEnd })
                near |= std::abs (xFor (v) - (float) e.x) < 7.0f;
        setMouseCursor (near ? juce::MouseCursor::LeftRightResizeCursor : juce::MouseCursor::DraggingHandCursor);
    }

    void mouseDoubleClick (const juce::MouseEvent&) override { fit(); }

    void mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w) override
    {
        auto* s = sample ? sample() : nullptr;
        if (s == nullptr) return;
        const double span = viewEnd - viewStart;
        if (e.mods.isShiftDown() || std::abs (w.deltaX) > std::abs (w.deltaY))
        {
            const double d = (w.deltaX != 0 ? -w.deltaX : -w.deltaY) * span * 0.5;
            viewStart = juce::jlimit (0.0, juce::jmax (0.0, s->length() - span), viewStart + d);
            viewEnd = viewStart + span;
        }
        else
        {
            const double at = sampleFor ((float) e.x);
            const double k = w.deltaY > 0 ? 0.7 : 1.0 / 0.7;
            const double newSpan = juce::jlimit (16.0, (double) s->length(), span * k);
            const double frac = (at - viewStart) / juce::jmax (1.0, span);
            viewStart = juce::jlimit (0.0, juce::jmax (0.0, s->length() - newSpan), at - frac * newSpan);
            viewEnd = viewStart + newSpan;
        }
        repaint();
    }

private:
    float xFor (int sampleIndex) const { return (float) ((sampleIndex - viewStart) / juce::jmax (1.0, viewEnd - viewStart) * getWidth()); }
    double sampleFor (float x) const { return viewStart + (double) x / juce::jmax (1, getWidth()) * (viewEnd - viewStart); }
    int* dragging = nullptr;
    double panFrom = 0;
    juce::String cacheKey;
    juce::Path cache;
};

//==============================================================================
/** El teclado: cada tecla, del color de la muestra que suena con ella. Clic = escuchar;
    Mayúsculas + arrastrar = dar esas teclas a la muestra elegida. */
class SampleEditor::KeyStrip : public juce::Component,
                               public juce::SettableTooltipClient
{
public:
    std::function<const SampleInstrument&()> instrument;
    std::function<int()> selected;
    std::function<void (int note, bool on)> play;
    std::function<void (int lo, int hi)> assign;
    static constexpr int first = 12, last = 119; // C0 a B8

    void paint (juce::Graphics& g) override
    {
        const auto& inst = instrument();
        const int whites = countWhites();
        const float w = (float) getWidth() / (float) whites;
        const float h = (float) getHeight();
        // Teclas blancas
        int wi = 0;
        for (int n = first; n <= last; ++n)
            if (! isBlack (n))
            {
                const juce::Rectangle<float> k ((float) wi * w, 0.0f, w, h);
                const int smp = inst.keyMap[(size_t) n];
                auto c = juce::Colours::white;
                if (smp >= 0) c = c.interpolatedWith (sampleColour (smp), smp == selected() ? 0.75f : 0.35f);
                if (n == pressed || inRange (n)) c = c.darker (0.25f);
                g.setColour (c);
                g.fillRect (k.reduced (0.5f, 0.0f));
                if (n % 12 == 0)
                {
                    g.setColour (juce::Colours::black.withAlpha (0.7f));
                    g.setFont (juce::FontOptions (9.0f));
                    g.drawText (noteText (n), k.withTrimmedTop (h - 13), juce::Justification::centred);
                }
                ++wi;
            }
        // Teclas negras
        wi = 0;
        for (int n = first; n <= last; ++n)
        {
            if (! isBlack (n)) { ++wi; continue; }
            const juce::Rectangle<float> k ((float) wi * w - w * 0.32f, 0.0f, w * 0.64f, h * 0.6f);
            const int smp = inst.keyMap[(size_t) n];
            auto c = juce::Colour (0xff202020);
            if (smp >= 0) c = c.interpolatedWith (sampleColour (smp), smp == selected() ? 0.7f : 0.35f);
            if (n == pressed || inRange (n)) c = c.brighter (0.3f);
            g.setColour (c);
            g.fillRect (k);
        }
        g.setColour (juce::Colours::black.withAlpha (0.4f));
        g.drawRect (getLocalBounds());
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        pressed = noteAt (e.position);
        rangeFrom = e.mods.isShiftDown() ? pressed : -1;
        rangeTo = pressed;
        if (rangeFrom < 0 && pressed >= 0 && play) play (pressed, true);
        repaint();
    }
    void mouseDrag (const juce::MouseEvent& e) override
    {
        const int n = noteAt (e.position);
        if (rangeFrom >= 0) { rangeTo = n; repaint(); return; }
        if (n != pressed && n >= 0)
        {
            if (pressed >= 0 && play) play (pressed, false);
            pressed = n;
            if (play) play (pressed, true);
            repaint();
        }
    }
    void mouseUp (const juce::MouseEvent&) override
    {
        if (rangeFrom >= 0 && rangeTo >= 0 && assign)
            assign (juce::jmin (rangeFrom, rangeTo), juce::jmax (rangeFrom, rangeTo));
        else if (pressed >= 0 && play)
            play (pressed, false);
        pressed = rangeFrom = rangeTo = -1;
        repaint();
    }

private:
    int pressed = -1, rangeFrom = -1, rangeTo = -1;
    static bool isBlack (int n) { const int k = n % 12; return k == 1 || k == 3 || k == 6 || k == 8 || k == 10; }
    static int countWhites() { int c = 0; for (int n = first; n <= last; ++n) c += isBlack (n) ? 0 : 1; return c; }
    bool inRange (int n) const { return rangeFrom >= 0 && n >= juce::jmin (rangeFrom, rangeTo) && n <= juce::jmax (rangeFrom, rangeTo); }
    int noteAt (juce::Point<float> p) const
    {
        const float w = (float) getWidth() / (float) countWhites();
        int wi = 0;
        if (p.y < (float) getHeight() * 0.6f)
            for (int n = first; n <= last; ++n)
            {
                if (! isBlack (n)) { ++wi; continue; }
                if (std::abs (p.x - (float) wi * w) < w * 0.32f) return n;
            }
        wi = 0;
        for (int n = first; n <= last; ++n)
            if (! isBlack (n))
            {
                if (p.x >= (float) wi * w && p.x < (float) (wi + 1) * w) return n;
                ++wi;
            }
        return -1;
    }
};

//==============================================================================
/** Lo que entra por la entrada de audio, a un búfer reservado de antemano (el hilo del audio no
    reserva memoria). Como mucho, maxSeconds. */
struct SampleEditor::Recorder : public audioinput::Sink
{
    static constexpr int maxSeconds = 180;
    juce::AudioBuffer<float> buffer;
    std::atomic<int> written { 0 };
    std::atomic<float> peak { 0.0f };
    std::atomic<int> channelsSeen { 1 };
    double rate = 44100.0;

    explicit Recorder (double sampleRate) : rate (sampleRate)
    {
        buffer.setSize (2, (int) (sampleRate * maxSeconds));
    }
    ~Recorder() override { audioinput::setSink (nullptr); }

    void audioIn (const float* const* in, int numChannels, int numSamples) override
    {
        const int at = written.load();
        const int n = juce::jmin (numSamples, buffer.getNumSamples() - at);
        if (n <= 0) return;
        int seen = 0;
        float p = peak.load();
        for (int ch = 0; ch < 2; ++ch)
        {
            const float* src = in[juce::jmin (ch, numChannels - 1)];
            if (src == nullptr) { buffer.clear (ch, at, n); continue; }
            if (ch < numChannels) ++seen;
            buffer.copyFrom (ch, at, src, n);
            p = juce::jmax (p, juce::FloatVectorOperations::findMaximum (src, n), -juce::FloatVectorOperations::findMinimum (src, n));
        }
        peak = p;
        channelsSeen = juce::jmax (1, seen);
        written = at + n;
    }
};

void SampleEditor::toggleRecording()
{
    if (recorder != nullptr)
    {
        finishRecording();
        return;
    }
    double rate = 44100.0;
    const auto error = audioinput::enable() ? audioinput::enable() (rate) : juce::String (txt ("No hay entrada de audio."));
    if (error.isNotEmpty())
    {
        juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, txt ("Grabar audio"), error);
        return;
    }
    recorder = std::make_unique<Recorder> (rate);
    audioinput::setSink (recorder.get());
    recordButton.setButtonText (juce::String::fromUTF8 ("\xe2\x96\xa0 ") + txt ("Parar"));
}

void SampleEditor::finishRecording()
{
    if (recorder == nullptr) return;
    audioinput::setSink (nullptr); // ya no entra nada: el búfer se puede leer
    if (audioinput::disable()) audioinput::disable()();
    auto rec = std::move (recorder);
    recordButton.setButtonText (juce::String::fromUTF8 ("\xe2\x97\x8f ") + txt ("Grabar audio"));
    const int n = rec->written.load();
    // Sin el silencio del principio y del final (lo que no pasa de -50 dB)
    const float floorLevel = juce::Decibels::decibelsToGain (-50.0f);
    auto loud = [&] (int i) { return std::abs (rec->buffer.getSample (0, i)) > floorLevel || std::abs (rec->buffer.getSample (1, i)) > floorLevel; };
    int from = 0, to = n;
    while (from < to && ! loud (from)) ++from;
    while (to > from && ! loud (to - 1)) --to;
    from = juce::jmax (0, from - (int) (rec->rate * 0.01)); // un poco antes del ataque
    if (to - from < (int) (rec->rate * 0.05))
    {
        juce::AlertWindow::showAsync (juce::MessageBoxOptions().withIconType (juce::MessageBoxIconType::InfoIcon).withTitle (txt ("Grabar audio"))
                                          .withMessage (txt ("No ha llegado sonido. Mira que la entrada (micrófono, línea...) sea la buena."))
                                          .withButton (txt ("Elegir la entrada...")).withButton (txt ("Cerrar")).withAssociatedComponent (this),
                                      [] (int r) { if (auto& f = Sampler::onAudioSettings(); r == 1 && f) f(); });
        return;
    }
    SampleInstrument::Sample smp;
    smp.name = txt ("Grabación ") + juce::Time::getCurrentTime().formatted ("%H:%M:%S");
    const int channels = rec->channelsSeen.load() > 1 ? 2 : 1;
    smp.data.setSize (channels, to - from);
    for (int ch = 0; ch < channels; ++ch)
        smp.data.copyFrom (ch, 0, rec->buffer, ch, from, to - from);
    smp.rate = rec->rate;
    smp.rootNote = 60;
    changed (true);
    if (inst.samples.empty())
    {
        inst.samples.push_back (std::move (smp));
        inst.setKeys (0, 0, 127);
    }
    else
    {
        int highest = -1;
        for (int k = 0; k < 128; ++k)
            if (inst.keyMap[(size_t) k] >= 0) highest = k;
        const auto taken = inst.keysOf (selected);
        inst.samples.push_back (std::move (smp));
        const int added = (int) inst.samples.size() - 1;
        if (highest < 127)
            inst.setKeys (added, highest + 1, 127);
        else if (! taken.isEmpty()) // no quedan teclas: toma las de la muestra elegida (que se queda, sin teclas)
            inst.setKeys (added, taken.getStart(), taken.getEnd() - 1);
        else
            inst.setKeys (added, 0, 127);
    }
    changed();
    selectSample ((int) inst.samples.size() - 1);
}

//==============================================================================
SampleEditor::SampleEditor (Sampler& s) : juce::AudioProcessorEditor (s), sampler (s), inst (*s.getInstrument())
{
    auto button = [this] (juce::TextButton& b, const juce::String& text, std::function<void()> fn, const juce::String& tip)
    {
        b.setButtonText (text);
        b.onClick = std::move (fn);
        b.setTooltip (tip);
        addAndMakeVisible (b);
    };
    button (openButton, txt ("Abrir..."), [this] { openFile (false); },
            txt ("Abrir un sonido o un instrumento (WAV, AIFF, FLAC, OGG, MP3, IFF/8SVX, S3I, XI, ITS, ITI): sustituye lo que hay"));
    button (addButton, txt ("Añadir muestra..."), [this] { openFile (true); },
            txt ("Añadir otra muestra (para otras teclas: Mayúsculas + arrastrar en el teclado)"));
    button (removeButton, txt ("Quitar muestra"), [this]
    {
        if (current() == nullptr) return;
        changed (true);
        inst.samples.erase (inst.samples.begin() + selected);
        for (auto& k : inst.keyMap)
            k = k == selected ? -1 : k > selected ? k - 1 : k;
        selectSample (juce::jmax (0, selected - 1));
        changed();
    }, txt ("Quitar la muestra elegida"));
    button (recordButton, juce::String::fromUTF8 ("\xe2\x97\x8f ") + txt ("Grabar audio"), [this] { toggleRecording(); },
            txt ("Grabar por el micrófono o la entrada de línea (la de Configuración › Audio y dispositivos) una muestra nueva, hasta 3 minutos"));
    button (exportButton, txt ("Exportar WAV..."), [this] { exportWav(); }, txt ("Guardar la muestra elegida como WAV (con su bucle y su nota)"));
    button (testButton, txt ("Probar"), [this]
    {
        if (auto* smp = current())
            sampler.auditionSample (selected, smp->rootNote, 1.5); // la elegida, tenga o no teclas
    }, txt ("Toca la nota base de la muestra elegida"));
    button (undoButton, txt ("Deshacer"), [this] { undo(); }, txt ("Deshacer la última edición del sonido (invertir, recortar...)"));
    button (reverseButton, txt ("Invertir"), [this]
    {
        if (auto* smp = current()) { changed (true); SampleInstrument::reverse (*smp); changed(); }
    }, txt ("El sonido al revés (de atrás hacia delante)"));
    button (normaliseButton, txt ("Normalizar"), [this]
    {
        if (auto* smp = current()) { changed (true); SampleInstrument::normalise (*smp); changed(); }
    }, txt ("Subir el volumen hasta el máximo sin saturar"));
    button (trimButton, txt ("Recortar (de Inicio a Fin)"), [this]
    {
        if (auto* smp = current()) { changed (true); SampleInstrument::trim (*smp); changed(); wave->fit(); }
    }, txt ("Quitar lo que hay antes del Inicio y después del Fin"));
    button (fadeInButton, txt ("Fundido de entrada"), [this]
    {
        if (auto* smp = current()) { changed (true); SampleInstrument::fade (*smp, true); changed(); }
    }, txt ("De silencio a volumen entero, entre Inicio y Fin"));
    button (fadeOutButton, txt ("Fundido de salida"), [this]
    {
        if (auto* smp = current()) { changed (true); SampleInstrument::fade (*smp, false); changed(); }
    }, txt ("De volumen entero a silencio, entre Inicio y Fin"));
    button (zoomFitButton, txt ("Ver todo"), [this] { wave->fit(); }, txt ("Ver la muestra entera (o doble clic en la onda)"));
    button (dropEnvButton, txt ("Quitar la envolvente del archivo"), [this]
    {
        changed (true);
        inst.envelope = {};
        changed();
        refresh();
    }, txt ("Usar Attack, Decay, Sustain y Release en lugar de la envolvente que traía el instrumento"));

    sampleList.onChange = [this] { if (! updating) selectSample (sampleList.getSelectedItemIndex()); };
    sampleList.setTooltip (txt ("Las muestras de este instrumento"));
    addAndMakeVisible (sampleList);
    info.setFont (juce::FontOptions (13.0f));
    addAndMakeVisible (info);

    wave = std::make_unique<WaveView>();
    wave->sample = [this] { return current(); };
    wave->onEdit = [this] { changed(); refresh(); };
    wave->playing = [this]
    {
        std::vector<double> v;
        for (auto& p : sampler.playingPositions())
            if (p.first == selected) v.push_back (p.second);
        return v;
    };
    addAndMakeVisible (*wave);

    keys = std::make_unique<KeyStrip>();
    keys->instrument = [this]() -> const SampleInstrument& { return inst; };
    keys->selected = [this] { return selected; };
    keys->play = [this] (int n, bool on) { if (on) sampler.auditionNote (n, 0); else sampler.auditionOff (n); };
    keys->assign = [this] (int lo, int hi)
    {
        if (current() == nullptr) return;
        inst.setKeys (selected, lo, hi);
        changed();
        refresh();
    };
    keys->setTooltip (txt ("Clic: escuchar esa tecla. Mayúsculas + arrastrar: esas teclas, para la muestra elegida"));
    addAndMakeVisible (*keys);

    auto combo = [this] (juce::ComboBox& c, const juce::String& prefix, const juce::String& tip)
    {
        for (int i = 0; i < 4; ++i)
            c.addItem (prefix + loopNames (i), i + 1);
        c.setTooltip (tip);
        addAndMakeVisible (c);
    };
    combo (loopMode, txt ("Bucle: "), txt ("Bucle (marcas B, naranjas): no = suena una vez; hacia delante = al llegar al final del bucle vuelve a su principio; "
                          "ida y vuelta = adelante y atrás; hacia atrás = el bucle suena al revés una y otra vez. Solo cuenta hasta el Fin"));
    combo (susMode, txt ("Al mantener: "), txt ("Bucle al mantener la tecla (marcas M, azules): suena mientras se mantiene; al soltarla, sigue con el bucle normal. "
                          "Si no hay, al mantener también cuenta el normal"));
    loopMode.onChange = [this]
    {
        if (updating || current() == nullptr) return;
        auto& smp = *current();
        smp.loop = (SampleInstrument::Loop) (loopMode.getSelectedId() - 1);
        if (smp.loop != SampleInstrument::Loop::Off && smp.loopEnd - smp.loopStart < 2)
        {
            smp.loopStart = smp.start;
            smp.loopEnd = smp.playEnd();
        }
        changed();
        refresh();
    };
    susMode.onChange = [this]
    {
        if (updating || current() == nullptr) return;
        auto& smp = *current();
        smp.sustainLoop = (SampleInstrument::Loop) (susMode.getSelectedId() - 1);
        if (smp.sustainLoop != SampleInstrument::Loop::Off && smp.sustainEnd - smp.sustainStart < 2)
        {
            smp.sustainStart = smp.start;
            smp.sustainEnd = smp.playEnd();
        }
        changed();
        refresh();
    };

    struct Def { const char* name; const char* tip; double lo, hi, step; bool position; };
    const Def defs[] = {
        { "Loop Start", "Dónde empieza el bucle (marca B, naranja; en muestras)", 0, 1, 1, true },
        { "Loop End", "Dónde acaba el bucle (marca B, naranja; en muestras)", 0, 1, 1, true },
        { "Sus Start", "Dónde empieza el bucle al mantener la tecla (marca M, azul)", 0, 1, 1, true },
        { "Sus End", "Dónde acaba el bucle al mantener la tecla (marca M, azul)", 0, 1, 1, true },
        { "Start", "Desde dónde suena (marca I, verde)", 0, 1, 1, true },
        { "End", "Hasta dónde suena (marca F, roja): lo que haya después no suena, ni los bucles", 0, 1, 1, true },
        { "Root Note", "La nota que suena a la altura natural de la muestra", 0, 127, 1, false },
        { "Fine Tune", "Afinación fina, en cents (100 = un semitono)", -100, 100, 1, false },
        { "Volume", "Volumen de esta muestra (%)", 0, 200, 1, false },
        { "Pan", "A la izquierda (-) o a la derecha (+)", -100, 100, 1, false },
        { "Key Low", "La tecla más grave que toca esta muestra", 0, 127, 1, false },
        { "Key High", "La tecla más aguda que toca esta muestra", 0, 127, 1, false },
        { "Attack", "Tiempo hasta el volumen entero (s)", 0, 3, 0.001, false },
        { "Decay", "Tiempo que tarda en bajar hasta el nivel sostenido (s; 0 = no baja)", 0, 8, 0.01, false },
        { "Sustain", "Nivel mientras se mantiene la tecla", 0, 1, 0.01, false },
        { "Release", "Lo que tarda en apagarse al soltar (s)", 0.005, 6, 0.005, false },
        { "Gain", "Volumen de todo el instrumento (%)", 0, 200, 1, false },
    };
    for (auto& d : defs)
    {
        auto* f = fields.add (new Field());
        static const std::map<juce::String, const char*> shown {
            { "Loop Start", "Bucle: inicio" },
            { "Loop End", "Bucle: fin" },
            { "Sus Start", "Mantener: inicio" },
            { "Sus End", "Mantener: fin" },
            { "Start", "Inicio" },
            { "End", "Fin" },
            { "Root Note", "Nota base" },
            { "Fine Tune", "Afinación" },
            { "Volume", "Volumen" },
            { "Pan", "Panorama" },
            { "Key Low", "Tecla más grave" },
            { "Key High", "Tecla más aguda" },
            { "Attack", "Ataque" },
            { "Decay", "Caída" },
            { "Sustain", "Sostenido" },
            { "Release", "Al soltar" },
            { "Gain", "Ganancia" },
        };
        f->label.setText (shown.count (d.name) ? txt (shown.at (d.name)) : juce::String (d.name), juce::dontSendNotification);
        f->label.setFont (juce::FontOptions (13.0f, juce::Font::bold));
        f->slider.setName (d.name);
        f->slider.setSliderStyle (d.position ? juce::Slider::IncDecButtons : juce::Slider::LinearHorizontal);
        f->slider.setTextBoxStyle (d.position ? juce::Slider::TextBoxLeft : juce::Slider::TextBoxRight, false, d.position ? 84 : 58, 20);
        f->slider.setIncDecButtonsMode (juce::Slider::incDecButtonsDraggable_Horizontal);
        f->slider.setRange (d.lo, d.hi, d.step);
        f->slider.setTooltip (txt (d.tip));
        f->slider.setColour (juce::Slider::textBoxTextColourId, juce::Colours::black);
        f->slider.setColour (juce::Slider::textBoxBackgroundColourId, juce::Colours::white);
        if (juce::String (d.name) == "Root Note" || juce::String (d.name).startsWith ("Key"))
        {
            f->slider.textFromValueFunction = [] (double v) { return noteText ((int) v) + " (" + juce::String ((int) v) + ")"; };
            f->slider.setTextBoxStyle (juce::Slider::TextBoxRight, false, 74, 20);
            f->slider.updateText();
        }
        if (juce::String (d.name) == "Attack" || juce::String (d.name) == "Release" || juce::String (d.name) == "Decay")
            f->slider.setSkewFactorFromMidPoint (juce::String (d.name) == "Attack" ? 0.15 : 0.8);
        const juce::String name (d.name);
        f->slider.onValueChange = [this, f, name]
        {
            if (updating) return;
            const double v = f->slider.getValue();
            auto* smp = current();
            if (name == "Attack") inst.attack = (float) v;
            else if (name == "Decay") inst.decay = (float) v;
            else if (name == "Sustain") inst.sustain = (float) v;
            else if (name == "Release") inst.release = (float) v;
            else if (name == "Gain") inst.gain = (float) v / 100.0f;
            else if (smp == nullptr) return;
            else if (name == "Loop Start") smp->loopStart = juce::jmin ((int) v, smp->loopEnd - 2);
            else if (name == "Loop End") smp->loopEnd = juce::jmax ((int) v, smp->loopStart + 2);
            else if (name == "Sus Start") smp->sustainStart = juce::jmin ((int) v, smp->sustainEnd - 2);
            else if (name == "Sus End") smp->sustainEnd = juce::jmax ((int) v, smp->sustainStart + 2);
            else if (name == "Start") smp->start = juce::jmin ((int) v, smp->playEnd() - 2);
            else if (name == "End") smp->end = juce::jmax ((int) v, smp->start + 2);
            else if (name == "Root Note") smp->rootNote = (int) v;
            else if (name == "Fine Tune") smp->tuneCents = (float) v;
            else if (name == "Volume") smp->volume = (float) v / 100.0f;
            else if (name == "Pan") smp->pan = (float) v / 100.0f;
            else if (name == "Key Low" || name == "Key High")
            {
                const auto r = inst.keysOf (selected);
                const int lo = name == "Key Low" ? (int) v : (r.isEmpty() ? (int) v : r.getStart());
                const int hi = name == "Key High" ? (int) v : (r.isEmpty() ? (int) v : r.getEnd() - 1);
                inst.setKeys (selected, juce::jmin (lo, hi), juce::jmax (lo, hi));
            }
            changed();
            wave->repaint();
            keys->repaint();
        };
        addAndMakeVisible (f->label);
        addAndMakeVisible (f->slider);
    }

    // Al pasar el ratón por un mando (o cambiarlo), su marca se ilumina en la onda
    struct Light : juce::MouseListener
    {
        SampleEditor& owner;
        juce::String name;
        Light (SampleEditor& o, juce::String n) : owner (o), name (std::move (n)) {}
        void mouseEnter (const juce::MouseEvent&) override { owner.lightUp (name); }
        void mouseExit (const juce::MouseEvent& e) override { if (! e.mods.isAnyMouseButtonDown()) owner.lightUp ({}); }
        void mouseUp (const juce::MouseEvent&) override { owner.lightUp ({}); }
    };
    auto light = [this] (juce::Component& c, const juce::String& name)
    {
        auto* l = lights.add (new Light (*this, name));
        c.addMouseListener (l, true);
    };
    for (auto* f : fields)
    {
        const auto name = f->slider.getName();
        if (name.startsWith ("Loop") || name.startsWith ("Sus") || name == "Start" || name == "End")
        {
            light (f->slider, name);
            light (f->label, name);
        }
    }
    light (loopMode, "Loop");
    light (susMode, "Sus");

    // Arrastrar un archivo a la ventana
    selectSample (0);
    setResizable (true, true);
    setResizeLimits (860, 600, 2400, 1400);
    setSize (1040, 670);
    startTimerHz (30);

    // Espacio = reproducir / parar también con esta ventana delante (los mandos no se quedan el foco)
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
}

SampleEditor::~SampleEditor()
{
    for (auto* l : lights)
    {
        for (auto* f : fields) { f->slider.removeMouseListener (l); f->label.removeMouseListener (l); }
        loopMode.removeMouseListener (l);
        susMode.removeMouseListener (l);
    }
    if (recorder != nullptr && audioinput::disable()) audioinput::disable()(); // y en la web se cierra el micrófono
    recorder.reset(); // deja de recibir la entrada
    if (pending)
        sampler.setInstrument (inst);
}

void SampleEditor::lightUp (const juce::String& name)
{
    if (wave->highlight == name) return;
    wave->highlight = name;
    wave->repaint();
}

SampleEditor::Field* SampleEditor::field (const juce::String& name)
{
    for (auto* f : fields)
        if (f->slider.getName() == name)
            return f;
    return nullptr;
}

SampleInstrument::Sample* SampleEditor::current()
{
    return selected >= 0 && selected < (int) inst.samples.size() ? &inst.samples[(size_t) selected] : nullptr;
}

void SampleEditor::changed (bool destructive)
{
    if (destructive)
    {
        // Antes de una edición del sonido: una copia para Deshacer (las 8 últimas)
        undoStack.push_back (inst);
        if (undoStack.size() > 8)
            undoStack.erase (undoStack.begin());
        return;
    }
    ++wave->version;
    pending = true; // se pasa al instrumento en el temporizador (no a cada paso de un arrastre)
}

void SampleEditor::undo()
{
    if (undoStack.empty())
        return;
    inst = std::move (undoStack.back());
    undoStack.pop_back();
    selected = juce::jlimit (0, juce::jmax (0, (int) inst.samples.size() - 1), selected);
    changed();
    selectSample (selected);
}

void SampleEditor::timerCallback()
{
    if (pending)
    {
        pending = false;
        sampler.setInstrument (inst);
        if (auto& f = Sampler::onEdited()) f (sampler);
    }
    undoButton.setEnabled (! undoStack.empty());
    if (recorder != nullptr && audioinput::lastError().isNotEmpty())
    {
        // No se pudo abrir (en la web, sin permiso para el micrófono)
        const auto why = audioinput::lastError();
        audioinput::lastError() = {};
        audioinput::setSink (nullptr);
        recorder.reset();
        recordButton.setButtonText (juce::String::fromUTF8 ("\xe2\x97\x8f ") + txt ("Grabar audio"));
        juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, txt ("Grabar audio"), why);
    }
    if (recorder != nullptr)
    {
        // Grabando: el tiempo y el nivel en el botón; al llegar al máximo, se para
        const int secs = (int) (recorder->written.load() / recorder->rate);
        const float level = recorder->peak.exchange (0.0f);
        const int bars = juce::jlimit (0, 8, (int) std::ceil ((juce::Decibels::gainToDecibels (level, -60.0f) + 60.0f) / 7.5f));
        recordButton.setButtonText (juce::String::fromUTF8 ("\xe2\x96\xa0 ") + txt ("Parar") + " " + juce::String (secs / 60) + ":"
                                    + juce::String (secs % 60).paddedLeft ('0', 2) + "  " + juce::String::repeatedString (juce::String::fromUTF8 ("\xe2\x96\xae"), bars));
        if (recorder->written.load() >= recorder->buffer.getNumSamples())
            finishRecording();
    }
    // Por dónde va lo que suena
    const bool playing = ! sampler.playingPositions().empty();
    if (playing || wasPlaying)
        wave->repaint();
    wasPlaying = playing;
}

void SampleEditor::selectSample (int index)
{
    selected = juce::jlimit (0, juce::jmax (0, (int) inst.samples.size() - 1), index);
    {
        const juce::ScopedValueSetter<bool> svs (updating, true);
        sampleList.clear (juce::dontSendNotification);
        for (int i = 0; i < (int) inst.samples.size(); ++i)
        {
            const auto r = inst.keysOf (i);
            const auto& smp = inst.samples[(size_t) i];
            sampleList.addItem (juce::String (i + 1) + ". " + (smp.name.isNotEmpty() ? smp.name : txt ("(sin nombre)"))
                                    + (r.isEmpty() ? txt ("  (sin teclas)") : "  [" + noteText (r.getStart()) + "–" + noteText (r.getEnd() - 1) + "]"),
                                i + 1);
        }
        sampleList.setSelectedItemIndex (selected, juce::dontSendNotification);
    }
    wave->fit();
    refresh();
}

void SampleEditor::refresh()
{
    const juce::ScopedValueSetter<bool> svs (updating, true);
    auto* smp = current();
    const bool has = smp != nullptr;
    for (auto* c : std::initializer_list<juce::Component*> { &removeButton, &exportButton, &testButton, &reverseButton, &normaliseButton,
                                                             &trimButton, &fadeInButton, &fadeOutButton, &zoomFitButton, &loopMode, &susMode })
        c->setEnabled (has);
    dropEnvButton.setVisible (inst.envelope.active());
    const int len = has ? smp->length() : 1;
    auto set = [this] (const char* name, double v, double hi = -1, bool enabled = true)
    {
        if (auto* f = field (name))
        {
            if (hi >= 0) f->slider.setRange (0, juce::jmax (1.0, hi), 1);
            f->slider.setValue (v, juce::dontSendNotification);
            f->slider.setEnabled (enabled);
            f->label.setEnabled (enabled);
        }
    };
    set ("Attack", inst.attack, -1, ! inst.envelope.active());
    set ("Decay", inst.decay, -1, ! inst.envelope.active());
    set ("Sustain", inst.sustain, -1, ! inst.envelope.active());
    set ("Release", inst.release);
    set ("Gain", inst.gain * 100.0);
    if (! has)
    {
        info.setText (txt ("Sin muestras: «Abrir...» o «Añadir muestra...»"), juce::dontSendNotification);
        for (auto* n : { "Loop Start", "Loop End", "Sus Start", "Sus End", "Start", "End", "Root Note", "Fine Tune", "Volume", "Pan", "Key Low", "Key High" })
            set (n, 0, -1, false);
        return;
    }
    loopMode.setSelectedId ((int) smp->loop + 1, juce::dontSendNotification);
    susMode.setSelectedId ((int) smp->sustainLoop + 1, juce::dontSendNotification);
    const bool loopOn = smp->loop != SampleInstrument::Loop::Off, susOn = smp->sustainLoop != SampleInstrument::Loop::Off;
    set ("Loop Start", smp->loopStart, len, loopOn);
    set ("Loop End", smp->loopEnd, len, loopOn);
    set ("Sus Start", smp->sustainStart, len, susOn);
    set ("Sus End", smp->sustainEnd, len, susOn);
    set ("Start", smp->start, len);
    set ("End", smp->playEnd(), len);
    set ("Root Note", smp->rootNote);
    set ("Fine Tune", smp->tuneCents);
    set ("Volume", smp->volume * 100.0);
    set ("Pan", smp->pan * 100.0);
    const auto r = inst.keysOf (selected);
    set ("Key Low", r.isEmpty() ? 0 : r.getStart());
    set ("Key High", r.isEmpty() ? 0 : r.getEnd() - 1);
    info.setText (juce::String (juce::roundToInt (smp->rate)) + " Hz  ·  " + juce::String (smp->bits) + " bits  ·  "
                      + (smp->data.getNumChannels() > 1 ? txt ("estéreo") : txt ("mono")) + "  ·  "
                      + juce::String (smp->length() / smp->rate, 2) + " s  ·  " + juce::String (smp->length()) + txt (" muestras")
                      + (inst.envelope.active() ? txt ("  ·  envolvente del archivo (") + juce::String ((int) inst.envelope.points.size()) + txt (" puntos)") : juce::String()),
                  juce::dontSendNotification);
    keys->repaint();
    wave->repaint();
}

void SampleEditor::openFile (bool add)
{
    chooser = std::make_unique<juce::FileChooser> (add ? txt ("Añadir una muestra") : txt ("Abrir un sonido o un instrumento"),
                                                   juce::File(), SampleInstrument::fileFilter());
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
        [this, add] (const juce::FileChooser& fc)
        {
            if (fc.getResult() != juce::File())
                loadFile (fc.getResult(), add);
        });
}

bool SampleEditor::isInterestedInFileDrag (const juce::StringArray& files)
{
    for (auto& f : files)
        if (juce::File (f).hasFileExtension (SampleInstrument::fileFilter().removeCharacters ("*")))
            return true;
    return false;
}

void SampleEditor::filesDropped (const juce::StringArray& files, int, int)
{
    // Uno: lo abre (si ya hay muestras, la añade); varios: los añade todos
    for (auto& f : files)
        loadFile (juce::File (f), ! inst.samples.empty());
}

void SampleEditor::loadFile (const juce::File& file, bool add)
{
    const Working working (txt ("Abriendo «") + file.getFileName() + txt ("»..."), file.getSize() > 2 * 1024 * 1024);
    juce::String error;
    if (add && ! inst.samples.empty())
    {
        SampleInstrument::Sample smp;
        if (! SampleInstrument::loadSample (file, smp, error))
        {
            juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, txt ("No se pudo abrir"), error);
            return;
        }
        changed (true);
        // Las teclas que quedan libres por arriba (se cambian con Mayúsculas + arrastrar en el teclado)
        int highest = -1;
        for (int k = 0; k < 128; ++k)
            if (inst.keyMap[(size_t) k] >= 0) highest = k;
        const auto taken = inst.keysOf (selected);
        inst.samples.push_back (std::move (smp));
        const int index = (int) inst.samples.size() - 1;
        if (highest < 127)
            inst.setKeys (index, highest + 1, 127);
        else if (! taken.isEmpty()) // no quedan teclas: toma las de la muestra elegida
            inst.setKeys (index, taken.getStart(), taken.getEnd() - 1);
        else
            inst.setKeys (index, 0, 127);
        changed();
        selectSample (index);
        return;
    }
    SampleInstrument loaded;
    if (! SampleInstrument::load (file, loaded, error))
    {
        juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, txt ("No se pudo abrir"), error);
        return;
    }
    if (auto& f = Sampler::onFileOpened()) f (file);
    changed (true);
    inst = std::move (loaded);
    changed();
    selectSample (0);
    if (! inst.samples.empty())
        sampler.auditionSample (0, inst.samples.front().rootNote, 1.2);
}

void SampleEditor::exportWav()
{
    auto* smp = current();
    if (smp == nullptr)
        return;
    chooser = std::make_unique<juce::FileChooser> (txt ("Guardar la muestra como WAV"),
                                                   juce::File::getSpecialLocation (juce::File::userDocumentsDirectory)
                                                       .getChildFile (juce::File::createLegalFileName (smp->name.isNotEmpty() ? smp->name : "muestra") + ".wav"),
                                                   "*.wav");
    chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::warnAboutOverwriting,
        [this] (const juce::FileChooser& fc)
        {
            auto file = fc.getResult();
            if (file == juce::File() || current() == nullptr)
                return;
            if (! SampleInstrument::saveWav (*current(), file.withFileExtension (".wav")))
                juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, txt ("No se pudo guardar"), file.getFullPathName());
        });
}

void SampleEditor::paint (juce::Graphics& g)
{
    style::fillSurface (g, style::windowFace(), getLocalBounds());
    g.setFont (juce::FontOptions (13.0f, juce::Font::bold));
    const juce::String titles[] = { txt ("Muestra: dónde suena y sus bucles"), txt ("Altura y teclas"), txt ("Envolvente (volumen en el tiempo)") };
    const juce::Rectangle<int> boxes[] = { sampleBox, editBox, envBox };
    for (int i = 0; i < 3; ++i)
    {
        const auto r = boxes[i].toFloat();
        const auto panelColour = style::windowFace().brighter (0.10f);
        const float radius = style::rounded (6.0f);
        g.setColour (panelColour);
        g.fillRoundedRectangle (r, radius);
        g.setColour (panelColour.darker (0.35f));
        g.drawRoundedRectangle (r, radius, 1.0f);
        g.setColour (style::readable (juce::Colours::black, panelColour));
        g.drawText (titles[i], boxes[i].withHeight (22).withTrimmedLeft (10), juce::Justification::centredLeft);
    }
    info.setColour (juce::Label::textColourId, style::readable (juce::Colours::black, style::windowFace()));
}

void SampleEditor::resized()
{
    auto r = getLocalBounds().reduced (10);
    auto top = r.removeFromTop (28);
    for (auto* b : { &openButton, &addButton, &recordButton, &removeButton })
    {
        b->setBounds (top.removeFromLeft (juce::jmax (b->getBestWidthForHeight (28) + 16, b == &recordButton ? 190 : 0)));
        top.removeFromLeft (6);
    }
    top.removeFromLeft (6);
    for (auto* b : { &undoButton, &exportButton, &testButton })
    {
        b->setBounds (top.removeFromRight (b->getBestWidthForHeight (28) + 16));
        top.removeFromRight (6);
    }
    sampleList.setBounds (top.reduced (6, 0));
    r.removeFromTop (4);
    auto infoRow = r.removeFromTop (22);
    zoomFitButton.setBounds (infoRow.removeFromRight (90));
    info.setBounds (infoRow);
    r.removeFromTop (4);

    // Abajo: los tres recuadros y las ediciones; arriba, la onda y el teclado
    auto bottom = r.removeFromBottom (250);
    auto edits = bottom.removeFromBottom (28);
    for (auto* b : { &reverseButton, &normaliseButton, &trimButton, &fadeInButton, &fadeOutButton })
    {
        b->setBounds (edits.removeFromLeft (b->getBestWidthForHeight (28) + 16));
        edits.removeFromLeft (6);
    }
    dropEnvButton.setBounds (edits.removeFromRight (dropEnvButton.getBestWidthForHeight (28) + 16));
    bottom.removeFromBottom (8);
    keys->setBounds (r.removeFromBottom (56));
    r.removeFromBottom (6);
    wave->setBounds (r);

    const int third = (bottom.getWidth() - 16) / 3;
    sampleBox = bottom.removeFromLeft (third);
    bottom.removeFromLeft (8);
    editBox = bottom.removeFromLeft (third);
    bottom.removeFromLeft (8);
    envBox = bottom;

    auto row = [this] (juce::Rectangle<int>& box, const char* name, int labelW = 116)
    {
        auto line = box.removeFromTop (26);
        if (auto* f = field (name))
        {
            f->label.setBounds (line.removeFromLeft (labelW));
            f->slider.setBounds (line.reduced (0, 2));
        }
    };
    auto inner = [] (juce::Rectangle<int> b) { return b.withTrimmedTop (26).reduced (10, 2); };

    auto sb = inner (sampleBox);
    {
        auto line = sb.removeFromTop (26);
        auto half = line.removeFromLeft (line.getWidth() / 2);
        juce::Label* none = nullptr; juce::ignoreUnused (none);
        loopMode.setBounds (half.reduced (0, 2).withTrimmedRight (4));
        susMode.setBounds (line.reduced (0, 2).withTrimmedLeft (4));
    }
    for (auto* n : { "Loop Start", "Loop End", "Sus Start", "Sus End", "Start", "End" })
        row (sb, n);
    auto eb = inner (editBox);
    for (auto* n : { "Root Note", "Fine Tune", "Volume", "Pan", "Key Low", "Key High" })
        row (eb, n);
    auto vb = inner (envBox);
    for (auto* n : { "Attack", "Decay", "Sustain", "Release", "Gain" })
        row (vb, n, 92);
}
} // namespace ss
