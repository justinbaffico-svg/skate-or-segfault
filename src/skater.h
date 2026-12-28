// skater.h - the rider: ground/transition physics, tricks, grinds, wallrides, manuals, blast jumps, bails.
#pragma once
#include "rig.h"

enum { B_JUMP = 1, B_FLIP = 2, B_GRAB = 4, B_GRIND = 8, B_MAN = 16, B_SLIDE = 32, B_SLOW = 64, B_BOMB = 128, B_PLANT = 256 };
struct Input { float lx, ly, rx, ry, mx, my; u32 btn, prev; bool down(u32 b) const { return btn & b; } bool hit(u32 b) const { return btn & ~prev & b; } bool rel(u32 b) const { return ~btn & prev & b; } };
static Input In;

EM_JS(void, js_pop, (const char* s, int kind), { if (Module.pop) Module.pop(UTF8ToString(s), kind); });
enum { POP_TRICK, POP_BIG, POP_BAD, POP_INFO };

struct Stats { float ollies, flips, grabs, grindM, manualM, bytes, foes, stomps, air, spin, blastJ, wallM, bank, combo, leaks, chain, maxMult, drift, smash; };
static Stats St;                                 // lifetime counters; tasks watch these

struct FlipDef { const char* name; float pts, roll, yaw, pitch, dur; };
static const FlipDef FLIPS[9] = {{"Kickflip", 100, 1, 0, 0, .42f}, {"Hardflip", 250, 1, -.5f, 0, .5f}, {"Varial Flip", 220, 1, .5f, 0, .48f}, {"Pop Shove-It", 120, 0, .5f, 0, .38f}, {"Heelflip", 110, -1, 0, 0, .42f},
    {"Laser Flip", 450, -1, -1, 0, .6f}, {"360 Flip", 400, 1, 1, 0, .58f}, {"Inward Heel", 260, -1, .5f, 0, .5f}, {"Impossible", 350, 0, 0, 1, .55f}};
static const char* GRABS[9] = {"Indy", "Nosegrab", "Method", "Tailgrab", "Melon", "Dangling Pointer", "Null Grab", "Stalefish", "Madonna"};
static int dir9(float x, float y) { bool l = x < -.4f, r = x > .4f, u = y > .4f, d = y < -.4f; return u && r ? 5 : u && l ? 8 : d && r ? 7 : d && l ? 6 : u ? 1 : d ? 3 : r ? 2 : l ? 4 : 0; }

enum { S_GROUND, S_AIR, S_GRIND, S_WALL, S_BAIL };
constexpr float GRAV = 20, CRUISE = 12.5f;

struct Skater {
    v3 p, v, up, fwd; int st = S_AIR; float t = 0, tr = 0; Look look; float stance = 1;
    bool vert = false; v3 vertN; float vertT = 1, charge = -1, coyote = 0, yawR = 0, spinA = 0, flipA = 0, flipR = 0, airTop = 0, airY0 = 0; bool blastAir = false, wentPitch = false;
    int fl = -1; float flT = 0; int gr = -1; float grT = 0, grindBuf = 0, grindCd = 0, flipBuf = 0;
    Seg seg; float segT = 0, segDir = 1, sp = 0, bal = 0, balV = 0, balT = 0, gYaw = 0; int gKind = 0;
    bool man = false; float manT = 0; v3 wallN; float slideT = 0; bool sliding = false;
    float bombs = 3, focus = .35f, inv = 0, push = 0, land = 0, landT = 9, stuck = 0, bombCd = 0, hitT = 0;
    // combo
    float pts = 0; int mult = 0; char names[160] = ""; int trickN = 0; float idle = 0; const char* hist[24]; int hn = 0; float comboTop = 0; double score = 0; float best = 0; char bestName[96] = "";
    v3 rag[J_N], ragP[J_N]; Rig rig; Frame board; float crouch = 0, armUp = 0, lean = 0, tuck = 0;
};
static Skater P;
static bool gLive = false;                       // false on the title screen
static float gCamYaw = 0;
static void onBank(float value, int mult);       // game.h
static void throwBomb();

