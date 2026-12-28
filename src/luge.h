// luge.h - downhill: one seeded mountain road, a rival, traffic, and a rider flat on their back.
// The road is a table of samples every 2 m. Physics runs in road space (distance down it, offset across it, height),
// then everything is placed in the world from that. Combos, bombs, crashes and the print shader are the skate game's own.
#pragma once
#include "game.h"

constexpr float HSTEP = 2, LUGE_LEN = 3200, ROAD = 6.2f, RAIL = 7.4f, VERGE = 8.5f; constexpr int HN = (int)((LUGE_LEN + 520) / HSTEP), SPL = 20, ZONES = 5;
struct HillS { v3 p; float th, k, sl, bank, gl, gr; };       // position, heading, curvature (+ = bends right), slope, camber, side slopes
static HillS gH[HN]; static u16 gHz[4096];                   // the road never doubles back, so z alone finds the nearest sample
static float gHillS = 0;                                     // where the rider is, for streaming

// ---- the road ---------------------------------------------------------------------------------------
static int zoneAt(float s) { return imax(0, imin(ZONES - 1, (int)(s * ZONES / LUGE_LEN))); }
static void buildHill(u32 seed) {
    Rng r(seed * 7919 + 5); float th = 0, sl = .1f, ph = r.r(0, 6), last = 1; v3 p = V(0, 330, 0); int i = 0;
    while (i < HN) {
        float s = i * HSTEP; int kind = s < 90 || s > LUGE_LEN - 90 ? 0 : r.i(0, 5), n; float K = 0, T = r.r(.10f, .19f), turn = 0;
        if (kind == 0) n = r.i(24, 46); else if (kind == 5) { n = 75; T = .13f; }                                               // straight; rollers
        else { turn = r.r(.55f, 1.05f); float R0 = r.r(78, 165); K = 1 / R0; n = (int)(turn / (K * .75f) / HSTEP); last = th > .3f ? 1 : th < -.3f ? -1 : -last; K *= last; }
        for (int j = 0; j < n && i < HN; j++, i++) {
            float t = j / (float)n, w = smooth(fminf(1, fminf(t, 1 - t) * 4)), k = K * w; if ((th > 1.05f && k < 0) || (th < -1.05f && k > 0)) k = 0;
            float want = kind == 5 ? T + .13f * sinf(t * TAU * 3) : T; if (i * HSTEP > LUGE_LEN + 60) want = .0f; float s2 = i * HSTEP, z = zoneAt(s2), can = z == 2 ? 1 : 0;
            float side = sinf(s2 / 210 + ph) * .6f; static float cn = 0; if (i == 0) cn = 0; cn += (can - cn) * .06f;
            float sn = sl + (want - sl) * (kind == 5 ? .5f : .07f); gH[i] = {p, th, k, sl, clampf(k * 9, -.11f, .11f), mixf(side + .08f, .95f, cn), mixf(-side + .08f, .95f, cn)};
            th -= k * HSTEP; p += V(sinf(th), 0, cosf(th)) * HSTEP; p.y -= (sl + sn) * .5f * HSTEP; sl = sn;
        }
    }
    int j = 0; for (int z = 0; z < 4096; z++) { while (j < HN - 1 && gH[j + 1].p.z <= z) j++; gHz[z] = j; }
}
static inline v3 hDir(float th) { return V(sinf(th), 0, cosf(th)); }
static inline v3 hRt(float th) { return V(-cosf(th), 0, sinf(th)); }                       // right as the rider sees it
struct HillAt { int i; float t; float th, k, sl, bank; v3 p; };
static HillAt hillS(float s) {
    float f = clampf(s / HSTEP, 0, HN - 1.01f); int i = (int)f; float t = f - i; const HillS &a = gH[i], &b = gH[i + 1]; HillAt h = {i, t, mixf(a.th, b.th, t), mixf(a.k, b.k, t), mixf(a.sl, b.sl, t), mixf(a.bank, b.bank, t), mix(a.p, b.p, t)};
    h.p.y = a.p.y - HSTEP * (a.sl * t + (b.sl - a.sl) * t * t * .5f); return h;             // smooth height, so a crest throws you and a seam does not
}
static float hillOff(int i, float t, float d) {
    const HillS &a = gH[i], &b = gH[imin(HN - 1, i + 1)]; float y = -clampf(d, -VERGE, VERGE) * mixf(a.bank, b.bank, t), e = fabsf(d) - VERGE; if (e <= 0) return y;
    float g = d < 0 ? mixf(a.gl, b.gl, t) : mixf(a.gr, b.gr, t); return y + g * (fminf(e, 12) * .5f + fmaxf(0, e - 12) * .9f);
}
static v3 hillPos(float s, float d, float y = 0) { HillAt h = hillS(s); v3 p = h.p + hRt(h.th) * d; p.y += hillOff(h.i, h.t, d) + y; return p; }
static v3 hillN(const HillAt& h) { v3 f = hDir(h.th), r = hRt(h.th); f.y = -h.sl; r.y = -h.bank; return norm(cross(r, f)); }
static void hillFind(float x, float z, float& s, float& d) {
    s = gHz[(int)clampf(z, 0, 4095)] * HSTEP; for (int k = 0; k < 4; k++) { HillAt h = hillS(s); v3 q = V(x - h.p.x, 0, z - h.p.z); d = dot(q, hRt(h.th)); float e = dot(q, hDir(h.th)); s = clampf(s + e, 0, (HN - 2) * HSTEP); if (fabsf(e) < .1f) break; }
}
static float hillHeight(float x, float z) { float s, d; hillFind(x, z, s, d); HillAt h = hillS(s); return h.p.y + hillOff(h.i, h.t, clampf(d, -64, 64)); }
static Surf hillSurf(v3 p) { float s, d; hillFind(p.x, p.z, s, d); HillAt h = hillS(s); return {h.p.y + hillOff(h.i, h.t, clampf(d, -64, 64)), hillN(h), SK_GROUND, false, V(0, 0, 0)}; }

