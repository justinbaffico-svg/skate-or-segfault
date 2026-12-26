// core.h - math, random numbers, fixed-size containers.
// Everything in the game lives in static storage. There is no malloc/new after boot,
// so there is nothing to collect, nothing to fragment, and nothing to pause for.
#pragma once
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

typedef uint8_t u8; typedef uint16_t u16; typedef uint32_t u32; typedef int16_t i16; typedef int32_t i32; typedef int8_t i8;

constexpr float PI = 3.14159265f, TAU = 6.2831853f;

static inline float clampf(float v, float a, float b) { return v < a ? a : v > b ? b : v; }
static inline float sat(float v) { return clampf(v, 0.f, 1.f); }
static inline float mixf(float a, float b, float t) { return a + (b - a) * t; }
static inline float smooth(float t) { t = sat(t); return t * t * (3 - 2 * t); }
static inline float damp(float a, float b, float k, float dt) { return mixf(a, b, 1.f - expf(-k * dt)); }
static inline float sgn(float v) { return v < 0 ? -1.f : 1.f; }
static inline int   imin(int a, int b) { return a < b ? a : b; }
static inline int   imax(int a, int b) { return a > b ? a : b; }
static inline float wrapPi(float a) { while (a > PI) a -= TAU; while (a < -PI) a += TAU; return a; }
static inline int   floordiv(int a, int b) { int q = a / b; return (a % b != 0 && ((a < 0) != (b < 0))) ? q - 1 : q; }

