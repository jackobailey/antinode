/* The fast painter: works out every point of a drumhead, a cymbal or the rings on the floor plan in one pass, so the browser has a single finished picture to show.
   Without it app.js draws the same pictures layer by layer.
   clang --target=wasm32 -O2 -msimd128 -ffast-math -nostdlib -mbulk-memory -Wl,--no-entry -Wl,--strip-all -Wl,-z,stack-size=16384 -o painter.wasm painter.c */
#include <wasm_simd128.h>
#define OUT(n) __attribute__((export_name(#n)))
typedef unsigned char u8; typedef unsigned short u16; typedef unsigned u32; typedef v128_t V;
enum { G = 150, H = 75, HS = 76, GRAINS = 2600, TABS = 64, WIDE = 2304 };
#define F(x) wasm_f32x4_splat(x)
#define add wasm_f32x4_add
#define sub wasm_f32x4_sub
#define mul wasm_f32x4_mul
#define lanes(f, a, b, c, d) f(a, b, c, d)

static float tabs[TABS][204], T[202][20], trig[H * HS][16], field[2 * G + G * G + 8], c1[G * G + 8], s1[G * G + 8], angle[G * G + 8], dent[G * G + 8], shine[4096], groove[204], gx[GRAINS], gy[GRAINS], dirs[1024][2], box[1024];
static u8 qp[H * HS], pr[G * G + 8]; static u32 dots[G * G + 8]; static u16 from[G], to[G];
static u16 ix[WIDE]; static u32 wx[WIDE]; static short cell[G][8]; static u32 rings[8 * WIDE];
extern u8 __heap_base; static u32 *out, *edge, *base, *wall; static int edges, walls, wide, high; static float reach;
static V seed; static short hole[2][WIDE], *line; static int held[32], holes;

OUT(tabs) float *p_tabs(void) { return tabs[0]; }
OUT(field) float *p_field(void) { return field; }
OUT(angle) float *p_angle(void) { return angle; }
OUT(dent) float *p_dent(void) { return dent; }
OUT(shine) float *p_shine(void) { return shine; }
OUT(groove) float *p_groove(void) { return groove; }
OUT(gx) float *p_gx(void) { return gx; }
OUT(gy) float *p_gy(void) { return gy; }
OUT(box) float *p_box(void) { return box; }
OUT(rings) u32 *p_rings(void) { return rings; }

static inline float root(float x) { return __builtin_sqrtf(x); }
static inline float lowest(float a, float b) { return a < b ? a : b; }
static inline float highest(float a, float b) { return a > b ? a : b; }
static inline float within(float v, float a, float b) { return lowest(highest(v, a), b); }

/* Room for a picture w by h. The rest of the space is for its fixed parts. Returns how much memory is wanted, and grows to it. */
OUT(size) u32 *size(int w, int h, int extra) {
  wide = w; high = h; out = (u32 *)(((u32)&__heap_base + 63) & ~63u); base = edge = out + w * h + 16; wall = base + (extra ? w * h : 0); edges = walls = 0;
  const u32 need = (u32)(edge + extra * w * h) + 40 * 4 * (w + h) + 65536, have = __builtin_wasm_memory_size(0) << 16;
  if (need > have && __builtin_wasm_memory_grow(0, (need - have + 65535) >> 16) == (u32)-1) return 0;
  __builtin_memset(out, 0, w * h * 4); return out;
}
OUT(base) u32 *p_base(void) { return base; }

/* What never changes: how far each point is from the middle, and which way. co, si: one step of a 1024th of a turn. */
OUT(setup) void setup(float co, float si) {
  float c = 1, s = 0; for (int i = 0; i < 1024; i++) { dirs[i][0] = c; dirs[i][1] = s; const float n = c * co - s * si; s = s * co + c * si; c = n; }
  seed = wasm_i32x4_make(0x1234567, 0x89abcdf, 0x3c6ef372, 0x5a827999);
  for (int y = 0, i = 0; y < G; y++) { from[y] = G; to[y] = 0; for (int x = 0; x < G; x++, i++) {
    const float X = (x + .5f) / H - 1, Y = (y + .5f) / H - 1, r = root(X * X + Y * Y); const int p = (int)(r * 200 + .5f); pr[i] = p > 200 ? 200 : p; c1[i] = -Y / r; s1[i] = X / r;
    if (r < 1.1f) { if (x < from[y]) from[y] = x; to[y] = x + 1; }
    if (y < H && x < HS) { const int q = y * HS + x; float *t = trig[q], a = 1, b = 0; const float C = -Y / r, S = X / r; qp[q] = r < 1.03f ? pr[i] : 201; for (int m = 0; m < 8; m++) { const float n = a * C - b * S; b = b * C + a * S; a = n; t[m] = a; t[8 + m] = b; } }
  } }
}

/* The shape of the skin or the metal now. Four numbers a pattern: which one, its lines across, and how far it is up two ways round. Patterns with the same number of lines across differ only from the middle out, so they are added together first;
   and the picture is the same but for signs in all four quarters, so only one is worked out. */