// ---- scenery: 40 m strips, meshed one per frame just past the horizon ----------------------------------
static void buildStrip(int k, Strip& S) {
    sQ = 0; int i0 = k * SPL, zone = zoneAt(k * SPL * HSTEP); S.k = k; S.used = true; S.born = gTime; S.o = gH[i0].p; Rng r(hash3(k, 4111, gSeed)); v3 Y = V(0, 1, 0);
    auto P = [&](int i, float d, float y = 0) { const HillS& a = gH[imin(HN - 1, i)]; v3 q = a.p + hRt(a.th) * d; q.y += hillOff(imin(HN - 2, i), i > HN - 2 ? 1 : 0, d) + y; return q - S.o; };
    auto Q = [&](int i, float d0, float d1, float y, Ink c) { v3 a = P(i, d0, y), b = P(i, d1, y), e = P(i + 1, d1, y), f = P(i + 1, d0, y), n = norm(cross(f - a, b - a)); if (n.y < 0) n = -n; quad(a, b, e, f, n, c); };
    static const Ink land[ZONES] = {ink(.03f, .5f, .04f), ink(0, .3f, .0f), ink(.05f, .1f, .5f), ink(.12f, .05f, .05f), ink(0, .55f, .15f)}, far[ZONES] = {ink(.16f, .62f, .1f), ink(.04f, .5f, .12f), ink(.12f, .22f, .72f), ink(.3f, .05f, .1f), ink(.1f, .75f, .3f)};
    static const float D[10] = {-64, -38, -20.5f, -VERGE, -ROAD, ROAD, VERGE, 20.5f, 38, 64}; const Ink road = ink(.5f, .02f, .1f), paint = ink(0, 0, 0), yel = ink(0, 1, 0);
    int n = imin(SPL, HN - 1 - i0);
    for (int j = 0; j < n; j++) {
        int i = i0 + j; for (int c = 0; c < 9; c++) Q(i, D[c], D[c + 1], 0, c == 4 ? road : c == 3 || c == 5 ? ink(.1f, .12f, .03f) : c == 0 || c == 8 || c == 1 || c == 7 ? far[zone] : land[zone]);
        Q(i, -5.85f, -5.7f, .03f, paint); Q(i, 5.7f, 5.85f, .03f, paint); if (i % 4 < 2) Q(i, -.09f, .09f, .03f, yel);
        float kk = gH[i].k; for (int s = -1; s < 2; s += 2) { v3 a = P(i, s * RAIL, .34f), b = P(i + 1, s * RAIL, .34f), h = V(0, .36f, 0), in = hRt(gH[i].th) * (float)-s; Ink c = fabsf(kk) > .005f && (i & 1) ? ink(0, 0, 1) : ink(.03f, .02f, 0); quad(a, b, b + h, a + h, in, c); if (i % 2 == 0) mTube(P(i, s * (RAIL + .08f), -.1f), P(i, s * (RAIL + .08f), .66f), .06f, .06f, 4, ink(.8f, 0, .1f)); }
        if (fabsf(kk) > .0065f && i % 5 == 0) { float s = kk > 0 ? -1 : 1; v3 c = P(i, s * 8.1f, 1.35f); mBox(c, V(.75f, .42f, .05f), gH[i].th, yel); for (int q = 0; q < 2; q++) mBox(c + hRt(gH[i].th) * (-.3f + .6f * q), V(.12f, .42f, .07f), gH[i].th, ink(1, 0, 0)); mTube(P(i, s * 8.1f), c, .05f, .05f, 4, ink(.8f, 0, 0)); }
    }
    auto tree = [&](float d) { int i = i0 + r.i(0, n - 1); v3 o = P(i, d); float h = r.r(.8f, 1.7f); Ink l = r.p(.5f) ? ink(.2f, .8f, 0) : zone == 4 ? ink(0, .2f, .9f) : ink(.4f, .7f, .1f); mTube(o - Y, o + Y * (2.2f * h), .2f * h, .14f * h, 5, ink(.6f, .3f, .3f)); if (zone == 0 || r.p(.3f)) { for (int q = 0; q < 3; q++) mTube(o + Y * ((1.2f + q * 1.4f) * h), o + Y * ((3.2f + q * 1.5f) * h), (1.7f - q * .45f) * h, .05f, 7, l); } else mBlob(o + Y * (3.2f * h), 1.7f * h, .9f, l, r.next()); };
    auto house = [&](float d, float hh, u8 mat) { int i = i0 + r.i(0, n - 1); v3 o = P(i, d); float w = r.r(4.5f, 7), l = r.r(4.5f, 7), y = floorf((o.y + S.o.y + hh) / 4) * 4 - S.o.y; Ink c = WALLS[r.i(0, 9)]; c.m = mat; float h = (y - o.y + 9) * .5f; mBox(V(o.x, y - h, o.z), V(w, h, l), 0, c); Ink t = ink(.6f, 0, .5f); mBox(V(o.x, y + .3f, o.z), V(w + .4f, .3f, l + .4f), 0, t); if (mat == MAT_FLAT || hh < 9) mBox(V(o.x, y + 1.6f, o.z), V(w + .2f, 1.3f, l + .2f), 0, t, .35f); };
    int trees = zone == 0 ? 15 : zone == 1 ? 8 : zone == 2 ? 2 : zone == 3 ? 3 : 7; for (int q = 0; q < trees; q++) tree((r.p(.5f) ? 1 : -1) * (q < 4 ? r.r(10.5f, 17) : r.r(17, 60)));
    if (zone == 1) for (int s = -1; s < 2; s += 2) if (r.p(.75f)) house(s * r.r(21, 30), r.r(5, 9), MAT_BRICK);
    if (zone == 2) for (int q = 0; q < 6; q++) { float d = (r.p(.5f) ? 1 : -1) * r.r(13, 50), R0 = r.r(1.4f, 4.5f); mBlob(P(i0 + r.i(0, n - 1), d), R0 * (fabsf(d) < 16 ? .5f : 1), r.r(.8f, 1.8f), r.p(.5f) ? ink(.2f, .1f, .6f) : ink(.35f, .05f, .4f), r.next()); }
    if (zone == 3) for (int s = -1; s < 2; s += 2) for (int q = 0; q < 2; q++) house(s * r.r(q ? 44 : 22, q ? 56 : 28), r.r(12, q ? 44 : 26), r.p(.6f) ? MAT_WINDOW : MAT_BRICK);
    if (zone == 4) for (int s = -1; s < 2; s += 2) for (int j = 0; j < n; j += 4) { v3 a = P(i0 + j, s * 9.2f), b = a + Y * 4.2f; mTube(a, b, .06f, .06f, 4, ink(.9f, 0, 0)); v3 f = hDir(gH[i0 + j].th); quad(b, b + f * 1.6f - Y * .3f, b + f * 1.6f - Y * 1.1f, b - Y * 1.2f, hRt(gH[i0 + j].th) * (float)-s, (j / 4 + (s > 0)) & 1 ? ink(0, 0, 1) : ink(0, 1, 0)); }
    float s0 = k * SPL * HSTEP; for (int g = 1; g <= ZONES; g++) { float gs = g * LUGE_LEN / ZONES; if (gs < s0 || gs >= s0 + SPL * HSTEP) continue; int i = (int)(gs / HSTEP); bool fin = g == ZONES; for (int s = -1; s < 2; s += 2) mTube(P(i, s * 8.2f, -.5f), P(i, s * 8.2f, 6.2f), .22f, .22f, 8, ink(.9f, 0, .1f)); v3 c = (P(i, -8.2f, 5.6f) + P(i, 8.2f, 5.6f)) * .5f; for (int q = 0; q < 16; q++) for (int v = 0; v < 2; v++) mBox(c + hRt(gH[i].th) * (-7.7f + q * 1.025f) + Y * (v * .8f - .4f), V(.512f, .4f, .16f), gH[i].th, fin ? ((q + v) & 1 ? ink(1, 0, 0) : ink(0, 0, 0)) : ((q + v) & 1 ? ink(0, 0, 1) : ink(0, .0f, .85f)));
        for (int q = 0; q < 12; q++) { float d = -5.6f + q * .95f; if (q & 1 || !fin) Q(i, d, d + .95f, .04f, fin ? ink(0, 0, 0) : ink(0, 0, 1)); } }
    S.nQuads = sQ; uploadMesh(S.vao, S.vbo, sQ);
}

