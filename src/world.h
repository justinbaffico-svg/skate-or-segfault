// world.h - the city. Procedural, streamed in 64 m chunks out of one fixed pool, destructible.
//
// Two kinds of matter:
//   * voxels   - buildings, fuel tanks. Mutable. Blow them up.
//   * features - ramps, bowls, rails. These are const. They survive everything, so lines stay skateable.
//
// Demolition is a pure function of (seed, ordered blast list). That gives us two things for free:
// a chunk can be thrown away and rebuilt with its craters intact, and a multiplayer turn is a few KB.
#pragma once
#include "core.h"

constexpr int CS = 64, CH = 48, STOREY = 4, MAXC = 96, BMAX = 24;
enum { VX_AIR, VX_WALL, VX_BASE, VX_TRIM, VX_FLOOR, VX_CORE, VX_TANK };
enum { F_WEDGE, F_CURVE, F_QP, F_BOX, F_PYR, F_POOL };
enum { SEG_RAIL, SEG_LEDGE, SEG_COPING, SEG_ROOF, SEG_PIPE };
enum { PR_CAR, PR_LAMP, PR_TREE, PR_BARREL, PR_CONE, PR_BIN, PR_BENCH };
enum { SK_GROUND, SK_RAMP, SK_VERT, SK_POOL, SK_BOX, SK_ROOF, SK_CAR };
enum { MAT_FLAT, MAT_WINDOW, MAT_SHOP, MAT_GROUND, MAT_UNLIT, MAT_STAIR, MAT_BRICK, MAT_WOOD, MAT_FLOOR, MAT_GLOW, MAT_CHAR };

struct Feature { u8 type, dir; float x, z, y0, len, hw, h, r; float x0, x1, z0, z1; Ink col; };
struct Seg { v3 a, b; u8 kind; };
struct Prop { u8 type, var; bool alive; float x, z, yaw; };
struct Building {
    u8 x, z, w, d, h, h1, inset, tank; bool damaged, boom, gone;
    u16 orig[CH / STOREY], now[CH / STOREY]; int cells;
    Ink wall, base, trim, in; u8 wmat;
};
struct Vtx { i16 x, y, z, w; i8 nx, ny, nz, nw; Ink c; };
struct Blast { i32 x, y, z; u32 r; };            // 1/64 m fixed point: the live blast and its replay see identical numbers

struct Chunk {
    bool used, dirty; int cx, cz, type, district; float born, topY;
    u32 vao, vbo; int nQuads; bool visible;
    int nf, ns, np, nb;
    Feature f[28]; Seg s[96]; Prop p[40]; Building b[10];
    v3 leak; bool hasLeak; int peds;
    i16 hf[CS * CS];
    u8 vox[CS * CS * CH];
    v3 org() const { return V(cx * (float)CS, 0, cz * (float)CS); }
};

static Chunk  gChunks[MAXC];
static Chunk* gMap[32][32];
static u32    gSeed = 1;
static int    gRadius = 3;                       // streaming radius in chunks, set by the auto-quality system
static int    gLoaded = 0, gGenTotal = 0;
static bool   gArena = false;                    // versus mode: 3x3 chunks, fenced
constexpr float ARENA0 = -CS + 3, ARENA1 = 2 * CS - 3;

constexpr int LOGN = 4096;
static Blast  gLog[LOGN]; static int gLogN = 0;  // ring; oldest craters heal once 4096 newer ones exist

// ---- provided by later modules ------------------------------------------------------------
static void fxVoxel(v3 p, v3 from, float r, Ink c, bool collapse, int stride);
static void onFreed(int cells, v3 at, bool collapse);
static void queueBlast(v3 p, float r, float delay, int flags);
static void fxProp(const Prop& p, v3 pos, v3 from);
struct Surf; static bool gHill = false;          // luge.h: on the mountain, height comes from the road instead of the city
static float hillHeight(float x, float z); static Surf hillSurf(v3 p);

static inline int ci(float v) { return (int)floorf(v * (1.f / CS)); }
static inline Chunk* chunkAt(int cx, int cz) { Chunk* c = gMap[cx & 31][cz & 31]; return c && c->cx == cx && c->cz == cz ? c : nullptr; }
static inline Chunk* chunkOf(float x, float z) { return chunkAt(ci(x), ci(z)); }
static inline int vi(int x, int y, int z) { return x + z * CS + y * CS * CS; }
static inline u8 voxAt(float x, float y, float z) {
    if (y < 0 || y >= CH) return 0; Chunk* c = chunkOf(x, z); if (!c) return 0;
    int lx = (int)(x - c->cx * CS), lz = (int)(z - c->cz * CS);
    return c->vox[vi(lx & 63, (int)y, lz & 63)];
}
static inline bool solidAt(v3 p) { return voxAt(p.x, p.y, p.z) != 0; }

static const i8 DX[4] = {0, 1, 0, -1}, DZ[4] = {1, 0, -1, 0};

// ---- analytic surfaces ----------------------------------------------------------------------
constexpr float VERT = 0.985f;                   // transitions stop just short of true vertical
struct Surf { float h; v3 n; u8 kind; bool lip; v3 lipN; };