static void trick(const char* name, float pts, bool multi = true) {
    int rep = 0; for (int i = 0; i < P.hn; i++) if (P.hist[i] == name) rep++; if (P.hn < 24) P.hist[P.hn++] = name;
    P.pts += pts * powf(.7f, rep); if (multi) P.mult++; P.idle = 0; P.bombs = fminf(5, P.bombs + .22f); P.focus = fminf(1, P.focus + .012f + pts * .00005f); P.trickN++;
    size_t n = strlen(P.names), m = strlen(name); if (n + m + 4 >= sizeof P.names) { memmove(P.names, P.names + 60, n - 59); n = strlen(P.names); } if (n) { strcat(P.names, " + "); } strcat(P.names, name);
    St.maxMult = fmaxf(St.maxMult, P.mult); sfx(SX_TRICK, .28f, 1 + fminf(P.mult, 14) * .06f); js_pop(name, POP_TRICK);
}
static void dropCombo() { P.pts = 0; P.mult = 0; P.names[0] = 0; P.hn = 0; P.idle = 0; }
static void bank() {
    if (!P.mult) { dropCombo(); return; } float v = floorf(P.pts) * P.mult; P.score += v; St.bank += v; St.combo = fmaxf(St.combo, v); if (v > P.best) { P.best = v; snprintf(P.bestName, sizeof P.bestName, "%s", P.names); }
    int m = P.mult; dropCombo(); onBank(v, m);
}
static void bail(const char* why) {
    if (P.st == S_BAIL || P.inv > 0) return; P.st = S_BAIL; P.t = 0; P.man = false; P.fl = P.gr = -1; bool had = P.mult > 1; dropCombo(); for (int i = 0; i < J_N; i++) { P.rag[i] = P.rig.j[i]; P.ragP[i] = P.rag[i] - (P.v * .9f + R.dir() * 1.5f + V(0, 1.5f, 0)) * (1 / 120.f); }
    sfx(SX_BAIL, .8f); js_rumble(1, .6f, 260); gTrauma = fminf(1, gTrauma + .35f); js_pop(had ? "SEGMENTATION FAULT" : why, POP_BAD); P.charge = -1; P.focus = fmaxf(0, P.focus - .1f);
}
static void toAir(bool vert = false, v3 vn = V(0, 0, 1)) {
    P.st = S_AIR; P.t = 0; P.vert = vert; P.vertN = vn; P.spinA = 0; P.flipA = 0; P.flipR = 0; P.wentPitch = false; P.man = false; P.airY0 = P.airTop = P.p.y; P.blastAir = false; P.coyote = .14f; P.sliding = false; P.yawR = 0;
    if (vert) { P.vertT = fmaxf(.35f, 2 * P.v.y / GRAV); P.up = normOr(vn, V(0, 1, 0)); P.fwd = V(0, 1, 0); }
}
static float jumpV() { return 6.4f + 3.8f * sat(P.charge / .55f); }
static void ollie(v3 n) {
    float j = jumpV(); P.charge = -1; St.ollies++; sfx(SX_POP, .7f, R.r(.94f, 1.06f)); js_rumble(.15f, .5f, 50);
    if (P.st == S_AIR) { P.v.y += P.vert ? j * .42f : j; P.coyote = 0; if (P.vert) P.vertT = fmaxf(.35f, 2 * P.v.y / GRAV); return; }
    v3 v = P.v; bool steep = n.y < .55f && v.y > 2; P.v = v + norm(V(n.x * .25f, 1, n.z * .25f)) * (steep ? j * .5f : j); P.p.y += .05f; if (steep) toAir(true, normOr(flat(n), P.vertN)); else toAir(); P.coyote = 0;
    for (int i = 0; i < 4; i++) puff(PF_DUST, P.p, V(R.r(-2, 2), .5f, R.r(-2, 2)), .22f, .4f, ink(.1f, .05f, .05f));
}
static void bonk(v3 n) { float k = dot(P.v, n); if (k < -7) { sfx(SX_LAND, .8f, .7f); js_rumble(.5f, .3f, 90); gTrauma = fminf(1, gTrauma + .15f); } if (k < 0) P.v = P.v - n * (k * 1.25f); }

static bool wallAt(v3 p, v3& n) {                // resolves the body against voxels; returns the push-out normal
    bool any = false; n = V(0, 0, 0);
    for (int h = 0; h < 2; h++) for (int k = 0; k < 4; k++) { v3 d = V(DX[k], 0, DZ[k]); v3 q = p + d * .36f + V(0, h ? 1.25f : .55f, 0); if (solidAt(q)) { n = n - d; any = true; } }
    if (any) n = normOr(n, V(0, 0, 0)); return any;
}
static void arenaClamp(v3& p, v3& v) { if (!gArena) return; float* q = &p.x; float* w = &v.x; for (int i = 0; i < 3; i += 2) { if (q[i] < ARENA0) { q[i] = ARENA0; w[i] = fabsf(w[i]) * .6f; } if (q[i] > ARENA1) { q[i] = ARENA1; w[i] = -fabsf(w[i]) * .6f; } } }

