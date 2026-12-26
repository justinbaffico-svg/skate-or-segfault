// audio.h - every sound is synthesised here at boot. No samples, no downloads.
// Music is four stems that JS fades in as your combo grows: drums, bass, guitar, violin.
#pragma once
#include "core.h"
constexpr int ASR = 32000, AMAX = ASR * 13; static float aBuf[AMAX]; static float aTmp[AMAX];
static Rng aR(4242); static inline float nz() { return aR.f() * 2 - 1; }
static float polySaw(float& ph, float f) { float d = f / ASR; ph += d; if (ph >= 1) ph -= 1; float v = 2 * ph - 1; if (ph < d) { float t = ph / d; v -= t + t - t * t - 1; } else if (ph > 1 - d) { float t = (ph - 1) / d; v -= t * t + t + t + 1; } return v; }
struct LP { float y = 0; float operator()(float x, float f) { float a = 1 - expf(-TAU * f / ASR); y += (x - y) * a; return y; } };
struct BP { float a = 0, b = 0; float operator()(float x, float f, float q) { float k = 2 * sinf(PI * fminf(f, ASR * .22f) / ASR); b += k * a; float h = x - b - a / q; a += k * h; return a; } };
static float hz(int midi) { return 440 * powf(2, (midi - 69) / 12.f); }

static int synthSfx(int id) {
    float dur[] = {.16f, .24f, 1.9f, 2.8f, 2.6f, .26f, .2f, .75f, .9f, .75f, .35f, .3f, .7f, .08f, .22f, .4f, .22f, .6f, .9f, 1.3f, .7f, 1.f, 1.f}; int n = (int)(dur[id] * ASR); LP l1, l2, l3; BP b1, b2, b3; float ph = 0, p2 = 0;
    for (int i = 0; i < n; i++) {
        float t = i / (float)ASR, x = 0, u = t / dur[id];
        switch (id) {
        case 0: x = b1(nz(), 1900, 2) * expf(-t * 60) * 1.6f + sinf(TAU * (420 * t - 700 * t * t)) * expf(-t * 45) * .7f; break;
        case 1: x = l1(nz(), 900) * expf(-t * 26) * 2.4f + sinf(TAU * 85 * t) * expf(-t * 24) * .8f + b1(nz(), 2600, 3) * expf(-t * 55) * .5f; break;
        case 2: case 3: { float k = id == 3 ? .55f : 1; float f = 38 + 120 * k * expf(-t * 9); ph += f / ASR; float body = l1(nz(), 2600 * expf(-t * 3.2f * k) + 90) * 2.6f; x = tanhf((sinf(TAU * ph) * 1.3f * expf(-t * 2.6f * k) + body * expf(-t * 2.2f * k) + nz() * expf(-t * 60) * .8f) * 1.9f) * .95f; if (id == 3) x += l2(nz(), 220) * 3 * expf(-t * 1.1f) * sat(t * 6) * (.6f + .4f * sinf(t * 31)); break; }
        case 4: { float g = 0; for (int k = 0; k < 2; k++) g += aR.p(.004f) ? nz() * 6 : 0; x = (l1(nz(), 420) * 2.2f * (.5f + .5f * l3(aR.f(), 9)) + b1(g, 700, 5) * 1.8f) * sat(t * 7) * (1 - u) * (1 - u) * 1.4f; break; }
        case 5: x = b1(nz(), 500 + 3200 * sinf(u * PI), 1.6f) * sinf(u * PI) * .9f; break;
        case 6: { float f = 659.3f; x = (sinf(TAU * f * t) + .4f * sinf(TAU * f * 2.01f * t)) * expf(-t * 22) * .5f; break; }
        case 7: { const int nn[] = {64, 67, 71, 76, 79}; for (int k = 0; k < 5; k++) { float s = t - k * .055f; if (s > 0) { float f = hz(nn[k]); x += (sinf(TAU * f * s) + .5f * sgn(sinf(TAU * f * s)) * .35f) * expf(-s * 8) * .32f; } } break; }
        case 8: x = tanhf((b1(nz(), 1400 * expf(-t * 5) + 200, 1.2f) * 2 * expf(-t * 7) + sinf(TAU * (260 * t - 120 * t * t)) * expf(-t * 4) * .6f + (fmodf(t, .11f) < .02f ? nz() * expf(-t * 4) * .8f : 0)) * 1.7f) * .8f; break;
        case 9: { float f = 220 + 900 * u * u; ph += f / ASR; x = (sinf(TAU * ph) + .5f * sinf(TAU * ph * 1.5f)) * (.3f + .7f * (fmodf(t * (8 + 20 * u), 1) < .5f)) * u * .5f; break; }
        case 10: ph += (1700 * expf(-t * 13) + 160) / ASR; x = tanhf(sinf(TAU * ph) * 2) * expf(-t * 9) * .6f + nz() * expf(-t * 40) * .4f; break;
        case 11: x = l1(nz(), 1800) * expf(-t * 18) * 2; break;
        case 12: { const int nn[] = {76, 83, 88}; for (int k = 0; k < 3; k++) { float s = t - k * .08f; if (s > 0) x += sinf(TAU * hz(nn[k]) * s + 2 * expf(-s * 9) * sinf(TAU * hz(nn[k]) * 2 * s)) * expf(-s * 7) * .45f; } break; }
        case 13: x = sinf(TAU * 880 * t) * expf(-t * 70) * .7f + nz() * expf(-t * 200) * .3f; break;
        case 14: x = sinf(TAU * 1046 * t) * expf(-t * 24) * .7f; break;
        case 15: x = (b1(nz(), 3300, 9) + b2(nz(), 5100, 9) * .8f) * expf(-t * 11) * 1.5f + l1(nz(), 700) * expf(-t * 40) * 2; break;
        case 16: x = b1(nz(), 900 + 1600 * u, 2) * sinf(u * PI) * 1.1f; break;
        case 17: ph += (120 + 520 * u) / ASR; x = (tanhf(sinf(TAU * ph) * 2) * .35f + b1(nz(), 800 + 3000 * u, 1.5f) * .8f) * sinf(sqrtf(u) * PI); break;
        case 18: { float s = fmodf(t, .28f); int k = (int)(t / .28f); float f = hz(k == 0 ? 60 : k == 1 ? 57 : 52); x = tanhf(polySaw(ph, f) * 1.5f) * expf(-s * 5) * .5f; break; }
        case 19: { const int nn[] = {64, 71, 76, 80, 83, 88}; for (int k = 0; k < 6; k++) { float s = t - k * .075f; if (s > 0) x += (sinf(TAU * hz(nn[k]) * s) + .3f * sinf(TAU * hz(nn[k]) * 2 * s)) * expf(-s * 3.4f) * .27f; } break; }
        case 20: { float s = floorf(t * 9) / 9; x = tanhf(polySaw(ph, 92 * (1 - .4f * s)) * 3) * .5f * (fmodf(t * 9, 1) < .6f); break; }
        case 21: { x = l1(nz(), 620) * 1.7f + b1(nz(), 210, 4) * .9f + (aR.p(.002f) ? nz() * .6f : 0); break; }                       // loops: roll, grind
        case 22: { x = b1(nz(), 2700, 14) * 1.1f + b2(nz(), 4150, 16) * .8f + b3(nz(), 1320, 10) * .7f + l1(nz(), 420) * .8f; break; }
        }
        aBuf[i] = clampf(x, -1, 1);
    }
    if (id >= 21) { int f = ASR / 8; for (int i = 0; i < f; i++) { float w = i / (float)f; aBuf[i] = aBuf[i] * w + aBuf[n - f + i] * (1 - w); } n -= f; } else for (int i = 0; i < 200; i++) aBuf[n - 1 - i] *= i / 200.f;
    return n;
}

