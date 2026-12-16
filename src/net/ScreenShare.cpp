// ScreenShare.cpp
#include "ScreenShare.h"
#include "../audio/StreamAudio.h"
#include "../util/AppLog.h"

#if ! JUCE_WASM
 #include <rtc/rtc.hpp>
 #include <algorithm>
 #include <atomic>
 #include <mutex>
 #include <thread>
 #if JUCE_WINDOWS
  #ifndef NOMINMAX
   #define NOMINMAX
  #endif
  #include <windows.h>
 #endif
#endif

namespace ss::net
{
#if ! JUCE_WASM
namespace
{
rtc::Configuration rtcConfig()
{
    static bool logging = []
    {
        // Para ver qué pasa al conectar: MSRS_RTC_LOG=1
        if (juce::SystemStats::getEnvironmentVariable ("MSRS_RTC_LOG", {}).isNotEmpty())
            rtc::InitLogger (rtc::LogLevel::Debug);
        return true;
    }();
    juce::ignoreUnused (logging);
    rtc::Configuration c;
    c.iceServers.emplace_back ("stun:stun.l.google.com:19302");
    c.iceServers.emplace_back ("stun:stun.cloudflare.com:3478");
    return c;
}

// Lo que se manda / se lee (little endian)
struct Writer
{
    std::vector<std::byte> data;
    void u8 (int v) { data.push_back ((std::byte) (v & 0xff)); }
    void u16 (int v) { u8 (v); u8 (v >> 8); }
    void u32 (juce::uint32 v) { u16 ((int) (v & 0xffff)); u16 ((int) (v >> 16)); }
    void bytes (const void* p, size_t n) { auto* b = (const std::byte*) p; data.insert (data.end(), b, b + n); }
};

struct Reader
{
    const std::byte* p; size_t n, at = 0;
    bool has (size_t k) const { return at + k <= n; }
    int u8() { return has (1) ? (int) p[at++] : 0; }
    int u16() { const int a = u8(); return a | (u8() << 8); }
    juce::uint32 u32() { const auto a = (juce::uint32) u16(); return a | ((juce::uint32) u16() << 16); }
};

/** De ARGB/BGRA (lo que da Windows o una instantánea) a RGB (para el JPEG, sin transparencias). */
juce::Image toRgb (const juce::Image& src)
{
    if (src.getFormat() == juce::Image::RGB) return src;
    juce::Image out (juce::Image::RGB, src.getWidth(), src.getHeight(), false);
    const juce::Image::BitmapData s (src, juce::Image::BitmapData::readOnly);
    juce::Image::BitmapData d (out, juce::Image::BitmapData::writeOnly);
    for (int y = 0; y < out.getHeight(); ++y)
        for (int x = 0; x < out.getWidth(); ++x)
        {
            const auto c = s.getPixelColour (x, y);
            auto* px = (juce::PixelRGB*) d.getPixelPointer (x, y);
            px->setARGB (255, c.getRed(), c.getGreen(), c.getBlue());
        }
    return out;
}
} // namespace

//==============================================================================
struct ScreenSender::Impl : std::enable_shared_from_this<ScreenSender::Impl>
{
    Live& live;
    juce::Component::SafePointer<juce::Component> window;
    void* nativeWindow = nullptr;
    std::atomic<bool> active { false }, stopping { false };

    struct Peer
    {
        std::shared_ptr<rtc::PeerConnection> pc;
        std::shared_ptr<rtc::DataChannel> image, vivo;
        std::atomic<bool> open { false };
        juce::Image last;               // lo último que se le mandó (para mandar solo lo que cambia)
        bool needKey = true;
        int recentFrames = 0, recentSkips = 0, quietFrames = 0;
    };
    mutable std::mutex mutex;
    std::map<juce::String, std::shared_ptr<Peer>> peers;

    std::thread videoThread, audioThread;
    float quality = 1.0f;               // baja si la red no da de sí (y vuelve a subir)
    std::atomic<int> rectX { 0 }, rectY { 0 };
    std::atomic<float> frameScale { 1.0f };
    std::atomic<int> cursorX { -1 }, cursorY { -1 }, cursorButtons { 0 };

    Impl (Live& l, juce::Component& w) : live (l), window (&w) {}

    void start()
    {
        if (videoThread.joinable()) return;
        stopping = false;
        auto self = shared_from_this();
        videoThread = std::thread ([self] { self->videoLoop(); });
        audioThread = std::thread ([self] { self->audioLoop(); });
    }