// ---- grinding ----------------------------------------------------------------------------------
static bool findSeg(v3 p, v3 v, float reach, bool assist, Seg& out, float& tt) {
    float best = reach; bool ok = false; int cx = ci(p.x), cz = ci(p.z);
    for (int dz = -1; dz < 2; dz++) for (int dx = -1; dx < 2; dx++) if (Chunk* c = chunkAt(cx + dx, cz + dz)) for (int i = 0; i < c->ns; i++) {
        const Seg& s = c->s[i]; if (assist && s.kind != SEG_RAIL && s.kind != SEG_LEDGE && s.kind != SEG_PIPE) continue;
        v3 ab = s.b - s.a; float L2 = dot(ab, ab), t = sat(dot(p - s.a, ab) / L2); v3 q = s.a + ab * t; v3 d = q - p; if (d.y > .95f || d.y < -1.7f) continue; float dist = len(V(d.x, d.y * .6f, d.z)); if (dist > best) continue;
        if (assist && fabsf(dot(norm(flat(ab)), normOr(flat(v), V(0, 0, 0)))) < .75f) continue; if (s.kind == SEG_ROOF && !solidAt(q + V(.3f, -.5f, .3f)) && !solidAt(q + V(-.3f, -.5f, .3f)) && !solidAt(q + V(.3f, -.5f, -.3f)) && !solidAt(q + V(-.3f, -.5f, -.3f))) continue;
        best = dist; out = s; tt = t; ok = true;
    }
    return ok;
}
static void startGrind(const Seg& s, float t) {
    v3 d = norm(s.b - s.a); float along = dot(P.v, d), sp = len(flat(P.v)); P.seg = s; P.segT = t * len(s.b - s.a); if (fabsf(along) < 1.2f) along = dot(P.fwd, d) >= 0 ? 1 : -1; P.segDir = sgn(along); P.sp = clampf(fmaxf(fabsf(along), sp * .8f), 7, 24);
    float cr = fabsf(cross(normOr(flat(P.v), d), d).y); int k = dir9(In.lx, In.ly); static const char* N[] = {"50-50", "Nosegrind", "Boardslide", "5-0", "Smith"}; P.gKind = k == 1 ? 1 : k == 3 ? 3 : (k == 2 || k == 4 || cr > .72f) ? 2 : k > 4 ? 4 : 0;
    bool fresh = P.st != S_GRIND; P.st = S_GRIND; P.t = 0; P.vert = false; P.bal = R.r(-.12f, .12f); P.balV = 0; P.balT = fresh ? 0 : P.balT; P.fl = P.gr = -1; P.flipA = 0; P.man = false; P.gYaw = P.gKind == 2 ? PI * .5f * (R.p(.5f) ? 1 : -1) : 0;
    trick(s.kind == SEG_PIPE ? "Pipeline Grind" : s.kind == SEG_ROOF ? "Roofline Grind" : N[P.gKind], s.kind == SEG_ROOF ? 300 : s.kind == SEG_PIPE ? 250 : 120); sfx(SX_GRINDON, .7f, R.r(.9f, 1.1f)); js_rumble(.3f, .6f, 70);
}
static void grindStep(float dt) {
    v3 ab = P.seg.b - P.seg.a; float L = len(ab); v3 d = ab * (1 / L), dir = d * P.segDir; P.sp += -dir.y * GRAV * .5f * dt - P.sp * .025f * dt; P.sp = fmaxf(P.sp, 5.5f); P.segT += P.sp * P.segDir * dt; St.grindM += P.sp * dt; P.pts += P.sp * dt * 14; P.idle = 0;
    v3 tgt = P.seg.a + d * clampf(P.segT, 0, L) + V(0, .05f, 0); P.p = P.t < .12f ? dampv(P.p + dir * P.sp * dt, tgt, 30, dt) : tgt; P.v = dir * P.sp; P.fwd = dir; P.up = dampv(P.up, norm(V(0, 1, 0)), 14, dt);
    P.balT += dt; float hard = 1 + P.balT * .35f; P.balV += (P.bal * 5.2f * hard + sinf(gTime * 2.3f + P.segT) * .9f * hard + In.lx * 11) * dt; P.balV *= expf(-1.6f * dt); P.bal += P.balV * dt; P.focus = fminf(1, P.focus + .035f * dt);
    if (R.p(dt * 70)) puff(PF_SPARK, P.p, dir * -R.r(2, 7) + V(R.r(-2, 2), R.r(2, 6), R.r(-2, 2)), .035f, R.r(.2f, .45f), ink(0, 1, R.p(.4f), MAT_UNLIT));
    if (fabsf(P.bal) > 1) { P.v += V(0, 3, 0); bail("SLIPPED"); return; }
    if (P.charge >= 0 && In.rel(B_JUMP)) { v3 side = cross(V(0, 1, 0), dir); float j = jumpV(); P.v = dir * P.sp + side * (-In.lx * 4.5f) + V(0, j, 0); P.charge = -1; P.p.y += .1f; toAir(); P.coyote = 0; P.grindCd = .3f; St.ollies++; sfx(SX_POP, .7f); return; }
    if (P.seg.kind == SEG_ROOF && P.t > .1f) { v3 q = P.p; if (!solidAt(q + V(.3f, -.6f, .3f)) && !solidAt(q + V(-.3f, -.6f, .3f)) && !solidAt(q + V(.3f, -.6f, -.3f)) && !solidAt(q + V(-.3f, -.6f, -.3f))) { toAir(); P.grindCd = .2f; return; } }
    if (P.segT < 0 || P.segT > L) {              // ran out of rail: link onto whatever continues it, else fly off
        v3 e = P.segT < 0 ? P.seg.a : P.seg.b; int cx = ci(e.x), cz = ci(e.z); const Seg* bs = nullptr; float bd = .35f; bool ba = true; v3 old = dir;
        for (int dz = -1; dz < 2; dz++) for (int dx = -1; dx < 2; dx++) if (Chunk* c = chunkAt(cx + dx, cz + dz)) for (int i = 0; i < c->ns; i++) { const Seg& s = c->s[i]; if (s.kind != P.seg.kind || (len(s.a - P.seg.a) < .01f && len(s.b - P.seg.b) < .01f)) continue; float a = len(s.a - e), b = len(s.b - e); if (a < bd && dot(norm(s.b - s.a), old) > .3f) { bs = &s; ba = true; bd = a; } if (b < bd && dot(norm(s.a - s.b), old) > .3f) { bs = &s; ba = false; bd = b; } }
        if (bs) { P.seg = *bs; P.segDir = ba ? 1 : -1; P.segT = ba ? 0.01f : len(bs->b - bs->a) - .01f; return; }
        P.v = dir * P.sp + V(0, 3.2f, 0); P.p.y += .08f; toAir(); P.grindCd = .25f;
    }
}

