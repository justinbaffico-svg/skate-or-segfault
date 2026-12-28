// gfx.h - WebGL2 renderer. The scene is not drawn in colours: it is drawn as densities of three inks,
// then a print pass halftones, misregisters and overprints them onto paper.
#pragma once
#include <GLES3/gl3.h>
#include <emscripten.h>
#include "mesh.h"

struct Inst { v3 p; i16 q[4]; v3 s; Ink c; };    // 36 bytes per object, uploaded once per frame
enum { IM_BOX, IM_ROUND, IM_LIMB, IM_BALL, IM_TUBE, IM_RING, IM_N };
constexpr int IM_CAP[IM_N] = {15000, 1500, 1500, 3200, 900, 64};
static Inst sBox[15000], sRound[1500], sLimb[1500], sBall[3200], sTube[900], sRing[64];
static Inst* sInst[IM_N] = {sBox, sRound, sLimb, sBall, sTube, sRing};
static int   sInstN[IM_N], sShadowN[IM_N];       // instances before sShadowN cast shadows
static u32   sMVao[IM_N], sMIbo[IM_N]; static int sMIdx[IM_N];

static struct Gfx {
    int w = 0, h = 0, cw = 0, ch = 0; u32 fbo, col, dep, sfbo, stex; int smap = 0;
    u32 quadIbo, pChunk, pInst, pSky, pPost, pChunkS, pInstS, emptyVao, instBuf;
    mat4 vp, svp; v3 cam, camF; float fov = 1.1f, aspect = 1.6f; int drawn = 0, culled = 0, tris = 0;
    float neg = 0, mis = 1, speed = 0, glitch = 0, dot = .86f; v3 pal[4], palTo[4];
} G;

static u8 sMatOver = 0;
static void draw(int m, v3 p, quat q, v3 s, Ink c) {
    if (sMatOver && !c.m) c.m = sMatOver;
    if (sInstN[m] >= IM_CAP[m]) return; Inst& i = sInst[m][sInstN[m]++]; i.p = p; i.s = s; i.c = c;
    i.q[0] = (i16)(q.x * 32767); i.q[1] = (i16)(q.y * 32767); i.q[2] = (i16)(q.z * 32767); i.q[3] = (i16)(q.w * 32767);
}
static const quat QI = {0, 0, 0, 1};
static void drawLink(int m, v3 a, v3 b, float ra, Ink c, float rb = -1) {     // stretched between two points
    v3 d = b - a; float L = len(d); if (L < 1e-4f) return; Frame F = makeFrame((a + b) * .5f, d, fabsf(d.y) > .9f * L ? V(0, 0, 1) : V(0, 1, 0)); draw(m, F.p, F.q(), V(ra, L * .5f, rb < 0 ? ra : rb), c);
}

// ---- shaders ----------------------------------------------------------------------------------
#define GLSL(...) "#version 300 es\nprecision highp float;precision highp int;\n" #__VA_ARGS__
static const char* VS_CHUNK = GLSL(
    layout(location = 0) in vec4 a_p; layout(location = 1) in vec4 a_n; layout(location = 2) in vec4 a_c;
    uniform mat4 u_vp; uniform vec3 u_o; uniform float u_fade; out vec3 v_w; out vec3 v_n; out vec3 v_i; flat out int v_m; out float v_f;
    void main() { vec3 w = a_p.xyz / 256. + u_o; v_f = u_fade; v_w = w; v_n = a_n.xyz; v_i = a_c.rgb; v_m = int(a_c.a * 255. + .5); gl_Position = u_vp * vec4(w, 1); });
static const char* VS_INST = GLSL(
    layout(location = 0) in vec3 a_p; layout(location = 1) in vec3 a_n; layout(location = 3) in vec3 i_p; layout(location = 4) in vec4 i_q; layout(location = 5) in vec3 i_s; layout(location = 6) in vec4 i_c;
    uniform mat4 u_vp; out vec3 v_w; out vec3 v_n; out vec3 v_i; flat out int v_m; out float v_f;
    vec3 rot(vec4 q, vec3 v) { return v + 2. * cross(q.xyz, cross(q.xyz, v) + q.w * v); }
    void main() { vec4 q = normalize(i_q); vec3 w = i_p + rot(q, a_p * i_s); v_f = 1.; v_w = w; v_n = rot(q, a_n / max(i_s, vec3(1e-4))); v_i = i_c.rgb; v_m = int(i_c.a * 255. + .5); gl_Position = u_vp * vec4(w, 1); });