static bool featEval(const Feature& f, float x, float z, Surf& o) {
    if (x < f.x0 || x > f.x1 || z < f.z0 || z > f.z1) return false;
    float dx = x - f.x, dz = z - f.z, ux = DX[f.dir], uz = DZ[f.dir];
    float u = dx * ux + dz * uz; o.lip = false; o.kind = SK_RAMP; o.n = V(0, 1, 0);
    switch (f.type) {
    case F_WEDGE: { float s = f.h / f.len; o.h = f.y0 + s * u; o.n = norm(V(-s * ux, 1, -s * uz)); return true; }
    case F_CURVE: { float q = sqrtf(f.r * f.r - u * u), s = u / q; o.h = f.y0 + f.r - q; o.n = norm(V(-s * ux, 1, -s * uz)); return true; }
    case F_QP: {
        o.lipN = V(-ux, 0, -uz);
        if (u > f.r * VERT) { o.h = f.y0 + f.r; o.kind = SK_BOX; o.lip = u < f.r + 0.25f; return true; }
        float q = sqrtf(f.r * f.r - u * u), s = u / q; o.h = f.y0 + f.r - q; o.n = norm(V(-s * ux, 1, -s * uz)); o.kind = SK_VERT; return true; }
    case F_BOX: o.h = f.y0 + f.h; o.kind = SK_BOX; return true;
    case F_PYR: {
        float ex = f.len - fabsf(dx), ez = f.hw - fabsf(dz), e = fminf(ex, ez), s = f.h / f.r;
        if (e >= f.r) { o.h = f.y0 + f.h; return true; }
        o.h = f.y0 + e * s; o.n = ex < ez ? norm(V(s * sgn(dx), 1, 0)) : norm(V(0, 1, s * sgn(dz))); return true; }
    case F_POOL: {
        float rc = f.h, qx = fabsf(dx) - (f.len - rc), qz = fabsf(dz) - (f.hw - rc), gx, gz, dist;
        if (qx > 0 && qz > 0) { float l = sqrtf(qx * qx + qz * qz); dist = l - rc; gx = qx / l * sgn(dx); gz = qz / l * sgn(dz); }
        else if (qx > qz) { dist = qx - rc; gx = sgn(dx); gz = 0; } else { dist = qz - rc; gx = 0; gz = sgn(dz); }
        float ds = -dist; if (ds <= 0) return false;
        o.kind = SK_POOL; o.lipN = V(-gx, 0, -gz);
        if (ds >= f.r) { o.h = -f.r; return true; }
        float a = fminf(f.r - ds, f.r * VERT), q = sqrtf(f.r * f.r - a * a), s = a / q;
        o.h = -q; o.n = norm(V(-s * gx, 1, -s * gz)); o.lip = ds < f.r * (1 - VERT); return true; }
    }
    return false;
}

// Highest thing you could stand on at (x,z) that is not above p.y + step (voxels), or the raw height for features.
static Surf surfaceAt(v3 p, float step = 0.45f) {
    if (gHill) return hillSurf(p);
    Surf s = {0, V(0, 1, 0), SK_GROUND, false, V(0, 0, 0)};
    Chunk* c = chunkOf(p.x, p.z); if (!c) return s;
    float lx = p.x - c->cx * CS, lz = p.z - c->cz * CS; Surf t;
    for (int i = 0; i < c->nf; i++) {
        const Feature& f = c->f[i];
        if (f.y0 > 0 && p.y + step < f.y0) continue;
        if (featEval(f, lx, lz, t) && (t.kind == SK_POOL ? s.kind == SK_GROUND : t.h > s.h)) s = t;
    }
    for (int i = 0; i < c->np; i++) {            // parked cars are launch ramps: up the hood, off the trunk
        const Prop& q = c->p[i]; if (q.type != PR_CAR || !q.alive) continue;
        float dx = lx - q.x, dz = lz - q.z; if (dx * dx + dz * dz > 9) continue;
        float cs = cosf(q.yaw), sn = sinf(q.yaw), a = dx * cs - dz * sn, b = dx * sn + dz * cs;
        float ex = 1.15f - fabsf(a), ez = 2.5f - fabsf(b); if (ex < 0 || ez < 0) continue;
        float hx = ex * 1.7f, hz = ez * 0.75f, h = fminf(1.32f, fminf(hx, hz)); if (h <= s.h) continue;
        s.h = h; s.kind = SK_CAR; s.lip = false;
        if (h >= 1.3f) s.n = V(0, 1, 0);
        else if (hz < hx) { float k = .75f * sgn(b); s.n = norm(V(k * sn, 1, k * cs)); }
        else { float k = 1.7f * sgn(a); s.n = norm(V(k * cs, 1, -k * sn)); }
    }
    int ix = (int)lx & 63, iz = (int)lz & 63;
    for (int y = imin(CH - 1, (int)floorf(p.y + step) - 1); y >= 0 && y + 1 > s.h; y--)
        if (c->vox[vi(ix, y, iz)]) { s.h = y + 1.f; s.n = V(0, 1, 0); s.kind = SK_ROOF; s.lip = false; break; }
    return s;
}
static inline float roughHeight(float x, float z) {      // cached field, for the thousands of things that are not you
    Chunk* c = chunkOf(x, z); if (!c) return gHill ? hillHeight(x, z) : 0;
    return c->hf[((int)(x - c->cx * CS) & 63) + ((int)(z - c->cz * CS) & 63) * CS] * (1.f / 256);
}

