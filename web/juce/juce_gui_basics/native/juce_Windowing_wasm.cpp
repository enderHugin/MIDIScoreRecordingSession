// juce_Windowing_wasm.cpp
/*  Ventanas de JUCE en el navegador.

    Cada ventana de JUCE (la principal, menús, diálogos, la paleta flotante...) es un <canvas>
    dentro de la página, que hace de escritorio. JUCE pinta con su renderizador por software en
    una imagen y se copia al canvas. Ratón, dedo y lápiz llegan como Pointer Events; el teclado,
    como eventos de teclado. Las ventanas con barra de título nativa la reciben de la página
    (HTML), con su botón de cerrar.

    El lado JavaScript está en web/shell/juce-web.js.
*/

#include <emscripten.h>

namespace juce
{

void juce_wasmAddFrameCallback (std::function<void()>);
extern "C" void juce_wasmFrame();

//==============================================================================
// Teclas especiales: 0x20000 + keyCode del navegador
#define JUCE_WASM_KEY(code) (0x20000 + (code))
const int KeyPress::spaceKey              = ' ';
const int KeyPress::returnKey             = JUCE_WASM_KEY (13);
const int KeyPress::escapeKey             = JUCE_WASM_KEY (27);
const int KeyPress::backspaceKey          = JUCE_WASM_KEY (8);
const int KeyPress::leftKey               = JUCE_WASM_KEY (37);
const int KeyPress::rightKey              = JUCE_WASM_KEY (39);
const int KeyPress::upKey                 = JUCE_WASM_KEY (38);
const int KeyPress::downKey               = JUCE_WASM_KEY (40);
const int KeyPress::pageUpKey             = JUCE_WASM_KEY (33);
const int KeyPress::pageDownKey           = JUCE_WASM_KEY (34);
const int KeyPress::endKey                = JUCE_WASM_KEY (35);
const int KeyPress::homeKey               = JUCE_WASM_KEY (36);
const int KeyPress::insertKey             = JUCE_WASM_KEY (45);
const int KeyPress::deleteKey             = JUCE_WASM_KEY (46);
const int KeyPress::tabKey                = JUCE_WASM_KEY (9);
const int KeyPress::F1Key                 = JUCE_WASM_KEY (112);
const int KeyPress::F2Key                 = JUCE_WASM_KEY (113);
const int KeyPress::F3Key                 = JUCE_WASM_KEY (114);
const int KeyPress::F4Key                 = JUCE_WASM_KEY (115);
const int KeyPress::F5Key                 = JUCE_WASM_KEY (116);
const int KeyPress::F6Key                 = JUCE_WASM_KEY (117);
const int KeyPress::F7Key                 = JUCE_WASM_KEY (118);
const int KeyPress::F8Key                 = JUCE_WASM_KEY (119);
const int KeyPress::F9Key                 = JUCE_WASM_KEY (120);
const int KeyPress::F10Key                = JUCE_WASM_KEY (121);
const int KeyPress::F11Key                = JUCE_WASM_KEY (122);
const int KeyPress::F12Key                = JUCE_WASM_KEY (123);
const int KeyPress::F13Key                = JUCE_WASM_KEY (124);
const int KeyPress::F14Key                = JUCE_WASM_KEY (125);
const int KeyPress::F15Key                = JUCE_WASM_KEY (126);
const int KeyPress::F16Key                = JUCE_WASM_KEY (127);
const int KeyPress::F17Key                = JUCE_WASM_KEY (128);
const int KeyPress::F18Key                = JUCE_WASM_KEY (129);
const int KeyPress::F19Key                = JUCE_WASM_KEY (130);
const int KeyPress::F20Key                = JUCE_WASM_KEY (131);
const int KeyPress::F21Key                = JUCE_WASM_KEY (132);
const int KeyPress::F22Key                = JUCE_WASM_KEY (133);
const int KeyPress::F23Key                = JUCE_WASM_KEY (134);
const int KeyPress::F24Key                = JUCE_WASM_KEY (135);
const int KeyPress::F25Key                = JUCE_WASM_KEY (300);
const int KeyPress::F26Key                = JUCE_WASM_KEY (301);
const int KeyPress::F27Key                = JUCE_WASM_KEY (302);
const int KeyPress::F28Key                = JUCE_WASM_KEY (303);
const int KeyPress::F29Key                = JUCE_WASM_KEY (304);
const int KeyPress::F30Key                = JUCE_WASM_KEY (305);
const int KeyPress::F31Key                = JUCE_WASM_KEY (306);
const int KeyPress::F32Key                = JUCE_WASM_KEY (307);
const int KeyPress::F33Key                = JUCE_WASM_KEY (308);
const int KeyPress::F34Key                = JUCE_WASM_KEY (309);
const int KeyPress::F35Key                = JUCE_WASM_KEY (310);
const int KeyPress::numberPad0            = JUCE_WASM_KEY (96);
const int KeyPress::numberPad1            = JUCE_WASM_KEY (97);
const int KeyPress::numberPad2            = JUCE_WASM_KEY (98);
const int KeyPress::numberPad3            = JUCE_WASM_KEY (99);
const int KeyPress::numberPad4            = JUCE_WASM_KEY (100);
const int KeyPress::numberPad5            = JUCE_WASM_KEY (101);
const int KeyPress::numberPad6            = JUCE_WASM_KEY (102);
const int KeyPress::numberPad7            = JUCE_WASM_KEY (103);
const int KeyPress::numberPad8            = JUCE_WASM_KEY (104);
const int KeyPress::numberPad9            = JUCE_WASM_KEY (105);
const int KeyPress::numberPadMultiply     = JUCE_WASM_KEY (106);
const int KeyPress::numberPadAdd          = JUCE_WASM_KEY (107);
const int KeyPress::numberPadSeparator    = JUCE_WASM_KEY (108);
const int KeyPress::numberPadSubtract     = JUCE_WASM_KEY (109);
const int KeyPress::numberPadDecimalPoint = JUCE_WASM_KEY (110);
const int KeyPress::numberPadDivide       = JUCE_WASM_KEY (111);
const int KeyPress::numberPadEquals       = JUCE_WASM_KEY (320);
const int KeyPress::numberPadDelete       = JUCE_WASM_KEY (321);
const int KeyPress::playKey               = JUCE_WASM_KEY (179);
const int KeyPress::stopKey               = JUCE_WASM_KEY (178);
const int KeyPress::fastForwardKey        = JUCE_WASM_KEY (176);
const int KeyPress::rewindKey             = JUCE_WASM_KEY (177);

//==============================================================================
namespace wasmwin
{
    static std::set<int> keysDown;
    static String clipboard;
    static Point<float> lastMousePos;
    static int nextId = 1;
    static constexpr int titleBarHeight = 28;

