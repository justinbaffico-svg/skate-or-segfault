// SKATE OR SEGFAULT - one translation unit, no engine, no libraries, no allocations after boot.
#include <emscripten/html5.h>
#include "luge.h"
#include "audio.h"
#define API extern "C" EMSCRIPTEN_KEEPALIVE

static bool gFocusLock = false; static float gSimMs = 0;

API void set_input(float lx, float ly, float rx, float ry, float mx, float my, u32 btn) { In.lx = lx; In.ly = ly; In.rx = rx; In.ry = ry; In.mx += mx; In.my += my; In.btn = btn; }
API void resize(int w, int h, float dpr) { gCw = w; gCh = h; gDpr = dpr; gfxResize(w, h, gScale); }
API void set_quality(int t) { gAuto = t < 0; if (t >= 0) setTier(t); else { gTierMax = 3; gQCd = 1; } }
API void set_start_tier(int t, int mx) { gTierMax = mx; setTier(t); }
API void set_flash(int on) { gFlashOk = on; }
API void set_tut(int t) { gTut = t; }
API void set_look(u32 seed) { P.look = makeLook(seed); }
API const char* look_name(u32 seed) { static char b[64]; lookName(seed, b, 64); return b; }
API void start(int mode, u32 seed, float secs) { startMode(mode, seed, secs); }
API u8* blob_ptr() { return gBlob; }
API int blob_write() { return blobWrite(); }
API int blob_read(int n) { return blobRead(n); }
API void world_seed(u32 s) { resetWorld(s); memset(&Vs, 0, sizeof Vs); }
API void end_hide() { endHide(); }
API float* hud() { return HUD; }
API const char* str(int i) { return i == 0 ? P.names : i < 4 ? gTaskTxt[i - 1] : i == 4 ? P.bestName : i == 5 ? Vs.lockName : i == 6 ? L.r.name : ""; }
API float* audio_ptr() { return aBuf; }
API int synth_sfx(int id) { return synthSfx(id); }
API int synth_music(int s) { return synthMusic(s); }
API void dbg_blast(float x, float y, float z, float r) { queueBlast(V(x, y, z), r, 0, BL_CHAIN); }
API void dbg_put(float x, float y, float z, float vx, float vy, float vz) { P.p = V(x, y, z); P.v = V(vx, vy, vz); P.fwd = normOr(flat(P.v), V(0, 0, 1)); P.st = S_AIR; P.vert = false; P.t = 0; P.airTop = P.airY0 = y; }
API void dbg_heat(float h) { gHeat = h; }
API void dbg_give() { P.bombs = 5; P.focus = 1; }
API void dbg_luge(float s, float d, float v) { L.s = s; L.d = d; L.v = v; L.w = 0; L.air = false; L.y = hillPos(s, d).y; L.vy = -hillS(s).sl * v; }
API float dbg_steer() { HillAt g = hillS(L.s + 6); float dodge = gapAhead(L.s, L.d, 45, true); return clampf(dodge * 1.2f - L.d * .12f - L.w * .06f + L.v * L.v * g.k * .72f / 24, -1, 1); }        // a passable driver, for tests
API float dbg_lat() { return L.d; }
API u32 dbg_hash() { u32 h = 2166136261u; for (int cz = -1; cz < 2; cz++) for (int cx = -1; cx < 2; cx++) if (Chunk* c = chunkAt(cx, cz)) for (int i = 0; i < CS * CS * CH; i++) h = (h ^ c->vox[i]) * 16777619u; return h; }

API int init() {
    EmscriptenWebGLContextAttributes a; emscripten_webgl_init_context_attributes(&a); a.majorVersion = 2; a.antialias = false; a.alpha = false; a.depth = false; a.stencil = false; a.powerPreference = EM_WEBGL_POWER_PREFERENCE_HIGH_PERFORMANCE;
    auto ctx = emscripten_webgl_create_context("#c", &a); if (ctx <= 0) return 0; emscripten_webgl_make_context_current(ctx); gfxInit(); setTier(2); P.look = makeLook(7); startMode(M_TITLE, 0xC0DE, -1); return 1;
}

static void fillHud(int dbgChunks) {
    float* h = HUD; h[0] = P.score; h[1] = P.pts; h[2] = P.mult; h[3] = P.bombs; h[4] = P.focus; h[5] = gHeat; h[6] = gLeft; h[7] = P.st == S_GRIND || P.man ? P.bal : -9; h[8] = P.man; h[9] = len(P.v); h[10] = gMode; h[11] = gOver; h[12] = gLoaded; h[13] = G.drawn; h[14] = G.culled; h[15] = dAlive; h[16] = G.tris / 1000.f; h[17] = gSimMs; h[18] = St.bytes; h[19] = P.st == S_BAIL ? districtOf(ci(P.rag[0].x), ci(P.rag[0].z)) : districtOf(ci(P.p.x), ci(P.p.z));
    h[20] = gMode == M_SEEK ? Vs.hot : -1; h[21] = Vs.need; h[22] = Vs.open; h[23] = gMode == M_HIDE ? (Vs.placed ? 3 - Vs.nm : 4) : 0; h[24] = gResult; h[25] = gGenTotal; h[26] = gScale; h[27] = gTier; h[28] = P.st == S_AIR ? P.p.y - surfaceAt(P.p).h : 0; h[29] = P.best; h[30] = P.charge; h[31] = P.st; h[32] = P.p.x; h[33] = P.p.y; h[34] = P.p.z; h[35] = gLeakD; h[36] = gLeakA; h[37] = Vs.lock; h[38] = gFoe.n; h[39] = gSlow; h[40] = P.sliding; h[41] = gModeT; h[42] = gDone; h[43] = dbgChunks;
    if (gHill) { h[19] = zoneAt(L.s); h[41] = L.clock; h[48] = L.v * 2.237f; h[49] = sat(L.s / LUGE_LEN); h[50] = sat(L.r.s / LUGE_LEN); h[51] = L.r.s > L.s ? 2 : 1; h[52] = L.top * 2.237f; h[53] = L.crashes; }
    for (int i = 0; i < 3; i++) { h[44 + i] = gTask[i].flash > 0 ? 2 : taskProg(i); }
}

