// The phone version's address. It serves its own pages and passes turns to the main game's server, so both addresses share one crew, one login list and the same matches.
export default {
  async fetch(req, env) {
    const u = new URL(req.url); if (!u.pathname.startsWith('/api/')) return env.ASSETS.fetch(req);
    if (u.pathname === '/api/hello') return Response.json({ segv: 1 });
    return env.CREW.get(env.CREW.idFromName('crew')).fetch(req);
  }
};