    void stopThreads()
    {
        stopping = true;
        if (videoThread.joinable()) videoThread.join();
        if (audioThread.joinable()) audioThread.join();
        streamaudio::setCapturing (false);
    }

    std::vector<std::shared_ptr<Peer>> openPeers() const
    {
        std::lock_guard<std::mutex> l (mutex);
        std::vector<std::shared_ptr<Peer>> out;
        for (auto& [id, p] : peers)
            if (p->open) out.push_back (p);
        return out;
    }

    void closeAll()
    {
        std::map<juce::String, std::shared_ptr<Peer>> old;
        {
            std::lock_guard<std::mutex> l (mutex);
            old.swap (peers);
        }
        for (auto& [id, p] : old)
        {
            live.sendSignal (id, juce::JSON::parse ("{\"t\":\"adios\"}"));
            if (p->pc) p->pc->close();
        }
    }

    // Mensajes de rtc (otros hilos) → hilo de mensajes
    void onMessageThread (std::function<void (Impl&)> f)
    {
        std::weak_ptr<Impl> weak = shared_from_this();
        juce::MessageManager::callAsync ([weak, f]
        {
            if (auto s = weak.lock()) f (*s);
        });
    }

    void hello (const juce::String& from)
    {
        applog::write ("Directo: " + from.substring (0, 6) + " quiere mirar");
        if (! active) { live.sendSignal (from, juce::JSON::parse ("{\"t\":\"adios\",\"por\":\"no-comparte\"}")); return; }
        {
            std::lock_guard<std::mutex> l (mutex);
            if (auto it = peers.find (from); it != peers.end() && it->second->pc) it->second->pc->close();
        }
        auto peer = std::make_shared<Peer>();
        auto pc = std::make_shared<rtc::PeerConnection> (rtcConfig());
        peer->pc = pc;
        std::weak_ptr<Peer> weakPeer = peer;
        std::weak_ptr<Impl> weakSelf = shared_from_this();
        // La oferta en seguida y luego cada forma de llegar aquí según aparece (sin esperar a
        // tenerlas todas: si un servidor STUN no contesta, se tardaría medio minuto)
        pc->onLocalDescription ([weakSelf, from] (rtc::Description d)
        {
            auto me = weakSelf.lock();
            if (me == nullptr) return;
            // Quien comparte hace de «cliente» en el cifrado (DTLS): con Mbed TLS como servidor, los
            // navegadores de ahora (saludos grandes, DTLS 1.3) no llegan a entenderse
            const auto sdp = juce::String (std::string (d)).replace ("a=setup:actpass", "a=setup:active");
            me->onMessageThread ([from, sdp] (Impl& self)
            {
                auto* o = new juce::DynamicObject();
                o->setProperty ("t", "oferta");
                o->setProperty ("sdp", sdp);
                self.live.sendSignal (from, juce::var (o));
            });
        });
        pc->onLocalCandidate ([weakSelf, from] (rtc::Candidate c)
        {
            auto me = weakSelf.lock();
            if (me == nullptr) return;
            const auto cand = juce::String (std::string (c)), mid = juce::String (c.mid());
            me->onMessageThread ([from, cand, mid] (Impl& self)
            {
                auto* o = new juce::DynamicObject();
                o->setProperty ("t", "candidato");
                o->setProperty ("c", cand);
                o->setProperty ("mid", mid);
                self.live.sendSignal (from, juce::var (o));
            });
        });
        pc->onStateChange ([weakSelf, from, weakPeer] (rtc::PeerConnection::State s)
        {
            applog::write ("Directo (emito a " + from.substring (0, 6) + "): conexión " + juce::String ((int) s)
                           + " (0 nueva, 1 conectando, 2 conectada, 3 desconectada, 4 fallo, 5 cerrada)");
            auto me = weakSelf.lock();
            if (me == nullptr) return;
            if (s == rtc::PeerConnection::State::Failed || s == rtc::PeerConnection::State::Closed
                || s == rtc::PeerConnection::State::Disconnected)
                me->onMessageThread ([from, weakPeer] (Impl& self)
                {
                    std::lock_guard<std::mutex> l (self.mutex);
                    if (auto it = self.peers.find (from); it != self.peers.end() && it->second == weakPeer.lock())
                        self.peers.erase (it);
                });
        });
        peer->image = pc->createDataChannel ("imagen");
        rtc::DataChannelInit init;
        init.reliability.unordered = true;
        init.reliability.maxRetransmits = 0u;
        peer->vivo = pc->createDataChannel ("vivo", init);
        peer->image->onOpen ([weakPeer] { if (auto p = weakPeer.lock()) { p->needKey = true; p->open = true; } });
        peer->image->onClosed ([weakPeer] { if (auto p = weakPeer.lock()) p->open = false; });
        std::lock_guard<std::mutex> l (mutex);
        peers[from] = peer;
    }

