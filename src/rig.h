// rig.h - procedural people. Every skater and bystander is a seed: `new Skater(seed)` costs nothing to store
// and nothing to load. Bodies are posed with two-bone IK and drawn as instanced primitives.
#pragma once
#include "fx.h"

struct Look { u32 seed; Ink skin, hair, top, trim, pants, shoe, deck, wheel; u8 head, hat, kind; float tall, bulk, headS; bool shades, pack, stripe; };
static Look makeLook(u32 seed) {
    Look l; Rng r(seed * 2654435761u + 77); l.seed = seed; const Ink skins[6] = {ink(0, .10f, .14f), ink(.02f, .22f, .22f), ink(.10f, .34f, .30f), ink(.28f, .42f, .36f), ink(.45f, .42f, .38f), ink(.58f, .35f, .35f)};
    const Ink bold[9] = {ink(0, 1, 0), ink(0, 0, 1), ink(0, .5f, 1), ink(.9f, 0, 0), ink(.02f, .02f, .02f), ink(.55f, 0, .55f), ink(0, .3f, .3f), ink(.4f, .6f, 0), ink(.35f, 0, .05f)};
    l.skin = skins[r.i(0, 5)]; l.hair = r.p(.5f) ? ink(.92f, .1f, .1f) : bold[r.i(0, 8)]; int t = r.i(0, 8), p = (t + r.i(2, 6)) % 9; l.top = bold[t]; l.pants = bold[p]; l.trim = bold[(t + r.i(1, 8)) % 9]; l.shoe = r.p(.5f) ? ink(.92f, 0, 0) : bold[r.i(0, 8)]; l.deck = bold[(p + 3) % 9]; l.wheel = bold[r.i(0, 2)];
    int h = r.i(0, 19); l.head = h < 13 ? 0 : h < 15 ? 1 : h == 15 ? 2 : h < 18 ? 3 : 4;      // human, cat, traffic cone, television, skull
    l.hat = r.i(0, 7); l.kind = r.i(0, 3); l.tall = r.r(.9f, 1.1f); l.bulk = r.r(.88f, 1.25f); l.headS = r.r(.95f, 1.14f); l.shades = r.p(.3f); l.pack = r.p(.3f); l.stripe = r.p(.5f); return l;
}
static void lookName(u32 seed, char* o, int n) {
    static const char* A[] = {"Moss", "Dot", "Kiki", "Rook", "Juno", "Biscuit", "Echo", "Pickle", "Ozzie", "Vex", "Tuesday", "Nori", "Bolt", "Clementine", "Static", "Mango", "Sable", "Pogo", "Wren", "Fig", "Hex", "Lucky", "Domino", "Bean"};
    static const char* B[] = {"Overflow", "Kettle", "Pointer", "McShred", "Voidstar", "Asphalt", "Null", "Bearing", "Halfpipe", "Malloc", "Griptape", "Sizeof", "Curbside", "Typename", "Nollie", "Constexpr", "Rubble", "Inline", "Backside", "Volatile", "Wheelbite", "Struct"};
    Rng r(seed ^ 0x51ED); snprintf(o, n, "%s %s", A[r.i(0, 23)], B[r.i(0, 21)]);
}

enum { J_HIP, J_CHEST, J_HEAD, J_LEL, J_LHA, J_REL, J_RHA, J_LKN, J_LFT, J_RKN, J_RFT, J_N };
struct Rig { v3 j[J_N]; v3 up, face, side; };      // face: where the head looks; side: chest direction
static void ik2(v3 a, v3& e, float l1, float l2, v3 hint, v3& m) {
    v3 d = e - a; float L = len(d), mx = (l1 + l2) * .995f; if (L > mx) { d *= mx / L; L = mx; e = a + d; } if (L < .05f) { L = .05f; d = V(0, -.05f, 0); }
    float x = (l1 * l1 - l2 * l2 + L * L) / (2 * L), h = sqrtf(fmaxf(0, l1 * l1 - x * x)); v3 n = d * (1 / L); m = a + n * x + normOr(proj(hint, n), V(0, 1, 0)) * h;
}
constexpr float LEG = .46f, ARM = .32f;

