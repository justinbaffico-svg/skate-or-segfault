// fx.h - explosions. Debris is structure-of-arrays and integrated four at a time with WebAssembly SIMD,
// so ten thousand tumbling bricks cost well under a millisecond before collision.
#pragma once
#include <wasm_simd128.h>
#include "gfx.h"

enum Sfx { SX_POP, SX_LAND, SX_BOOM, SX_BOOM2, SX_CRUMBLE, SX_FLIP, SX_TRICK, SX_BANK, SX_BAIL, SX_CHARGE, SX_SHOT, SX_HIT, SX_PICK, SX_UI, SX_PING, SX_GRINDON, SX_THROW, SX_BOOST, SX_FAIL, SX_WIN, SX_PAUSE, SX_ROLL, SX_GRIND, SX_COUNT };
EM_JS(void, js_sfx, (int id, float vol, float rate, float pan), { if (Module.sfx) Module.sfx(id, vol, rate, pan); });
EM_JS(void, js_rumble, (float strong, float weak, int ms), { if (Module.rumble) Module.rumble(strong, weak, ms); });
static void sfx(int id, float vol = 1, float rate = 1) { js_sfx(id, vol, rate, 0); }
static void sfxAt(int id, v3 p, float vol = 1, float rate = 1) {
    v3 d = p - G.cam; float L = len(d), a = vol / (1 + L * L * .0016f); if (a < .02f) return; v3 r = cross(G.camF, V(0, 1, 0)); js_sfx(id, a, rate, clampf(dot(d, r) / (L + 4), -.8f, .8f));
}

constexpr int DN = 12288;
alignas(16) static float dpx[DN], dpy[DN], dpz[DN], dvx[DN], dvy[DN], dvz[DN], dan[DN], daw[DN], dlf[DN], dgr[DN], dsz[DN];
static i8 dax[DN][4]; static Ink dcl[DN]; static int dHead = 0, dCap = DN, dAlive = 0;
static float gTrauma = 0, gFlash = 0; static int gFxLod = 2;

static void spawnDebris(v3 p, v3 v, float s, Ink c, float life) {
    int i = dHead; dHead = (dHead + 1) % dCap; dpx[i] = p.x; dpy[i] = p.y; dpz[i] = p.z; dvx[i] = v.x; dvy[i] = v.y; dvz[i] = v.z; dan[i] = R.r(0, 6); daw[i] = R.r(-9, 9); dlf[i] = life; dgr[i] = -21; dsz[i] = s;
    v3 k = R.dir(); dax[i][0] = k.x * 127; dax[i][1] = k.y * 127; dax[i][2] = k.z * 127; dcl[i] = c; dcl[i].m = MAT_FLAT;
}
static void updateDebris(float dt) {
    v128_t t = wasm_f32x4_splat(dt); int n = (dCap + 3) & ~3;
    for (int i = 0; i < n; i += 4) {
        v128_t lf = wasm_v128_load(dlf + i); if (!wasm_v128_any_true(wasm_f32x4_gt(lf, wasm_f32x4_splat(0)))) continue;
        #define STEP(P, D) wasm_v128_store(P + i, wasm_f32x4_add(wasm_v128_load(P + i), wasm_f32x4_mul(wasm_v128_load(D + i), t)))
        STEP(dvy, dgr); STEP(dpx, dvx); STEP(dpy, dvy); STEP(dpz, dvz); STEP(dan, daw); wasm_v128_store(dlf + i, wasm_f32x4_sub(lf, t));
        #undef STEP
    }
    dAlive = 0;
    for (int i = 0; i < n; i++) {
        if (dlf[i] <= 0) continue; dAlive++; if (dgr[i] == 0) continue;
        float s = dsz[i], h = roughHeight(dpx[i], dpz[i]);
        if (dvy[i] < 0 && dpy[i] > 0 && voxAt(dpx[i], dpy[i] - s, dpz[i])) h = fmaxf(h, floorf(dpy[i] - s) + 1);
        if (dpy[i] - s < h) {
            if (dpy[i] < h - 1.2f) { dvx[i] *= -.5f; dvz[i] *= -.5f; dpx[i] += dvx[i] * dt * 2; dpz[i] += dvz[i] * dt * 2; continue; }
            dpy[i] = h + s; float vy = dvy[i];
            if (vy > -2.4f) { dvx[i] = dvy[i] = dvz[i] = daw[i] = dgr[i] = 0; dlf[i] = fminf(dlf[i], 5.f); }
            else { dvy[i] = -vy * .34f; dvx[i] *= .66f; dvz[i] *= .66f; daw[i] *= -.7f; }
        } else if (dpy[i] < CH && voxAt(dpx[i], dpy[i], dpz[i])) { dvx[i] *= -.4f; dvz[i] *= -.4f; dpx[i] += dvx[i] * dt * 3; dpz[i] += dvz[i] * dt * 3; }
    }
}
static void kickDebris(v3 p, float r, float f) {
    for (int i = 0; i < dCap; i++) if (dlf[i] > 0) { v3 d = V(dpx[i], dpy[i], dpz[i]) - p; float L2 = dot(d, d); if (L2 > r * r) continue; float L = sqrtf(L2) + .3f, k = f * (1 - L / (r + .4f)) / L; dvx[i] += d.x * k; dvy[i] += fabsf(d.y) * k + f * .35f; dvz[i] += d.z * k; dgr[i] = -21; daw[i] = R.r(-9, 9); }
}
static void drawDebris() {
    for (int i = 0; i < dCap; i++) if (dlf[i] > 0) { float s = dsz[i] * sat(dlf[i] * 1.6f); draw(IM_BOX, V(dpx[i], dpy[i], dpz[i]), axisAngle(V(dax[i][0], dax[i][1], dax[i][2]) * (1 / 127.f), dan[i]), V(s, s, s), dcl[i]); }
}

