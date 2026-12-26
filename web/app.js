'use strict';
const $ = id => document.getElementById(id), store = { get(k, d) { try { const v = localStorage.getItem('segv.' + k); return v === null ? d : JSON.parse(v); } catch { return d; } }, set(k, v) { try { localStorage.setItem('segv.' + k, JSON.stringify(v)); } catch {} } };
const M = {}, B = { JUMP: 1, FLIP: 2, GRAB: 4, GRIND: 8, MAN: 16, SLIDE: 32, SLOW: 64, BOMB: 128, PLANT: 256 }, MODE = { TITLE: 0, FREE: 1, RUN: 2, HIDE: 3, SEEK: 4 };
const DISTRICTS = ['STACK HEIGHTS', 'HEAP PARK', 'NULL ISLAND', 'KERNEL QUARTER', 'BUFFER ROW'];
const PALS = [['#2a1a57', '#ffc626', '#ff5c75', '#f6efdf'], ['#0f335c', '#ffdb42', '#ff8038', '#f4f1e3'], ['#123838', '#73debd', '#ff5e52', '#f7f1e6'], ['#3b0f42', '#7ac7ff', '#ff61b0', '#f4ede8'], ['#24174d', '#c9abff', '#ff9e33', '#f5f0e6']];
let hudP = 0, running = false, paused = false, screen = 's-load', onOver = null, device = 'kb', padKind = 'ps', lastStart = [1, 1, -1];
const cfg = Object.assign({ q: -1, music: 1, fx: 1, flash: matchMedia('(prefers-reduced-motion: reduce)').matches ? 0 : 1, stats: 0 }, store.get('cfg', {}));
const saveCfg = () => store.set('cfg', cfg), rnd = () => (Math.random() * 0xffffffff) >>> 0;
let skater = store.get('skater', 7);

