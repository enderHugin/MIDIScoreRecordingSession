// juce-web.js
/*  Lado navegador de JUCE para MIDI Score Recording Session (versión web).

    - Ventanas: cada ventana de JUCE es un <canvas> dentro de #escritorio.
    - Entrada: ratón, dedo y lápiz (Pointer Events), rueda, teclado, portapapeles, arrastrar archivos.
    - Modo táctil: barra con Mayús/Ctrl/Alt que se quedan pulsadas, rueda con el dedo, clic derecho,
      teclado del sistema y piano en pantalla; mantener pulsado = clic derecho; dos dedos = desplazar
      y pellizcar = zoom.
    - Audio: AudioWorklet que lee un anillo en la memoria compartida de WebAssembly.
    - MIDI: Web MIDI, más el piano en pantalla como un teclado MIDI más.
    - Archivos: abrir con el selector del navegador; guardar descarga el archivo (o lo escribe donde
      se elija, en los navegadores que lo permiten). Ajustes y sesión se guardan en el navegador.
*/
'use strict';

var Module = window.Module || {};
window.Module = Module;

(function () {
  const desk = () => document.getElementById('escritorio');
  const wins = new Map();
  let zTop = 10;
  const TITLE_H = 28;

  //============================================================================
  // Pantalla
  Module.juceScreen = function () {
    const bar = document.getElementById ('barra-tactil');
    const pianoEl = document.getElementById ('piano');
    const barH = (bar && bar.classList.contains ('visible') ? bar.offsetHeight : 0)
               + (pianoEl && pianoEl.classList.contains ('visible') ? pianoEl.offsetHeight : 0);
    return { w: view.w || window.innerWidth, h: Math.max (100, (view.h || window.innerHeight) - barH) };
  };

  let resizeTimer = 0;
  function screenChanged () {
    clearTimeout (resizeTimer);
    resizeTimer = setTimeout (() => { if (Module.calledRun && Module._juce_wasmScreenChanged) J ('_juce_wasmScreenChanged'); }, 60);
  }
  window.addEventListener ('resize', screenChanged);
  if (window.visualViewport) window.visualViewport.addEventListener ('resize', screenChanged);

  // En iPad y iPhone, a veces el navegador da al cargar un tamaño que no es y luego no avisa del bueno, y deja
  // la página corrida hacia arriba (el menú, fuera de la vista). Se vuelve a poner en su sitio: al cargar, al
  // volver a la pestaña, al cambiar de tamaño y con el primer toque después de cualquiera de esas cosas
  const appleTouch = /iPad|iPhone|iPod/.test (navigator.userAgent) || (/Macintosh/.test (navigator.userAgent) && navigator.maxTouchPoints > 1);
  let laidOut = '', recheckOnTouch = true;
  const typing = () => { const a = document.activeElement; return !! a && /^(INPUT|TEXTAREA)$/.test (a.tagName); };
  // Lo que se ve de la página no siempre es la página entera, ni empieza arriba a la izquierda. Dos casos, en iPad y iPhone:
  // - Chrome, a veces, corre hacia arriba todas las páginas (la parte de arriba queda debajo de su barra) y moverla desde
  //   aquí no lo arregla. Se nota en que da por visibles menos puntos (innerHeight) de los que usa para colocar lo que va
  //   fijo a la página: esa diferencia es justo lo que está corrida.
  // - Safari no hace caso de «sin ampliar»: con un pellizco (o al escribir en un cuadro) la deja un poco ampliada, y el
  //   menú y los bordes quedan fuera. Lo que se ve lo dice visualViewport.
  // En los dos, el programa y las barras se ponen en lo que se ve
  const ruler = document.createElement ('div');
  ruler.style.cssText = 'position:fixed;left:0;top:0;right:0;bottom:0;visibility:hidden;pointer-events:none;z-index:-1';
  let view = { x: 0, y: 0, r: 0, b: 0, w: 0, h: 0 }; // lo que sobra por cada lado, y lo que se ve (0: la ventana entera)
  function measureView () {
    if (! appleTouch || ! document.body) return;
    if (! ruler.parentNode) document.body.appendChild (ruler);
    const vv = window.visualViewport, W = ruler.offsetWidth, H = ruler.offsetHeight;
    const now = { x: 0, y: 0, r: 0, b: 0, w: 0, h: 0 };
    if (vv && vv.scale > 1.005) {
      now.x = Math.ceil (Math.max (0, vv.offsetLeft)); now.y = Math.ceil (Math.max (0, vv.offsetTop));
      now.w = Math.max (200, Math.floor (vv.width) - 1); now.h = Math.max (200, Math.floor (vv.height) - 1);
      now.r = Math.max (0, W - now.x - now.w); now.b = Math.max (0, H - now.y - now.h);
    } else {
      const gap = Math.round (H - window.innerHeight);
      if (gap >= 8 && gap <= 160) now.y = gap;
    }
    if (Object.keys (now).every ((k) => now[k] === view[k])) return;
    view = now;
    const root = document.documentElement.style;
    root.setProperty ('--corrida', now.y + 'px'); root.setProperty ('--corrida-x', now.x + 'px');
    root.setProperty ('--sobra-r', now.r + 'px'); root.setProperty ('--sobra-b', now.b + 'px');
    console.log ('Página: se ve desde ' + now.x + ',' + now.y + (vv ? ', al ' + Math.round (vv.scale * 100) + ' %' : ''));
  }
  if (appleTouch) {
    // Que un pellizco sin querer no la amplíe (el zoom de la partitura es otra cosa: va por los toques del lienzo)
    for (const name of ['gesturestart', 'gesturechange', 'gestureend'])
      document.addEventListener (name, (e) => e.preventDefault(), { passive: false });
    if (window.visualViewport) for (const name of ['scroll', 'resize'])
      window.visualViewport.addEventListener (name, () => settlePage (false));
  }
  function settlePage (nudge) {
    if (typing()) return; // (con el teclado del sistema abierto, la página se corre a propósito)
    const vv = window.visualViewport;
    const moved = window.scrollX || window.scrollY || (vv && vv.scale === 1 && (vv.offsetTop || vv.offsetLeft));
    if (moved || (nudge && appleTouch)) {
      // Moverla un punto y volver, en el mismo cuadro: así el navegador recalcula dónde va
      const b = document.body.style, h = document.documentElement.style;
      const was = [b.height, h.height];
      b.height = h.height = 'calc(100% + 2px)';
      window.scrollTo (0, 1);
      window.scrollTo (0, 0);
      [b.height, h.height] = was;
      window.scrollTo (0, 0);
    }
    measureView();
    const s = Module.juceScreen(), now = s.w + 'x' + s.h;
    if (Module.calledRun && now !== laidOut) { laidOut = now; screenChanged(); }
  }
  Module.juceSettlePage = () => { recheckOnTouch = true; settlePage (true); setTimeout (() => settlePage (true), 400); };
  for (const [target, name] of [[window, 'pageshow'], [window, 'orientationchange'], [window, 'resize'], [document, 'visibilitychange']])
    target.addEventListener (name, () => { if (document.visibilityState !== 'hidden') Module.juceSettlePage(); });
  window.addEventListener ('scroll', () => settlePage (false));
  window.addEventListener ('focusout', () => setTimeout (() => settlePage (true), 300)); // (al cerrarse el teclado del sistema)
  window.addEventListener ('pointerup', () => { if (recheckOnTouch) { recheckOnTouch = false; settlePage (true); } }, true);
  setInterval (() => settlePage (false), 1000); // (solo compara: si nada ha cambiado, no hace nada)

  // Llamar a la aplicación solo cuando ya ha arrancado (una tecla o un cambio de tamaño durante la carga
  // no deben romperla)
  const J = (name, ...args) => (Module.calledRun && typeof Module[name] === 'function') ? Module[name] (...args) : 0;

  //============================================================================
  // Ventanas
  let bigImage = null; // (ver blit)
  Module.juceWin = {
    create (id, titleBar, transparent, resizable, main) {
      const el = document.createElement ('div');
      el.className = 'jwin' + (titleBar ? ' con-titulo' : '');
      el.style.display = 'none';
      el.style.zIndex = ++zTop;
      let title = null;
      if (titleBar) {
        title = document.createElement ('div');
        title.className = 'jtitulo';
        const text = document.createElement ('span');
        const close = document.createElement ('button');
        close.className = 'jcerrar';
        close.textContent = '✕';
        close.title = 'Cerrar';
        close.addEventListener ('click', (e) => { e.stopPropagation(); J ('_juce_wasmClose', id); });
        title.append (text, close);
        el.appendChild (title);
        dragTitle (id, title);
      }
      const canvas = document.createElement ('canvas');
      canvas.dataset.id = id;
      el.appendChild (canvas);
      if (titleBar && resizable) {
        const grip = document.createElement ('div');
        grip.className = 'jagarre';
        el.appendChild (grip);
        dragResize (id, grip);
      }
      desk().appendChild (el);
      // Solo la primera ventana normal es la principal (la que ocupa la página y va siempre debajo);
      // las demás con barra de tareas (Temas, Transcribir...) son diálogos y van encima.
      const isMain = !! main && ! [...wins.values()].some ((o) => o.main);
      const w = { id, main: isMain, el, title, canvas, ctx: canvas.getContext ('2d', { alpha: !! transparent }), x: 0, y: 0, w: 1, h: 1 };
      wins.set (id, w);
      if (w.main) el.style.zIndex = 1;
      attachPointer (w);
    },
    destroy (id) {
      const w = wins.get (id);
      if (w) { w.el.remove(); wins.delete (id); }
    },
    setVisible (id, v) {
      const w = wins.get (id);
      if (w) w.el.style.display = v ? 'block' : 'none';
    },
    setTitle (id, t) {
      const w = wins.get (id);
      if (w && w.title) w.title.firstChild.textContent = t;
      else if (w && w.main && t) document.title = t;
    },
    setBounds (id, x, y, width, height, scale) {
      const w = wins.get (id);
      if (! w) return;
      Object.assign (w, { x, y, w: width, h: height });
      const top = w.title ? y - TITLE_H : y;
      w.el.style.left = x + 'px';
      w.el.style.top = top + 'px';
      w.el.style.width = width + 'px';
      w.canvas.style.width = width + 'px';
      w.canvas.style.height = height + 'px';
      const pw = Math.round (width * scale), ph = Math.round (height * scale);
      if (w.canvas.width !== pw || w.canvas.height !== ph) {
        w.canvas.width = pw;
        w.canvas.height = ph;
      }
    },
    toFront (id) {
      const w = wins.get (id);
      // La ventana principal ocupa toda la página: siempre debajo de las demás (en la web no hay
      // barra de tareas para recuperar una ventana que haya quedado detrás de ella).
      if (w) w.el.style.zIndex = w.main ? 1 : (w.top ? 1000000 : 0) + ++zTop;
    },
    setOnTop (id, on) {
      const w = wins.get (id);
      if (! w) return;
      w.top = !! on;
      Module.juceWin.toFront (id);
    },
    toBehind (id, other) {
      const w = wins.get (id), o = wins.get (other);
      if (w && o) w.el.style.zIndex = (parseInt (o.el.style.zIndex) || 10) - 1;
    },
    setAlpha (id, a) {
      const w = wins.get (id);
      if (w) w.el.style.opacity = a;
    },
    blit (id, pixels, x, y, width, height) {
      const w = wins.get (id);
      if (! w || width <= 0 || height <= 0) return;
      // pixels es la memoria del programa (compartida: hay que copiarla). El hueco de los trozos grandes se guarda,
      // que reservar 22 MB en cada dibujo de la pantalla entera es lo que más cuesta en un iPad
      let img = bigImage;
      if (! img || img.width !== width || img.height !== height) {
        img = w.ctx.createImageData (width, height);
        if (width * height > 500000) bigImage = img;
      }
      img.data.set (pixels);
      w.ctx.putImageData (img, x, y);
    },
    setCursor (id, css) {
      const w = wins.get (id);
      if (w) w.canvas.style.cursor = css;
    },
    textInput (id, x, y, on) {
      if (! touch.active) return;
      const t = textSink();
      if (on) { t.style.left = x + 'px'; t.style.top = y + 'px'; t.focus ({ preventScroll: true }); }
      else t.blur();
    }
  };

  function dragTitle (id, title) {
    title.addEventListener ('pointerdown', (e) => {
      if (e.target.tagName === 'BUTTON') return;
      const w = wins.get (id);
      const sx = e.clientX, sy = e.clientY, ox = w.x, oy = w.y;
      title.setPointerCapture (e.pointerId);
      J ('_juce_wasmFocus', id);
      Module.juceWin.toFront (id);
      const move = (ev) => J ('_juce_wasmMoved', id, Math.round (ox + ev.clientX - sx), Math.max (TITLE_H, Math.round (oy + ev.clientY - sy)));
      const up = () => { title.removeEventListener ('pointermove', move); title.removeEventListener ('pointerup', up); };
      title.addEventListener ('pointermove', move);
      title.addEventListener ('pointerup', up);
      e.preventDefault();
    });
  }

  function dragResize (id, grip) {
    grip.addEventListener ('pointerdown', (e) => {
      const w = wins.get (id);
      const sx = e.clientX, sy = e.clientY, ow = w.w, oh = w.h;
      grip.setPointerCapture (e.pointerId);
      const move = (ev) => J ('_juce_wasmResized', id, Math.max (80, Math.round (ow + ev.clientX - sx)), Math.max (60, Math.round (oh + ev.clientY - sy)));
      const up = () => { grip.removeEventListener ('pointermove', move); grip.removeEventListener ('pointerup', up); };
      grip.addEventListener ('pointermove', move);
      grip.addEventListener ('pointerup', up);
      e.preventDefault();
    });
  }

  //============================================================================
  // Pantalla completa (botón de la barra, F11, barra táctil)
  // ---- Letras hechas por el navegador (más nítidas que las de JUCE) ----
  // JUCE coloca cada letra con las medidas de Liberation; aquí se dibuja con «MSRS Sans», que es
  // Arial del sistema (mismas medidas que Liberation Sans) o, si no hay Arial, la propia Liberation.
  const glyphFamilies = ['"MSRS Sans", sans-serif', '"MSRS Serif", serif', '"MSRS Mono", monospace'];
  let glyphCanvas = null, glyphCtx = null;
  // Se dibuja como en una página: letra negra sobre blanco (o blanca sobre negro, para las claras),
  // en un lienzo opaco, y de ahí sale cuánto cubre cada píxel
  Module.juceGlyph = function (cp, family, bold, italic, size, hs, fx, out, cap, light) {
    if (!glyphCtx) {
      glyphCanvas = document.createElement('canvas');
      glyphCanvas.width = glyphCanvas.height = 64;
      glyphCtx = glyphCanvas.getContext('2d', { alpha: false, willReadFrequently: true });
      if (!glyphCtx) return -1;
    }
    const ctx = glyphCtx;
    const font = (italic ? 'italic ' : '') + (bold ? 'bold ' : '') + size + 'px ' + glyphFamilies[family];
    if (document.fonts && !document.fonts.check(font)) return -1; // aún no cargada: la hace JUCE
    ctx.font = font;
    const ch = String.fromCodePoint(cp);
    const m = ctx.measureText(ch);
    const l = m.actualBoundingBoxLeft || 0, r = m.actualBoundingBoxRight || 0;
    const a = m.actualBoundingBoxAscent || 0, d = m.actualBoundingBoxDescent || 0;
    if (r + l <= 0 || a + d <= 0) return 0; // en blanco
    const padL = Math.ceil(l * hs) + 2, asc = Math.ceil(a) + 2;
    const w = padL + Math.ceil(r * hs + fx) + 2, h = asc + Math.ceil(d) + 2;
    if (w > cap || h > cap) return -1;
    if (glyphCanvas.width < w || glyphCanvas.height < h) {
      glyphCanvas.width = Math.max(glyphCanvas.width, w);
      glyphCanvas.height = Math.max(glyphCanvas.height, h);
      ctx.font = font;
    }
    ctx.setTransform(1, 0, 0, 1, 0, 0);
    ctx.fillStyle = light ? '#000' : '#fff';
    ctx.fillRect(0, 0, w, h);
    ctx.setTransform(hs, 0, 0, 1, padL + fx, asc);
    ctx.fillStyle = light ? '#fff' : '#000';
    ctx.textBaseline = 'alphabetic';
    ctx.textAlign = 'left';
    ctx.fillText(ch, 0, 0);
    const px = ctx.getImageData(0, 0, w, h).data;
    const heap = Module.HEAPU8;
    const h32 = new Int32Array(heap.buffer, out, 4);
    h32[0] = w; h32[1] = h; h32[2] = -padL; h32[3] = -asc;
    // Cobertura: lo que la letra ha cambiado el fondo (media de rojo, verde y azul por si sale en color)
    if (light) for (let i = 0, o = out + 16; i < w * h; ++i, ++o) heap[o] = (px[i * 4] + px[i * 4 + 1] + px[i * 4 + 2]) / 3;
    else       for (let i = 0, o = out + 16; i < w * h; ++i, ++o) heap[o] = 255 - (px[i * 4] + px[i * 4 + 1] + px[i * 4 + 2]) / 3;
    return 1;
  };

  Module.juceToggleFullscreen = function () {
    const d = document, el = d.documentElement;
    if (d.fullscreenElement || d.webkitFullscreenElement) {
      (d.exitFullscreen || d.webkitExitFullscreen).call (d);
      return;
    }
    const go = el.requestFullscreen || el.webkitRequestFullscreen;
    if (go) {
      const r = go.call (el, { navigationUI: 'hide' });
      if (r && r.catch) r.catch (() => {});
      return;
    }
    // iPhone: Safari no tiene pantalla completa para páginas; sí como app en la pantalla de inicio
    aviso ('En el iPhone, para verla a pantalla completa: Compartir \u2192 A\u00f1adir a pantalla de inicio, y abrirla desde ese icono.');
  };
  document.addEventListener ('fullscreenchange', screenChanged);
  document.addEventListener ('webkitfullscreenchange', screenChanged);

  function aviso (text) {
    const ov = document.createElement ('div');
    ov.className = 'aviso sin-juce';
    const box = document.createElement ('div');
    box.style.flexDirection = 'column';
    box.style.maxWidth = '420px';
    const p = document.createElement ('p');
    p.textContent = text;
    p.style.margin = '0 0 10px';
    const ok = document.createElement ('button');
    ok.textContent = 'Vale';
    box.append (p, ok);
    ov.appendChild (box);
    document.body.appendChild (ov);
    ok.onclick = () => ov.remove();
  }

  //============================================================================
  // Modificadores: los del teclado más los de la barra táctil
  const sticky = { shift: 0, ctrl: 0, alt: 0 };  // 0 no, 1 para el siguiente gesto, 2 fijo
  function keyMods (e) {
    let m = 0;
    if (e.shiftKey || sticky.shift) m |= 1;
    if (e.ctrlKey || e.metaKey || sticky.ctrl) m |= 2;
    if (e.altKey || sticky.alt) m |= 4;
    return m;
  }
  function buttonMods (buttons) {
    let m = 0;
    if (buttons & 1) m |= 8;
    if (buttons & 2) m |= 16;
    if (buttons & 4) m |= 32;
    return m;
  }
  function consumeSticky () {
    let changed = false;
    for (const k of Object.keys (sticky)) if (sticky[k] === 1) { sticky[k] = 0; changed = true; }
    if (changed) updateBar();
  }

  //============================================================================
  // Ratón, dedo y lápiz
  const touchIndexes = new Map();
  function touchIndex (pointerId) {
    if (! touchIndexes.has (pointerId)) {
      const used = new Set (touchIndexes.values());
      let i = 0;
      while (used.has (i)) ++i;
      touchIndexes.set (pointerId, i);
    }
    return touchIndexes.get (pointerId);
  }

  function local (w, e) {
    const r = w.canvas.getBoundingClientRect();
    return [e.clientX - r.left, e.clientY - r.top];
  }

  function sendPointer (w, x, y, mods, e, kind, index) {
    J ('_juce_wasmPointer', w.id, x, y, mods, e.pressure || (mods & 56 ? 1 : 0), kind, index, performance.now());
  }

  let lastHover = null;
  function attachPointer (w) {
    const c = w.canvas;
    c.addEventListener ('contextmenu', (e) => e.preventDefault());
    c.addEventListener ('pointerdown', (e) => {
      ensureAudio();
      if (e.pointerType === 'touch') { touch.down (w, e); return; }
      if (e.pointerType === 'mouse') touch.setActive (false);
      c.setPointerCapture (e.pointerId);
      const [x, y] = local (w, e);
      let mods = keyMods (e) | buttonMods (e.buttons);
      if (touch.rightClickNext) { mods = (mods & ~8) | 16; }
      sendPointer (w, x, y, mods, e, e.pointerType === 'pen' ? 2 : 0, 0);
      e.preventDefault();
    });
    c.addEventListener ('pointermove', (e) => {
      if (e.pointerType === 'touch') { touch.move (w, e); return; }
      const [x, y] = local (w, e);
      let mods = keyMods (e) | buttonMods (e.buttons);
      if (touch.rightClickNext && (mods & 8)) mods = (mods & ~8) | 16;
      if (lastHover && lastHover !== w && ! (mods & 56)) leave (lastHover, e);
      lastHover = w;
      const evs = e.getCoalescedEvents ? e.getCoalescedEvents() : [e];
      for (const ev of (evs.length ? evs : [e])) {
        const [cx, cy] = local (w, ev);
        sendPointer (w, cx, cy, mods, ev, e.pointerType === 'pen' ? 2 : 0, 0);
      }
    });
    const up = (e) => {
      if (e.pointerType === 'touch') { touch.up (w, e, e.type === 'pointercancel'); return; }
      const [x, y] = local (w, e);
      sendPointer (w, x, y, keyMods (e) | buttonMods (e.buttons), e, e.pointerType === 'pen' ? 2 : 0, 0);
      if (touch.rightClickNext) { touch.rightClickNext = false; updateBar(); }
      consumeSticky();
    };
    c.addEventListener ('pointerup', up);
    c.addEventListener ('pointercancel', up);
    c.addEventListener ('pointerleave', (e) => { if (e.pointerType === 'mouse' && ! e.buttons) leave (w, e); });
    c.addEventListener ('wheel', (e) => { e.preventDefault(); wheel (w, e); }, { passive: false });
  }

  function leave (w, e) {
    J ('_juce_wasmPointer', w.id, -100000, -100000, keyMods (e), 0, 0, 0, performance.now());
  }

  // Rueda: un paso de JUCE por "muesca"; los trackpads se acumulan
  const wheelAcc = { x: 0, y: 0 };
  function wheel (w, e) {
    const k = e.deltaMode === 1 ? 40 : e.deltaMode === 2 ? 800 : 1;
    wheelAcc.x += e.deltaX * k;
    wheelAcc.y += e.deltaY * k;
    const step = 100;
    const [x, y] = local (w, e);
    while (Math.abs (wheelAcc.y) >= step || Math.abs (wheelAcc.x) >= step) {
      let dx = 0, dy = 0;
      if (Math.abs (wheelAcc.y) >= step) { dy = wheelAcc.y > 0 ? -0.4 : 0.4; wheelAcc.y -= Math.sign (wheelAcc.y) * step; }
      else { dx = wheelAcc.x > 0 ? -0.4 : 0.4; wheelAcc.x -= Math.sign (wheelAcc.x) * step; }
      J ('_juce_wasmWheel', w.id, x, y, dx, dy, keyMods (e), 0, performance.now());
    }
    clearTimeout (wheel.t);
    wheel.t = setTimeout (() => { wheelAcc.x = wheelAcc.y = 0; }, 250);
  }

  //============================================================================
  // Un móvil: pantalla táctil con el lado corto de menos de 520 puntos (ya tienen en cuenta la densidad: es el tamaño real)
  let phoneOn = false, wentFull = false;
  Module.mscIsPhone = () => (navigator.maxTouchPoints || 0) > 0 && Math.min (screen.width, screen.height) < 520;
  Module.mscSetPhone = (on) => {
    phoneOn = !! on;
    document.body.classList.toggle ('movil', phoneOn);
    Module.mscShowKeys (! phoneOn && touch.active);
  };
  Module.mscShowKeys = (on) => {
    const bar = document.getElementById ('barra-tactil');
    if (bar) bar.classList.toggle ('visible', !! on);
    screenChanged();
  };
  // Lo que ocupa la cámara a izquierda y derecha
  const inset = document.createElement ('div');
  inset.style.cssText = 'position:fixed;visibility:hidden;pointer-events:none;padding-left:env(safe-area-inset-left);padding-right:env(safe-area-inset-right)';
  Module.mscInset = (side) => {
    if (! inset.isConnected) document.body.appendChild (inset);
    return Math.round (parseFloat (getComputedStyle (inset)[side ? 'paddingRight' : 'paddingLeft'])) || 0;
  };
  // Con el primer toque, a pantalla completa y en horizontal (una vez: si se sale, no se insiste)
  window.addEventListener ('pointerup', () => {
    if (! phoneOn || wentFull || document.fullscreenElement || appleTouch) return;
    wentFull = true;
    const r = document.documentElement.requestFullscreen && document.documentElement.requestFullscreen ({ navigationUI: 'hide' });
    if (r && r.then) r.then (() => screen.orientation && screen.orientation.lock && screen.orientation.lock ('landscape')).catch (() => {});
  }, true);

  // Gestos táctiles
  const touch = {
    active: false,
    rightClickNext: false,
    wheelMode: false,
    pending: null,      // primer dedo todavía sin decidir (toque, arrastre o mantener)
    forwarded: null,    // dedo que ya se pasa a JUCE como arrastre
    pts: new Map(),
    two: null,

    setActive (on) {
      if (this.active === on) return;
      this.active = on;
      document.body.classList.toggle ('tactil', on);
      // (en la disposición de móvil la barra no sale sola: tiene su botón)
      const bar = document.getElementById ('barra-tactil');
      if (bar && ! phoneOn) bar.classList.toggle ('visible', on);
      screenChanged();
    },

    down (w, e) {
      this.setActive (true);
      w.canvas.setPointerCapture (e.pointerId);
      const [x, y] = local (w, e);
      this.pts.set (e.pointerId, { w, x, y, sx: x, sy: y });
      e.preventDefault();

      // Con la ayuda táctil el primer dedo ya se estaba pasando: si llega otro, se anula (soltar muy
      // lejos, que la aplicación entiende como «nada») y pasa a ser un gesto de dos dedos
      if (this.pts.size === 2 && this.forwarded && this.forwarded.aid) {
        const f = this.forwarded;
        sendPointer (f.w, -100000, -100000, f.mods & 7, {}, 1, 0);
        this.forwarded = null;
      }
      if (this.pts.size === 2 && ! this.forwarded) {
        // Dos dedos: desplazar y pellizcar
        this.cancelPending();
        const [a, b] = [...this.pts.values()];
        this.two = { w: a.w, cx: (a.x + b.x) / 2, cy: (a.y + b.y) / 2, d: Math.hypot (a.x - b.x, a.y - b.y), acc: 0, accX: 0 };
        return;
      }
      if (this.pts.size > 1) return;

      if (this.wheelMode) {
        this.pending = { w, id: e.pointerId, x, y, wheel: true, acc: 0 };
        return;
      }
      // Con la ayuda táctil (puntero o lupa) la aplicación necesita el dedo desde el primer momento:
      // sin esperar a ver si es toque, arrastre o «mantener pulsado = clic derecho»
      if (Module.juceTouchAid) {
        this.forwarded = { id: e.pointerId, w, x, y, aid: true, mods: keyMods ({}) | (this.rightClickNext ? 16 : 8) };
        sendPointer (w, x, y, this.forwarded.mods & 7, {}, 1, 0);
        sendPointer (w, x, y, this.forwarded.mods, { pressure: 1 }, 1, 0);
        if (this.rightClickNext) { this.rightClickNext = false; updateBar(); }
        consumeSticky();
        return;
      }
      const p = { w, id: e.pointerId, x, y, e };
      p.timer = setTimeout (() => {
        // Mantener pulsado = clic derecho
        if (this.pending !== p) return;
        this.pending = null;
        const mods = keyMods ({});
        sendPointer (w, x, y, mods, {}, 1, 0);
        sendPointer (w, x, y, mods | 16, { pressure: 1 }, 1, 0);
        sendPointer (w, x, y, mods, {}, 1, 0);
        if (navigator.vibrate) navigator.vibrate (15);
        consumeSticky();
        p.done = true;
        this.forwarded = { id: e.pointerId, ignore: true };
      }, 550);
      this.pending = p;
    },

    move (w, e) {
      const pt = this.pts.get (e.pointerId);
      if (! pt) return;
      const [x, y] = local (pt.w, e);
      pt.x = x; pt.y = y;

      if (this.two) {
        const [a, b] = [...this.pts.values()];
        if (! a || ! b) return;
        const cx = (a.x + b.x) / 2, cy = (a.y + b.y) / 2, d = Math.hypot (a.x - b.x, a.y - b.y);
        const t = this.two;
        t.acc += cy - t.cy;
        t.accX += cx - t.cx;
        const step = 40;
        while (Math.abs (t.acc) >= step) {
          J ('_juce_wasmWheel', t.w.id, cx, cy, 0, t.acc > 0 ? 0.4 : -0.4, 0, 1, performance.now());
          t.acc -= Math.sign (t.acc) * step;
        }
        while (Math.abs (t.accX) >= step) {
          J ('_juce_wasmWheel', t.w.id, cx, cy, t.accX > 0 ? 0.4 : -0.4, 0, 0, 1, performance.now());
          t.accX -= Math.sign (t.accX) * step;
        }
        if (t.d > 20 && d > 20 && Math.abs (d / t.d - 1) > 0.04) {
          J ('_juce_wasmMagnify', t.w.id, cx, cy, d / t.d, performance.now());
          t.d = d;
        }
        t.cx = cx; t.cy = cy;
        return;
      }

      const p = this.pending;
      if (p && p.id === e.pointerId) {
        if (p.wheel) {
          // Modo rueda: deslizar arriba/abajo = girar la rueda sobre donde se tocó
          p.acc += y - p.lastY || 0;
          p.lastY = y;
          const step = 24;
          while (Math.abs (p.acc) >= step) {
            J ('_juce_wasmWheel', p.w.id, p.x, p.y, 0, p.acc > 0 ? -0.4 : 0.4, keyMods ({}), 0, performance.now());
            p.acc -= Math.sign (p.acc) * step;
          }
          return;
        }
        if (Math.hypot (x - p.x, y - p.y) < 8) return;
        // Empieza un arrastre
        clearTimeout (p.timer);
        this.pending = null;
        this.forwarded = { id: e.pointerId, w: p.w, x: p.x, y: p.y, mods: keyMods ({}) | (this.rightClickNext ? 16 : 8) };
        sendPointer (p.w, p.x, p.y, this.forwarded.mods & 7, {}, 1, 0);
        sendPointer (p.w, p.x, p.y, this.forwarded.mods, { pressure: 1 }, 1, 0);
      }
      const f = this.forwarded;
      if (f && f.id === e.pointerId && ! f.ignore) {
        // Los modificadores de la barra cuentan también a mitad del arrastre (p. ej. Alt = copiar)
        f.mods = (f.mods & 24) | keyMods ({});
        f.x = x; f.y = y;
        sendPointer (f.w, x, y, f.mods, { pressure: e.pressure || 1 }, 1, 0);
      }
    },

    /** Un botón de la barra (Mayús, Ctrl, Alt) tocado con el otro dedo mientras se arrastra: que se
        note ya, sin esperar a que el dedo se mueva. Si el dedo aún no se había movido, empieza el
        arrastre (y no salta el "mantener pulsado = clic derecho"). */
    modsChanged () {
      const p = this.pending;
      if (p && ! p.wheel) {
        clearTimeout (p.timer);
        this.pending = null;
        this.forwarded = { id: p.id, w: p.w, x: p.x, y: p.y, mods: keyMods ({}) | (this.rightClickNext ? 16 : 8) };
        sendPointer (p.w, p.x, p.y, this.forwarded.mods & 7, {}, 1, 0);
        sendPointer (p.w, p.x, p.y, this.forwarded.mods, { pressure: 1 }, 1, 0);
        return;
      }
      const f = this.forwarded;
      if (f && ! f.ignore && f.x !== undefined) {
        f.mods = (f.mods & 24) | keyMods ({});
        sendPointer (f.w, f.x, f.y, f.mods, { pressure: 1 }, 1, 0);
      }
    },

    up (w, e, cancelled) {
      const pt = this.pts.get (e.pointerId);
      this.pts.delete (e.pointerId);
      if (this.two) {
        if (this.pts.size === 0) {
          const t = this.two;
          this.two = null;
          sendPointer (t.w, -100000, -100000, 0, {}, 1, 0); // (que no quede nada señalado)
        }
        return;
      }
      const p = this.pending;
      if (p && p.id === e.pointerId) {
        clearTimeout (p.timer);
        this.pending = null;
        if (! p.wheel && ! cancelled) {
          // Un toque: clic (o clic derecho si está elegido)
          const btn = this.rightClickNext ? 16 : 8;
          const mods = keyMods ({});
          sendPointer (p.w, p.x, p.y, mods, {}, 1, 0);
          sendPointer (p.w, p.x, p.y, mods | btn, { pressure: 1 }, 1, 0);
          sendPointer (p.w, p.x, p.y, mods, {}, 1, 0);
        }
        this.finishGesture (p.w);
        return;
      }
      const f = this.forwarded;
      if (f && f.id === e.pointerId) {
        this.forwarded = null;
        if (! f.ignore && pt) sendPointer (f.w, pt.x, pt.y, f.mods & 7, {}, 1, 0);
        this.finishGesture (f.w);
      }
    },

    cancelPending () {
      if (this.pending) { clearTimeout (this.pending.timer); this.pending = null; }
    },

    finishGesture (w) {
      // El dedo ya no está: que no se queden "debajo del ratón" las ayudas que salen al pasar por encima
      if (w && this.pts.size === 0) sendPointer (w, -100000, -100000, 0, {}, 1, 0);
      if (this.rightClickNext) this.rightClickNext = false;
      consumeSticky();
      updateBar();
    }
  };
  Module.juceTouch = touch;

  //============================================================================
  // Teclado
  const special = {
    Enter: 13, Escape: 27, Backspace: 8, Tab: 9, Delete: 46, Insert: 45,
    ArrowLeft: 37, ArrowUp: 38, ArrowRight: 39, ArrowDown: 40,
    PageUp: 33, PageDown: 34, End: 35, Home: 36,
    MediaPlayPause: 179, MediaStop: 178, MediaTrackNext: 176, MediaTrackPrevious: 177
  };
  const numpad = { NumpadMultiply: 106, NumpadAdd: 107, NumpadSubtract: 109, NumpadDecimal: 110, NumpadDivide: 111, NumpadEqual: 320 };
  const modifierKeys = new Set (['Shift', 'Control', 'Alt', 'Meta', 'AltGraph', 'CapsLock']);

  function keyInfo (e) {
    const K = (c) => 0x20000 + c;
    if (modifierKeys.has (e.key)) return [0, 0];
    if (e.code && e.code.startsWith ('Numpad')) {
      if (/^Numpad[0-9]$/.test (e.code) && /^[0-9]$/.test (e.key)) return [K (96 + +e.code.slice (6)), e.key.charCodeAt (0)];
      if (numpad[e.code]) return [K (numpad[e.code]), e.key.length === 1 ? e.key.charCodeAt (0) : 0];
      if (e.code === 'NumpadEnter') return [K (13), 0];
    }
    if (special[e.key]) return [K (special[e.key]), 0];
    const f = /^F([0-9]{1,2})$/.exec (e.key);
    if (f) return [K (111 + +f[1]), 0];
    if ([...e.key].length === 1) {
      const ch = e.key.codePointAt (0);
      const withMods = e.ctrlKey || e.metaKey || e.altKey;
      let code = String.fromCodePoint (ch).toLowerCase().codePointAt (0);
      if (withMods && /^Key[A-Z]$/.test (e.code)) code = e.code.charCodeAt (3) + 32;
      else if (withMods && /^Digit[0-9]$/.test (e.code)) code = e.code.charCodeAt (5);
      const text = (e.ctrlKey || e.metaKey) ? 0 : ch;
      return [code, text];
    }
    return [0, 0];
  }

  let pendingPaste = null;
  const heldKeys = new Map(); // tecla física → el código con el que se pulsó
  function onKey (e, down) {
    if (e.target && e.target.closest && e.target.closest ('.sin-juce')) return;
    if (e.isComposing || e.keyCode === 229) return;
    ensureAudio();
    let [code, text] = keyInfo (e);
    // Se suelta la misma que se pulsó: con Mayús ya levantada, la de * dice que es + (y * se quedaba «pulsada»)
    if (down) { if (e.code && code) heldKeys.set (e.code, code); }
    else if (heldKeys.has (e.code)) { code = heldKeys.get (e.code); heldKeys.delete (e.code); }
    const mods = keyMods (e);
    if (down && code === 0x76 /* v */ && (mods & 2) && ! (mods & 4)) {
      // Pegar: primero llega el texto (evento paste) y luego la tecla
      pendingPaste = { code, text, mods };
      setTimeout (() => { if (pendingPaste) { const p = pendingPaste; pendingPaste = null; J ('_juce_wasmKey', 0, p.code, p.text, 1, p.mods); } }, 80);
      return;
    }
    const used = J ('_juce_wasmKey', 0, code, down ? text : 0, down ? 1 : 0, mods);
    const browserKeys = (mods & 2) && /^[sopnfghlrz]$/i.test (e.key);
    if (used || browserKeys || code === 0x20000 + 9 || /^F[0-9]+$/.test (e.key) && e.key !== 'F5' && e.key !== 'F12')
      e.preventDefault();
    if (down && code !== 0 && ! modifierKeys.has (e.key)) consumeSticky();
  }
  window.addEventListener ('keydown', (e) => onKey (e, true), true);
  window.addEventListener ('keyup', (e) => onKey (e, false), true);
  window.addEventListener ('paste', (e) => {
    if (e.target && e.target.closest && e.target.closest ('.sin-juce')) return;
    const t = (e.clipboardData && e.clipboardData.getData ('text/plain')) || '';
    Module.ccall ('juce_wasmPaste', null, ['string'], [t]);
    if (pendingPaste) { const p = pendingPaste; pendingPaste = null; J ('_juce_wasmKey', 0, p.code, p.text, 1, p.mods); }
    e.preventDefault();
  });
  window.addEventListener ('blur', () => { if (Module._juce_wasmKey) J ('_juce_wasmKey', 0, 0, 0, 0, 0); });

  Module.juceCopy = function (text) {
    if (navigator.clipboard && navigator.clipboard.writeText) navigator.clipboard.writeText (text).catch (() => {});
  };

  // Texto del teclado del sistema (tabletas y móviles): cada carácter como una tecla
  let sink = null;
  function textSink () {
    if (sink) return sink;
    sink = document.createElement ('textarea');
    sink.id = 'entrada-texto';
    sink.setAttribute ('autocapitalize', 'off');
    sink.setAttribute ('autocomplete', 'off');
    sink.setAttribute ('autocorrect', 'off');
    sink.setAttribute ('spellcheck', 'false');
    document.body.appendChild (sink);
    sink.addEventListener ('focus', () => updateBar());
    sink.addEventListener ('blur', () => updateBar());
    sink.addEventListener ('input', (e) => {
      const s = sink.value;
      sink.value = '';
      if (e.inputType === 'deleteContentBackward') { tapKey (0x20000 + 8, 0); return; }
      for (const ch of s) {
        if (ch === '\n') { tapKey (0x20000 + 13, 0); continue; }
        tapKey (ch.toLowerCase().codePointAt (0), ch.codePointAt (0));
      }
    });
    sink.addEventListener ('keydown', (e) => {
      if (e.key === 'Backspace' && sink.value === '') { tapKey (0x20000 + 8, 0); e.preventDefault(); e.stopPropagation(); }
    }, true);
    return sink;
  }
  function tapKey (code, text, extraMods) {
    const mods = keyMods ({}) | (extraMods || 0);
    J ('_juce_wasmKey', 0, code, text, 1, mods);
    J ('_juce_wasmKey', 0, code, 0, 0, mods);
    consumeSticky();
  }

  //============================================================================
  // Barra táctil
  function updateBar () {
    const bar = document.getElementById ('barra-tactil');
    if (! bar) return;
    for (const b of bar.querySelectorAll ('[data-mod]')) {
      const s = sticky[b.dataset.mod];
      b.classList.toggle ('on', s === 1);
      b.classList.toggle ('fijo', s === 2);
    }
    bar.querySelector ('[data-accion="rueda"]').classList.toggle ('fijo', touch.wheelMode);
    bar.querySelector ('[data-accion="derecho"]').classList.toggle ('on', touch.rightClickNext);
    const kb = bar.querySelector ('[data-accion="teclado"]');
    if (kb) kb.classList.toggle ('on', !! sink && document.activeElement === sink);
  }

  function setupBar () {
    const bar = document.getElementById ('barra-tactil');
    if (! bar) return;
    bar.addEventListener ('pointerdown', (e) => e.preventDefault());
    for (const b of bar.querySelectorAll ('[data-mod]')) {
      let lastTap = 0;
      // pointerup y no click: el navegador no genera click para un segundo dedo (el primero puede
      // estar arrastrando una nota), y entonces Alt/Mayús/Ctrl no respondían
      b.addEventListener ('pointerup', () => {
        const k = b.dataset.mod, now = Date.now();
        // Un toque: para el siguiente gesto (o el que está en marcha). Dos toques: fija. Otro toque: suelta.
        if (sticky[k] === 1 && now - lastTap < 400) sticky[k] = 2;
        else sticky[k] = sticky[k] ? 0 : 1;
        lastTap = now;
        updateBar();
        touch.modsChanged();
      });
    }
    const act = {
      rueda: () => { touch.wheelMode = ! touch.wheelMode; },
      derecho: () => { touch.rightClickNext = ! touch.rightClickNext; },
      // El mismo botón abre y cierra el teclado del sistema
      teclado: () => {
        const t = textSink();
        if (document.activeElement === t) { t.blur(); return; }
        t.style.left = '50%'; t.style.top = '40%'; t.focus ({ preventScroll: true });
      },
      piano: () => piano.toggle(),
      pantalla: () => Module.juceToggleFullscreen(),
      esc: () => tapKey (0x20000 + 27, 0),
      supr: () => tapKey (0x20000 + 46, 0),
      intro: () => tapKey (0x20000 + 13, 0),
      deshacer: () => tapKey (0x7a, 0, 2),
      rehacer: () => tapKey (0x79, 0, 2),
      izq: () => tapKey (0x20000 + 37, 0),
      der: () => tapKey (0x20000 + 39, 0),
      arr: () => tapKey (0x20000 + 38, 0),
      abj: () => tapKey (0x20000 + 40, 0)
    };
    for (const b of bar.querySelectorAll ('[data-accion]'))
      b.addEventListener ('pointerup', () => { ensureAudio(); act[b.dataset.accion](); updateBar(); });
  }

  //============================================================================
  // Piano en pantalla: un teclado MIDI más («Teclado en pantalla»)
  const piano = {
    listeners: new Set(),
    el: null,
    octave: 4,
    toggle () {
      if (! this.el) this.build();
      const show = ! this.el.classList.contains ('visible');
      this.el.classList.toggle ('visible', show);
      screenChanged();
    },
    send (bytes) {
      for (const h of this.listeners)
        Module.ccall ('juce_wasmMidiIn', null, ['number', 'array', 'number', 'number'], [h, bytes, bytes.length, performance.now()]);
    },
    build () {
      const el = document.createElement ('div');
      el.id = 'piano';
      el.className = 'sin-juce';
      const keys = document.createElement ('div');
      keys.className = 'teclas';
      const ctrl = document.createElement ('div');
      ctrl.className = 'octava';
      const down = document.createElement ('button'), up = document.createElement ('button'), lab = document.createElement ('span');
      down.textContent = '−'; up.textContent = '+';
      ctrl.append (down, lab, up);
      el.append (ctrl, keys);
      document.body.appendChild (el);
      this.el = el;
      const render = () => {
        keys.innerHTML = '';
        lab.textContent = 'Oct. ' + this.octave;
        const base = 12 * (this.octave + 1);
        const black = [1, 3, 6, 8, 10];
        let wi = 0;
        for (let n = 0; n < 25; ++n) {
          const note = base + n, isBlack = black.includes (n % 12);
          const k = document.createElement ('div');
          k.className = isBlack ? 'negra' : 'blanca';
          if (! isBlack) { k.style.left = (wi * 100 / 15) + '%'; ++wi; }
          else k.style.left = ((wi - 0.3) * 100 / 15) + '%';
          k.dataset.note = note;
          keys.appendChild (k);
        }
      };
      render();
      down.onclick = () => { this.octave = Math.max (0, this.octave - 1); render(); };
      up.onclick = () => { this.octave = Math.min (8, this.octave + 1); render(); };
      const held = new Map();
      keys.addEventListener ('pointerdown', (e) => {
        const k = e.target.closest ('[data-note]');
        if (! k) return;
        ensureAudio();
        keys.setPointerCapture (e.pointerId);
        const note = +k.dataset.note;
        const vel = Math.max (30, Math.min (127, Math.round (40 + 87 * ((e.pressure && e.pressure !== 0.5) ? e.pressure : 0.6))));
        held.set (e.pointerId, { note, k });
        k.classList.add ('pulsada');
        this.send ([0x90, note, vel]);
        e.preventDefault();
      });
      const release = (e) => {
        const h = held.get (e.pointerId);
        if (! h) return;
        held.delete (e.pointerId);
        h.k.classList.remove ('pulsada');
        this.send ([0x80, h.note, 64]);
      };
      keys.addEventListener ('pointerup', release);
      keys.addEventListener ('pointercancel', release);
    }
  };

  //============================================================================
  // MIDI
  let midiAccess = null;
  const midiListeners = new Map();   // id -> Set(handle)
  const midiRefused = new Set();     // las que no se han dejado abrir (en Windows, las tiene otro programa)
  let midiResting = false;           // la pestaña no se ve: se sueltan, para que las pueda usar otro programa
  Module.juceMidiDevices = function (inputs) {
    const list = [];
    if (inputs) list.push ({ id: 'pantalla', name: 'Teclado en pantalla' });
    if (midiAccess) for (const p of (inputs ? midiAccess.inputs : midiAccess.outputs).values()) list.push ({ id: p.id, name: p.name });
    return list;
  };
  Module.juceMidiListen = function (id, handle, on) {
    if (id === 'pantalla') { on ? piano.listeners.add (handle) : piano.listeners.delete (handle); return; }
    if (! midiListeners.has (id)) midiListeners.set (id, new Set());
    const set = midiListeners.get (id);
    on ? set.add (handle) : set.delete (handle);
    hookInputs();
  };
  function hookInputs () {
    if (! midiAccess) return;
    for (const input of midiAccess.inputs.values()) {
      const set = midiListeners.get (input.id);
      input.onmidimessage = ! midiResting && set && set.size ? (m) => {
        for (const h of set) Module.ccall ('juce_wasmMidiIn', null, ['number', 'array', 'number', 'number'], [h, m.data, m.data.length, m.timeStamp]);
      } : null;
      // Se abre a propósito: con solo escuchar también se abre, pero si no se puede no lo dice nadie
      if (midiResting || ! set || ! set.size) midiRefused.delete (input.id);
      else if (input.connection !== 'open')
        input.open().then (() => midiRefused.delete (input.id), () => midiRefused.add (input.id));
    }
  }
  Module.juceMidiIsRefused = (id) => midiRefused.has (id);
  Module.juceMidiAnyRefused = () => ! midiResting && midiRefused.size > 0;
  Module.juceMidiRetry = hookInputs;
  Module.juceMidiRest = function (rest) {
    rest = rest && /Windows/.test (navigator.userAgent); // (en los demás sistemas se comparten)
    if (rest === midiResting || ! midiAccess) return;
    midiResting = rest;
    if (! rest) { hookInputs(); return; }
    for (const input of midiAccess.inputs.values()) { input.onmidimessage = null; input.close().catch (() => {}); }
    for (const out of midiAccess.outputs.values()) if (out.connection === 'open') out.close().catch (() => {});
  };
  Module.juceMidiSend = function (id, bytes) {
    if (! midiAccess) return;
    const out = midiAccess.outputs.get (id);
    if (out) try { out.send (bytes); } catch (e) {}
  };
  Module.juceMidiStart = function () {
    if (! navigator.requestMIDIAccess) return;
    navigator.requestMIDIAccess ({ sysex: false }).then ((access) => {
      midiAccess = access;
      access.onstatechange = () => { hookInputs(); if (Module._juce_wasmMidiDevicesChanged) J ('_juce_wasmMidiDevicesChanged'); };
      hookInputs();
      if (Module._juce_wasmMidiDevicesChanged) J ('_juce_wasmMidiDevicesChanged');
    }).catch (() => {});
  };

  //============================================================================
  // Audio
  let audioCtx = null, audioNode = null, analyser = null;
  const workletCode = `
    class JuceRing extends AudioWorkletProcessor {
      constructor () {
        super ();
        this.port.onmessage = (e) => { Object.assign (this, e.data); this.views = null; };
      }
      process (inputs, outputs) {
        const out = outputs[0];
        if (! this.memory || ! out || ! out[0]) return true;
        const buf = this.memory.buffer;
        if (! this.views || this.views.buf !== buf) {
          this.views = { buf, ring: new Float32Array (buf, this.ring, this.frames * 2), ctrl: new Int32Array (buf, this.ctrl, 2) };
        }
        const { ring, ctrl } = this.views;
        const n = out[0].length;
        const written = Atomics.load (ctrl, 0), read = Atomics.load (ctrl, 1);
        if (written - read < n) { for (const ch of out) ch.fill (0); return true; }
        const mask = this.frames - 1, L = out[0], R = out[1] || out[0];
        for (let i = 0; i < n; ++i) {
          const p = ((read + i) & mask) * 2;
          L[i] = ring[p]; R[i] = ring[p + 1];
        }
        Atomics.store (ctrl, 1, read + n);
        return true;
      }
    }
    registerProcessor ('juce-ring', JuceRing);`;

  function context () {
    if (! audioCtx) {
      const AC = window.AudioContext || window.webkitAudioContext;
      audioCtx = new AC ({ latencyHint: 'interactive' });
    }
    return audioCtx;
  }
  Module.juceAudioSampleRate = () => context().sampleRate;
  Module.juceAudioLevel = () => {
    if (! analyser) return -1;
    const a = new Float32Array (analyser.fftSize);
    analyser.getFloatTimeDomainData (a);
    return Math.max (...a.map (Math.abs));
  };
  Module.juceAudioInfo = () => ({ state: audioCtx ? audioCtx.state : 'none', node: !! audioNode, rate: audioCtx ? audioCtx.sampleRate : 0 });
  Module.juceAudioStart = function (ringPtr, frames, ctrlPtr, memory) {
    const ctx = context();
    const url = URL.createObjectURL (new Blob ([workletCode], { type: 'application/javascript' }));
    ctx.audioWorklet.addModule (url).then (() => {
      if (audioNode) audioNode.disconnect();
      audioNode = new AudioWorkletNode (ctx, 'juce-ring', { numberOfInputs: 0, outputChannelCount: [2] });
      audioNode.port.postMessage ({ memory, ring: ringPtr, frames, ctrl: ctrlPtr });
      audioNode.connect (ctx.destination);
      analyser = ctx.createAnalyser();
      audioNode.connect (analyser);
    });
  };
  Module.juceAudioStop = function () {
    if (audioNode) { audioNode.disconnect(); audioNode = null; }
  };
  // Grabar del micrófono (editor de muestras): cada bloque se copia al búfer del programa y se le avisa
  let mic = null;
  Module.juceMicStart = function (bufPtr, capFrames, memory) {
    const ctx = context();
    if (mic) return ctx.sampleRate;
    if (! navigator.mediaDevices || ! navigator.mediaDevices.getUserMedia) return 0;
    mic = { stopped: false };
    const fail = (why) => {
      const p = Module.stringToNewUTF8 (why);
      J ('_juce_wasmAudioInError', p);
      J ('_free', p);
    };
    navigator.mediaDevices.getUserMedia ({ audio: { echoCancellation: false, noiseSuppression: false, autoGainControl: false } })
      .then ((stream) => {
        if (! mic || mic.stopped) { stream.getTracks().forEach ((t) => t.stop()); return; }
        ensureAudio();
        mic.stream = stream;
        mic.src = ctx.createMediaStreamSource (stream);
        mic.node = ctx.createScriptProcessor (2048, 2, 2);
        mic.node.onaudioprocess = (e) => {
          const ib = e.inputBuffer, n = Math.min (ib.length, capFrames), chs = Math.min (2, ib.numberOfChannels);
          const view = new Float32Array (memory.buffer, bufPtr, capFrames * 2);
          view.set (ib.getChannelData (0).subarray (0, n), 0);
          view.set (ib.getChannelData (chs > 1 ? 1 : 0).subarray (0, n), n);
          J ('_juce_wasmAudioIn', bufPtr, n, chs);
        };
        mic.src.connect (mic.node);
        mic.node.connect (ctx.destination); // no suena: la salida del nodo va en silencio
      })
      .catch ((err) => {
        mic = null;
        fail (err && err.name === 'NotAllowedError' ? 'El navegador no ha dado permiso para usar el micrófono.'
                                                    : 'No se pudo abrir el micrófono: ' + (err && err.message ? err.message : err));
      });
    return ctx.sampleRate;
  };
  Module.juceMicStop = function () {
    if (! mic) return;
    mic.stopped = true;
    if (mic.node) { mic.node.onaudioprocess = null; mic.node.disconnect(); }
    if (mic.src) mic.src.disconnect();
    if (mic.stream) mic.stream.getTracks().forEach ((t) => t.stop());
    mic = null;
  };
  function ensureAudio () {
    if (audioCtx && audioCtx.state !== 'running') audioCtx.resume().catch (() => {});
  }
  // En el móvil (Android, iPad), tocar la pantalla solo cuenta como gesto para el navegador al SOLTAR
  // el dedo: con solo pointerdown, el primer toque en Reproducir no encendía el sonido (se quedaba el
  // botón hundido sin avanzar) y había que tocar otra vez
  for (const ev of ['pointerdown', 'pointerup', 'touchend', 'click', 'keydown'])
    window.addEventListener (ev, ensureAudio, true);

  //============================================================================
  // Archivos
  const HOME = '/home/web_user';
  const exported = new Map();     // ruta -> { handle?, mtime }

  // Las obras abiertas de tu equipo, o guardadas otro día: al darle a Guardar se escriben en su sitio de aquí dentro, que
  // no se ve desde fuera; así que también se entregan. (Lo que hay ahora ya lo tienes: solo lo que se escriba después)
  function watchWork (p) {
    if (! /\.(session|sesion)$/i.test (p)) return;
    const own = p.replace (/\.sesion$/i, '.session'); // (las de antes se guardan con la extensión nueva)
    exported.set (own, { mtime: mtimeOf (own), since: Date.now(), strict: true });
  }
  function watchWorks() {
    for (const dir of ['/Abiertos', '/Guardados'])
      try { for (const n of Module.FS.readdir (HOME + dir)) if (! exported.has (HOME + dir + '/' + n)) watchWork (HOME + dir + '/' + n); } catch (e) {}
  }

  function filterToAccept (filters) {
    const exts = (filters || '').split (/[;, ]+/).map ((f) => f.trim()).filter ((f) => f.startsWith ('*.')).map ((f) => f.slice (1));
    return exts.includes ('.*') ? '' : exts.join (',');
  }

  function uniquePath (dir, name) {
    const FS = Module.FS;
    try { FS.mkdirTree (dir); } catch (e) {}
    return dir + '/' + name.replace (/[\/\\]/g, '_');
  }

  // En iPad, iPhone y Android
  const mobilePicker = () => /iPad|iPhone|iPod|Android/i.test (navigator.userAgent || '')
                             || (navigator.platform === 'MacIntel' && navigator.maxTouchPoints > 1);

  /** Abre el selector de archivos, o dice que no puede (false). En Safari, click() solo lo abre dentro del propio toque:
      desde un menú, o después de contestar una pregunta, no hace nada y no avisa, aunque userActivation diga que sí.
      showPicker() sirve mientras dure el gesto (unos segundos) y, si ha pasado, falla de forma que se ve. */
  function openPicker (input) {
    if (input.showPicker) {
      try { input.showPicker(); return true; } catch (e) { return false; }
    }
    const now = window.event && /^(pointerup|mouseup|touchend|click|keydown)$/.test (window.event.type);
    if (! now) return false;
    input.click();
    return true;
  }

  function withActivation (label, action) {
    // Los selectores de archivos necesitan un gesto reciente del usuario; si no lo hay, un botón.
    if (! navigator.userActivation || navigator.userActivation.isActive) { action(); return; }
    askTouch (label, action);
  }

  /** Un botón: el toque que hace falta. action (true): cancelado. */
  function askTouch (label, action) {
    const ov = document.createElement ('div');
    ov.className = 'aviso sin-juce';
    const box = document.createElement ('div');
    const go = document.createElement ('button');
    go.textContent = label;
    const no = document.createElement ('button');
    no.textContent = 'Cancelar';
    box.append (go, no);
    ov.appendChild (box);
    document.body.appendChild (ov);
    go.onclick = () => { ov.remove(); action(); };
    no.onclick = () => { ov.remove(); action (true); };
  }

  Module.juceChooseFile = function (handle, isSave, multiple, filters, title, name) {
    console.log ('juceChooseFile', handle, isSave, filters, navigator.userActivation && navigator.userActivation.isActive);
    const done = (paths) => Module.ccall ('juce_wasmFileChosen', null, ['number', 'string'], [handle, paths.join ('\n')]);
    if (! isSave) {
      const input = document.createElement ('input');
      input.type = 'file';
      input.multiple = !! multiple;
      // En iPad, iPhone y Android el selector deja en gris (sin poder elegirse) los archivos de extensiones
      // que el sistema no conoce (.session, .lectura, .sf2...): ahí no se filtra, y se puede elegir cualquiera
      const accept = mobilePicker() ? '' : filterToAccept (filters);
      if (accept) input.accept = accept;
      input.className = 'selector sin-juce'; // (en la página, sin verse: suelto, Safari puede olvidarlo antes de que se elija)
      document.body.appendChild (input);
      let finished = false;
      const finish = (paths) => { if (finished) return; finished = true; input.remove(); done (paths); };
      input.addEventListener ('change', async () => {
        const paths = [];
        for (const f of input.files) {
          const p = uniquePath (HOME + '/Abiertos', f.name);
          Module.FS.writeFile (p, new Uint8Array (await f.arrayBuffer()));
          watchWork (p);
          paths.push (p);
        }
        finish (paths);
      });
      input.addEventListener ('cancel', () => finish ([]));
      const ask = () => askTouch ('Elegir archivo…', (cancel) => { if (cancel) finish ([]); else if (! openPicker (input)) ask(); });
      // Lo recién guardado («Guardar», antes de abrir otra) se entrega primero. En el iPad la descarga pregunta con su
      // propia ventana, que no puede salir a la vez que el selector: ahí, un botón para seguir
      if (owesDelivery())
        deliverNow().then ((downloaded) => { if ((downloaded && mobilePicker()) || ! openPicker (input)) ask(); });
      else if (! openPicker (input))
        ask();
      return;
    }

    const ext = (filterToAccept (filters).split (',')[0]) || '';
    let suggested = name || ('partitura' + ext);
    if (ext && ! /\.[a-z0-9]+$/i.test (suggested)) suggested += ext;
    if (window.showSaveFilePicker) {
      withActivation ('Elegir dónde guardar…', async (cancel) => {
        if (cancel) { done ([]); return; }
        try {
          const opts = { suggestedName: suggested };
          if (ext) opts.types = [{ description: title || 'Archivo', accept: { 'application/octet-stream': filterToAccept (filters).split (',') } }];
          const fh = await window.showSaveFilePicker (opts);
          const p = uniquePath (HOME + '/Guardados', fh.name);
          exported.set (p, { handle: fh, mtime: mtimeOf (p), since: Date.now() });
          done ([p]);
        } catch (e) { done ([]); }
      });
      return;
    }
    const chosen = window.prompt ((title || 'Guardar como') + ' (se descargará):', suggested);
    if (! chosen) { done ([]); return; }
    const p = uniquePath (HOME + '/Guardados', chosen);
    exported.set (p, { mtime: mtimeOf (p), since: Date.now() });
    done ([p]);
  };

  function mtimeOf (p) {
    try { return Module.FS.stat (p).mtime.getTime(); } catch (e) { return -1; }
  }

  let downloads = 0;
  function download (p) {
    ++downloads;
    const data = Module.FS.readFile (p);
    const a = document.createElement ('a');
    a.href = URL.createObjectURL (new Blob ([data]));
    a.download = p.split ('/').pop();
    document.body.appendChild (a);
    a.click();
    setTimeout (() => { URL.revokeObjectURL (a.href); a.remove(); }, 2000);
  }
  Module.juceDownload = download;

  // Transcripción de piano (Transkun en ONNX, con onnxruntime-web). La llama src/transcribe/
  // OnnxBackendWeb.cpp desde su hilo: aquí se hace el trabajo y se avisa escribiendo en 'call'
  // (memoria compartida): [0] = hecho, [1] = bien, [2..3] = salidas, [4..5] = sus tamaños.
  const transkunMem = () => Module.wasmMemory.buffer;
  const transkunFinish = (callPtr, ok) => {
    const i32 = new Int32Array (transkunMem());
    i32[(callPtr >> 2) + 1] = ok ? 1 : 0;
    Atomics.store (i32, callPtr >> 2, 1);
  };
  Module.transkunOpen = async function (callPtr, dir, base) {
    try {
      if (! globalThis.ort) {
        await new Promise ((res, rej) => {
          const s = document.createElement ('script');
          s.src = base + 'ort.wasm.min.js';
          s.onload = res;
          s.onerror = () => rej (new Error ('no se pudo cargar onnxruntime-web'));
          document.head.appendChild (s);
        });
        ort.env.wasm.wasmPaths = new URL (base, location.href).href;
        // En un worker aparte: si no, el cálculo ocupa el hilo de la página y la aplicación se
        // queda congelada (sin dibujar ni abrir diálogos) varios segundos seguidos.
        ort.env.wasm.proxy = true;
        ort.env.wasm.numThreads = self.crossOriginIsolated ? Math.max (1, Math.min (4, (navigator.hardwareConcurrency || 2) - 1)) : 1;
      }
      const names = ['transkun-backbone.onnx', 'transkun-pairs.onnx', 'transkun-heads.onnx'];
      const sessions = [];
      for (const n of names) {
        const bytes = Module.FS.readFile (dir + '/' + n);
        sessions.push (await ort.InferenceSession.create (bytes, { executionProviders: ['wasm'], graphOptimizationLevel: 'all' }));
      }
      Module.transkunSessions = sessions;
      transkunFinish (callPtr, true);
    } catch (e) {
      Module.transkunError = String (e && e.message || e);
      console.error ('transkun', e);
      transkunFinish (callPtr, false);
    }
  };
  Module.transkunRun = async function (callPtr, model, inPtr, count, dims) {
    const inName = ['features', 'ctx', 'attr'][model];
    const outNames = [['ctx'], ['S'], ['vel', 'of']][model];
    let ok = false;
    try {
      const data = new Float32Array (transkunMem(), inPtr, count).slice();
      const feeds = {};
      feeds[inName] = new ort.Tensor ('float32', data, dims);
      const res = await Module.transkunSessions[model].run (feeds);
      for (let i = 0; i < outNames.length; ++i) {
        const t = res[outNames[i]];
        const n = t.data.length;
        const p = Module._malloc (n * 4);
        if (! p) throw new Error ('sin memoria para el resultado');
        new Float32Array (transkunMem(), p, n).set (t.data);
        const i32 = new Int32Array (transkunMem());
        i32[(callPtr >> 2) + 2 + i] = p;
        i32[(callPtr >> 2) + 4 + i] = n;
        if (t.dispose) t.dispose();
      }
      ok = true;
    } catch (e) {
      Module.transkunError = String (e && e.message || e);
      console.error ('transkun', e);
    }
    transkunFinish (callPtr, ok);
  };
  Module.transkunClose = function () {
    const s = Module.transkunSessions;
    if (s) s.forEach (x => x.release && x.release());
    Module.transkunSessions = null;
  };
  // MQTT por WebSocket (usuarios conectados en directo): los bytes van y vienen tal cual
  Module.mqttSockets = {};
  Module.mqttOpen = function (id, url) {
    let ws;
    try { ws = new WebSocket (url, ['mqtt']); } catch (e) {
      setTimeout (() => Module.ccall ('scoresession_mqttClosed', null, ['number'], [id]), 0);
      return;
    }
    ws.binaryType = 'arraybuffer';
    Module.mqttSockets[id] = ws;
    ws.onopen = () => Module.ccall ('scoresession_mqttOpen', null, ['number'], [id]);
    ws.onmessage = (ev) => {
      const data = new Uint8Array (ev.data);
      const p = Module._malloc (data.length || 1);
      new Uint8Array (Module.wasmMemory.buffer, p, data.length).set (data);
      Module.ccall ('scoresession_mqttData', null, ['number', 'number', 'number'], [id, p, data.length]);
      Module._free (p);
    };
    ws.onclose = () => {
      if (Module.mqttSockets[id] === ws) {
        delete Module.mqttSockets[id];
        Module.ccall ('scoresession_mqttClosed', null, ['number'], [id]);
      }
    };
  };
  Module.mqttSend = function (id, ptr, len) {
    const ws = Module.mqttSockets[id];
    if (ws && ws.readyState === 1) ws.send (new Uint8Array (Module.wasmMemory.buffer, ptr, len).slice());
  };
  Module.mqttClose = function (id) {
    const ws = Module.mqttSockets[id];
    if (ws) { delete Module.mqttSockets[id]; try { ws.close(); } catch (e) {} }
  };
  // Peticiones HTTP generales (biblioteca compartida en GitHub): el cuerpo y la respuesta, en archivos de memoria
  Module.juceHttp = async function (id, method, url, headersJson, bodyPath, respPath) {
    let status = 0;
    try {
      const init = { method: method, headers: JSON.parse (headersJson || '{}'), cache: 'no-store' };
      if (bodyPath) init.body = new Blob ([Module.FS.readFile (bodyPath)]); // (como Blob: el navegador no lo copia parando la página)
      const res = await fetch (url, init);
      status = res.status;
      const data = new Uint8Array (await res.arrayBuffer());
      const dir = respPath.substring (0, respPath.lastIndexOf ('/'));
      try { Module.FS.mkdirTree (dir); } catch (e) {}
      Module.FS.writeFile (respPath, data);
    } catch (e) {
      console.warn ('peticion', method, url, e);
    }
    Module.ccall ('scoresession_httpDone', null, ['number', 'number'], [id, status]);
  };
  // Lo mismo, diciendo cuánto se ha subido (para la barra al publicar): con XMLHttpRequest, que lo dice
  Module.juceHttpUp = function (id, method, url, headersJson, bodyPath, respPath) {
    const xhr = new XMLHttpRequest();
    const finish = (status) => {
      try {
        const data = xhr.response ? new Uint8Array (xhr.response) : new Uint8Array (0);
        const dir = respPath.substring (0, respPath.lastIndexOf ('/'));
        try { Module.FS.mkdirTree (dir); } catch (e) {}
        Module.FS.writeFile (respPath, data);
      } catch (e) {}
      Module.ccall ('scoresession_httpDone', null, ['number', 'number'], [id, status]);
    };
    try {
      xhr.open (method, url);
      xhr.responseType = 'arraybuffer';
      const h = JSON.parse (headersJson || '{}');
      for (const k in h) { try { xhr.setRequestHeader (k, h[k]); } catch (e) {} }
      let last = 0;
      xhr.upload.onprogress = (ev) => {
        const now = performance.now();
        if (now - last > 100 || ev.loaded === ev.total) {
          last = now;
          Module.ccall ('scoresession_httpProgress', null, ['number', 'number', 'number'], [id, ev.loaded, ev.lengthComputable ? ev.total : -1]);
        }
      };
      xhr.onload = () => finish (xhr.status);
      xhr.onerror = () => { console.warn ('peticion', method, url); finish (0); };
      xhr.send (bodyPath ? Module.FS.readFile (bodyPath) : null);
    } catch (e) {
      console.warn ('peticion', method, url, e);
      finish (0);
    }
  };
  // Una descarga que se entrega a trozos (Escuchar en Explorar: suena antes de acabar de bajar). Lo que
  // llega se va añadiendo a un archivo en memoria, y se avisa de hasta dónde hay.
  Module.juceStreams = {};
  Module.juceHttpStream = async function (id, url, headersJson, path) {
    const ctrl = new AbortController();
    Module.juceStreams[id] = ctrl;
    let status = 0, got = 0, sent = 0, last = 0, total = -1;
    const tell = () => {
      if (got > sent) { sent = got; last = performance.now(); Module.ccall ('scoresession_streamData', null, ['number', 'number', 'number'], [id, got, total]); }
    };
    try {
      const res = await fetch (url, { headers: JSON.parse (headersJson || '{}'), cache: 'no-store', signal: ctrl.signal });
      status = res.status;
      total = +res.headers.get ('Content-Length') || -1;
      const dir = path.substring (0, path.lastIndexOf ('/'));
      try { Module.FS.mkdirTree (dir); } catch (e) {}
      const out = Module.FS.open (path, 'w');
      try {
        if (res.body) {
          const reader = res.body.getReader();
          for (;;) {
            const { done, value } = await reader.read();
            if (done) break;
            Module.FS.write (out, value, 0, value.length, got);
            got += value.length;
            if (got - sent > 131072 || performance.now() - last > 60) tell();
          }
        }
      } finally { Module.FS.close (out); }
      tell();
    } catch (e) {
      if (! (e && e.name === 'AbortError')) console.warn ('descarga', url, e);
      if (! got) status = 0;
    }
    delete Module.juceStreams[id];
    Module.ccall ('scoresession_streamEnd', null, ['number', 'number'], [id, status]);
  };
  Module.juceHttpStreamCancel = function (id) {
    const c = Module.juceStreams[id];
    if (c) c.abort();
  };
  Module.juceFetchToFile = async function (url, path, id) {
    const report = (f) => Module.ccall ('scoresession_fetchProgress', null, ['number', 'number'], [id, f]);
    try {
      const res = await fetch (url);
      if (! res.ok) throw new Error ('HTTP ' + res.status);
      const total = +res.headers.get ('Content-Length') || 0;
      const reader = res.body.getReader();
      const parts = [];
      let got = 0, last = 0;
      for (;;) {
        const { done, value } = await reader.read();
        if (done) break;
        parts.push (value);
        got += value.length;
        if (total && performance.now() - last > 100) { last = performance.now(); report (Math.min (0.99, got / total)); }
      }
      const all = new Uint8Array (got);
      let at = 0;
      for (const p of parts) { all.set (p, at); at += p.length; }
      const dir = path.substring (0, path.lastIndexOf ('/'));
      try { Module.FS.mkdirTree (dir); } catch (e) {}
      Module.FS.writeFile (path, all);
      persist();
      report (1);
      Module.ccall ('scoresession_fetchDone', null, ['number', 'number'], [id, 1]);
    } catch (e) {
      console.warn ('descarga', url, e);
      Module.ccall ('scoresession_fetchDone', null, ['number', 'number'], [id, 0]);
    }
  };
  // Un archivo grande (el SF2, 32 MB): de la caché del navegador o, la primera vez, de la página; y a la memoria del
  // programa. En su disco no: se lee entero al arrancar, y arrancaba más despacio
  Module.juceFetchCached = async function (url, oldPath, id) {
    const answer = (ptr, size) => Module.ccall ('scoresession_fetchData', null, ['number', 'number', 'number'], [id, ptr, size]);
    try {
      const full = new URL (url, location.href).href;
      let cache = null, blob = null;
      try { cache = await caches.open ('msrs-sonidos'); } catch (e) {} // (sin caché, se baja cada vez)
      const riff = async (b) => b.size > 12 && await b.slice (0, 4).text() === 'RIFF';
      const hit = cache && await cache.match (full);
      if (hit) blob = await hit.blob();
      if (oldPath && Module.FS.analyzePath (oldPath).exists) {
        if (! blob) {
          blob = new Blob ([Module.FS.readFile (oldPath)]);
          if (cache && await riff (blob)) try { await cache.put (full, new Response (blob)); } catch (e) {}
        }
        if (cache && await cache.match (full)) Module.FS.unlink (oldPath); // (ya está en la caché)
      }
      if (! blob || ! await riff (blob)) {
        const res = await fetch (full, { priority: 'low' });
        if (! res.ok) throw new Error ('HTTP ' + res.status);
        const total = +res.headers.get ('Content-Length') || 32e6;
        const reader = res.body.getReader();
        const parts = [];
        let got = 0, last = 0;
        for (;;) {
          const { done, value } = await reader.read();
          if (done) break;
          parts.push (value);
          got += value.length;
          if (performance.now() - last > 500) {
            last = performance.now();
            Module.ccall ('scoresession_fetchProgress', null, ['number', 'number'], [id, Math.min (0.99, got / total)]);
          }
        }
        blob = new Blob (parts);
        if (! await riff (blob)) throw new Error ('no es un SF2');
        if (cache) try {
          await cache.put (full, new Response (blob));
          for (const k of await cache.keys()) if (k.url !== full) await cache.delete (k); // (el de serie de antes)
        } catch (e) { console.warn ('caché', e); }
      }
      const data = new Uint8Array (await blob.arrayBuffer());
      const ptr = Module._malloc (data.length);
      if (! ptr) throw new Error ('sin memoria');
      new Uint8Array (Module.wasmMemory.buffer, ptr, data.length).set (data);
      answer (ptr, data.length);
    } catch (e) {
      console.warn ('descarga', url, e);
      answer (0, 0);
    }
  };
  // Un enlace, en otra pestaña. Safari no la deja abrir fuera del propio toque (desde un menú, por ejemplo): ahí, un botón
  Module.juceOpenLink = function (url) {
    if (/^mailto:/i.test (url)) { location.href = url; return; }
    const open = () => {
      const w = window.open (url, '_blank');
      if (w) try { w.opener = null; } catch (e) {}
      return !! w;
    };
    if (! open()) askTouch ('Abrir ' + url.replace (/^https?:\/\//i, '').split ('/')[0], (cancel) => { if (! cancel) open(); });
  };
  Module.juceOpenFile = function (p) {
    if (/\.pdf$/i.test (p)) {
      const url = URL.createObjectURL (new Blob ([Module.FS.readFile (p)], { type: 'application/pdf' }));
      const w = window.open (url, '_blank');
      if (w) return;
    }
    download (p);
  };

  // Cuando la aplicación termina de escribir un archivo guardado, se entrega
  // El programa puede guardar con otra extensión que la del nombre elegido (se escribe "Forest" y
  // guarda "Forest.json"): entonces se toma ese, el del mismo nombre escrito después de elegirlo.
  function writtenPath (p, info) {
    if (info.alias) return info.alias;
    if (mtimeOf (p) >= 0) return p;
    if (info.strict) return null; // (su nombre se sabe: no hay que adivinar otro)
    const slash = p.lastIndexOf ('/'), dir = p.slice (0, slash), name = p.slice (slash + 1);
    const stem = (n) => n.replace (/\.[^.]*$/, '').toLowerCase();
    let best = null, bestTime = info.since;
    try {
      for (const n of Module.FS.readdir (dir)) {
        if (n === name || n[0] === '.' || stem (n) !== stem (name)) continue;
        const q = dir + '/' + n;
        if (exported.has (q)) continue;
        const m = mtimeOf (q);
        if (m >= bestTime) { best = q; bestTime = m; }
      }
    } catch (e) {}
    if (best) info.alias = best;
    return best;
  }

  // Una entrega cada vez: si la página va cargada (p. ej. haciendo un PDF grande), dos pasadas podían
  // escribir a la vez en el mismo archivo y quedar uno a medias (un PDF que no se abre).
  let delivering = null;
  function deliverOnce() {
    if (! delivering) delivering = deliverSaved().finally (() => { delivering = null; });
    return delivering;
  }
  setInterval (() => { deliverOnce().catch ((e) => console.warn ('entrega', e)); }, 700);
  /** ¿Hay algo guardado que aún no se ha entregado? */
  function owesDelivery() {
    if (delivering) return true;
    for (const [p, info] of exported) {
      const src = writtenPath (p, info);
      if (src && mtimeOf (src) >= 0 && mtimeOf (src) !== info.mtime) return true;
    }
    return false;
  }
  /** Lo entrega ya; true si ha hecho falta una descarga. */
  async function deliverNow() {
    const before = downloads;
    try { if (delivering) await delivering; await deliverOnce(); } catch (e) { console.warn ('entrega', e); }
    return downloads !== before;
  }
  async function deliverSaved() {
    for (const [p, info] of exported) {
      const src = writtenPath (p, info);
      if (! src) continue;
      const m = mtimeOf (src);
      if (m < 0 || m === info.mtime) continue;
      const size1 = Module.FS.stat (src).size;
      await new Promise ((r) => setTimeout (r, 150));
      if (mtimeOf (src) !== m || Module.FS.stat (src).size !== size1) continue;   // todavía escribiendo
      info.mtime = m;
      if (info.handle) {
        try { const wr = await info.handle.createWritable(); await wr.write (Module.FS.readFile (src)); await wr.close(); }
        catch (e) { download (src); }
      } else download (src);
    }
  }

  // Arrastrar archivos a la ventana
  window.addEventListener ('dragover', (e) => { e.preventDefault(); });
  window.addEventListener ('drop', async (e) => {
    e.preventDefault();
    const files = [...(e.dataTransfer ? e.dataTransfer.files : [])];
    if (! files.length) return;
    const el = document.elementFromPoint (e.clientX, e.clientY);
    const canvas = el && el.closest ('.jwin') ? el.closest ('.jwin').querySelector ('canvas') : null;
    const w = canvas ? wins.get (+canvas.dataset.id) : [...wins.values()][0];
    if (! w) return;
    const paths = [];
    for (const f of files) {
      const p = uniquePath (HOME + '/Abiertos', f.name);
      Module.FS.writeFile (p, new Uint8Array (await f.arrayBuffer()));
      watchWork (p);
      paths.push (p);
    }
    const [x, y] = local (w, e);
    Module.ccall ('juce_wasmDrop', null, ['number', 'number', 'number', 'string', 'number'], [w.id, x, y, paths.join ('\n'), 0]);
    Module.ccall ('juce_wasmDrop', null, ['number', 'number', 'number', 'string', 'number'], [w.id, x, y, paths.join ('\n'), 2]);
  });

  //============================================================================
  // Arranque: sistema de archivos guardado en el navegador
  //
  // Lo guardado (tus ajustes con tu cuenta, temas, obras...) vive en memoria mientras la aplicación está
  // abierta y se copia al almacén del navegador cada poco. Esa copia deja el almacén IGUAL que la memoria:
  // lo que no esté en memoria se borra del almacén. Así que solo se copia si al arrancar se pudo leer lo
  // guardado, y solo desde una pestaña a la vez. Si no, una memoria vacía (porque iOS, a veces, no deja
  // leer el almacén justo después de recargar) o la de otra pestaña borraría lo guardado sin preguntar.
  //
  // Abierta por un enlace a una obra (?obra=...): una sesión aparte, de solo mirar y escuchar. No se
  // guarda nada en el almacén del navegador, que es de la sesión de siempre (y quizá de otra pestaña
  // abierta): ni la marca de «sesión abierta», ni guardados automáticos, ni opciones. Lo que se guarde
  // a mano va a tu equipo (descarga o el archivo que elijas), igual que siempre.
  const linkSession = /[?&](obra|file)=/.test (location.search);
  let storageRead = false;   // al arrancar se leyó lo guardado
  // La cuenta, además, aparte (localStorage) y en el acto: el almacén se escribe por paquetes, y si la pestaña se
  // cierra a medias, si la sesión es de un enlace (no guarda) o si el almacén falla, la cuenta no se pierde.
  // «-»: se desconectó a propósito. Y cómo acabó la sesión anterior, para decir por qué faltaba
  const kept = (key) => { try { return localStorage.getItem (key); } catch (e) { return null; } };
  const keep = (key, value) => { try { localStorage.setItem (key, value); } catch (e) {} };
  let lastSession = {}, emptyStore = false;
  try { lastSession = JSON.parse (kept ('msrs-ultima')) || {}; } catch (e) {}
  keep ('msrs-ultima', JSON.stringify ({ enlace: linkSession, abierta: true }));
  Module.msrsCuentaLee = () => kept ('msrs-cuenta') || '';
  Module.msrsCuentaGuarda = (token) => keep ('msrs-cuenta', token || '-');
  Module.msrsCuentaMotivo = () =>
      emptyStore ? 'el navegador devolvió vacío lo guardado'
    : lastSession.enlace ? 'se conectó en una página abierta con un enlace a una obra, que no guarda nada más'
    : lastSession.otra ? 'esa pestaña no guardaba: había otra abierta'
    : lastSession.fallo ? 'el navegador no dejaba guardar'
    : lastSession.medias ? 'la pestaña se cerró mientras se guardaba'
    : lastSession.abierta ? 'el navegador cerró la pestaña de golpe'
    : 'sin causa conocida';
  // Qué pestaña guarda: la que tiene el «candado» del almacén (se suelta solo al cerrarla). Sin candados
  // en el navegador, guarda siempre (como antes)
  const canLock = !! (navigator.locks && navigator.locks.request);
  let saving = ! canLock;
  let releaseLock = null;
  const tabs = typeof BroadcastChannel !== 'undefined' ? new BroadcastChannel ('msrs-almacen') : null;

  // Una pregunta (por encima de todo, también de la pantalla de carga)
  function storageQuestion (text, buttons) {
    const ov = document.createElement ('div');
    ov.className = 'aviso aviso-almacen sin-juce';
    const box = document.createElement ('div');
    box.style.flexDirection = 'column';
    box.style.maxWidth = '460px';
    const p = document.createElement ('p');
    p.textContent = text;
    p.style.margin = '0 0 10px';
    const row = document.createElement ('div');
    row.className = 'botones';
    for (const [label, act] of buttons) {
      const b = document.createElement ('button');
      b.textContent = label;
      b.onclick = () => act (ov);
      row.appendChild (b);
    }
    box.append (p, row);
    ov.appendChild (box);
    document.body.appendChild (ov);
    return ov;
  }
  // Mientras esta pestaña no guarda: una tira arriba que lo dice
  function notSavingBanner (text, offerTakeOver) {
    let d = document.getElementById ('aviso-guardado');
    if (! d) {
      d = document.createElement ('div');
      d.id = 'aviso-guardado';
      d.className = 'sin-juce';
      document.body.appendChild (d);
    }
    d.textContent = text + ' ';
    if (offerTakeOver) {
      const b = document.createElement ('button');
      b.textContent = 'Guardar aquí';
      b.title = 'La otra pestaña deja de guardar y esta se recarga con tus últimos cambios';
      b.onclick = () => { b.disabled = true; takeOver(); };
      d.appendChild (b);
    }
  }
  // Ser la pestaña que guarda: la otra guarda lo último y suelta el candado; esta se recarga con eso
  function takeOver () {
    if (tabs) tabs.postMessage ({ tipo: 'suelta' });
    navigator.locks.request ('msrs-almacen', () => { location.reload(); return new Promise (() => {}); });
  }
  if (canLock && ! linkSession) {
    // Al recargar, la página de antes puede tardar un poco en soltarlo: se prueba varias veces antes de creer
    // que hay otra pestaña (preguntaba por otra habiendo solo una)
    const take = (triesLeft) => navigator.locks.request ('msrs-almacen', { ifAvailable: true }, (lock) => {
      if (! lock && triesLeft > 0) { setTimeout (() => take (triesLeft - 1), 250); return; }
      if (! lock) {
        // Ya la tiene otra pestaña: que decida quien usa la aplicación (nada se borra mientras)
        storageQuestion ('La aplicación ya está abierta en otra pestaña. Si las dos guardaran tus cambios, una borraría '
                         + 'los de la otra, así que solo guarda una. ¿Con cuál sigues?',
          [ ['Usar esta (la otra deja de guardar)', (ov) => { ov.remove(); notSavingBanner ('Pasando tus datos a esta pestaña\u2026', false); takeOver(); }],
            ['Seguir en la otra (esta no guarda tus cambios)', (ov) => { ov.remove(); notSavingBanner ('Esta pestaña no guarda tus cambios: la aplicación está abierta en otra.', true); }] ]);
        return;
      }
      saving = true;
      return new Promise ((resolve) => { releaseLock = resolve; }); // hasta soltarlo (o cerrar la pestaña)
    });
    take (8);
    if (tabs)
      tabs.onmessage = (e) => {
        if (! e.data || e.data.tipo !== 'suelta' || ! saving) return;
        // Otra pestaña pasa a guardar: lo último de esta, al almacén, y se suelta el candado
        saving = false;
        const done = () => {
          if (releaseLock) { releaseLock(); releaseLock = null; }
          notSavingBanner ('Esta pestaña ya no guarda tus cambios: la aplicación se está usando en otra.', true);
        };
        if (storageRead && Module.FS) writeStore (done);
        else done();
      };
  }

  // iOS cierra a veces la conexión con el almacén (al pasar a otra app). El programa seguía usando la
  // cerrada, y desde entonces no se guardaba nada más en toda la sesión: se tira y se abre otra
  function dropConnection () {
    const dbs = Module.FS.filesystems.IDBFS.dbs;
    if (dbs[HOME]) { try { dbs[HOME].close(); } catch (e) {} delete dbs[HOME]; }
  }
  // Lo pequeño (ajustes, temas, la obra) primero y en su propio paquete: si la pestaña se cierra mientras se
  // guarda algo grande (los sonidos, 30 MB), solo se pierde lo grande, que se vuelve a bajar
  function smallFirst () {
    const store = Module.FS.filesystems.IDBFS, all = store.reconcile;
    if (store.msrsSmallFirst) return;
    store.msrsSmallFirst = true;
    store.reconcile = (src, dst, done) => {
      if (src.type !== 'local') { all (src, dst, done); return; }
      const first = { type: src.type, entries: {} }, there = { type: dst.type, db: dst.db, entries: {} };
      let big = false;
      for (const path of Object.keys (src.entries)) {
        let size = 0;
        try { const st = Module.FS.stat (path); size = Module.FS.isDir (st.mode) ? 0 : st.size; } catch (e) { continue; }
        if (size > 1000000) { big = true; continue; }
        first.entries[path] = src.entries[path];
        if (dst.entries[path]) there.entries[path] = dst.entries[path];
      }
      if (! big) { all (src, dst, done); return; }
      all (first, there, (err) => {
        if (err) { done (err); return; }
        Object.assign (dst.entries, first.entries); // (esto ya está)
        all (src, dst, done);
      });
    };
  }
  // De la memoria al almacén; si falla, otra vez con una conexión nueva
  function writeStore (done) {
    Module.FS.syncfs (false, (err) => {
      if (! err) { done (null); return; }
      console.warn ('No se pudo guardar en el navegador (se abre otra conexión):', err);
      dropConnection();
      Module.FS.syncfs (false, done);
    });
  }

  // ¿Están los ajustes del programa (con la cuenta) en el disco en memoria?
  function hasSettings () {
    const look = (dir, depth) => Module.FS.readdir (dir).some ((name) => {
      if (name === '.' || name === '..') return false;
      if (/\.settings$/.test (name)) return true;
      const path = dir + '/' + name;
      try { return depth > 0 && Module.FS.isDir (Module.FS.stat (path).mode) && look (path, depth - 1); } catch (e) { return false; }
    });
    try { return look (HOME, 3); } catch (e) { return false; }
  }

  Module.preRun = Module.preRun || [];
  Module.preRun.push (function () {
    const FS = Module.FS;
    Module.ENV.HOME = HOME;
    Module.ENV.JUCE_FONT_PATH = '/usr/share/fonts';
    try { FS.mkdirTree (HOME); } catch (e) {}
    FS.mount (FS.filesystems.IDBFS, {}, HOME);
    smallFirst();
    Module.addRunDependency ('idbfs');
    const read = (secondTry) => FS.syncfs (true, (err) => {
      // «Bien», pero vacío, cuando ayer había: iOS a veces abre el almacén como si fuera nuevo. No se cree:
      // arrancar así y guardar encima borraría la cuenta y todo lo demás
      if (! err && ! linkSession && ! hasSettings()) {
        let had = false;
        try { had = localStorage.getItem ('msrs-datos') === '1'; } catch (e) {}
        if (had) { err = 'vacío, y tenía datos'; emptyStore = true; }
      }
      if (! err) {
        storageRead = true;
        Module.removeRunDependency ('idbfs');
        return;
      }
      console.warn ('No se pudo leer lo guardado en el navegador:', err);
      if (! secondTry) { dropConnection(); read (true); return; } // otra vez, enseguida, con una conexión nueva
      if (linkSession) { Module.removeRunDependency ('idbfs'); return; } // (esta no guarda nada de todos modos)
      storageQuestion ('No se han podido cargar tus datos de este navegador (tu cuenta de GitHub, tus temas, tus opciones, '
                       + 'tus archivos...). Suele arreglarse recargando la página. Si sigues sin ellos, en esta sesión no se '
                       + 'guardará ningún cambio, para no borrarlos.',
        [ ['Reintentar', () => location.reload()],
          ['Seguir sin mis datos', (ov) => {
            ov.remove();
            notSavingBanner ('En esta sesión no se guarda ningún cambio: no se pudieron cargar tus datos de este navegador.', false);
            const again = document.createElement ('button');
            again.textContent = 'Recargar';
            again.onclick = () => location.reload();
            document.getElementById ('aviso-guardado').appendChild (again);
            Module.removeRunDependency ('idbfs');
          }],
          ['Ya no están: empezar de cero', (ov) => {
            // (el navegador los ha borrado de verdad: desde aquí se vuelve a guardar)
            ov.remove();
            try { localStorage.removeItem ('msrs-datos'); } catch (e) {}
            storageRead = true;
            Module.removeRunDependency ('idbfs');
          }] ]);
    });
    read (false);
  });

  // Que el navegador no lo borre por su cuenta si le falta sitio (cada uno decide si lo concede)
  try {
    if (! linkSession && navigator.storage && navigator.storage.persist)
      navigator.storage.persist().then ((ok) => console.log ('Almacén permanente:', ok)).catch (() => {});
  } catch (e) {}

  let syncing = false, pending = false, turn = 0, cannotSave = false;
  function persist () {
    if (linkSession || ! storageRead || ! saving || ! Module.FS) return;
    if (syncing) { pending = true; return; } // (en cuanto acabe la que va, otra con lo último)
    syncing = true;
    const mine = ++turn;
    writeStore ((err) => {
      if (mine !== turn) return; // (una que se quedó colgada y se dio por perdida)
      syncing = false;
      if (err) {
        console.warn ('No se pudo guardar en el navegador:', err);
        dropConnection();
        if (! cannotSave) notSavingBanner ('Este navegador no deja guardar tus cambios ahora mismo; se sigue intentando.', false);
        cannotSave = true;
      } else {
        try { if (hasSettings()) localStorage.setItem ('msrs-datos', '1'); } catch (e) {} // (aquí hay algo que leer)
        if (cannotSave) document.getElementById ('aviso-guardado')?.remove();
        cannotSave = false;
      }
      if (pending) { pending = false; persist(); }
    });
  }
  // Lo importante (tu cuenta, al conectarte), al momento
  Module.msrsPersistNow = persist;
  setInterval (persist, 4000);
  const note = () => keep ('msrs-ultima', JSON.stringify ({ enlace: linkSession, otra: ! linkSession && ! saving, fallo: cannotSave, medias: syncing }));
  document.addEventListener ('visibilitychange', () => {
    if (document.visibilityState === 'hidden') note();
    else keep ('msrs-ultima', JSON.stringify ({ enlace: linkSession, abierta: true }));
    if (document.visibilityState === 'visible' && syncing) {
      // Al irse quedó una copia a medias que puede no acabar nunca: se da por perdida y se hace otra
      ++turn;
      syncing = pending = false;
      dropConnection();
    }
    persist();
  });
  window.addEventListener ('pagehide', () => { note(); persist(); });

  Module.onRuntimeInitialized = function () {
    watchWorks();
    Module.juceMidiStart();
    const loading = document.getElementById ('cargando');
    if (loading) loading.remove();
    Module.juceSettlePage();
    try { sessionStorage.removeItem ('msrsLimpiado'); } catch (e) {} // arrancó bien: si otra vez falla, se vuelve a limpiar
  };

  Module.print = (t) => console.log (t);
  Module.printErr = (t) => console.warn (t);

  //============================================================================
  // Emitir en directo desde la web: lo que se ve en la página del programa (sus ventanas, por
  // trozos que cambian), el puntero y lo que suena, a cada uno que mira, con el mismo formato que
  // el programa de escritorio (src/net/ScreenShare.h).
  window.msrsEmisor = (() => {
    const peers = new Map();   // id de quien mira -> { pc, image, vivo, open, needKey, pending }
    let active = false, timer = null, audioTimer = null, busy = false;
    let frame = null, fctx = null, last = null, quality = 1, skips = 0, frames = 0, quiet = 0;
    let cursor = { x: -1, y: -1, down: 0 }, sentCursor = '', audioPtr = 0, seq = 0;
    const signal = (to, obj) => Module.ccall ('scoresession_liveSignal', null, ['string', 'string'], [to, JSON.stringify (obj)]);
    const open = () => [...peers.values()].filter ((p) => p.open);

    function track (e) { cursor.x = e.clientX - view.x; cursor.y = e.clientY - view.y; cursor.down = e.buttons ? 1 : 0; }

    function drop (id, tell) {
      const p = peers.get (id);
      if (! p) return;
      peers.delete (id);
      if (tell) try { signal (id, { t: 'adios' }); } catch (e) {}
      try { p.pc.close(); } catch (e) {}
    }

    async function hello (id) {
      if (! active) { signal (id, { t: 'adios', por: 'no-comparte' }); return; }
      drop (id, false);
      const pc = new RTCPeerConnection ({ iceServers: [{ urls: ['stun:stun.l.google.com:19302', 'stun:stun.cloudflare.com:3478'] }] });
      const p = { pc, open: false, needKey: true, pending: [] };
      peers.set (id, p);
      p.image = pc.createDataChannel ('imagen');
      p.vivo = pc.createDataChannel ('vivo', { ordered: false, maxRetransmits: 0 });
      p.image.onopen = () => { p.open = true; p.needKey = true; };
      p.image.onclose = () => { p.open = false; };
      pc.onicecandidate = (e) => { if (e.candidate && e.candidate.candidate) signal (id, { t: 'candidato', c: e.candidate.candidate, mid: e.candidate.sdpMid || '0' }); };
      pc.onconnectionstatechange = () => { if (['failed', 'closed', 'disconnected'].includes (pc.connectionState) && peers.get (id) === p) drop (id, false); };
      await pc.setLocalDescription (await pc.createOffer());
      signal (id, { t: 'oferta', sdp: pc.localDescription.sdp });
    }

    // La página, en una imagen: cada ventana del programa en su sitio, de abajo arriba
    function capture () {
      const W = window.innerWidth, H = window.innerHeight;
      const scale = Math.min (1, 1600 / W) * quality;
      const w = Math.max (64, Math.round (W * scale)), h = Math.max (48, Math.round (H * scale));
      if (! frame || frame.width !== w || frame.height !== h) {
        frame = document.createElement ('canvas');
        frame.width = w; frame.height = h;
        fctx = frame.getContext ('2d', { willReadFrequently: true });
        last = null;
      }
      fctx.fillStyle = '#303030';
      fctx.fillRect (0, 0, w, h);
      const list = [...wins.values()].filter ((o) => o.el.style.display !== 'none' && o.canvas.width > 0)
                     .sort ((a, b) => (parseInt (a.el.style.zIndex) || 0) - (parseInt (b.el.style.zIndex) || 0));
      for (const o of list) {
        const r = o.canvas.getBoundingClientRect();
        try { fctx.drawImage (o.canvas, (r.left - view.x) * scale, (r.top - view.y) * scale, r.width * scale, r.height * scale); } catch (e) {}
      }
      return scale;
    }

    const jpeg = (x, y, w, h, q) => new Promise ((resolve) => {
      const c = document.createElement ('canvas');
      c.width = w; c.height = h;
      c.getContext ('2d').drawImage (frame, x, y, w, h, 0, 0, w, h);
      c.toBlob ((b) => b ? b.arrayBuffer().then ((a) => resolve (new Uint8Array (a))) : resolve (null), 'image/jpeg', q);
    });

    async function sendFrame () {
      const list = open();
      if (! list.length) return;
      const scale = capture();
      const w = frame.width, h = frame.height;
      const now = new Uint32Array (fctx.getImageData (0, 0, w, h).data.buffer);
      const key = ! last || last.length !== now.length || list.some ((p) => p.needKey);
      const TILE = 64, BLOCK = 256, regions = [];
      for (let by = 0; by < h; by += BLOCK)
        for (let bx = 0; bx < w; bx += BLOCK) {
          const bw = Math.min (BLOCK, w - bx), bh = Math.min (BLOCK, h - by);
          if (key) { regions.push ([bx, by, bw, bh]); continue; }
          const changed = [];
          for (let ty = by; ty < by + bh; ty += TILE)
            for (let tx = bx; tx < bx + bw; tx += TILE) {
              const tw = Math.min (TILE, bx + bw - tx), th = Math.min (TILE, by + bh - ty);
              let diff = false;
              for (let y = ty; y < ty + th && ! diff; ++y) {
                const row = y * w;
                for (let x = tx; x < tx + tw; ++x) if (now[row + x] !== last[row + x]) { diff = true; break; }
              }
              if (diff) changed.push ([tx, ty, tw, th]);
            }
          if (changed.length >= 6) regions.push ([bx, by, bw, bh]);
          else regions.push (...changed);
        }
      last = now;
      // El puntero (en píxeles de la imagen), si se ha movido
      const cx = Math.round (cursor.x * scale), cy = Math.round (cursor.y * scale);
      const ctext = cx + ',' + cy + ',' + cursor.down;
      if (ctext !== sentCursor) {
        sentCursor = ctext;
        const m = new DataView (new ArrayBuffer (6));
        const out = cursor.x < 0 || cx >= w || cy >= h;
        m.setUint8 (0, 67); m.setUint16 (1, out ? 0xffff : cx, true); m.setUint16 (3, out ? 0xffff : cy, true); m.setUint8 (5, cursor.down);
        for (const p of list) try { if (p.vivo.readyState === 'open') p.vivo.send (m.buffer); } catch (e) {}
      }
      if (! regions.length) return;
      // Si a alguien no le llega al ritmo, se salta esta imagen (y si pasa mucho, se achica)
      ++frames;
      const ready = list.filter ((p) => p.image.bufferedAmount < 1500000);
      if (ready.length < list.length) { ++skips; quiet = 0; }
      else if (list.every ((p) => p.image.bufferedAmount < 200000)) ++quiet; else quiet = 0;
      const q = quality > 0.75 ? 0.72 : 0.58;
      const parts = [];
      for (const [x, y, rw, rh] of regions) {
        const data = await jpeg (x, y, rw, rh, q);
        if (data) parts.push ({ x, y, rw, rh, data });
      }
      const messages = [];
      let group = [], size = 7;
      const flush = () => {
        if (! group.length) return;
        const m = new Uint8Array (size), dv = new DataView (m.buffer);
        m[0] = 84; dv.setUint16 (1, w, true); dv.setUint16 (3, h, true); dv.setUint16 (5, group.length, true);
        let at = 7;
        for (const g of group) {
          dv.setUint16 (at, g.x, true); dv.setUint16 (at + 2, g.y, true); dv.setUint16 (at + 4, g.rw, true); dv.setUint16 (at + 6, g.rh, true);
          dv.setUint32 (at + 8, g.data.length, true);
          m.set (g.data, at + 12);
          at += 12 + g.data.length;
        }
        messages.push (m);
        group = []; size = 7;
      };
      for (const part of parts) {
        if (size + 12 + part.data.length > 60000) flush();
        group.push (part); size += 12 + part.data.length;
      }
      flush();
      for (const p of ready) {
        try { for (const m of messages) p.image.send (m); p.image.send (new Uint8Array ([70])); p.needKey = false; }
        catch (e) { p.needKey = true; }
      }
      for (const p of list) if (! ready.includes (p)) p.needKey = true; // se perdió esta: la próxima, entera
      if (frames >= 20) {
        if (skips >= 6 && quality > 0.35) { quality = Math.max (0.35, quality * 0.8); last = null; }
        frames = skips = 0;
      }
      if (quiet >= 60 && quality < 1) { quality = Math.min (1, quality * 1.15); quiet = 0; last = null; }
    }

    function tick () {
      if (busy || ! active) return;
      busy = true;
      sendFrame().catch (() => {}).finally (() => { busy = false; });
    }

    // Lo que suena: el programa lo copia (24 kHz, estéreo, 16 bits) y aquí se manda cada 20 ms
    function audioTick () {
      const list = open();
      Module.ccall ('scoresession_streamCapture', null, ['number'], [active && list.length ? 1 : 0]);
      if (! active || ! list.length) return;
      if (! audioPtr) audioPtr = Module._malloc (480 * 4);
      for (let guard = 0; guard < 8; ++guard) {
        const got = Module.ccall ('scoresession_streamRead', 'number', ['number', 'number'], [audioPtr, 480]);
        if (got <= 0) break;
        const m = new Uint8Array (8 + got * 4), dv = new DataView (m.buffer);
        m[0] = 65; dv.setUint32 (1, seq++, true); dv.setUint16 (5, 24000, true); m[7] = 2;
        m.set (new Uint8Array (Module.HEAPU8.buffer, audioPtr, got * 4), 8);
        for (const p of list) try { if (p.vivo.readyState === 'open' && p.vivo.bufferedAmount < 64000) p.vivo.send (m); } catch (e) {}
      }
    }

    return {
      activar (on) {
        active = !! on;
        if (active && ! timer) {
          timer = setInterval (tick, 120);
          audioTimer = setInterval (audioTick, 20);
          document.addEventListener ('pointermove', track, true);
          document.addEventListener ('pointerdown', track, true);
          document.addEventListener ('pointerup', track, true);
        }
        if (! active) {
          clearInterval (timer); clearInterval (audioTimer);
          timer = audioTimer = null;
          document.removeEventListener ('pointermove', track, true);
          document.removeEventListener ('pointerdown', track, true);
          document.removeEventListener ('pointerup', track, true);
          for (const id of [...peers.keys()]) drop (id, true);
          try { Module.ccall ('scoresession_streamCapture', null, ['number'], [0]); } catch (e) {}
        }
      },
      senal (from, json) {
        let m;
        try { m = JSON.parse (json); } catch (e) { return; }
        const p = peers.get (from);
        if (m.t === 'hola') hello (from).catch (() => drop (from, true));
        else if (m.t === 'respuesta' && p) {
          p.pc.setRemoteDescription ({ type: 'answer', sdp: m.sdp })
            .then (async () => { for (const c of p.pending) try { await p.pc.addIceCandidate (c); } catch (e) {} p.pending = []; })
            .catch (() => drop (from, true));
        }
        else if (m.t === 'candidato' && p && m.c) {
          const c = { candidate: String (m.c).replace (/^a=/, ''), sdpMid: m.mid || '0' };
          if (p.pc.remoteDescription) p.pc.addIceCandidate (c).catch (() => {});
          else p.pending.push (c);
        }
        else if (m.t === 'adios') drop (from, false);
      },
      mirando () { return open().length; }
    };
  }) ();

  //============================================================================
  // Mirar a alguien en directo: su ventana (trozos JPEG que cambian), su ratón y su sonido llegan
  // directamente de su aparato (WebRTC). Ver src/net/ScreenShare.h para el formato.
  window.msrsVisor = (() => {
    let state = null, sharedAudio = null;
    const signal = (to, obj) => Module.ccall ('scoresession_liveSignal', null, ['string', 'string'], [to, JSON.stringify (obj)]);

    function close (tell) {
      if (! state) return;
      const s = state;
      state = null;
      try { if (tell) signal (s.id, { t: 'adios' }); } catch (e) {}
      try { s.pc && s.pc.close(); } catch (e) {}
      // (el sonido no se cierra: se usa para la siguiente)
      clearTimeout (s.timeout);
      window.removeEventListener ('resize', s.layout);
      s.root.remove();
      try { Module.ccall ('scoresession_watchClosed', null, ['string'], [s.id]); } catch (e) {}
    }

    function setStatus (text, problem) {
      if (! state) return;
      state.status.textContent = text || '';
      state.status.style.display = text ? 'block' : 'none';
      state.status.style.color = problem ? '#ffb0a0' : '#fff';
    }

    function layout () {
      if (! state) return;
      const s = state, c = s.canvas, area = s.area.getBoundingClientRect();
      if (! c.width) return;
      const k = Math.min (area.width / c.width, area.height / c.height);
      c.style.width = (c.width * k) + 'px';
      c.style.height = (c.height * k) + 'px';
      s.scale = k;
      placeCursor();
    }

    function placeCursor () {
      const s = state;
      if (! s) return;
      if (s.cx < 0 || ! s.canvas.width) { s.cursor.style.display = 'none'; return; }
      const r = s.canvas.getBoundingClientRect(), a = s.area.getBoundingClientRect();
      s.cursor.style.display = 'block';
      s.cursor.style.left = (r.left - a.left + s.cx * s.scale) + 'px';
      s.cursor.style.top = (r.top - a.top + s.cy * s.scale) + 'px';
      s.dot.style.display = s.down ? 'block' : 'none';
    }

    function tiles (dv, bytes) {
      const s = state;
      let at = 1;
      const w = dv.getUint16 (at, true), h = dv.getUint16 (at + 2, true), n = dv.getUint16 (at + 4, true);
      at += 6;
      if (s.canvas.width !== w || s.canvas.height !== h) { s.canvas.width = w; s.canvas.height = h; layout(); }
      for (let i = 0; i < n; ++i) {
        const x = dv.getUint16 (at, true), y = dv.getUint16 (at + 2, true);
        const len = dv.getUint32 (at + 8, true);
        at += 12;
        const blob = new Blob ([bytes.subarray (at, at + len)], { type: 'image/jpeg' });
        at += len;
        // En orden: cada trozo, cuando el anterior ya está pintado
        s.chain = s.chain.then (() => createImageBitmap (blob)).then ((img) => {
          if (state === s) { s.ctx.drawImage (img, x, y); if (! s.seen) { s.seen = true; setStatus (''); } }
          img.close && img.close();
        }).catch (() => {});
      }
    }

    function sound (dv, bytes) {
      const s = state;
      const rate = dv.getUint16 (5, true), ch = dv.getUint8 (7);
      if (ch !== 2 || ! s.audio) return;
      const pcm = new Int16Array (bytes.buffer.slice (bytes.byteOffset + 8, bytes.byteOffset + bytes.byteLength));
      const frames = pcm.length / 2;
      if (! frames) return;
      const buf = s.audio.createBuffer (2, frames, rate);
      const l = buf.getChannelData (0), r = buf.getChannelData (1);
      for (let i = 0; i < frames; ++i) { l[i] = pcm[i * 2] / 32768; r[i] = pcm[i * 2 + 1] / 32768; }
      const now = s.audio.currentTime;
      // Un colchón de 150 ms para los saltos de la red; si se acumula retraso, se vuelve a empezar
      if (s.next < now + 0.02 || s.next > now + 0.6) s.next = now + 0.15;
      const src = s.audio.createBufferSource();
      src.buffer = buf;
      src.connect (s.audio.destination);
      src.start (s.next);
      s.next += frames / rate;
    }

    function message (e) {
      if (! state || ! (e.data instanceof ArrayBuffer)) return;
      const bytes = new Uint8Array (e.data), dv = new DataView (e.data);
      if (! bytes.length) return;
      const type = String.fromCharCode (bytes[0]);
      if (type === 'T') tiles (dv, bytes);
      else if (type === 'A') sound (dv, bytes);
      else if (type === 'C') {
        const x = dv.getUint16 (1, true), y = dv.getUint16 (3, true);
        state.cx = x === 0xffff ? -1 : x; state.cy = y; state.down = dv.getUint8 (5) !== 0;
        placeCursor();
      }
    }

    async function offer (sdp) {
      const s = state;
      if (s.pc) try { s.pc.close(); } catch (e) {}
      const pc = new RTCPeerConnection ({ iceServers: [{ urls: ['stun:stun.l.google.com:19302', 'stun:stun.cloudflare.com:3478'] }] });
      s.pc = pc;
      pc.onicecandidate = (e) => { if (e.candidate && e.candidate.candidate) signal (s.id, { t: 'candidato', c: e.candidate.candidate, mid: e.candidate.sdpMid || '0' }); };
      pc.ondatachannel = (e) => { e.channel.binaryType = 'arraybuffer'; e.channel.onmessage = message; };
      pc.onconnectionstatechange = () => {
        if (state !== s) return;
        if (pc.connectionState === 'connected') { s.connected = true; if (! s.seen) setStatus ('Conectado, esperando la imagen…'); }
        else if (pc.connectionState === 'failed') setStatus (s.connected ? 'Se ha cortado la conexión.' : 'La red no permite verlo (no se puede conectar directamente con ese aparato).', true);
      };
      await pc.setRemoteDescription ({ type: 'offer', sdp });
      for (const c of s.pending) try { await pc.addIceCandidate (c); } catch (e) {}
      s.pending = [];
      await pc.setLocalDescription (await pc.createAnswer());
      signal (s.id, { t: 'respuesta', sdp: pc.localDescription.sdp });
    }

    return {
      abrir (id, name) {
        if (state && state.id === id) return;
        close (true);
        const root = document.createElement ('div');
        root.id = 'visor-directo';
        root.className = 'sin-juce';
        root.innerHTML = '<div class="visor-barra"><span></span>'
                       + '<select class="visor-sesiones" style="display:none;margin:0 10px;max-width:40%;font-size:14px"></select>'
                       + '<label class="visor-seguir" style="display:none;font-size:13px;white-space:nowrap;margin-right:10px"><input type="checkbox"> Elegir automáticamente (el que esté usando)</label>'
                       + '<button title="Cerrar">✕</button></div>'
                       + '<div class="visor-area"><canvas></canvas>'
                       + '<svg class="visor-raton" width="16" height="22" viewBox="0 0 16 22"><path d="M1 1 L1 18 L5.5 14 L8.5 21 L11.5 19.6 L8.6 13 L14 13 Z" fill="#fff" stroke="#000" stroke-width="1.2"/><circle class="visor-punto" cx="1" cy="1" r="7" fill="rgba(216,30,30,.8)"/></svg>'
                       + '<div class="visor-estado"></div><button class="visor-sonido">Pulsa para oír</button></div>';
        document.body.appendChild (root);
        const s = state = {
          id, root, area: root.querySelector ('.visor-area'), canvas: root.querySelector ('canvas'),
          cursor: root.querySelector ('.visor-raton'), dot: root.querySelector ('.visor-punto'),
          status: root.querySelector ('.visor-estado'), chain: Promise.resolve(), pending: [],
          cx: -1, cy: -1, down: false, scale: 1, next: 0, seen: false, connected: false, layout
        };
        s.ctx = s.canvas.getContext ('2d');
        root.querySelector ('.visor-barra span').textContent = 'Mirando a ' + name;
        root.querySelector ('.visor-barra button').onclick = () => close (true);
        // El sonido (el navegador solo lo deja empezar tras un toque)
        const soundButton = root.querySelector ('.visor-sonido');
        // (el mismo para todas: al saltar a otra sesión suya no hace falta volver a tocar para oír)
        try { s.audio = sharedAudio || (sharedAudio = new (window.AudioContext || window.webkitAudioContext)()); } catch (e) {}
        const checkSound = () => { soundButton.style.display = s.audio && s.audio.state !== 'running' ? 'block' : 'none'; };
        soundButton.onclick = () => { s.audio && s.audio.resume().then (checkSound); };
        if (s.audio) s.audio.resume().then (checkSound, checkSound);
        setTimeout (checkSound, 500);
        window.addEventListener ('resize', layout);
        setStatus ('Conectando con ' + name + '…');
        s.timeout = setTimeout (() => { if (state === s && ! s.pc) setStatus ('No contesta: puede que tenga una versión anterior del programa, o que ya no esté compartiendo.', true); }, 15000);
        signal (id, { t: 'hola' });
      },
      senal (from, json) {
        if (! state || state.id !== from) return;
        let m;
        try { m = JSON.parse (json); } catch (e) { return; }
        if (m.t === 'oferta') offer (m.sdp).catch (() => setStatus ('No se ha podido conectar.', true));
        else if (m.t === 'candidato' && m.c) {
          const c = { candidate: String (m.c).replace (/^a=/, ''), sdpMid: m.mid || '0' };
          if (state.pc && state.pc.remoteDescription) state.pc.addIceCandidate (c).catch (() => {});
          else state.pending.push (c);
        }
        else if (m.t === 'adios') setStatus ('Ha dejado de compartir.', true);
      },
      // Si comparte desde más de un sitio a la vez (la misma cuenta en el PC y en el iPad): cuál de sus
      // sesiones mirar, y si se le sigue solo a la última en que ha hecho algo
      sesiones (json) {
        if (! state) return;
        let d;
        try { d = JSON.parse (json); } catch (e) { return; }
        const sel = state.root.querySelector ('.visor-sesiones'), lab = state.root.querySelector ('.visor-seguir');
        const several = d.lista && d.lista.length > 1;
        sel.style.display = several ? 'inline-block' : 'none';
        lab.style.display = several ? 'inline-block' : 'none';
        const key = JSON.stringify (d.lista);
        if (sel.dataset.key !== key) {
          sel.dataset.key = key;
          sel.innerHTML = '';
          for (const p of d.lista || []) {
            const o = document.createElement ('option');
            o.value = p.id; o.textContent = p.etiqueta;
            sel.appendChild (o);
          }
        }
        sel.value = d.actual;
        sel.onchange = () => Module.ccall ('scoresession_watchChoose', null, ['string'], [sel.value]);
        const box = lab.querySelector ('input');
        box.checked = !! d.seguir;
        box.onchange = () => Module.ccall ('scoresession_watchFollow', null, ['number'], [box.checked ? 1 : 0]);
      },
      cerrar () { close (true); },
      estado () { return state && state.pc ? state.pc.connectionState + '/' + state.pc.iceConnectionState + '/' + state.pc.signalingState : 'sin conexión'; }
    };
  }) ();

  document.addEventListener ('DOMContentLoaded', () => { setupBar(); updateBar(); });
  if (document.readyState !== 'loading') { setupBar(); updateBar(); }
}) ();