// ---- building description ---------------------------------------------------------------------
static u8 shapeAt(const Building& b, int x, int y, int z) {
    if (y >= b.h) return 0;
    if (b.tank) {
        float r = b.w * .5f, dx = x + .5f - r, dz = z + .5f - r, d = sqrtf(dx * dx + dz * dz);
        return d < r + .1f && (d > r - 1.3f || y == b.h - 1) ? VX_TANK : 0;
    }
    int i = y >= b.h1 ? b.inset : 0, ex = imin(x - i, b.w - 1 - i - x), ez = imin(z - i, b.d - 1 - i - z), e = imin(ex, ez);
    if (e < 0) return 0;
    if (y == b.h - 1 || (b.inset && y == b.h1 - 1)) return VX_TRIM;
    if (e == 0) return y < STOREY ? VX_BASE : VX_WALL;
    if (y % STOREY == STOREY - 1) return VX_FLOOR;
    if (abs(x * 2 + 1 - b.w) < 3 && abs(z * 2 + 1 - b.d) < 3) return VX_CORE;
    return 0;
}

// ---- demolition -------------------------------------------------------------------------------
static u8 sVis[BMAX * BMAX * CH]; static u16 sQueue[BMAX * BMAX * CH];

static int dropCells(Chunk& c, Building& b, int bi, v3 from, bool live, int y0, bool onlyUnvisited) {
    int n = 0, stride = 1;
    if (live) { int guess = 0; for (int s = y0 / STOREY; s < CH / STOREY; s++) guess += b.now[s]; stride = imax(1, guess / 900); }
    for (int y = y0; y < b.h; y++) for (int z = 0; z < b.d; z++) for (int x = 0; x < b.w; x++) {
        u8& v = c.vox[vi(b.x + x, y, b.z + z)]; if (!v) continue;
        if (onlyUnvisited && sVis[x + z * BMAX + y * BMAX * BMAX]) continue;
        u8 code = v & 7; v = 0; b.now[y / STOREY]--; b.cells--; n++;
        if (live) { Ink k = code == VX_BASE ? b.base : code == VX_TRIM ? b.trim : code >= VX_FLOOR && code != VX_TANK ? b.in : b.wall;
            fxVoxel(c.org() + V(b.x + x + .5f, y + .5f, b.z + z + .5f), from, 0, k, true, stride); }
    }
    return n;
}

static void carve(Chunk& c, const Blast& e, bool live) {
    const float q = 1.f / 64; v3 o = c.org(); float bx = e.x * q - o.x, by = e.y * q, bz = e.z * q - o.z, r = e.r * q, rm = r * 1.1f;
    if (bx < -rm || bz < -rm || bx > CS + rm || bz > CS + rm) return;
    v3 from = o + V(bx, by, bz);
    for (int i = 0; i < c.np; i++) {
        Prop& p = c.p[i]; if (!p.alive) continue;
        float dx = p.x - bx, dz = p.z - bz, dy = by - .7f; if (dx * dx + dz * dz + dy * dy > r * r) continue;
        p.alive = false; c.dirty = true;
        if (live) { v3 w = o + V(p.x, .7f, p.z); fxProp(p, w, from); if (p.type == PR_CAR) queueBlast(w, 5.2f, .12f + .02f * i, 1); if (p.type == PR_BARREL) queueBlast(w, 4.f, .08f + .02f * i, 1); }
    }
    for (int bi = 0; bi < c.nb; bi++) {
        Building& b = c.b[bi]; if (b.gone) continue;
        int x0 = imax(b.x, (int)floorf(bx - rm)), x1 = imin(b.x + b.w - 1, (int)floorf(bx + rm));
        int z0 = imax(b.z, (int)floorf(bz - rm)), z1 = imin(b.z + b.d - 1, (int)floorf(bz + rm));
        int y0 = imax(0, (int)floorf(by - rm)), y1 = imin(b.h - 1, (int)floorf(by + rm));
        int n = 0; bool tank = false;
        for (int y = y0; y <= y1; y++) for (int z = z0; z <= z1; z++) for (int x = x0; x <= x1; x++) {
            u8& v = c.vox[vi(x, y, z)]; if (!v) continue;
            float dx = x + .5f - bx, dy = y + .5f - by, dz = z + .5f - bz, d2 = dx * dx + dy * dy + dz * dz;
            float rr = r * (.8f + .3f * (hash3(x + c.cx * 64, y, z + c.cz * 64) & 255) * (1.f / 255)); if (d2 > rr * rr) continue;
            u8 code = v & 7; if (code == VX_TANK) tank = true;
            v = 0; b.now[y / STOREY]--; b.cells--; n++;
            if (live) { Ink k = code == VX_BASE ? b.base : code == VX_TRIM ? b.trim : code >= VX_FLOOR && code != VX_TANK ? b.in : b.wall; fxVoxel(o + V(x + .5f, y + .5f, z + .5f), from, r, k, false, r > 7 ? 2 : 1); }
        }
        if (!n) continue;
        b.damaged = true; c.dirty = true;
        if (live) onFreed(n, from, false);
        v3 mid = o + V(b.x + b.w * .5f, by, b.z + b.d * .5f);
        if (tank && !b.boom) { b.boom = true; if (live) queueBlast(o + V(b.x + b.w * .5f, b.h * .4f, b.z + b.d * .5f), b.w * .9f + 2.5f, .16f, 1); }
        // A storey that lost most of its structure cannot carry what is above it.
        int drop = 0;
        for (int s = 0; s < CH / STOREY - 1; s++) if (b.orig[s] && b.now[s] < b.orig[s] * .55f && (s + 1) * STOREY < b.h) { drop += dropCells(c, b, bi, mid, live, (s + 1) * STOREY, false); break; }
        // Anything no longer connected to the ground falls too.
        if (b.cells > 0) {
            memset(sVis, 0, sizeof sVis); int qh = 0, qt = 0;
            for (int z = 0; z < b.d; z++) for (int x = 0; x < b.w; x++) if (c.vox[vi(b.x + x, 0, b.z + z)]) { int k = x + z * BMAX; sVis[k] = 1; sQueue[qt++] = k; }
            while (qh < qt) {
                int k = sQueue[qh++], x = k % BMAX, z = (k / BMAX) % BMAX, y = k / (BMAX * BMAX);
                auto go = [&](int X, int Y, int Z) { if (X < 0 || Z < 0 || Y < 0 || X >= b.w || Z >= b.d || Y >= b.h) return; int m = X + Z * BMAX + Y * BMAX * BMAX; if (sVis[m] || !c.vox[vi(b.x + X, Y, b.z + Z)]) return; sVis[m] = 1; sQueue[qt++] = m; };
                go(x + 1, y, z); go(x - 1, y, z); go(x, y + 1, z); go(x, y - 1, z); go(x, y, z + 1); go(x, y, z - 1);
            }
            if (qt < b.cells) drop += dropCells(c, b, bi, mid, live, 0, true);
        }
        if (drop && live) onFreed(drop, mid, drop > 60);
        if (b.cells <= 0) b.gone = true;
    }
}