constexpr float BPM = 150; constexpr int S16 = (int)(ASR * 60 / BPM / 4), MLEN = S16 * 128;       // 8 bars of sixteenths
static void addAt(int at, int i, float v) { aBuf[(at + i) % MLEN] += v; }
static int synthMusic(int stem) {
    memset(aBuf, 0, sizeof(float) * MLEN); static const int ROOT[8] = {40, 40, 36, 38, 40, 40, 43, 38};   // E E C D | E E G D
    if (stem == 0) {
        static const char* K[2] = {"x.....x...x.....", "x..x....x.x...x."}, *S[2] = {"....x..o.o..x..o", "....x..o....x.xx"};
        for (int b = 0; b < 8; b++) for (int s = 0; s < 16; s++) {
            int at = (b * 16 + s) * S16, v = b % 4 == 3; if (K[v][s] == 'x') { float ph = 0; for (int i = 0; i < ASR / 4; i++) { float t = i / (float)ASR; ph += (46 + 150 * expf(-t * 38)) / ASR; addAt(at, i, tanhf(sinf(TAU * ph) * 1.6f) * expf(-t * 13) * .8f + nz() * expf(-t * 400) * .25f); } }
            if (S[v][s] != '.') { float g = S[v][s] == 'x' ? 1 : .28f; BP bp; LP lp; for (int i = 0; i < ASR / 4; i++) { float t = i / (float)ASR; addAt(at, i, g * (bp(nz(), 2300, .9f) * expf(-t * 20) * .65f + sinf(TAU * (190 * t - 90 * t * t)) * expf(-t * 26) * .5f)); } }
            { float g = s % 4 == 2 ? .22f : s % 2 ? .07f : .13f, d = s % 8 == 6 ? 16 : 70; float py = 0; for (int i = 0; i < ASR / 9; i++) { float t = i / (float)ASR, x = nz(), y = x - py; py = x; addAt(at, i, y * g * expf(-t * d) * .7f); } }
            if (b % 4 == 0 && s == 0) { float py = 0; for (int i = 0; i < ASR; i++) { float t = i / (float)ASR, x = nz(), y = x - py; py = x; addAt(at, i, y * .16f * expf(-t * 3.6f)); } } }
    } else if (stem == 1) {
        LP lp; float ph = 0, p2 = 0; static const char* P_ = "x.xxx.x.x.xx.xx."; static const i8 O[16] = {0, 0, 0, 0, 12, 0, 0, 0, 0, 0, 7, 0, 0, 10, 12, 0}; float env = 0, f = 41;
        for (int i = 0; i < MLEN; i++) { int s = i / S16; if (i % S16 == 0 && P_[s % 16] == 'x') { env = 1; f = hz(ROOT[s / 16] - 12 + O[s % 16] + 12 - 12 + 12); } env *= expf(-5.f / ASR); float x = polySaw(ph, f) * .6f + sinf(TAU * (p2 += f * .5f / ASR)) * .7f; if (p2 > 1) p2 -= 1; aBuf[i] = tanhf(lp(x, 220 + 1500 * env) * 2.2f) * env * .55f; }
    } else if (stem == 2) {
        LP a, b; BP mid; float p[6] = {}; static const char* C_[2] = {"x..m.mx..m.mx.m.", "x..mm.x.x...x.x."}; float env = 0, dec = 3, f = 82, pal = 1;
        for (int i = 0; i < MLEN; i++) { int s = i / S16; if (i % S16 == 0) { char c = C_[(s / 16) % 4 == 3][s % 16]; if (c != '.') { env = 1; f = hz(ROOT[s / 16]); dec = c == 'm' ? 16 : 3.2f; pal = c == 'm' ? .45f : 1; } } env *= expf(-dec / ASR); float x = 0; const float R_[6] = {1, 1.498f, 2, 1.004f, 1.505f, 2.008f}; for (int k = 0; k < 6; k++) x += polySaw(p[k], f * R_[k]); x = tanhf(x * 1.8f * env); x = b(a(x, 3400 * pal + 500), 4200); aBuf[i] = (x + mid(x, 800, 1.2f) * .5f) * .34f; }
    } else {
        struct N { u8 at, len, m; }; static const N L[] = {{0, 6, 76}, {6, 4, 79}, {10, 6, 78}, {16, 8, 76}, {24, 4, 74}, {28, 4, 71}, {32, 6, 72}, {38, 4, 76}, {42, 6, 79}, {48, 8, 78}, {56, 4, 74}, {60, 4, 69}, {64, 6, 83}, {70, 4, 84}, {74, 6, 83}, {80, 8, 79}, {88, 4, 76}, {92, 4, 78}, {96, 8, 79}, {104, 4, 83}, {108, 4, 86}, {112, 6, 81}, {118, 4, 78}, {122, 6, 74}};
        float ph = 0, q = 0, f = 660, env = 0; LP lp; BP f1, f2, f3; int k = 0;
        for (int i = 0; i < MLEN; i++) { float s = i / (float)S16; while (k + 1 < 24 && s >= L[k + 1].at) k++; float in = s - L[k].at, tgt = in < L[k].len - .35f ? 1 : 0; env += (tgt - env) * (tgt > env ? 14.f : 22.f) / ASR; f += (hz(L[k].m) - f) * 55.f / ASR; float vib = 1 + .0065f * sinf(TAU * 5.8f * i / ASR) * sat(in * .5f - .4f); float x = polySaw(ph, f * vib) * .7f + polySaw(q, f * vib * 1.003f) * .4f + nz() * .06f; x = lp(x, 5200); aBuf[i] = tanhf((x * .35f + f1(x, 480, 3) * .3f + f2(x, 1250, 4) * .4f + f3(x, 2900, 3) * .45f) * 1.2f) * env * .4f; }
        for (int i = 0; i < MLEN; i++) aTmp[i] = aBuf[i]; const int D[3] = {S16 * 3, S16 * 6, 1931}; for (int d = 0; d < 3; d++) for (int i = 0; i < MLEN; i++) aBuf[(i + D[d]) % MLEN] += aTmp[i] * (d == 0 ? .28f : d == 1 ? .15f : .2f);
    }
    for (int i = 0; i < MLEN; i++) aBuf[i] = clampf(aBuf[i], -1, 1); return MLEN;
}
