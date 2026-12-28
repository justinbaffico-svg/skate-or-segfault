/* The phone version. Loads after app.js and replaces the parts that differ on a phone: thumbs, frame pacing, the opening cards and the joke notes. */
{
  const el = (t, c, s) => { const e = document.createElement(t); if (c) e.className = c; if (s !== undefined) e.textContent = s; return e; };
  const calm = matchMedia('(prefers-reduced-motion: reduce)').matches, coarse = matchMedia('(pointer:coarse)').matches, ios = /iP(hone|ad|od)/.test(navigator.userAgent) || (/Mac/.test(navigator.platform) && navigator.maxTouchPoints > 1);
  Object.assign(cfg, { tilt: 0, push: 1, notes: 1, fps: 60, ...cfg });
  Object.assign(GL.touch, { J: 'OLLIE', F: 'TRICK', K: 'TRICK', G: 'GRIND', M: 'GRIND', E: 'SLIDE', S: 'SLOW', B: 'BOMB', P: 'PLANT' });

  /* ---- thumbs: four big targets instead of eight. The main button is OLLIE on the ground and TRICK in the air. */
  const AIR = 1; let st = 0, touched = false, grindHeld = false, flips = 0, flipDir = null;
  const baseDevice = setDevice; setDevice = d => baseDevice(d === 'kb' ? 'touch' : d); setDevice('touch');
  function button(id, down, up, move) {
    const b = $(id); let pid = null; const end = e => { if (e.pointerId !== pid) return; pid = null; b.classList.remove('on'); if (up) up(e); };
    b.addEventListener('pointerdown', e => { e.preventDefault(); if (pid !== null) return; pid = e.pointerId; try { b.setPointerCapture(pid); } catch {} setDevice('touch'); audioOn(); touched = true; b.classList.add('on'); down(e); });
    if (move) b.addEventListener('pointermove', e => { if (e.pointerId === pid) move(e); }); for (const ev of ['pointerup', 'pointercancel', 'lostpointercapture']) b.addEventListener(ev, end);
  }
  const hold = (id, bit) => button(id, () => { tBtn |= bit; }, () => { tBtn &= ~bit; });
  const luge = () => running && lastStart[0] === MODE.LUGE;
  hold('mBomb', B.BOMB); hold('mSlow', B.SLOW); hold('tPlant', B.PLANT);
  button('mGrind', () => { grindHeld = true; }, () => { grindHeld = false; });
  button('mSlide', () => { tBtn |= st === AIR && sy < -.35 ? B.MAN : B.SLIDE; }, () => { tBtn &= ~(B.SLIDE | B.MAN); });
  let act = '', x0 = 0, y0 = 0, grabT = 0; const flip = dir => { flips = 2; flipDir = dir; act = ''; clearTimeout(grabT); };
  button('mMain', e => { if (st !== AIR) { act = 'ollie'; tBtn |= B.JUMP; return; } act = 'tap'; x0 = e.clientX; y0 = e.clientY; clearTimeout(grabT); grabT = setTimeout(() => { if (act === 'tap') { act = 'grab'; tBtn |= B.GRAB; } }, 150); },
    () => { if (act === 'tap') flip(null); act = ''; clearTimeout(grabT); tBtn &= ~(B.JUMP | B.GRAB); },
    e => { if (act !== 'tap') return; const x = e.clientX - x0, y = y0 - e.clientY; if (Math.hypot(x, y) > 24) { const m = Math.max(Math.abs(x), Math.abs(y)), q = v => Math.abs(v) > m * .5 ? Math.sign(v) : 0; flip([q(x), q(y)]); } });

  // Left half: a stick wherever the thumb lands. Right half, off the buttons: look around.
  let lookId = null, lx = 0, ly = 0;
  addEventListener('pointerdown', e => { if (e.target !== cv) return; e.stopPropagation(); setDevice('touch'); audioOn(); if (!running || paused) return; if (e.clientX <= innerWidth * .5) { touched = true; stickDown(e); } else if (lookId === null) { lookId = e.pointerId; lx = e.clientX; ly = e.clientY; } }, true);
  addEventListener('pointermove', e => { if (e.pointerId !== lookId) return; mdx += (e.clientX - lx) * 3.4; mdy += (e.clientY - ly) * 2.2; lx = e.clientX; ly = e.clientY; }); for (const ev of ['pointerup', 'pointercancel']) addEventListener(ev, e => { if (e.pointerId === lookId) lookId = null; });
  addEventListener('blur', () => { grindHeld = false; act = ''; });

  const basePoll = pollInput; pollInput = now => {
    const X = sx, Y = sy, T = tBtn; if (grindHeld) tBtn |= luge() ? B.SLIDE : B.GRIND | (st === 0 ? B.MAN : 0);         // rail or wall in the air, manual the moment you touch down
    if (flips > 0) { tBtn |= B.FLIP; if (flipDir) [sx, sy] = flipDir; flips--; } else if ((cfg.push || luge()) && (touched || luge()) && st === 0 && device === 'touch' && sy > -.2) sy = Math.max(sy, luge() ? .6 : .3); if (luge() && tilt !== null && stickId === null) sx = tilt;
    basePoll(now); sx = X; sy = Y; tBtn = T;
  };

  /* ---- luge: lean the phone instead of the stick, if you turn it on in Settings. The angle you start at counts as straight. */
  let tilt = null, zero = null; const askTilt = () => { const D = window.DeviceOrientationEvent; if (D && D.requestPermission) D.requestPermission().catch(() => {}); };
  const onTilt = e => { if (e.gamma === null) return; const a = (window.screen.orientation ? window.screen.orientation.angle : window.orientation || 0) % 360, v = a === 90 ? e.beta : a === 270 || a === -90 ? -e.beta : a === 180 ? -e.gamma : e.gamma; if (zero === null || zero.a !== a) zero = { a, v }; const d = v - zero.v; tilt = Math.max(-1, Math.min(1, (Math.abs(d) < 1.5 ? 0 : d - Math.sign(d) * 1.5) / 20)); };
  function tiltOn(on) { removeEventListener('deviceorientation', onTilt); tilt = zero = null; if (on) { askTilt(); addEventListener('deviceorientation', onTilt); } }

  /* ---- battery: 120 Hz screens draw every other frame, and 30 fps is there for long rides */
  const baseLoop = loop; let seen = 0, gap = 16.7, tick = 0;
  loop = now => { const d = now - seen; seen = now; if (d > 2 && d < 100) gap += (d - gap) * .05; const n = Math.max(1, Math.round((cfg.fps === 30 ? 32 : gap < 9.6 ? 15.5 : 0) / gap)); if (++tick % n) return requestAnimationFrame(loop); baseLoop(now); };
  const startTier = ios || (navigator.hardwareConcurrency || 4) > 4 ? 1 : 0; let qWas = '';
  function applyQuality() { const k = cfg.q + '/' + cfg.fps; if (k === qWas) return; qWas = k; if (cfg.q >= 0) M._set_quality(cfg.q); else if (cfg.fps === 30) M._set_quality(1); else { M._set_quality(-1); M._set_start_tier(startTier, 2); } }
  let lock = null; const wake = () => { if (navigator.wakeLock && !document.hidden) navigator.wakeLock.request('screen').then(l => { if (lock) lock.release().catch(() => {}); lock = l; }).catch(() => {}); }, sleep = () => { if (lock) lock.release().catch(() => {}); lock = null; };
  document.addEventListener('visibilitychange', () => { if (!document.hidden && running) wake(); });
  goFull = () => { const e = document.documentElement; if (location.protocol !== 'file:' && coarse && e.requestFullscreen && !document.fullscreenElement) e.requestFullscreen({ navigationUI: 'hide' }).catch(() => {}); };     // no forced landscape: it plays both ways
  cv.addEventListener('webglcontextlost', e => { e.preventDefault(); running = false; const s = $('s-vs'), b = el('button', 'go', 'Reload'); b.onclick = () => location.reload(); s.textContent = ''; s.append(el('h2', '', 'Your phone took its memory back'), el('p', '', 'It needed the graphics memory for something else and closed the picture. Reload to skate again.'), b); show('s-vs'); });

  /* ---- joke notes: one sentence, once each, the first time a joke turns up */
  const note = $('note'), told = new Set(store.get('told', [])); let queue = [], noteLeft = 0, rest = 0, hudWas = 0;
  function explain(s) { if (!cfg.notes) return; const i = NOTES.findIndex(n => n[0].test(s)); if (i < 0 || told.has(i) || queue.includes(i)) return; if (i < 14) queue.unshift(i); else queue.push(i); queue.length = Math.min(queue.length, 3); }
  function runNotes(ms) {
    if (noteLeft > 0) { noteLeft -= ms; if (noteLeft <= 0) { note.hidden = true; rest = 2500; } return; } if (rest > 0) { rest -= ms; return; }
    if (!queue.length) return; const i = queue.shift(), [, t, p] = NOTES[i]; told.add(i); store.set('told', [...told]); note.children[0].textContent = t; note.children[1].textContent = p; note.hidden = false; noteLeft = 2600 + p.length * 55;
  }
  note.addEventListener('pointerdown', e => { e.stopPropagation(); noteLeft = 1; });
  const basePop = M.pop; M.pop = (s, k) => { basePop(s, k); if (running && !paused) explain(s); };

  let label = '', slide = '', place = ''; const main = $('mMain').children, slideB = $('mSlide').firstElementChild;
  const baseHud = drawHud; drawHud = (h, now) => {
    baseHud(h, now); st = h[31]; const ms = Math.min(100, now - hudWas); hudWas = now; if (!running || paused) return;
    const a = st === AIR, s = a ? (sy < -.35 ? 'BACK FLIP' : 'FRONT FLIP') : 'SLIDE'; if (label !== (label = h[10] === 5 ? (a ? 'ROLL' : 'HOP') : a ? 'TRICK' : 'OLLIE')) { main[0].textContent = label; main[1].textContent = a ? (h[10] === 5 ? 'tap, or hold' : 'flip or grab') : 'hold, let go'; $('mMain').classList.toggle('air', a); } if (slide !== s) slideB.textContent = slide = s;
    const d = $('district').textContent; if (d !== place) { place = d; explain(d); } runNotes(ms);
  };

  /* ---- menus */
  const basePlay = play; play = (...a) => { touched = grindHeld = false; act = ''; flips = tBtn = 0; queue = []; noteLeft = rest = 0; note.hidden = true; basePlay(...a); wake(); const l = a[0] === MODE.LUGE, g = $('mGrind').children; $('mSlide').hidden = l; $('hud').classList.toggle('luge', l); $('mGrind').classList.toggle('drift', l); g[0].textContent = l ? 'DRIFT' : 'GRIND'; g[1].textContent = l ? 'then boost' : '+ manual'; tiltOn(l && cfg.tilt); };
  const baseMenu = menu; menu = () => { baseMenu(); sleep(); };
  const baseKeys = drawKeys; drawKeys = () => {
    if (device === 'pad') return baseKeys(); const k = $('keys'); k.textContent = '';
    for (const [a, t] of luge() ? [['Left thumb', 'Lean. Pull back to brake'], ['HOP', 'Hold, then let go'], ['ROLL', 'In the air. Tap to barrel roll, hold for a starfish'], ['DRIFT', 'Hold and lean, let go for a boost'], ['BOMB', 'Clear the road ahead'], ['SLOW', 'Hold for slow-mo']] : [['Left thumb', 'Steer. Pull back to brake'], ['OLLIE', 'Hold, then let go to jump'], ['TRICK', 'In the air. Tap to flip, swipe to pick the flip, hold to grab'], ['GRIND', 'Hold near a rail or wall. Hold as you land for a manual'], ['BOMB', 'Throw. In the air: blast jump'], ['SLIDE', 'Hold and turn, let go for a boost. In the air: frontflip, or backflip with the stick pulled back'], ['SLOW', 'Hold for slow-mo'], ['Right thumb', 'Drag on the picture to look around']]) k.append(el('kbd', '', a), el('span', '', t));
  };
  const baseOptions = options; options = () => {
    baseOptions(); const mk = (id, key, opts) => { const o = $(id); o.querySelectorAll('button').forEach(b => b.remove()); for (const [n, v] of opts) { const b = el('button', cfg[key] === v ? 'on' : '', n); b.setAttribute('aria-pressed', cfg[key] === v); b.onclick = () => { cfg[key] = v; saveCfg(); if (key === 'tilt') tiltOn(v && luge()), v && askTilt(); if (key === 'notes' && v) { told.clear(); store.set('told', []); } options(); }; o.append(b); } };
    mk('oT2', 'tilt', [['Off', 0], ['On', 1]]); mk('oP2', 'push', [['Off', 0], ['On', 1]]); mk('oN', 'notes', [['Off', 0], ['On', 1]]); mk('oR', 'fps', [['60', 60], ['30, saves battery', 30]]); applyQuality();
  };

  /* ---- the opening cards */
  const art = $('iArt'), body = $('iText'); let card = 0, after = null, deck = CARDS;
  const cap = s => { const c = el('p', 'cap mono', s); c.setAttribute('aria-live', 'polite'); return c; }, again = (e, c) => { e.classList.remove(c); void e.offsetWidth; e.classList.add(c); };
  const ART = {
    race() { const g = el('button', 'duel'), c = cap('Tap to run it again.'), r = n => { const d = el('div', 'race'); d.append(el('span', '', n), el('i')); return d; }, a = r('Thread A'), b = r('Thread B'); g.append(a, b); let t = 0; const go = () => { const x = [a, b].map(() => .9 + Math.random() * .9); [a, b].forEach((d, i) => { const k = d.lastChild; k.style.animation = 'none'; void k.offsetWidth; k.style.animation = `run ${x[i]}s cubic-bezier(.4,0,.7,1) forwards`; }); clearTimeout(t); t = setTimeout(() => { c.textContent = `Thread ${x[0] < x[1] ? 'A' : 'B'} won. Tap to run it again.`; }, Math.min(...x) * 1000); }; g.onclick = go; art.append(g, c); go(); },
    lots() {
      const g = el('div', 'lots'), c = cap('Tap a lot that isn\'t yours.'), mineAt = new Set([0, 1, 2, 5, 6, 7]);
      for (let i = 0; i < 15; i++) { const own = mineAt.has(i), b = el('button', own ? 'own' : ''); b.append(el('b', '', '0x' + (i * 4 + 16).toString(16).toUpperCase()), el('small', '', own ? 'yours' : 'theirs')); b.onclick = () => { if (own) { again(b, 'hit'); c.textContent = 'That one is yours. No problem.'; return; } g.querySelectorAll('.bad').forEach(x => x.classList.remove('bad')); b.classList.add('bad'); if (cfg.flash && !calm) again(art, 'glitch'); c.textContent = 'Segmentation fault. Program closed.'; M.sfx(12, .5, .6, 0); }; g.append(b); }
      art.append(g, c);
    },
    bricks() {
      const w = el('button', 'wall'), c = cap('Tap the wall.'); w.setAttribute('aria-label', 'Blow up the wall'); for (let i = 0; i < 70; i++) { const b = el('i'), x = i % 10 - 4.5, y = i / 10 | 0; b.style.cssText = `--x:${(x * 26 + (Math.random() - .5) * 90).toFixed(0)}px;--y:${(-40 - Math.random() * 110 + y * 8).toFixed(0)}px;--r:${(Math.random() * 900 - 450).toFixed(0)}deg;--d:${(Math.random() * .12).toFixed(2)}s`; w.append(b); }
      w.onclick = () => { again(w, 'boom'); c.textContent = '70 bricks. The game does thousands.'; M.sfx(12, .5, .8, 0); }; art.append(w, c);
    },
    gc() { const r = (n, k) => { const d = el('div', 'race ' + k); d.append(el('span', '', n), el('i')); return d; }; art.append(r('With a collector', 'slow'), r('C++', 'fast'), cap('C++ never stops for the cleaner.')); },
    free() {
      const g = el('div', 'lots mem'), c = cap('Tap the full boxes to free them.'); let left = 9;
      for (let i = 0; i < 15; i++) { const leak = i === 7, full = leak || (i % 5 < 3 && i < 13) || i === 3, b = el('button', leak ? 'leak' : full ? 'own' : ''); if (full && !leak) b.dataset.full = 1; b.append(el('b', '', leak ? '?' : full ? '4 KB' : ''), el('small', '', leak ? 'leaked' : full ? 'in use' : 'free')); b.disabled = !full; b.onclick = () => { if (leak) { c.textContent = 'Nobody remembers borrowing this one. That\'s a leak.'; again(b, 'hit'); return; } b.className = ''; b.disabled = true; b.children[0].textContent = ''; b.children[1].textContent = 'free'; left--; c.textContent = left ? 'free(4 KB)' : 'All handed back, except the leak.'; }; g.append(b); }
      left = g.querySelectorAll('[data-full]').length; art.append(g, c);
    },
    const() { const w = el('button', 'ramp'), c = cap('Tap to bomb the ramp.'); w.setAttribute('aria-label', 'Bomb the ramp'); w.innerHTML = '<code>const Ramp ramp;</code><svg viewBox="0 0 260 120" aria-hidden="true"><path class="r" d="M20 112H240V22H214C206 74 150 106 20 106Z"/><path class="l" d="M208 22H246"/><g class="b"><circle cx="112" cy="70" r="13"/><path d="M121 60l8-9"/></g><path class="x" d="M112 26l9 24 25-9-13 23 25 12-27 5 6 27-21-17-17 21-2-27-27 1 20-18-18-20 27 3z"/></svg>'; w.onclick = () => { again(w, 'boom'); c.textContent = 'Not a scratch. It\'s const.'; M.sfx(12, .5, .8, 0); }; art.append(w, c); }
  };
  function draw() {
    const c = deck[card], line = (a, b) => { const p = el('p'); p.append(el('b', 'tag', a), ' ' + b); return p; }; pal(card); art.textContent = ''; art.className = 'a-' + c.art; ART[c.art](); body.textContent = ''; body.append(el('h2', '', c.h), el('p', '', c.p), line('The benefit', c.good), line('In this game', c.game)); $('s-intro').scrollTop = body.scrollTop = 0;
    $('iDots').textContent = deck.length > 1 ? `${card + 1} of ${deck.length}` : ''; const end = card === deck.length - 1; $('iNext').textContent = end ? (after ? 'Drop in' : 'Done') : 'Next'; $('iSkip').textContent = card ? 'Back' : 'Skip'; $('iSkip').hidden = deck.length === 1; document.querySelectorAll('.sel').forEach(e => e.classList.remove('sel'));
  }
  function cards(then, d = CARDS) { after = then; deck = d; card = 0; show('s-intro'); draw(); }
  function finish() { if (deck.includes(RACE_CARD)) store.set('introRace', 1); if (deck[0] === CARDS[0] && deck.length > 2) store.set('intro', 1); pal(Math.max(0, prevD)); const f = after; after = null; if (f) f(); else show('s-title'); }
  const step = d => { if (card + d < 0) return finish(); if (card + d >= deck.length) return finish(); card += d; draw(); };
  $('iNext').onclick = () => step(1); $('iSkip').onclick = () => step(-1); $('bWhat').onclick = () => cards(null, [...CARDS, RACE_CARD]);
  let swipe = null; $('s-intro').addEventListener('touchstart', e => { swipe = [e.touches[0].clientX, e.touches[0].clientY]; }, { passive: true }); $('s-intro').addEventListener('touchend', e => { if (!swipe) return; const t = e.changedTouches[0], x = t.clientX - swipe[0], y = t.clientY - swipe[1]; swipe = null; if (Math.abs(x) > 60 && Math.abs(x) > Math.abs(y) * 1.8) { if (x < 0 && card < deck.length - 1) step(1); else if (x > 0 && card) step(-1); } });
  const first = go => store.get('intro', 0) ? go() : cards(go);
  $('bFree').onclick = () => first(() => play(MODE.FREE, rnd(), -99)); $('bRun').onclick = () => first(() => play(MODE.RUN, rnd(), 120));
  $('bLuge').onclick = () => { if (cfg.tilt) askTilt(); const go = () => play(MODE.LUGE, rnd(), -99); store.get('introRace', 0) ? go() : cards(go, store.get('intro', 0) ? [RACE_CARD] : [CARDS[0], RACE_CARD]); };

  // The last thing app.js does once the engine is up.
  direct = () => {
    applyQuality(); const tip = $('tip'); if (!coarse) { const a = el('a', '', 'Play the full version'); a.href = 'https://skate-or-segfault.justinbaffico.workers.dev/'; tip.append('On a computer? ', a); } else if (ios && !navigator.standalone) tip.textContent = 'For full screen: Share, then Add to Home Screen.';
    const q = new URLSearchParams(location.search), go = { free: 'bFree', run: 'bRun', luge: 'bLuge' }[q.get('play')]; if (!go || q.get('m')) return; $(go).onclick(); addEventListener('touchend', () => { if (running) goFull(); }, { once: true });
  };
}