// ---- landing -----------------------------------------------------------------------------------
static void landOn(const Surf& s) {
    v3 n = s.n; float impact = -dot(P.v, n); bool wasVert = P.vert; float air = P.t, hgt = P.airTop - P.airY0;
    if (P.fl >= 0) { if (P.flT < FLIPS[P.fl].dur * .72f) { P.p.y = s.h; bail("NOT CAUGHT"); return; } trick(FLIPS[P.fl].name, FLIPS[P.fl].pts); St.flips++; P.fl = -1; }
    float fa = fmodf(fabsf(P.flipA), TAU); if (fa > 1.35f && fa < TAU - 1.35f) { P.p.y = s.h; bail("UPSIDE DOWN"); return; }
    if (P.gr >= 0) { P.gr = -1; }
    int fr = (int)((fabsf(P.flipA) + 1.4f) / TAU); if (fr) { static const char* bf[] = {"Backflip", "Double Backflip", "STACK OVERFLOW"}; static const char* ff[] = {"Frontflip", "Double Front", "STACK UNDERFLOW"}; trick((P.flipA < 0 ? bf : ff)[imin(fr, 3) - 1], 500.f * fr * fr); }
    int hs = (int)((fabsf(P.spinA) + .55f) / PI); St.spin = fmaxf(St.spin, hs * 180.f); if (hs) { static const char* sn[] = {"180", "360", "540", "720", "900", "1080", "1260"}; trick(sn[imin(hs, 7) - 1], 100.f * hs * hs); }
    if (hgt > 5) { char b[48]; snprintf(b, sizeof b, "%.0fm AIR", hgt); js_pop(b, POP_INFO); P.pts += hgt * 40; } St.air = fmaxf(St.air, hgt);
    float sp0 = len(P.v); v3 v = P.v - n * dot(P.v, n); float sp = len(v); if (wasVert || s.kind == SK_VERT || s.kind == SK_POOL) sp = fmaxf(sp, sp0 * .94f);
    v3 dir = normOr(v, normOr(proj(P.fwd, n), V(0, 0, 1))); v3 f = normOr(proj(P.fwd, n), dir); float c = dot(f, dir);
    if (sp > 3) { if (fabsf(c) < .5f) { js_pop("SKETCHY", POP_INFO); sp *= .7f; P.pts *= .8f; } if (c < 0) P.stance = -P.stance; } else dir = f;
    if (impact > 36 && n.y > .9f && !P.blastAir && P.inv <= 0) { P.p.y = s.h; bail("TOO HOT"); return; }
    P.v = dir * sp; P.fwd = dir; P.up = n; P.p.y = s.h; P.st = S_GROUND; P.vert = false; P.land = sat(impact / 14); P.landT = 0; P.idle = 0; P.flipA = 0; P.slideT = 0; P.tr = 0;
    sfx(SX_LAND, .35f + .5f * sat(impact / 14), R.r(.92f, 1.08f)); js_rumble(sat(impact / 22), .3f, 60); if (impact > 7) { gTrauma = fminf(1, gTrauma + impact * .009f); for (int i = 0; i < 8; i++) { float a = i * TAU / 8; puff(PF_DUST, P.p, V(cosf(a) * 4, .4f, sinf(a) * 4), .3f + impact * .012f, .5f, ink(.1f, .06f, .04f)); } } (void)air;
}

