// mesh.h - turns a chunk into one vertex buffer. Intact buildings cost a handful of quads;
// only damaged ones pay for a greedy-meshed voxel pass, so destruction adds detail where you made it.
#pragma once
#include "world.h"

constexpr int MAXQ = 30000;
static Vtx sV[MAXQ * 4]; static int sQ = 0;

static inline Vtx vtx(v3 p, v3 n, Ink c) { return {(i16)lroundf(p.x * 256), (i16)lroundf(p.y * 256), (i16)lroundf(p.z * 256), 0, (i8)(n.x * 127), (i8)(n.y * 127), (i8)(n.z * 127), 0, c}; }
static void quad4(v3 a, v3 b, v3 c, v3 d, v3 na, v3 nb, v3 nc, v3 nd, Ink k) {
    if (sQ >= MAXQ) return; Vtx* v = sV + sQ++ * 4; v[0] = vtx(a, na, k); v[1] = vtx(b, nb, k); v[2] = vtx(c, nc, k); v[3] = vtx(d, nd, k);
}
static void quad(v3 a, v3 b, v3 c, v3 d, v3 n, Ink k) { quad4(a, b, c, d, n, n, n, n, k); }

static void mBox(v3 c, v3 h, float yaw, Ink k, float taper = 1) {       // taper shrinks the top, for car cabins
    float cs = cosf(yaw), sn = sinf(yaw); v3 p[8];
    for (int i = 0; i < 8; i++) { float t = i & 2 ? taper : 1, x = (i & 1 ? h.x : -h.x) * t, y = i & 2 ? h.y : -h.y, z = (i & 4 ? h.z : -h.z) * t; p[i] = c + V(x * cs + z * sn, y, -x * sn + z * cs); }
    v3 X = V(cs, 0, -sn), Z = V(sn, 0, cs);
    quad(p[1], p[3], p[7], p[5], X, k); quad(p[0], p[2], p[6], p[4], -X, k); quad(p[4], p[5], p[7], p[6], Z, k); quad(p[0], p[1], p[3], p[2], -Z, k); quad(p[2], p[3], p[7], p[6], V(0, 1, 0), k);
}
static void mTube(v3 a, v3 b, float ra, float rb, int n, Ink k, bool cap = false) {
    v3 d = norm(b - a), s = norm(cross(fabsf(d.y) > .9f ? V(1, 0, 0) : V(0, 1, 0), d)), t = cross(d, s);
    for (int i = 0; i < n; i++) {
        float u = TAU * i / n, w = TAU * (i + 1) / n; v3 n0 = s * cosf(u) + t * sinf(u), n1 = s * cosf(w) + t * sinf(w);
        quad4(a + n0 * ra, a + n1 * ra, b + n1 * rb, b + n0 * rb, n0, n1, n1, n0, k); if (cap) quad(b, b + n0 * rb, b + n1 * rb, b, d, k);
    }
}
static void mBlob(v3 c, float r, float sy, Ink k, u32 seed) {
    const int N = 7, M = 5; v3 p[M + 1][N + 1];
    for (int j = 0; j <= M; j++) for (int i = 0; i <= N; i++) { float a = TAU * (i % N) / N, b = PI * j / M; float w = 1 + .14f * ((hash3(i % N, j == 0 || j == M ? j * 99 : j, seed) & 255) / 128.f - 1); p[j][i] = V(sinf(b) * cosf(a), cosf(b), sinf(b) * sinf(a)) * w; }
    for (int j = 0; j < M; j++) for (int i = 0; i < N; i++) { v3 a = p[j][i], b = p[j][i + 1], d = p[j + 1][i + 1], e = p[j + 1][i]; auto P = [&](v3 q) { return c + V(q.x * r, q.y * r * sy, q.z * r); }; quad4(P(a), P(b), P(d), P(e), norm(a), norm(b), norm(d), norm(e), k); }
}