    void answer (const juce::String& from, const juce::String& sdp)
    {
        std::shared_ptr<Peer> p;
        {
            std::lock_guard<std::mutex> l (mutex);
            if (auto it = peers.find (from); it != peers.end()) p = it->second;
        }
        if (p == nullptr) return;
        try { p->pc->setRemoteDescription (rtc::Description (sdp.toStdString(), "answer")); }
        catch (const std::exception&) {}
    }

    void candidate (const juce::String& from, const juce::String& cand, const juce::String& mid)
    {
        std::shared_ptr<Peer> p;
        {
            std::lock_guard<std::mutex> l (mutex);
            if (auto it = peers.find (from); it != peers.end()) p = it->second;
        }
        if (p == nullptr || cand.isEmpty()) return;
        try { p->pc->addRemoteCandidate (rtc::Candidate (cand.toStdString(), mid.toStdString())); }
        catch (const std::exception&) {}
    }

    void bye (const juce::String& from)
    {
        std::shared_ptr<Peer> p;
        {
            std::lock_guard<std::mutex> l (mutex);
            if (auto it = peers.find (from); it != peers.end()) { p = it->second; peers.erase (it); }
        }
        if (p && p->pc) p->pc->close();
    }

    //--------------------------------------------------------------------------
    // La imagen: se captura la ventana unas 10 veces por segundo y a cada uno se le manda lo que
    // ha cambiado desde lo último que recibió
    juce::Image capture()
    {
       #if JUCE_WINDOWS
        // Solo las ventanas del programa (la principal y las que tenga encima: paleta, menús,
        // plugins...), cada una pintada por sí misma: lo que haya de otras aplicaciones encima no
        // sale (antes se copiaba ese trozo de pantalla, con lo que tuviera delante)
        auto main = (HWND) nativeWindow;
        RECT base {};
        if (main == nullptr || IsIconic (main) || ! GetWindowRect (main, &base)) return {};
        const int w = base.right - base.left, h = base.bottom - base.top;
        if (w <= 0 || h <= 0) return {};
        rectX = base.left; rectY = base.top;

        struct Found { std::vector<HWND> list; HWND main; };
        Found found { {}, main };
        EnumWindows ([] (HWND hw, LPARAM lp) -> BOOL
        {
            auto& f = *(Found*) lp;
            DWORD pid = 0;
            GetWindowThreadProcessId (hw, &pid);
            if (pid == GetCurrentProcessId() && IsWindowVisible (hw) && ! IsIconic (hw))
                f.list.push_back (hw);
            return TRUE;
        }, (LPARAM) &found);
        // EnumWindows va de la de más arriba a la de más abajo: se pintan de abajo arriba, desde la principal
        auto at = std::find (found.list.begin(), found.list.end(), main);
        if (at == found.list.end()) found.list.push_back (main), at = found.list.end() - 1;
        std::vector<HWND> order (found.list.begin(), at + 1);
        std::reverse (order.begin(), order.end());

        HDC screen = GetDC (nullptr);
        auto makeDib = [screen] (int bw, int bh, void** bits) -> HBITMAP
        {
            BITMAPINFO bi {};
            bi.bmiHeader.biSize = sizeof (BITMAPINFOHEADER);
            bi.bmiHeader.biWidth = bw;
            bi.bmiHeader.biHeight = -bh;
            bi.bmiHeader.biPlanes = 1;
            bi.bmiHeader.biBitCount = 32;
            bi.bmiHeader.biCompression = BI_RGB;
            return CreateDIBSection (screen, &bi, DIB_RGB_COLORS, bits, nullptr, 0);
        };
        void* bits = nullptr;
        HBITMAP canvasBmp = makeDib (w, h, &bits);
        juce::Image out;
        if (canvasBmp != nullptr && bits != nullptr)
        {
            HDC canvasDc = CreateCompatibleDC (screen);
            auto oldCanvas = SelectObject (canvasDc, canvasBmp);
            std::memset (bits, 0x30, (size_t) w * (size_t) h * 4);
            for (auto hw : order)
            {
                RECT r {};
                if (! GetWindowRect (hw, &r)) continue;
                RECT inter {};
                if (! IntersectRect (&inter, &r, &base)) continue;
                const int ww = r.right - r.left, wh = r.bottom - r.top;
                if (ww <= 0 || wh <= 0 || ww > 16000 || wh > 16000) continue;
                void* wb = nullptr;
                HBITMAP winBmp = makeDib (ww, wh, &wb);
                if (winBmp == nullptr) continue;
                HDC winDc = CreateCompatibleDC (screen);
                auto oldWin = SelectObject (winDc, winBmp);
                // PW_RENDERFULLCONTENT (2): lo que compone el escritorio, también si está tapada
                if (PrintWindow (hw, winDc, 2))
                    BitBlt (canvasDc, inter.left - base.left, inter.top - base.top, inter.right - inter.left, inter.bottom - inter.top,
                            winDc, inter.left - r.left, inter.top - r.top, SRCCOPY);
                SelectObject (winDc, oldWin);
                DeleteObject (winBmp);
                DeleteDC (winDc);
            }
            GdiFlush();
            out = juce::Image (juce::Image::RGB, w, h, false);
            juce::Image::BitmapData d (out, juce::Image::BitmapData::writeOnly);
            for (int y = 0; y < h; ++y)
            {
                auto* src = (const juce::uint8*) bits + (size_t) y * (size_t) w * 4;
                for (int x = 0; x < w; ++x)
                {
                    auto* px = (juce::PixelRGB*) d.getPixelPointer (x, y);
                    px->setARGB (255, src[x * 4 + 2], src[x * 4 + 1], src[x * 4]);
                }
            }
            SelectObject (canvasDc, oldCanvas);
            DeleteDC (canvasDc);
        }
        if (canvasBmp != nullptr) DeleteObject (canvasBmp);
        ReleaseDC (nullptr, screen);
        return out;
       #else
        // Otros sistemas (de momento): una instantánea de la ventana, en el hilo de mensajes
        juce::Image out;
        juce::WaitableEvent done;
        std::weak_ptr<Impl> weak = shared_from_this();
        juce::MessageManager::callAsync ([weak, &out, &done]
        {
            if (auto self = weak.lock())
                if (auto* w = self->window.getComponent(); w != nullptr && w->isShowing())
                {
                    const float scale = (float) juce::Desktop::getInstance().getDisplays().getDisplayForRect (w->getScreenBounds())->scale;
                    out = w->createComponentSnapshot (w->getLocalBounds(), true, scale);
                    const auto m = juce::Desktop::getMousePosition() - w->getScreenPosition();
                    self->rectX = 0; self->rectY = 0;
                    self->cursorX = (int) (m.x * scale * self->frameScale.load());
                    self->cursorY = (int) (m.y * scale * self->frameScale.load());
                    self->cursorButtons = juce::ModifierKeys::currentModifiers.isAnyMouseButtonDown() ? 1 : 0;
                }
            done.signal();
        });
        if (! done.wait (1000)) return {};
        return out.isValid() ? toRgb (out) : out;
       #endif
    }

