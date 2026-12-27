// coi-serviceworker.js
/*  La versión web usa hilos (SharedArrayBuffer), que el navegador solo permite si la página está
    "aislada" (cabeceras COOP/COEP). GitHub Pages no deja poner cabeceras, así que este service
    worker las añade a cada respuesta. La primera visita recarga la página una vez.

    Además guarda una copia de la aplicación: después de la primera vez arranca desde aquí, sin
    esperar a la red, y la versión nueva se descarga en segundo plano (se usa la próxima vez que se
    abre, o al pulsar «Usar ahora» en el aviso). Se mira al abrir y cada vez que se vuelve a la pestaña:
    una que se quedaba abierta días no se enteraba nunca. */
if (typeof window === 'undefined') {
  const CACHE = 'msrs-app';
  const KEEP_VERSIONS = 2; // la que está abierta y la nueva

  const isolated = (res) => {
    if (res.status === 0) return res;
    const h = new Headers (res.headers);
    h.set ('Cross-Origin-Embedder-Policy', 'require-corp');
    h.set ('Cross-Origin-Opener-Policy', 'same-origin');
    h.set ('Cross-Origin-Resource-Policy', 'cross-origin');
    return new Response (res.body, { status: res.status, statusText: res.statusText, headers: h });
  };

  const scope = () => new URL (self.registration.scope);
  const pageKey = () => new URL ('./', scope()).href; // la página, sin parámetros
  const isPage = (url) => url.origin === scope().origin && (url.pathname === scope().pathname || url.pathname === scope().pathname + 'index.html');
  // Lo que es de la aplicación y no cambia sin cambiar de dirección: con ?v=versión, letras e icono
  const isAppFile = (url) => url.origin === scope().origin && url.pathname.startsWith (scope().pathname)
                             && (url.searchParams.has ('v') || url.pathname.includes ('/fonts/') || url.pathname.endsWith ('/icon.png'));
  const versionOf = (html) => { const m = /MIDIScoreRecordingSession\.js\?v=([^"']+)/.exec (html); return m ? m[1] : ''; };
  // La página recién publicada, sin pasar por copias intermedias (la red de GitHub guarda la página
  // hasta 10 minutos: con un parámetro que nunca se repite, la pide al origen)
  const freshPage = () => fetch (pageKey() + '?r=' + Date.now(), { cache: 'no-store' });
  const fileUrl = (name, version) => new URL (name + '?v=' + version, new URL ('./', scope())).href;
  const APP_FILES = ['MIDIScoreRecordingSession.js', 'MIDIScoreRecordingSession.wasm', 'MIDIScoreRecordingSession.worker.js', 'juce-web.js'];

  // Lo que tienen que ser el .js y el .wasm de la versión de una página: su tamaño (todas lo llevan
  // escrito) y su huella SHA-256 (desde la 0.71.1)
  const expectedOf = (html) => {
    const num = (re) => { const m = re.exec (html); return m ? +m[1] : 0; };
    const sum = (re) => { const m = re.exec (html); return m ? m[1] : ''; };
    return {
      'MIDIScoreRecordingSession.js':   { size: num (/const expected = (\d+)/), sha: sum (/js: '([0-9a-f]{64})'/) },
      'MIDIScoreRecordingSession.wasm': { size: num (/const total = (\d+)/),    sha: sum (/wasm: '([0-9a-f]{64})'/) }
    };
  };
  const sha256 = async (buf) => Array.from (new Uint8Array (await crypto.subtle.digest ('SHA-256', buf)), (x) => x.toString (16).padStart (2, '0')).join ('');
  const matches = async (buf, want) => {
    if (! want) return true;
    if (want.size > 0 && buf.byteLength !== want.size) return false;
    if (want.sha) try { return (await sha256 (buf)) === want.sha; } catch (e) {}
    return true;
  };

  // ¿La copia guardada de esta página está entera y es toda de su versión? Una copia a medias (se
  // cerró a mitad de la descarga) se completaba más tarde con lo que hubiera entonces en la web, de
  // otra versión: la página vieja con la aplicación nueva no arranca. Se mira una vez por versión.
  async function complete (cache, html) {
    const version = versionOf (html);
    if (! version) return true;
    const mark = fileUrl ('comprobada', version);
    if (await cache.match (mark)) return true;
    const want = expectedOf (html);
    // (juce-web.js no: el navegador a veces lo sirve de su memoria sin pasar por aquí, y faltaría)
    for (const name of ['MIDIScoreRecordingSession.js', 'MIDIScoreRecordingSession.wasm']) {
      const hit = await cache.match (fileUrl (name, version));
      if (! hit) return false;
      if (want[name] && ! await matches (await hit.arrayBuffer(), want[name])) return false;
    }
    await cache.put (mark, new Response ('1'));
    return true;
  }
  async function dropVersion (cache, version) {
    if (! version) return;
    for (const k of await cache.keys())
      if (new URL (k.url).searchParams.get ('v') === version) await cache.delete (k);
  }

  async function fromCacheOrNetwork (request) {
    const cache = await caches.open (CACHE);
    const hit = await cache.match (request);
    if (hit) return hit;
    const res = isolated (await fetch (request));
    if (res.ok) await cache.put (request, res.clone());
    return res;
  }

  // La página nueva: si es otra versión, se bajan sus archivos (en segundo plano) y se avisa
  let checking = null;
  async function refreshPage (cachedHtml, open) { // open: la versión de una pestaña abierta, que no se borra
    const res = await freshPage();
    if (! res.ok) return;
    const html = await res.clone().text();
    const version = versionOf (html);
    if (! version || version === versionOf (cachedHtml || '')) {
      if (! cachedHtml) await (await caches.open (CACHE)).put (pageKey(), isolated (res));
      return;
    }
    const cache = await caches.open (CACHE);
    // Cada archivo tiene que ser el de esta versión (tamaño y huella que lleva la página): si la web
    // estaba a mitad de publicarse y llega uno de otra, no se guarda nada (se intenta más tarde)
    const want = expectedOf (html);
    for (const name of APP_FILES) {
      const f = fileUrl (name, version);
      if (await cache.match (f)) continue;
      const r = await fetch (f, { cache: 'no-store' });
      if (! r.ok && name !== 'MIDIScoreRecordingSession.worker.js') return; // incompleta: se intentará la próxima vez
      if (! r.ok) continue;
      if (want[name] && ! await matches (await r.clone().arrayBuffer(), want[name])) {
        await dropVersion (cache, version);
        return;
      }
      await cache.put (f, isolated (r));
    }
    // Ya está todo: la página nueva pasa a ser la guardada
    await cache.put (pageKey(), isolated (new Response (html, { status: 200, headers: res.headers })));
    // Fuera las versiones viejas (se quedan la abierta y la nueva)
    const keys = await cache.keys();
    const versions = [...new Set (keys.map ((k) => new URL (k.url).searchParams.get ('v')).filter (Boolean))];
    const old = versions.filter ((v) => v !== version && v !== versionOf (cachedHtml || '') && v !== open);
    if (versions.length > KEEP_VERSIONS)
      for (const k of keys)
        if (old.includes (new URL (k.url).searchParams.get ('v'))) await cache.delete (k);
    for (const c of await self.clients.matchAll ({ type: 'window' }))
      c.postMessage ({ tipo: 'nueva-version', version });
  }

  async function page (request, event) {
    const cache = await caches.open (CACHE);
    const cached = await cache.match (pageKey());
    let cachedVersion = '';
    if (cached) {
      const html = await cached.clone().text();
      if (await complete (cache, html)) {
        if (! checking) checking = refreshPage (html).catch (() => {}).finally (() => { checking = null; });
        event.waitUntil (checking); // que el navegador no pare el service worker a media descarga
        return cached;
      }
      cachedVersion = versionOf (html);
    }
    // Primera vez, o la copia guardada no sirve: la página de ahora, de la red (sin copias
    // intermedias), y se guarda. Sin red, la guardada (es lo que hay).
    let res;
    try { res = await freshPage(); }
    catch (e) { if (cached) return cached; throw e; }
    if (! res.ok) { if (cached) return cached; return isolated (res); }
    const out = isolated (res);
    await dropVersion (cache, cachedVersion); // lo que hubiera de la que no servía: se baja otra vez
    await cache.put (pageKey(), out.clone());
    return out;
  }

  // Una pestaña abierta pregunta (al volver a ella) si hay versión nueva; se le contesta cuando está bajada
  // entera, también si la bajó otra pestaña
  async function look (client, open) {
    const cache = await caches.open (CACHE);
    const saved = async () => { const p = await cache.match (pageKey()); return p ? p.text() : ''; };
    if (! checking) checking = refreshPage (await saved(), open).catch (() => {}).finally (() => { checking = null; });
    await checking;
    const html = await saved(), version = versionOf (html);
    if (client && version && version !== open && await complete (cache, html))
      client.postMessage ({ tipo: 'nueva-version', version });
  }
  self.addEventListener ('message', (e) => {
    if (e.data && e.data.tipo === 'mira-version') e.waitUntil (look (e.source, String (e.data.version || '')));
  });

  self.addEventListener ('install', () => self.skipWaiting());
  self.addEventListener ('activate', (e) => e.waitUntil (self.clients.claim()));
  self.addEventListener ('fetch', (e) => {
    const r = e.request;
    if (r.cache === 'only-if-cached' && r.mode !== 'same-origin') return;
    const url = new URL (r.url);
    if (r.method === 'GET' && r.mode === 'navigate' && isPage (url)) {
      e.respondWith (page (r, e).catch (() => fetch (r).then (isolated)));
      return;
    }
    if (r.method === 'GET' && isAppFile (url)) {
      e.respondWith (fromCacheOrNetwork (r).catch (() => fetch (r).then (isolated)));
      return;
    }
    e.respondWith (fetch (r).then (isolated).catch ((err) => { console.error (err); throw err; }));
  });
} else if (! window.crossOriginIsolated && window.isSecureContext && navigator.serviceWorker) {
  navigator.serviceWorker.register (document.currentScript.src).then ((reg) => {
    if (sessionStorage.getItem ('coiRecargado')) return;
    sessionStorage.setItem ('coiRecargado', '1');
    if (reg.active && ! navigator.serviceWorker.controller) location.reload();
    else navigator.serviceWorker.addEventListener ('controllerchange', () => location.reload());
  });
} else if (window.isSecureContext && navigator.serviceWorker) {
  // Ya aislada: que el navegador mire si hay un service worker nuevo (este archivo cambió)
  navigator.serviceWorker.register (document.currentScript.src).catch (() => {});
}