static void mFeature(const Feature& f) {
    v3 U = V(DX[f.dir], 0, DZ[f.dir]), W = V(U.z, 0, -U.x), o = V(f.x, f.y0, f.z), Y = V(0, 1, 0);
    auto P = [&](float u, float w, float h) { return o + U * u + W * w + Y * h; };
    Ink side = ink(.55f, 0, .1f, MAT_FLAT);
    switch (f.type) {
    case F_WEDGE: {
        v3 n = norm(Y * f.len - U * f.h); quad(P(0, -f.hw, 0), P(0, f.hw, 0), P(f.len, f.hw, f.h), P(f.len, -f.hw, f.h), n, f.col);
        for (float s = -1; s < 2; s += 2) quad(P(0, s * f.hw, 0), P(f.len, s * f.hw, 0), P(f.len, s * f.hw, f.h), P(0, s * f.hw, 0), W * s, side);
        quad(P(f.len, -f.hw, 0), P(f.len, f.hw, 0), P(f.len, f.hw, f.h), P(f.len, -f.hw, f.h), U, side); break; }
    case F_CURVE: case F_QP: {
        bool qp = f.type == F_QP; float amax = qp ? PI * .5f : acosf(1 - f.h / f.r); int N = qp ? 10 : 6;
        for (int i = 0; i < N; i++) {
            float a = amax * i / N, b = amax * (i + 1) / N, u0 = f.r * sinf(a), u1 = f.r * sinf(b), h0 = f.r * (1 - cosf(a)), h1 = f.r * (1 - cosf(b));
            v3 n0 = Y * cosf(a) - U * sinf(a), n1 = Y * cosf(b) - U * sinf(b);
            quad4(P(u0, -f.hw, h0), P(u0, f.hw, h0), P(u1, f.hw, h1), P(u1, -f.hw, h1), n0, n0, n1, n1, f.col);
            for (float s = -1; s < 2; s += 2) quad(P(u0, s * f.hw, 0), P(u1, s * f.hw, 0), P(u1, s * f.hw, h1), P(u0, s * f.hw, h0), W * s, side);
        }
        float e = qp ? f.len : f.r * sinf(amax), h = qp ? f.r : f.h;
        if (qp) { quad(P(f.r, -f.hw, h), P(f.r, f.hw, h), P(e, f.hw, h), P(e, -f.hw, h), Y, ink(.1f, .3f, .05f, MAT_WOOD)); for (float s = -1; s < 2; s += 2) quad(P(f.r, s * f.hw, 0), P(e, s * f.hw, 0), P(e, s * f.hw, h), P(f.r, s * f.hw, h), W * s, side); }
        quad(P(e, -f.hw, 0), P(e, f.hw, 0), P(e, f.hw, h), P(e, -f.hw, h), U, side); break; }
    case F_BOX: { Ink top = f.col, sd = mixInk(f.col, ink(.6f, .1f, .2f), .5f); v3 c = V(f.x, f.y0 + f.h * .5f, f.z); mBox(c, V(f.len, f.h * .5f, f.hw), 0, sd); quad(c + V(-f.len, f.h * .5f + .01f, -f.hw), c + V(f.len, f.h * .5f + .01f, -f.hw), c + V(f.len, f.h * .5f + .01f, f.hw), c + V(-f.len, f.h * .5f + .01f, f.hw), Y, top); break; }
    case F_PYR: {
        float X = f.len, Z = f.hw, x = X - f.r, z = Z - f.r, h = f.h; auto Q = [&](float a, float y, float b) { return V(f.x + a, f.y0 + y, f.z + b); }; float s = h / f.r;
        quad(Q(-X, 0, -Z), Q(X, 0, -Z), Q(x, h, -z), Q(-x, h, -z), norm(V(0, 1, -s)), f.col); quad(Q(-X, 0, Z), Q(X, 0, Z), Q(x, h, z), Q(-x, h, z), norm(V(0, 1, s)), f.col);
        quad(Q(-X, 0, -Z), Q(-X, 0, Z), Q(-x, h, z), Q(-x, h, -z), norm(V(-s, 1, 0)), f.col); quad(Q(X, 0, -Z), Q(X, 0, Z), Q(x, h, z), Q(x, h, -z), norm(V(s, 1, 0)), f.col);
        quad(Q(-x, h, -z), Q(x, h, -z), Q(x, h, z), Q(-x, h, z), Y, mixInk(f.col, ink(0, .9f, 0, MAT_WOOD), .5f)); break; }
    case F_POOL: {
        const int N = 28, M = 8; v3 C = V(f.x, -f.r, f.z); Ink lip = ink(.05f, .75f, 0), grd = ink(.1f, .08f, .02f, MAT_FLAT);
        for (int i = 0; i < N; i++) {
            v3 p0 = Gen::ring(f, i, N, 0), p1 = Gen::ring(f, (i + 1) % N, N, 0); int per = N / 4;
            v3 q0 = Gen::ring(f, i, N, 1), q1 = Gen::ring(f, (i + 1) % N, N, 1), g0 = norm(q0 - p0), g1 = norm(q1 - p1);
            for (int k = 0; k < M; k++) {
                float a = PI * .5f * k / M, b = PI * .5f * (k + 1) / M; auto at = [&](v3 p, v3 g, float t) { return p + g * (f.r * (1 - cosf(t))) + V(0, -f.r * sinf(t), 0); };
                quad4(at(p0, g0, a), at(p1, g1, a), at(p1, g1, b), at(p0, g0, b), g0 * cosf(a) + Y * sinf(a), g1 * cosf(a) + Y * sinf(a), g1 * cosf(b) + Y * sinf(b), g0 * cosf(b) + Y * sinf(b), k == 0 ? lip : f.col);
            }
            v3 b0 = p0 + g0 * f.r, b1 = p1 + g1 * f.r; b0.y = b1.y = -f.r; quad(C, b0, b1, C, Y, f.col);
            if (i % per != per - 1) { int q = i / per; v3 cor = V(f.x + (q == 0 || q == 3 ? f.len : -f.len), 0, f.z + (q < 2 ? f.hw : -f.hw)); quad(cor, p0, p1, cor, Y, grd); }
        }
        break; }
    }
}