static void drawPerson(const Rig& g, const Look& l, bool detail) {
    const v3* j = g.j; float b = l.bulk; Ink pantsD = mixInk(l.pants, ink(1, 0, 0), .15f); bool shorts = l.kind == 3;
    v3 tu = norm(j[J_CHEST] - j[J_HIP]); Frame T = makeFrame((j[J_CHEST] * .56f + j[J_HIP] * .44f), tu, g.side); quat q = T.q();
    draw(IM_ROUND, T.p, q, V(.215f * b, .31f, .15f * b), l.top); draw(IM_ROUND, j[J_HIP] - tu * .02f, q, V(.185f * b, .13f, .145f * b), l.pants);
    if (detail && l.stripe) draw(IM_ROUND, T.p + tu * .04f, q, V(.221f * b, .055f, .156f * b), l.trim);
    if (detail && l.kind == 1) draw(IM_ROUND, j[J_CHEST] + tu * .06f - g.side * .1f, q, V(.13f, .09f, .1f), mixInk(l.top, ink(.5f, 0, 0), .3f));       // hood
    if (l.pack && detail) draw(IM_ROUND, T.p - g.side * .2f * b, q, V(.15f, .2f, .09f), l.trim);
    for (int s = 0; s < 2; s++) {
        v3 sh = j[J_CHEST] + T.r * (s ? .2f : -.2f) * b + tu * .02f, el = j[s ? J_REL : J_LEL], ha = j[s ? J_RHA : J_LHA], kn = j[s ? J_RKN : J_LKN], ft = j[s ? J_RFT : J_LFT], hp = j[J_HIP] + T.r * (s ? .09f : -.09f) * b;
        drawLink(IM_LIMB, sh, el, .078f * b, l.top); drawLink(IM_LIMB, el, ha, .06f * b, l.kind == 2 ? l.skin : l.top); draw(IM_BALL, ha, QI, V(.062f, .062f, .062f), l.skin);
        drawLink(IM_LIMB, hp, kn, .108f * b, l.pants); drawLink(IM_LIMB, kn + (kn - ft) * .06f, ft + V(0, .03f, 0), .092f * b, shorts ? l.skin : pantsD);
        Frame F = makeFrame(ft, g.up, g.side + g.face * .15f); draw(IM_ROUND, F.at(V(0, .015f, .045f)), F.q(), V(.068f, .062f, .15f), l.shoe); if (detail) draw(IM_ROUND, F.at(V(0, -.035f, .045f)), F.q(), V(.072f, .022f, .156f), ink(0, 0, 0));
    }
    v3 hu = norm(mix(tu, g.up, .5f)); Frame H = makeFrame(j[J_HEAD], hu, g.face); q = H.q(); float s = .152f * l.headS; Ink eye = ink(1, 0, 0, MAT_UNLIT);
    drawLink(IM_LIMB, j[J_CHEST] + tu * .06f, H.p, .055f, l.skin);
    if (l.head == 2) { draw(IM_ROUND, H.at(V(0, -s * .8f, 0)), q, V(s * 1.5f, .02f, s * 1.5f), ink(0, .5f, 1)); drawLink(IM_TUBE, H.at(V(0, -s * .8f, 0)), H.at(V(0, .02f, 0)), s * .95f, ink(0, .5f, 1)); drawLink(IM_TUBE, H.at(V(0, .02f, 0)), H.at(V(0, .12f, 0)), s * .72f, ink(0, 0, 0)); drawLink(IM_TUBE, H.at(V(0, .12f, 0)), H.at(V(0, .3f, 0)), s * .42f, ink(0, .5f, 1)); }
    else if (l.head == 3) { draw(IM_ROUND, H.p, q, V(s * 1.3f, s * 1.05f, s), ink(.8f, 0, .2f)); draw(IM_ROUND, H.at(V(0, 0, s * .8f)), q, V(s * 1.05f, s * .8f, s * .3f), ink(0, .8f, 0, MAT_UNLIT)); drawLink(IM_BOX, H.at(V(0, s, 0)), H.at(V(.1f, s + .16f, 0)), .008f, eye); drawLink(IM_BOX, H.at(V(0, s, 0)), H.at(V(-.1f, s + .16f, 0)), .008f, eye); }
    else { Ink sk = l.head == 4 ? ink(0, .03f, 0) : l.head == 1 ? l.hair : l.skin; draw(IM_ROUND, H.p, q, V(s * .93f, s * 1.08f, s), sk); if (l.head == 1) for (int i = -1; i < 2; i += 2) drawLink(IM_LIMB, H.at(V(i * s * .6f, s * .7f, 0)), H.at(V(i * s * .85f, s * 1.6f, 0)), .045f, sk, .03f); if (l.head == 0 && detail) { draw(IM_BALL, H.at(V(s * .93f, 0, 0)), q, V(.02f, .04f, .03f), sk); draw(IM_BALL, H.at(V(-s * .93f, 0, 0)), q, V(.02f, .04f, .03f), sk); } }
    if (detail && l.head != 2) {
        float z = l.head == 3 ? s * 1.08f : s * .97f; if (l.shades && l.head != 3) { draw(IM_ROUND, H.at(V(0, s * .15f, z * .93f)), q, V(s * .86f, s * .24f, .03f), ink(.95f, 0, .3f, MAT_UNLIT)); }
        else for (int i = -1; i < 2; i += 2) draw(IM_BALL, H.at(V(i * s * .4f, s * .12f, z)), q, V(.02f, l.head == 4 ? .036f : .03f, .012f), eye);
        draw(IM_ROUND, H.at(V(0, -s * .42f, z * .95f)), q, V(s * .22f, .009f, .012f), eye);
    }
    if (l.head < 2 || l.head == 4) {
        Ink hr = l.hair; switch (l.hat) {
        case 0: draw(IM_BALL, H.at(V(0, s * .5f, -.01f)), q, V(s * 1.06f, s * .82f, s * 1.08f), l.trim); draw(IM_ROUND, H.at(V(0, s * .33f, -.01f)), q, V(s * 1.1f, s * .2f, s * 1.1f), l.top); break;                       // beanie
        case 1: draw(IM_BALL, H.at(V(0, s * .45f, 0)), q, V(s * 1.05f, s * .75f, s * 1.07f), l.trim); draw(IM_ROUND, H.at(V(0, s * .42f, -s * 1.3f)), q, V(s * .75f, .014f, s * .6f), l.trim); break;                          // cap, backwards
        case 2: draw(IM_BALL, H.at(V(0, s * .3f, 0)), q, V(s * 1.17f, s * 1.0f, s * 1.22f), l.trim); draw(IM_ROUND, H.at(V(0, s * .3f, 0)), q, V(s * 1.2f, .02f, s * 1.25f), eye); break;                                       // helmet
        case 3: for (int i = 0; i < 6; i++) { float a = -1.f + i * .45f; v3 d = H.dir(V(0, cosf(a), -sinf(a))); drawLink(IM_LIMB, H.p + d * s * .8f, H.p + d * s * 1.75f, .035f, hr, .05f); } break;                          // mohawk
        case 4: draw(IM_ROUND, H.at(V(0, s * .5f, 0)), q, V(s * 1.05f, s * .62f, s * 1.05f), l.trim); draw(IM_ROUND, H.at(V(0, s * .22f, 0)), q, V(s * 1.55f, .025f, s * 1.55f), l.trim); break;                              // bucket hat
        case 5: draw(IM_BALL, H.at(V(0, s * .4f, -s * .2f)), q, V(s * 1.2f, s * .95f, s * 1.1f), hr); for (int i = -1; i < 2; i += 2) draw(IM_BALL, H.at(V(i * s * 1.0f, s * .95f, -s * .1f)), q, V(s * .55f, s * .55f, s * .55f), hr); break; // space buns
        case 6: draw(IM_BALL, H.at(V(0, s * .35f, -s * .3f)), q, V(s * 1.1f, s * .95f, s), hr); drawLink(IM_LIMB, H.at(V(0, s * .3f, -s)), H.at(V(0, -s * 1.6f, -s * 1.9f)), .06f, hr); break;                                   // ponytail
        default: draw(IM_BALL, H.at(V(0, s * .55f, -s * .12f)), q, V(s * 1.35f, s * 1.15f, s * 1.28f), hr); }
    }
}
static void drawBoard(const Frame& B, const Look& l) {
    quat q = B.q(); draw(IM_ROUND, B.at(V(0, .105f, 0)), q, V(.105f, .011f, .29f), ink(.93f, 0, 0)); draw(IM_ROUND, B.at(V(0, .092f, 0)), q, V(.103f, .011f, .288f), l.deck);
    for (int s = -1; s < 2; s += 2) {
        Frame K = B; K.f = rotv(B.f, B.r, -s * .42f); K.u = cross(K.f, K.r); draw(IM_ROUND, B.at(V(0, .128f, s * .335f)), K.q(), V(.1f, .011f, .085f), ink(.93f, 0, 0)); draw(IM_ROUND, B.at(V(0, .115f, s * .335f)), K.q(), V(.098f, .011f, .083f), l.deck);
        drawLink(IM_TUBE, B.at(V(-.085f, .045f, s * .21f)), B.at(V(.085f, .045f, s * .21f)), .014f, ink(.5f, 0, 0)); for (int i = -1; i < 2; i += 2) drawLink(IM_TUBE, B.at(V(i * .075f, .042f, s * .21f)), B.at(V(i * .112f, .042f, s * .21f)), .04f, l.wheel);
    }
}
static Frame turned(Frame F, float yaw, float roll, float pitch) { if (yaw != 0) { F.f = rotv(F.f, F.u, yaw); F.r = cross(F.u, F.f); } if (pitch != 0) { F.f = rotv(F.f, F.r, pitch); F.u = cross(F.f, F.r); } if (roll != 0) { F.u = rotv(F.u, F.f, roll); F.r = cross(F.u, F.f); } return F; }