    static juce::MemoryBlock jpeg (const juce::Image& img, float q)
    {
        juce::JPEGImageFormat fmt;
        fmt.setQuality (q);
        juce::MemoryOutputStream out;
        fmt.writeImageToStream (img, out);
        return out.getMemoryBlock();
    }

    static bool tileChanged (const juce::Image& a, const juce::Image& b, juce::Rectangle<int> r)
    {
        const juce::Image::BitmapData da (a, r.getX(), r.getY(), r.getWidth(), r.getHeight());
        const juce::Image::BitmapData db (b, r.getX(), r.getY(), r.getWidth(), r.getHeight());
        const size_t rowBytes = (size_t) r.getWidth() * (size_t) da.pixelStride;
        for (int y = 0; y < r.getHeight(); ++y)
            if (std::memcmp (da.getLinePointer (y), db.getLinePointer (y), rowBytes) != 0)
                return true;
        return false;
    }

    void sendFrame (Peer& p, const juce::Image& img)
    {
        const int w = img.getWidth(), h = img.getHeight();
        const bool key = p.needKey || ! p.last.isValid() || p.last.getWidth() != w || p.last.getHeight() != h;
        constexpr int tile = 64, block = 256;
        const float q = quality > 0.75f ? 0.72f : 0.58f;
        std::vector<juce::Rectangle<int>> regions;
        for (int by = 0; by < h; by += block)
            for (int bx = 0; bx < w; bx += block)
            {
                const auto blockRect = juce::Rectangle<int> (bx, by, block, block).getIntersection ({ 0, 0, w, h });
                if (key) { regions.push_back (blockRect); continue; }
                std::vector<juce::Rectangle<int>> changed;
                for (int ty = blockRect.getY(); ty < blockRect.getBottom(); ty += tile)
                    for (int tx = blockRect.getX(); tx < blockRect.getRight(); tx += tile)
                    {
                        const auto t = juce::Rectangle<int> (tx, ty, tile, tile).getIntersection (blockRect);
                        if (tileChanged (img, p.last, t)) changed.push_back (t);
                    }
                if (changed.size() >= 6) regions.push_back (blockRect); // casi todo: el bloque entero (un JPEG)
                else regions.insert (regions.end(), changed.begin(), changed.end());
            }
        if (regions.empty() && ! key)
            return; // nada nuevo
        Writer msg;
        int count = 0;
        size_t countAt = 0;
        auto begin = [&]
        {
            msg.data.clear();
            msg.u8 ('T'); msg.u16 (w); msg.u16 (h);
            countAt = msg.data.size();
            msg.u16 (0);
            count = 0;
        };
        auto flush = [&]
        {
            if (count == 0) return;
            msg.data[countAt] = (std::byte) (count & 0xff);
            msg.data[countAt + 1] = (std::byte) (count >> 8);
            p.image->send (msg.data);
            begin();
        };
        begin();
        for (auto& r : regions)
        {
            const auto data = jpeg (img.getClippedImage (r), q);
            if (msg.data.size() + data.getSize() + 12 > 60000) flush();
            msg.u16 (r.getX()); msg.u16 (r.getY()); msg.u16 (r.getWidth()); msg.u16 (r.getHeight());
            msg.u32 ((juce::uint32) data.getSize());
            msg.bytes (data.getData(), data.getSize());
            ++count;
        }
        flush();
        p.image->send (std::vector<std::byte> { (std::byte) 'F' });
        p.last = img;
        p.needKey = false;
    }

