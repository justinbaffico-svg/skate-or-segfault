// game.h - rules: Garbage Collectors, bystanders, tasks, combo detonations, camera, quality, and versus turns.
#pragma once
#include "skater.h"

enum { M_TITLE, M_FREE, M_RUN, M_HIDE, M_SEEK, M_LUGE };
static void lugeBlast(v3 p, float r, int fl); static void lugeCamera(float dt); static v3 lugeAim(); static float lugeLean(); static void startLuge(u32 seed);      // luge.h
static int gMode = M_TITLE, gOver = 0, gResult = 0; static float gLeft = -1, gModeT = 0, gHeat = 0, gGcPause = 0, gGcAcc = 0, gGlitch = 0, gSlow = 1; static bool gFlashOk = true;
static float HUD[64];

// ---- bombs ---------------------------------------------------------------------------------------
struct Bomb { v3 p, v; float t; int foe; }; static Pool<Bomb, 16> gBomb;
struct Foe { v3 p, v; float cd, aim, hp, yaw, lid, hurt, ph; u8 big; }; static Pool<Foe, 8> gFoe;
struct Shot { v3 p, v; float t; }; static Pool<Shot, 24> gShot;
struct Ped { v3 p, v; float yaw, t, ph; u8 st; Look look; bool lite; }; static Pool<Ped, 26> gPed;
enum { PD_IDLE, PD_CHEER, PD_FLEE, PD_FLY };
static v3 eye() { return P.p + P.up * 1.1f; }

static void throwBomb() {
    P.bombs -= 1; P.bombCd = .22f; sfx(SX_THROW, .5f); js_rumble(.1f, .4f, 40); Bomb* b = gBomb.add(); if (!b) return; b->t = 0; b->foe = -1; v3 cf = V(sinf(gCamYaw), 0, cosf(gCamYaw)); float best = .8f;
    for (int i = 0; i < gFoe.n; i++) { v3 d = gFoe[i].p - eye(); float L = len(d); if (L > 48) continue; float c = dot(norm(flat(d)), cf) - L * .003f; if (c > best && rayVox(eye(), gFoe[i].p) > .95f) { best = c; b->foe = i; } }
    if (b->foe >= 0) { b->p = eye(); v3 d = gFoe[b->foe].p - b->p; b->v = norm(d) * 38 + V(0, 1, 0); return; }
    if (P.st == S_AIR || P.st == S_WALL) { b->p = P.p - V(0, .4f, 0); b->v = P.v + V(0, -26, 0); return; }        // straight down: ride the blast
    v3 f = normOr(flat(P.fwd), cf); if (dot(f, cf) > .2f) f = norm(f + cf); b->p = eye() + f * .4f; b->v = f * (len(P.v) + 17) + V(0, 4.5f, 0);
}
static void updateBombs(float dt) {
    for (int i = 0; i < gBomb.n;) {
        Bomb& b = gBomb[i]; b.t += dt; if (b.foe >= 0 && b.foe < gFoe.n) { v3 d = gFoe[b.foe].p - b.p; b.v = dampv(b.v, norm(d) * 42, 9, dt); } else b.v.y -= 16 * dt;
        v3 np = b.p + b.v * dt; bool boom = b.t > 1.7f || solidAt(np) || np.y < surfaceAt(np + V(0, .5f, 0)).h + .1f; for (int k = 0; k < gFoe.n && !boom; k++) boom = len(gFoe[k].p - np) < (gFoe[k].big ? 2.4f : 1.4f);
        if (R.p(dt * 60)) puff(PF_SPARK, b.p + V(0, .25f, 0), R.dir() * 3.f, .025f, .2f, ink(0, 1, .3f, MAT_UNLIT)); if (boom) { v3 at = b.p; gBomb.kill(i); blastNow(at, 5.6f, 0); continue; } b.p = np; i++;
    }
}

// ---- versus ----------------------------------------------------------------------------------------
struct Mine { v3 p; bool on; }; static struct { v3 core; bool placed, open, dead; float lock, need, ping, hot; Mine m[3]; int nm; u32 ghost; float found; char lockName[48]; } Vs;
constexpr int TRN = 300; static v3 gTrail[TRN], gRec[TRN]; static int gTrailN = 0, gRecN = 0; static float gRecT = 0; static bool gCold = false;
static const v3 SPAWN = {32, 0, 6};

static void plant() {
    v3 at = P.p + P.up * .1f; float d = len(flat(P.p - SPAWN));
    if (!Vs.placed) { if (d < 22) { js_pop("TOO CLOSE TO SPAWN", POP_INFO); sfx(SX_UI, .6f, .6f); return; } Vs.placed = true; Vs.core = at + V(0, .55f, 0); js_pop("CORE HIDDEN", POP_BIG); sfx(SX_PICK, .9f, .7f); js_rumble(.4f, .8f, 200); return; }
    if (Vs.nm >= 3) { js_pop("NO MINES LEFT", POP_INFO); return; } if (d < 10) { js_pop("TOO CLOSE TO SPAWN", POP_INFO); return; } Vs.m[Vs.nm++] = {at, true}; js_pop("MINE SET", POP_INFO); sfx(SX_CHARGE, .6f);
}