/* ---------------------------------------------------------------- input */
const GL = { ps: { J: '✕', F: '□', K: '◯', G: '△', M: 'L1', E: 'R1', S: 'L2', B: 'R2', P: 'R3' }, xb: { J: 'A', F: 'X', K: 'B', G: 'Y', M: 'LB', E: 'RB', S: 'LT', B: 'RT', P: 'R3' }, kb: { J: 'Space', F: 'J', K: 'K', G: 'L', M: 'Q', E: 'E', S: 'Shift', B: 'F', P: 'R' }, touch: { J: 'OLLIE', F: 'FLIP', K: 'GRAB', G: 'GRIND', M: 'MANUAL', E: '-', S: 'SLOW', B: 'BOMB', P: 'PLANT' } };
const glyphs = () => device === 'pad' ? GL[padKind] : GL[device];
function rich(el, text) { el.textContent = ''; text.split(/(\{\w\})/).forEach(p => { if (/^\{\w\}$/.test(p)) { const k = document.createElement('kbd'); k.textContent = glyphs()[p[1]]; el.append(k); } else el.append(p); }); }
function setDevice(d) { if (d === device) return; device = d; document.body.className = d; taskCache = []; drawKeys(); updTouch(); }
function updTouch() { $('touch').hidden = !(device === 'touch' && running && !paused); }
const KEY = { Space: 1, KeyJ: 2, KeyZ: 2, KeyK: 4, KeyX: 4, KeyL: 8, KeyC: 8, KeyQ: 16, KeyE: 32, ShiftLeft: 64, ShiftRight: 64, KeyF: 128, KeyV: 128, KeyR: 256 }, keys = new Set();
let kbBtn = 0, mBtn = 0, tBtn = 0, mdx = 0, mdy = 0, sx = 0, sy = 0;
addEventListener('keydown', e => { if (e.target.tagName === 'INPUT') return; if (['Space', 'ArrowUp', 'ArrowDown', 'ArrowLeft', 'ArrowRight', 'Tab'].includes(e.code) && running && !paused) e.preventDefault(); if (e.repeat) return; setDevice('kb'); audioOn(); keys.add(e.code); kbBtn |= KEY[e.code] || 0; if (e.code === 'Escape' || e.code === 'KeyP') togglePause(); if (e.code === 'Backquote') { cfg.stats ^= 1; saveCfg(); } if (!running || paused) { const d = { ArrowUp: -1, ArrowLeft: -1, KeyW: -1, ArrowDown: 1, ArrowRight: 1, KeyS: 1 }[e.code]; if (d) { nav(d); e.preventDefault(); } } });
addEventListener('keyup', e => { keys.delete(e.code); kbBtn &= ~(KEY[e.code] || 0); }); addEventListener('blur', () => { keys.clear(); kbBtn = mBtn = tBtn = 0; if (running && !paused && !onOverShown()) togglePause(true); });
document.addEventListener('visibilitychange', () => { if (document.hidden && running && !paused && !onOverShown()) togglePause(true); if (AC) document.hidden ? AC.suspend() : AC.resume(); });
const cv = $('c');
cv.addEventListener('pointerdown', e => { audioOn(); if (e.pointerType === 'mouse') { setDevice('kb'); if (running && !paused) { if (!document.pointerLockElement && cv.requestPointerLock) { const r = cv.requestPointerLock(); if (r && r.catch) r.catch(() => {}); } mBtn |= e.button === 0 ? B.BOMB : e.button === 2 ? B.SLOW : 0; } } else stickDown(e); });
addEventListener('pointerup', e => { if (e.pointerType === 'mouse') mBtn = 0; }); addEventListener('contextmenu', e => e.preventDefault());
addEventListener('mousemove', e => { if (document.pointerLockElement) { mdx += e.movementX; mdy += e.movementY; } });
document.addEventListener('pointerlockchange', () => { if (!document.pointerLockElement && running && !paused && device === 'kb' && !onOverShown()) togglePause(true); });
addEventListener('touchstart', () => { setDevice('touch'); audioOn(); }, { passive: true }); for (const ev of ['gesturestart', 'dblclick']) addEventListener(ev, e => e.preventDefault());
let stickId = null, sox = 0, soy = 0; const stick = $('stick'), nub = stick.firstElementChild;
function stickDown(e) { setDevice('touch'); if (stickId !== null || e.clientX > innerWidth * .5 || !running) return; stickId = e.pointerId; sox = e.clientX; soy = e.clientY; Object.assign(stick.style, { left: sox - 62 + 'px', top: soy - 62 + 'px', bottom: 'auto' }); }
addEventListener('pointermove', e => { if (e.pointerId !== stickId) return; let x = (e.clientX - sox) / 48, y = (soy - e.clientY) / 48; const l = Math.hypot(x, y); if (l > 1) { x /= l; y /= l; if (l > 1.6) { sox += (e.clientX - sox) * .06; soy += (e.clientY - soy) * .06; } } sx = x; sy = y; nub.style.transform = `translate(${x * 40}px,${-y * 40}px)`; });
const stickUp = e => { if (e.pointerId === stickId) { stickId = null; sx = sy = 0; nub.style.transform = ''; stick.removeAttribute('style'); } }; addEventListener('pointerup', stickUp); addEventListener('pointercancel', stickUp);
document.querySelectorAll('.t').forEach(b => { const v = +b.dataset.b, on = e => { e.preventDefault(); tBtn |= v; b.classList.add('on'); }, off = e => { e.preventDefault(); tBtn &= ~v; b.classList.remove('on'); }; b.addEventListener('pointerdown', on); b.addEventListener('pointerup', off); b.addEventListener('pointercancel', off); b.addEventListener('lostpointercapture', off); });