static const char* FS_SHADOW = GLSL(void main() {});
static const char* FS_SCENE = GLSL(
    in vec3 v_w; in vec3 v_n; in vec3 v_i; flat in int v_m; in float v_f; out vec4 o;
    uniform vec3 u_cam; uniform vec3 u_sun; uniform float u_far; uniform float u_time; uniform mat4 u_svp; uniform highp sampler2DShadow u_sm; uniform float u_smr;
    float h21(vec2 p) { p = fract(p * vec2(123.34, 456.21)); p += dot(p, p + 45.32); return fract(p.x * p.y); }
    float box(vec2 p, vec2 a, vec2 b, vec2 w) { vec2 s = smoothstep(a - w, a + w, p) * (1. - smoothstep(b - w, b + w, p)); return s.x * s.y; }
    void main() {
        vec3 n = normalize(v_n); vec3 V = u_cam - v_w; float dist = length(V); if (dot(n, V) < 0. && v_m != 0) n = -n;
        vec3 i = v_i; float k = 0.; float lod = 1. - smoothstep(60., 170., dist);
        if (v_m == 1 && abs(n.y) < .5) {
            float u = abs(n.x) > .5 ? v_w.z : v_w.x; vec2 p = vec2(u / 2., v_w.y / 4.); vec2 c = floor(p); vec2 f = fract(p); vec2 w = fwidth(p) * .7;
            float win = box(f, vec2(.2, .24), vec2(.8, .8), w); float r = h21(c + floor(v_w.xz / 64.).yx * 7.); vec3 g = r > .82 ? vec3(0., .95, .05) : r > .7 ? vec3(.35, 0., .5) : vec3(.74, 0., .08);
            i = mix(i, g, win * mix(.55, 1., lod));
        } else if (v_m == 2 && abs(n.y) < .5) {
            float u = abs(n.x) > .5 ? v_w.z : v_w.x; vec2 p = vec2(u / 4., v_w.y / 4.); vec2 f = fract(p); vec2 w = fwidth(p) * .7; float gl = box(f, vec2(.08, .1), vec2(.92, .62), w); float aw = box(f, vec2(.02, .68), vec2(.98, .84), w);
            i = mix(i, vec3(.8, .0, .15), gl); i = mix(i, step(.5, fract(u * 1.)) > .5 ? vec3(0., .0, .95) : vec3(0.), aw * lod + aw * .5 * (1. - lod));
        } else if (v_m == 3) {
            vec2 l = mod(v_w.xz, 64.); vec2 e = min(l, 64. - l); float d = min(e.x, e.y); bool alongZ = e.x < e.y; float t = alongZ ? l.y : l.x; float cr = max(e.x, e.y); float w = fwidth(d) + .01;
            vec3 road = vec3(.5, .02, .1); vec3 walk = vec3(.05, .05, .0); walk.x += .22 * (1. - smoothstep(.02, .06 + w, abs(fract(t / 3.) - .5) * 3.)) * lod;
            float line = (1. - smoothstep(.08, .1 + w, d)) * step(.45, fract(t / 6.)) * step(9., cr); road = mix(road, vec3(0., 1., 0.), line);
            float zeb = step(6.6, cr) * step(cr, 9.2) * step(.5, fract(d / 1.2 + .2)); road = mix(road, vec3(.02), zeb * step(d, 5.4));
            float curb = 1. - smoothstep(.0, w, abs(d - 6.1) - .1); vec3 inn = v_i; inn.x += .18 * (1. - smoothstep(.01, .05 + w, min(abs(fract(v_w.x / 8.) - .5), abs(fract(v_w.z / 8.) - .5)) * 8.)) * lod;
            i = mix(road, walk, smoothstep(6. - w, 6. + w, d)); i = mix(i, inn, smoothstep(9. - w, 9. + w, d)); i = mix(i, vec3(.85, .0, .0), curb);
        } else if (v_m == 5) { i.x += .35 * step(.7, fract(v_w.y * 3.5)); }
        else if (v_m == 6 && abs(n.y) < .5) { float u = abs(n.x) > .5 ? v_w.z : v_w.x; float row = floor(v_w.y * 1.); float bx = fract(u * .5 + .5 * mod(row, 2.)); i.x += .3 * lod * max(step(.93, fract(v_w.y)), step(.96, bx)); vec2 p = vec2(u / 4., v_w.y / 4.); float win = box(fract(p), vec2(.32, .28), vec2(.68, .8), fwidth(p)); i = mix(i, vec3(.8, .1, .1), win); }
        else if (v_m == 7) { float g = step(.93, fract(dot(v_w.xz, vec2(.5, .5)))) + step(.95, fract(v_w.y * .7 + .02)); i.x += .16 * g * lod; }
        else if (v_m == 8) { i.x += .1 * step(.5, fract((v_w.x + v_w.z) * .5)); }
        float L = dot(n, u_sun); float sh = 1.; vec3 d3 = v_w - u_cam;
        if (u_smr > 0.) {
            vec4 s = u_svp * vec4(v_w + n * .12, 1.); vec3 q = s.xyz * .5 + .5; float ed = max(abs(s.x), abs(s.y));
            if (ed < 1. && q.z < 1.) { float r = 1. / u_smr; float a = 0.; a += texture(u_sm, vec3(q.xy + vec2(-r, -r) * .5, q.z - .0008)); a += texture(u_sm, vec3(q.xy + vec2(r, -r) * .5, q.z - .0008)); a += texture(u_sm, vec3(q.xy + vec2(-r, r) * .5, q.z - .0008)); a += texture(u_sm, vec3(q.xy + r * .5, q.z - .0008)); sh = mix(a * .25, 1., smoothstep(.8, 1., ed)); }
        }
        float lit = smoothstep(-.02, .22, L) * sh; float tone = mix(.52, 0., lit) + .13 * (1. - smoothstep(.2, .75, L)) * lit; tone = mix(tone, tone * .72, max(n.y, 0.));
        if (v_m == 10) tone = .38 * (1. - smoothstep(-.1, .25, L)) + .1 * (1. - sh); if (v_m == 4) tone = 0.; if (v_m == 9) { tone = 0.; float r = .5 + .5 * sin(u_time * 9.); i = mix(i, vec3(0.), r * .6); }
        i.x = 1. - (1. - clamp(i.x, 0., 1.)) * (1. - tone);
        float fog = smoothstep(u_far * .38, u_far, dist); fog = max(fog, 1. - v_f); vec3 rd = d3 / dist; float el = max(rd.y, 0.);
        vec3 sky = vec3(0., .62 * exp(-el * 5.), .34 * exp(-el * 11.)); i = mix(i, sky, fog); o = vec4(i, 1. - fog); });