OUT(wave) void wave(int n) {
  if (!n) { __builtin_memset(field, 0, sizeof field); return; } __builtin_memset(T, 0, sizeof T);
  for (int k = 0; k < n; k++) { const float *b = box + 4 * k, *t = tabs[(int)b[0]], A = b[2], B = b[3]; const int m = b[1]; if (!m) for (int p = 0; p <= 200; p++) T[p][16] += t[p] * A; else for (int p = 0; p <= 200; p++) { T[p][m - 1] += t[p] * A; T[p][m + 7] += t[p] * B; } }
  for (int y = 0; y < H; y++) { float *up = field + 2 * G + y * G, *dn = field + 2 * G + (G - 1 - y) * G; for (int x = from[y]; x < HS; x++) {
    const int q = y * HS + x; const float *t = T[qp[q]], *u = trig[q];
    const V c = add(mul(wasm_v128_load(t), wasm_v128_load(u)), mul(wasm_v128_load(t + 4), wasm_v128_load(u + 4))), s = add(mul(wasm_v128_load(t + 8), wasm_v128_load(u + 8)), mul(wasm_v128_load(t + 12), wasm_v128_load(u + 12)));   // odd, even, odd, even
    const V lo = wasm_i32x4_shuffle(c, s, 0, 1, 4, 5), hi = wasm_i32x4_shuffle(c, s, 2, 3, 6, 7), z = add(lo, hi); const float Co = wasm_f32x4_extract_lane(z, 0), Ce = wasm_f32x4_extract_lane(z, 1) + t[16], So = wasm_f32x4_extract_lane(z, 2), Se = wasm_f32x4_extract_lane(z, 3);
    up[x] = Ce + Co + Se + So; up[G - 1 - x] = Ce + Co - Se - So; dn[x] = Ce - Co - Se + So; dn[G - 1 - x] = Ce - Co + Se - So;
  } }
}
static inline V bytes(V r, V g, V b) { const V a = wasm_i16x8_narrow_i32x4(wasm_i32x4_trunc_sat_f32x4(r), wasm_i32x4_trunc_sat_f32x4(g)), c = wasm_i16x8_narrow_i32x4(wasm_i32x4_trunc_sat_f32x4(b), wasm_i32x4_splat(255)), d = wasm_u8x16_narrow_i16x8(a, c); return wasm_i8x16_shuffle(d, d, 0, 4, 8, 12, 1, 5, 9, 13, 2, 6, 10, 14, 3, 7, 11, 15); }
static inline V clampv(V v, float a, float b) { return wasm_f32x4_pmin(wasm_f32x4_pmax(v, F(a)), F(b)); }

/* Light on the skin: brighter and darker by its slope, tinted where it is pressed down. */
OUT(skin) void skin(float r0, float g0, float b0, int moving) {
  for (int y = 0; y < G; y++) for (int x = from[y]; x < to[y]; x += 4) {
    const float *f = field + 2 * G + y * G + x; const V v = moving ? wasm_v128_load(f) : F(0), slope = mul(sub(add(v, v), add(wasm_v128_load(f - 2), wasm_v128_load(f - 2 * G))), F(24)), light = moving ? clampv(slope, -.55f, .4f) : F(0), low = clampv(mul(v, F(-6)), 0, .8f);
    const V ro = add(sub(mul(F(r0), add(F(1), mul(light, F(.5f)))), mul(low, F(14))), F(.5f)), go = add(sub(mul(F(g0), add(F(1), mul(light, F(.62f)))), mul(low, F(92))), F(.5f)), bo = add(sub(mul(F(b0), add(F(1), mul(light, F(.58f)))), mul(low, F(72))), F(.5f));
    wasm_v128_store(dots + y * G + x, bytes(ro, go, bo));
  }
}
/* Light on turned bronze. */
OUT(bronze) void bronze(int moving, float light, float cl, float sl, float bell, int china) {
  const V turn = F(4096 / 3.14159265f), far = F(64 * 3.14159265f - light);
  for (int y = 0; y < G; y++) for (int x = from[y]; x < to[y]; x += 4) {
    const int i = y * G + x; const float *f = field + 2 * G + i; const V v0 = wasm_v128_load(f), dx = moving ? sub(v0, wasm_v128_load(f - 2)) : F(0), dy = moving ? sub(v0, wasm_v128_load(f - 2 * G)) : F(0), d = add(dx, dy), C = wasm_v128_load(c1 + i), S = wasm_v128_load(s1 + i);
    const V bend = add(add(mul(add(mul(dx, C), mul(dy, S)), F(26)), mul(d, F(5))), wasm_v128_load(dent + i)), p = wasm_f32x4_convert_i32x4(wasm_u32x4_extend_low_u16x8(wasm_u16x8_load8x8(pr + i)));
    const V n = mul(p, F(1 / bell)), in = add(add(add(F(.42f), mul(mul(F(.5f), n), add(mul(C, F(cl)), mul(S, F(sl))))), mul(F(.1f), sub(F(1), n))), mul(bend, F(.4f)));
    V u = add(add(wasm_v128_load(angle + i), far), bend); if (china) u = add(u, mul(F(1.5f), clampv(mul(sub(p, F(160)), F(1 / 14.f)), 0, 1)));
    const V k = wasm_v128_and(wasm_i32x4_trunc_sat_f32x4(mul(u, turn)), wasm_i32x4_splat(4095)); const u8 *q = pr + i;
    V o = add(wasm_f32x4_make(groove[q[0]] + shine[wasm_i32x4_extract_lane(k, 0)], groove[q[1]] + shine[wasm_i32x4_extract_lane(k, 1)], groove[q[2]] + shine[wasm_i32x4_extract_lane(k, 2)], groove[q[3]] + shine[wasm_i32x4_extract_lane(k, 3)]), mul(d, F(6)));
    o = mul(o, wasm_f32x4_pmin(F(1), add(F(.66f), mul(F(.068f), sub(p, F(bell)))))); const V v = clampv(wasm_v128_bitselect(in, o, wasm_f32x4_lt(p, F(bell))), 0, 1.15f), t = mul(v, v);
    wasm_v128_store(dots + i, bytes(add(F(96.5f), mul(F(152), v)), add(add(F(52.5f), mul(F(118), v)), mul(F(48), t)), add(add(F(14.5f), mul(F(40), v)), mul(F(92), t))));
  }
}