static Blast logBlast(v3 p, float r) {
    Blast b = {(i32)lroundf(p.x * 64), (i32)lroundf(p.y * 64), (i32)lroundf(p.z * 64), (u32)lroundf(r * 64)};
    gLog[gLogN % LOGN] = b; gLogN++; return b;
}
static void applyBlast(const Blast& b) {
    float x = b.x / 64.f, z = b.z / 64.f, r = b.r / 64.f * 1.1f + 1;
    for (int cz = ci(z - r); cz <= ci(z + r); cz++) for (int cx = ci(x - r); cx <= ci(x + r); cx++) if (Chunk* c = chunkAt(cx, cz)) carve(*c, b, true);
}

// ---- construction helpers ---------------------------------------------------------------------
static const Ink WALLS[] = {
    {0, 18, 66, 0}, {0, 150, 0, 0}, {52, 0, 30, 0}, {0, 200, 105, 0}, {96, 0, 0, 0}, {0, 0, 150, 0}, {20, 92, 0, 0}, {130, 0, 74, 0}, {0, 60, 20, 0}, {8, 8, 8, 0}};
struct Gen {
    Chunk& c; Rng r;
    void bound(Feature& f, float a0, float a1, float hw) {      // along dir from a0..a1, half width hw
        float ux = DX[f.dir], uz = DZ[f.dir], X0 = f.x + ux * a0, X1 = f.x + ux * a1, Z0 = f.z + uz * a0, Z1 = f.z + uz * a1;
        f.x0 = fminf(X0, X1) - fabsf(uz) * hw; f.x1 = fmaxf(X0, X1) + fabsf(uz) * hw; f.z0 = fminf(Z0, Z1) - fabsf(ux) * hw; f.z1 = fmaxf(Z0, Z1) + fabsf(ux) * hw;
    }
    Feature* add(int type, float x, float z, int dir) {
        if (c.nf >= 28) return nullptr; Feature& f = c.f[c.nf++]; f = {}; f.type = type; f.dir = dir & 3; f.x = x; f.z = z; f.col = ink(0, .55f, .1f, MAT_WOOD); return &f;
    }
    void seg(v3 a, v3 b, int kind) { if (c.ns < 96) c.s[c.ns++] = {a + c.org(), b + c.org(), (u8)kind}; }
    void wedge(float x, float z, int dir, float len, float hw, float h, float y0 = 0, bool stair = false) {
        if (Feature* f = add(F_WEDGE, x, z, dir)) { f->len = len; f->hw = hw; f->h = h; f->y0 = y0; bound(*f, 0, len, hw); if (stair) f->col = ink(.12f, .05f, .05f, MAT_STAIR); }
    }
    void curve(float x, float z, int dir, float rad, float hw, float h, float y0 = 0) {
        if (Feature* f = add(F_CURVE, x, z, dir)) { f->r = rad; f->h = h; f->hw = hw; f->y0 = y0; f->len = sqrtf(2 * rad * h - h * h); bound(*f, 0, f->len, hw); f->col = ink(0, .1f, .75f, MAT_WOOD); }
    }
    void qp(float x, float z, int dir, float hw, float rad, float deck) {
        if (Feature* f = add(F_QP, x, z, dir)) {
            f->r = rad; f->hw = hw; f->len = rad + deck; bound(*f, 0, rad + deck, hw);
            float ux = DX[dir & 3], uz = DZ[dir & 3]; v3 m = V(x + ux * rad, rad + .06f, z + uz * rad), s = V(uz, 0, -ux) * hw; seg(m - s, m + s, SEG_COPING);
        }
    }
    void box(float x, float z, float hx, float hz, float h, Ink col, bool grind = true) {
        if (Feature* f = add(F_BOX, x, z, 0)) {
            f->h = h; f->len = hx; f->hw = hz; f->x0 = x - hx; f->x1 = x + hx; f->z0 = z - hz; f->z1 = z + hz; f->col = col;
            if (grind) { v3 a = V(x - hx, h, z - hz), b = V(x + hx, h, z - hz), d = V(x - hx, h, z + hz), e = V(x + hx, h, z + hz); if (hz > 1) { seg(a, d, SEG_LEDGE); seg(b, e, SEG_LEDGE); } if (hx > 1) { seg(a, b, SEG_LEDGE); seg(d, e, SEG_LEDGE); } }
        }
    }
    void pyr(float x, float z, float hx, float hz, float h, float run) {
        if (Feature* f = add(F_PYR, x, z, 0)) { f->len = hx; f->hw = hz; f->h = h; f->r = run; f->x0 = x - hx; f->x1 = x + hx; f->z0 = z - hz; f->z1 = z + hz; f->col = ink(0, .62f, .3f, MAT_WOOD); }
    }
    void pool(float x, float z, float hx, float hz, float rc, float rad) {
        if (Feature* f = add(F_POOL, x, z, 0)) {
            f->len = hx; f->hw = hz; f->h = rc; f->r = rad; f->x0 = x - hx; f->x1 = x + hx; f->z0 = z - hz; f->z1 = z + hz; f->col = ink(0, .02f, .3f, MAT_FLAT);
            v3 prev = {}; for (int i = 0; i <= 28; i++) { v3 p = ring(*f, i % 28, 28, 0); p.y = .06f; if (i) seg(prev, p, SEG_COPING); prev = p; }
        }
    }
    static v3 ring(const Feature& f, int i, int n, float in) {   // i-th point of the rounded rect, inset by `in`
        int per = n / 4, q = i / per, k = i % per; float a = (q + k / (float)(per - 1)) * PI * .5f, rc = f.h;
        float sx = q == 0 || q == 3 ? 1 : -1, sz = q < 2 ? 1 : -1;
        return V(f.x + sx * (f.len - rc) + cosf(a) * (rc - in), 0, f.z + sz * (f.hw - rc) + sinf(a) * (rc - in));
    }
    void rail(float x0, float y0, float z0, float x1, float y1, float z1, int kind = SEG_RAIL) { seg(V(x0, y0, z0), V(x1, y1, z1), kind); }
    void prop(int type, float x, float z, float yaw = 0) { if (c.np < 40) c.p[c.np++] = {(u8)type, (u8)r.i(0, 255), true, x, z, yaw}; }