    static float pixelRatio()
    {
        return (float) EM_ASM_DOUBLE ({ return window.devicePixelRatio || 1; });
    }

    static Rectangle<int> viewport()
    {
        const int w = EM_ASM_INT ({ return Module.juceScreen().w; });
        const int h = EM_ASM_INT ({ return Module.juceScreen().h; });
        return { 0, 0, jmax (1, w), jmax (1, h) };
    }
}

//==============================================================================
class WasmComponentPeer final : public ComponentPeer
{
public:
    WasmComponentPeer (Component& comp, int flags)
        : ComponentPeer (comp, flags), id (wasmwin::nextId++)
    {
        JUCE_ASSERT_MESSAGE_MANAGER_IS_LOCKED
        scale = wasmwin::pixelRatio();
        const bool titleBar = (flags & windowHasTitleBar) != 0;
        const bool transparent = (flags & windowIsSemiTransparent) != 0 || ! comp.isOpaque();
        MAIN_THREAD_EM_ASM ({ Module.juceWin.create ($0, $1, $2, $3, $4); }, id, titleBar ? 1 : 0, transparent ? 1 : 0,
                            (flags & windowIsResizable) != 0 ? 1 : 0, (flags & windowAppearsOnTaskbar) != 0 ? 1 : 0);
        peers()[id] = this;
        setTitle (component.getName());
        if (comp.isAlwaysOnTop())
            setAlwaysOnTop (true);
        getNativeRealtimeModifiers = [] { return ModifierKeys::currentModifiers; };
        static bool registered = false;
        if (! std::exchange (registered, true))
            juce_wasmAddFrameCallback ([] { juce_wasmFrame(); });
    }

    ~WasmComponentPeer() override
    {
        peers().erase (id);
        if (focusedId == id)
            focusedId = 0;
        MAIN_THREAD_EM_ASM ({ Module.juceWin.destroy ($0); }, id);
    }

    static std::map<int, WasmComponentPeer*>& peers()
    {
        static std::map<int, WasmComponentPeer*> p;
        return p;
    }

    static WasmComponentPeer* find (int i)
    {
        auto it = peers().find (i);
        return it != peers().end() ? it->second : nullptr;
    }

    void* getNativeHandle() const override  { return (void*) (pointer_sized_int) id; }