static const char* VS_FULL = GLSL(out vec2 v_u; void main() { vec2 p = vec2(gl_VertexID == 1 ? 3. : -1., gl_VertexID == 2 ? 3. : -1.); v_u = p * .5 + .5; gl_Position = vec4(p, 1., 1.); });
static const char* FS_SKY = GLSL(
    in vec2 v_u; out vec4 o; uniform vec3 u_f; uniform vec3 u_r; uniform vec3 u_u; uniform vec3 u_sund; uniform float u_time;
    float h(vec2 p) { return fract(sin(dot(p, vec2(41.3, 289.1))) * 43758.5); } float ns(vec2 p) { vec2 i = floor(p); vec2 f = fract(p); f = f * f * (3. - 2. * f); return mix(mix(h(i), h(i + vec2(1, 0)), f.x), mix(h(i + vec2(0, 1)), h(i + 1.), f.x), f.y); }
    void main() {
        vec2 p = v_u * 2. - 1.; vec3 d = normalize(u_f + u_r * p.x + u_u * p.y); float el = max(d.y, 0.); vec3 s = vec3(0., .62 * exp(-el * 5.), .34 * exp(-el * 11.));
        float a = acos(clamp(dot(d, u_sund), -1., 1.)); float disc = 1. - smoothstep(.200, .202, a); s = mix(s, vec3(0., .25, 1.), disc); s.z += (1. - disc) * .28 * exp(-(a - .2) * 7.);
        if (d.y > .02) { vec2 c = d.xz / (d.y + .12) * 1.1 + u_time * .006; float n = ns(c) * .6 + ns(c * 2.3 + 7.) * .3 + ns(c * 5.1) * .1; float m = smoothstep(.56, .575, n) * smoothstep(.02, .1, d.y); float un = smoothstep(.56, .72, n); s = mix(s, vec3(.0, .0, .16 * (1. - un)), m * .93); }
        o = vec4(s, 0.); });
static const char* FS_POST = GLSL(
    in vec2 v_u; out vec4 o; uniform sampler2D u_s; uniform highp sampler2D u_d; uniform vec2 u_px; uniform vec2 u_out; uniform vec3 u_pal[4]; uniform float u_cell; uniform float u_dot; uniform float u_mis; uniform float u_neg; uniform float u_time; uniform float u_speed; uniform float u_gl; uniform vec2 u_nf;
    float h(vec2 p) { p = fract(p * vec2(123.34, 456.21)); p += dot(p, p + 45.32); return fract(p.x * p.y); }
    float iz(vec2 u) { float z = texture(u_d, u).r * 2. - 1.; return ((u_nf.y + u_nf.x) - z * (u_nf.y - u_nf.x)) / (2. * u_nf.x * u_nf.y); }
    float spot(vec2 p, float a, float d) { float c = cos(a); float s = sin(a); p = mat2(c, -s, s, c) * p * (6.2831853 / u_cell); float t = .5 - .25 * (cos(p.x) + cos(p.y)); float w = 1.3 / u_cell; float v = smoothstep(t - w, t + w, d * 1.12 - .04); return mix(d, v, u_dot * smoothstep(.02, .1, d)); }
    void main() {
        vec2 u = v_u; vec2 fc = u * u_out;
        if (u_gl > 0.) { float r = h(vec2(floor(u.y * 22.), floor(u_time * 18.))); if (r < u_gl) u.x += (h(vec2(r, 3.)) - .5) * .16 * u_gl; }
        vec2 m = u_px * u_mis; vec4 c = texture(u_s, u); float k = c.r; float a = texture(u_s, u + m * vec2(1.3, -.9)).g; float b = texture(u_s, u + m * vec2(-1.1, 1.2)).b;
        float e0 = iz(u); vec2 x = vec2(u_px.x, 0.); vec2 y = vec2(0., u_px.y); float e = max(abs(iz(u - x) + iz(u + x) - 2. * e0), abs(iz(u - y) + iz(u + y) - 2. * e0)) / max(e0, 1e-5); float near = clamp(e0 * 9., 0., 1.);
        float ed = max(smoothstep(.03, .09, e), smoothstep(.0035, .012, e) * .55 * near) * smoothstep(.0, .35, max(c.a, max(texture(u_s, u - x).a, texture(u_s, u + y).a)));
        vec2 q = u - .5; float an = atan(q.y, q.x); float rr = length(q * vec2(1.25, 1.)); float ln = h(vec2(floor(an * 38.), floor(u_time * 14.))); k = max(k, step(1. - u_speed * .32, ln) * smoothstep(.42, .75, rr) * u_speed * .7);
        float gr = h(fc + 7.) * .5 + h(floor(fc * .5)) * .5; float wear = 1. - .1 * step(.93, gr);
        float ck = spot(fc, .785, k); float ca = spot(fc, .0, a) * wear; float cb = spot(fc, 1.309, b) * wear;
        vec3 col = u_pal[3] * (1. - .035 * gr); col *= mix(vec3(1.), u_pal[1], ca); col *= mix(vec3(1.), u_pal[2], cb); col *= mix(vec3(1.), u_pal[0], ck * .94); col = mix(col, u_pal[0] * .92, ed * .92);
        float ng = step(.5, u_neg); if (ng > 0.) { float l = dot(col, vec3(.3, .55, .15)); vec3 dk = u_pal[0] * .55; vec3 nn = mix(u_pal[1], dk, smoothstep(.12, .85, l)); nn = mix(nn, u_pal[2], cb * .8 * (1. - ck)); col = mix(col, nn, ng); }
        o = vec4(col, 1.); });