    void bld(int x, int z, int w, int d, int h, int tank = 0) {
        if (c.nb >= 10) return; w = imin(w, BMAX); d = imin(d, BMAX); h = imin(h, CH - 1); int bi = c.nb++; Building& b = c.b[bi]; memset(&b, 0, sizeof b);
        b.x = x; b.z = z; b.w = w; b.d = d; b.h = h; b.h1 = h; b.tank = tank;
        if (!tank && h > 20 && w > 11 && d > 11 && r.p(.6f)) { b.inset = r.i(2, 3); b.h1 = (h * r.i(5, 7) / 10) / STOREY * STOREY; }
        if (!tank) b.h = (h / STOREY) * STOREY;
        int k = r.i(0, 9); b.wall = WALLS[k]; b.wmat = r.p(.7f) ? MAT_WINDOW : MAT_BRICK; b.wall.m = b.wmat;
        b.base = WALLS[(k + r.i(1, 8)) % 10]; b.base.m = MAT_SHOP; b.trim = ink(.72f, 0, .1f); if (r.p(.4f)) b.trim = ink(0, .85f, 0);
        b.in = r.p(.5f) ? ink(0, .9f, .25f, MAT_FLOOR) : ink(0, .15f, .85f, MAT_FLOOR);
        if (tank) b.wall = ink(0, .55f, .95f, MAT_FLAT);
        for (int y = 0; y < b.h; y++) for (int zz = 0; zz < d; zz++) for (int xx = 0; xx < w; xx++) { u8 s = shapeAt(b, xx, y, zz); if (s) { c.vox[vi(x + xx, y, z + zz)] = s | (bi << 3); b.orig[y / STOREY]++; b.cells++; } }
        memcpy(b.now, b.orig, sizeof b.now); c.topY = fmaxf(c.topY, b.h);
        if (!tank) { float t = b.h + .04f; int i = b.h1 < b.h ? b.inset : 0; float X0 = x + i, X1 = x + w - i, Z0 = z + i, Z1 = z + d - i; seg(V(X0, t, Z0), V(X1, t, Z0), SEG_ROOF); seg(V(X0, t, Z1), V(X1, t, Z1), SEG_ROOF); seg(V(X0, t, Z0), V(X0, t, Z1), SEG_ROOF); seg(V(X1, t, Z0), V(X1, t, Z1), SEG_ROOF); }
    }
};

enum { T_START, T_TOWERS, T_PLAZA, T_BOWL, T_DITCH, T_ROOFS, T_DEPOT, T_MEGA, T_SPIRE, T_CARPARK, T_COUNT };