    void setVisible (bool shouldBeVisible) override
    {
        visible = shouldBeVisible;
        EM_ASM ({ Module.juceWin.setVisible ($0, $1); }, id, visible ? 1 : 0);
        if (visible)
            repaint (bounds.withZeroOrigin());
    }

    void setTitle (const String& title) override
    {
        EM_ASM ({ Module.juceWin.setTitle ($0, UTF8ToString ($1)); }, id, title.toRawUTF8());
    }

    void setBounds (const Rectangle<int>& newBounds, bool isNowFullScreen) override
    {
        auto r = newBounds.withSize (jmax (1, newBounds.getWidth()), jmax (1, newBounds.getHeight()));
        fullScreen = isNowFullScreen;
        // Las ventanas con barra de título no se salen de la página (en una tableta no se podrían alcanzar)
        if ((styleFlags & windowHasTitleBar) != 0 && ! isNowFullScreen)
            r = r.constrainedWithin (wasmwin::viewport().withTrimmedTop (wasmwin::titleBarHeight));
        if (r == bounds && ! sizeDirty)
            return;
        const bool sizeChanged = r.getWidth() != bounds.getWidth() || r.getHeight() != bounds.getHeight() || sizeDirty;
        bounds = r;
        sizeDirty = false;
        EM_ASM ({ Module.juceWin.setBounds ($0, $1, $2, $3, $4, $5); }, id, bounds.getX(), bounds.getY(),
                bounds.getWidth(), bounds.getHeight(), (double) scale);
        if (sizeChanged)
        {
            image = {};
            repaint (bounds.withZeroOrigin());
        }
        handleMovedOrResized();
    }

    Rectangle<int> getBounds() const override   { return bounds; }

    Point<float> localToGlobal (Point<float> p) override  { return p + bounds.getPosition().toFloat(); }
    Point<float> globalToLocal (Point<float> p) override  { return p - bounds.getPosition().toFloat(); }
    using ComponentPeer::localToGlobal;
    using ComponentPeer::globalToLocal;

    void setMinimised (bool m) override     { minimised = m; setVisible (! m); }
    bool isMinimised() const override       { return minimised; }
    bool isShowing() const override         { return visible && ! minimised; }

    void setFullScreen (bool shouldBeFullScreen) override
    {
        if (shouldBeFullScreen)
        {
            if (! fullScreen)
                lastNonFullscreenBounds = bounds;
            setBounds (wasmwin::viewport(), true);
        }
        else if (fullScreen)
        {
            setBounds (lastNonFullscreenBounds.isEmpty() ? bounds.reduced (40) : lastNonFullscreenBounds, false);
        }
        component.repaint();
    }

    bool isFullScreen() const override      { return fullScreen; }

    bool contains (Point<int> localPos, bool) const override
    {
        return bounds.withZeroOrigin().contains (localPos);
    }

    OptionalBorderSize getFrameSizeIfPresent() const override
    {
        return OptionalBorderSize { getFrameSize() };
    }

    BorderSize<int> getFrameSize() const override
    {
        return (styleFlags & windowHasTitleBar) != 0 ? BorderSize<int> (wasmwin::titleBarHeight, 0, 0, 0)
                                                     : BorderSize<int>();
    }

    bool setAlwaysOnTop (bool onTop) override
    {
        EM_ASM ({ Module.juceWin.setOnTop ($0, $1); }, id, onTop ? 1 : 0);
        return true;
    }

    void toFront (bool makeActive) override
    {
        EM_ASM ({ Module.juceWin.toFront ($0); }, id);
        if (makeActive)
            grabFocus();
        handleBroughtToFront();
    }

    void toBehind (ComponentPeer* other) override
    {
        if (auto* o = dynamic_cast<WasmComponentPeer*> (other))
            EM_ASM ({ Module.juceWin.toBehind ($0, $1); }, id, o->id);
    }

    bool isFocused() const override         { return focusedId == id; }

    void grabFocus() override
    {
        if (focusedId == id)
            return;
        auto* old = find (focusedId);
        focusedId = id;
        if (old != nullptr)
            old->handleFocusLoss();
        handleFocusGain();
    }

    void repaint (const Rectangle<int>& area) override
    {
        dirty.add ((area.getIntersection (bounds.withZeroOrigin()).toFloat() * scale).getSmallestIntegerContainer());
    }