static void mProp(const Prop& p) {
    v3 o = V(p.x, 0, p.z); Rng r(p.var * 7919 + 13); Ink dark = ink(.88f, 0, .1f);
    float cs = cosf(p.yaw), sn = sinf(p.yaw); auto L = [&](float x, float y, float z) { return o + V(x * cs + z * sn, y, -x * sn + z * cs); };
    switch (p.type) {
    case PR_CAR: {
        Ink body = WALLS[1 + p.var % 7]; body.m = 0; body.k /= 2; bool van = p.var % 5 == 0;
        mBox(L(0, .62f, 0), V(.95f, .32f, 2.2f), p.yaw, body); mBox(L(0, van ? 1.35f : 1.2f, van ? -.2f : -.15f), V(.86f, van ? .45f : .3f, van ? 1.8f : 1.15f), p.yaw, ink(.78f, .1f, .1f), .82f);
        for (int i = 0; i < 4; i++) { float x = i & 1 ? .98f : -.98f, z = i & 2 ? 1.35f : -1.35f; mTube(L(x * .75f, .36f, z), L(x * 1.02f, .36f, z), .36f, .36f, 9, dark, true); }
        mBox(L(.6f, .68f, 2.2f), V(.18f, .09f, .04f), p.yaw, ink(0, 1, 0, MAT_UNLIT)); mBox(L(-.6f, .68f, 2.2f), V(.18f, .09f, .04f), p.yaw, ink(0, 1, 0, MAT_UNLIT)); mBox(L(0, .7f, -2.2f), V(.8f, .07f, .04f), p.yaw, ink(0, 0, 1, MAT_UNLIT)); break; }
    case PR_LAMP: mTube(o, o + V(0, 5.6f, 0), .11f, .07f, 6, dark); mTube(o + V(0, 5.5f, 0), o + V(p.x < 32 ? -1.5f : 1.5f, 5.9f, 0), .06f, .05f, 5, dark); mBox(o + V(p.x < 32 ? -1.6f : 1.6f, 5.82f, 0), V(.5f, .09f, .2f), 0, ink(0, 1, 0, MAT_UNLIT)); break;
    case PR_TREE: { mTube(o, o + V(0, 2.6f, 0), .2f, .13f, 6, ink(.6f, .3f, .3f)); Ink l = p.var & 1 ? ink(.2f, .75f, 0) : ink(0, .25f, .8f); mBlob(o + V(0, 3.5f, 0), 1.5f, .85f, l, p.var); mBlob(o + V(.8f, 2.9f, .4f), .95f, .8f, l, p.var + 1); mBlob(o + V(-.7f, 3.0f, -.5f), 1.05f, .8f, l, p.var + 2); break; }
    case PR_BARREL: mTube(o, o + V(0, .42f, 0), .4f, .42f, 10, ink(0, .3f, 1)); mTube(o + V(0, .42f, 0), o + V(0, .72f, 0), .42f, .42f, 10, ink(.9f, 0, 0)); mTube(o + V(0, .72f, 0), o + V(0, 1.15f, 0), .42f, .4f, 10, ink(0, .3f, 1), true); break;
    case PR_CONE: mBox(o + V(0, .04f, 0), V(.27f, .04f, .27f), 0, ink(0, .5f, 1)); mTube(o + V(0, .06f, 0), o + V(0, .4f, 0), .2f, .12f, 8, ink(0, .5f, 1)); mTube(o + V(0, .4f, 0), o + V(0, .55f, 0), .12f, .08f, 8, ink(0, 0, 0)); mTube(o + V(0, .55f, 0), o + V(0, .75f, 0), .08f, .03f, 8, ink(0, .5f, 1), true); break;
    case PR_BIN: mTube(o, o + V(0, .95f, 0), .3f, .36f, 9, ink(.35f, .5f, 0), true); break;
    case PR_BENCH: mBox(L(0, .45f, 0), V(1.1f, .05f, .28f), p.yaw, ink(0, .5f, .3f)); mBox(L(-.8f, .2f, 0), V(.06f, .2f, .22f), p.yaw, dark); mBox(L(.8f, .2f, 0), V(.06f, .2f, .22f), p.yaw, dark); break;
    }
}