/* Sand. */
static inline V chance(void) { V s = seed; s = wasm_v128_xor(s, wasm_i32x4_shl(s, 13)); s = wasm_v128_xor(s, wasm_u32x4_shr(s, 17)); s = wasm_v128_xor(s, wasm_i32x4_shl(s, 5)); seed = s; return s; }
static inline V part(V s) { return sub(wasm_v128_or(wasm_u32x4_shr(s, 9), wasm_i32x4_splat(0x3f800000)), F(1)); }      // 0 to 1
static inline V pickx(V k, int j) { return wasm_f32x4_make(dirs[wasm_i32x4_extract_lane(k, 0)][j], dirs[wasm_i32x4_extract_lane(k, 1)][j], dirs[wasm_i32x4_extract_lane(k, 2)][j], dirs[wasm_i32x4_extract_lane(k, 3)][j]); }
static V shaking(V x, V y, int n, int most) {
  const V r = wasm_f32x4_sqrt(add(mul(x, x), mul(y, y))), q = wasm_f32x4_div(F(1), wasm_f32x4_pmax(r, F(1e-6f))), c = mul(wasm_f32x4_neg(y), q), s = mul(x, q), k = wasm_i32x4_trunc_sat_f32x4(add(mul(r, F(200)), F(.5f))), kk = wasm_i32x4_min(k, wasm_i32x4_splat(200));
  V C[9], S[9], e = F(0); C[0] = F(1); S[0] = F(0); for (int m = 1; m <= most; m++) { C[m] = sub(mul(C[m - 1], c), mul(S[m - 1], s)); S[m] = add(mul(S[m - 1], c), mul(C[m - 1], s)); }
  const int a = wasm_i32x4_extract_lane(kk, 0), b = wasm_i32x4_extract_lane(kk, 1), d = wasm_i32x4_extract_lane(kk, 2), g = wasm_i32x4_extract_lane(kk, 3);
  for (int i = 0; i < n; i++) { const float *z = box + 4 * i, *t = tabs[(int)z[0]]; const int m = z[1]; const V v = mul(wasm_f32x4_make(t[a], t[b], t[d], t[g]), add(mul(C[m], F(z[2])), mul(S[m], F(z[3])))); e = add(e, mul(v, v)); }
  return wasm_v128_bitselect(F(9), e, wasm_f32x4_gt(r, F(.98f)));
}
OUT(drift) void drift(int n) {                                    // every grain tries one small step, and takes it if the shaking is no stronger there
  int most = 0; for (int i = 0; i < n; i++) if (box[4 * i + 1] > most) most = box[4 * i + 1];
  for (int i = 0; i < GRAINS; i += 4) {
    const V x = wasm_v128_load(gx + i), y = wasm_v128_load(gy + i), e = shaking(x, y, n, most), st = wasm_f32x4_pmin(F(.05f), mul(wasm_f32x4_sqrt(e), F(.5f))), go = wasm_f32x4_ge(st, F(.0012f)); if (!wasm_v128_any_true(go)) continue;
    const V k = wasm_u32x4_shr(chance(), 22), X = add(x, mul(pickx(k, 0), st)), Y = add(y, mul(pickx(k, 1), st)), ok = wasm_v128_and(go, wasm_f32x4_lt(shaking(X, Y, n, most), mul(e, F(1.02f))));
    wasm_v128_store(gx + i, wasm_v128_bitselect(X, x, ok)); wasm_v128_store(gy + i, wasm_v128_bitselect(Y, y, ok));
  }
}
OUT(jolt) void jolt(float hx, float hy, float force) {             // sand jumps away from a blow, and a few grains are thrown anywhere
  for (int i = 0; i < GRAINS; i += 4) {
    V x = wasm_v128_load(gx + i), y = wasm_v128_load(gy + i); const V dx = sub(x, F(hx)), dy = sub(y, F(hy)), d2 = add(mul(dx, dx), mul(dy, dy)), d = add(wasm_f32x4_sqrt(d2), F(1e-3f));
    V w = wasm_f32x4_pmax(F(0), sub(F(1), mul(d2, F(1 / (.13f * .13f * 64))))); for (int k = 0; k < 6; k++) w = mul(w, w); w = wasm_f32x4_div(mul(w, F(.11f * force)), d);      // near enough a bell curve
    x = add(x, mul(mul(dx, w), add(F(.5f), part(chance())))); y = add(y, mul(mul(dy, w), add(F(.5f), part(chance()))));
    const V r = mul(wasm_f32x4_sqrt(part(chance())), F(.97f)), k = wasm_u32x4_shr(chance(), 22), out = wasm_f32x4_lt(part(chance()), F(.05f * force)); x = wasm_v128_bitselect(mul(r, pickx(k, 0)), x, out); y = wasm_v128_bitselect(mul(r, pickx(k, 1)), y, out);
    const V e = wasm_f32x4_sqrt(add(mul(x, x), mul(y, y))), pull = wasm_v128_bitselect(wasm_f32x4_div(F(.96f), wasm_f32x4_pmax(e, F(1e-6f))), F(1), wasm_f32x4_gt(e, F(.975f)));
    wasm_v128_store(gx + i, mul(x, pull)); wasm_v128_store(gy + i, mul(y, pull));
  }
}