// ---- states ------------------------------------------------------------------------------------
static void groundStep(float dt) {
    Surf cur = surfaceAt(P.p); v3 n = cur.n; float sp = len(P.v); v3 dir = sp > .25f ? normOr(proj(P.v, n), proj(P.fwd, n)) : normOr(proj(P.fwd, n), V(0, 0, 1)); if (dot(P.v, dir) < 0) sp = 0;
    bool slide = In.down(B_SLIDE) && sp > 5 && !P.man && n.y > .8f; float turn = -In.lx * mixf(3.5f, 2.0f, sat(sp / 20)) * (slide ? 1.6f : 1.f) * (P.man ? .6f : 1.f); dir = norm(rotv(dir, n, turn * dt));
    bool push = gLive && !P.man && !slide && (In.ly > .15f || (fabsf(In.lx) > .4f && In.ly > -.35f)); if (push && sp < CRUISE) { sp += (sp < 6 ? 13 : 8) * (1.08f - sp / CRUISE) * dt; P.push += dt; } else P.push = 0;
    if (In.ly < -.45f && !P.man && n.y > .8f) sp = fmaxf(0, sp - 17 * dt);
    if (slide) { P.sliding = true; if (fabsf(In.lx) > .3f) P.slideT += dt; if (R.p(dt * 40)) puff(PF_DUST, P.p - dir * .3f, V(R.r(-1, 1), .6f, R.r(-1, 1)), .25f, .5f, P.slideT > .55f ? ink(0, .9f, .4f, MAT_UNLIT) : ink(.12f, .05f, .05f)); }
    else if (P.sliding) { P.sliding = false; if (P.slideT > .55f) { sp += 4 + 5 * sat(P.slideT - .55f); trick("Slide Boost", 80); St.drift++; sfx(SX_BOOST, .6f); js_rumble(.3f, .7f, 120); } P.slideT = 0; }
    sp += -GRAV * .5f * dir.y * dt; sp -= (.3f + (sp > CRUISE ? (sp - CRUISE) * .28f : 0)) * dt; if (sp < 0) { if (n.y < .98f) { dir = -dir; P.stance = -P.stance; sp = .5f; } else sp = 0; }
    P.v = dir * sp; P.fwd = dir; if (P.charge >= 0 && In.rel(B_JUMP)) { ollie(n); return; }
    int k = (int)(sp * dt / .11f) + 1; float h = dt / k;
    for (int i = 0; i < k; i++) {
        v3 np = P.p + P.v * h; v3 wn; if (wallAt(np, wn)) { if (dot(P.v, wn) < 0) { bonk(wn); np = P.p + P.v * h; if (wallAt(np, wn)) { P.p += wn * .06f; if (len(P.v) < 3) { P.fwd = normOr(P.fwd + wn * 1.6f, wn); P.v = P.fwd * 2.5f; P.p += wn * .05f; } return; } } }
        Surf s = surfaceAt(np); float dh = s.h - np.y; bool steep = (cur.kind == SK_VERT || cur.kind == SK_POOL) && n.y < .4f;
        if (P.v.y > 1.2f && (steep || cur.lip) && (s.lip || dh > .16f || s.kind != cur.kind)) {       // off the lip: hold the wall line so you come back to it
            v3 ln = cur.lipN; float v = len(P.v); v3 lat = proj(flat(P.v), ln); lat = lat * fminf(1, .9f); float ll = len(lat); P.v = lat + V(0, sqrtf(fmaxf(v * v - ll * ll, 4)), 0); P.p = P.p + ln * .1f; P.p.y = fmaxf(P.p.y, cur.h) + .05f; toAir(true, ln); if (P.charge >= .0f && !In.down(B_JUMP)) P.charge = -1; return; }
        if (cur.n.y > .9f && s.h < np.y - .2f && (s.kind == SK_POOL || s.kind == SK_VERT) && P.charge < 0) {   // drop in
            v3 q = np + s.lipN * .22f; Surf w = surfaceAt(V(q.x, np.y, q.z)); if (w.kind == s.kind) { float v = fmaxf(len(P.v), 5); v3 down = norm(proj(V(0, -1, 0), w.n)), lat = proj(flat(P.v), s.lipN) * .6f; P.p = V(q.x, w.h, q.z); P.v = norm(down * v + lat) * v; P.fwd = norm(P.v); cur = w; n = w.n; continue; } }
        if (dh > .5f) { v3 a = V(np.x, P.p.y, P.p.z), b = V(P.p.x, P.p.y, np.z); bool ax = surfaceAt(a).h - P.p.y > .5f; if (ax) bonk(V(-sgn(P.v.x), 0, 0)); else bonk(V(0, 0, -sgn(P.v.z))); (void)b; P.v.y = 0; return; }
        float away = dot(P.v, s.n); if (dh < -.3f || (away > 1.6f && dh < -.035f)) { P.p = np; toAir(); return; }
        np.y = s.h; if (s.n.y < .999f || n.y < .999f) { float v = len(P.v); P.v = normOr(proj(P.v, s.n), P.fwd) * v; } P.p = np; cur = s; n = s.n;
    }
    P.fwd = normOr(P.v, P.fwd); if (len(P.v) < .3f) P.fwd = dir; P.up = norm(dampv(P.up, n, 20, dt)); P.p.y = surfaceAt(P.p).h;
    if (In.down(B_MAN) && n.y > .75f && sp > 1.5f) {
        if (!P.man) { P.man = true; P.manT = 0; P.bal = R.r(-.1f, .1f); P.balV = 0; trick(In.ly > .4f ? "Nose Manual" : "Manual", 60); }
        P.manT += dt; float hard = 1 + P.manT * .3f; P.balV += (P.bal * 4.2f * hard + sinf(gTime * 1.9f) * .8f * hard + In.lx * 9) * dt; P.balV *= expf(-1.6f * dt); P.bal += P.balV * dt; P.pts += sp * dt * 9; St.manualM += sp * dt; P.idle = 0; if (fabsf(P.bal) > 1) bail("LOST IT");
    } else { P.man = false; P.idle += dt; if (P.idle > .42f && P.mult) bank(); }
}
static void airTricks(float dt) {
    if ((In.hit(B_FLIP) || P.flipBuf > 0) && P.fl < 0) { P.flipBuf = 0; P.fl = dir9(In.lx, In.ly); P.flT = 0; P.gr = -1; sfx(SX_FLIP, .5f, R.r(.9f, 1.15f)); }
    if (P.fl >= 0) { P.flT += dt * (P.tr > 0 ? 1.f : 1.15f); if (P.flT >= FLIPS[P.fl].dur) { trick(FLIPS[P.fl].name, FLIPS[P.fl].pts); St.flips++; P.fl = -1; } }
    if (In.down(B_GRAB) && P.fl < 0) { if (P.gr < 0) { P.gr = dir9(In.lx, In.ly); P.grT = 0; } P.grT += dt; if (P.grT > .16f && P.grT - dt <= .16f) { trick(GRABS[P.gr], 180); St.grabs++; } if (P.grT > .16f) P.pts += 380 * dt; } else P.gr = -1;
}
static void airStep(float dt) {
    P.coyote -= dt; if (P.charge >= 0 && In.rel(B_JUMP)) { if (P.coyote > 0) ollie(V(0, 1, 0)); P.charge = -1; }
    airTricks(dt);
    P.yawR = damp(P.yawR, P.gr >= 0 ? -In.lx * 5.2f : -In.lx * 7.4f, 9, dt); float y = P.yawR * dt; P.spinA += y; if (P.vert) y += PI / P.vertT * dt * (P.t < P.vertT ? 1 : 0);
    P.fwd = norm(proj(rotv(P.fwd, P.up, y), P.up)); v3 tu = P.vert ? norm(P.vertN + V(0, .3f, 0)) : V(0, 1, 0); P.up = norm(dampv(P.up, tu, P.vert ? 3 : 5, dt)); P.fwd = normOr(proj(P.fwd, P.up), P.fwd);
    float gap = fmaxf(0, P.p.y - surfaceAt(P.p, .3f).h), ttl = (P.v.y + sqrtf(fmaxf(0, P.v.y * P.v.y + 2 * GRAV * gap))) / GRAV; bool room = P.flipA != 0 || ttl > .62f;   // too low to flip? then you are asking for a manual
    float want = !room ? 0 : In.down(B_MAN) ? -7.6f : In.down(B_SLIDE) ? 7.6f : 0;       // back/front flips; let go and it finds its feet
    if (want != 0) { P.flipR = damp(P.flipR, want, 10, dt); P.wentPitch = true; } else if (P.wentPitch) { float a = P.flipA, base = floorf(a / TAU) * TAU, fr = (a - base) / TAU; float tgt = P.flipR < 0 ? (fr < .62f ? base : base + TAU) : (fr > .38f ? base + TAU : base); float d = tgt - a; P.flipR = clampf(d * 9, -9, 9); if (fabsf(d) < .02f) P.flipR = 0; }
    P.flipA += P.flipR * dt; P.v.y -= GRAV * dt * (P.v.y < 0 ? 1.08f : 1.f);
    if (!P.vert) { v3 side = cross(V(0, 1, 0), normOr(flat(P.v), P.fwd)); P.v += side * (-In.lx * 2.2f * dt); }
    v3 np = P.p + P.v * dt, wn; P.airTop = fmaxf(P.airTop, np.y); if (P.v.y < 0 && P.p.y < P.airY0 - .5f) P.airY0 = P.airY0;
    if (P.v.y > 0 && solidAt(np + V(0, 1.6f, 0))) P.v.y = 0;
    if (wallAt(np, wn) && dot(P.v, wn) < .5f) {
        float along = len(proj(flat(P.v), wn)); if ((In.down(B_GRIND) || P.grindBuf > 0) && !P.vert && along > 3.5f && P.grindCd <= 0) { P.st = S_WALL; P.t = 0; P.wallN = wn; P.v = proj(flat(P.v), wn) + V(0, clampf(P.v.y, 1.5f, 5), 0); P.fl = P.gr = -1; P.flipA = 0; trick("Wallride", 200); sfx(SX_LAND, .5f, 1.3f); return; }
        bonk(wn); np = P.p + P.v * dt + wn * .03f; if (wallAt(np, wn)) { np.x = P.p.x; np.z = P.p.z; }
    }
    if (P.grindCd <= 0 && P.t > .06f && (In.down(B_GRIND) || P.grindBuf > 0 || P.v.y < 0)) { Seg s; float t; bool hold = In.down(B_GRIND) || P.grindBuf > 0; if (findSeg(np, P.v, hold ? 1.75f : .6f, !hold, s, t) && !(P.vert && P.v.y > 3)) { startGrind(s, t); P.grindBuf = 0; return; } }
    Surf s = surfaceAt(V(np.x, fmaxf(P.p.y, np.y), np.z), .3f);
    if (s.h > P.p.y + .5f && s.kind != SK_ROOF) { Surf a = surfaceAt(V(np.x, P.p.y, P.p.z), .3f); if (a.h > P.p.y + .5f) { bonk(V(-sgn(P.v.x), 0, 0)); np.x = P.p.x; } else { bonk(V(0, 0, -sgn(P.v.z))); np.z = P.p.z; } s = surfaceAt(V(np.x, fmaxf(P.p.y, np.y), np.z), .3f); }
    P.p = np; if (np.y <= s.h && dot(P.v, s.n) <= .01f) { P.p.y = s.h; landOn(s); } else if (np.y < s.h) P.p.y = s.h;
}
static void wallStep(float dt) {
    P.v.y -= 6.5f * dt; v3 a = flat(P.v); float sp = len(a); P.p += P.v * dt; P.fwd = normOr(a, P.fwd); P.up = norm(dampv(P.up, norm(P.wallN * .9f + V(0, .3f, 0)), 14, dt)); P.idle = 0; P.pts += 240 * dt; St.wallM += sp * dt;
    if (R.p(dt * 30)) puff(PF_DUST, P.p - P.wallN * .2f, P.wallN * 1.5f, .18f, .35f, ink(.1f, .05f, .05f));
    v3 q = P.p - P.wallN * .7f + V(0, .5f, 0); bool on = solidAt(q); Surf s = surfaceAt(P.p, .1f);
    if (P.charge >= 0 && In.rel(B_JUMP)) { float j = jumpV(); P.v = a + P.wallN * 6.5f + V(0, j + 1.5f, 0); P.charge = -1; toAir(); P.coyote = 0; P.grindCd = .35f; trick("Wallplant", 150); sfx(SX_POP, .8f, 1.1f); return; }
    v3 wn; if (wallAt(P.p + P.fwd * .25f, wn) && dot(wn, P.fwd) < -.6f) { P.v = P.wallN * 4 + V(0, 4, 0); toAir(); P.grindCd = .4f; return; }
    if (!on || P.t > 1.8f) { P.v += P.wallN * 1.5f; toAir(); P.grindCd = .15f; return; } if (P.p.y <= s.h) { P.p.y = s.h; P.up = V(0, 1, 0); P.airY0 = P.airTop = P.p.y; landOn(s); }
}
static void bailStep(float dt) {
    float h = 1 / 120.f; int k = imax(1, imin(4, (int)(dt / h + .5f))); static const u8 L[][2] = {{0, 1}, {1, 2}, {1, 3}, {3, 4}, {1, 5}, {5, 6}, {0, 7}, {7, 8}, {0, 9}, {9, 10}, {0, 2}, {8, 10}, {3, 5}}; static const float D[] = {.48f, .3f, .38f, .3f, .38f, .3f, .48f, .46f, .48f, .46f, .74f, .3f, .5f};
    while (k--) {
        for (int i = 0; i < J_N; i++) { v3 v = (P.rag[i] - P.ragP[i]) * .996f; P.ragP[i] = P.rag[i]; P.rag[i] += v + V(0, -GRAV * h * h, 0); }
        for (int it = 0; it < 4; it++) {
            for (int i = 0; i < 13; i++) { v3 &a = P.rag[L[i][0]], &b = P.rag[L[i][1]]; v3 d = b - a; float l = len(d) + 1e-5f, e = (l - D[i]) / l * .5f; if (i >= 11 && l > D[i]) continue; a += d * e; b -= d * e; }
            for (int i = 0; i < J_N; i++) { v3& q = P.rag[i]; Surf s = surfaceAt(q + V(0, .3f, 0), .1f); if (q.y < s.h + .09f) { q.y = s.h + .09f; v3 v = q - P.ragP[i]; P.ragP[i] = q - V(v.x * .9f, 0, v.z * .9f); } if (solidAt(q)) { v3 v = q - P.ragP[i]; q = P.ragP[i]; P.ragP[i] = q + V(v.x * .4f, 0, v.z * .4f); } }
        }
    }
    P.board.p += P.v * dt; P.v.y -= GRAV * dt; float bh = surfaceAt(P.board.p + V(0, .3f, 0)).h; if (P.board.p.y < bh) { P.board.p.y = bh; P.v = V(P.v.x * .97f, fabsf(P.v.y) * .4f, P.v.z * .97f); } P.v *= expf(-.8f * dt); P.board = turned(P.board, dt * 2, dt * 5 * sat(P.v.y), 0);
    if (P.t > 1.9f || (P.t > .55f && In.hit(B_JUMP))) { v3 q = P.rag[J_HIP]; q.y += 1; Surf s = surfaceAt(q, 2); P.p = V(q.x, s.h, q.z); v3 wn; for (int i = 0; i < 20 && wallAt(P.p, wn); i++) P.p += wn * .2f; v3 f = normOr(flat(V(sinf(gCamYaw), 0, cosf(gCamYaw))), V(0, 0, 1)); P.v = f * 5; P.fwd = f; P.up = V(0, 1, 0); P.st = S_GROUND; P.inv = 1.4f; P.t = 0; P.charge = -1; P.landT = 9; P.vert = false; dropCombo(); }
}