    void performAnyPendingRepaintsNow() override
    {
        if (dirty.isEmpty() || ! visible)
            return;
        const int pw = roundToInt ((float) bounds.getWidth() * scale);
        const int ph = roundToInt ((float) bounds.getHeight() * scale);
        if (image.isNull() || image.getWidth() != pw || image.getHeight() != ph)
        {
            image = Image (Image::ARGB, pw, ph, true, SoftwareImageType());
            dirty.clear();
            dirty.add (image.getBounds());
        }
        auto region = dirty;
        dirty.clear();
        region.clipTo (image.getBounds());
        if (region.isEmpty())
            return;

        const bool transparent = ! component.isOpaque();
        if (transparent)
            for (auto& r : region)
                image.clear (r);
        {
            auto g = component.getLookAndFeel().createGraphicsContext (image, {}, region);
            g->addTransform (AffineTransform::scale (scale));
            handlePaint (*g);
        }

        const Image::BitmapData data (image, Image::BitmapData::readOnly);
        for (auto r : region)
        {
            // (el hueco se reaprovecha: con toda la pantalla de un iPad son 22 MB cada vez)
            static std::vector<uint32> rgba;
            const auto needed = (size_t) r.getWidth() * (size_t) r.getHeight();
            if (rgba.size() < needed)
                rgba.resize (needed);
            auto* out = rgba.data();
            for (int y = 0; y < r.getHeight(); ++y)
            {
                auto* src = (const PixelARGB*) data.getPixelPointer (r.getX(), r.getY() + y);
                if (! transparent)
                {
                    // Opaca: solo cambia el orden de los colores (BGRA a RGBA)
                    auto* from = reinterpret_cast<const uint32*> (src);
                    for (int x = 0; x < r.getWidth(); ++x)
                    {
                        const uint32 v = from[x];
                        *out++ = 0xff000000u | ((v & 0xffu) << 16) | (v & 0xff00u) | ((v >> 16) & 0xffu);
                    }
                    continue;
                }
                for (int x = 0; x < r.getWidth(); ++x)
                {
                    auto p = src[x];
                    p.unpremultiply();
                    *out++ = (uint32) p.getRed() | ((uint32) p.getGreen() << 8) | ((uint32) p.getBlue() << 16) | ((uint32) p.getAlpha() << 24);
                }
            }
            EM_ASM ({ Module.juceWin.blit ($0, HEAPU8.subarray ($1, $1 + $4 * $5 * 4), $2, $3, $4, $5); }, id, rgba.data(),
                    r.getX(), r.getY(), r.getWidth(), r.getHeight());
        }
    }

    void setIcon (const Image&) override {}
    double getPlatformScaleFactor() const noexcept override { return scale; }
    void setAlpha (float a) override { EM_ASM ({ Module.juceWin.setAlpha ($0, $1); }, id, (double) a); }
    StringArray getAvailableRenderingEngines() override { return { "Software Renderer" }; }

    void textInputRequired (Point<int> p, TextInputTarget&) override
    {
        const auto g = localToGlobal (p.toFloat());
        EM_ASM ({ Module.juceWin.textInput ($0, $1, $2, 1); }, id, (double) g.x, (double) g.y);
    }

    void dismissPendingTextInput() override
    {
        EM_ASM ({ Module.juceWin.textInput ($0, 0, 0, 0); }, id);
    }

    // Cambios de tamaño de la página o de la densidad de píxeles
    void screenChanged()
    {
        const auto newScale = wasmwin::pixelRatio();
        if (newScale != scale)
        {
            scale = newScale;
            sizeDirty = true;
            scaleFactorListeners.call ([&] (ScaleFactorListener& l) { l.nativeScaleFactorChanged (scale); });
        }
        handleScreenSizeChange();
        if (fullScreen)
            setBounds (wasmwin::viewport(), true);
        else if (sizeDirty)
            setBounds (bounds, fullScreen);
    }

    void frame()
    {
        callVBlankListeners (Time::getMillisecondCounterHiRes() / 1000.0);
        performAnyPendingRepaintsNow();
    }

    void movedByUser (int x, int y)
    {
        setBounds (bounds.withPosition (x, y), false);
    }

    void resizedByUser (int w, int h)
    {
        auto r = bounds.withSize (w, h);
        if (constrainer != nullptr)
        {
            constrainer->checkBounds (r, bounds, Desktop::getInstance().getDisplays().getTotalBounds (true),
                                      false, false, true, true);
        }
        setBounds (r, false);
    }