/* One colour over another: a from 0 to 1, colours as red | green << 8 | blue << 16. */
static inline u32 over(u32 was, u32 c, float a) {
  const float b = (was >> 24) * (1 / 255.f) * (1 - a), o = a + b, k = o > 0 ? 1 / o : 0; u32 r = (u32)(o * 255 + .5f) << 24;
  for (int s = 0; s < 24; s += 8) r |= (u32)(((c >> s & 255) * a + (was >> s & 255) * b) * k + .5f) << s; return r;
}
static inline u32 onto(u32 was, u32 c, int a) {                    // the same for something solid: a from 0 to 256
  const u32 rb = was & 0xff00ff, g = was & 0xff00; return 0xff000000 | (((rb << 8) + ((c & 0xff00ff) - rb) * a) >> 8 & 0xff00ff) | (((g << 8) + ((c & 0xff00) - g) * a) >> 8 & 0xff00);
}
/* Thousands of grains, each a small square. tilt leans them with the cymbal. */
static void sand(float R, float w, u32 ink, int every, float nx, float ny, float q) {
  const float c = wide * .5f; const int far = (int)__builtin_ceilf(w) + 1;
  for (int k = 0; k < GRAINS; k += every) {
    float x = gx[k] * R, y = gy[k] * R; const float d = q * (x * nx + y * ny); x += d * nx + c; y += d * ny + c; const float xe = x + w, ye = y + w; if (x < 0 || y < 0) continue; const int i0 = x, j0 = y; if (i0 + far > wide || j0 + far > high) continue;
    for (int j = j0; j < ye; j++) { const float h = lowest(j + 1, ye) - highest(j, y); u32 *o = out + j * wide; for (int i = i0; i < xe; i++) o[i] = onto(o[i], ink, (int)((lowest(i + 1, xe) - highest(i, x)) * h * 256 + .5f)); }
  }
}