// ---- events ----------------------------------------------------------------------------------------
static void onFreed(int cells, v3 at, bool collapse) {
    St.bytes += cells * 64.f; if (gMode == M_FREE || gMode == M_RUN) gHeat = fminf(5, gHeat + cells * .0012f); if (P.mult) P.pts += cells * .8f; else P.score += cells;
    if (collapse) { sfxAt(SX_CRUMBLE, at, 1); float n = sat(1 - len(at - G.cam) / 90); gTrauma = fminf(1, gTrauma + n * .5f); js_rumble(n * .8f, n, 500); if (gLive && n > .15f && cells > 150) { char b[48]; snprintf(b, sizeof b, "free(%d KB)", cells * 64 / 1024); js_pop(b, POP_BIG); if (P.mult) trick("Demolition", 400); } }
}
static void killFoe(int i) { Foe f = gFoe[i]; gFoe.kill(i); for (int k = 0; k < gBomb.n; k++) gBomb[k].foe = -1; St.foes++; P.score += f.big ? 2500 : 500; gHeat = fmaxf(0, gHeat - .25f); for (int k = 0; k < (f.big ? 40 : 16); k++) spawnDebris(f.p + R.dir() * .5f, R.dir() * R.r(4, 13) + V(0, 5, 0), R.r(.1f, .3f), k & 1 ? ink(.75f, 0, .1f) : ink(.2f, .8f, 0), R.r(2, 4)); queueBlast(f.p, f.big ? 7.5f : 3.4f, .02f, BL_CHAIN); if (P.mult || P.st != S_GROUND) trick("free(gc)", 350); else js_pop("free(gc)", POP_INFO); }
static void onBlast(v3 p, float r, int fl) {
    if (gMode == M_LUGE) { lugeBlast(p, r, fl); return; }
    v3 d = eye() - p; float L = len(d), reach = r + 3.2f;
    if (gLive && L < reach && P.st != S_BAIL && !(fl & BL_COMBO)) {
        if (fl & BL_MINE) bail("MINE"); else {
            float f = 1 - .6f * L / reach; if (P.st == S_GRIND) { P.v = V(0, 0, 0) + P.fwd * P.sp; } bool was = P.st == S_AIR && P.blastAir; if (P.st != S_AIR) { v3 v = P.v; P.p.y += .1f; toAir(); P.v = v; } P.coyote = 0; P.vert = false;
            P.v.y = fmaxf(P.v.y, 0) * .55f + 15.5f * f * clampf(r / 5.6f, .6f, 1.2f); v3 h = flat(d); P.v += normOr(h, V(0, 0, 0)) * fminf(len(h) * 1.5f, 3.5f); P.blastAir = true; P.airY0 = P.p.y; P.airTop = P.p.y; if (!was) St.chain = 0; St.chain++; St.blastJ++; trick(fl & BL_CHAIN ? "Shockwave Surf" : was ? "Double Blast" : "Blast Jump", 150 + 50 * St.chain); P.hitT = .25f; P.idle = 0; } }
    for (int i = 0; i < gFoe.n;) { if (len(gFoe[i].p - p) < r + (gFoe[i].big ? 2.2f : 1.4f)) { gFoe[i].hp -= 1; gFoe[i].hurt = .3f; gFoe[i].v += norm(gFoe[i].p - p) * 9; if (gFoe[i].hp <= 0) { killFoe(i); continue; } } i++; }
    for (int i = 0; i < gShot.n;) if (len(gShot[i].p - p) < r + 1) gShot.kill(i); else i++;
    for (int i = 0; i < gPed.n; i++) { Ped& q = gPed[i]; v3 e = q.p - p; float l = len(e); if (l < r + 1.5f) { q.st = PD_FLY; q.v = norm(e + V(0, 2.5f, 0)) * 11; q.t = 0; } else if (l < r + 22) { q.st = PD_FLEE; q.t = R.r(2, 4); q.yaw = atan2f(e.x, e.z) + R.r(-.4f, .4f); } }
    if (gMode == M_SEEK) { if (Vs.placed && !Vs.dead && len(Vs.core - p) < r + 1.2f && !(fl & BL_MINE)) { if (Vs.open) { Vs.dead = true; Vs.found = gModeT; gResult = 1; gOver = 1; queueBlast(Vs.core, 9, .05f, BL_COMBO); gGlitch = 1; sfx(SX_WIN); js_pop("CORE DESTROYED", POP_BIG); } else { char b[64]; snprintf(b, sizeof b, "LOCKED: LAND A %d COMBO", (int)Vs.need); js_pop(b, POP_BAD); sfx(SX_UI, .8f, .5f); } } }
    if (gMode == M_SEEK) for (auto& m : Vs.m) if (m.on && len(m.p - p) < r) { m.on = false; queueBlast(m.p + V(0, .4f, 0), 4, .1f, 0); }
}
static void onBank(float v, int m) {
    char b[64]; snprintf(b, sizeof b, m >= 3 ? "%d  x%d  DETONATED" : "%d  x%d", (int)v, m); js_pop(b, m >= 3 ? POP_BIG : POP_INFO); sfx(SX_BANK, .7f, 1 + fminf(m, 12) * .03f);
    for (int i = 0; i < gPed.n; i++) if (gPed[i].st == PD_IDLE && len(gPed[i].p - P.p) < 30) { gPed[i].st = PD_CHEER; gPed[i].t = 2.5f; }
    if (gMode == M_SEEK && !Vs.open && v >= Vs.need) { Vs.open = true; js_pop("CORE UNLOCKED", POP_BIG); sfx(SX_WIN, .8f, 1.2f); } if (gMode == M_HIDE && v > Vs.lock) Vs.lock = v;
    if (m >= 3) { blastNow(P.p + V(0, .8f, 0), fminf(2.8f + m * .75f, 15), BL_COMBO); P.v = P.v + P.fwd * fminf(m * .6f, 6); P.inv = fmaxf(P.inv, .5f); }
    if (m >= 10) { gGlitch = 1; js_pop("SEGFAULT", POP_BIG); for (int i = 0; i < 9; i++) { float a = i * TAU / 9; queueBlast(P.p + V(sinf(a) * 17, 1.5f, cosf(a) * 17), 6, .15f + i * .05f, BL_COMBO); } P.bombs = 5; P.focus = 1; }
}