// ---- things on the road -------------------------------------------------------------------------------------
enum { OB_CAR, OB_TRUCK, OB_HAY, OB_CONE, OB_BARREL, OB_RAMP, OB_INLINE, OB_LEAK };
struct Ob { u8 type, var; bool dead, over, under; float s, d, v, was; }; static Pool<Ob, 96> gOb;
static const float OB_L[8] = {2.2f, 6.2f, .55f, .25f, .4f, 2.4f, 2.5f, .5f}, OB_W[8] = {.95f, 1.3f, .95f, .25f, .4f, 1.2f, 1.1f, .6f};
static struct Luge {
    float s, d, v, w, y, vy, lean, yaw, airT, drift, boost, roll, rollTo, clock, top, scrape, sync, camH, draft; bool air, sliding, brake; int crashes, zone, spawned; float grab;
    struct { float s, d, v, w, stun, spin, y; Look look; char name[64]; bool ahead; } r; Rig rrig; Frame rboard;
} L;
static v3 obPos(const Ob& o, float y = 0) { return hillPos(o.s, o.d, y); }
static void addOb(int t, float s, float d, float v, u32 var = 0) { if (Ob* o = gOb.add()) *o = {(u8)t, (u8)var, false, false, false, s, d, v, 1}; }
static void spawnStrip(int k) {
    float s0 = k * SPL * HSTEP; if (s0 < 140 || s0 > LUGE_LEN - 90) return; Rng r(hash3(k, 977, gSeed)); float hard = s0 / LUGE_LEN, s = s0 + r.r(4, 30), c = r.f(); u32 v = r.next();
    if (c < .30f) addOb(r.p(.4f) ? OB_TRUCK : OB_CAR, s, 3.f + r.r(-.3f, .3f), r.r(11, 16), v);
    else if (c < .30f + .25f * (.6f + hard)) addOb(r.p(.45f) ? OB_TRUCK : OB_CAR, s + 20, -3.f + r.r(-.3f, .3f), -r.r(9, 15), v);
    else if (c < .70f) { int gap = r.i(0, 5); for (int q = 0; q < 6; q++) if (abs(q - gap) > 1 && r.p(.75f)) addOb(OB_HAY, s, -4.9f + q * 1.96f, 0, v + q); }
    else if (c < .80f) { addOb(OB_RAMP, s, r.r(-1, 1) * 4.4f, 0, v); }
    else if (c < .90f) for (int q = 0; q < 7; q++) addOb(OB_CONE, s0 + q * 5, sinf(q * .9f) * 4, 0, v);
    else for (int q = 0; q < 2; q++) addOb(OB_BARREL, s + q * 9, r.r(-5, 5), 0, v);
    if (r.p(.28f)) addOb(OB_INLINE, s0 + r.r(0, 38), r.r(-4.4f, 4.4f), 0); if (r.p(.14f)) addOb(OB_LEAK, s0 + r.r(0, 38), r.r(-5, 5), 0);
}
static void burst(v3 p, v3 v, int n, Ink a, Ink b, float s) { for (int i = 0; i < n; i++) spawnDebris(p + V(R.r(-1, 1), R.r(.1f, 1.4f), R.r(-1, 1)), v * R.r(.4f, 1.1f) + V(R.r(-5, 5), R.r(3, 11), R.r(-5, 5)), R.r(.4f, 1) * s, i % 3 ? a : b, R.r(2, 4)); }
static void smashOb(Ob& o, v3 v) {
    if (o.dead) return; o.dead = true; v3 p = obPos(o); Ink dk = ink(.88f, 0, .1f), c = WALLS[1 + o.var % 7];
    if (o.type == OB_CAR || o.type == OB_TRUCK) { burst(p, v, o.type == OB_CAR ? 18 : 40, c, dk, .5f); queueBlast(p + V(0, 1, 0), o.type == OB_CAR ? 4.5f : 7, .08f, BL_CHAIN); trick(o.type == OB_CAR ? "free(car)" : "free(truck)", o.type == OB_CAR ? 200 : 350); St.bytes += o.type == OB_CAR ? 4096 : 16384; }
    else if (o.type == OB_BARREL) queueBlast(p + V(0, .7f, 0), 4.5f, .04f, BL_CHAIN);
    else if (o.type == OB_HAY) { burst(p, v, 16, ink(0, .75f, 0), ink(.1f, .9f, .1f), .22f); sfxAt(SX_LAND, p, .9f, .7f); }
    else if (o.type == OB_CONE) { burst(p, v, 5, ink(0, .4f, 1), ink(0, 0, 0), .16f); sfxAt(SX_LAND, p, .6f, 1.5f); St.smash++; }
}
static void lugeBlast(v3 p, float r, int fl) {
    for (int i = 0; i < gOb.n; i++) { Ob& o = gOb[i]; if (!o.dead && o.type != OB_RAMP && o.type != OB_INLINE && o.type != OB_LEAK && len(obPos(o, .6f) - p) < r + (o.type == OB_TRUCK ? 4 : 1.6f)) smashOb(o, norm(obPos(o, 1) - p) * 8.f); }
    if (L.r.stun <= 0 && len(hillPos(L.r.s, L.r.d, .5f) - p) < r + 1) { L.r.stun = 2.4f; js_pop("BLOCKED THREAD", POP_BIG); P.score += 1000; }
    float D = len(P.p + V(0, .5f, 0) - p), reach = r + 2.5f; if (gOver || P.st == S_BAIL || (fl & BL_COMBO) || D > reach) return;
    L.vy = fmaxf(L.vy, -4) + 9.5f * (1 - .5f * D / reach); L.air = true; L.airT = fmaxf(L.airT, .1f); L.v += 3; P.hitT = .22f; trick(fl & BL_CHAIN ? "Shockwave Surf" : "Blast Jump", 200);
}