    const int id;
    static int focusedId;

private:
    Rectangle<int> bounds, lastNonFullscreenBounds;
    RectangleList<int> dirty;
    Image image;
    float scale = 1.0f;
    bool visible = false, minimised = false, fullScreen = false, sizeDirty = false;
};

int WasmComponentPeer::focusedId = 0;

ComponentPeer* Component::createNewPeer (int styleFlags, void*)
{
    return new WasmComponentPeer (*this, styleFlags);
}

//==============================================================================
// Desde JavaScript

static ModifierKeys wasmMods (int m)
{
    int f = 0;
    if (m & 1)    f |= ModifierKeys::shiftModifier;
    if (m & 2)    f |= ModifierKeys::ctrlModifier;    // Ctrl, y Cmd en Mac
    if (m & 4)    f |= ModifierKeys::altModifier;
    if (m & 8)    f |= ModifierKeys::leftButtonModifier;
    if (m & 16)   f |= ModifierKeys::rightButtonModifier;
    if (m & 32)   f |= ModifierKeys::middleButtonModifier;
    return ModifierKeys (f);
}

extern "C"
{

EMSCRIPTEN_KEEPALIVE void juce_wasmFrame()
{
    for (auto& [i, p] : WasmComponentPeer::peers())
    {
        p->frame();
    }
}

/** kind: 0 ratón, 1 dedo, 2 lápiz. */
EMSCRIPTEN_KEEPALIVE void juce_wasmPointer (int peerId, float x, float y, int mods, float pressure,
                                            int kind, int touchIndex, double timeMs)
{
    auto* peer = WasmComponentPeer::find (peerId);
    if (peer == nullptr)
        return;
    const auto m = wasmMods (mods);
    const auto oldMods = ModifierKeys::currentModifiers;
    ModifierKeys::currentModifiers = m;
    if (oldMods.withoutMouseButtons() != m.withoutMouseButtons())
        peer->handleModifierKeysChange();
    wasmwin::lastMousePos = peer->localToGlobal (Point<float> (x, y));
    const auto type = kind == 1 ? MouseInputSource::InputSourceType::touch
                    : kind == 2 ? MouseInputSource::InputSourceType::pen
                                : MouseInputSource::InputSourceType::mouse;
    peer->handleMouseEvent (type, { x, y }, m, kind == 0 ? MouseInputSource::defaultPressure : pressure,
                            MouseInputSource::defaultOrientation, (int64) timeMs, {}, touchIndex);
}

EMSCRIPTEN_KEEPALIVE void juce_wasmWheel (int peerId, float x, float y, float dx, float dy, int mods, int smooth,
                                          double timeMs)
{
    auto* peer = WasmComponentPeer::find (peerId);
    if (peer == nullptr)
        return;
    ModifierKeys::currentModifiers = wasmMods (mods);
    MouseWheelDetails w;
    w.deltaX = dx;
    w.deltaY = dy;
    w.isReversed = false;
    w.isSmooth = smooth != 0;
    w.isInertial = false;
    // smooth = viene de dos dedos en la pantalla: se marca como táctil (la partitura entonces solo
    // desplaza, no cambia lo que haya debajo como haría la rueda de un ratón)
    peer->handleMouseWheel (smooth != 0 ? MouseInputSource::InputSourceType::touch : MouseInputSource::InputSourceType::mouse,
                            { x, y }, (int64) timeMs, w);
}

EMSCRIPTEN_KEEPALIVE void juce_wasmMagnify (int peerId, float x, float y, float factor, double timeMs)
{
    if (auto* peer = WasmComponentPeer::find (peerId))
        peer->handleMagnifyGesture (MouseInputSource::InputSourceType::touch, { x, y }, (int64) timeMs, factor);
}

/** Devuelve 1 si JUCE usó la tecla (para que el navegador no haga lo suyo). */
static WasmComponentPeer* wasmKeyTarget (int peerId)
{
    if (auto* p = WasmComponentPeer::find (peerId))
        return p;
    if (auto* p = WasmComponentPeer::find (WasmComponentPeer::focusedId))
        return p;
    // Nadie con el foco (p. ej. se cerró el diálogo que lo tenía): la ventana modal de arriba, o la principal
    if (auto* modal = Component::getCurrentlyModalComponent())
        if (auto* p = dynamic_cast<WasmComponentPeer*> (modal->getPeer()))
            return p;
    for (auto& [i, p] : WasmComponentPeer::peers())
        if (p->isShowing() && (p->getStyleFlags() & ComponentPeer::windowAppearsOnTaskbar) != 0)
            return p;
    return nullptr;
}

EMSCRIPTEN_KEEPALIVE int juce_wasmKey (int peerId, int keyCode, int textChar, int down, int mods)
{
    auto* peer = wasmKeyTarget (peerId);
    const auto oldMods = ModifierKeys::currentModifiers;
    ModifierKeys::currentModifiers = wasmMods (mods).withFlags (oldMods.getRawFlags() & ModifierKeys::allMouseButtonModifiers);
    if (peer == nullptr)
        return 0;
    if (oldMods.withoutMouseButtons() != ModifierKeys::currentModifiers.withoutMouseButtons())
        peer->handleModifierKeysChange();
    if (keyCode == 0)
        return 0;
    if (down)
        wasmwin::keysDown.insert (keyCode);
    else
        wasmwin::keysDown.erase (keyCode);
    bool used = peer->handleKeyUpOrDown (down != 0);
    if (down)
        used = peer->handleKeyPress (KeyPress (keyCode, ModifierKeys::currentModifiers.withoutMouseButtons(),
                                               (juce_wchar) textChar)) || used;
    return used ? 1 : 0;
}

/** Texto del teclado en pantalla (móvil/tableta). */
EMSCRIPTEN_KEEPALIVE void juce_wasmText (int peerId, const char* utf8)
{
    auto* peer = wasmKeyTarget (peerId);
    if (peer == nullptr)
        return;
    if (auto* target = peer->findCurrentTextInputTarget())
        target->insertTextAtCaret (String::fromUTF8 (utf8));
}

EMSCRIPTEN_KEEPALIVE void juce_wasmFocus (int peerId)
{
    if (auto* peer = WasmComponentPeer::find (peerId))
        peer->grabFocus();
}

EMSCRIPTEN_KEEPALIVE void juce_wasmClose (int peerId)
{
    if (auto* peer = WasmComponentPeer::find (peerId))
        peer->handleUserClosingWindow();
}

EMSCRIPTEN_KEEPALIVE void juce_wasmMoved (int peerId, int x, int y)
{
    if (auto* peer = WasmComponentPeer::find (peerId))
        peer->movedByUser (x, y);
}

EMSCRIPTEN_KEEPALIVE void juce_wasmResized (int peerId, int w, int h)
{
    if (auto* peer = WasmComponentPeer::find (peerId))
        peer->resizedByUser (w, h);
}

EMSCRIPTEN_KEEPALIVE void juce_wasmScreenChanged()
{
    const_cast<Displays&> (Desktop::getInstance().getDisplays()).refresh();
    std::vector<WasmComponentPeer*> list;
    for (auto& [i, p] : WasmComponentPeer::peers())
        list.push_back (p);
    for (auto* p : list)
        p->screenChanged();
}

/** Archivos soltados en la ventana (ya copiados al sistema de archivos virtual). files: rutas separadas por \n. */
EMSCRIPTEN_KEEPALIVE void juce_wasmDrop (int peerId, float x, float y, const char* files, int phase)
{
    auto* peer = WasmComponentPeer::find (peerId);
    if (peer == nullptr)
        return;
    ComponentPeer::DragInfo info;
    info.position = Point<float> (x, y).roundToInt();
    info.files.addLines (String::fromUTF8 (files));
    info.files.removeEmptyStrings();
    if (phase == 0)      peer->handleDragMove (info);
    else if (phase == 1) peer->handleDragExit (info);
    else                 peer->handleDragDrop (info);
}

EMSCRIPTEN_KEEPALIVE void juce_wasmPaste (const char* utf8)
{
    wasmwin::clipboard = String::fromUTF8 (utf8);
}

} // extern "C"

//==============================================================================
JUCE_API bool JUCE_CALLTYPE Process::isForegroundProcess()    { return true; }
JUCE_API void JUCE_CALLTYPE Process::makeForegroundProcess()  {}
JUCE_API void JUCE_CALLTYPE Process::hide()                   {}

void Desktop::setKioskComponent (Component* comp, bool enableOrDisable, bool)
{
    if (enableOrDisable)
        comp->setBounds (getDisplays().getDisplayForRect (comp->getScreenBounds())->totalArea);
}

void Displays::findDisplays (float masterScale)
{
    Display d;
    d.isMain = true;
    d.totalArea = d.userArea = wasmwin::viewport();
    d.scale = (double) wasmwin::pixelRatio() * masterScale;
    d.dpi = 96.0 * d.scale;
    d.verticalFrequencyHz = 60.0;
    displays.add (d);
}

bool Desktop::canUseSemiTransparentWindows() noexcept  { return true; }

class Desktop::NativeDarkModeChangeDetectorImpl
{
public:
    bool isDarkModeEnabled() const noexcept
    {
        return EM_ASM_INT ({ return window.matchMedia && window.matchMedia ('(prefers-color-scheme: dark)').matches ? 1 : 0; }) != 0;
    }
};

std::unique_ptr<Desktop::NativeDarkModeChangeDetectorImpl> Desktop::createNativeDarkModeChangeDetectorImpl()
{
    return std::make_unique<NativeDarkModeChangeDetectorImpl>();
}

bool Desktop::isDarkModeActive() const  { return nativeDarkModeChangeDetectorImpl->isDarkModeEnabled(); }

static bool wasmScreenSaverAllowed = true;
void Desktop::setScreenSaverEnabled (bool e)    { wasmScreenSaverAllowed = e; }
bool Desktop::isScreenSaverEnabled()            { return wasmScreenSaverAllowed; }
double Desktop::getDefaultMasterScale()         { return 1.0; }
Desktop::DisplayOrientation Desktop::getCurrentOrientation() const  { return upright; }
void Desktop::allowedOrientationsChanged()      {}

bool detail::MouseInputSourceList::addSource()
{
    if (sources.isEmpty())
    {
        addSource (0, MouseInputSource::InputSourceType::mouse);
        return true;
    }
    return false;
}

bool detail::MouseInputSourceList::canUseTouch() const  { return true; }

Point<float> MouseInputSource::getCurrentRawMousePosition()       { return wasmwin::lastMousePos; }
void MouseInputSource::setRawMousePosition (Point<float>)          {}

//==============================================================================
class MouseCursor::PlatformSpecificHandle
{
public:
    explicit PlatformSpecificHandle (const MouseCursor::StandardCursorType type) : css (cssFor (type)) {}
    explicit PlatformSpecificHandle (const detail::CustomMouseCursorInfo&) : css ("default") {}