    void videoLoop()
    {
        juce::Thread::setCurrentThreadName ("Directo: imagen");
        while (! stopping)
        {
            const auto t0 = juce::Time::getMillisecondCounter();
            auto list = openPeers();
            if (list.empty() || ! active)
            {
                std::this_thread::sleep_for (std::chrono::milliseconds (150));
                continue;
            }
            auto full = capture();
            if (full.isValid())
            {
                const float scale = juce::jmin (1.0f, 1600.0f / (float) full.getWidth()) * quality;
                frameScale = scale;
                auto img = scale < 0.99f ? full.rescaled (juce::jmax (64, juce::roundToInt (full.getWidth() * scale)),
                                                          juce::jmax (48, juce::roundToInt (full.getHeight() * scale)),
                                                          juce::Graphics::mediumResamplingQuality)
                                         : full;
                if (img.getFormat() != juce::Image::RGB) img = toRgb (img);
                bool congested = false, allQuiet = true;
                for (auto& p : list)
                {
                    try
                    {
                        ++p->recentFrames;
                        if (p->image->bufferedAmount() > 1500000) { ++p->recentSkips; p->quietFrames = 0; }
                        else { sendFrame (*p, img); if (p->image->bufferedAmount() < 200000) ++p->quietFrames; else p->quietFrames = 0; }
                    }
                    catch (const std::exception&) {}
                    if (p->recentFrames >= 20)
                    {
                        if (p->recentSkips >= 6) congested = true;
                        p->recentFrames = p->recentSkips = 0;
                    }
                    if (p->quietFrames < 60) allQuiet = false;
                }
                // La red no da de sí: imagen más pequeña; si va holgada un rato, vuelve a crecer
                if (congested && quality > 0.35f)
                {
                    quality = juce::jmax (0.35f, quality * 0.8f);
                    for (auto& p : list) p->needKey = true;
                }
                else if (allQuiet && quality < 1.0f)
                {
                    quality = juce::jmin (1.0f, quality * 1.15f);
                    for (auto& p : list) { p->needKey = true; p->quietFrames = 0; }
                }
            }
            const auto spent = (int) (juce::Time::getMillisecondCounter() - t0);
            std::this_thread::sleep_for (std::chrono::milliseconds (juce::jmax (20, 100 - spent)));
        }
    }