static void posePlayer(float dt) {
    float airborne = P.st == S_AIR, ch = P.charge >= 0 ? .45f + .4f * sat(P.charge / .5f) : 0; float cr = ch; if (P.st == S_AIR) cr = P.gr >= 0 ? .85f : P.fl >= 0 ? .62f : .35f + .2f * sat(P.v.y / 8); if (P.st == S_GRIND) cr = fmaxf(ch, .42f); if (P.st == S_WALL) cr = .5f; if (P.sliding) cr = .55f; if (P.man) cr = .3f; cr = fmaxf(cr, P.land * expf(-P.landT * 7) * .95f + (P.landT < .35f ? .3f * (1 - P.landT / .35f) : 0)); cr = fmaxf(cr, .16f); if (len(P.v) > 13 && P.st == S_GROUND) cr = fmaxf(cr, .38f);
    P.crouch = damp(P.crouch, cr, 16, dt); P.armUp = damp(P.armUp, airborne ? .75f : P.st == S_GRIND || P.man ? .6f : .12f, 9, dt); P.lean = damp(P.lean, P.st == S_GROUND ? In.lx * sat(len(P.v) / 8) * (P.sliding ? .5f : .24f) : P.st == S_GRIND ? P.bal * .5f : 0, 9, dt);
    float s = P.stance; Frame B = makeFrame(P.p, P.up, P.fwd), K = B; if (P.flipA != 0) { v3 c = B.at(V(0, .9f, 0)); B.f = rotv(B.f, B.r, P.flipA); B.u = cross(B.f, B.r); B.p = c - B.u * .9f; K = B; }
    if (P.st == S_GRIND) K = turned(K, P.gYaw, 0, P.gKind == 3 ? -.32f : P.gKind == 1 ? .32f : 0); if (P.sliding) K = turned(K, -In.lx * .95f, 0, 0); if (P.man) { K = turned(K, 0, 0, -.3f + P.bal * .12f); K.p = K.p + B.u * .06f; } if (P.st == S_AIR && P.fl < 0 && P.t < .22f && !P.vert) K = turned(K, 0, 0, -.7f * sinf(P.t / .22f * PI));
    float tuck = 0; if (P.fl >= 0) { float q = smooth(P.flT / FLIPS[P.fl].dur); const FlipDef& f = FLIPS[P.fl]; tuck = sinf(q * PI) * .26f; K = turned(K, f.yaw * TAU * q * s, f.roll * TAU * q * s, f.pitch * TAU * q); v3 c = V(0, .1f, 0); K.p = B.at(V(0, -.02f, 0)) + B.u * .1f - K.dir(c); } P.board = K;
    float H = P.look.tall, hh = (.93f - .43f * P.crouch) * H + .1f, bob = P.push > 0 && P.st == S_GROUND ? sinf(P.push * 6.5f) * .02f : 0; float cd = -s; Rig& g = P.rig; auto L = [&](float x, float y, float z) { return B.at(V(x - P.lean * y * .8f, y, z)); };
    float pz = P.push > 0 && P.st == S_GROUND ? P.push * 6.5f : 0; bool kick = pz > 0; float hx = -cd * .16f * P.crouch; g.j[J_HIP] = L(hx, hh + bob, kick ? .1f : 0); float tw = P.st == S_AIR ? P.yawR * .06f : 0; g.j[J_CHEST] = L(hx + cd * (.10f + .32f * P.crouch), hh + (.46f - .15f * P.crouch) * H, .04f + tw); g.j[J_HEAD] = g.j[J_CHEST] + B.dir(norm(V(cd * .12f, 1, .14f))) * (.27f * H);
    int F_ = s > 0 ? 1 : 0; const int KN[2] = {J_LKN, J_RKN}, FT[2] = {J_LFT, J_RFT}, EL[2] = {J_LEL, J_REL}, HA[2] = {J_LHA, J_RHA}; v3 sd = B.dir(V(cd, 0, .25f)); g.up = B.u; g.side = norm(sd); g.face = norm(B.dir(V(cd * .15f, -.05f - .2f * P.crouch, 1))); if (P.st == S_GROUND && fabsf(In.lx) > .1f) g.face = norm(rotv(g.face, B.u, -In.lx * .5f)); v3 fk = P.fl >= 0 ? B.p + B.u * tuck : V(0, 0, 0); Frame FB = P.fl >= 0 ? B : K; if (P.fl >= 0) FB.p = fk;
    for (int i = 0; i < 2; i++) {                // i = 0 front, 1 back
        int k = i ? 1 - F_ : F_; float z = i ? -.27f : .25f; v3 ft = FB.at(V(0, .2f, z)); if (i && kick) { float c = cosf(pz), q = sinf(pz); ft = B.at(V(cd * .24f, .09f + fmaxf(0, q) * .16f, -.05f + c * .48f)); } if (P.gr == 5 && i) ft = B.at(V(cd * .6f, .1f, -.55f)); if (P.gr == 8 && !i) ft = B.at(V(-cd * .5f, .0f, .5f));
        v3 hp = g.j[J_HIP] + B.f * (i ? -.09f : .09f), kn; ik2(hp, ft, LEG * H, LEG * H, g.side + B.f * (i ? -.35f : .35f), kn); g.j[KN[k]] = kn; g.j[FT[k]] = ft;
        float sw = sinf(gTime * 3 + i * 2) * .03f, u = P.armUp; v3 ha = L(cd * (.04f + .2f * u) + (kick ? sinf(pz + i * PI) * .1f : 0), hh + .08f + u * .68f + sw + (i ? .08f : 0), (i ? -1 : 1) * (.52f + .13f * u) + (kick ? cosf(pz + i * PI) * .16f : 0)); if (P.st == S_GRIND || P.man) ha += B.r * (P.bal * (i ? -.3f : .3f)) + B.u * (P.bal * (i ? .3f : -.3f));
        if (P.gr >= 0) { bool use = P.gr == 6 ? false : P.gr == 1 || P.gr == 4 || P.gr == 2 || P.gr == 8 ? !i : i; float gz = P.gr == 1 ? .42f : P.gr == 3 || P.gr == 5 ? -.42f : 0, gx = P.gr == 4 || P.gr == 2 || P.gr == 7 ? -cd * .13f : cd * .13f; if (use) ha = K.at(V(gx, .12f, gz)); else ha = B.at(V(cd * .15f, 1.35f, i ? -.75f : .75f)); }
        v3 sh = g.j[J_CHEST] + B.f * (i ? -.2f : .2f), el; ik2(sh, ha, ARM * H, ARM * H, B.dir(V(-cd * .6f, -.8f, 0)), el); g.j[EL[k]] = el; g.j[HA[k]] = ha;
    }
    P.landT += dt;
}
static void drawSled(const Frame& B, const Look& l);   // luge.h
static void drawPlayer() {
    if (P.inv > 0 && P.st != S_BAIL && fmodf(P.inv, .16f) < .06f) return;
    sMatOver = MAT_CHAR; if (P.st == S_BAIL) { Rig g; memcpy(g.j, P.rag, sizeof g.j); v3 ax = norm(g.j[J_CHEST] - g.j[J_HIP]), a = normOr(g.j[J_REL] - g.j[J_LEL], V(1, 0, 0)); g.up = ax; g.side = normOr(cross(a, ax), V(0, 0, 1)); g.face = g.side; drawPerson(g, P.look, true); } else drawPerson(P.rig, P.look, true);
    if (gHill) drawSled(P.board, P.look); else drawBoard(P.board, P.look); sMatOver = 0;
}
static void updateSkater(float dt) {
    P.t += dt; P.tr += dt; P.inv -= dt; P.grindCd -= dt; P.grindBuf -= dt; P.flipBuf -= dt; P.bombCd -= dt; P.bombs = fminf(5, P.bombs + dt * .34f);
    if (gLive && P.st != S_BAIL) { if (In.hit(B_JUMP)) P.charge = 0; if (P.charge >= 0) { if (In.down(B_JUMP) || In.rel(B_JUMP)) P.charge += dt; else P.charge = -1; } if (In.hit(B_GRIND)) P.grindBuf = .28f; if (In.hit(B_FLIP)) P.flipBuf = .16f; if (In.hit(B_BOMB) && P.bombCd <= 0) { if (P.bombs >= 1) throwBomb(); else { sfx(SX_UI, .5f, .6f); js_pop("OUT OF BOMBS", POP_INFO); } } }
    float left = dt; while (left > 1e-5f) { float h = fminf(left, 1 / 120.f); left -= h; switch (P.st) { case S_GROUND: groundStep(h); break; case S_AIR: airStep(h); break; case S_GRIND: grindStep(h); break; case S_WALL: wallStep(h); break; case S_BAIL: bailStep(h); left = 0; break; } In.prev = (In.prev & ~(B_JUMP | B_FLIP)) | (In.btn & (B_JUMP | B_FLIP)); }
    arenaClamp(P.p, P.v); if (P.st != S_BAIL) { if (solidAt(P.p + V(0, .8f, 0))) { P.stuck += dt; if (P.stuck > .25f) { P.stuck = 0; queueBlast(P.p + V(0, 1, 0), 3, 0, BL_COMBO); } } else P.stuck = 0; if (P.p.y < -12) { P.p.y = 2; P.v = V(0, 0, 0); } }
    if (gLive && P.st != S_BAIL && len(P.v) > 5) if (Chunk* c = chunkOf(P.p.x, P.p.z)) { v3 o = c->org(); for (int i = 0; i < c->np; i++) { Prop& q = c->p[i]; if (!q.alive || q.type == PR_CAR || P.p.y > 1.2f) continue; v3 w = o + V(q.x, 0, q.z); if (len(flat(P.p - w)) > .62f) continue; q.alive = false; c->dirty = true; fxProp(q, w + V(0, .5f, 0), P.p - P.fwd); St.smash++; P.pts += P.mult ? 50 : 0; P.score += 50; sfx(SX_LAND, .8f, .8f); js_rumble(.4f, .4f, 70); if (q.type == PR_BARREL) queueBlast(w + V(0, .7f, 0), 4, .05f, BL_CHAIN); } }
}