    static void showInWindow (PlatformSpecificHandle* handle, ComponentPeer* peer)
    {
        if (auto* p = dynamic_cast<WasmComponentPeer*> (peer))
            EM_ASM ({ Module.juceWin.setCursor ($0, UTF8ToString ($1)); }, p->id,
                    handle != nullptr ? handle->css.toRawUTF8() : "default");
    }

private:
    static String cssFor (MouseCursor::StandardCursorType t)
    {
        switch (t)
        {
            case NoCursor:                      return "none";
            case WaitCursor:                    return "wait";
            case IBeamCursor:                   return "text";
            case CrosshairCursor:               return "crosshair";
            case CopyingCursor:                 return "copy";
            case PointingHandCursor:            return "pointer";
            case DraggingHandCursor:            return "grab";
            case LeftRightResizeCursor:         return "ew-resize";
            case UpDownResizeCursor:            return "ns-resize";
            case UpDownLeftRightResizeCursor:   return "move";
            case TopEdgeResizeCursor:           return "n-resize";
            case BottomEdgeResizeCursor:        return "s-resize";
            case LeftEdgeResizeCursor:          return "w-resize";
            case RightEdgeResizeCursor:         return "e-resize";
            case TopLeftCornerResizeCursor:     return "nw-resize";
            case TopRightCornerResizeCursor:    return "ne-resize";
            case BottomLeftCornerResizeCursor:  return "sw-resize";
            case BottomRightCornerResizeCursor: return "se-resize";
            case ParentCursor:
            case NormalCursor:
            case NumStandardCursorTypes:
            default:                            return "default";
        }
    }