    //--------------------------------------------------------------------------
    // El sonido (cada 20 ms) y el ratón (unas 30 veces por segundo, si se mueve)
    void audioLoop()
    {
        juce::Thread::setCurrentThreadName ("Directo: sonido");
        constexpr int chunk = streamaudio::rate / 50; // 20 ms
        std::vector<juce::int16> buffer ((size_t) chunk * 2);
        int filled = 0;
        juce::uint32 seq = 0;
        int lastX = -1, lastY = -1, lastB = -1, tick = 0;
        while (! stopping)
        {
            std::this_thread::sleep_for (std::chrono::milliseconds (10));
            auto list = openPeers();
            const bool on = active && ! list.empty();
            streamaudio::setCapturing (on);
            if (! on) { filled = 0; continue; }
            for (;;)
            {
                const int got = streamaudio::readCaptured (buffer.data() + filled * 2, chunk - filled);
                filled += got;
                if (filled < chunk) break;
                Writer msg;
                msg.u8 ('A'); msg.u32 (seq++); msg.u16 (streamaudio::rate); msg.u8 (2);
                msg.bytes (buffer.data(), (size_t) chunk * 4);
                for (auto& p : list)
                    try { if (p->vivo->isOpen() && p->vivo->bufferedAmount() < 64000) p->vivo->send (msg.data); }
                    catch (const std::exception&) {}
                filled = 0;
            }
            if (++tick % 3 != 0) continue;
           #if JUCE_WINDOWS
            POINT pt {};
            if (GetCursorPos (&pt))
            {
                const float s = frameScale;
                cursorX = (int) ((pt.x - rectX) * s);
                cursorY = (int) ((pt.y - rectY) * s);
                cursorButtons = ((GetAsyncKeyState (VK_LBUTTON) & 0x8000) ? 1 : 0) | ((GetAsyncKeyState (VK_RBUTTON) & 0x8000) ? 2 : 0);
            }
           #endif
            const int x = cursorX, y = cursorY, b = cursorButtons;
            if (x == lastX && y == lastY && b == lastB) continue;
            lastX = x; lastY = y; lastB = b;
            Writer msg;
            const bool outside = x < 0 || y < 0;  // fuera de la ventana: 0xffff
            msg.u8 ('C'); msg.u16 (outside ? 0xffff : juce::jmin (65534, x)); msg.u16 (outside ? 0xffff : juce::jmin (65534, y)); msg.u8 (b);
            for (auto& p : list)
                try { if (p->vivo->isOpen()) p->vivo->send (msg.data); }
                catch (const std::exception&) {}
        }
    }
};

ScreenSender::ScreenSender (Live& live, juce::Component& window)
    : impl (std::make_shared<Impl> (live, window))
{
    if (auto* peer = window.getPeer())
        impl->nativeWindow = peer->getNativeHandle();
}

ScreenSender::~ScreenSender()
{
    impl->active = false;
    impl->closeAll();
    impl->stopThreads();
}

void ScreenSender::setActive (bool on)
{
    if (on == impl->active) return;
    if (on)
    {
        if (auto* w = impl->window.getComponent())
            if (auto* peer = w->getPeer())
                impl->nativeWindow = peer->getNativeHandle();
        impl->active = true;
        impl->start();
    }
    else
    {
        impl->active = false;
        impl->closeAll();
    }
}

void ScreenSender::signal (const juce::String& from, const juce::var& m)
{
    const auto t = m.getProperty ("t", {}).toString();
    if (t == "hola") impl->hello (from);
    else if (t == "respuesta") impl->answer (from, m.getProperty ("sdp", {}).toString());
    else if (t == "candidato") impl->candidate (from, m.getProperty ("c", {}).toString(), m.getProperty ("mid", {}).toString());
    else if (t == "adios") impl->bye (from);
}

int ScreenSender::viewers() const
{
    return (int) impl->openPeers().size();
}

//==============================================================================
struct ScreenReceiver::Impl : std::enable_shared_from_this<ScreenReceiver::Impl>
{
    Live& live;
    juce::String sharer;
    ScreenReceiver* owner = nullptr;
    std::shared_ptr<rtc::PeerConnection> pc;
    mutable std::mutex mutex;
    juce::Image canvas;
    juce::Point<int> cursorPos { -1, -1 };
    bool down = false;
    std::atomic<bool> framePending { false }, connected { false }, ended { false };