static u32 compile(const char* vs, const char* fs) {
    u32 p = glCreateProgram(); const char* src[2] = {vs, fs}; u32 ty[2] = {GL_VERTEX_SHADER, GL_FRAGMENT_SHADER};
    for (int i = 0; i < 2; i++) { u32 s = glCreateShader(ty[i]); glShaderSource(s, 1, &src[i], nullptr); glCompileShader(s); int ok; glGetShaderiv(s, GL_COMPILE_STATUS, &ok); if (!ok) { static char log[2048]; glGetShaderInfoLog(s, 2048, nullptr, log); printf("shader error: %s\n%.80s\n", log, src[i] + 60); } glAttachShader(p, s); }
    glLinkProgram(p); int ok; glGetProgramiv(p, GL_LINK_STATUS, &ok); if (!ok) { static char log[2048]; glGetProgramInfoLog(p, 2048, nullptr, log); printf("link error: %s\n", log); } return p;
}
static int U(u32 p, const char* n) {             // uniform lookup, memoised on (program, literal address)
    static struct { u32 p; const char* n; int loc; } tab[256]; u32 h = (p * 131u ^ (u32)(uintptr_t)n * 2654435761u >> 7) & 255;
    while (tab[h].n && (tab[h].p != p || tab[h].n != n)) h = (h + 1) & 255;
    if (!tab[h].n) tab[h] = {p, n, glGetUniformLocation(p, n)}; return tab[h].loc;
}

struct Strip { u32 vao, vbo; int nQuads, k; v3 o; float born; bool used; }; static Strip gStrip[14];      // luge.h: 40 m of mountain road each
static void uploadMesh(u32& vao, u32& vbo, int n) {
    if (!vao) {
        glGenVertexArrays(1, &vao); glGenBuffers(1, &vbo); glBindVertexArray(vao); glBindBuffer(GL_ARRAY_BUFFER, vbo); glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, G.quadIbo);
        glEnableVertexAttribArray(0); glVertexAttribPointer(0, 4, GL_SHORT, 0, 16, (void*)0); glEnableVertexAttribArray(1); glVertexAttribPointer(1, 4, GL_BYTE, 1, 16, (void*)8); glEnableVertexAttribArray(2); glVertexAttribPointer(2, 4, GL_UNSIGNED_BYTE, 1, 16, (void*)12); glBindVertexArray(0);
    }
    glBindBuffer(GL_ARRAY_BUFFER, vbo); glBufferData(GL_ARRAY_BUFFER, n * 64, sV, GL_STATIC_DRAW);
}
static void uploadChunk(Chunk& c) { uploadMesh(c.vao, c.vbo, c.nQuads); }