// ---- tasks ------------------------------------------------------------------------------------------
struct TaskDef { const char* text; float* stat; float a, step; bool peak; float unit; };
static const TaskDef TD[] = {   // the first seven teach the controls, in order
    {"Hold {J}, release to ollie", &St.ollies, 1, 0, false, 1}, {"Ollie, then {F} for a flip trick", &St.flips, 1, 0, false, 1}, {"Throw {B} at something: free 4 KB", &St.bytes, 4096, 0, false, 1024}, {"Ollie, then {B} in the air: blast jump", &St.blastJ, 1, 0, false, 1},
    {"Hold {G} near a rail: grind 15 m", &St.grindM, 15, 0, false, 1}, {"Chain tricks to x3. Land it. It detonates.", &St.maxMult, 3, 0, true, 1}, {"Hold {M} as you land: manual keeps a combo alive", &St.manualM, 10, 0, false, 1},
    {"Free %g KB of city", &St.bytes, 64 * 1024, 48 * 1024, false, 1024}, {"Bank a %g point combo", &St.combo, 4000, 4000, true, 1}, {"Get %g m of air", &St.air, 9, 3, true, 1}, {"Grind %g m", &St.grindM, 60, 40, false, 1}, {"Destroy %g Garbage Collectors", &St.foes, 2, 1, false, 1}, {"Stomp %g Garbage Collectors", &St.stomps, 1, 1, false, 1},
    {"Land a %g", &St.spin, 540, 180, true, 1}, {"Reach a x%g multiplier", &St.maxMult, 7, 2, true, 1}, {"Wallride %g m", &St.wallM, 20, 15, false, 1}, {"Plug %g memory leaks", &St.leaks, 1, 1, false, 1}, {"Chain %g blast jumps in one air", &St.chain, 2, 1, true, 1}, {"Smash %g street things", &St.smash, 6, 4, false, 1}, {"Manual %g m", &St.manualM, 50, 25, false, 1}};
constexpr int NTUT = 7, NTD = sizeof TD / sizeof TD[0]; struct Task { int d; float base, goal, flash; }; static Task gTask[3]; static int gTut = 0, gLevel[NTD], gDone = 0; static char gTaskTxt[3][96];
EM_JS(void, js_save, (int tut), { if (Module.saveTut) Module.saveTut(tut); });
static void newTask(int i) {
    int d; if (gTut < NTUT) { d = gTut++; for (int k = 0; k < 3; k++) if (k != i && gTask[k].d == d) d = gTut < NTUT ? gTut++ : NTUT; } else { bool dup; int g = 0; do { d = R.i(NTUT, NTD - 1); dup = false; for (int k = 0; k < 3; k++) dup |= k != i && gTask[k].d == d; } while (dup && g++ < 40); }
    const TaskDef& t = TD[d]; float goal = fminf(t.a + t.step * gLevel[d], t.peak && t.stat == &St.spin ? 1080 : 1e9f); if (t.peak) *t.stat = 0; gTask[i] = {d, *t.stat, goal, 0}; snprintf(gTaskTxt[i], sizeof gTaskTxt[i], t.text, goal / t.unit);
}
static float taskProg(int i) { Task& t = gTask[i]; if (t.goal <= 0) return 0; const TaskDef& d = TD[t.d]; return sat((d.peak ? *d.stat : *d.stat - t.base) / t.goal); }
static void updateTasks(float dt) {
    if (gMode != M_FREE && gMode != M_RUN) return;
    for (int i = 0; i < 3; i++) { Task& t = gTask[i]; if (t.flash > 0) { t.flash -= dt; if (t.flash <= 0) newTask(i); continue; } if (taskProg(i) >= 1) { t.flash = 1.4f; gLevel[t.d]++; gDone++; P.score += 1000 + 500 * gLevel[t.d]; P.bombs = 5; P.focus = fminf(1, P.focus + .3f); if (gMode == M_RUN) { gLeft += 12; js_pop("+12 SEC", POP_INFO); } sfx(SX_WIN, .6f); if (t.d < NTUT) js_save(t.d + 1); } }
}