/* The shell round a drumhead has just been put in the picture. Remember the points of it that lie over the edge of the skin, and lay out the grid. */
OUT(shell) int shell(float R) {
  const float c = wide * .5f, k = G / (2 * R); reach = R + 1.5f; edges = 0;
  for (int X = 0; X < wide; X++) { const float u = within((X + .5f - c + R) * k - .5f, 0, G - 1.001f); const int i = u, f = (int)((u - i) * 128 + .5f); ix[X] = i; wx[X] = (128 - f) | f << 16; }
  for (int y = 0; y < high; y++) { const float dy = y + .5f - c, h = reach * reach - dy * dy; if (h <= 0) continue; const int a = highest(0, c - root(h)), b = lowest(wide, c + root(h) + 1); for (int x = a; x < b; x++) { const u32 p = out[y * wide + x]; if (p >> 24) { edge[2 * edges] = y * wide + x; edge[2 * edges++ + 1] = p; } } if ((u32)(edge + 2 * edges + 2 * wide) > (__builtin_wasm_memory_size(0) << 16)) return -1; }
  return edges;
}
/* The skin, larger, with sand on it, and the shell's edge over both. */
OUT(drum) void drum(float R, float w, u32 ink, int bare) {
  const float c = wide * .5f, k = G / (2 * R); const V half = wasm_i32x4_splat(8192), full = wasm_i32x4_splat(0xff000000);
  for (int y = 0; y < high; y++) {
    const float dy = y + .5f - c, h = reach * reach - dy * dy; if (h <= 0) continue; const int a = highest(0, c - root(h)), b = lowest(wide, c + root(h) + 1);
    const float v = within((dy + R) * k - .5f, 0, G - 1.001f); const int j = v, f = (int)((v - j) * 128 + .5f); const u32 *p = dots + j * G; const V f0 = wasm_i16x8_splat(128 - f), f1 = wasm_i16x8_splat(f);
    for (int i = ix[a]; i <= ix[b - 1]; i++) { const V t = wasm_i16x8_add(wasm_i16x8_mul(wasm_u16x8_load8x8(p + i), f0), wasm_i16x8_mul(wasm_u16x8_load8x8(p + G + i), f1)); wasm_v128_store(cell[i], wasm_i16x8_shuffle(t, t, 0, 4, 1, 5, 2, 6, 3, 7)); }
    u32 *o = out + y * wide; int x = a;
    #define ONE(n) wasm_i32x4_shr(wasm_i32x4_add(wasm_i32x4_dot_i16x8(wasm_v128_load(cell[ix[n]]), wasm_v128_load32_splat(wx + (n))), half), 14)
    for (; x + 4 <= b; x += 4) wasm_v128_store(o + x, wasm_v128_or(full, wasm_u8x16_narrow_i16x8(wasm_i16x8_narrow_i32x4(ONE(x), ONE(x + 1)), wasm_i16x8_narrow_i32x4(ONE(x + 2), ONE(x + 3)))));
    for (; x < b; x++) { const V z = ONE(x), n = wasm_i16x8_narrow_i32x4(z, z); o[x] = 0xff000000 | wasm_i32x4_extract_lane(wasm_u8x16_narrow_i16x8(n, n), 0); }
  }
  if (!bare) sand(R, w, ink, 1, 0, 0, 0);
  for (int i = 0; i < edges; i++) { const u32 at = edge[2 * i], p = edge[2 * i + 1], a = p >> 24; out[at] = a == 255 ? p : onto(out[at], p, a + (a >> 7)); }
}

/* A filled circle, or with t a ring that wide, over what is there. */
static void disc(float cx, float cy, float r, float t, u32 col, float alpha, int x0, int y0, int x1, int y1) {
  const float ro = r + t * .5f + .5f, ri = t ? r - t * .5f - .5f : -1; const int solid = alpha >= .999f, ya = highest(y0, cy - ro), yb = lowest(y1, cy + ro + 1); const u32 whole = (u32)(alpha * 255 + .5f) << 24 | (col & 0xffffff);
  for (int y = ya; y < yb; y++) {
    const float dy = y + .5f - cy, h = ro * ro - dy * dy; if (h <= 0) continue; const float s = root(h), hi = ri > 0 ? ri * ri - dy * dy : -1, in = hi > 0 ? root(hi) : -1; u32 *o = out + y * wide;
    for (int side = 0; side < (in > 0 ? 2 : 1); side++) {
      const int a = highest(x0, side ? cx + in - .5f : cx - s - .5f), b = lowest(x1, in > 0 && !side ? cx - in + 1.5f : cx + s + 1.5f); const float inner = t ? -1 : ro - 1.02f, fill = inner > 0 ? inner * inner - dy * dy : -1, ff = fill > 0 ? root(fill) : -1; const int fa = highest(a, cx - ff + .5f), fb = lowest(b, cx + ff - .5f);
      for (int x = a; x < b; x++) {
        if (ff > 0 && x == fa && fb > fa && (solid || !(o[fa] >> 24))) { const int ha = holes ? hole[0][y] : fb, hb = holes ? hole[1][y] : fb; for (; x < fb && x < ha; x++) o[x] = whole; if (x < hb) x = hb; for (; x < fb; x++) o[x] = whole; x = fb - 1; continue; }      // the middle of a filled circle needs no working out, nor does what will be covered
        const float dx = x + .5f - cx, d = root(dx * dx + dy * dy), k = t ? within(t * .5f + .5f - (d > r ? d - r : r - d), 0, lowest(1, t)) : within(ro - d, 0, 1); if (k <= 0) continue;
        const float w = k * alpha; o[x] = o[x] >> 24 == 255 ? onto(o[x], col, (int)(w * 256 + .5f)) : over(o[x], col, w);
      }
    }
  }
}
/* One line of the small picture, stretched to the width of the big one. Turning, tilting and enlarging it all at once would take four points of the small picture, weighed two ways, for every point of the big one.
   But any such change is two simpler ones in turn: first along the lines, then across them. Along, there are only as many lines as in the small picture, a third as many or fewer; and across, a point needs only the two lines it lies between.
   du: how much further along the small picture each point is. sl: how far each line has slid against the one before. */