static int districtOf(int cx, int cz) {
    if (abs(cx) <= 1 && abs(cz) <= 1) return 0;
    return hash3(floordiv(cx + 1, 4), 7, floordiv(cz + 1, 4) + (int)(gSeed & 1023)) % 5;
}
static bool pipeRow(int cz) { return cz == 1 || (cz && (hash3(cz, 77, gSeed) % 3) == 0); }

static void fillPark(Gen& g, float x, float z) {       // fills a ~18 m square lot with something to skate
    switch (g.r.i(0, 4)) {
    case 0: g.box(x - 3, z, .6f, 6, .6f, ink(.1f, .8f, 0)); g.curve(x + 4, z - 6, 0, 4.5f, 2, 1.3f); g.rail(x + 4, .9f, z, x + 4, .9f, z + 8); break;
    case 1: g.pyr(x, z, 6, 6, 1.4f, 3); g.rail(x, 2.0f, z - 4.5f, x, 2.0f, z + 4.5f); break;
    case 2: g.qp(x, z + 3, 0, 7, 2.8f, 2); g.qp(x, z - 3, 2, 7, 2.8f, 2); break;
    case 3: g.wedge(x, z - 8, 0, 6, 2.2f, 2); g.wedge(x, z + 8, 2, 6, 2.2f, 2); g.prop(PR_CAR, x - .1f, z, PI / 2); break;
    default: g.rail(x - 4, .55f, z - 7, x - 4, .55f, z + 7); g.rail(x + 4, .9f, z - 7, x + 4, .5f, z + 7); g.box(x, z, .7f, 4, .5f, ink(0, .1f, .8f)); g.prop(PR_BARREL, x + 7, z); break;
    }
}