    String css;
};

//==============================================================================
bool DragAndDropContainer::performExternalDragDropOfFiles (const StringArray&, bool, Component*, std::function<void()>)
{
    return false;
}

bool DragAndDropContainer::performExternalDragDropOfText (const String&, Component*, std::function<void()>)
{
    return false;
}

void SystemClipboard::copyTextToClipboard (const String& text)
{
    wasmwin::clipboard = text;
    MAIN_THREAD_EM_ASM ({ Module.juceCopy (UTF8ToString ($0)); }, text.toRawUTF8());
}

String SystemClipboard::getTextFromClipboard()  { return wasmwin::clipboard; }

bool KeyPress::isKeyCurrentlyDown (int keyCode)
{
    return wasmwin::keysDown.count (keyCode) > 0
        || (keyCode < 256 && wasmwin::keysDown.count ((int) CharacterFunctions::toLowerCase ((juce_wchar) keyCode)) > 0);
}

void LookAndFeel::playAlertSound() {}

Image detail::WindowingHelpers::createIconForFile (const File&)  { return {}; }

//==============================================================================
struct WindowUtilsInternal { inline static int numAlwaysOnTopPeers = 0; };

// Si hay ventanas "siempre encima" (paleta flotante, ventana de temas, la de un instrumento...),
// los diálogos que se abren (avisos, selector de color, guardar...) también lo son: si no, se
// quedaban detrás de la ventana que los abría
bool WindowUtils::areThereAnyAlwaysOnTopWindows()
{
    for (int i = ComponentPeer::getNumPeers(); --i >= 0;)
        if (auto* peer = ComponentPeer::getPeer (i))
            if (peer->getComponent().isAlwaysOnTop() && peer->getComponent().isShowing())
                return true;
    return false;
}

//==============================================================================
// Cajas de mensaje: las de JUCE (AlertWindow), como en Linux
} // namespace juce