let padPrev = 0, padNavT = 0, pad = null;
function readPad() {                 // standard mapping plus the raw DualShock/DualSense layout some browsers report
  let g = null; const list = navigator.getGamepads ? navigator.getGamepads() : []; for (const p of list) if (p && p.connected && p.buttons.length > 9) { if (!g || p.timestamp > g.timestamp) g = p; }
  pad = g; if (!g) return null; const sony = /054c|dualsense|dualshock|playstation|wireless controller/i.test(g.id), raw = g.mapping !== 'standard' && sony, b = i => g.buttons[i] && (g.buttons[i].pressed || g.buttons[i].value > .35), a = i => { const v = g.axes[i] || 0; return Math.abs(v) < .14 ? 0 : (v - Math.sign(v) * .14) / .86; };
  const map = raw ? { j: 1, f: 0, k: 2, g: 3 } : { j: 0, f: 2, k: 1, g: 3 }; let bt = 0; if (b(map.j)) bt |= B.JUMP; if (b(map.f)) bt |= B.FLIP; if (b(map.k)) bt |= B.GRAB; if (b(map.g)) bt |= B.GRIND; if (b(4)) bt |= B.MAN; if (b(5)) bt |= B.SLIDE; if (b(6)) bt |= B.SLOW; if (b(7)) bt |= B.BOMB; if (b(11) || b(raw ? 13 : 17)) bt |= B.PLANT; if (b(9)) bt |= 4096;
  let lx = a(0), ly = -a(1), rx = a(2), ry = raw ? a(5) : a(3); if (!raw) { if (b(12)) ly = 1; if (b(13)) ly = -1; if (b(14)) lx = -1; if (b(15)) lx = 1; } else if (g.axes.length > 9) { const h = Math.round((g.axes[9] + 1) * 3.5); if (g.axes[9] <= 1) { if (h === 7 || h <= 1) ly = 1; if (h >= 1 && h <= 3) lx = 1; if (h >= 3 && h <= 5) ly = -1; if (h >= 5 && h <= 7) lx = -1; } }
  if (bt || Math.abs(lx) + Math.abs(ly) + Math.abs(rx) + Math.abs(ry) > .3) { padKind = sony || !/xbox|xinput|045e/i.test(g.id) ? 'ps' : 'xb'; setDevice('pad'); if (bt) audioOn(); }
  return { lx, ly, rx, ry, bt };
}
M.rumble = (s, w, ms) => { if (device === 'pad' && pad && pad.vibrationActuator) { try { const r = pad.vibrationActuator.playEffect('dual-rumble', { duration: ms, strongMagnitude: Math.min(1, s), weakMagnitude: Math.min(1, w) }); if (r && r.catch) r.catch(() => {}); } catch {} } else if (device === 'touch' && navigator.vibrate) navigator.vibrate(Math.min(80, ms * .4)); };
function pollInput(now) {
  const p = readPad(); let lx = 0, ly = 0, rx = 0, ry = 0, bt = kbBtn | mBtn | tBtn; const k = c => keys.has(c); if (k('KeyA') || k('ArrowLeft')) lx--; if (k('KeyD') || k('ArrowRight')) lx++; if (k('KeyW') || k('ArrowUp')) ly++; if (k('KeyS') || k('ArrowDown')) ly--; lx += sx; ly += sy;
  if (p) { lx += p.lx; ly += p.ly; rx = p.rx; ry = p.ry; const hit = p.bt & ~padPrev; padPrev = p.bt; if (hit & 4096) togglePause(); if (!running || paused) { if (Math.abs(p.ly) > .5 || Math.abs(p.lx) > .5) { if (now > padNavT) { nav(p.ly > .5 || p.lx < -.5 ? -1 : 1); padNavT = now + 210; } } else padNavT = 0; if (hit & 1) { const s = selEl(); if (s) s.click(); } if (hit & 4) back(); bt = 0; } else bt |= p.bt & 511; }
  const c = v => Math.max(-1, Math.min(1, v)); if (running && !paused && !onOverShown()) M._set_input(c(lx), c(ly), rx, ry, mdx, mdy, bt); else M._set_input(0, 0, 0, 0, 0, 0, 0); mdx = mdy = 0;
}
const navList = () => [...$(screen).querySelectorAll('button')].filter(b => !b.disabled && b.offsetParent !== null), selEl = () => { const l = navList(); return l.find(b => b.classList.contains('sel')) || l[0]; };
function nav(d) { const l = navList(); if (!l.length) return; const i = l.findIndex(b => b === document.activeElement || b.classList.contains('sel')); l.forEach(b => b.classList.remove('sel')); const n = l[i < 0 ? 0 : (i + d + l.length) % l.length]; n.classList.add('sel'); n.focus(); n.scrollIntoView({ block: 'nearest' }); M.sfx(13, .4, 1, 0); }

