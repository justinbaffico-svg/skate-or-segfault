// Turn server for Skate or Segfault. One Durable Object holds the whole crew: accounts, matches, alert subscriptions.
// Nothing to provision: tables and push keys are created on first use. The only secret is CREW_CODE.
import { newMatch, advance } from '../web/rules.js';
const te = new TextEncoder(), hex = b => [...new Uint8Array(b)].map(x => x.toString(16).padStart(2, '0')).join(''), unhex = s => Uint8Array.from(s.match(/../g), h => parseInt(h, 16));
const b64u = b => btoa(String.fromCharCode(...new Uint8Array(b))).replace(/\+/g, '-').replace(/\//g, '_').replace(/=+$/, ''), rand = n => crypto.getRandomValues(new Uint8Array(n));
const sha = async s => hex(await crypto.subtle.digest('SHA-256', te.encode(s))), DAY = 864e5;
const same = (a, b) => { if (a.length !== b.length) return false; let d = 0; for (let i = 0; i < a.length; i++) d |= a.charCodeAt(i) ^ b.charCodeAt(i); return d === 0; };
class Oops extends Error { constructor(m, s = 400) { super(m); this.status = s; } }
const PUSH_HOSTS = [/^fcm\.googleapis\.com$/, /\.push\.apple\.com$/, /^updates\.push\.services\.mozilla\.com$/, /\.notify\.windows\.com$/];

export default {
  async fetch(req, env) {
    const u = new URL(req.url); if (!u.pathname.startsWith('/api/')) return env.ASSETS.fetch(req);
    if (u.pathname === '/api/hello') return Response.json({ segv: 1 });
    return env.CREW.get(env.CREW.idFromName('crew')).fetch(req);
  }
};

export class Crew {
  constructor(ctx, env) {
    this.env = env; this.ctx = ctx; this.sql = ctx.storage.sql;
    this.sql.exec(`CREATE TABLE IF NOT EXISTS users(k TEXT PRIMARY KEY, name TEXT, salt TEXT, hash TEXT, fails INT DEFAULT 0, lockt INT DEFAULT 0, note TEXT);
      CREATE TABLE IF NOT EXISTS sessions(h TEXT PRIMARY KEY, k TEXT, exp INT);
      CREATE TABLE IF NOT EXISTS matches(id TEXT PRIMARY KEY, a TEXT, b TEXT, t INT, j TEXT);
      CREATE TABLE IF NOT EXISTS subs(ep TEXT PRIMARY KEY, k TEXT);
      CREATE TABLE IF NOT EXISTS kv(k TEXT PRIMARY KEY, v TEXT)`);
  }
  one(q, ...a) { return this.sql.exec(q, ...a).toArray()[0] || null; }
  async fetch(req) {
    try {
      const u = new URL(req.url), path = u.pathname.slice(5), post = req.method === 'POST'; let body = {};
      if (post) {
        const o = req.headers.get('origin'); if (o && new URL(o).host !== u.host) throw new Oops('Wrong origin.', 403);
        if (!/^application\/json/.test(req.headers.get('content-type') || '')) throw new Oops('JSON only.', 415);
        const t = await req.text(); if (t.length > 80000) throw new Oops('Too big.', 413); try { body = JSON.parse(t); } catch { throw new Oops('Bad JSON.'); }
      }
      if (path === 'join' && post) return await this.join(req, body, u.protocol === 'https:');
      const k = await this.who(req); if (!k) throw new Oops('Log in first.', 401);
      if (path === 'me') return Response.json(await this.me(k));
      if (path === 'note') return Response.json(JSON.parse(this.one('SELECT note FROM users WHERE k=?', k).note || 'null') || {});
      if (path === 'logout' && post) { this.sql.exec('DELETE FROM sessions WHERE h=?', await sha(this.cookie(req))); return Response.json({}, { headers: { 'set-cookie': 'segv=; Path=/; Max-Age=0; HttpOnly; SameSite=Lax' } }); }
      if (path === 'push' && post) { let e; try { e = new URL(body.endpoint); } catch { throw new Oops('Bad endpoint.'); } if (e.protocol !== 'https:' || !PUSH_HOSTS.some(r => r.test(e.hostname))) throw new Oops('Unknown push service.'); this.sql.exec('INSERT OR REPLACE INTO subs VALUES(?,?)', e.href, k); return Response.json({}); }
      if (path === 'match' && post) return Response.json(this.create(k, body));
      const m = path.match(/^match\/([a-z0-9]{6,20})(?:\/(begin|act))?$/); if (m) return Response.json(await this.match(k, m[1], post ? m[2] : null, body, u.origin));
      throw new Oops('Not found.', 404);
    } catch (e) { if (!e.status) console.error(e); return Response.json({ error: e.status || e.message.length < 60 ? e.message : 'Server error.' }, { status: e.status || 400 }); }
  }
  cookie(req) { return (req.headers.get('cookie') || '').match(/(?:^|;\s*)segv=([a-f0-9]{64})/)?.[1] || ''; }
  async who(req) { const c = this.cookie(req); if (!c) return null; const s = this.one('SELECT k,exp FROM sessions WHERE h=?', await sha(c)); return s && s.exp > Date.now() ? s.k : null; }
  async hash(pass, salt) { const k = await crypto.subtle.importKey('raw', te.encode(pass), 'PBKDF2', false, ['deriveBits']); return hex(await crypto.subtle.deriveBits({ name: 'PBKDF2', hash: 'SHA-256', salt: unhex(salt), iterations: 100000 }, k, 256)); }
  async join(req, { name, pass, code }, secure) {
    name = String(name || '').trim(); pass = String(pass || ''); if (!/^[\p{L}\p{N} _.-]{2,14}$/u.test(name)) throw new Oops('Names are 2 to 14 letters or numbers.'); if (pass.length < 6 || pass.length > 100) throw new Oops('Passwords need at least 6 characters.');
    const k = name.toLowerCase(), now = Date.now(); let u = this.one('SELECT * FROM users WHERE k=?', k);
    if (u) {
      if (u.lockt > now) throw new Oops('Too many tries. Wait ten minutes.', 429);
      if (!same(await this.hash(pass, u.salt), u.hash)) { const f = u.fails + 1; this.sql.exec('UPDATE users SET fails=?, lockt=? WHERE k=?', f >= 8 ? 0 : f, f >= 8 ? now + 6e5 : 0, k); throw new Oops('That name is taken, or the password is wrong.', 403); }
      this.sql.exec('UPDATE users SET fails=0 WHERE k=?', k);
    } else {
      if (!this.env.CREW_CODE) throw new Oops('The host has not set a crew code yet.', 503); const g = JSON.parse(this.one("SELECT v FROM kv WHERE k='gate'")?.v || '{"n":0,"t":0}'); if (g.t < now) { g.n = 0; g.t = now + 6e5; } if (g.n >= 20) throw new Oops('Too many tries. Wait ten minutes.', 429);
      if (!same(await sha(String(code || '').trim().toLowerCase()), await sha(this.env.CREW_CODE.trim().toLowerCase()))) { g.n++; this.sql.exec("INSERT OR REPLACE INTO kv VALUES('gate',?)", JSON.stringify(g)); throw new Oops('New here? Ask for the crew code.', 403); }
      const salt = hex(rand(16)), h = await this.hash(pass, salt); if (this.one('SELECT k FROM users WHERE k=?', k)) throw new Oops('That name was just taken.', 409); this.sql.exec('INSERT INTO users(k,name,salt,hash) VALUES(?,?,?,?)', k, name, salt, h);
    }
    const tok = hex(rand(32)); this.sql.exec('DELETE FROM sessions WHERE exp<?', now); this.sql.exec('INSERT INTO sessions VALUES(?,?,?)', await sha(tok), k, now + 180 * DAY);
    return Response.json({ ok: 1 }, { headers: { 'set-cookie': `segv=${tok}; Path=/; Max-Age=${180 * 86400}; HttpOnly; SameSite=Lax${secure ? '; Secure' : ''}` } });
  }
  view(r, k, blob) { const m = JSON.parse(r.j); m.you = r.a === k ? 0 : 1; if (!blob || m.turn !== m.you || m.phase === 'over') delete m.blob; return m; }
  async me(k) { return { name: this.one('SELECT name FROM users WHERE k=?', k).name, vapid: (await this.keys()).pub, crew: this.sql.exec('SELECT name FROM users WHERE k<>? ORDER BY name LIMIT 40', k).toArray().map(x => x.name), matches: this.sql.exec('SELECT * FROM matches WHERE a=? OR b=? ORDER BY t DESC LIMIT 30', k, k).toArray().map(r => this.view(r, k)) }; }
  create(k, { to, seed }) {
    if (this.one("SELECT COUNT(*) n FROM matches WHERE a=? AND t>?", k, Date.now() - DAY).n >= 30) throw new Oops('That is a lot of matches for one day.', 429);
    const me = this.one('SELECT name FROM users WHERE k=?', k).name; let o = null; if (to) { o = this.one('SELECT k,name FROM users WHERE k=?', String(to).toLowerCase()); if (!o || o.k === k) throw new Oops('No such skater.'); }
    const id = [...rand(12)].map(b => 'abcdefghijkmnpqrstuvwxyz23456789'[b & 31]).join(''), m = newMatch(id, (+seed || 1) >>> 0, [me, o ? o.name : null]); this.sql.exec('INSERT INTO matches VALUES(?,?,?,?,?)', id, k, o ? o.k : null, Date.now(), JSON.stringify(m)); return this.view({ a: k, j: JSON.stringify(m) }, k, true);
  }
  async match(k, id, what, body, origin) {
    const r = this.one('SELECT * FROM matches WHERE id=?', id); if (!r) throw new Oops('No such match.', 404);
    if (r.a !== k && r.b !== k) { if (r.b) throw new Oops('That match already has two players.', 403); const m = JSON.parse(r.j); m.names[1] = this.one('SELECT name FROM users WHERE k=?', k).name; r.b = k; r.j = JSON.stringify(m); this.sql.exec('UPDATE matches SET b=?, j=? WHERE id=?', k, r.j, id); }
    if (!what) return this.view(r, k, true); const m = JSON.parse(r.j), you = r.a === k ? 0 : 1;
    if (what === 'begin') { if (m.turn !== you || m.phase !== 'seek') throw new Oops('It is not your turn.'); m.tries++; }
    else { if (!['seek', 'hide'].includes(body.type) || typeof body.blob !== 'string' || body.blob.length > 54000 || !/^[A-Za-z0-9+/]+=*$/.test(body.blob)) throw new Oops('Bad turn.'); const was = m.turn; advance(m, you, body); if (m.turn !== was || m.phase === 'over') this.ctx.waitUntil(this.notify(m.phase === 'over' ? (you ? r.a : r.b) : (m.turn ? r.b : r.a), m, you, origin)); }
    r.j = JSON.stringify(m); this.sql.exec('UPDATE matches SET j=?, t=? WHERE id=?', r.j, Date.now(), id); return this.view(r, k, true);
  }
  async keys() {
    const v = this.one("SELECT v FROM kv WHERE k='vapid'"); if (v) return JSON.parse(v.v); const p = await crypto.subtle.generateKey({ name: 'ECDSA', namedCurve: 'P-256' }, true, ['sign', 'verify']), o = { pub: b64u(await crypto.subtle.exportKey('raw', p.publicKey)), jwk: await crypto.subtle.exportKey('jwk', p.privateKey) };
    this.sql.exec("INSERT OR IGNORE INTO kv VALUES('vapid',?)", JSON.stringify(o)); return JSON.parse(this.one("SELECT v FROM kv WHERE k='vapid'").v);
  }
  async notify(k, m, by, origin) {            // an empty push; the service worker then asks /api/note what to say
    if (!k) return; const who = m.names[by], n = m.phase === 'over' ? { id: m.id, title: 'Core dumped', body: `${who} spelled S-E-G-V. You win.` } : { id: m.id, title: 'Your turn', body: `${who} freed ${m.info.kb.toLocaleString('en-US')} KB of city and hid the core.` };
    this.sql.exec('UPDATE users SET note=? WHERE k=?', JSON.stringify(n), k); const subs = this.sql.exec('SELECT ep FROM subs WHERE k=?', k).toArray(); if (!subs.length) return; const { pub, jwk } = await this.keys(), key = await crypto.subtle.importKey('jwk', jwk, { name: 'ECDSA', namedCurve: 'P-256' }, false, ['sign']);
    await Promise.all(subs.map(async ({ ep }) => { try {
      const head = b64u(te.encode('{"typ":"JWT","alg":"ES256"}')) + '.' + b64u(te.encode(JSON.stringify({ aud: new URL(ep).origin, exp: Math.floor(Date.now() / 1000) + 43200, sub: origin }))), sig = b64u(await crypto.subtle.sign({ name: 'ECDSA', hash: 'SHA-256' }, key, te.encode(head)));
      const r = await fetch(ep, { method: 'POST', headers: { TTL: '86400', Urgency: 'high', Authorization: `vapid t=${head}.${sig}, k=${pub}` } }); if (r.status === 404 || r.status === 410) this.sql.exec('DELETE FROM subs WHERE ep=?', ep); } catch (e) { console.error('push', e.message); } }));
  }
}