static void stretch(int r, float c, float du, float sl, float rad) {
  short *z = line + (r & 31) * 4 * (wide + 16); held[r & 31] = r; const float dv = r - H + .5f, h = rad * rad - dv * dv, s = root(highest(h, 9)); int a = highest(0, c + (-s - sl * dv) / du - 6), b = lowest(wide, c + (s - sl * dv) / du + 7); a &= ~3; const u32 *from = dots + r * G;
  const V last = wasm_i32x4_splat(((G - 1) << 16) - 1), low = wasm_i32x4_splat(127), step = wasm_i32x4_splat((int)(du * 262144)); V uu = wasm_i32x4_trunc_sat_f32x4(mul(add(F((a + .5f - c) * du + sl * dv + H - .5f), mul(wasm_f32x4_make(0, 1, 2, 3), F(du))), F(65536))); int at[4];
  for (int x = a; x < b; x += 4) {
    const V u = wasm_i32x4_min(wasm_i32x4_max(uu, F(0)), last), f = wasm_v128_and(wasm_i32x4_shr(u, 9), low); uu = wasm_i32x4_add(uu, step); wasm_v128_store(at, wasm_i32x4_shr(u, 16));
    #define ALONG(i, j, k) { const V p = wasm_v128_load64_zero(from + at[i]), q = wasm_v128_load64_zero(from + at[j]), l = wasm_u16x8_extend_low_u8x16(wasm_i32x4_shuffle(p, q, 0, 4, 0, 4)), h = wasm_u16x8_extend_low_u8x16(wasm_i32x4_shuffle(p, q, 1, 5, 1, 5)); wasm_v128_store(z + 4 * (x + i), wasm_i16x8_add(wasm_i16x8_shl(l, 7), wasm_i16x8_mul(wasm_i16x8_sub(h, l), k))); }
    ALONG(0, 1, wasm_i16x8_shuffle(f, f, 0, 0, 0, 0, 2, 2, 2, 2)) ALONG(2, 3, wasm_i16x8_shuffle(f, f, 4, 4, 4, 4, 6, 6, 6, 6))
  }
}
/* A cymbal with its shadow, and for hi-hats the lower one: seen a little from the side when it rocks. rings[] says what the turned grooves look like from the middle out, 8 steps to a point. */
OUT(cymbal) void cymbal(float R, float line_, float shx, float shy, float gap, float nx, float ny, float squash, float w, u32 ink) {
  const float c = wide * .5f, k = 1 / squash - 1, K = k * (2 + k), A = 1 + K * nx * nx, sc = G / (2 * R), far = R + line_ * .5f + 1, whole = R - line_ * .5f - 1.2f;
  /* Where each row is sure to be all metal: no shadow needs painting there first. */
  for (int y = 0; y < high; y++) { const float dy = y + .5f - c, B = K * nx * ny * dy, D = B * B - A * (dy * dy * (1 + K * ny * ny) - (whole - 1) * (whole - 1)), s = D > 0 ? root(D) : 0; int a = c + (-B - s) / A + 1, b = c + (-B + s) / A - 1; if (D <= 0 || b < a) a = b = wide; hole[0][y] = a; hole[1][y] = b; } holes = 1; __builtin_memset(out, 0, wide * high * 4);      // clearing all of it in one go also fetches the memory, which writing it bit by bit would have to wait for
  disc(c + shx, c + shy, R * 1.01f, 0, 0x160630, .28f, 0, 0, wide, high);
  if (gap > 0) { disc(c + gap * .6f, c + gap, R, 0, 0x10446d, 1, 0, 0, wide, high); disc(c + gap * .6f, c + gap, R, 2, 0x348ac0, 1, 0, 0, wide, high); } holes = 0;
  const float ux = sc * (1 + k * nx * nx), vx = sc * k * nx * ny, vy = sc * (1 + k * ny * ny), du = ux - vx * vx / vy, sl = vx / vy, rad = far * sc + 1.5f; line = (short *)edge; for (int i = 0; i < 32; i++) held[i] = -1;
  int gi[4], vs[4]; const V full = wasm_i32x4_splat(0xff000000), steps = wasm_f32x4_make(.5f, 1.5f, 2.5f, 3.5f), last = wasm_i32x4_splat(((G - 1) << 16) - 1), dv = wasm_i32x4_splat((int)(vx * 262144)), each = wasm_f32x4_make(0, 1, 2, 3), half = wasm_i32x4_splat(0x7fff), most = wasm_i16x8_splat(256);
  for (int y = 0; y < high; y++) {
    const float dy = y + .5f - c, B = K * nx * ny * dy, C = dy * dy * (1 + K * ny * ny) - far * far, D = B * B - A * C; if (D <= 0) continue; const float s = root(D); const int a = highest(0, c + (-B - s) / A), b = lowest(wide, c + (-B + s) / A + 1); u32 *o = out + y * wide; const V axx = F(1 + k * nx * nx), axy = F(k * nx * ny * dy), ayx = F(k * nx * ny), ayy = F(dy * (1 + k * ny * ny));
    const float v0 = vx * (a + .5f - c) + vy * dy + H - .5f, v1 = v0 + vx * (b + 3 - a); for (int r = within(lowest(v0, v1) - .01f, 0, G - 2), z = (int)within(highest(v0, v1) + .01f, 0, G - 2) + 1; r <= z; r++) if (held[r & 31] != r) stretch(r, c, du, sl, rad);
    V vv = wasm_i32x4_trunc_sat_f32x4(mul(add(F(v0), mul(each, F(vx))), F(65536)));
    for (int x = a; x < b; x += 4) {
      const V dx = add(F(x - c), steps), qx = add(mul(dx, axx), axy), qy = add(mul(dx, ayx), ayy), rho = wasm_f32x4_sqrt(add(mul(qx, qx), mul(qy, qy)));
      const V v = wasm_i32x4_min(wasm_i32x4_max(vv, F(0)), last), n4 = wasm_i32x4_shr(v, 16), f = wasm_v128_and(wasm_i32x4_shr(v, 1), half); vv = wasm_i32x4_add(vv, dv); wasm_v128_store(gi, wasm_v128_and(add(mul(rho, F(8)), F(8388608)), wasm_i32x4_splat(0x7fffff)));
      const int row = 4 * (wide + 16), v4 = wasm_i32x4_extract_lane(n4, 0); V p0, p1, q0, q1;
      if (v4 == wasm_i32x4_extract_lane(n4, 3)) { const short *p = line + (v4 & 31) * row + 4 * x, *q = line + (v4 + 1 & 31) * row + 4 * x; p0 = wasm_v128_load(p); p1 = wasm_v128_load(p + 8); q0 = wasm_v128_load(q); q1 = wasm_v128_load(q + 8); }
      else {                                                       /* passing from one line of the small picture to the next */
        wasm_v128_store(vs, n4); short p[16], q[16]; for (int n = 0; n < 4; n++) { __builtin_memcpy(p + 4 * n, line + (vs[n] & 31) * row + 4 * (x + n), 8); __builtin_memcpy(q + 4 * n, line + (vs[n] + 1 & 31) * row + 4 * (x + n), 8); } p0 = wasm_v128_load(p); p1 = wasm_v128_load(p + 8); q0 = wasm_v128_load(q); q1 = wasm_v128_load(q + 8);
      }
      const V z0 = wasm_i16x8_shr(wasm_i16x8_add(p0, wasm_i16x8_q15mulr_sat(wasm_i16x8_sub(q0, p0), wasm_i16x8_shuffle(f, f, 0, 0, 0, 0, 2, 2, 2, 2))), 7), z1 = wasm_i16x8_shr(wasm_i16x8_add(p1, wasm_i16x8_q15mulr_sat(wasm_i16x8_sub(q1, p1), wasm_i16x8_shuffle(f, f, 4, 4, 4, 4, 6, 6, 6, 6))), 7);
      const V g = wasm_i32x4_make(rings[gi[0]], rings[gi[1]], rings[gi[2]], rings[gi[3]]), g0 = wasm_u16x8_extend_low_u8x16(g), g1 = wasm_u16x8_extend_high_u8x16(g), ga = wasm_i16x8_sub(most, wasm_i16x8_shuffle(g0, g0, 3, 3, 3, 3, 7, 7, 7, 7)), gb = wasm_i16x8_sub(most, wasm_i16x8_shuffle(g1, g1, 3, 3, 3, 3, 7, 7, 7, 7));
      const V all = wasm_v128_or(full, wasm_u8x16_narrow_i16x8(wasm_i16x8_add(wasm_u16x8_shr(wasm_i16x8_mul(z0, ga), 8), g0), wasm_i16x8_add(wasm_u16x8_shr(wasm_i16x8_mul(z1, gb), 8), g1)));
      if (x + 4 <= b && !wasm_v128_any_true(wasm_f32x4_gt(rho, F(whole)))) { wasm_v128_store(o + x, all); continue; }
      u32 dot[4]; float ro[4], ax[4], ay[4]; wasm_v128_store(dot, all); wasm_v128_store(ro, rho); wasm_v128_store(ax, qx); wasm_v128_store(ay, qy);
      for (int n = 0; n < 4 && x + n < b; n++) {
        const float r = ro[n], t2 = (ax[n] * nx + ay[n] * ny) / r * k, gxx = ax[n] / r + t2 * nx, gyy = ay[n] / r + t2 * ny, g = 1 / root(gxx * gxx + gyy * gyy), d = (r - R) * g, in = within(.5f - d, 0, 1), ln = within(line_ * g * .5f + .5f - (d > 0 ? d : -d), 0, 1); u32 z = o[x + n];
        if (in > 0) z = in >= 1 ? dot[n] : over(z, dot[n], in); if (ln > 0) z = over(z, 0x0a3a5f, ln); o[x + n] = z;
      }
    }
  }
  if (w > 0) sand(R, w, ink, 2, nx, ny, squash - 1);
  for (int y = 0; y < high; y++) {                                 // the picture is round, so a big shadow stops at its edge
    const float dy = y + .5f - c, h = c * c - dy * dy, s = h > 0 ? root(h) : 0; u32 *o = out + y * wide; const int a = within(c - s - 1, 0, wide), b = within(c + s + 1, 0, wide);
    for (int side = 0; side < 2; side++) for (int x = side ? b - 1 - (int)(c / (s + 1) + 2) : 0; x < (side ? wide : a + 3 + (int)(c / (s + 1) + 2)); x++) { if (x < 0 || x >= wide || !o[x]) continue; const float dx = x + .5f - c, in = within(c + .5f - root(dx * dx + dy * dy), 0, 1); if (in < 1) o[x] = in > 0 ? (o[x] & 0xffffff) | (u32)((o[x] >> 24) * in + .5f) << 24 : 0; }
  }
}