/* ---------------------------------------------------------------- audio */
let AC = null, master, musicBus, fxBus, lp, bufs = [], stems = [], sGain = [], loops = {};
function audioOn() {
  if (AC) { if (AC.state === 'suspended' && !document.hidden) AC.resume(); return; } if (!M._init) return; const C = window.AudioContext || window.webkitAudioContext; if (!C) return; AC = new C(); master = AC.createDynamicsCompressor(); master.threshold.value = -14; master.ratio.value = 5; master.connect(AC.destination);
  musicBus = AC.createGain(); musicBus.gain.value = cfg.music * .5; lp = AC.createBiquadFilter(); lp.type = 'lowpass'; lp.frequency.value = 18000; musicBus.connect(lp); lp.connect(master); fxBus = AC.createGain(); fxBus.gain.value = cfg.fx; fxBus.connect(master);
  const take = n => { const b = AC.createBuffer(1, n, 32000), p = M._audio_ptr() >> 2; b.getChannelData(0).set(M.HEAPF32.subarray(p, p + n)); return b; }; let i = 0;
  const step = () => { if (i < 23) { for (let k = 0; k < 4 && i < 23; k++, i++) bufs[i] = take(M._synth_sfx(i)); if (i >= 23) for (const [k, id] of [['roll', 21], ['grind', 22]]) { const s = AC.createBufferSource(), g = AC.createGain(); s.buffer = bufs[id]; s.loop = true; g.gain.value = 0; s.connect(g); g.connect(fxBus); s.start(); loops[k] = { s, g }; } setTimeout(step, 8); } else if (i < 27) { stems[i - 23] = take(M._synth_music(i - 23)); i++; setTimeout(step, 30); } else { const t = AC.currentTime + .05; stems = stems.map((b, k) => { const s = AC.createBufferSource(), g = sGain[k] = AC.createGain(); s.buffer = b; s.loop = true; g.gain.value = 0; s.connect(g); g.connect(musicBus); s.start(t); return s; }); } }; step();
}
M.sfx = (id, vol, rate, pan) => { if (!AC || !bufs[id] || AC.state !== 'running') return; const s = AC.createBufferSource(), g = AC.createGain(); s.buffer = bufs[id]; s.playbackRate.value = rate * (slowV < .6 ? .7 : 1); g.gain.value = vol; s.connect(g); if (pan && AC.createStereoPanner) { const p = AC.createStereoPanner(); p.pan.value = pan; g.connect(p); p.connect(fxBus); } else g.connect(fxBus); s.start(); };
let slowV = 1;
function mixAudio(h) {
  if (!AC) return; const t = AC.currentTime, set = (p, v, k = .12) => p.setTargetAtTime(v, t, k), mode = h[10], play = mode > 0 && !paused; slowV = h[39];
  if (sGain.length === 4) { const x = h[2], air = h[31] === 1; set(sGain[0].gain, play ? .85 : .0, .3); set(sGain[1].gain, play ? .75 : .5, .3); set(sGain[2].gain, play ? (x > 0 ? .55 : mode === 4 ? .1 : .28) : .12, .25); set(sGain[3].gain, play && x >= 3 ? .62 : 0, x >= 3 ? .2 : .6); set(lp.frequency, paused ? 420 : slowV < .7 ? 620 : mode === 0 ? 1500 : 18000, .1); for (const s of stems) set(s.playbackRate, slowV < .7 ? .6 : 1, .08); }
  if (loops.roll) { const g = play && !h[11] && h[31] === 0, gr = play && h[31] === 2, sp = Math.min(1.4, h[9] / 13); set(loops.roll.g.gain, g ? .16 * sp + (h[40] ? .2 : 0) : 0, .03); set(loops.roll.s.playbackRate, .55 + sp * .7); set(loops.grind.g.gain, gr ? .34 : 0, .02); set(loops.grind.s.playbackRate, .75 + sp * .35); }
}