// ---- garbage collectors ------------------------------------------------------------------------------
static void updateFoes(float dt) {
    static float spawnT = 3; gHeat = fmaxf(0, gHeat - dt * .008f); int want = gHeat < 1 ? 0 : (int)gHeat; if (gMode != M_FREE && gMode != M_RUN) { want = 0; gFoe.clear(); gShot.clear(); return; }
    spawnT -= dt; if (gFoe.n < want && spawnT <= 0 && P.st != S_BAIL) { spawnT = 5.5f - gHeat * .6f; float a = gCamYaw + R.r(-.9f, .9f); if (Foe* f = gFoe.add()) { *f = {}; f->p = P.p + V(sinf(a) * 46, 26, cosf(a) * 46); f->cd = R.r(1.5f, 3); f->ph = R.r(0, 6); f->big = gHeat > 4.4f && R.p(.4f); f->hp = f->big ? 3 : 1; js_pop(f->big ? "MAJOR GC" : "GARBAGE COLLECTOR", POP_BAD); sfx(SX_CHARGE, .5f, .6f); } }
    for (int i = 0; i < gFoe.n;) {
        Foe& f = gFoe[i]; f.hurt -= dt; f.ph += dt; v3 fw = normOr(flat(P.v), V(sinf(gCamYaw), 0, cosf(gCamYaw))), sd = V(fw.z, 0, -fw.x); v3 tgt = P.p + fw * (13.f + 3 * i) + sd * (sinf(f.ph * .5f + i * 2) * 8) + V(0, 4.2f + sinf(f.ph * 1.3f) * 1.1f + (f.big ? 2 : 0), 0);
        v3 d = tgt - f.p; f.v = dampv(f.v, d * 1.6f + flat(P.v) * .8f, 2.6f, dt); float sp = len(f.v); if (sp > 27) f.v *= 27 / sp; v3 ah = f.p + norm(f.v) * 2.2f; if (solidAt(ah) || solidAt(f.p)) { f.v.y = fmaxf(f.v.y, 0) + 60 * dt; f.v.x *= .9f; f.v.z *= .9f; } f.p += f.v * dt; float g = roughHeight(f.p.x, f.p.z) + 1.6f; if (f.p.y < g) f.p.y = g;
        v3 to = eye() - f.p; float L = len(to); f.yaw += wrapPi(atan2f(to.x, to.z) - f.yaw) * (1 - expf(-6 * dt)); f.lid = damp(f.lid, f.aim > 0 ? 1 : 0, 12, dt);
        if (P.st != S_BAIL && P.inv <= 0 && L < 45) { if (f.aim > 0) { f.aim -= dt; if (f.aim <= 0) { v3 lead = eye() + P.v * (L / 30) * .8f; int n = f.big ? 3 : 1; for (int k = 0; k < n; k++) if (Shot* s = gShot.add()) { v3 q = norm(lead - f.p); q = rotv(q, V(0, 1, 0), (k - (n - 1) * .5f) * .16f); *s = {f.p + q, q * 30, 0}; } sfxAt(SX_SHOT, f.p, .8f); f.cd = R.r(2.6f, 4.2f); } } else if ((f.cd -= dt) <= 0 && rayVox(f.p, eye()) > .98f) { f.aim = .85f; sfxAt(SX_CHARGE, f.p, .8f, 1.2f); } } else f.aim = 0;
        v3 r = P.p - f.p; if (P.st == S_AIR && P.v.y < 2 && len(flat(r)) < (f.big ? 2.4f : 1.5f) && r.y > -.9f && r.y < 1.7f) { P.v.y = 12.5f; P.v += P.fwd * 2; P.airY0 = P.airTop = P.p.y; St.stomps++; trick("Stomp", 400); js_rumble(.7f, .7f, 120); f.hp -= 1; f.hurt = .3f; if (f.hp <= 0) { killFoe(i); continue; } }
        if (len(r) > 130) { gFoe.kill(i); continue; } i++;
    }
    for (int i = 0; i < gShot.n;) { Shot& s = gShot[i]; s.t += dt; s.p += s.v * dt; if (len(s.p - eye()) < 1.05f && P.inv <= 0 && P.st != S_BAIL) { gGcPause = .75f; gGcAcc = 0; dropCombo(); P.v *= .55f; P.sp *= .7f; P.inv = 2; sfx(SX_PAUSE); js_rumble(1, 0, 300); js_pop("GC PAUSE", POP_BAD); gShot.kill(i); continue; } if (s.t > 3 || solidAt(s.p) || s.p.y < roughHeight(s.p.x, s.p.z)) { for (int k = 0; k < 6; k++) puff(PF_CHIP, s.p, R.dir() * 5.f, .12f, .4f, ink(.9f, 0, .5f)); gShot.kill(i); continue; } i++; }
}
static void drawFoes() {
    for (int i = 0; i < gFoe.n; i++) {
        Foe& f = gFoe[i]; float k = f.big ? 2.f : 1.f, sh = f.hurt > 0 ? sinf(f.hurt * 90) * .12f : 0; Frame F = makeFrame(f.p + V(sh, 0, 0), norm(V(0, 1, 0) + f.v * .018f), V(sinf(f.yaw), 0, cosf(f.yaw))); quat q = F.q(); Ink body = f.hurt > 0 ? ink(0, 0, 0, MAT_UNLIT) : f.big ? ink(.1f, .9f, .1f) : ink(.45f, .05f, .12f), dk = ink(.92f, 0, .1f);
        if (f.big) { draw(IM_ROUND, F.p, q, V(1.7f, .95f, 1.05f), body); draw(IM_BOX, F.at(V(0, -.3f, 0)), q, V(1.62f, .1f, 1.02f), dk); } else { draw(IM_TUBE, F.p, q, V(.47f, .55f, .47f), body); for (int b = -1; b < 2; b++) draw(IM_TUBE, F.at(V(0, b * .32f, 0)), q, V(.5f, .035f, .5f), dk); }
        Frame Ld = F; Ld.p = F.at(V(0, .58f * (f.big ? 1.65f : 1), -.45f * k)); Ld = turned(Ld, 0, 0, -f.lid * 1.1f); if (f.big) draw(IM_ROUND, Ld.at(V(0, .06f, .95f)), Ld.q(), V(1.75f, .1f, 1.1f), dk); else { draw(IM_TUBE, Ld.at(V(0, .04f, .45f)), Ld.q(), V(.53f, .05f, .53f), dk); draw(IM_ROUND, Ld.at(V(0, .13f, .45f)), Ld.q(), V(.13f, .05f, .05f), dk); }
        v3 e = F.at(V(0, .1f * k, .44f * (f.big ? 2.25f : 1))); draw(IM_BALL, e, q, V(.24f, .24f, .13f) * k, ink(0, 0, 0, MAT_UNLIT)); float pu = f.aim > 0 ? .15f : .09f; draw(IM_BALL, e + F.f * (.1f * k), q, V(pu, pu, .06f) * k, f.aim > 0 ? ink(0, .2f, 1, MAT_UNLIT) : ink(1, 0, 0, MAT_UNLIT));
        for (int s = -1; s < 2; s += 2) { v3 a = F.at(V(s * .5f * (f.big ? 3.4f : 1), -.1f, 0)), b = a + F.r * (s * .32f) + F.u * (-.3f + sinf(f.ph * 4 + s) * .06f), c = b + F.f * .35f - F.u * .1f; drawLink(IM_LIMB, a, b, .06f, dk); drawLink(IM_LIMB, b, c, .05f, dk); draw(IM_ROUND, c, q, V(.12f, .05f, .12f), ink(0, 0, 1)); }
        if (R.p(.5f)) puff(PF_FIRE, F.at(V(R.r(-.2f, .2f), -.6f * k, 0)), F.u * -5.f, .22f * k, .28f);
        if (f.aim > 0) { v3 d = norm(eye() - f.p); float w = .012f + .03f * (1 - f.aim / .85f); drawLink(IM_BOX, f.p + d * .8f, eye(), fmodf(f.aim, .12f) < .06f ? w : w * .4f, ink(0, 0, 1, MAT_UNLIT)); }
    }
    for (int i = 0; i < gShot.n; i++) { Shot& s = gShot[i]; Frame F = makeFrame(s.p, V(0, 1, 0), s.v); F = turned(F, 0, s.t * 9, 0); quat q = F.q(); for (int k = -1; k < 2; k += 2) draw(IM_BOX, F.at(V(k * .17f, 0, 0)), q, V(.085f, .32f, .1f), ink(0, 0, 1, MAT_UNLIT)); }
    for (int i = 0; i < gBomb.n; i++) { Bomb& b = gBomb[i]; draw(IM_BALL, b.p, QI, V(.24f, .24f, .24f), ink(1, 0, 0)); draw(IM_TUBE, b.p + V(0, .24f, 0), QI, V(.07f, .06f, .07f), ink(.6f, 0, 0)); draw(IM_BALL, b.p + V(0, .37f, 0), QI, V(.08f, .08f, .08f), ink(0, 1, .2f, MAT_UNLIT)); }
}