struct MV { v3 p, n; };
static MV sMv[2000]; static u16 sMi[9000]; static int sMvN, sMiN;
static void meshGrid(int nu, int nv, MV (*f)(float, float)) {
    int b = sMvN; for (int j = 0; j <= nv; j++) for (int i = 0; i <= nu; i++) sMv[sMvN++] = f(i / (float)nu, j / (float)nv);
    for (int j = 0; j < nv; j++) for (int i = 0; i < nu; i++) { int a = b + i + j * (nu + 1), q[6] = {a, a + 1, a + nu + 2, a, a + nu + 2, a + nu + 1}; for (int k : q) sMi[sMiN++] = k; }
}
static float spw(float v, float e) { return sgn(v) * powf(fabsf(v), e); }
static MV superq(float u, float v, float e1, float e2) {
    float a = u * TAU, b = (v - .5f) * PI, ca = cosf(a), sa = sinf(a), cb = cosf(b), sb = sinf(b);
    return {V(spw(cb, e1) * spw(ca, e2), spw(sb, e1), spw(cb, e1) * spw(sa, e2)), norm(V(spw(cb, 2 - e1) * spw(ca, 2 - e2), spw(sb, 2 - e1), spw(cb, 2 - e1) * spw(sa, 2 - e2)))};
}
static void buildInstMesh(int m) {
    sMvN = sMiN = 0;
    if (m == IM_BOX) for (int f = 0; f < 6; f++) { float s = f & 1 ? 1 : -1; int ax = f / 2; float n[3] = {}; n[ax] = s; int b = sMvN; for (int k = 0; k < 4; k++) { float p[3]; p[ax] = s; p[(ax + 1) % 3] = k == 1 || k == 2 ? 1 : -1; p[(ax + 2) % 3] = k > 1 ? 1 : -1; sMv[sMvN++] = {V(p[0], p[1], p[2]), V(n[0], n[1], n[2])}; } int q[6] = {b, b + 1, b + 2, b, b + 2, b + 3}; for (int k : q) sMi[sMiN++] = k; }
    if (m == IM_ROUND) meshGrid(20, 12, [](float u, float v) { return superq(u, v, .45f, .55f); });
    if (m == IM_LIMB) meshGrid(10, 8, [](float u, float v) { return superq(u, v, .55f, 1); });
    if (m == IM_BALL) meshGrid(11, 7, [](float u, float v) { return superq(u, v, 1, 1); });
    if (m == IM_TUBE) { meshGrid(14, 1, [](float u, float v) { float a = u * TAU; return MV{V(cosf(a), v * 2 - 1, sinf(a)), V(cosf(a), 0, sinf(a))}; }); meshGrid(14, 1, [](float u, float v) { float a = u * TAU; return MV{V(cosf(a) * v, 1, sinf(a) * v), V(0, 1, 0)}; }); meshGrid(14, 1, [](float u, float v) { float a = u * TAU; return MV{V(cosf(a) * v, -1, sinf(a) * v), V(0, -1, 0)}; }); }
    if (m == IM_RING) meshGrid(48, 1, [](float u, float v) { float a = u * TAU, r = v ? 1.f : .93f; return MV{V(cosf(a) * r, 0, sinf(a) * r), V(0, 1, 0)}; });
    u32 vb; glGenVertexArrays(1, &sMVao[m]); glBindVertexArray(sMVao[m]); glGenBuffers(1, &vb); glBindBuffer(GL_ARRAY_BUFFER, vb); glBufferData(GL_ARRAY_BUFFER, sMvN * sizeof(MV), sMv, GL_STATIC_DRAW);
    glEnableVertexAttribArray(0); glVertexAttribPointer(0, 3, GL_FLOAT, 0, 24, (void*)0); glEnableVertexAttribArray(1); glVertexAttribPointer(1, 3, GL_FLOAT, 0, 24, (void*)12);
    glGenBuffers(1, &sMIbo[m]); glBindBuffer(GL_ARRAY_BUFFER, sMIbo[m]); glBufferData(GL_ARRAY_BUFFER, IM_CAP[m] * sizeof(Inst), nullptr, GL_DYNAMIC_DRAW); const int S = sizeof(Inst);
    glEnableVertexAttribArray(3); glVertexAttribPointer(3, 3, GL_FLOAT, 0, S, (void*)0); glEnableVertexAttribArray(4); glVertexAttribPointer(4, 4, GL_SHORT, 1, S, (void*)12); glEnableVertexAttribArray(5); glVertexAttribPointer(5, 3, GL_FLOAT, 0, S, (void*)20); glEnableVertexAttribArray(6); glVertexAttribPointer(6, 4, GL_UNSIGNED_BYTE, 1, S, (void*)32);
    for (int i = 3; i < 7; i++) glVertexAttribDivisor(i, 1);
    u32 ib; glGenBuffers(1, &ib); glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, ib); glBufferData(GL_ELEMENT_ARRAY_BUFFER, sMiN * 2, sMi, GL_STATIC_DRAW); sMIdx[m] = sMiN; glBindVertexArray(0);
}