/* ---------------------------------------------------------------- HUD */
let taskCache = [], prevD = -1, vals = {}, hudT = 0; const txt = (id, v) => { if (vals[id] !== v) { vals[id] = v; $(id).textContent = v; } }, vis = (id, v) => { const e = $(id); if (e.hidden === v) e.hidden = !v; }, str = i => M.UTF8ToString(M._str(i)), num = n => Math.floor(n).toLocaleString('en-US');
M.pop = (s, k) => { if (!running || paused) return; const p = $('pops'), d = document.createElement('div'); d.className = 'k' + k; d.textContent = s; if (k === 0) { const o = p.querySelector('.k0'); if (o) o.remove(); } else while (p.children.length > 3) p.firstChild.remove(); p.append(d); d.addEventListener('animationend', () => d.remove()); };
M.saveTut = t => store.set('tut', Math.max(t, store.get('tut', 0)));
function pal(i) { const p = PALS[i], s = document.documentElement.style; ['--k', '--a', '--b', '--p'].forEach((v, n) => s.setProperty(v, p[n])); }
let dHold = 0, dCand = -1;
function drawHud(h, now) {
  const mode = h[10], d = h[19]; if (d !== dCand) { dCand = d; dHold = now; } if (d !== prevD && now - dHold > 350) { prevD = d; pal(d); if (running && (mode === 1 || mode === 2)) { const e = $('district'); e.textContent = DISTRICTS[d]; e.classList.remove('on'); void e.offsetWidth; e.classList.add('on'); } }
  if (!running) return; txt('score', num(h[0]));
  vis('combo', h[2] > 0); if (h[2] > 0) { txt('cPts', num(h[1])); txt('cMul', 'x' + h[2]); const c = $('cMul').parentElement; if ((h[2] >= 3) !== c.classList.contains('hot')) c.classList.toggle('hot'); if (now > hudT) { let n = str(0); if (n.length > 88) n = '…' + n.slice(-86); txt('cNames', n); } }
  const f = $('fuse').children; for (let i = 0; i < 5; i++) { const v = Math.round(Math.max(0, Math.min(1, h[3] - i)) * 16) / 16; if (vals['f' + i] !== v) { vals['f' + i] = v; f[i].style.setProperty('--f', v); } }
  $('ocBar').style.transform = `scaleX(${h[4].toFixed(3)})`; const b = h[7]; vis('bal', b > -2); if (b > -2) $('bal').firstElementChild.style.transform = `translateX(${(b * 86).toFixed(1)}px)`;
  if (now < hudT) return; hudT = now + 90; const free = mode === 1 || mode === 2;
  vis('gc', free); const g = $('gc').querySelectorAll('i'); g.forEach((e, i) => e.classList.toggle('on', h[5] >= i + .98)); const tl = h[6]; vis('time', tl > -50 && mode !== 1); if (tl > -50) { const t = Math.max(0, Math.ceil(tl)); txt('time', `${t / 60 | 0}:${String(t % 60).padStart(2, '0')}`); $('time').classList.toggle('low', t <= 10); }
  vis('ping', mode === 3 || mode === 4); if (mode === 4) { const v = h[20]; txt('pingWord', v > .88 ? 'ON FIRE' : v > .68 ? 'HOT' : v > .42 ? 'WARM' : v > .2 ? 'COOL' : 'COLD'); $('pingBar').style.transform = `scaleX(${v})`; txt('pingLock', h[22] ? 'Unlocked. Blow it up.' : `Lock: land a ${num(h[21])} combo`); } if (mode === 3) { const n = h[23]; txt('pingWord', n === 4 ? 'HIDE THE CORE' : n ? 'SET MINES: ' + n : 'WRECK THINGS'); $('pingBar').style.transform = `scaleX(${(4 - n) / 4})`; const s = `${glyphs().P} drops it here. Lock: ${num(h[37])}`; txt('pingLock', s); }
  const L = h[35], lk = free && L > 0; vis('leak', lk); if (lk) { txt('leakD', `Leak ${Math.round(L)} m`); $('leakA').style.transform = `rotate(${(-h[36] * 57.3).toFixed(0)}deg)`; }
  const ul = $('tasks'); if (ul.hidden === free) ul.hidden = !free; if (free) for (let i = 0; i < 3; i++) { const s = str(i + 1); let li = ul.children[i]; if (!li) { li = document.createElement('li'); li.append(document.createElement('span')); ul.append(li); } if (taskCache[i] !== s) { taskCache[i] = s; rich(li.firstChild, s); } const v = h[44 + i]; li.style.setProperty('--v', Math.min(1, v)); li.classList.toggle('done', v >= 1); }
  vis('stats', !!cfg.stats); if (cfg.stats) txt('stats', `frame ${ft.toFixed(1)} ms   sim ${h[17].toFixed(2)} ms\ndebris ${h[15]}   tris ${Math.round(h[16])}k\nchunks ${h[12]} loaded, ${h[13]} drawn, ${h[14]} hidden\nmade ${h[25]}   heap 48 MB fixed\nmalloc 0   gc 0\nquality ${['low', 'medium', 'high', 'ultra'][h[27]]} @ ${Math.round(h[26] * 100)}%`);
}
function drawKeys() { const g = glyphs(), rows = [['J', 'Hold and release: ollie'], ['F', 'Flip trick (+ direction)'], ['K', 'Grab (+ direction)'], ['G', 'Grind, wallride'], ['B', 'Bomb. In the air: blast jump'], ['M', 'Manual. In the air: backflip'], ['E', 'Powerslide, then boost. In the air: frontflip'], ['S', 'Slow-mo']], k = $('keys'); k.textContent = ''; for (const [a, t] of rows) { if (g[a] === '-') continue; const x = document.createElement('kbd'), s = document.createElement('span'); x.textContent = g[a]; s.textContent = t; k.append(x, s); } }