static Ink codeInk(const Building& b, int code) { return code == VX_BASE ? b.base : code == VX_TRIM ? b.trim : code == VX_WALL || code == VX_TANK ? b.wall : b.in; }

static void mShell(const Building& b) {           // undamaged: walls in bands plus roofs
    if (b.tank) {
        float r = b.w * .5f; v3 o = V(b.x + r, 0, b.z + r), H = V(0, b.h, 0); Ink band = ink(.85f, 0, 0);
        mTube(o, o + H * .55f, r, r, 18, b.wall); mTube(o + H * .55f, o + H * .72f, r, r, 18, band); mTube(o + H * .72f, o + H * .93f, r, r, 18, b.wall); mTube(o + H * .93f, o + H, r, r * .72f, 18, ink(0, .9f, .1f), true); return;
    }
    auto tier = [&](float y0, float y1, float i, Ink k) {
        float X0 = b.x + i, X1 = b.x + b.w - i, Z0 = b.z + i, Z1 = b.z + b.d - i;
        quad(V(X0, y0, Z0), V(X1, y0, Z0), V(X1, y1, Z0), V(X0, y1, Z0), V(0, 0, -1), k); quad(V(X0, y0, Z1), V(X1, y0, Z1), V(X1, y1, Z1), V(X0, y1, Z1), V(0, 0, 1), k);
        quad(V(X0, y0, Z0), V(X0, y0, Z1), V(X0, y1, Z1), V(X0, y1, Z0), V(-1, 0, 0), k); quad(V(X1, y0, Z0), V(X1, y0, Z1), V(X1, y1, Z1), V(X1, y1, Z0), V(1, 0, 0), k); };
    auto roof = [&](float y, float i) { quad(V(b.x + i, y, b.z + i), V(b.x + b.w - i, y, b.z + i), V(b.x + b.w - i, y, b.z + b.d - i), V(b.x + i, y, b.z + b.d - i), V(0, 1, 0), b.trim); };
    float h1 = b.h1 < b.h ? b.h1 : b.h; tier(0, fminf(STOREY, h1 - 1), 0, b.base); if (h1 - 1 > STOREY) tier(STOREY, h1 - 1, 0, b.wall); tier(h1 - 1, h1, 0, b.trim); roof(h1, 0);
    if (b.h1 < b.h) { tier(h1, b.h - 1, b.inset, b.wall); tier(b.h - 1, b.h, b.inset, b.trim); roof(b.h, b.inset); }
}

static void mGreedy(const Chunk& c, const Building& b) {
    static u8 mask[CH * CH]; int dim[3] = {b.w, b.h, b.d}, org[3] = {b.x, 0, b.z};
    auto cell = [&](int x, int y, int z) -> int { return x < 0 || y < 0 || z < 0 || x >= b.w || y >= b.h || z >= b.d ? 0 : c.vox[vi(b.x + x, y, b.z + z)] & 7; };
    for (int ax = 0; ax < 3; ax++) {
        int ua = (ax + 1) % 3, va = (ax + 2) % 3, U = dim[ua], W = dim[va];
        for (int sd = -1; sd < 2; sd += 2) for (int s = 0; s < dim[ax]; s++) {
            bool any = false; int q[3];
            for (int v = 0; v < W; v++) for (int u = 0; u < U; u++) { q[ax] = s; q[ua] = u; q[va] = v; int m = cell(q[0], q[1], q[2]); if (m) { q[ax] += sd; if (cell(q[0], q[1], q[2])) m = 0; } mask[u + v * U] = m; any |= m != 0; }
            if (!any) continue;
            for (int v = 0; v < W; v++) for (int u = 0; u < U;) {
                int m = mask[u + v * U]; if (!m) { u++; continue; }
                int w = 1, h = 1; while (u + w < U && mask[u + w + v * U] == m) w++;
                for (; v + h < W; h++) { bool ok = true; for (int k = 0; k < w && ok; k++) ok = mask[u + k + (v + h) * U] == m; if (!ok) break; }
                float o[3] = {(float)org[0], (float)org[1], (float)org[2]}; o[ax] += s + (sd > 0); o[ua] += u; o[va] += v; float du[3] = {}, dv[3] = {}, n[3] = {}; du[ua] = w; dv[va] = h; n[ax] = sd;
                v3 O = V(o[0], o[1], o[2]), A = V(du[0], du[1], du[2]), B = V(dv[0], dv[1], dv[2]); quad(O, O + A, O + A + B, O + B, V(n[0], n[1], n[2]), codeInk(b, m));
                for (int j = 0; j < h; j++) memset(mask + u + (v + j) * U, 0, w); u += w;
            }
        }
    }
}

