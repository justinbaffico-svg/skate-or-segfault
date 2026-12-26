// The rules of a Game of SEGV. Shared by the browser (hot seat) and the Cloudflare Worker (online).
export const WORD = 'SEGV';
export function newMatch(id, seed, names) { return { id, seed, names, letters: [0, 0], turn: 0, phase: 'hide', round: 1, blob: null, info: null, tries: 0, log: [], winner: -1 }; }
export function advance(m, by, act) {
  if (m.phase === 'over') throw new Error('This match is over.');
  if (by !== m.turn) throw new Error('It is not your turn.');
  if (act.type !== m.phase) throw new Error('That turn was already played.');
  m.blob = act.blob;
  if (act.type === 'seek') {
    m.log.push({ by, found: !!act.found, time: Math.max(0, Math.min(999, +act.time || 0)), tries: m.tries });
    if (!act.found) m.letters[by]++;
    if (m.letters[by] >= WORD.length) { m.phase = 'over'; m.winner = 1 - by; } else m.phase = 'hide';
  } else {
    const i = act.info || {}; m.info = { lock: Math.floor(+i.lock || 0), lockName: String(i.lockName || '').slice(0, 60), kb: Math.floor(+i.kb || 0) };
    m.phase = 'seek'; m.turn = 1 - by; m.round++; m.tries = 0;
  }
  m.log = m.log.slice(-12); return m;
}