namespace juce::detail
{
std::unique_ptr<ScopedMessageBoxInterface> ScopedMessageBoxInterface::create (const MessageBoxOptions& options)
{
    class MessageBox final : public ScopedMessageBoxInterface
    {
    public:
        explicit MessageBox (const MessageBoxOptions& o)
            : inner (detail::AlertWindowHelpers::create (o)), numButtons (o.getNumButtons()) {}
        void runAsync (std::function<void (int)> fn) override
        {
            inner->runAsync ([fn, n = numButtons] (int result) { fn (map (result, n)); });
        }
        int runSync() override  { return map (inner->runSync(), numButtons); }
        void close() override   { inner->close(); }
    private:
        static int map (int button, int n)  { return n <= 0 ? 0 : (button + n - 1) % n; }
        std::unique_ptr<ScopedMessageBoxInterface> inner;
        int numButtons = 0;
    };
    return std::make_unique<MessageBox> (options);
}
} // namespace juce::detail

namespace juce
{
//==============================================================================
/*  Abrir: el selector de archivos del navegador; el archivo se copia al sistema de archivos
    virtual y la aplicación lo abre desde ahí.
    Guardar: se pide el nombre (o el selector de guardado del navegador, donde lo hay) y,
    cuando la aplicación termina de escribirlo, se descarga o se escribe en el archivo elegido. */
class FileChooser::Native final : public FileChooser::Pimpl
{
public:
    Native (FileChooser& o, int flags)
        : owner (o), isSave ((flags & FileBrowserComponent::saveMode) != 0),
          multiple ((flags & FileBrowserComponent::canSelectMultipleItems) != 0) {}

    ~Native() override
    {
        std::lock_guard<std::mutex> l (lock());
        active().erase (handle);
    }

    void runModally() override { jassertfalse; }

    void launch() override
    {
        {
            std::lock_guard<std::mutex> l (lock());
            handle = nextHandle()++;
            active()[handle] = this;
        }
        const auto name = owner.startingFile.existsAsFile() || owner.startingFile.getFileName().isNotEmpty()
                              ? owner.startingFile.getFileName() : String();
        MAIN_THREAD_EM_ASM ({ Module.juceChooseFile ($0, $1, $2, UTF8ToString ($3), UTF8ToString ($4), UTF8ToString ($5)); },
                            handle, isSave ? 1 : 0, multiple ? 1 : 0, owner.filters.toRawUTF8(),
                            owner.title.toRawUTF8(), name.toRawUTF8());
    }

    void finish (const StringArray& paths)
    {
        Array<URL> result;
        for (auto& p : paths)
            if (p.isNotEmpty())
                result.add (URL (File (p)));
        owner.finished (result);
    }

    static std::mutex& lock()                       { static std::mutex m; return m; }
    static std::map<int, Native*>& active()          { static std::map<int, Native*> a; return a; }
    static int& nextHandle()                         { static int n = 1; return n; }

private:
    FileChooser& owner;
    bool isSave, multiple;
    int handle = 0;
};

extern "C" EMSCRIPTEN_KEEPALIVE void juce_wasmFileChosen (int handle, const char* paths)
{
    FileChooser::Native* n = nullptr;
    {
        std::lock_guard<std::mutex> l (FileChooser::Native::lock());
        auto it = FileChooser::Native::active().find (handle);
        if (it != FileChooser::Native::active().end())
            n = it->second;
    }
    if (n != nullptr)
        n->finish (StringArray::fromLines (String::fromUTF8 (paths)));
}

bool FileChooser::isPlatformDialogAvailable()  { return true; }

std::shared_ptr<FileChooser::Pimpl> FileChooser::showPlatformDialog (FileChooser& owner, int flags, FilePreviewComponent*)
{
    return std::make_shared<Native> (owner, flags);
}


} // namespace juce