static void gfxInit() {
    static u32 idx[MAXQ * 6]; for (u32 i = 0; i < MAXQ; i++) { u32 b = i * 4, q[6] = {b, b + 1, b + 2, b, b + 2, b + 3}; memcpy(idx + i * 6, q, 24); }
    glBindVertexArray(0); glGenBuffers(1, &G.quadIbo); glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, G.quadIbo); glBufferData(GL_ELEMENT_ARRAY_BUFFER, sizeof idx, idx, GL_STATIC_DRAW);
    G.pChunk = compile(VS_CHUNK, FS_SCENE); G.pInst = compile(VS_INST, FS_SCENE); G.pSky = compile(VS_FULL, FS_SKY); G.pPost = compile(VS_FULL, FS_POST); G.pChunkS = compile(VS_CHUNK, FS_SHADOW); G.pInstS = compile(VS_INST, FS_SHADOW);
    for (int m = 0; m < IM_N; m++) buildInstMesh(m);
    glGenVertexArrays(1, &G.emptyVao); glGenFramebuffers(1, &G.fbo); glGenFramebuffers(1, &G.sfbo); glGenTextures(1, &G.col); glGenTextures(1, &G.dep); glGenTextures(1, &G.stex);
}
static void texParams(int f) { glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, f); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, f); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE); }
static void gfxResize(int cw, int ch, float scale) {
    int w = imax(16, (int)(cw * scale)), h = imax(16, (int)(ch * scale)); G.cw = cw; G.ch = ch; G.aspect = cw / (float)ch; if (w == G.w && h == G.h) return; G.w = w; G.h = h;
    glBindTexture(GL_TEXTURE_2D, G.col); glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr); texParams(GL_LINEAR);
    glBindTexture(GL_TEXTURE_2D, G.dep); glTexImage2D(GL_TEXTURE_2D, 0, GL_DEPTH_COMPONENT24, w, h, 0, GL_DEPTH_COMPONENT, GL_UNSIGNED_INT, nullptr); texParams(GL_NEAREST);
    glBindFramebuffer(GL_FRAMEBUFFER, G.fbo); glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, G.col, 0); glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, G.dep, 0);
}
static void gfxShadowSize(int s) {
    if (s == G.smap) return; G.smap = s; if (!s) return; glBindTexture(GL_TEXTURE_2D, G.stex); glTexImage2D(GL_TEXTURE_2D, 0, GL_DEPTH_COMPONENT24, s, s, 0, GL_DEPTH_COMPONENT, GL_UNSIGNED_INT, nullptr); texParams(GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_COMPARE_MODE, GL_COMPARE_REF_TO_TEXTURE); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_COMPARE_FUNC, GL_LEQUAL);
    glBindFramebuffer(GL_FRAMEBUFFER, G.sfbo); glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, G.stex, 0); u32 none = GL_NONE; glDrawBuffers(1, &none); glReadBuffer(GL_NONE);
}

// ---- visibility: frustum first, then a software horizon so nothing behind a building is drawn ----------
constexpr int HZ = 512; static float sHz[HZ];
static int hzCol(float a) { return (int)floorf((a + PI) * (HZ / TAU)); }
static bool boxAngles(float x0, float z0, float x1, float z1, float& a, float& w, float& dn, float& df) {
    float X[4] = {x0, x1, x1, x0}, Z[4] = {z0, z0, z1, z1}, mx = (x0 + x1) * .5f - G.cam.x, mz = (z0 + z1) * .5f - G.cam.z, m = atan2f(mx, mz), lo = 9, hi = -9; df = 0;
    if (G.cam.x > x0 - 1 && G.cam.x < x1 + 1 && G.cam.z > z0 - 1 && G.cam.z < z1 + 1) return false;
    for (int i = 0; i < 4; i++) { float dx = X[i] - G.cam.x, dz = Z[i] - G.cam.z, d = wrapPi(atan2f(dx, dz) - m); lo = fminf(lo, d); hi = fmaxf(hi, d); df = fmaxf(df, sqrtf(dx * dx + dz * dz)); }
    float ex = fmaxf(fmaxf(x0 - G.cam.x, G.cam.x - x1), 0), ez = fmaxf(fmaxf(z0 - G.cam.z, G.cam.z - z1), 0); dn = sqrtf(ex * ex + ez * ez); a = m + lo; w = hi - lo; return true;
}
static int cullChunks(Chunk** out) {
    v3 pl[5]; float pd[5]; const float* m = G.vp.m; for (int i = 0; i < 4; i++) { float s = i & 1 ? -1 : 1; int r = i >> 1; pl[i] = V(m[3] + s * m[r], m[7] + s * m[4 + r], m[11] + s * m[8 + r]); pd[i] = m[15] + s * m[12 + r]; }
    static float key[MAXC]; int n = 0; G.culled = 0; for (auto& v : sHz) v = -1e9f;
    for (auto& c : gChunks) if (c.used) { float d = hypotf(c.cx * CS + 32 - G.cam.x, c.cz * CS + 32 - G.cam.z); int i = n++; while (i > 0 && key[i - 1] > d) { key[i] = key[i - 1]; out[i] = out[i - 1]; i--; } key[i] = d; out[i] = &c; }
    int k = 0;
    for (int i = 0; i < n; i++) {
        Chunk& c = *out[i]; float x0 = c.cx * CS, z0 = c.cz * CS, x1 = x0 + CS, z1 = z0 + CS, top = c.topY + 1; bool vis = true; c.visible = false;
        for (int p = 0; p < 4 && vis; p++) { v3 q = V(pl[p].x > 0 ? x1 : x0, pl[p].y > 0 ? top : -4, pl[p].z > 0 ? z1 : z0); vis = dot(pl[p], q) + pd[p] > 0; }
        float a, w, dn, df;
        if (vis && boxAngles(x0, z0, x1, z1, a, w, dn, df) && dn > 1) { float t = (top - G.cam.y) / (top > G.cam.y ? dn : df); int c0 = hzCol(a), c1 = hzCol(a + w); bool hid = true; for (int j = c0; j <= c1 && hid; j++) hid = sHz[(j + HZ * 2) % HZ] >= t; vis = !hid; }
        if (!vis) { G.culled++; continue; }
        for (int b = 0; b < c.nb; b++) { const Building& B = c.b[b]; if (B.damaged || B.tank || B.gone || B.h1 < G.cam.y + 1) continue;
            if (!boxAngles(x0 + B.x, z0 + B.z, x0 + B.x + B.w, z0 + B.z + B.d, a, w, dn, df)) continue; float t = (B.h1 - G.cam.y) / df; int c0 = hzCol(a) + 1, c1 = hzCol(a + w) - 1; for (int j = c0; j <= c1; j++) { float& h = sHz[(j + HZ * 2) % HZ]; h = fmaxf(h, t); } }
        c.visible = true; out[k++] = &c;
    }
    return k;
}