// ---- riding ---------------------------------------------------------------------------------------------------
static void poseLuge(const Frame& B, const Look& k, float brake, float spread, float lean, Rig& g) {       // flat on your back, feet first
    float H = k.tall; g.j[J_HIP] = B.at(V(lean * .05f, .25f, -.06f)); g.j[J_CHEST] = B.at(V(lean * .12f, .33f + .05f * brake, -.48f * H)); g.j[J_HEAD] = B.at(V(lean * .16f, .53f + .06f * brake, -.68f * H)); g.up = norm(B.u - B.f); g.side = norm(B.u + B.f * .25f); g.face = norm(B.f + B.u * .15f);
    for (int s = 0; s < 2; s++) { float x = s ? -1.f : 1.f; v3 hp = g.j[J_HIP] + B.r * (x * .09f), ft = B.at(V(x * (.1f + .32f * brake + .5f * spread), .26f - .2f * brake + .1f * spread, (.82f - .1f * brake) * H)), kn; ik2(hp, ft, LEG * H, LEG * H, B.u + B.r * (x * .5f * brake), kn); g.j[s ? J_LKN : J_RKN] = kn; g.j[s ? J_LFT : J_RFT] = ft;
        v3 sh = g.j[J_CHEST] + B.r * (x * .2f), ha = B.at(V(x * (.3f + .45f * spread), .16f + .4f * spread, -.04f - .4f * spread)), el; ik2(sh, ha, ARM * H, ARM * H, B.r * x, el); g.j[s ? J_LEL : J_REL] = el; g.j[s ? J_LHA : J_RHA] = ha; }
}
static void drawSled(const Frame& B, const Look& l) {
    quat q = B.q(); draw(IM_ROUND, B.at(V(0, .13f, 0)), q, V(.19f, .025f, .68f), l.deck); draw(IM_ROUND, B.at(V(0, .155f, -.42f)), q, V(.17f, .03f, .22f), ink(.93f, 0, 0));
    for (int s = -1; s < 2; s += 2) { drawLink(IM_TUBE, B.at(V(-.2f, .06f, s * .5f)), B.at(V(.2f, .06f, s * .5f)), .02f, ink(.5f, 0, 0)); for (int i = -1; i < 2; i += 2) { drawLink(IM_TUBE, B.at(V(i * .16f, .055f, s * .5f)), B.at(V(i * .22f, .055f, s * .5f)), .055f, l.wheel); if (s < 0) drawLink(IM_LIMB, B.at(V(i * .19f, .14f, -.1f)), B.at(V(i * .3f, .17f, .05f)), .02f, ink(.9f, 0, 0)); } }
}
static Frame sledFrame(float s, float d, float y, float yaw, float roll, float leanR) {
    HillAt h = hillS(s); v3 n = hillN(h), f = hDir(h.th); f.y = -h.sl; Frame B = makeFrame(hillPos(s, d, y), n, f); B = turned(B, -yaw, 0, 0); if (roll != 0) { v3 c = B.at(V(0, .3f, 0)); B = turned(B, 0, roll, 0); B.p = c - B.u * .3f; } return turned(B, 0, leanR, 0);
}
static void crash(const char* why) { if (P.inv > 0 || P.st == S_BAIL) return; bail(why); L.crashes++; }
static float gapAhead(float s, float d, float look, bool self) {      // which way to dodge: the rival's whole brain
    float push = 0; for (int i = 0; i < gOb.n; i++) { Ob& o = gOb[i]; if (o.dead || o.type >= OB_RAMP) continue; float ds = o.s - s, dd = o.d - d, W = OB_W[o.type] + .9f; if (ds < -OB_L[o.type] || ds > look + (o.v < 0 ? 25 : 0) || fabsf(dd) > W) continue; push += (dd > 0 ? -1.f : 1.f) * (1.2f - ds / (look + 26)); } return push;
}
static void lugeStep(float h) {
    HillAt g = hillS(L.s); float lx = gOver ? 0 : In.lx, ly = gOver ? 0 : In.ly; L.lean = damp(L.lean, lx, 8, h); float tuck = ly > .15f && !L.sliding ? sat(ly * 2) : 0; L.brake = ly < -.45f || (gOver && L.s > LUGE_LEN + 30); float y0 = L.air ? 0 : g.p.y + hillOff(g.i, g.t, L.d);
    if (!L.air) { L.w += (L.lean * (L.sliding ? 40 : 27 - 5 * tuck) - L.v * L.v * g.k * .72f) * h; L.w *= expf(-(L.sliding ? 2.4f : 2.6f) * h); } else L.w += (L.lean * 5 - L.w * .4f) * h;
    float a = L.air ? -.0004f * L.v * L.v : 24 * g.sl + 6 * sat(1 - L.v / 24) - .0021f * L.v * L.v * (1 - .27f * tuck - .22f * L.draft) - .3f - (L.brake ? 13 : 0) - (L.sliding ? 3 : 0); if (L.boost > 0) { L.boost -= h; a += 12; } a -= fmaxf(0, L.v - 47) * .7f; if (gOver && L.brake) a -= 6;
    L.v = clampf(L.v + a * h, gOver ? 0 : 2, 62); L.s += L.v * h / fmaxf(.6f, 1 - g.k * L.d); L.d += L.w * h;
    float lim = RAIL - .42f; if (fabsf(L.d) > lim) { float s = sgn(L.d), hit = L.w * s; L.d = s * lim; if (hit > 0) { L.v *= 1 - fminf(.16f, hit * .014f); if (hit > 3 && L.scrape <= 0) { sfx(SX_GRINDON, sat(hit / 9), .8f); js_rumble(.5f, .5f, 90); L.scrape = .3f; } L.w = -.22f * L.w; } L.v -= 5 * h; if (R.p(h * 90)) puff(PF_SPARK, P.p + hRt(g.th) * (s * .4f) + V(0, .3f, 0), hDir(g.th) * (L.v * .6f) + V(R.r(-3, 3), R.r(2, 6), R.r(-3, 3)), .05f, .35f, ink(0, 1, R.p(.4f), MAT_UNLIT)); }
    HillAt e = hillS(L.s); float gy = e.p.y + hillOff(e.i, e.t, L.d);
    if (!L.air) { float vg = (gy - y0) / h; if (vg < L.vy - GRAV * h - .04f && L.v > 12) { L.air = true; L.airT = 0; L.y = y0 + L.vy * h; } else { L.y = gy; L.vy = vg; } }
    else {
        L.vy -= GRAV * h; L.y += L.vy * h; L.airT += h; if (L.y > gy) return;
        L.y = gy; L.air = false; float vg = -e.sl * L.v, imp = vg - L.vy; L.vy = vg; if (P.st == S_BAIL) return; if (fabsf(L.rollTo - L.roll) > 1.1f) { crash("UPSIDE DOWN"); L.roll = L.rollTo = 0; return; }
        L.roll = L.rollTo = 0; if (L.airT > .75f) { char b[32]; snprintf(b, sizeof b, "%.1f s of air", L.airT); trick("Big Air", 150 * L.airT); js_pop(b, POP_INFO); } if (L.airT > .2f) { sfx(SX_LAND, .3f + sat(imp / 14) * .6f); js_rumble(sat(imp / 16), .4f, 80); gTrauma = fminf(1, gTrauma + imp * .015f); for (int i = 0; i < 6; i++) puff(PF_DUST, P.p, V(R.r(-3, 3), .6f, R.r(-3, 3)) + P.v * .5f, .25f, .5f, ink(.1f, .06f, .04f)); }
    }
}
static void launch(float up) { float vy = L.air ? L.vy : -hillS(L.s).sl * L.v; L.vy = vy + up; L.air = true; L.airT = .1f; L.y += .05f; }
static void lugeObjects(float dt) {
    float gy = hillPos(L.s, L.d).y, hgt = L.air ? L.y - gy : 0; bool live = !gOver && P.st != S_BAIL; L.draft = 0; L.camH = 0;
    for (int i = 0; i < gOb.n;) {
        Ob& o = gOb[i]; if (o.dead || o.s < L.s - 45 || o.s < 60) { gOb.kill(i); continue; } if (o.v != 0) { o.s += o.v * dt; for (int j = 0; j < gOb.n; j++) { Ob& q = gOb[j]; if (!q.dead && q.v == 0 && q.type <= OB_BARREL && fabsf(q.s - o.s) < OB_L[o.type] && fabsf(q.d - o.d) < OB_W[o.type] + .5f) { if (q.type == OB_BARREL) q.dead = true; else smashOb(q, hDir(hillS(o.s).th) * o.v); } if (j != i && !q.dead && q.v != 0 && q.v * o.v > 0 && fabsf(q.s - o.s) < 14 && (q.s - o.s) * o.v > 0) o.v = q.v; } }
        float ds = o.s - L.s, dd = o.d - L.d, LL = OB_L[o.type] + .55f, W = OB_W[o.type] + .27f, ad = fabsf(dd); bool in = fabsf(ds) < LL && ad < W; i++; if (!live) { o.was = ds; continue; }
        if (o.type == OB_TRUCK && ad < 1.5f && ds > -9 && ds < 13) L.camH = 1; if (o.type <= OB_TRUCK && o.v > 0 && ds > 3 && ds < 20 && ad < 1.5f) L.draft = 1;
        switch (o.type) {
        case OB_CAR: if (in) { if (hgt > 1.05f) o.over = true; else if (o.v > 0 && L.v - o.v < 5) L.v = fminf(L.v, o.v - 1); else if (P.inv <= 0) { smashOb(o, P.v * .4f); crash("CAR"); } } break;
        case OB_TRUCK: if (in) { if (ad < .92f && hgt < .4f) o.under = true; else if (hgt > 3.1f) o.over = true; else if (P.inv <= 0) crash("TRUCK"); } break;
        case OB_HAY: if (in && hgt < .75f) { smashOb(o, P.v * .7f); L.v *= .74f; js_rumble(.6f, .4f, 120); gTrauma = fminf(1, gTrauma + .3f); if (P.mult) { js_pop("HAY", POP_BAD); dropCombo(); } } break;
        case OB_CONE: if (in && hgt < .6f) { smashOb(o, P.v * .8f); P.score += 50; if (P.mult) P.pts += 50; } break;
        case OB_BARREL: if (in && hgt < .9f && P.inv <= 0) { smashOb(o, P.v * .3f); crash("BARREL"); } break;
        case OB_RAMP: if (in && !L.air && !o.over) { o.over = true; launch(5.2f + L.v * .13f); trick("Kicker", 100); sfx(SX_POP, .9f, .8f); js_rumble(.5f, .5f, 90); } break;
        case OB_INLINE: if (in && !L.air && !o.over) { o.over = true; L.boost = .9f; L.v += 2; trick("inline", 60); sfx(SX_BOOST, .7f); js_rumble(.3f, .7f, 120); } break;
        case OB_LEAK: if (fabsf(ds) < 1.6f && ad < 1.3f && hgt < 2.4f) { o.dead = true; St.leaks++; P.score += 1500; P.bombs = 5; P.focus = 1; js_pop("LEAK PLUGGED", POP_BIG); sfx(SX_PICK); for (int k = 0; k < 20; k++) puff(PF_CHIP, P.p + V(0, .6f, 0), P.v * .7f + R.dir() * R.r(3, 9), .14f, .8f, ink(0, k & 1, 1, MAT_UNLIT)); } break;
        }
        if (o.was > -LL && ds <= -LL && P.st != S_BAIL && !o.dead) {              // it just went past
            if (o.under) { trick("UNDERFLOW", 500); js_pop("UNDERFLOW", POP_BIG); P.focus = fminf(1, P.focus + .25f); sfx(SX_WIN, .5f, 1.3f); } else if (o.over && o.type <= OB_TRUCK) { trick(o.type == OB_CAR ? "Car Hop" : "Truck Hop", 350); }
            else if (o.type <= OB_TRUCK && ad < W + 1.05f) { trick(o.v < 0 ? "Head-On Miss" : "Near Miss", o.v < 0 ? 250 : 150); P.focus = fminf(1, P.focus + .1f); sfx(SX_THROW, .7f, .7f); } }
        o.was = ds;
    }
    for (int k = 0; k < gBomb.n; k++) for (int i = 0; i < gOb.n; i++) { Ob& o = gOb[i]; if (o.dead || o.type > OB_BARREL || o.type == OB_CONE) continue; if (len(obPos(o, .8f) - gBomb[k].p) < (o.type == OB_TRUCK ? 3.2f : 2.1f)) gBomb[k].t = 9; }
}
static void updateRival(float dt) {
    auto& r = L.r; HillAt g = hillS(r.s); r.stun -= dt; float ref = fmaxf(L.v, 20), want = r.stun > 0 ? 6 : ref + clampf((L.s - r.s) * .07f, -3.6f, 6) + (r.s < 200 ? 1 : 0); if (gOver) want = fminf(want, 24); if (P.st == S_BAIL) want = 27; want = fminf(want, 47); r.v = damp(r.v, want, r.stun > 0 ? 3 : .9f, dt); r.s = fminf(r.s + r.v * dt, LUGE_LEN + 250); if (r.s > LUGE_LEN + 60) r.v *= expf(-2 * dt);
    float dodge = gapAhead(r.s, r.d, 38, false), home = sinf(r.s * .013f + 2) * 3.4f; if (dodge == 0 && r.stun <= 0) dodge = clampf((home - r.d) * .25f, -.5f, .5f); r.w = damp(r.w, clampf(dodge, -1, 1) * 9, 5, dt); r.d = clampf(r.d + r.w * dt, -6.6f, 6.6f); r.spin = r.stun > 0 ? r.spin + dt * 11 : 0;
    float ds = r.s - L.s, dd = r.d - L.d; if (P.st != S_BAIL && !gOver && fabsf(ds) < 1.5f && fabsf(dd) < .75f && !(L.air && L.y - hillPos(L.s, L.d).y > .8f)) { float k = dd >= 0 ? 1.f : -1.f; if (fabsf(L.w - r.w) > 3) { trick("Shoulder Check", 200); r.stun = fmaxf(r.stun, .5f); sfx(SX_HIT, .7f); js_rumble(.6f, .4f, 90); } r.d += k * (.76f - fabsf(dd)); r.w = k * 6; L.w -= k * 3; }
    bool ahead = r.s > L.s; if (ahead != r.ahead && !gOver && L.s > 60) { r.ahead = ahead; js_pop(ahead ? "PASSED" : "YOU LEAD", POP_INFO); if (!ahead && P.st != S_BAIL) trick("Overtake", 150); }
    L.rboard = sledFrame(r.s, r.d, 0, atan2f(r.w, fmaxf(8, r.v)) + r.spin, 0, r.w * .02f); poseLuge(L.rboard, r.look, r.stun > 0, 0, r.w * .1f, L.rrig);
}
static void streamHill(int budget) {
    int k0 = imax(0, (int)((L.s - 45) / (SPL * HSTEP))), k1 = imin((HN - 2) / SPL, k0 + 10); for (auto& s : gStrip) if (s.used && (s.k < k0 || s.k > k1)) s.used = false;
    for (int k = k0; k <= k1 && budget > 0; k++) { bool have = false; Strip* f = nullptr; for (auto& s : gStrip) { if (s.used && s.k == k) have = true; if (!s.used) f = &s; } if (!have && f) { buildStrip(k, *f); gGenTotal++; budget--; } } gLoaded = k1 - k0 + 1; while (L.spawned <= k1) spawnStrip(L.spawned++);
}
static void startLuge(u32 seed) {
    Look keep = P.look; buildHill(seed); for (auto& s : gStrip) s.used = false; gOb.clear(); L = Luge(); L.v = 9; L.d = 2; L.r.ahead = false; L.r.s = 1; L.r.d = -2; L.r.v = 9; L.r.look = makeLook(seed * 31 + 7); lookName(seed * 31 + 7, L.r.name, 64); P.look = keep; P.st = S_GROUND; L.y = hillPos(0, 2).y; L.vy = -hillS(0).sl * L.v; streamHill(12);
    C.yaw = hillS(6).th; C.off = 0; C.pitch = 0; C.dist = 3.6f; L.camH = 0;
}
static void updateLuge(float dt) {
    P.t += dt; P.inv -= dt; P.bombCd -= dt; P.bombs = fminf(5, P.bombs + dt * .3f); L.scrape -= dt; if (!gOver) L.clock += dt;
    if (P.st == S_BAIL) { bailStep(dt); if (P.st != S_BAIL) { float s, d; hillFind(P.p.x, P.p.z, s, d); L.s = clampf(s, 0, LUGE_LEN - 5); L.d = clampf(d, -4, 4); L.v = 13; L.w = L.lean = L.roll = L.rollTo = L.drift = L.boost = 0; L.air = false; L.y = hillPos(L.s, L.d).y; L.vy = -hillS(L.s).sl * L.v; P.st = S_GROUND; P.inv = 2; } else { float s, d; hillFind(P.rag[0].x, P.rag[0].z, s, d); L.s = s; } }
    else {
        bool hop = In.hit(B_JUMP); if (hop) P.charge = 0; if (P.charge >= 0) { P.charge += dt; if (!In.down(B_JUMP)) { if (!L.air) { launch(5 + 3.4f * sat(P.charge / .5f)); sfx(SX_POP, .7f); js_rumble(.3f, .3f, 50); St.ollies++; } P.charge = -1; } }
        bool flying = L.air && L.airT > .1f; if (flying && In.hit(B_FLIP)) L.rollTo += TAU * (In.lx < -.2f ? -1 : 1);
        if (L.roll != L.rollTo) { float d = L.rollTo - L.roll, st = 11.5f * dt; if (fabsf(d) <= st) { L.roll = L.rollTo; int n = (int)roundf(fabsf(L.roll) / TAU); if (flying) trick(n > 2 ? "STACK OVERFLOW" : n == 2 ? "Double Roll" : "Barrel Roll", 250.f * n); } else L.roll += sgn(d) * st; }
        if (flying && In.down(B_GRAB)) { float g0 = L.grab; L.grab += dt; if (g0 < .15f && L.grab >= .15f) trick("Starfish", 180); if (L.grab > .15f) P.pts += 380 * dt; } else L.grab = 0;
        bool sl = In.down(B_SLIDE) && !flying && L.v > 9; if (sl) { if (fabsf(L.lean) > .3f) L.drift += dt; if (R.p(dt * 50)) puff(PF_DUST, P.p, P.v * .3f + V(R.r(-1, 1), .8f, R.r(-1, 1)), .28f, .5f, L.drift > .5f ? ink(0, .9f, .4f, MAT_UNLIT) : ink(.12f, .05f, .05f)); } else if (L.sliding) { if (L.drift > .5f) { L.boost = .45f + .6f * sat(L.drift - .5f); trick("Slide Boost", 100); St.drift++; sfx(SX_BOOST, .6f); js_rumble(.3f, .7f, 120); } L.drift = 0; } L.sliding = sl;
        if (In.hit(B_BOMB) && P.bombCd <= 0) { if (P.bombs >= 1) { P.bombs -= 1; P.bombCd = .22f; sfx(SX_THROW, .5f); if (Bomb* b = gBomb.add()) { b->t = 0; b->foe = -1; b->p = P.p + V(0, .7f, 0) + P.fwd * .8f; b->v = P.v + P.fwd * 24.f + V(0, 2.6f, 0); } } else { sfx(SX_UI, .5f, .6f); js_pop("OUT OF BOMBS", POP_INFO); } }
        for (float left = dt; left > 1e-5f && P.st != S_BAIL;) { float h = fminf(left, 1 / 120.f); left -= h; lugeStep(h); }
        if (P.st != S_BAIL) {
            HillAt g = hillS(L.s); v3 f = hDir(g.th), rt = hRt(g.th); float yaw = clampf(atan2f(L.w, fmaxf(8, L.v)), -.6f, .6f) + (L.sliding ? L.lean * .75f : 0); L.yaw = damp(L.yaw, yaw, 12, dt); float gy = g.p.y + hillOff(g.i, g.t, L.d); P.board = sledFrame(L.s, L.d, fmaxf(0, L.y - gy), L.yaw, L.roll, L.lean * .2f);
            P.p = hillPos(L.s, L.d, fmaxf(0, L.y - gy)); P.v = f * L.v + rt * L.w + V(0, L.vy, 0); P.fwd = P.board.f; P.up = P.board.u; P.st = flying && L.air ? S_AIR : S_GROUND; P.sliding = L.sliding || L.brake; P.crouch = damp(P.crouch, L.brake ? 1 : 0, 12, dt); P.armUp = damp(P.armUp, L.grab > .05f ? 1 : 0, 14, dt); poseLuge(P.board, P.look, P.crouch, P.armUp, L.lean, P.rig);
            if (L.brake && !L.air && L.v > 5) for (int s = 0; s < 2; s++) if (R.p(dt * 60)) puff(PF_DUST, P.rig.j[s ? J_LFT : J_RFT], V(R.r(-1, 1), 1, R.r(-1, 1)) + P.v * .4f, .2f, .5f, ink(.15f, 0, .1f));
            if (L.boost > 0) puff(PF_FIRE, P.board.at(V(R.r(-.1f, .1f), .12f, -.7f)), P.v * .7f, .22f, .22f); L.top = fmaxf(L.top, L.v); P.score += L.v * dt * 2; if (P.mult && !L.air) { P.idle += dt; if (P.idle > 1.5f) bank(); }
        }
    }
    lugeObjects(dt); updateRival(dt); int z = zoneAt(L.s); if (z > L.zone && !gOver) { L.zone = z; char b[40]; snprintf(b, sizeof b, "BREAKPOINT  %d:%04.1f", (int)L.clock / 60, fmodf(L.clock, 60)); js_pop(b, POP_BIG); P.bombs = 5; P.focus = fminf(1, P.focus + .4f); sfx(SX_WIN, .7f); }
    if (!gOver && L.s >= LUGE_LEN && P.st != S_BAIL) { if (P.mult) bank(); gOver = 1; gResult = L.r.s < L.s ? 1 : 2; P.score += gResult == 1 ? 5000 : 0; js_pop(gResult == 1 ? "RACE WON" : "RACE LOST", gResult == 1 ? POP_BIG : POP_BAD); sfx(gResult == 1 ? SX_WIN : SX_FAIL); }
    streamHill(1);
}
static void lugeCamera(float dt) {
    bool down = P.st == S_BAIL; HillAt g = hillS(L.s), a = hillS(L.s + 9 + L.v * .22f); v3 at = down ? P.rag[J_HIP] : P.p; float tall = G.aspect < 1 ? 1 : 0;
    float look = In.rx * 2.8f * gRealDt + In.mx * .0024f; if (fabsf(look) > .0005f) C.manual = .8f; else C.manual -= gRealDt; if (C.manual > 0) C.off = wrapPi(C.off - look); else C.off = damp(C.off, 0, 5, dt);
    C.yaw += wrapPi(mixf(g.th, a.th, .6f) - L.yaw * .25f - C.yaw) * (1 - expf(-7 * dt)); C.pitch = damp(C.pitch, (g.sl + a.sl) * .5f, 6, dt); gCamYaw = wrapPi(C.yaw + C.off); C.air = damp(C.air, L.air && !down ? 1 : 0, 4, dt); static float low = 0; low = damp(low, L.camH, 9, dt);
    C.dist = damp(C.dist, (down ? 6 : 3.3f + tall * .9f + L.v * .016f + C.air * 1.2f), 5, dt); v3 f = hDir(gCamYaw); f.y = -C.pitch; float up = mixf(down ? 2.4f : 1.32f + tall * .2f + C.air * .4f, .66f, down ? 0 : low); C.tgt = down ? dampv(C.tgt, at, 9, dt) : at; C.pos = C.tgt - f * C.dist + V(0, up, 0); C.tgt = C.tgt + V(0, 0, 0); float gh = hillHeight(C.pos.x, C.pos.z) + .4f; if (C.pos.y < gh) C.pos.y = gh;
    G.fov = C.fov = damp(C.fov, 1.0f + sat((L.v - 10) / 38) * .42f + (gSlow < .6f ? -.1f : 0), 4, gRealDt);
}
static float lugeLean() { return L.lean * sat(L.v / 20) * .11f; }
static v3 lugeAim() { bool down = P.st == S_BAIL; v3 f = hDir(gCamYaw); f.y = -C.pitch; return down ? C.tgt : C.tgt + f * 7.f + V(0, .75f, 0); }

