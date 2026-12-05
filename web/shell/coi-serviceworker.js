// coi-serviceworker.js
/*  La versión web usa hilos (SharedArrayBuffer), que el navegador solo permite si la página está
    "aislada" (cabeceras COOP/COEP). GitHub Pages no deja poner cabeceras, así que este service
    worker las añade a cada respuesta. La primera visita recarga la página una vez. */
if (typeof window === 'undefined') {
  self.addEventListener ('install', () => self.skipWaiting());
  self.addEventListener ('activate', (e) => e.waitUntil (self.clients.claim()));
  self.addEventListener ('fetch', (e) => {
    const r = e.request;
    if (r.cache === 'only-if-cached' && r.mode !== 'same-origin') return;
    e.respondWith (fetch (r).then ((res) => {
      if (res.status === 0) return res;
      const h = new Headers (res.headers);
      h.set ('Cross-Origin-Embedder-Policy', 'require-corp');
      h.set ('Cross-Origin-Opener-Policy', 'same-origin');
      h.set ('Cross-Origin-Resource-Policy', 'cross-origin');
      return new Response (res.body, { status: res.status, statusText: res.statusText, headers: h });
    }).catch ((err) => { console.error (err); throw err; }));
  });
} else if (! window.crossOriginIsolated && window.isSecureContext && navigator.serviceWorker) {
  navigator.serviceWorker.register (document.currentScript.src).then ((reg) => {
    if (sessionStorage.getItem ('coiRecargado')) return;
    sessionStorage.setItem ('coiRecargado', '1');
    if (reg.active && ! navigator.serviceWorker.controller) location.reload();
    else navigator.serviceWorker.addEventListener ('controllerchange', () => location.reload());
  });
}
