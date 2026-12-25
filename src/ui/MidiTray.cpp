// MidiTray.cpp
#include "MidiTray.h"
#include "../model/Song.h"

namespace ss
{
namespace
{
constexpr int rowHeight = 24, headHeight = 22, footHeight = 36, panelWidth = 320;

void drawLed (juce::Graphics& g, juce::Point<float> centre, float size, bool lit, bool alive)
{
    const auto dot = juce::Rectangle<float> (size, size).withCentre (centre);
    const auto on = juce::Colour (0xff3cff5a), off = juce::Colour (0xff1d3a22);
    if (lit)
    {
        g.setColour (on.withAlpha (0.35f));
        g.fillEllipse (dot.expanded (size * 0.3f));
    }
    g.setColour (lit ? on : off.withAlpha (alive ? 1.0f : 0.3f));
    g.fillEllipse (dot);
    g.setColour (juce::Colours::black.withAlpha (0.6f));
    g.drawEllipse (dot, 0.8f);
}
} // namespace

//==============================================================================
void MidiBadge::timerCallback()
{
    const auto now = juce::Time::getMillisecondCounter();
    const int count = activity ? activity() : 0;
    if (last >= 0 && count != last)
        litUntil = now + 140;
    last = count;
    if (const bool on = now < litUntil; on != lit)
    {
        lit = on;
        repaint();
    }
}

void MidiBadge::paint (juce::Graphics& g)
{
    g.fillAll (juce::Colour (ss::style::face)); // el mismo fondo claro que la barra de estado
    const auto r = getLocalBounds().toFloat().withSizeKeepingCentre (22.0f, 14.0f);
    const auto plug = r.withWidth (14.0f).reduced (0.6f);
    const auto ink = juce::Colour (anyDevice ? 0xff303030 : 0xff8a8a8a);
    g.setColour (ink);
    g.drawEllipse (plug, 1.3f);
    // Las cinco patillas del conector, y la muesca abajo
    for (int i = 0; i < 5; ++i)
    {
        const float a = juce::MathConstants<float>::pi * (float) (i - 2) / 4.0f; // de izquierda a derecha, por arriba
        const auto c = plug.getCentre() + juce::Point<float> (std::sin (a) * 3.9f, -std::cos (a) * 3.9f + 0.6f);
        g.fillEllipse (juce::Rectangle<float> (1.9f, 1.9f).withCentre (c));
    }
    g.fillRect (juce::Rectangle<float> (3.0f, 1.8f).withCentre ({ plug.getCentreX(), plug.getBottom() - 1.4f }));
    drawLed (g, { r.getRight() - 3.0f, r.getBottom() - 3.4f }, 5.4f, lit, anyDevice);
}

//==============================================================================
MidiDevicesPanel::MidiDevicesPanel (std::function<std::vector<MidiDeviceRow>()> s, const juce::String& empty, std::function<void()> openSettings)
    : source (std::move (s)), emptyText (empty)
{
    settings.setButtonText (txt ("Dispositivos de audio y MIDI..."));
    settings.onClick = [this, open = std::move (openSettings)]
    {
        auto go = open;
        if (auto* box = findParentComponentOfClass<juce::CallOutBox>())
            box->dismiss();
        juce::MessageManager::callAsync ([go] { if (go) go(); });
    };
    addAndMakeVisible (settings);
    rows = source();
    litUntil.assign (rows.size(), 0);
    setSize (panelWidth, contentHeight());
    startTimerHz (30);
}

int MidiDevicesPanel::contentHeight() const
{
    if (rows.empty())
        return 64 + footHeight;
    const bool ins = std::any_of (rows.begin(), rows.end(), [] (auto& r) { return r.input; });
    const bool outs = std::any_of (rows.begin(), rows.end(), [] (auto& r) { return ! r.input; });
    return 6 + (int) rows.size() * rowHeight + (ins ? headHeight : 0) + (outs ? headHeight : 0) + footHeight;
}

void MidiDevicesPanel::timerCallback()
{
    auto fresh = source();
    const bool same = fresh.size() == rows.size()
        && std::equal (fresh.begin(), fresh.end(), rows.begin(), [] (auto& a, auto& b)
                       { return a.name == b.name && a.aside == b.aside && a.input == b.input && a.connected == b.connected; });
    if (! same)
    {
        // Se ha conectado o se ha ido algo con el menú abierto
        rows = std::move (fresh);
        litUntil.assign (rows.size(), 0);
        litNow = 0;
        setSize (panelWidth, contentHeight());
        repaint();
        return;
    }
    const auto now = juce::Time::getMillisecondCounter();
    juce::uint32 lit = 0;
    for (size_t i = 0; i < rows.size() && i < 32; ++i)
    {
        if (fresh[i].count != rows[i].count)
            litUntil[i] = now + 140;
        if (fresh[i].held || now < litUntil[i])
            lit |= 1u << i;
    }
    rows = std::move (fresh);
    if (lit != litNow)
    {
        litNow = lit;
        repaint();
    }
}

void MidiDevicesPanel::paint (juce::Graphics& g)
{
    style::fillSurface (g, style::windowFace(), getLocalBounds());
    const auto ink = style::readable (juce::Colours::black, style::windowFace());
    auto r = getLocalBounds().withTrimmedBottom (footHeight).reduced (10, 3);
    if (rows.empty())
    {
        g.setColour (ink);
        g.setFont (juce::FontOptions (13.5f));
        g.drawFittedText (emptyText, r, juce::Justification::centredLeft, 3);
        return;
    }
    int section = -1;
    for (size_t i = 0; i < rows.size(); ++i)
    {
        const auto& row = rows[i];
        if (const int s = row.input ? 0 : 1; s != section)
        {
            section = s;
            g.setColour (ink.withMultipliedAlpha (0.7f));
            g.setFont (juce::FontOptions (12.0f, juce::Font::bold));
            g.drawText (row.input ? txt ("Teclados y entradas") : txt ("Salidas"), r.removeFromTop (headHeight), juce::Justification::bottomLeft);
        }
        auto line = r.removeFromTop (rowHeight);
        drawLed (g, { (float) line.getX() + 8.0f, (float) line.getCentreY() }, 10.0f, i < 32 && (litNow & (1u << i)) != 0, row.connected);
        line.removeFromLeft (22);
        const juce::Font font (juce::FontOptions (14.0f));
        g.setFont (font);
        g.setColour (ink.withMultipliedAlpha (row.connected ? 1.0f : 0.55f));
        g.drawText (row.name, line, juce::Justification::centredLeft, true);
        line.removeFromLeft (juce::jmin (line.getWidth(), juce::roundToInt (juce::GlyphArrangement::getStringWidth (font, row.name)) + 8));
        if (row.aside.isNotEmpty() && line.getWidth() > 24)
        {
            g.setColour (ink.withMultipliedAlpha (0.55f));
            g.setFont (juce::FontOptions (12.0f));
            g.drawText (row.aside, line, juce::Justification::centredRight, true);
        }
    }
}

void MidiDevicesPanel::resized()
{
    settings.setBounds (getLocalBounds().removeFromBottom (footHeight).reduced (10, 5));
}

//==============================================================================
void MidiNotice::add (const juce::String& device, bool connected)
{
    // Un aparato con entrada y salida es una sola línea; si se va y vuelve enseguida, vale lo último
    lines.erase (std::remove_if (lines.begin(), lines.end(), [&] (const Line& l) { return l.name == device; }), lines.end());
    lines.push_back ({ device, connected });
    if (lines.size() > 5)
        lines.erase (lines.begin());
    place();
    setVisible (true);
    toFront (false);
    repaint();
    startTimer (5000);
}

void MidiNotice::place()
{
    if (! anchor || lines.empty() || getParentComponent() == nullptr)
        return;
    const juce::Font font (juce::FontOptions (14.0f, juce::Font::bold));
    float w = 0.0f;
    for (auto& l : lines)
        w = juce::jmax (w, juce::GlyphArrangement::getStringWidth (font, (l.connected ? txt ("Conectado: ") : txt ("Desconectado: ")) + l.name));
    const auto at = anchor();
    const int width = juce::jmin (juce::roundToInt (w) + 44, getParentWidth() - 12), height = (int) lines.size() * 22 + 14 + 7;
    setBounds (juce::jlimit (6, juce::jmax (6, getParentWidth() - width - 6), at.getCentreX() - width + 40), at.getY() - height - 1, width, height);
}

void MidiNotice::paint (juce::Graphics& g)
{
    auto body = getLocalBounds().toFloat().withTrimmedBottom (7.0f).reduced (0.8f);
    const float tip = anchor ? (float) (anchor().getCentreX() - getX()) : body.getCentreX();
    juce::Path p;
    p.addBubble (body, getLocalBounds().toFloat(), { tip, (float) getHeight() - 0.5f }, 5.0f, 10.0f);
    const auto back = style::windowFace();
    g.setColour (back);
    g.fillPath (p);
    const auto ink = style::readable (juce::Colours::black, back);
    g.setColour (ink.withAlpha (0.6f));
    g.strokePath (p, juce::PathStrokeType (1.0f));
    g.setFont (juce::FontOptions (14.0f, juce::Font::bold));
    auto r = body.reduced (10.0f, 6.0f);
    for (auto& l : lines)
    {
        auto line = r.removeFromTop (22.0f);
        const auto dot = line.removeFromLeft (18.0f);
        g.setColour (l.connected ? juce::Colour (0xff2fbf4a) : juce::Colour (0xffc75a00));
        g.fillEllipse (juce::Rectangle<float> (9.0f, 9.0f).withCentre ({ dot.getX() + 5.0f, dot.getCentreY() }));
        g.setColour (ink);
        g.drawText ((l.connected ? txt ("Conectado: ") : txt ("Desconectado: ")) + l.name, line, juce::Justification::centredLeft, true);
    }
}
} // namespace ss
