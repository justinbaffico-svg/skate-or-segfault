/* Game of SEGV: menus, hot seat, and online turns. */
const Versus = (() => {
  const E = (t, p = {}, ...c) => { const e = document.createElement(t); for (const k in p) k in e ? e[k] = p[k] : e.setAttribute(k, p[k]); e.append(...c.filter(x => x !== null && x !== undefined)); return e; };
  const web = /^https?:$/.test(location.protocol), n0 = n => Math.floor(n || 0).toLocaleString('en-US'); let me = null, online = false, deep = null;
  const btn = (t, f, go) => E('button', { textContent: t, className: go ? 'go' : '', type: 'button', onclick: f }), row = (...b) => E('div', { className: 'row' }, ...b), P = t => E('p', { textContent: t });
  function sheet(title, ...n) { running = false; const s = $('s-vs'); s.textContent = ''; s.append(E('h2', { textContent: title }), ...n.filter(Boolean)); show('s-vs'); s.scrollTop = 0; }
  const letters = n => { const e = E('span', { className: 'ltr', ariaLabel: n + ' of 4 letters' }); [...WORD].forEach((c, i) => e.append(E(i < n ? 'b' : 's', { textContent: c }))); return e; };
  const board = m => E('div', { className: 'vs2' }, ...[0, 1].map(i => E('div', {}, E('h3', { textContent: m.names[i] || 'Waiting for a friend' }), letters(m.letters[i]))));
  const enc = u => { let s = ''; for (let i = 0; i < u.length; i += 8192) s += String.fromCharCode(...u.subarray(i, i + 8192)); return btoa(s); }, dec = s => Uint8Array.from(atob(s), c => c.charCodeAt(0));
  const save = () => { const n = M._blob_write(), p = M._blob_ptr(); return enc(M.HEAPU8.slice(p, p + n)); }, load = b => { const u = dec(b); if (u.length > 40000) return false; M.HEAPU8.set(u, M._blob_ptr()); return !!M._blob_read(u.length); };
  async function api(path, body) { const r = await fetch('/api/' + path, body === undefined ? {} : { method: 'POST', headers: { 'content-type': 'application/json' }, body: JSON.stringify(body) }); const j = await r.json().catch(() => ({ error: 'The server sent something unreadable.' })); if (!r.ok) throw Object.assign(new Error(j.error || 'Request failed.'), { status: r.status }); return j; }
  const oops = (e, retry) => sheet('That did not go through', E('p', { className: 'err', textContent: e.message || 'No connection.' }), P('Your turn is still in memory. Nothing was lost.'), row(btn('Try again', retry, true), btn('Menu', home)));

  /* one interface, two back ends */
  const local = { get: () => store.get('hot', null), put: m => store.set('hot', m), async begin(m) { m.tries++; local.put(m); }, async act(m, a) { const c = structuredClone(m); advance(c, c.turn, a); local.put(c); return c; } };
  const remote = { async begin(m) { await api(`match/${m.id}/begin`, {}); }, async act(m, a) { return api(`match/${m.id}/act`, a); } };
  const be = m => m.id === 'hot' ? local : remote, mine = m => m.id === 'hot' || m.turn === m.you;

  const rules = () => E('dl', {}, ...[['Hide', 'Skate for 60 seconds. Hide the core, set 3 mines, wreck the place.'], ['Hunt', 'Your friend loads into that exact wreckage with 75 seconds to find it.'], ['Match', 'The core is locked until they land half your best combo. Then they blow it up.'], ['Miss', 'Take a letter. Spell S-E-G-V and you are out.']].flatMap(([a, b]) => [E('dt', { style: 'font-weight:700', textContent: a }), E('dd', { style: 'text-align:left;font-weight:500', textContent: b })]));
  const rulesBox = () => { const d = rules(); d.style.gridTemplateColumns = 'auto 1fr'; return d; };

  function home() {
    if (!online) { const m = local.get(); return sheet('Game of SEGV', rulesBox(), m && m.phase !== 'over' ? board(m) : null, row(m && m.phase !== 'over' ? btn(`Resume: ${m.names[m.turn]}'s turn`, () => ready(m), true) : null, btn('New hot-seat match', hotNew, !m || m.phase === 'over'), btn('Back', menu)), P(web ? 'The friends server is not answering here, so this device is pass-and-play.' : 'This is the offline copy: pass one device back and forth. Host the server folder to play friends by link.')); }
    if (!me) return login(); sheet('Game of SEGV', P('Loading matches…')); api('me').then(j => { me = j; list(); }).catch(e => { if (e.status === 401) { me = null; login(); } else oops(e, home); });
  }
  function hotNew() { const f = names => { const i = [0, 1].map(k => E('input', { value: names[k], maxLength: 14, autocomplete: 'off' })); return i; }; const i = f(store.get('hotNames', ['Player 1', 'Player 2'])); sheet('Hot seat', E('label', {}, 'First to hide', i[0]), E('label', {}, 'First to hunt', i[1]), row(btn('Start', () => { const n = i.map((x, k) => x.value.trim() || 'Player ' + (k + 1)); store.set('hotNames', n); const m = newMatch('hot', rnd(), n); local.put(m); ready(m); }, true), btn('Back', home))); }
  function login(err) {
    const n = E('input', { name: 'username', autocomplete: 'username', maxLength: 14, required: true }), p = E('input', { name: 'password', type: 'password', autocomplete: 'current-password', minLength: 6, required: true }), c = E('input', { name: 'crew', autocomplete: 'off', placeholder: 'Only needed the first time' }), go = E('button', { textContent: 'Go', className: 'go', type: 'submit' });
    const f = E('form', { onsubmit: async e => { e.preventDefault(); go.disabled = true; try { await api('join', { name: n.value.trim(), pass: p.value, code: c.value.trim() }); me = await api('me'); deep ? openMatch(deep) : list(); } catch (x) { login(x.message); } } }, E('label', {}, 'Name', n), E('label', {}, 'Password', p), E('label', {}, 'Crew code', c), row(go, btn('Hot seat instead', () => { online = false; home(); }), btn('Back', menu)));
    sheet(deep ? 'You have been challenged' : 'Join the crew', rulesBox(), err ? E('p', { className: 'err', textContent: err }) : null, f);
  }
  const status = m => m.phase === 'over' ? (m.winner === m.you ? 'You won' : 'You lost') : m.turn === m.you ? (m.phase === 'seek' ? 'Your turn: hunt' : 'Your turn: hide') : m.names[1] ? `Waiting on ${m.names[m.turn]}` : 'Nobody has joined yet';
  function list() {
    const ms = me.matches.map(m => E('div', { className: 'm' }, E('div', {}, E('h3', { textContent: 'vs ' + (m.names[1 - m.you] || 'open invite') }), P(status(m))), E('div', { className: 'row' }, letters(m.letters[m.you]), btn(m.phase !== 'over' && m.turn === m.you ? 'Play' : 'View', () => openMatch(m.id), m.phase !== 'over' && m.turn === m.you))));
    const crew = me.crew.length ? E('div', { className: 'row' }, E('span', { textContent: 'Challenge:' }), ...me.crew.map(c => btn(c, () => create(c)))) : null;
    sheet(`Hey, ${me.name}`, alerts(), ...(ms.length ? ms : [rulesBox()]), crew, row(btn('New match by link', () => create(null), !ms.length), btn('Hot seat', () => { online = false; home(); }), btn('Log out', async () => { await api('logout', {}).catch(() => {}); me = null; login(); }), btn('Back', menu)));
  }
  function alerts() {
    if (!('serviceWorker' in navigator) || !isSecureContext) return null; const ios = /iP(hone|ad|od)/.test(navigator.userAgent), app = matchMedia('(display-mode: standalone)').matches || navigator.standalone;
    if (!('PushManager' in window) || !('Notification' in window)) return ios && !app ? P('Want turn alerts on iPhone? Tap Share, then Add to Home Screen, and open the game from there.') : null;
    if (Notification.permission === 'granted') { subscribe().catch(() => {}); return null; } if (Notification.permission === 'denied') return null;
    const b = btn('Turn on turn alerts', async () => { b.disabled = true; try { if (await Notification.requestPermission() === 'granted') await subscribe(); b.textContent = Notification.permission === 'granted' ? 'Alerts on' : 'Alerts blocked'; } catch (e) { b.textContent = 'Alerts did not work here'; } }); return row(b);
  }
  async function subscribe() { const r = await navigator.serviceWorker.ready, raw = Uint8Array.from(atob(me.vapid.replace(/-/g, '+').replace(/_/g, '/')), c => c.charCodeAt(0)); const s = await r.pushManager.getSubscription() || await r.pushManager.subscribe({ userVisibleOnly: true, applicationServerKey: raw }); await api('push', { endpoint: s.endpoint }); }
  async function create(to) { try { const m = await api('match', { to, seed: rnd() }); ready(m); } catch (e) { oops(e, () => create(to)); } }
  async function openMatch(id) { sheet('Loading the wreckage', P('One second…')); try { const m = await api('match/' + id); deep = null; if (web) history.replaceState(null, '', location.pathname); ready(m); } catch (e) { if (e.status === 401) { deep = id; me = null; return login(); } deep = null; oops(e, home); } }

  function ready(m) {                     // the briefing before each half of a turn
    if (m.phase === 'over') return finished(m); if (!mine(m)) return waiting(m); const who = m.id === 'hot' ? m.names[m.turn] + ': ' : '', foe = m.names[1 - m.turn] || 'your friend';
    if (m.phase === 'seek') { const need = Math.max(300, Math.min(6000, Math.floor(m.info.lock * .5 / 50) * 50)); return sheet(who + 'Find it', board(m), P(`${foe} freed ${n0(m.info.kb)} KB of city and hid a core in what is left.`), P(`Lock: land a ${n0(need)} point combo.` + (m.info.lockName ? ` Theirs was ${m.info.lockName}.` : '')), P('Follow the painted trail until it goes cold. The ping gets faster as you get closer. Watch for mines.'), m.tries ? P(`This turn has been started ${m.tries} time${m.tries > 1 ? 's' : ''} already. ${foe} can see that.`) : null, row(btn('Hunt: 75 seconds', () => seek(m), true), btn('Later', home))); }
    sheet(who + 'Hide it', board(m), P(`Press ${glyphs().P} once to hide the core where you are standing. Press it again for up to 3 mines.`), P('Your best combo becomes the lock. Rooftops, bowls and blown-out floors all count as hiding places.'), row(btn('Hide: 60 seconds', () => hide(m), true), btn('Later', home)));
  }
  async function seek(m) { try { await be(m).begin(m); } catch (e) { return oops(e, () => seek(m)); } if (!load(m.blob)) return oops(new Error('This turn is damaged and will not load.'), home); play(MODE.SEEK, 0, 75); onOver = h => { const found = h[24] === 1, time = Math.round(h[41]), a = { type: 'seek', found, time, blob: save() }; const send = async () => { sheet('Saving', P('One second…')); try { m = await be(m).act(m, a); result(m, found, time); } catch (e) { oops(e, send); } }; send(); }; }
  function result(m, found, time) { if (m.phase === 'over') return finished(m); const by = m.turn; sheet(found ? 'Core destroyed' : 'Not found', board(m), P(found ? `Found and freed in ${time} seconds. No letter.` : `You take a letter: ${WORD.slice(0, m.letters[by]).split('').join('-')}.`), P('Now hide it for them. The city stays exactly as you two left it.'), row(btn('My turn to hide', () => ready(m), true))); }
  function hide(m) { if (m.blob) { if (!load(m.blob)) return oops(new Error('This turn is damaged and will not load.'), home); } else M._world_seed(m.seed); play(MODE.HIDE, 0, 60); $('pops').textContent = ''; onOver = h => { const a = { type: 'hide', info: { lock: h[37], lockName: str(4).slice(0, 60), kb: h[18] / 1024 }, blob: save() }; const send = async () => { sheet('Sending', P('Packing the wreckage…')); try { m = await be(m).act(m, a); m.id === 'hot' ? pass(m) : sent(m, a); } catch (e) { oops(e, send); } }; send(); }; }
  function pass(m) { sheet(`Pass it to ${m.names[m.turn]}`, board(m), P(`${m.names[1 - m.turn]}, hand the device over. No hints.`), row(btn(`I am ${m.names[m.turn]}`, () => ready(m), true), btn('Finish later', menu))); }
  const link = m => `${location.origin}/?m=${m.id}`;
  function shareRow(m, text) { const full = `${text} ${link(m)}`, copy = btn('Copy link', async () => { try { await navigator.clipboard.writeText(full); copy.textContent = 'Copied'; } catch { prompt('Copy this:', full); } }); return row(E('button', { className: 'go', textContent: 'Text them', type: 'button', onclick: () => { location.href = 'sms:?&body=' + encodeURIComponent(full); } }), navigator.share ? btn('Share', () => navigator.share({ text, url: link(m) }).catch(() => {})) : null, copy); }
  const taunt = m => `Your turn in Skate or Segfault. I freed ${n0(m.info.kb)} KB of city and hid the core. Find it, match it, blow it up:`;
  function sent(m) { sheet('Turn sent', board(m), P(m.names[1] ? `${m.names[m.turn]} gets an alert if they turned them on. Text them too if you like.` : 'Send this link to one friend. Whoever opens it first is in.'), shareRow(m, taunt(m)), row(btn('My matches', home), btn('Menu', menu))); }
  function waiting(m) { const l = m.log[m.log.length - 1]; sheet(m.names[1] ? `Waiting on ${m.names[m.turn]}` : 'Waiting for a friend', board(m), l ? P(`Last hunt: ${m.names[l.by]} ${l.found ? `found it in ${l.time} seconds` : 'did not find it'}${l.tries > 1 ? ` (started ${l.tries} times)` : ''}.`) : null, m.info ? shareRow(m, taunt(m)) : null, row(btn('Refresh', () => openMatch(m.id)), btn('My matches', home))); }
  function finished(m) { const w = m.names[m.winner], you = m.id !== 'hot' && m.winner === m.you; sheet(m.id === 'hot' ? `${w} wins` : you ? 'You win' : `${w} wins`, board(m), P(`${m.names[1 - m.winner]} spelled S-E-G-V. Core dumped.`), row(btn('Rematch', () => m.id === 'hot' ? hotNew() : create(m.names[1 - m.you]), true), btn('Menu', menu))); }

  return {
    open: home, async boot() {
      if (!web) return; const q = new URLSearchParams(location.search).get('m'); deep = q && /^[a-z0-9]{6,20}$/.test(q) ? q : null;
      try { const r = await fetch('/api/hello'); online = r.ok && (await r.json()).segv === 1; } catch { online = false; } if (!online) return;
      document.head.append(E('link', { rel: 'manifest', href: '/manifest.webmanifest' }), E('link', { rel: 'apple-touch-icon', href: '/icon-192.png' })); if ('serviceWorker' in navigator) navigator.serviceWorker.register('/sw.js').catch(() => {});
      try { me = await api('me'); } catch { me = null; } if (deep) me ? openMatch(deep) : login();
    }
  };
})();