static const v3 PALS[5][4] = {   // key, A, B, paper - one print run per district
    {{.165f, .10f, .34f}, {1.f, .775f, .15f}, {1.f, .36f, .46f}, {.965f, .937f, .875f}},
    {{.06f, .20f, .36f}, {1.f, .86f, .26f}, {1.f, .50f, .22f}, {.955f, .945f, .89f}},
    {{.07f, .22f, .22f}, {.45f, .87f, .74f}, {1.f, .37f, .32f}, {.97f, .945f, .90f}},
    {{.23f, .06f, .26f}, {.48f, .78f, 1.f}, {1.f, .38f, .69f}, {.957f, .93f, .91f}},
    {{.14f, .09f, .30f}, {.79f, .67f, 1.f}, {1.f, .62f, .20f}, {.96f, .94f, .90f}}};
static const v3 SUN = {.447f, .67f, .592f};      // roughly normalised below

#ifdef MOBILE
static float gLens = 0;                          // how far up the screen the view is shifted, in half-heights
#endif
static void gfxFrame(v3 cam, v3 tgt, v3 up, v3 focus, int district, float dpr) {
    v3 sun = norm(SUN); float nearp = .15f, farp = 900, fogFar = gHill ? 340 : gRadius * CS * .98f;
    G.cam = cam; G.camF = norm(tgt - cam); mat4 V_ = lookAt(cam, tgt, up); float fv = G.aspect < 1 ? G.fov * 1.18f : G.fov;
#ifdef MOBILE                                    // held upright: keep a usable width of street, and slide the picture up so thumbs do not cover the skater
    if (G.aspect < 1) fv = 2 * atanf(fmaxf(tanf(G.fov * .59f), .41f / G.aspect * G.fov / 1.02f));
#endif
    G.vp = mul(perspective(fv, G.aspect, nearp, farp), V_);
#ifdef MOBILE
    for (int i = 0; i < 4; i++) G.vp.m[i * 4 + 1] += gLens * G.vp.m[i * 4 + 3];
#endif
    for (int i = 0; i < 4; i++) G.pal[i] = G.pal[3].x == 0 && i < 3 ? PALS[district][i] : dampv(G.pal[i].x == 0 ? PALS[district][i] : G.pal[i], PALS[district][i], 2.2f, gRealDt);
    for (int m = 0; m < IM_N; m++) if (sInstN[m]) { glBindBuffer(GL_ARRAY_BUFFER, sMIbo[m]); glBufferData(GL_ARRAY_BUFFER, IM_CAP[m] * sizeof(Inst), nullptr, GL_DYNAMIC_DRAW); glBufferSubData(GL_ARRAY_BUFFER, 0, sInstN[m] * sizeof(Inst), sInst[m]); }
    static Chunk* list[MAXC]; int n = cullChunks(list); G.drawn = n; G.tris = 0;
    glEnable(GL_DEPTH_TEST); glDisable(GL_CULL_FACE); glDisable(GL_BLEND); glDepthFunc(GL_LEQUAL);
    if (G.smap) {
        const float ext = 62; v3 c = focus + normOr(flat(G.camF), V(0, 0, 1)) * 26.f; v3 f = sun, s = norm(cross(V(0, 1, 0), f)), u = cross(f, s); float tx = 2 * ext / G.smap;   // snap to texels so shadows do not crawl
        float a = dot(c, s), b = dot(c, u); c = c + s * (floorf(a / tx) * tx - a) + u * (floorf(b / tx) * tx - b); G.svp = mul(ortho(ext, 1, 260), lookAt(c + sun * 130.f, c, V(0, 1, 0)));
        glBindFramebuffer(GL_FRAMEBUFFER, G.sfbo); glViewport(0, 0, G.smap, G.smap); glClear(GL_DEPTH_BUFFER_BIT); glEnable(GL_POLYGON_OFFSET_FILL); glPolygonOffset(1.5f, 2);
        glUseProgram(G.pChunkS); glUniformMatrix4fv(U(G.pChunkS, "u_vp"), 1, 0, G.svp.m);
        for (auto& k : gChunks) if (k.used && k.nQuads && fabsf(k.cx * CS + 32 - c.x) < ext + 62 && fabsf(k.cz * CS + 32 - c.z) < ext + 62) { v3 o = k.org(); glUniform3f(U(G.pChunkS, "u_o"), o.x, o.y, o.z); glBindVertexArray(k.vao); glDrawElements(GL_TRIANGLES, k.nQuads * 6, GL_UNSIGNED_INT, 0); }
        if (gHill) for (auto& k : gStrip) if (k.used && len(flat(k.o - c)) < ext + 60) { glUniform3f(U(G.pChunkS, "u_o"), k.o.x, k.o.y, k.o.z); glBindVertexArray(k.vao); glDrawElements(GL_TRIANGLES, k.nQuads * 6, GL_UNSIGNED_INT, 0); }
        glUseProgram(G.pInstS); glUniformMatrix4fv(U(G.pInstS, "u_vp"), 1, 0, G.svp.m); for (int m = 0; m < IM_N; m++) if (sShadowN[m]) { glBindVertexArray(sMVao[m]); glDrawElementsInstanced(GL_TRIANGLES, sMIdx[m], GL_UNSIGNED_SHORT, 0, sShadowN[m]); }
        glDisable(GL_POLYGON_OFFSET_FILL);
    }
    glBindFramebuffer(GL_FRAMEBUFFER, G.fbo); glViewport(0, 0, G.w, G.h); glClearColor(0, 0, 0, 0); glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D, G.stex); if (!G.smap) glBindTexture(GL_TEXTURE_2D, 0);
    static int uo, uf; for (int pass = 0; pass < 2; pass++) {
        u32 p = pass ? G.pInst : G.pChunk; glUseProgram(p); glUniformMatrix4fv(U(p, "u_vp"), 1, 0, G.vp.m); glUniformMatrix4fv(U(p, "u_svp"), 1, 0, G.svp.m); glUniform3f(U(p, "u_cam"), cam.x, cam.y, cam.z); glUniform3f(U(p, "u_sun"), sun.x, sun.y, sun.z);
        glUniform1f(U(p, "u_far"), fogFar); glUniform1f(U(p, "u_time"), gTime); glUniform1i(U(p, "u_sm"), 0); glUniform1f(U(p, "u_smr"), G.smap);
        if (!pass) { uo = U(p, "u_o"); uf = U(p, "u_fade"); for (int i = 0; i < n; i++) { Chunk& c = *list[i]; v3 o = c.org(); glUniform3f(uo, o.x, o.y, o.z); glUniform1f(uf, sat((gTime - c.born) * 1.6f + .05f)); glBindVertexArray(c.vao); glDrawElements(GL_TRIANGLES, c.nQuads * 6, GL_UNSIGNED_INT, 0); G.tris += c.nQuads * 2; }
            if (gHill) for (auto& k : gStrip) if (k.used) { glUniform3f(uo, k.o.x, k.o.y, k.o.z); glUniform1f(uf, 1); glBindVertexArray(k.vao); glDrawElements(GL_TRIANGLES, k.nQuads * 6, GL_UNSIGNED_INT, 0); G.tris += k.nQuads * 2; G.drawn++; } }
        else for (int m = 0; m < IM_N; m++) if (sInstN[m]) { glBindVertexArray(sMVao[m]); glDrawElementsInstanced(GL_TRIANGLES, sMIdx[m], GL_UNSIGNED_SHORT, 0, sInstN[m]); G.tris += sMIdx[m] / 3 * sInstN[m]; }
    }
    float th = tanf(fv * .5f); v3 r = norm(cross(G.camF, up)), u = cross(r, G.camF), sd = norm(V(sun.x, .30f, sun.z));
    glUseProgram(G.pSky); glUniform3f(U(G.pSky, "u_f"), G.camF.x, G.camF.y, G.camF.z);
