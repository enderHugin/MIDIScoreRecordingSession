// ConfigPanel.cpp
#include "ConfigPanel.h"
#include "Dialogs.h"
#include "Style.h"

namespace ss
{
namespace
{
constexpr int kNavWidth = 196, kNarrow = 640, kSideWidth = 210;

int textHeight (const juce::Label& l, int width)
{
    juce::AttributedString s;
    s.append (l.getText(), l.getFont());
    juce::TextLayout layout;
    layout.createLayout (s, (float) juce::jmax (40, width - 10));
    return juce::roundToInt (std::ceil (layout.getHeight())) + 6;
}

std::unique_ptr<juce::Label> smallText (const juce::String& text)
{
    auto l = std::make_unique<juce::Label> (juce::String(), text);
    l->setFont (juce::FontOptions (12.5f));
    l->setMinimumHorizontalScale (1.0f);
    l->setJustificationType (juce::Justification::topLeft);
    l->setInterceptsMouseClicks (false, false);
    return l;
}
} // namespace

SettingsPage::SettingsPage() = default;
SettingsPage::~SettingsPage() = default;

SettingsPage::Item& SettingsPage::add (std::unique_ptr<juce::Component> c, Item::Kind kind, int height, int gap)
{
    addAndMakeVisible (*c);
    Item it;
    it.main = std::move (c);
    it.kind = kind;
    it.height = height;
    it.gap = gap;
    items.push_back (std::move (it));
    return items.back();
}

void SettingsPage::heading (const juce::String& text)
{
    auto l = std::make_unique<juce::Label> (juce::String(), text);
    l->setFont (juce::FontOptions (15.0f, juce::Font::bold));
    add (std::move (l), Item::Block, 24, items.empty() ? 0 : 14);
}

void SettingsPage::note (const juce::String& text, std::function<juce::String()> live)
{
    auto l = smallText (text);
    auto* label = l.get();
    auto& it = add (std::move (l), Item::Text, 0, 4);
    if (live)
        it.refresh = [this, label, live]
        {
            if (const auto now = live(); now != label->getText())
            {
                label->setText (now, juce::dontSendNotification);
                resized();
            }
        };
}

void SettingsPage::toggle (const juce::String& text, std::function<bool()> get, std::function<void()> flip,
                           std::function<juce::String (bool)> describe)
{
    auto b = std::make_unique<juce::ToggleButton> (text);
    auto* button = b.get();
    button->setClickingTogglesState (false);
    auto& it = add (std::move (b), Item::Toggle, 26, 6);
    if (describe)
    {
        it.side = smallText (describe (get()));
        addAndMakeVisible (*it.side);
    }
    it.refresh = [button, get, describe, side = it.side.get()]
    {
        const bool on = get();
        button->setToggleState (on, juce::dontSendNotification);
        if (side != nullptr) side->setText (describe (on), juce::dontSendNotification);
    };
    button->onClick = [flip, refresh = it.refresh] { flip(); refresh(); };
}

void SettingsPage::choice (const juce::String& title, const juce::StringArray& options, std::function<int()> get, std::function<void (int)> set)
{
    heading (title);
    const int group = nextGroup++;
    for (int i = 0; i < options.size(); ++i)
    {
        auto b = std::make_unique<juce::ToggleButton> (options[i]);
        auto* button = b.get();
        button->setRadioGroupId (group, juce::dontSendNotification);
        button->setToggleState (get() == i, juce::dontSendNotification);
        button->onClick = [button, set, i] { if (button->getToggleState()) set (i); };
        add (std::move (b), Item::Radio, 26, 0).refresh = [button, get, i]
        {
            if (get() == i && ! button->getToggleState()) button->setToggleState (true, juce::dontSendNotification);
        };
    }
}

void SettingsPage::list (const juce::String& title, std::function<void (juce::ComboBox&)> fill, std::function<int()> get, std::function<void (int)> set)
{
    auto c = std::make_unique<juce::ComboBox>();
    auto* box = c.get();
    fill (*box);
    box->setTitle (title);
    box->setSelectedId (get(), juce::dontSendNotification);
    box->onChange = [box, set] { if (box->getSelectedId() > 0) set (box->getSelectedId()); };
    auto& it = add (std::move (c), Item::Combo, 28, 8);
    it.side = std::make_unique<juce::Label> (juce::String(), title);
    it.side->setMinimumHorizontalScale (1.0f);
    addAndMakeVisible (*it.side);
    it.refresh = [box, get] { if (! box->isPopupActive()) box->setSelectedId (get(), juce::dontSendNotification); };
}

void SettingsPage::button (const juce::String& text, std::function<void()> action, const juce::String& what)
{
    auto b = std::make_unique<juce::TextButton> (text);
    b->onClick = std::move (action);
    auto& it = add (std::move (b), Item::Button, 28, 8);
    if (what.isNotEmpty())
    {
        it.side = smallText (what);
        addAndMakeVisible (*it.side);
    }
}

void SettingsPage::panel (std::unique_ptr<juce::Component> c, int height) { add (std::move (c), Item::Block, height, items.empty() ? 0 : 8); }

int SettingsPage::place (int width, bool move) const
{
    int y = 0;
    for (auto& it : items)
    {
        y += it.gap;
        int h = it.height;
        switch (it.kind)
        {
            case Item::Text:
                h = textHeight (*static_cast<juce::Label*> (it.main.get()), width);
                if (move) it.main->setBounds (0, y, width, h);
                break;
            case Item::Combo:
                if (width > 440)
                {
                    if (move)
                    {
                        it.side->setBounds (0, y, kSideWidth, h);
                        it.main->setBounds (kSideWidth, y, juce::jmin (340, width - kSideWidth), h);
                    }
                }
                else // estrecho: el título, encima
                {
                    const int th = textHeight (*it.side, width);
                    if (move)
                    {
                        it.side->setBounds (0, y, width, th);
                        it.main->setBounds (4, y + th, width - 8, h);
                    }
                    h += th;
                }
                break;
            case Item::Toggle:
            case Item::Button:
            {
                const int bw = it.kind == Item::Button ? juce::jmin (width, juce::jmax (150, static_cast<juce::TextButton*> (it.main.get())->getBestWidthForHeight (h) + 16)) : width;
                if (move) it.main->setBounds (0, y, bw, h);
                if (it.side != nullptr)
                {
                    const int inset = it.kind == Item::Toggle ? 22 : 0;
                    const int th = textHeight (*it.side, width - inset);
                    if (move) it.side->setBounds (inset, y + h, width - inset, th);
                    h += th;
                }
                break;
            }
            case Item::Block:
            case Item::Radio:
                if (move) it.main->setBounds (0, y, width, h);
                break;
        }
        y += h;
    }
    return y;
}

int SettingsPage::heightFor (int width) const { return place (width, false); }
void SettingsPage::resized() { place (getWidth(), true); }
void SettingsPage::visibilityChanged() { if (isVisible()) { timerCallback(); startTimerHz (4); } else stopTimer(); }
void SettingsPage::timerCallback() { for (auto& it : items) if (it.refresh) it.refresh(); }

//==============================================================================
class ConfigPanel::NavButton : public juce::Button
{
public:
    explicit NavButton (const juce::String& label) : juce::Button (label) { setTriggeredOnMouseDown (true); }
    void paintButton (juce::Graphics& g, bool over, bool down) override
    {
        const auto r = getLocalBounds().toFloat();
        const bool on = getToggleState();
        const auto bg = on ? style::selectionColour() : style::windowFace().darker (0.06f);
        const auto ink = findColour (juce::Label::textColourId); // la letra del tema, como la de las páginas
        if (on || over)
        {
            g.setColour (on ? bg : ink.withAlpha (down ? 0.14f : 0.07f));
            g.fillRoundedRectangle (r, 3.0f);
        }
        g.setColour (on ? style::readable (juce::Colours::white, bg) : ink);
        g.setFont (juce::FontOptions (14.0f, on ? juce::Font::bold : juce::Font::plain));
        g.drawText (getButtonText(), getLocalBounds().reduced (12, 0), juce::Justification::centredLeft, true);
    }
};

ConfigPanel::ConfigPanel (std::vector<Section> s, const juce::String& first) : sections (std::move (s))
{
    pages.resize (sections.size());
    for (int i = 0; i < (int) sections.size(); ++i)
    {
        auto* b = nav.add (new NavButton (sections[(size_t) i].title));
        b->onClick = [this, id = sections[(size_t) i].id] { show (id); };
        addAndMakeVisible (b);
        narrowNav.addItem (sections[(size_t) i].title, i + 1);
    }
    narrowNav.onChange = [this] { if (const int i = narrowNav.getSelectedId() - 1; i >= 0) show (sections[(size_t) i].id); };
    addChildComponent (narrowNav);
    viewport.setScrollBarsShown (true, true);
    addAndMakeVisible (viewport);
    setWantsKeyboardFocus (true);
    setSize (1130, 690);
    show (first);
}

ConfigPanel::~ConfigPanel() { viewport.setViewedComponent (nullptr, false); }

void ConfigPanel::show (const juce::String& id)
{
    int to = 0;
    for (int i = 0; i < (int) sections.size(); ++i)
        if (sections[(size_t) i].id == id) to = i;
    if (to == current)
        return;
    current = to;
    auto& page = pages[(size_t) to];
    if (page == nullptr && sections[(size_t) to].wait.isNotEmpty() && ! waited)
    {
        // Tarda en hacerse (pregunta al sistema): primero se ve la página, diciéndolo
        auto text = std::make_unique<SettingsPage>();
        text->heading (sections[(size_t) to].title);
        text->note (sections[(size_t) to].wait);
        page = std::move (text);
        for (int i = 0; i < nav.size(); ++i)
            nav[i]->setToggleState (i == to, juce::dontSendNotification);
        narrowNav.setSelectedId (to + 1, juce::dontSendNotification);
        for (auto& p : pages)
            if (p != nullptr) p->setVisible (p == page);
        viewport.setViewedComponent (page.get(), false);
        placePage();
        juce::Timer::callAfterDelay (60, [safe = juce::Component::SafePointer<ConfigPanel> (this), to, id]
        {
            if (safe == nullptr) return;
            const bool here = safe->current == to;
            if (here) safe->viewport.setViewedComponent (nullptr, false);
            safe->pages[(size_t) to].reset();
            if (! here) return;
            safe->current = -1;
            const juce::ScopedValueSetter<bool> made (safe->waited, true);
            safe->show (id);
        });
        return;
    }
    if (page == nullptr)
        page = sections[(size_t) to].create();
    for (int i = 0; i < nav.size(); ++i)
        nav[i]->setToggleState (i == to, juce::dontSendNotification);
    narrowNav.setSelectedId (to + 1, juce::dontSendNotification);
    for (auto& p : pages)
        if (p != nullptr) p->setVisible (p == page);
    viewport.setViewedComponent (page.get(), false);
    viewport.setViewPosition (0, 0);
    placePage();
    // El teclado, dentro del panel (Tab, flechas). Al abrirse, el sistema tarda un poco en dárselo
    juce::Timer::callAfterDelay (150, [safe = juce::Component::SafePointer<ConfigPanel> (this)]
    {
        if (safe != nullptr && safe->isShowing() && ! safe->hasKeyboardFocus (true)) safe->grabKeyboardFocus();
    });
}

void ConfigPanel::placePage()
{
    if (current < 0 || pages[(size_t) current] == nullptr)
        return;
    auto& s = sections[(size_t) current];
    auto* page = pages[(size_t) current].get();
    const int bar = viewport.getScrollBarThickness();
    int w = viewport.getWidth(), h = viewport.getHeight();
    if (auto* p = dynamic_cast<SettingsPage*> (page))
    {
        const int need = p->heightFor (w);
        page->setSize (need > h ? w - bar : w, need > h ? p->heightFor (w - bar) : h);
        return;
    }
    const bool tall = s.minHeight > h, wide = s.minWidth > w - (tall ? bar : 0);
    page->setSize (juce::jmax (s.minWidth, w - (tall ? bar : 0)), juce::jmax (s.minHeight, h - (wide ? bar : 0)));
}

void ConfigPanel::paint (juce::Graphics& g)
{
    style::fillSurface (g, style::windowFace(), getLocalBounds());
    if (navArea.isEmpty())
        return;
    g.setColour (juce::Colours::black.withAlpha (0.06f));
    g.fillRect (navArea);
    g.setColour (juce::Colours::black.withAlpha (0.25f));
    g.drawVerticalLine (navArea.getRight(), (float) navArea.getY(), (float) navArea.getBottom());
}

void ConfigPanel::resized()
{
    auto r = getLocalBounds();
    const bool narrow = r.getWidth() < kNarrow;
    narrowNav.setVisible (narrow);
    for (auto* b : nav) b->setVisible (! narrow);
    if (narrow)
    {
        navArea = {};
        narrowNav.setBounds (r.removeFromTop (44).reduced (10, 7));
    }
    else
    {
        navArea = r.removeFromLeft (kNavWidth);
        auto n = navArea.reduced (6, 6);
        const int rowH = juce::jlimit (22, 32, n.getHeight() / juce::jmax (1, nav.size()) - 2);
        for (auto* b : nav)
        {
            b->setBounds (n.removeFromTop (rowH));
            n.removeFromTop (2);
        }
    }
    viewport.setBounds (r.reduced (14, 10));
    placePage();
}
} // namespace ss