// ---- bystanders: spawned and freed with the chunks they stand in ----------------------------------------
static void onChunkIn(Chunk& c) {
    Rng r(hash3(c.cx, 31337 + (int)(gSeed & 0xffff), c.cz)); int n = gFxLod < 1 ? c.peds / 2 : c.peds; v3 o = c.org();
    for (int i = 0; i < n; i++) { Ped* p = gPed.add(); if (!p) return; float t = r.r(9, 55); int s = r.i(0, 3); *p = {}; p->p = o + (s == 0 ? V(t, 0, 7.6f) : s == 1 ? V(t, 0, 56.4f) : s == 2 ? V(7.6f, 0, t) : V(56.4f, 0, t)); p->yaw = r.r(0, TAU); p->look = makeLook(r.next()); p->ph = r.r(0, 9); }
}
static void onChunkOut(Chunk& c) { for (int i = 0; i < gPed.n;) if (ci(gPed[i].p.x) == c.cx && ci(gPed[i].p.z) == c.cz) gPed.kill(i); else i++; }
static void updatePeds(float dt) {
    for (int i = 0; i < gPed.n; i++) {
        Ped& q = gPed[i]; float d = len(q.p - P.p); if (d > 110) continue; q.ph += dt; q.t -= dt;
        if (q.st == PD_FLY) { q.v.y -= GRAV * dt; q.p += q.v * dt; if (solidAt(q.p + V(0, .5f, 0))) { q.v.x *= -.5f; q.v.z *= -.5f; q.p += flat(q.v) * dt * 2; } float h = roughHeight(q.p.x, q.p.z); if (q.p.y <= h) { q.p.y = h; if (q.v.y < -5) { q.v.y *= -.35f; q.v.x *= .6f; q.v.z *= .6f; } else { q.v = V(0, 0, 0); q.st = PD_FLEE; q.t = 3; q.yaw = R.r(0, TAU); } } continue; }
        if (q.st == PD_FLEE) { v3 f = V(sinf(q.yaw), 0, cosf(q.yaw)); v3 np = q.p + f * 5.2f * dt; if (solidAt(np + f * .5f + V(0, .5f, 0)) || roughHeight(np.x + f.x, np.z + f.z) != 0) q.yaw += 2.4f; else q.p = V(np.x, 0, np.z); }
        else { v3 e = P.p - q.p; if (d < 25) q.yaw += wrapPi(atan2f(e.x, e.z) - q.yaw) * (1 - expf(-4 * dt)); if (d < 2.4f && len(P.v) > 5) { v3 s = V(P.fwd.z, 0, -P.fwd.x); q.st = PD_FLY; q.v = s * (dot(-e, s) > 0 ? 5.f : -5.f) + V(0, 5.5f, 0); } }
        if (q.t <= 0) q.st = PD_IDLE;
    }
}
static void drawPeds() {
    for (int i = 0; i < gPed.n; i++) {
        Ped& q = gPed[i]; v3 e = q.p - G.cam; float d = len(e); if (d > 95 || (d > 6 && dot(e, G.camF) < 0)) continue; Rig g; v3 up = V(0, 1, 0), f = V(sinf(q.yaw), 0, cosf(q.yaw)); if (q.st == PD_FLY) { up = norm(rotv(up, V(f.z, 0, -f.x), q.ph * 7)); f = normOr(proj(f, up), V(0, 0, 1)); } Frame B = makeFrame(q.p, up, f); if (q.st == PD_FLY) B.p = q.p + V(0, .8f, 0) - up * .8f; float H = q.look.tall, run = q.st == PD_FLEE ? 1 : 0, c = q.ph * (run ? 13 : 2.2f), hop = q.st == PD_CHEER ? fabsf(sinf(q.ph * 8)) * .28f : run ? fabsf(sinf(c)) * .08f : 0; B.p.y += hop;
        g.up = B.u; g.side = B.f; g.face = B.f; float br = sinf(c) * .012f; g.j[J_HIP] = B.at(V(0, .92f * H, 0)); g.j[J_CHEST] = B.at(V(0, 1.38f * H + br, run * .14f)); g.j[J_HEAD] = B.at(V(0, 1.66f * H + br, run * .2f));
        for (int s = 0; s < 2; s++) { float sg = s ? 1.f : -1.f, sw = sinf(c + s * PI) * run; v3 ft = B.at(V(sg * .11f, .06f + run * fmaxf(0, cosf(c + s * PI)) * .28f, sw * .42f)), k, el; ik2(g.j[J_HIP] + B.r * sg * .09f, ft, LEG * H, LEG * H, B.f, k); v3 ha = q.st == PD_CHEER || q.st == PD_FLY ? B.at(V(sg * .42f, 1.95f + sinf(q.ph * 11 + s) * .1f, .1f)) : run ? B.at(V(sg * .26f, 1.15f, .15f - sw * .35f)) : B.at(V(sg * .27f, .86f, .1f)); ik2(g.j[J_CHEST] + B.r * sg * .2f, ha, ARM * H, ARM * H, B.f * -.6f + B.r * sg * .5f, el); g.j[s ? J_RKN : J_LKN] = k; g.j[s ? J_RFT : J_LFT] = ft; g.j[s ? J_REL : J_LEL] = el; g.j[s ? J_RHA : J_LHA] = ha; }
        drawPerson(g, q.look, d < 26);
    }
}