/* ---------------------------------------------------------------- screens */
let backTo = 's-title'; const onOverShown = () => !$('s-over').hidden || !$('s-vs').hidden;
function show(id) { for (const s of document.querySelectorAll('#ui section')) s.hidden = s.id !== id; if (id) { screen = id; document.querySelectorAll('.sel').forEach(e => e.classList.remove('sel')); if (document.pointerLockElement) document.exitPointerLock(); } $('hud').hidden = !running || id === 's-vs' || id === 's-over'; updTouch(); }
function play(mode, seed, secs) { lastStart = [mode, seed, secs]; onOver = null; running = true; paused = false; vals = {}; taskCache = []; $('pops').textContent = ''; $('cNames').textContent = ''; M._start(mode, seed, secs); $('tPlant').hidden = mode !== 3; show(''); $('hud').hidden = false; if (device === 'touch') goFull(); }
function goFull() { const e = document.documentElement; if (location.protocol !== 'file:' && e.requestFullscreen && !document.fullscreenElement) e.requestFullscreen({ navigationUI: 'hide' }).then(() => screenLock()).catch(() => {}); } const screenLock = () => { try { const r = window.screen.orientation.lock('landscape'); if (r) r.catch(() => {}); } catch {} };
function menu() { running = paused = false; onOver = null; M._start(0, 0xC0DE, -1); show('s-title'); const b = store.get('best', 0); $('best').textContent = b ? `Best run ${num(b)}` : ''; }
function togglePause(force) { if (!running || onOverShown() || !$('s-set').hidden) return; paused = force === true ? true : !paused; if (paused) { drawKeys(); $('pRestart').hidden = lastStart[0] > 2; show('s-pause'); $('hud').hidden = true; } else show(''); if (!paused) $('hud').hidden = false; }
function back() { if (!$('s-set').hidden) $('setBack').click(); else if (!$('s-pause').hidden) togglePause(); else if (!$('s-vs').hidden && !running) menu(); }
function named() { M._set_look(skater); $('who').textContent = M.UTF8ToString(M._look_name(skater)); $('whoSeed').textContent = 'new Skater(0x' + skater.toString(16).toUpperCase() + ')'; }
function options() { const mk = (id, opts, key, cb) => { const o = $(id); o.querySelectorAll('button').forEach(b => b.remove()); opts.forEach(([n, v]) => { const b = document.createElement('button'); b.textContent = n; b.classList.toggle('on', cfg[key] === v); b.setAttribute('aria-pressed', cfg[key] === v); b.onclick = () => { cfg[key] = v; saveCfg(); cb && cb(v); options(); }; o.append(b); }); };
  mk('oQ', [['Auto', -1], ['Low', 0], ['Medium', 1], ['High', 2], ['Ultra', 3]], 'q', v => M._set_quality(v)); mk('oM', [['Off', 0], ['Quiet', .4], ['On', 1]], 'music', v => AC && (musicBus.gain.value = v * .5)); mk('oS', [['Off', 0], ['Quiet', .4], ['On', 1]], 'fx', v => AC && (fxBus.gain.value = v)); mk('oF', [['Off', 0], ['On', 1]], 'flash', v => M._set_flash(v)); mk('oD', [['Off', 0], ['On', 1]], 'stats'); }