enum { PF_FIRE, PF_SMOKE, PF_DUST, PF_SPARK, PF_RING, PF_CHIP };
struct Puff { v3 p, v; float s, t, d; u8 k; Ink c; };
static Pool<Puff, 2000> gPuff;
static void puff(int k, v3 p, v3 v, float s, float d, Ink c = {}) { if (Puff* q = gPuff.add()) *q = {p, v, s, 0, d, (u8)k, c}; }
static void updatePuffs(float dt) {
    for (int i = 0; i < gPuff.n;) { Puff& p = gPuff[i]; p.t += dt; if (p.t >= p.d) { gPuff.kill(i); continue; } p.p += p.v * dt; if (p.k == PF_SPARK || p.k == PF_CHIP) { p.v.y -= 18 * dt; float h = roughHeight(p.p.x, p.p.z); if (p.p.y < h) { p.p.y = h; p.v.y *= -.4f; } } else { p.v *= expf(-3.2f * dt); p.v.y += (p.k == PF_DUST ? .4f : 1.8f) * dt; } i++; }
}
static void drawPuffs() {
    for (int i = 0; i < gPuff.n; i++) {
        const Puff& p = gPuff[i]; float t = p.t / p.d;
        if (p.k == PF_SPARK) { float s = p.s * (1 - t); v3 d = normOr(p.v, V(0, 1, 0)); drawLink(IM_BOX, p.p - d * s * 5.f, p.p + d * s * 5.f, s * .5f, p.c); continue; }
        if (p.k == PF_CHIP) { float s = p.s * (1 - t); draw(IM_BOX, p.p, axisAngle(V(.6f, .64f, .48f), p.t * 11), V(s, s * .3f, s), p.c); continue; }
        if (p.k == PF_RING) { float e = 1 - (1 - t) * (1 - t) * (1 - t); draw(IM_RING, p.p, QI, V(p.s * e, 1, p.s * e), t > .75f ? ink(0, 0, .2f, MAT_UNLIT) : p.c); continue; }
        float g = 1 - (1 - t) * (1 - t) * (1 - t) * (1 - t), s = p.s * g * (t > .45f ? sat((1 - t) / .55f) : 1.f); Ink c = p.c;
        if (p.k == PF_FIRE) c = t < .10f ? ink(0, 0, 0, MAT_UNLIT) : t < .28f ? ink(0, .95f, .05f, MAT_CHAR) : t < .52f ? ink(0, .55f, 1, MAT_CHAR) : ink(.62f, 0, .35f, MAT_FLAT);
        if (p.k == PF_SMOKE) c = ink(.5f - .3f * t, 0, .1f);
        draw(IM_BALL, p.p, QI, V(s, s * .92f, s), c);
    }
}

struct Scorch { v3 p; float r; }; static Scorch sSc[40]; static int sScN = 0;
static void drawScorch() { for (int i = 0; i < imin(sScN, 40); i++) { v3 p = sSc[i].p; if (len(p - G.cam) > 90) continue; float r = sSc[i].r; draw(IM_TUBE, V(p.x, .012f + .0008f * i, p.z), QI, V(r, .012f, r), ink(.78f, 0, .2f, MAT_UNLIT)); } }