static void layout(Chunk& c) {
    Gen g{c, Rng(hash3(c.cx, 1234 + (int)gSeed, c.cz))}; Rng& r = g.r; Ink led = ink(.08f, .85f, 0), cc = ink(.14f, .04f, .04f);
    switch (c.type) {
    case T_START:
        g.curve(32, 17, 0, 5, 2.4f, 1.25f); g.pyr(32, 31, 6, 5.5f, 1.4f, 2.6f); g.rail(32, 2.05f, 27.5f, 32, 2.05f, 34.5f);
        g.qp(32, 47, 0, 13, 3.2f, 2.6f); g.qp(16, 32, 3, 9, 3.0f, 2.4f);
        g.box(43, 29, .6f, 6, .6f, led); g.box(39.5f, 18, .6f, 3.5f, .5f, led); g.rail(23.5f, .7f, 22, 23.5f, .7f, 37);
        g.bld(9, 9, 12, 10, 16); g.bld(43, 9, 12, 10, 24); g.bld(47, 45, 8, 8, 9, 1); g.prop(PR_BARREL, 45.5f, 41); g.prop(PR_BARREL, 10, 45); g.prop(PR_CONE, 28, 14); g.prop(PR_CONE, 36, 14);
        c.peds = 5; break;
    case T_TOWERS: {
        int skip = r.i(0, 5);
        for (int i = 0; i < 4; i++) { int x = i & 1 ? 35 : 9, z = i & 2 ? 35 : 9; if (i == skip) { fillPark(g, x + 10, z + 10); continue; } int w = r.i(15, 20), d = r.i(15, 20); g.bld(x + (i & 1 ? 0 : 20 - w), z + (i & 2 ? 0 : 20 - d), w, d, r.i(4, 11) * STOREY); }
        g.rail(32, .7f, 13, 32, .7f, 26); g.curve(32, 38, 0, 5, 2, 1.4f); g.prop(PR_BARREL, 30.2f, 32); g.prop(PR_BIN, 33.8f, 30); c.peds = 3; break; }
    case T_PLAZA:
        g.box(32, 38, 12, 8, 1.4f, cc); g.wedge(32, 25, 0, 5, 6, 1.4f, 0, true); g.wedge(32, 51, 2, 5, 6, 1.4f, 0, true);
        g.rail(25.4f, 2.0f, 30.2f, 25.4f, .7f, 24.6f); g.rail(38.6f, 2.0f, 30.2f, 38.6f, .7f, 24.6f);
        g.bld(30, 36, 4, 4, 9 + r.i(0, 8)); g.box(14, 24, .7f, 7, .6f, led); g.box(50, 24, .7f, 7, .6f, led); g.pyr(32, 15, 5, 4, 1.2f, 2);
        g.bld(10, 44, 9, 9, 8); g.bld(46, 44, 9, 9, 8); g.prop(PR_BENCH, 20, 14); g.prop(PR_BENCH, 44, 14, PI); g.prop(PR_TREE, 12, 14); g.prop(PR_TREE, 52, 14); c.peds = 6; break;
    case T_BOWL:
        g.pool(32, 34, 15, 12, 7, 3.1f); g.qp(32, 14, 2, 10, 2.6f, 2); g.rail(14, .7f, 24, 14, .7f, 44); g.rail(50, .7f, 24, 50, .7f, 44);
        g.bld(10, 48, 8, 7, 8); g.curve(20, 12, 3, 5, 2, 1.4f); g.prop(PR_TREE, 53, 53); g.prop(PR_TREE, 11, 11); g.prop(PR_BARREL, 53, 12); c.peds = 5; break;
    case T_DITCH:
        g.pool(32, 32, 7.5f, 22, 6, 3.2f); g.bld(9, 10, 13, 18, r.i(3, 9) * STOREY); g.bld(9, 34, 13, 18, r.i(3, 9) * STOREY);
        g.bld(42, 10, 13, 20, r.i(3, 9) * STOREY); g.bld(42, 36, 13, 16, r.i(2, 6) * STOREY); c.peds = 2; break;
    case T_ROOFS:
        g.bld(10, 26, 18, 18, 4); g.wedge(19, 14, 0, 12, 2.6f, 4); g.bld(38, 26, 17, 18, 4); g.curve(23.4f, 35, 1, 5, 2.6f, 1.6f, 4);
        g.wedge(46, 14, 0, 12, 2.6f, 4); g.box(32.5f, 12, 4, .6f, .6f, led); g.bld(28, 47, 12, 8, 12); g.rail(33, .7f, 24, 33, .7f, 44); g.prop(PR_BARREL, 32, 20); c.peds = 2; break;
    case T_DEPOT:
        g.bld(10, 10, 9, 9, 10, 1); g.bld(24, 10, 9, 9, 13, 1); g.bld(10, 24, 9, 9, 8, 1); g.bld(40, 10, 15, 22, 12);
        g.qp(32, 48, 0, 12, 3, 2.4f); g.curve(29, 30, 0, 5, 2.4f, 1.5f); g.rail(22, .8f, 24, 22, .8f, 40); g.box(12, 44, .7f, 7, .6f, led);
        for (int i = 0; i < 5; i++) g.prop(PR_BARREL, 38.f - (i % 3) * 1.4f, 34.f + (i / 3) * 1.4f); c.peds = 1; break;
    case T_MEGA:
        g.wedge(32, 10, 0, 22, 4, 9); g.bld(26, 46, 13, 9, 8); g.bld(9, 12, 14, 16, r.i(3, 8) * STOREY); g.bld(43, 12, 12, 16, r.i(3, 8) * STOREY);
        g.rail(27.4f, .9f, 12, 27.4f, 9.4f, 31.5f); g.box(14, 42, .7f, 8, .6f, led); g.pyr(48, 42, 5, 5, 1.4f, 2.4f); c.peds = 2; break;
    case T_SPIRE:
        g.bld(20, 20, 24, 24, 44); g.qp(32, 14, 2, 9, 2.6f, 2.2f); g.box(12, 32, .7f, 9, .6f, led); g.box(52, 32, .7f, 9, .6f, led); g.curve(32, 48, 2, 5, 2.4f, 1.4f);
        g.prop(PR_TREE, 11, 11); g.prop(PR_TREE, 53, 11); g.prop(PR_TREE, 11, 53); g.prop(PR_TREE, 53, 53); c.peds = 4; break;
    case T_CARPARK:
        for (int i = 0; i < 16; i++) if (r.p(.78f)) g.prop(PR_CAR, 14.f + (i % 8) * 5.1f, i < 8 ? 24 : 40, r.p(.5f) ? 0 : PI);
        g.curve(32, 14, 0, 5, 2.6f, 1.5f); g.curve(32, 51, 2, 5, 2.6f, 1.5f); g.rail(20, .7f, 32, 44, .7f, 32); g.bld(10, 45, 10, 9, 8); c.peds = 2; break;
    }
    // Streets. The road centre line is the chunk border; each chunk owns the half inside it.
    for (int i = 0; i < 5; i++) if (r.p(.42f)) { float t = 12.f + i * 9.5f; int s = r.i(0, 3); if (s == 0 && pipeRow(c.cz)) s = 2; if (s < 2) g.prop(PR_CAR, s == 0 ? t : 4.7f, s == 0 ? 4.7f : t, s == 0 ? PI / 2 : 0); else g.prop(PR_CAR, s == 2 ? t : 59.3f, s == 2 ? 59.3f : t, s == 2 ? PI / 2 : 0); }
    g.prop(PR_LAMP, 7, 20); g.prop(PR_LAMP, 57, 44); g.prop(PR_LAMP, 20, 57); g.prop(PR_LAMP, 44, 7);
    if (r.p(.6f)) g.prop(PR_TREE, 7.4f, 34); if (r.p(.6f)) g.prop(PR_TREE, 56.6f, 28); if (r.p(.5f)) g.prop(PR_BIN, 7.4f, 48); if (r.p(.4f)) g.prop(PR_CONE, r.r(10, 54), 3);
    if (pipeRow(c.cz)) { g.rail(0, 4.2f, 2, 64, 4.2f, 2, SEG_PIPE); if ((hash3(c.cx, 5, c.cz) & 1) == 0 || c.cz == 1) g.wedge(18, 2, 1, 6, 1.5f, 2.6f); }
    c.hasLeak = c.type != T_START && r.p(.55f);
    if (c.hasLeak) {
        if (c.nb && r.p(.7f)) { Building& b = c.b[r.i(0, c.nb - 1)]; c.leak = c.org() + V(b.x + b.w * .5f, b.h + 1.3f, b.z + b.d * .5f); }
        else c.leak = c.org() + V(r.r(14, 50), r.r(4, 8), r.r(14, 50));
    }
}