// ---- drawing -----------------------------------------------------------------------------------------------------
static void drawLuge() {
    if (L.r.s > L.s - 40 && L.r.s < L.s + 320) { sMatOver = MAT_CHAR; drawPerson(L.rrig, L.r.look, fabsf(L.r.s - L.s) < 40); drawSled(L.rboard, L.r.look); sMatOver = 0; v3 p = L.rboard.p + V(0, 1.5f + sinf(gTime * 5) * .08f, 0); draw(IM_BOX, p, axisAngle(V(.577f, .577f, .577f), gTime * 2), V(.12f, .12f, .12f), ink(0, 0, 1, MAT_UNLIT)); }
    Ink dk = ink(.92f, 0, .1f), glass = ink(.75f, 0, .15f);
    for (int i = 0; i < gOb.n; i++) {
        Ob& o = gOb[i]; if (o.dead || o.s > L.s + 345) continue; Frame F = sledFrame(o.s, o.d, 0, o.v < 0 ? PI : 0, 0, 0);
        if (o.type <= OB_TRUCK) { v3 c = G.cam - F.p; float y = dot(c, F.u); if (fabsf(dot(c, F.r)) < OB_W[o.type] + .5f && fabsf(dot(c, F.f)) < OB_L[o.type] + 1.2f && y > (o.type == OB_TRUCK ? .95f : -1) && y < (o.type == OB_TRUCK ? 4.2f : 1.9f)) continue; }      // never film from inside a truck
        quat q = F.q(); Ink c = WALLS[1 + o.var % 7]; auto B = [&](float x, float y, float z, float a, float b, float e, Ink k, int m = IM_BOX) { draw(m, F.at(V(x, y, z)), q, V(a, b, e), k); };
        switch (o.type) {
        case OB_CAR: B(0, .62f, 0, .95f, .32f, 2.2f, c); B(0, 1.08f, -.2f, .8f, .26f, 1.1f, glass); B(0, 1.37f, -.2f, .78f, .05f, 1.0f, c); for (int s = -1; s < 2; s += 2) { for (int e = -1; e < 2; e += 2) drawLink(IM_TUBE, F.at(V(s * .75f, .33f, e * 1.35f)), F.at(V(s * 1.0f, .33f, e * 1.35f)), .33f, dk); B(s * .6f, .7f, 2.2f, .2f, .1f, .04f, ink(0, .6f, 0, MAT_UNLIT)); B(s * .6f, .7f, -2.2f, .22f, .09f, .04f, ink(0, 0, 1, MAT_UNLIT)); } break;
        case OB_TRUCK: B(0, 2.35f, -1.2f, 1.3f, 1.2f, 4.9f, c); B(0, 1.25f, -1.2f, 1.25f, .1f, 4.9f, dk); B(0, 2.0f, 5.0f, 1.2f, .85f, 1.15f, mixInk(c, ink(0, 0, 1), .6f)); B(0, 2.4f, 6.16f, 1.0f, .32f, .03f, glass); for (int s = -1; s < 2; s += 2) { static const float WZ[4] = {-5.2f, -4.0f, 3.4f, 5.4f}; for (float z : WZ) drawLink(IM_TUBE, F.at(V(s * 1.12f, .55f, z)), F.at(V(s * 1.42f, .55f, z)), .55f, dk); B(s * .9f, 1.35f, -6.12f, .2f, .09f, .04f, ink(0, 0, 1, MAT_UNLIT)); B(s * .8f, 1.35f, 6.18f, .2f, .12f, .04f, ink(0, .6f, 0, MAT_UNLIT)); } B(0, 1.13f, -6.12f, .95f, .06f, .03f, ink(0, 1, 0, MAT_UNLIT)); B(0, 1.1f, 6.15f, .95f, .06f, .03f, ink(0, 1, 0, MAT_UNLIT)); break;
        case OB_HAY: B(0, .45f, 0, .92f, .45f, .5f, ink(0, .75f, 0)); for (int s = -1; s < 2; s += 2) B(s * .4f, .45f, 0, .04f, .46f, .51f, ink(.4f, .5f, .2f)); break;
        case OB_CONE: B(0, .03f, 0, .24f, .03f, .24f, ink(0, .4f, 1)); drawLink(IM_TUBE, F.at(V(0, .05f, 0)), F.at(V(0, .35f, 0)), .15f, ink(0, .4f, 1)); drawLink(IM_TUBE, F.at(V(0, .35f, 0)), F.at(V(0, .62f, 0)), .08f, ink(0, 0, 0)); break;
        case OB_BARREL: B(0, .5f, 0, .38f, .5f, .38f, ink(0, .1f, 1), IM_TUBE); B(0, .5f, 0, .4f, .08f, .4f, ink(1, 0, 0), IM_TUBE); break;
        case OB_RAMP: { Frame K = turned(F, 0, 0, -.27f); draw(IM_BOX, F.at(V(0, .6f, 0)), K.q(), V(1.15f, .06f, 2.45f), ink(0, 1, 0)); for (int s = 0; s < 3; s++) draw(IM_BOX, F.at(V(0, .67f + (s - 1) * .36f, (s - 1) * 1.3f)), K.q(), V(.8f, .03f, .16f), ink(0, 0, 1)); B(0, .55f, 2.2f, 1.1f, .55f, .06f, dk); break; }
        case OB_INLINE: for (int s = 0; s < 3; s++) { float g = fmodf(gTime * 3 + s, 3) < 1 ? 1.f : 0.f; for (int e = -1; e < 2; e += 2) { Frame K = turned(F, e * -.7f, 0, 0); draw(IM_BOX, F.at(V(e * .42f, .04f, (s - 1) * 1.5f)), K.q(), V(.14f, .03f, .62f), g > 0 ? ink(0, 0, 0, MAT_UNLIT) : ink(0, 0, 1, MAT_UNLIT)); } } break;
        case OB_LEAK: { v3 p = F.at(V(0, 1, 0)); for (int k = 0; k < 4; k++) draw(IM_BOX, p + V(cosf(gTime * 2 + k * PI / 2) * .5f, sinf(gTime * 3 + k) * .2f, sinf(gTime * 2 + k * PI / 2) * .5f), axisAngle(V(0, 1, 0), -gTime * 2 - k * PI / 2), V(.18f, .18f, .18f), k & 1 ? ink(0, 1, 0, MAT_GLOW) : ink(0, 0, 1, MAT_GLOW)); break; }
        }
    }
}