API void frame(float dt) {
    double t0 = emscripten_get_now(); gRealDt = clampf(dt, 0, .05f); autoQuality(dt); if (gOver || !gLive) { In.btn = 0; In.lx = In.ly = 0; }
    bool slow = In.down(B_SLOW) && !gFocusLock && P.focus > 0; if (P.focus <= .001f) gFocusLock = true; if (!In.down(B_SLOW)) gFocusLock = false; if (slow) P.focus = fmaxf(0, P.focus - gRealDt * .24f);
    gSlow = damp(gSlow, slow ? .28f : gOver ? .35f : 1, 13, gRealDt); float d = gRealDt * gSlow;
    if (gGcPause > 0) { gGcPause -= gRealDt; gGcAcc += gRealDt; if (gGcAcc < .14f) d = 0; else { gGcAcc = 0; d = .03f; } }      // the one GC pause in the game is a punchline
    if (P.hitT > 0 && d > 0) { P.hitT -= gRealDt; if (P.hitT > .19f) d *= .12f; }                                                    // hit-stop on a blast jump
    gTime += d; gModeT += d;
    if (gLive && !gOver && gLeft >= -50 && gMode != M_FREE) { gLeft -= gRealDt; if (gLeft <= 0) { if (gMode == M_HIDE) endHide(); else if (gMode == M_SEEK) { gOver = 1; gResult = 2; sfx(SX_FAIL); js_pop("NOT FOUND", POP_BAD); } else if (gMode == M_RUN && (P.mult == 0 || gLeft < -7)) { gOver = 1; sfx(SX_WIN); } } }
    if (d > 0) { if (gHill) updateLuge(d); else updateSkater(d); In.prev = In.btn; updateBombs(d); updateBlasts(d); updateFoes(d); updatePeds(d); updateDebris(d); updatePuffs(d); updateLeaks(); updateTasks(d); updateVersus(d); }
    if (gMode == M_TITLE) { P.up = V(0, 1, 0); P.v = V(0, 0, 0); }
    if (!gHill) streamWorld(P.st == S_BAIL ? P.rag[J_HIP] : P.p, len(P.v) > 2 ? P.v : V(sinf(gCamYaw), 0, cosf(gCamYaw)), 1); if (P.st != S_BAIL && !gHill) posePlayer(d); updateCamera(d > 0 ? d : gRealDt * .2f); In.mx = In.my = 0;
    for (int& n : sInstN) n = 0; drawPlayer(); if (gHill) drawLuge(); drawPeds(); drawFoes(); if (gFxLod >= 2) drawDebris(); for (int m = 0; m < IM_N; m++) sShadowN[m] = sInstN[m]; if (gFxLod < 2) drawDebris(); drawPuffs(); if (!gHill) drawScorch(); drawLeaks(); drawVersus();
    if (P.st == S_AIR || P.st == S_GRIND) { float h = surfaceAt(P.p).h, a = P.p.y - h; if (a > .5f) { float r = .38f + a * .03f; draw(IM_RING, V(P.p.x, h + .05f, P.p.z), QI, V(r, 1, r), ink(1, 0, 0, MAT_UNLIT)); } }       // landing marker
    gFlash = fmaxf(0, gFlash - gRealDt); gGlitch = fmaxf(0, gGlitch - gRealDt * 2.2f); float neg = slow || gSlow < .6f ? sat((1 - gSlow) * 1.3f) : 0; if (gOver) neg = 0; if (gFlashOk && gFlash > 0) neg = 1; G.neg = damp(G.neg, neg, neg > G.neg ? 60 : 16, gRealDt); G.mis = 1.1f + gTrauma * 7 + (gGcPause > 0 ? 6 : 0); G.glitch = gFlashOk ? fmaxf(gGlitch * .7f, gGcPause > 0 ? .35f : 0) : 0; G.speed = damp(G.speed, sat((len(P.v) - (gHill ? 24 : 15)) / (gHill ? 26 : 13)) * (gLive ? 1 : 0), 5, gRealDt);
    v3 e, t, u; drawCams(e, t, u); gSimMs = mixf(gSimMs, (float)(emscripten_get_now() - t0), .08f); gfxFrame(e, t, u, P.st == S_BAIL ? P.rag[J_HIP] : P.p, (int)HUD[19], gDpr); fillHud(0);
}