// ---- leaks (collectibles) --------------------------------------------------------------------------------
static float gLeakD = -1, gLeakA = 0;
static void updateLeaks() {
    gLeakD = -1; float best = 1e9f; if (gMode != M_FREE && gMode != M_RUN) return;
    for (auto& c : gChunks) if (c.used && c.hasLeak) { v3 d = c.leak - P.p; float L = len(d); if (L < best) { best = L; gLeakD = L; gLeakA = wrapPi(atan2f(d.x, d.z) - gCamYaw); } if (len(c.leak - eye()) < 2.5f) { c.hasLeak = false; St.leaks++; P.score += 1500; P.bombs = 5; P.focus = 1; if (gMode == M_RUN) gLeft += 8; js_pop(gMode == M_RUN ? "LEAK PLUGGED  +8 SEC" : "LEAK PLUGGED", POP_BIG); sfx(SX_PICK); js_rumble(.3f, .8f, 150); for (int i = 0; i < 24; i++) puff(PF_CHIP, c.leak, R.dir() * R.r(4, 11), .14f, .8f, ink(0, i & 1, 1, MAT_UNLIT)); } }
}
static void drawLeaks() { if (gMode != M_FREE && gMode != M_RUN) return; for (auto& c : gChunks) if (c.used && c.hasLeak) { v3 p = c.leak + V(0, sinf(gTime * 2) * .15f, 0); for (int i = 0; i < 4; i++) draw(IM_BOX, p + V(cosf(gTime * 2 + i * PI / 2) * .5f, sinf(gTime * 3 + i) * .2f, sinf(gTime * 2 + i * PI / 2) * .5f), axisAngle(V(0, 1, 0), -gTime * 2 - i * PI / 2), V(.16f, .16f, .16f), i & 1 ? ink(0, 1, 0, MAT_GLOW) : ink(0, 0, 1, MAT_GLOW)); draw(IM_TUBE, p + V(0, 32, 0), QI, V(.07f, 30, .07f), ink(0, 0, 1, MAT_UNLIT)); } }

// ---- versus update/draw --------------------------------------------------------------------------------------
static void updateVersus(float dt) {
    if (gMode == M_HIDE) { gRecT -= dt; if (gRecT <= 0 && gRecN < TRN) { gRecT = .25f; gRec[gRecN++] = P.st == S_BAIL ? P.rag[J_HIP] : P.p; } if (In.hit(B_PLANT)) plant(); }
    if (gMode == M_SEEK && !gOver) {
        float d = len(Vs.core - P.p); Vs.hot = sat(1 - (d - 4) / 85); Vs.ping -= gRealDt; if (Vs.ping <= 0) { Vs.ping = mixf(1.9f, .16f, Vs.hot * Vs.hot); sfx(SX_PING, .16f + .3f * Vs.hot, .8f + Vs.hot * .8f); }
        for (auto& m : Vs.m) if (m.on && P.st != S_BAIL && P.inv <= 0 && len(m.p - P.p) < 2.1f) { m.on = false; blastNow(m.p + V(0, .3f, 0), 3.6f, BL_MINE); }
        if (!gCold && gModeT * 3 / .25f > gTrailN * .7f && gTrailN) { gCold = true; js_pop("TRAIL GOES COLD", POP_INFO); }
    }
}
static void drawVersus() {
    if (!gArena) return; Ink f = ink(0, 0, 1, MAT_UNLIT); float a = ARENA0 - .4f, b = ARENA1 + .4f, m = (a + b) / 2, h = (b - a) / 2;
    for (int s = 0; s < 4; s++) { bool x = s & 1; float c = s & 2 ? b : a; for (int k = 0; k < 3; k++) draw(IM_BOX, x ? V(c, .8f + k * 1.1f, m) : V(m, .8f + k * 1.1f, c), QI, x ? V(.05f, .05f, h) : V(h, .05f, .05f), f); for (int k = 0; k <= 24; k++) { float t = a + (b - a) * k / 24; draw(IM_BOX, x ? V(c, 1.6f, t) : V(t, 1.6f, c), QI, V(.07f, 1.6f, .07f), ink(1, 0, 0)); } }
    if (Vs.placed && !Vs.dead) { v3 p = Vs.core + V(0, sinf(gTime * 3) * .08f, 0); bool lock = gMode == M_SEEK && !Vs.open; draw(IM_BALL, p, QI, V(.36f, .36f, .36f), ink(0, .3f, 1, MAT_GLOW)); for (int i = 0; i < 3; i++) { quat q = axisAngle(norm(V(i == 0, i == 1, i == 2) + V(.2f, .1f, .3f)), gTime * (lock ? .6f : 4) + i); draw(IM_RING, p, q, V(.66f, 1, .66f), lock ? ink(1, 0, 0, MAT_UNLIT) : ink(0, 1, 0, MAT_UNLIT)); } if (gMode == M_HIDE) draw(IM_TUBE, p + V(0, 22, 0), QI, V(.05f, 20, .05f), f); }
    for (auto& q : Vs.m) if (q.on) { draw(IM_TUBE, q.p + V(0, .03f, 0), QI, V(.34f, .06f, .34f), ink(.95f, 0, 0)); draw(IM_BALL, q.p + V(0, .12f, 0), QI, V(.1f, .08f, .1f), fmodf(gTime, .7f) < .35f ? ink(0, 0, 1, MAT_UNLIT) : ink(0, 1, 0, MAT_UNLIT)); }
    if (gMode == M_SEEK && gTrailN > 1) {
        float gi = gModeT * 3 / .25f; int lim = (int)(gTrailN * .7f), n = imin((int)gi, lim); for (int i = 1; i <= n && i < gTrailN; i++) { v3 p = gTrail[i - 1] + V(0, .05f, 0), q = gTrail[i] + V(0, .05f, 0); if (len(q - p) > .1f && len(p - G.cam) < 160) drawLink(IM_BOX, p, q, .07f, i % 2 ? ink(0, 1, 0, MAT_UNLIT) : ink(0, .4f, 1, MAT_UNLIT), .03f); }
        if (n < lim && n + 1 < gTrailN) { static Look gl; static u32 gs = 0; if (gs != Vs.ghost) { gl = makeLook(Vs.ghost); gs = Vs.ghost; } v3 p = mix(gTrail[n], gTrail[n + 1], gi - (int)gi), d = normOr(flat(gTrail[n + 1] - gTrail[n]), V(0, 0, 1)); Skater sv = P; P.look = gl; P.p = p; P.fwd = d; P.up = V(0, 1, 0); P.st = S_GROUND; P.v = d * 10; P.fl = P.gr = -1; P.flipA = 0; P.man = false; P.crouch = .4f; P.sliding = false; posePlayer(.001f); drawPerson(P.rig, gl, true); drawBoard(P.board, gl); P = sv; }
    }
}
#pragma pack(push, 1)
struct Blob { u32 magic, seed; u16 nb, nt; u8 nm, pad; i16 core[3], mine[3][3]; float lock; u32 look; char name[48]; };
#pragma pack(pop)
static u8 gBlob[40000];
static i16 q64(float v) { return (i16)clampf(roundf(v * 64), -32767, 32767); }
static int blobWrite() {
    for (int k = 0; k < 200 && gPend.n; k++) { Pending q = gPend[0]; gPend.kill(0); blastNow(q.p, q.r, q.fl); }      // settle chain reactions first
    Blob b = {}; b.magic = 0x56474553; b.seed = gSeed; int n = imin(imin(gLogN, LOGN), 3000); b.nb = n; b.nt = gRecN; b.nm = Vs.nm; for (int k = 0; k < 3; k++) { b.core[k] = q64((&Vs.core.x)[k]); for (int i = 0; i < Vs.nm; i++) b.mine[i][k] = q64((&Vs.m[i].p.x)[k]); } b.lock = Vs.lock; b.look = P.look.seed; snprintf(b.name, sizeof b.name, "%s", P.bestName);
    u8* o = gBlob; memcpy(o, &b, sizeof b); o += sizeof b; for (int i = 0; i < n; i++) { i16 q[4] = {(i16)gLog[i].x, (i16)gLog[i].y, (i16)gLog[i].z, (i16)gLog[i].r}; memcpy(o, q, 8); o += 8; } for (int i = 0; i < gRecN; i++) { i16 q[3] = {q64(gRec[i].x), q64(gRec[i].y), q64(gRec[i].z)}; memcpy(o, q, 6); o += 6; } return (int)(o - gBlob);
}
static bool blobRead(int len_) {
    Blob b; if (len_ < (int)sizeof b) return false; memcpy(&b, gBlob, sizeof b); if (b.magic != 0x56474553 || b.nb > 3000 || b.nt > TRN || b.nm > 3 || len_ < (int)(sizeof b + b.nb * 8 + b.nt * 6)) return false;
    resetWorld(b.seed); const u8* o = gBlob + sizeof b; for (int i = 0; i < b.nb; i++) { i16 q[4]; memcpy(q, o, 8); o += 8; gLog[i] = {q[0], q[1], q[2], (u32)(u16)q[3] % 1200}; } gLogN = b.nb; for (int i = 0; i < b.nt; i++) { i16 q[3]; memcpy(q, o, 6); o += 6; gTrail[i] = V(q[0], q[1], q[2]) * (1 / 64.f); } gTrailN = b.nt;
    memset(&Vs, 0, sizeof Vs); Vs.placed = true; Vs.core = V(b.core[0], b.core[1], b.core[2]) * (1 / 64.f); Vs.nm = b.nm; for (int i = 0; i < b.nm; i++) Vs.m[i] = {V(b.mine[i][0], b.mine[i][1], b.mine[i][2]) * (1 / 64.f), true}; Vs.lock = b.lock; Vs.need = clampf(floorf(b.lock * .5f / 50) * 50, 300, 6000); Vs.ghost = b.look; memcpy(Vs.lockName, b.name, 48); Vs.lockName[47] = 0; return true;
}