#ifdef MOBILE
    { v3 f = G.camF - u * (th * gLens); glUniform3f(U(G.pSky, "u_f"), f.x, f.y, f.z); }
#endif
    glUniform3f(U(G.pSky, "u_r"), r.x * th * G.aspect, r.y * th * G.aspect, r.z * th * G.aspect); glUniform3f(U(G.pSky, "u_u"), u.x * th, u.y * th, u.z * th); glUniform3f(U(G.pSky, "u_sund"), sd.x, sd.y, sd.z); glUniform1f(U(G.pSky, "u_time"), gTime);
    glDepthMask(0); glBindVertexArray(G.emptyVao); glDrawArrays(GL_TRIANGLES, 0, 3); glDepthMask(1);
    glBindFramebuffer(GL_FRAMEBUFFER, 0); glViewport(0, 0, G.cw, G.ch); glDisable(GL_DEPTH_TEST); u32 p = G.pPost; glUseProgram(p);
    glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D, G.col); glActiveTexture(GL_TEXTURE1); glBindTexture(GL_TEXTURE_2D, G.dep); glUniform1i(U(p, "u_s"), 0); glUniform1i(U(p, "u_d"), 1);
    glUniform2f(U(p, "u_px"), 1.f / G.w, 1.f / G.h); glUniform2f(U(p, "u_out"), G.cw, G.ch); glUniform3fv(U(p, "u_pal"), 4, &G.pal[0].x); glUniform1f(U(p, "u_cell"), 4.2f * dpr); glUniform1f(U(p, "u_dot"), G.dot); glUniform1f(U(p, "u_mis"), G.mis * G.h / 800.f);
    glUniform1f(U(p, "u_neg"), G.neg); glUniform1f(U(p, "u_time"), gTime); glUniform1f(U(p, "u_speed"), G.speed); glUniform1f(U(p, "u_gl"), G.glitch); glUniform2f(U(p, "u_nf"), nearp, farp); glDrawArrays(GL_TRIANGLES, 0, 3); glActiveTexture(GL_TEXTURE0);
}