    Impl (Live& l, const juce::String& id) : live (l), sharer (id) {}

    void onMessageThread (std::function<void (Impl&)> f)
    {
        std::weak_ptr<Impl> weak = shared_from_this();
        juce::MessageManager::callAsync ([weak, f] { if (auto s = weak.lock()) f (*s); });
    }

    void status (const juce::String& text, bool problem)
    {
        onMessageThread ([text, problem] (Impl& s) { if (s.owner && s.owner->onStatus) s.owner->onStatus (text, problem); });
    }

    void frameReady()
    {
        if (framePending.exchange (true)) return;
        onMessageThread ([] (Impl& s)
        {
            s.framePending = false;
            if (s.owner && s.owner->onFrame) s.owner->onFrame();
        });
    }

    void offer (const juce::String& sdp)
    {
        if (pc) pc->close();
        pc = std::make_shared<rtc::PeerConnection> (rtcConfig());
        std::weak_ptr<Impl> weak = shared_from_this();
        pc->onLocalDescription ([weak] (rtc::Description d)
        {
            auto s = weak.lock();
            if (s == nullptr) return;
            const auto answerSdp = juce::String (std::string (d));
            s->onMessageThread ([answerSdp] (Impl& self)
            {
                auto* o = new juce::DynamicObject();
                o->setProperty ("t", "respuesta");
                o->setProperty ("sdp", answerSdp);
                self.live.sendSignal (self.sharer, juce::var (o));
            });
        });
        pc->onLocalCandidate ([weak] (rtc::Candidate c)
        {
            auto s = weak.lock();
            if (s == nullptr) return;
            const auto cand = juce::String (std::string (c)), mid = juce::String (c.mid());
            s->onMessageThread ([cand, mid] (Impl& self)
            {
                auto* o = new juce::DynamicObject();
                o->setProperty ("t", "candidato");
                o->setProperty ("c", cand);
                o->setProperty ("mid", mid);
                self.live.sendSignal (self.sharer, juce::var (o));
            });
        });
        pc->onStateChange ([weak] (rtc::PeerConnection::State st)
        {
            applog::write ("Directo (miro): conexión " + juce::String ((int) st) + " (2 conectada, 4 fallo)");
            auto s = weak.lock();
            if (s == nullptr) return;
            if (st == rtc::PeerConnection::State::Connected) { s->connected = true; s->status ({}, false); }
            else if (st == rtc::PeerConnection::State::Failed && ! s->connected)
                s->status (juce::String::fromUTF8 ("La red no permite verlo (no se puede conectar directamente con ese aparato)."), true);
            else if ((st == rtc::PeerConnection::State::Disconnected || st == rtc::PeerConnection::State::Failed) && s->connected && ! s->ended)
                s->status (juce::String::fromUTF8 ("Se ha cortado la conexión."), true);
        });
        pc->onDataChannel ([weak] (std::shared_ptr<rtc::DataChannel> dc)
        {
            auto s = weak.lock();
            if (s == nullptr) return;
            std::weak_ptr<rtc::DataChannel> wdc = dc;
            dc->onMessage ([weak, wdc] (rtc::message_variant m)
            {
                auto s2 = weak.lock();
                if (s2 == nullptr) return;
                if (auto* b = std::get_if<rtc::binary> (&m)) s2->received (*b);
            });
            std::lock_guard<std::mutex> l (s->mutex);
            s->channels.push_back (dc);
        });
        try { pc->setRemoteDescription (rtc::Description (sdp.toStdString(), "offer")); }
        catch (const std::exception&) { status (juce::String::fromUTF8 ("No se ha podido conectar."), true); }
    }

    std::vector<std::shared_ptr<rtc::DataChannel>> channels;