// ---- quality ---------------------------------------------------------------------------------------------------
struct Tier { int rad, shadow, debris, lod; float scale; }; static const Tier TIERS[4] = {{2, 0, 1536, 0, .62f}, {2, 1024, 3072, 1, .8f}, {3, 1536, 6144, 2, 1}, {4, 2048, 12288, 3, 1}};
static int gTier = 2, gTierMax = 3; static bool gAuto = true; static float gScale = 1, gFt = 16, gSlowT = 0, gFastT = 0, gQCd = 4, gDpr = 1; static int gCw = 1280, gCh = 720;
static void setTier(int t) { gTier = imax(0, imin(3, t)); const Tier& q = TIERS[gTier]; gRadius = q.rad; gFxLod = q.lod; if (q.debris != dCap) { for (int i = q.debris; i < DN; i++) dlf[i] = 0; dCap = q.debris; dHead %= dCap; } gfxShadowSize(q.shadow); gScale = q.scale; gfxResize(gCw, gCh, gScale); }
static void autoQuality(float dt) {
    if (!gAuto || dt > .1f) return; gFt = mixf(gFt, dt * 1000, .05f); gQCd -= dt; if (gFt > 19.5f) { gSlowT += dt; gFastT = 0; } else { gSlowT = 0; if (gFt < 17.4f) gFastT += dt; else gFastT = 0; } if (gQCd > 0) return;
    if (gSlowT > 1.2f) { gSlowT = 0; gQCd = 2.5f; float lo = TIERS[gTier].scale * .72f; if (gScale > lo + .05f) { gScale = fmaxf(lo, gScale * .86f); gfxResize(gCw, gCh, gScale); } else if (gTier > 0) { gTierMax = gTier - 1; setTier(gTier - 1); } else if (gScale > .4f) { gScale *= .85f; gfxResize(gCw, gCh, gScale); } }
    else if (gFastT > 9) { gFastT = 0; gQCd = 2; if (gScale < TIERS[gTier].scale - .02f) { gScale = fminf(TIERS[gTier].scale, gScale * 1.1f); gfxResize(gCw, gCh, gScale); } else if (gTier < gTierMax) setTier(gTier + 1); }
}

