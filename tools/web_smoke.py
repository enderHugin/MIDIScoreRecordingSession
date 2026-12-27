# web_smoke.py
"""Prueba de humo de la versión web: la abre en Chrome sin ventana, toca la partitura, abre un
MIDI, reproduce y comprueba que suena, y que no hay errores en la consola.

    python3 tools/web_smoke.py CARPETA_WEB [archivo.mid]
"""
import asyncio, functools, http.server, sys, threading
from playwright.async_api import async_playwright

folder = sys.argv[1]
midi = sys.argv[2] if len(sys.argv) > 2 else None

def make_test_midi (path):
    """Una escala de do, en un MIDI de una pista."""
    import struct
    ev = bytearray()
    for i, n in enumerate ([60, 62, 64, 65, 67, 69, 71, 72]):
        ev += bytes ([0, 0x90, n, 100, 0x83, 0x60, 0x80, n, 64])   # negra a 480 ppq
    ev += bytes ([0, 0xff, 0x2f, 0])
    data = b'MThd' + struct.pack ('>IHHH', 6, 0, 1, 480) + b'MTrk' + struct.pack ('>I', len (ev)) + bytes (ev)
    open (path, 'wb').write (data)
    return path

if midi is None:
    import tempfile, os
    midi = make_test_midi (os.path.join (tempfile.gettempdir(), 'escala.mid'))

class Handler (http.server.SimpleHTTPRequestHandler):
    def end_headers (self):
        self.send_header ('Cross-Origin-Opener-Policy', 'same-origin')
        self.send_header ('Cross-Origin-Embedder-Policy', 'require-corp')
        super().end_headers()
    def log_message (self, *a): pass

server = http.server.ThreadingHTTPServer (('127.0.0.1', 8799), functools.partial (Handler, directory=folder))
threading.Thread (target=server.serve_forever, daemon=True).start()

async def main():
    errors = []
    async with async_playwright() as p:
        browser = await p.chromium.launch (args=['--autoplay-policy=no-user-gesture-required'])
        page = await browser.new_page (viewport={'width': 1366, 'height': 800})
        page.on ('pageerror', lambda e: errors.append (str (e)))
        page.on ('dialog', lambda d: asyncio.ensure_future (d.accept (d.default_value)))
        await page.goto ('http://127.0.0.1:8799/index.html')
        await page.wait_for_function ('document.querySelectorAll("canvas").length > 0', timeout=60000)
        await page.wait_for_timeout (3000)
        if await page.locator ('#cargando').count():
            errors.append ('sigue la pantalla de carga')
        # (por si hay algún aviso abierto)
        await page.keyboard.press ('Escape')
        await page.wait_for_timeout (500)
        # Abrir un MIDI (Ctrl+O), luego una nota con el lápiz
        # (en una máquina cargada, la página puede no atender aún al teclado: se insiste, y se dice)
        for attempt in range (4):
            try:
                async with page.expect_file_chooser (timeout=10000) as fc:
                    await page.keyboard.press ('Control+o')
                chooser = await fc.value
                break
            except Exception:
                await page.screenshot (path='web-smoke.png')
                print ('Ctrl+O sin respuesta, intento', attempt + 1)
                if attempt == 3: raise
        await chooser.set_files (midi)
        await page.wait_for_timeout (3000)
        await page.wait_for_timeout (800)
        await page.keyboard.press ('Escape')  # el aviso de «Lectura de lo tocado», si sale
        await page.wait_for_timeout (400)
        await page.mouse.click (400, 170)
        await page.wait_for_timeout (500)
        await page.keyboard.press ('Home')
        await page.keyboard.press ('Space')
        await page.wait_for_timeout (2500)
        level = await page.evaluate ('Module.juceAudioLevel()')
        await page.screenshot (path='web-smoke.png')
        await browser.close()
    print ('nivel de audio:', level)
    if level is None or level <= 0.001:
        errors.append ('no suena (nivel %s)' % level)
    if errors:
        print ('FALLO:', *errors, sep='\n  ')
        sys.exit (1)
    print ('versión web correcta')

asyncio.run (main())