    void received (const rtc::binary& b)
    {
        if (b.empty()) return;
        Reader r { b.data(), b.size() };
        const int type = r.u8();
        if (type == 'A')
        {
            r.u32(); const int rate = r.u16(); const int ch = r.u8();
            if (rate != streamaudio::rate || ch != 2) return;
            const auto frames = (int) ((b.size() - r.at) / 4);
            streamaudio::pushReceived ((const juce::int16*) (b.data() + r.at), frames);
            return;
        }
        if (type == 'C')
        {
            const int x = r.u16(), y = r.u16(), btn = r.u8();
            {
                std::lock_guard<std::mutex> l (mutex);
                cursorPos = x == 0xffff ? juce::Point<int> (-1, -1) : juce::Point<int> (x, y);
                down = btn != 0;
            }
            frameReady();
            return;
        }
        if (type == 'F') { frameReady(); return; }
        if (type != 'T') return;
        const int w = r.u16(), h = r.u16(), n = r.u16();
        if (w <= 0 || h <= 0 || w > 8000 || h > 8000) return;
        juce::JPEGImageFormat fmt;
        std::lock_guard<std::mutex> l (mutex);
        if (! canvas.isValid() || canvas.getWidth() != w || canvas.getHeight() != h)
            canvas = juce::Image (juce::Image::RGB, w, h, true);
        juce::Graphics g (canvas);
        for (int i = 0; i < n && r.has (12); ++i)
        {
            const int x = r.u16(), y = r.u16(); r.u16(); r.u16();
            const auto len = (size_t) r.u32();
            if (! r.has (len)) return;
            juce::MemoryInputStream in (b.data() + r.at, len, false);
            r.at += len;
            const auto tile = fmt.decodeImage (in);
            if (tile.isValid()) g.drawImageAt (tile, x, y);
        }
    }
};

ScreenReceiver::ScreenReceiver (Live& live, const juce::String& sharerId)
    : impl (std::make_shared<Impl> (live, sharerId))
{
    impl->owner = this;
    streamaudio::setPlaying (true);
    live.sendSignal (sharerId, juce::JSON::parse ("{\"t\":\"hola\"}"));
    std::weak_ptr<Impl> weak = impl;
    juce::Timer::callAfterDelay (15000, [weak]
    {
        if (auto s = weak.lock(); s != nullptr && s->pc == nullptr && s->owner && s->owner->onStatus)
            s->owner->onStatus (juce::String::fromUTF8 ("No contesta: puede que tenga una versión anterior del programa, o que ya no esté compartiendo."), true);
    });
}

ScreenReceiver::~ScreenReceiver()
{
    impl->owner = nullptr;
    impl->ended = true;
    impl->live.sendSignal (impl->sharer, juce::JSON::parse ("{\"t\":\"adios\"}"));
    if (impl->pc) impl->pc->close();
    streamaudio::setPlaying (false);
}

void ScreenReceiver::signal (const juce::var& m)
{
    const auto t = m.getProperty ("t", {}).toString();
    if (t == "oferta") impl->offer (m.getProperty ("sdp", {}).toString());
    else if (t == "candidato" && impl->pc != nullptr)
    {
        try { impl->pc->addRemoteCandidate (rtc::Candidate (m.getProperty ("c", {}).toString().toStdString(),
                                                            m.getProperty ("mid", {}).toString().toStdString())); }
        catch (const std::exception&) {}
    }
    else if (t == "adios")
    {
        impl->ended = true;
        if (onStatus) onStatus (juce::String::fromUTF8 ("Ha dejado de compartir."), true);
    }
}

juce::Image ScreenReceiver::frame() const
{
    std::lock_guard<std::mutex> l (impl->mutex);
    return impl->canvas.isValid() ? impl->canvas.createCopy() : juce::Image();
}

juce::Point<int> ScreenReceiver::cursor() const
{
    std::lock_guard<std::mutex> l (impl->mutex);
    return impl->cursorPos;
}

bool ScreenReceiver::cursorDown() const
{
    std::lock_guard<std::mutex> l (impl->mutex);
    return impl->down;
}

#else
// En la web lo hace el navegador (juce-web.js)
struct ScreenSender::Impl {};
struct ScreenReceiver::Impl {};
ScreenSender::ScreenSender (Live&, juce::Component&) {}
ScreenSender::~ScreenSender() = default;
void ScreenSender::setActive (bool) {}
void ScreenSender::signal (const juce::String&, const juce::var&) {}
int ScreenSender::viewers() const { return 0; }
ScreenReceiver::ScreenReceiver (Live&, const juce::String&) {}
ScreenReceiver::~ScreenReceiver() = default;
void ScreenReceiver::signal (const juce::var&) {}
juce::Image ScreenReceiver::frame() const { return {}; }
juce::Point<int> ScreenReceiver::cursor() const { return { -1, -1 }; }
bool ScreenReceiver::cursorDown() const { return false; }
#endif
} // namespace ss::net
