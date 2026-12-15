// coi-serviceworker.js
/*  La versión web usa hilos (SharedArrayBuffer), que el navegador solo permite si la página está
    "aislada" (cabeceras COOP/COEP). GitHub Pages no deja poner cabeceras, así que este service
    worker las añade a cada respuesta. La primera visita recarga la página una vez.

    Además guarda una copia de la aplicación: después de la primera vez arranca desde aquí, sin
    esperar a la red, y la versión nueva se descarga en segundo plano (se usa la próxima vez que se
    abre, o al pulsar «Usar ahora» en el aviso). */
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
  async function refreshPage (cachedHtml) {
    const res = await fetch (pageKey(), { cache: 'no-store' });
    if (! res.ok) return;
    const html = await res.clone().text();
    const version = versionOf (html);
    if (! version || version === versionOf (cachedHtml || '')) {
      if (! cachedHtml) await (await caches.open (CACHE)).put (pageKey(), isolated (res));
      return;
    }
    const cache = await caches.open (CACHE);
    const base = new URL ('./', scope());
    const files = ['MIDIScoreRecordingSession.js', 'MIDIScoreRecordingSession.wasm', 'MIDIScoreRecordingSession.worker.js', 'juce-web.js']
                    .map ((f) => new URL (f + '?v=' + version, base).href);
    for (const f of files) {
      if (await cache.match (f)) continue;
      const r = await fetch (f, { cache: 'no-store' });
      if (! r.ok && ! f.includes ('worker.js')) return; // incompleta: se intentará la próxima vez
      if (r.ok) await cache.put (f, isolated (r));
    }
    // Ya está todo: la página nueva pasa a ser la guardada
    await cache.put (pageKey(), isolated (new Response (html, { status: 200, headers: res.headers })));
    // Fuera las versiones viejas (se quedan la abierta y la nueva)
    const keys = await cache.keys();
    const versions = [...new Set (keys.map ((k) => new URL (k.url).searchParams.get ('v')).filter (Boolean))];
    const old = versions.filter ((v) => v !== version && v !== versionOf (cachedHtml || ''));
    if (versions.length > KEEP_VERSIONS)
      for (const k of keys)
        if (old.includes (new URL (k.url).searchParams.get ('v'))) await cache.delete (k);
    for (const c of await self.clients.matchAll ({ type: 'window' }))
      c.postMessage ({ tipo: 'nueva-version', version });
  }

  async function page (request, event) {
    const cache = await caches.open (CACHE);
    const cached = await cache.match (pageKey());
    if (cached) {
      const html = await cached.clone().text();
      if (! checking) checking = refreshPage (html).catch (() => {}).finally (() => { checking = null; });
      event.waitUntil (checking); // que el navegador no pare el service worker a media descarga
      return cached;
    }
    // Primera vez: de la red, y se guarda
    const res = isolated (await fetch (request));
    if (res.ok) await cache.put (pageKey(), res.clone());
    return res;
  }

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