static void uploadChunk(Chunk& c);
static const Ink GROUNDS[5] = {{16, 14, 4, MAT_GROUND}, {0, 74, 0, MAT_GROUND}, {40, 0, 10, MAT_GROUND}, {0, 0, 62, MAT_GROUND}, {0, 46, 34, MAT_GROUND}};

static void buildMesh(Chunk& c) {
    sQ = 0; c.dirty = false; Ink g = GROUNDS[c.district]; v3 Y = V(0, 1, 0);
    struct Rc { float x0, z0, x1, z1; }; Rc rc[16]; int n = 1; rc[0] = {0, 0, CS, CS};
    for (int i = 0; i < c.nf; i++) if (c.f[i].type == F_POOL) {        // cut a hole for each bowl
        const Feature& f = c.f[i]; Rc out[16]; int m = 0;
        for (int k = 0; k < n; k++) { Rc r = rc[k]; if (f.x1 <= r.x0 || f.x0 >= r.x1 || f.z1 <= r.z0 || f.z0 >= r.z1) { out[m++] = r; continue; }
            if (f.z0 > r.z0) out[m++] = {r.x0, r.z0, r.x1, f.z0}; if (f.z1 < r.z1) out[m++] = {r.x0, f.z1, r.x1, r.z1}; if (f.x0 > r.x0) out[m++] = {r.x0, f.z0, f.x0, f.z1}; if (f.x1 < r.x1) out[m++] = {f.x1, f.z0, r.x1, f.z1}; }
        memcpy(rc, out, sizeof(Rc) * m); n = m;
    }
    for (int i = 0; i < n; i++) quad(V(rc[i].x0, 0, rc[i].z0), V(rc[i].x1, 0, rc[i].z0), V(rc[i].x1, 0, rc[i].z1), V(rc[i].x0, 0, rc[i].z1), Y, g);
    for (int i = 0; i < c.nf; i++) mFeature(c.f[i]);
    v3 o = c.org();
    for (int i = 0; i < c.ns; i++) { const Seg& s = c.s[i]; v3 a = s.a - o, b = s.b - o;
        if (s.kind == SEG_RAIL || s.kind == SEG_PIPE) {
            bool pipe = s.kind == SEG_PIPE; float r = pipe ? .2f : .07f; Ink k = pipe ? ink(0, .1f, 1) : ink(.9f, 0, .15f); mTube(a, b, r, r, pipe ? 8 : 6, k); int m = imax(1, (int)(len(b - a) / (pipe ? 15.f : 4.f)));
            for (int j = 0; j <= m; j++) { v3 p = mix(a, b, pipe ? (j + .5f) / (m + 1) : (j * .92f + .04f * m) / m); float base = 0; if (!pipe) { Surf t; for (int q = 0; q < c.nf; q++) if (featEval(c.f[q], p.x, p.z, t) && t.h < p.y) base = fmaxf(base, t.h); } mTube(V(p.x, base, p.z), p, pipe ? .14f : .05f, pipe ? .14f : .05f, 5, ink(.9f, 0, .1f)); }
        } else if (s.kind == SEG_COPING) mTube(a, b, .07f, .07f, 6, ink(.75f, 0, 0));
    }
    for (int i = 0; i < c.np; i++) if (c.p[i].alive) mProp(c.p[i]);
    for (int i = 0; i < c.nb; i++) { if (c.b[i].gone) continue; if (c.b[i].damaged) mGreedy(c, c.b[i]); else mShell(c.b[i]); }
    c.nQuads = sQ; uploadChunk(c);
}