static void fxVoxel(v3 p, v3 from, float r, Ink c, bool collapse, int stride) {
    static u32 k = 0; if (++k % stride) return; float s = .44f * (stride > 2 ? 1.25f : 1.f); v3 d = p - from; float L = len(d) + .2f;
    v3 v = collapse ? V(R.r(-1.4f, 1.4f), R.r(-1, 1.5f), R.r(-1.4f, 1.4f)) + flat(d) * (.12f) : d * ((7 + 11 * R.f()) / L) + V(0, R.r(2, 8), 0);
    spawnDebris(p, v, s * R.r(.7f, 1), c, R.r(3.5f, 7)); 
    if (collapse && R.p(.045f)) puff(PF_DUST, p, v * .5f + V(R.r(-2, 2), 0, R.r(-2, 2)), R.r(1.4f, 3), R.r(.9f, 1.8f), ink(.12f, .1f, .08f));
}
static void fxProp(const Prop& p, v3 pos, v3 from) {
    v3 d = normOr(pos - from, V(0, 1, 0)); Ink dark = ink(.88f, 0, .1f), c = WALLS[1 + p.var % 7]; int n = p.type == PR_CAR ? 14 : p.type == PR_TREE ? 12 : 6;
    if (p.type == PR_TREE) c = p.var & 1 ? ink(.2f, .75f, 0) : ink(0, .25f, .8f); if (p.type == PR_LAMP || p.type == PR_BIN) c = dark; if (p.type == PR_BARREL || p.type == PR_CONE) c = ink(0, .4f, 1);
    for (int i = 0; i < n; i++) spawnDebris(pos + V(R.r(-.8f, .8f), R.r(0, p.type == PR_TREE || p.type == PR_LAMP ? 3.f : .9f), R.r(-.8f, .8f)), d * R.r(4, 13) + V(R.r(-3, 3), R.r(5, 12), R.r(-3, 3)), R.r(.12f, p.type == PR_CAR ? .5f : .3f), i % 3 ? c : dark, R.r(3, 6));
}

// ---- blasts ------------------------------------------------------------------------------------
enum { BL_CHAIN = 1, BL_COMBO = 2, BL_MINE = 4, BL_SMALL = 8 };
struct Pending { v3 p; float r, t; int fl; }; static Pool<Pending, 96> gPend;
static void queueBlast(v3 p, float r, float delay, int fl) { if (Pending* q = gPend.add()) *q = {p, r, delay, fl}; }
static void onBlast(v3 p, float r, int fl);      // game.h: rider, drones, bystanders
static void blastNow(v3 p, float r, int fl) {
    Blast b = logBlast(p, r); kickDebris(p, r * 1.7f, 15); applyBlast(b);
    int n = (int)((gFxLod + 2) * (3.4f + r * .85f));
    for (int i = 0; i < n; i++) { v3 d = R.dir(); d.y = fabsf(d.y) * .8f; puff(PF_FIRE, p + d * r * R.r(.05f, .5f), d * r * R.r(.6f, 2.4f), r * R.r(.12f, .33f), R.r(.4f, 1.f)); if (i % 3 == 0) puff(PF_SMOKE, p + d * r * .4f, d * r * R.r(.3f, 1.2f) + V(0, 3, 0), r * R.r(.16f, .3f), R.r(.9f, 1.8f)); }
    for (int i = 0; i < n; i++) { v3 d = R.dir(); d.y = fabsf(d.y); puff(PF_SPARK, p, d * R.r(12, 30), R.r(.05f, .13f), R.r(.4f, .9f), ink(0, R.f(), R.p(.5f), MAT_UNLIT)); }
    float gh = roughHeight(p.x, p.z); puff(PF_RING, V(p.x, fmaxf(p.y - 1, gh + .15f), p.z), V(0, 0, 0), r * 2.3f, .45f, ink(0, .9f, .1f, MAT_UNLIT));
    if (p.y < 2.5f && gh > -.1f && gh < .1f) sSc[sScN++ % 40] = {p, r * .62f};
    float d = len(p - G.cam), near = sat(1 - (d - 4) / 70) * sat(r / 5); gTrauma = fminf(1, gTrauma + near * .55f); if (near > .55f && r > 4.5f) gFlash = fmaxf(gFlash, .07f);
    sfxAt(r > 6 ? SX_BOOM2 : SX_BOOM, p, sat(.35f + r * .09f), R.r(.85f, 1.15f)); if (near > .3f) js_rumble(near, near * .7f, 160 + (int)(r * 25)); onBlast(p, r, fl);
}
static void updateBlasts(float dt) {
    int done = 0; for (int i = 0; i < gPend.n; i++) gPend[i].t -= dt;
    for (int i = 0; i < gPend.n && done < 2;) { if (gPend[i].t > 0) { i++; continue; } Pending q = gPend[i]; gPend.kill(i); blastNow(q.p, q.r, q.fl); done++; }
}