$('bFree').onclick = () => play(1, rnd(), -99); $('bRun').onclick = () => play(2, rnd(), 120); $('bSkater').onclick = () => { skater = rnd() & 0xffffff; store.set('skater', skater); named(); M.sfx(12, .6, 1.1, 0); }; $('bVs').onclick = () => Versus.open(); $('pauseBtn').onclick = () => togglePause(); $('pResume').onclick = () => togglePause(); $('pRestart').onclick = () => play(lastStart[0], rnd(), lastStart[2]); $('pQuit').onclick = menu; $('oQuit').onclick = menu; $('oAgain').onclick = () => play(lastStart[0], rnd(), lastStart[2]);
$('bSet').onclick = $('pSet').onclick = () => { backTo = screen; options(); show('s-set'); }; $('setBack').onclick = () => { show(backTo); $('hud').hidden = true; };
addEventListener('click', e => { if (e.target.closest('button')) M.sfx(13, .5, 1, 0); }, true);
function runOver(h) { const s = Math.floor(h[0]), b = store.get('best', 0), rec = s > b; if (rec) store.set('best', s); $('oT').textContent = rec ? 'New best' : 'Time'; $('oP').textContent = `${num(s)} points`; const l = $('oL'); l.textContent = ''; for (const [a, v] of [['Best combo', num(h[29])], ['That combo', str(4) || '-'], ['City freed', num(h[18] / 1024) + ' KB'], ['Tasks done', h[42]], ['Previous best', num(b)]]) { const x = document.createElement('dt'), y = document.createElement('dd'); x.textContent = a; y.textContent = v; l.append(x, y); } show('s-over'); }

/* ---------------------------------------------------------------- loop */
let last = 0, ft = 16, overT = 0;
function size() { const cap = matchMedia('(pointer:coarse)').matches ? 1.75 : 2, d = Math.min(devicePixelRatio || 1, cap), w = Math.max(16, Math.round(innerWidth * d)), h = Math.max(16, Math.round(innerHeight * d)); if (cv.width !== w || cv.height !== h) { cv.width = w; cv.height = h; M._resize(w, h, d); } }
function loop(now) {
  requestAnimationFrame(loop); const dt = Math.min(.25, (now - last) / 1000 || .016); last = now; ft += (dt * 1000 - ft) * .05; size(); pollInput(now); const h = new Float32Array(M.HEAPF32.buffer, hudP, 48); M._frame(paused ? 0 : dt); drawHud(h, now); mixAudio(h);
  if (running && h[11] && !overT) overT = now + (h[10] === 2 ? 900 : 1700); if (overT && now > overT) { overT = 0; if (running) { if (onOver) { const f = onOver; onOver = null; f(h); } else runOver(h); } } if (!h[11]) overT = 0;
}
// Direct links: /?play=free and /?play=run skip the menu. Match invites (?m=...) win. Browsers only allow fullscreen after a tap, so phones get it on the first one.
function direct() { const q = new URLSearchParams(location.search), go = { free: 'bFree', run: 'bRun' }[q.get('play')]; if (!go || q.get('m')) return; $(go).onclick(); addEventListener('touchend', () => { if (running) goFull(); }, { once: true }); }
createGame(M).then(() => {
  if (!M._init()) { $('s-load').firstElementChild.textContent = 'This browser has no WebGL2, which the game needs. Try a current Chrome, Safari, Edge or Firefox.'; return; }
  cv.width = 0; size(); hudP = M._hud(); const mob = matchMedia('(pointer:coarse)').matches, weak = (navigator.hardwareConcurrency || 4) <= 4; if (mob) setDevice('touch'); M._set_start_tier(mob ? (weak ? 0 : 1) : weak ? 1 : 2, mob ? 2 : 3); if (cfg.q >= 0) M._set_quality(cfg.q); M._set_flash(cfg.flash); M._set_tut(store.get('tut', 0)); pal(0); named(); menu(); requestAnimationFrame(loop); Versus.boot(); window.GAME = M; direct();
});