struct v3 { float x, y, z; };
static inline v3 V(float x, float y, float z) { return {x, y, z}; }
static inline v3 operator+(v3 a, v3 b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
static inline v3 operator-(v3 a, v3 b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
static inline v3 operator-(v3 a) { return {-a.x, -a.y, -a.z}; }
static inline v3 operator*(v3 a, float s) { return {a.x * s, a.y * s, a.z * s}; }
static inline v3 operator*(float s, v3 a) { return a * s; }
static inline v3& operator+=(v3& a, v3 b) { a = a + b; return a; }
static inline v3& operator-=(v3& a, v3 b) { a = a - b; return a; }
static inline v3& operator*=(v3& a, float s) { a = a * s; return a; }
static inline float dot(v3 a, v3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
static inline v3 cross(v3 a, v3 b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
static inline float len(v3 a) { return sqrtf(dot(a, a)); }
static inline v3 norm(v3 a) { float l = len(a); return l > 1e-6f ? a * (1.f / l) : v3{0, 1, 0}; }
static inline v3 normOr(v3 a, v3 d) { float l = len(a); return l > 1e-4f ? a * (1.f / l) : d; }
static inline v3 mix(v3 a, v3 b, float t) { return a + (b - a) * t; }
static inline v3 dampv(v3 a, v3 b, float k, float dt) { return mix(a, b, 1.f - expf(-k * dt)); }
static inline v3 flat(v3 a) { return {a.x, 0, a.z}; }
static inline v3 proj(v3 a, v3 n) { return a - n * dot(a, n); }          // onto plane with normal n
static inline v3 rotv(v3 v, v3 k, float a) { float c = cosf(a), s = sinf(a); return v * c + cross(k, v) * s + k * (dot(k, v) * (1 - c)); }

struct quat { float x, y, z, w; };
static inline quat axisAngle(v3 k, float a) { float s = sinf(a * .5f); return {k.x * s, k.y * s, k.z * s, cosf(a * .5f)}; }
static inline quat operator*(quat a, quat b) {
    return {a.w * b.x + a.x * b.w + a.y * b.z - a.z * b.y, a.w * b.y - a.x * b.z + a.y * b.w + a.z * b.x,
            a.w * b.z + a.x * b.y - a.y * b.x + a.z * b.w, a.w * b.w - a.x * b.x - a.y * b.y - a.z * b.z};
}
// basis: columns are right(x), up(y), forward(z); must be orthonormal and right-handed
static inline quat basisQuat(v3 r, v3 u, v3 f) {
    float m00 = r.x, m10 = r.y, m20 = r.z, m01 = u.x, m11 = u.y, m21 = u.z, m02 = f.x, m12 = f.y, m22 = f.z;
    float tr = m00 + m11 + m22; quat q;
    if (tr > 0) { float s = sqrtf(tr + 1) * 2; q = {(m21 - m12) / s, (m02 - m20) / s, (m10 - m01) / s, .25f * s}; }
    else if (m00 > m11 && m00 > m22) { float s = sqrtf(fmaxf(0, 1 + m00 - m11 - m22)) * 2 + 1e-9f; q = {.25f * s, (m01 + m10) / s, (m02 + m20) / s, (m21 - m12) / s}; }
    else if (m11 > m22) { float s = sqrtf(fmaxf(0, 1 + m11 - m00 - m22)) * 2 + 1e-9f; q = {(m01 + m10) / s, .25f * s, (m12 + m21) / s, (m02 - m20) / s}; }
    else { float s = sqrtf(fmaxf(0, 1 + m22 - m00 - m11)) * 2 + 1e-9f; q = {(m02 + m20) / s, (m12 + m21) / s, .25f * s, (m10 - m01) / s}; }
    return q;
}

struct Frame {                                   // rigid frame: r = right, u = up, f = forward
    v3 p, r, u, f;
    v3 at(v3 l) const { return p + r * l.x + u * l.y + f * l.z; }
    v3 dir(v3 l) const { return r * l.x + u * l.y + f * l.z; }
    quat q() const { return basisQuat(r, u, f); }
};
static inline Frame makeFrame(v3 p, v3 up, v3 fwd) {
    Frame F; F.p = p; F.u = norm(up); F.f = normOr(proj(fwd, F.u), normOr(proj(V(0.01f, 0.02f, 1), F.u), V(1, 0, 0))); F.r = cross(F.u, F.f); return F;
}

struct mat4 { float m[16]; };                    // column-major
static inline mat4 mul(const mat4& a, const mat4& b) {
    mat4 r; for (int c = 0; c < 4; c++) for (int i = 0; i < 4; i++) r.m[c * 4 + i] = a.m[i] * b.m[c * 4] + a.m[4 + i] * b.m[c * 4 + 1] + a.m[8 + i] * b.m[c * 4 + 2] + a.m[12 + i] * b.m[c * 4 + 3];
    return r;
}
static inline mat4 perspective(float fovy, float asp, float n, float f) {
    float t = 1.f / tanf(fovy * .5f); mat4 r = {}; r.m[0] = t / asp; r.m[5] = t; r.m[10] = (f + n) / (n - f); r.m[11] = -1; r.m[14] = 2 * f * n / (n - f); return r;
}
static inline mat4 ortho(float h, float n, float f) {
    mat4 r = {}; r.m[0] = 1 / h; r.m[5] = 1 / h; r.m[10] = -2 / (f - n); r.m[14] = -(f + n) / (f - n); r.m[15] = 1; return r;
}
static inline mat4 lookAt(v3 e, v3 t, v3 up) {
    v3 f = norm(t - e), s = norm(cross(f, up)), u = cross(s, f);
    return {{s.x, u.x, -f.x, 0, s.y, u.y, -f.y, 0, s.z, u.z, -f.z, 0, -dot(s, e), -dot(u, e), dot(f, e), 1}};
}

// ---- randomness -------------------------------------------------------------------------
static inline u32 hash32(u32 x) { x ^= x >> 16; x *= 0x7feb352dU; x ^= x >> 15; x *= 0x846ca68bU; x ^= x >> 16; return x; }
static inline u32 hash3(i32 x, i32 y, i32 z) { return hash32((u32)x * 73856093u ^ (u32)y * 19349663u ^ (u32)z * 83492791u); }
struct Rng {
    u32 s;
    explicit Rng(u32 seed = 1) : s(hash32(seed) | 1) {}
    u32 next() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return s; }
    float f() { return (next() >> 8) * (1.f / 16777216.f); }
    float r(float a, float b) { return a + (b - a) * f(); }
    int i(int a, int b) { return a + (int)(next() % (u32)(b - a + 1)); }     // inclusive
    bool p(float c) { return f() < c; }
    v3 dir() { float z = r(-1, 1), a = r(0, TAU), q = sqrtf(1 - z * z); return {q * cosf(a), z, q * sinf(a)}; }
};
static Rng R(0xC0DE);                            // cosmetic randomness only; the world has its own

template <class T, int N> struct Pool {          // fixed-capacity list, swap-remove, never allocates
    T a[N]; int n = 0;
    T* add() { return n < N ? &a[n++] : nullptr; }
    void kill(int i) { a[i] = a[--n]; }
    T& operator[](int i) { return a[i]; }
    void clear() { n = 0; }
    static constexpr int cap = N;
};

struct Ink { u8 k, a, b, m; };                   // densities of the 3 inks (key, A, B) + material
static inline Ink ink(float k, float a, float b, int m = 0) { return {(u8)(sat(k) * 255), (u8)(sat(a) * 255), (u8)(sat(b) * 255), (u8)m}; }
static inline Ink mixInk(Ink p, Ink q, float t) { return {(u8)mixf(p.k, q.k, t), (u8)mixf(p.a, q.a, t), (u8)mixf(p.b, q.b, t), p.m}; }

static float gTime = 0, gRealDt = 0;             // game clock (scaled), real frame time