// ---- camera ------------------------------------------------------------------------------------------------------
static struct { v3 pos, tgt; float yaw = 0, off = 0, pitch = .24f, dist = 5.5f, manual = 0, air = 0, fov = 1.05f, orbit = .6f; } C;
static void updateCamera(float dt) {
#ifdef MOBILE
    gLens = gMode != M_TITLE && G.aspect < 1 ? .2f : 0;
#endif
    if (gMode == M_LUGE) { lugeCamera(dt); return; }
    bool title = gMode == M_TITLE; v3 at = P.st == S_BAIL ? P.rag[J_HIP] : P.p + V(0, .95f, 0); float sp = len(flat(P.v));
    if (title) { C.orbit += gRealDt * .16f; float a = PI * -.2f + sinf(C.orbit) * .6f; v3 t = P.p + V(0, 1.0f, 0), q = t + V(sinf(a) * 4.0f, .65f + .25f * sinf(a * .7f), cosf(a) * 4.0f); v3 r = norm(cross(t - q, V(0, 1, 0))); float sh = G.aspect > 1.2f ? 1.45f : 0; t = t - r * sh + V(0, G.aspect < 1 ? -.55f : 0, 0); C.pos = q; C.tgt = t; G.fov = .95f; C.yaw = 0; gCamYaw = 0; return; }
    float look = In.rx * 2.8f * gRealDt + In.mx * .0024f, lookY = In.ry * 1.8f * gRealDt + In.my * .0018f; if (fabsf(look) + fabsf(lookY) > .0005f) C.manual = 1.3f; else C.manual -= gRealDt;
    if (C.manual > 0) { C.off -= look; C.pitch = clampf(C.pitch + lookY, -.35f, 1.1f); } else { C.off = damp(wrapPi(C.off), 0, 2.4f, dt); C.pitch = damp(C.pitch, .22f + (P.st == S_AIR ? .10f : 0) + (P.st == S_AIR && P.vert ? -.18f : 0), 2.5f, dt); }
    bool hold = P.st == S_BAIL || (P.st == S_AIR && P.vert) || (P.st == S_GROUND && P.up.y < .55f && P.v.y > 0); if (!hold && sp > 1.5f) { float y = atan2f(P.v.x, P.v.z), k = P.st == S_AIR ? 1.6f : 3.6f; C.yaw += wrapPi(y - C.yaw) * (1 - expf(-k * dt)); } else if (!hold && P.st == S_GROUND) C.yaw += wrapPi(atan2f(P.fwd.x, P.fwd.z) - C.yaw) * (1 - expf(-2.5f * dt)); C.yaw = wrapPi(C.yaw); gCamYaw = wrapPi(C.yaw + C.off);
    float hgt = P.st == S_AIR ? fmaxf(0, P.p.y - surfaceAt(P.p).h) : 0; C.air = damp(C.air, fminf(hgt, 22), 2.6f, dt); C.dist = damp(C.dist, 4.7f + sp * .09f + C.air * .22f + (G.aspect < 1 ? 1.4f : 0), 3, dt);
    v3 dir = V(sinf(gCamYaw) * cosf(C.pitch), -sinf(C.pitch), cosf(gCamYaw) * cosf(C.pitch)); C.tgt.x = damp(C.tgt.x, at.x, 26, dt); C.tgt.z = damp(C.tgt.z, at.z, 26, dt); C.tgt.y = damp(C.tgt.y, at.y + .35f, 13, dt); if (len(C.tgt - at) > 9) C.tgt = at;
    v3 w = C.tgt - dir * C.dist; float f = rayVox(C.tgt, w); if (f < 1) w = mix(C.tgt, w, fmaxf(f * .92f, .16f)); float gh = roughHeight(w.x, w.z) + .35f; if (w.y < gh) w.y = gh; C.pos = w; C.fov = damp(C.fov, 1.02f + sat((sp - 9) / 16) * .26f + (gSlow < .6f ? -.1f : 0), 4, gRealDt); G.fov = C.fov;
}
static void drawCams(v3& pos, v3& tgt, v3& up) {
    gTrauma = fmaxf(0, gTrauma - gRealDt * 1.35f); float s = gTrauma * gTrauma * .5f, t = gRealDt > 0 ? (float)emscripten_get_now() * .001f : 0; auto n = [&](float k) { return sinf(t * 47 * k + k * 13) * .6f + sinf(t * 83 * k + k * 5) * .4f; }; pos = C.pos + V(n(1), n(1.1f), n(.9f)) * (s * .7f); tgt = (gHill ? lugeAim() : C.tgt) + V(n(1.2f), n(.8f), n(1.3f)) * s; v3 f = norm(tgt - pos), r = cross(f, V(0, 1, 0)); up = V(0, 1, 0) + r * (n(.7f) * s * .16f + (P.st == S_GROUND ? (gHill ? lugeLean() : In.lx * sat(len(P.v) / 14) * .035f) : 0));
}

// ---- mode control --------------------------------------------------------------------------------------------------
static void resetRider() { Look l = P.look; P = Skater(); P.look = l; P.p = SPAWN + V(0, .05f, 0); P.v = V(0, 0, 0); P.up = V(0, 1, 0); P.fwd = V(0, 0, 1); P.st = S_GROUND; P.board = makeFrame(P.p, P.up, P.fwd); C.yaw = C.off = 0; C.tgt = P.p + V(0, 1.3f, 0); C.manual = 0; C.pitch = .24f; posePlayer(1); gBomb.clear(); gFoe.clear(); gShot.clear(); gPend.clear(); gHeat = 0; gSlow = 1; gGcPause = 0; }
static void startMode(int m, u32 seed, float secs) {
    gArena = m == M_HIDE || m == M_SEEK; bool fresh = m != M_HIDE && m != M_SEEK; gHill = m == M_LUGE; for (auto& s : gStrip) s.used = false; if (fresh) { resetWorld(seed); gPuff.clear(); for (auto& l : dlf) l = 0; sScN = 0; } gMode = m; gLive = m != M_TITLE; gOver = 0; gResult = 0; gModeT = 0; gLeft = secs; resetRider(); memset(&St, 0, sizeof St);
    if (m == M_FREE || m == M_RUN) { gTask[0].d = gTask[1].d = gTask[2].d = -1; for (int& l : gLevel) l = 0; if (m == M_RUN) gTut = imax(gTut, NTUT); for (int i = 0; i < 3; i++) newTask(i); }
    if (m == M_HIDE) { memset(&Vs, 0, sizeof Vs); gRecN = 0; gRecT = 0; gTrailN = 0; } if (m == M_SEEK) gCold = false; if (m == M_LUGE) startLuge(seed); else streamWorld(P.p, V(0, 0, 1), 9);
}
static void endHide() { if (gMode != M_HIDE || gOver) return; bank(); if (!Vs.placed) { v3 at = P.st == S_BAIL ? P.rag[J_HIP] : P.p; at.y = fmaxf(at.y, surfaceAt(at).h); if (len(flat(at - SPAWN)) < 22) at = V(50, 0, 30); Vs.placed = true; Vs.core = at + V(0, .65f, 0); } gOver = 1; gResult = 1; }