static const u8 PICK[5][12] = {
    {T_TOWERS, T_PLAZA, T_BOWL, T_DITCH, T_ROOFS, T_DEPOT, T_MEGA, T_SPIRE, T_CARPARK, T_TOWERS, T_PLAZA, T_DITCH},
    {T_BOWL, T_PLAZA, T_BOWL, T_DITCH, T_ROOFS, T_CARPARK, T_MEGA, T_PLAZA, T_BOWL, T_TOWERS, T_DEPOT, T_DITCH},
    {T_DEPOT, T_DEPOT, T_CARPARK, T_ROOFS, T_ROOFS, T_DEPOT, T_MEGA, T_BOWL, T_CARPARK, T_TOWERS, T_PLAZA, T_DITCH},
    {T_TOWERS, T_SPIRE, T_TOWERS, T_DITCH, T_TOWERS, T_ROOFS, T_MEGA, T_SPIRE, T_PLAZA, T_TOWERS, T_BOWL, T_DITCH},
    {T_ROOFS, T_MEGA, T_ROOFS, T_DITCH, T_MEGA, T_DEPOT, T_ROOFS, T_PLAZA, T_CARPARK, T_TOWERS, T_BOWL, T_ROOFS}};

static void buildMesh(Chunk& c);                // mesh.h

static void genChunk(Chunk& c, int cx, int cz) {
    u32 vao = c.vao, vbo = c.vbo; c.used = true; c.cx = cx; c.cz = cz; c.vao = vao; c.vbo = vbo; c.nf = c.ns = c.np = c.nb = 0; c.peds = 0; c.born = gTime; c.topY = 7; c.nQuads = 0; c.hasLeak = false;
    memset(c.vox, 0, sizeof c.vox);
    c.district = districtOf(cx, cz); c.type = cx == 0 && cz == 0 ? T_START : PICK[c.district][hash3(cx, 99 + (int)gSeed, cz) % 12];
    if (cx == 0 && cz == 1) c.type = T_TOWERS;   // the first thing you see past the park should be tall
    if (cx == 1 && cz == 0) c.type = T_BOWL;
    layout(c);
    for (int i = imax(0, gLogN - LOGN); i < gLogN; i++) carve(c, gLog[i % LOGN], false);
    for (int z = 0; z < CS; z++) for (int x = 0; x < CS; x++) {
        float h = 0; Surf s; bool pool = false;
        for (int i = 0; i < c.nf; i++) if (c.f[i].y0 == 0 && featEval(c.f[i], x + .5f, z + .5f, s)) { if (s.kind == SK_POOL) { h = s.h; pool = true; } else if (!pool) h = fmaxf(h, s.h); }
        c.hf[x + z * CS] = (i16)(h * 256);
    }
    gMap[cx & 31][cz & 31] = &c; gLoaded++; gGenTotal++; c.dirty = true;
}
static void onChunkIn(Chunk& c); static void onChunkOut(Chunk& c);
static void dropChunk(Chunk& c) { onChunkOut(c); if (gMap[c.cx & 31][c.cz & 31] == &c) gMap[c.cx & 31][c.cz & 31] = nullptr; c.used = false; gLoaded--; }
static void resetWorld(u32 seed) { for (auto& c : gChunks) if (c.used) dropChunk(c); gSeed = seed; gLogN = 0; }

// One chunk of work per frame, nearest-and-ahead first. This is why it never hitches and never loads "the map".
static void streamWorld(v3 at, v3 ahead, int budget) {
    int px = ci(at.x), pz = ci(at.z), rad = gRadius;
    for (auto& c : gChunks) if (c.used) { int dx = c.cx - px, dz = c.cz - pz; if (imax(abs(dx), abs(dz)) > rad + 1) dropChunk(c); }
    ahead = normOr(flat(ahead), V(0, 0, 1));
    while (budget-- > 0) {
        float best = 1e9f; int bx = 0, bz = 0;
        for (int dz = -rad; dz <= rad; dz++) for (int dx = -rad; dx <= rad; dx++) {
            if (dx * dx + dz * dz > (rad + .4f) * (rad + .4f) || chunkAt(px + dx, pz + dz)) continue;
            float s = sqrtf(dx * dx + dz * dz) - .8f * (dx * ahead.x + dz * ahead.z) / (1 + sqrtf(dx * dx + dz * dz)); if (s < best) { best = s; bx = px + dx; bz = pz + dz; }
        }
        if (best > 1e8f) break;
        Chunk* slot = nullptr; for (auto& c : gChunks) if (!c.used) { slot = &c; break; }
        if (!slot) { float far = -1; for (auto& c : gChunks) { float d = hypotf(c.cx - px, c.cz - pz); if (d > far) { far = d; slot = &c; } } dropChunk(*slot); }
        genChunk(*slot, bx, bz); buildMesh(*slot); onChunkIn(*slot);
    }
    int re = 2; while (re--) {                    // re-mesh what was damaged, closest first
        Chunk* w = nullptr; float bd = 1e9f; for (auto& c : gChunks) if (c.used && c.dirty) { float d = hypotf(c.cx + .5f - at.x / CS, c.cz + .5f - at.z / CS); if (d < bd) { bd = d; w = &c; } }
        if (!w) break; buildMesh(*w);
    }
}

// Straight-line test against buildings, for cameras and drones.
static float rayVox(v3 a, v3 b) {
    v3 d = b - a; float L = len(d); int n = (int)(L * 2.5f) + 1; for (int i = 1; i <= n; i++) if (solidAt(a + d * (i / (float)n))) return (i - 1) / (float)n; return 1;
}