/* A ring over something solid, four points at a time. */
static void hoop(float cx, float cy, float r, float t, u32 col, float alpha, int x0, int y0, int x1, int y1) {
  const float ro = r + t * .5f + .5f, ri = highest(0, r - t * .5f - .5f); const int ya = highest(y0, cy - ro), yb = lowest(y1, cy + ro + 1); const V steps = wasm_f32x4_make(.5f, 1.5f, 2.5f, 3.5f), most = F(alpha * lowest(1, t) * 256), edge = F(t * .5f + .5f), c = wasm_u16x8_extend_low_u8x16(wasm_i32x4_splat(col | 0xff000000)), one = wasm_i16x8_splat(128), full = wasm_i16x8_splat(256), R = F(r), top = F(ro * ro), low = F(ri * ri), mid = F(cx + .5f), left = wasm_i32x4_splat(x0), right = wasm_i32x4_splat(x1);
  #define COL(v) wasm_i32x4_min(wasm_i32x4_max(wasm_i32x4_trunc_sat_f32x4(v), left), right)
  for (int y4 = ya; y4 < yb; y4 += 4) {                           // where the ring starts and ends, left and right of its middle, for four rows at a time
    const V dy = add(F(y4 - cy), steps), d2 = mul(dy, dy), out4 = wasm_f32x4_sqrt(wasm_f32x4_pmax(F(0), sub(top, d2))), in4 = wasm_f32x4_sqrt(wasm_f32x4_pmax(F(0), sub(low, d2))); int at[4][4]; float sq[4];
    wasm_v128_store(at[0], COL(sub(mid, out4))); wasm_v128_store(at[1], COL(sub(mid, in4))); wasm_v128_store(at[2], COL(add(mid, in4))); wasm_v128_store(at[3], COL(add(mid, out4))); wasm_v128_store(sq, d2);
    for (int n = 0; n < 4 && y4 + n < yb; n++) { u32 *o = out + (y4 + n) * wide; const V dd = F(sq[n]); int a = 0; for (int side = 0; side < 4; side += 2) for (a = a > at[side][n] ? a : at[side][n]; a < at[side + 1][n]; a += 4) {
      const V dx = add(F(a - cx), steps), d = wasm_f32x4_abs(sub(wasm_f32x4_sqrt(add(mul(dx, dx), dd)), R)), k = mul(clampv(sub(edge, d), 0, 1), most);
      V w = wasm_i32x4_trunc_sat_f32x4(add(k, F(.5f))); if (a + 4 > x1) w = wasm_v128_and(w, wasm_i32x4_gt(right, wasm_i32x4_add(wasm_i32x4_splat(a), wasm_i32x4_const(0, 1, 2, 3))));
      const V was = wasm_v128_load(o + a), w0 = wasm_i16x8_shuffle(w, w, 0, 0, 0, 0, 2, 2, 2, 2), w1 = wasm_i16x8_shuffle(w, w, 4, 4, 4, 4, 6, 6, 6, 6);
      const V p = wasm_u16x8_shr(wasm_i16x8_add(wasm_i16x8_mul(wasm_u16x8_extend_low_u8x16(was), wasm_i16x8_sub(full, w0)), wasm_i16x8_add(wasm_i16x8_mul(c, w0), one)), 8), q = wasm_u16x8_shr(wasm_i16x8_add(wasm_i16x8_mul(wasm_u16x8_extend_high_u8x16(was), wasm_i16x8_sub(full, w1)), wasm_i16x8_add(wasm_i16x8_mul(c, w1), one)), 8);
      wasm_v128_store(o + a, wasm_u8x16_narrow_i16x8(p, q));
    } }
  }
}
/* The floor plan: a fresh floor, a ring for every hit and its bounces, and the walls over them. Seven numbers a ring: middle, radius, how thick, how strong, and a colour in two halves. */
OUT(walls) int keep_walls(const u32 *pic) { walls = 0; for (int i = 0; i < wide * high; i++) if (pic[i] >> 24) { if ((u32)(wall + 2 * walls + 4) > (__builtin_wasm_memory_size(0) << 16)) return -1; wall[2 * walls] = i; wall[2 * walls++ + 1] = pic[i]; } return walls; }
OUT(plan) void plan(int n, int x0, int y0, int x1, int y1) {
  __builtin_memcpy(out, base, wide * high * 4);
  for (int i = 0; i < n; i++) { const float *b = box + 7 * i; hoop(b[0], b[1], b[2], b[3], (u32)b[5] | (u32)b[6] << 16, b[4], x0, y0, x1, y1); }
  for (int i = 0; i < walls; i++) { const u32 at = wall[2 * i], p = wall[2 * i + 1], a = p >> 24, z = out[at]; out[at] = a == 255 ? p : z >> 24 == 255 ? onto(z, p, a + (a >> 7)) : over(z, p, a * (1 / 255.f)); }
}
