/* The synthesizer once more, for speed. It makes the same sound as tests/reference/sine-bank.js, sum for sum, but works on four samples at a time.
   sine-bank.js is the one to read first: every rule and every number here comes from there.
   The two are kept alike by a test that plays the same music through both and subtracts one from the other.

   No library and no operating system, so the same file can sit inside a plugin. Slow control sums are in doubles, once every 64 samples.
   The samples themselves are in floats, but no sine is ever carried on in floats: each block starts from an exact double, so nothing drifts.

   Built with:
     clang --target=wasm32 -Os -msimd128 -ffp-contract=off -fno-math-errno -nostdlib -mbulk-memory
           -Wl,--no-entry -Wl,--strip-all -Wl,-z,stack-size=32768 -o fast-bank.wasm fast-bank.c
   and then stored as text at the end of tests/reference/fast-bank.js.

   The plugin takes in this very file from bank.cpp, inside a C++ class, so that every copy of the plugin has a synthesizer of its own. NATIVE marks the few lines that differ. */
#ifndef NATIVE
#include <wasm_simd128.h>
#include <stdint.h>

#define OUT(name) __attribute__((export_name(#name)))
#define ASK(name) __attribute__((import_module("m"), import_name(#name)))
ASK(cos) double m_cos(double);
ASK(sin) double m_sin(double);
ASK(pow) double m_pow(double, double);
ASK(tanh) double m_tanh(double);
typedef void *Block;
#endif

typedef v128_t v4;                                                   /* four floats, or two doubles */
#define NB 14
#define STEP 64
#define QUAD 16                                                      /* STEP in groups of four */
#define COMBS 16
#define FROM 7                                                       /* first band the comb filters look after */
#define PIECES 96
#define MAX_VOICES 20
#define LEAVING 6                                                    /* room for those that have to make way, while they fade */
#define TAU 6.283185307179586476925286766559
#define FLOOR 2e-5
#define ADD wasm_f32x4_add
#define SUB wasm_f32x4_sub
#define MUL wasm_f32x4_mul
#define LOAD wasm_v128_load
#define SAVE wasm_v128_store
#define ALL wasm_f32x4_splat
#define ADD2 wasm_f64x2_add
#define SUB2 wasm_f64x2_sub
#define MUL2 wasm_f64x2_mul
#define ALL2 wasm_f64x2_splat
#define TWO wasm_f64x2_make
#define mag __builtin_fabs
#define root __builtin_sqrt
#define ONCE __attribute__((noinline))                               /* kept in one place, not copied to everywhere it is used, to keep the file small */
static inline double least(double a, double b) { return a < b ? a : b; }
static inline double most(double a, double b) { return a > b ? a : b; }
static void blank(void *p, uint32_t n) { __builtin_memset(p, 0, n); }

/* ---------- Memory: blocks in sizes that double, handed back and used again, so playing for hours takes no more than playing for a minute ---------- */
static void *spare[32];
static int sizeOf(uint32_t n) { int k = 6; while ((1u << k) < n) k++; return k; }
#ifndef NATIVE
extern unsigned char __heap_base; static uint32_t top_of;
static void *more(uint32_t size) {
  if (!top_of) top_of = ((uint32_t)&__heap_base + 63) & ~63u; uint32_t p = top_of, end = p + size, have = __builtin_wasm_memory_size(0) << 16;
  if (end > have) __builtin_wasm_memory_grow(0, (end - have + 65535) >> 16);
  top_of = end; return (void *)p;
}
#endif
#ifdef EXACT
static Block take(uint32_t n) { return (Block){ exact(n) }; }
static void give(void *p, uint32_t n) { ::free(p); }
#else
static Block take(uint32_t n) { int k = sizeOf(n); if (spare[k]) { void *p = spare[k]; spare[k] = *(void **)p; return (Block){ p }; } return (Block){ more(1u << k) }; }
static void give(void *p, uint32_t n) { if (!p) return; int k = sizeOf(n); *(void **)p = spare[k]; spare[k] = p; }
#endif

/* ---------- Small sums ---------- */
static uint32_t seed = 1; static double rate, dt;
/* Chance: 16807 times the last one, and what is left over from 2^31 - 1. A power of two less one divides without dividing: what is above it is simply added to what is below, as in casting out nines. */
static inline double rnd(void) { uint64_t p = (uint64_t)seed * 16807; uint32_t q = (uint32_t)(p & 2147483647) + (uint32_t)(p >> 31); seed = q >= 2147483647 ? q - 2147483647 : q; return seed * (1 / 2147483647.0); }
/* Two at a time: whole powers of two, times a series for the little that is left. The even and the odd terms are added up side by side, and the divisions were all done beforehand. */
static ONCE v4 rise2(v4 x) {
  x = wasm_f64x2_pmax(ALL2(-700), x); const v4 k = wasm_f64x2_nearest(MUL2(x, ALL2(1.4426950408889634))), r = SUB2(SUB2(x, MUL2(k, ALL2(6.93147180369123816490e-01))), MUL2(k, ALL2(1.90821492927058770002e-10))), q = MUL2(r, r);
  v4 even = ALL2(1. / 479001600.), odd = ALL2(1. / 39916800.); static const double a[] = { 1. / 3628800., 1. / 40320., 1. / 720., 1. / 24., .5, 1. }, b[] = { 1. / 362880., 1. / 5040., 1. / 120., 1. / 6., 1. };
  for (int i = 0; i < 6; i++) even = ADD2(MUL2(even, q), ALL2(a[i])); for (int i = 0; i < 5; i++) odd = ADD2(MUL2(odd, q), ALL2(b[i]));
  return MUL2(ADD2(even, MUL2(odd, r)), wasm_i64x2_shl(wasm_i64x2_add(wasm_i64x2_extend_low_i32x4(wasm_i32x4_trunc_sat_f64x2_zero(k)), wasm_i64x2_splat(1023)), 52));
}
static inline double rise(double x) { return wasm_f64x2_extract_lane(rise2(ALL2(x)), 0); }      /* e to the x */
/* Sine and cosine of two angles from 0 to a full turn, right to the last digit or two: work out an eighth of the angle, then double it three times. */
static ONCE void turn2(v4 w, v4 *c, v4 *s) {
  v4 x = MUL2(w, ALL2(.125)), q = MUL2(x, x), S = ALL2(-1. / 1307674368000.), C = ALL2(1. / 20922789888000.), one = ALL2(1);
  static const double a[] = { 1. / 6227020800., -1. / 39916800., 1. / 362880., -1. / 5040., 1. / 120., -1. / 6., 1. }, b[] = { -1. / 87178291200., 1. / 479001600., -1. / 3628800., 1. / 40320., -1. / 720., 1. / 24., -.5, 1. };
  for (int i = 0; i < 7; i++) S = ADD2(MUL2(S, q), ALL2(a[i])); for (int i = 0; i < 8; i++) C = ADD2(MUL2(C, q), ALL2(b[i])); S = MUL2(S, x);
  for (int i = 0; i < 3; i++) { v4 d = MUL2(S, C); C = SUB2(one, MUL2(ALL2(2), MUL2(S, S))); S = ADD2(d, d); } *c = C; *s = S;
}
#define TURN(x, y, c, s) { v4 t_ = SUB2(MUL2(x, c), MUL2(y, s)); y = ADD2(MUL2(x, s), MUL2(y, c)); x = t_; }

/* ---------- The sines ----------
   Two at a time. x, y: where each is in its swing. c, s: how far it turns in one sample, and shrinks, if it is fading. All in doubles.
   What is played are floats: four samples of each sine side by side, turned four samples on at every pass. */
typedef struct { v4 xa, ya, xb, yb, ca, sa, cb, sb; } Pair;
static inline v4 left2(v4 a, v4 b) { return wasm_i32x4_shuffle(a, b, 0, 1, 4, 5); }
static inline v4 right2(v4 a, v4 b) { return wasm_i32x4_shuffle(a, b, 2, 3, 6, 7); }
static inline v4 pack2(v4 a, v4 b) { return wasm_i32x4_shuffle(wasm_f32x4_demote_f64x2_zero(a), wasm_f32x4_demote_f64x2_zero(b), 0, 4, 1, 5); }
static inline Pair spread(v4 *x, v4 *y, v4 c, v4 s) {
  Pair p; v4 x0 = *x, y0 = *y, x1 = x0, y1 = y0, x2, y2, x3, y3; TURN(x1, y1, c, s); v4 C = c, S = s; TURN(C, S, c, s); x2 = x0; y2 = y0; TURN(x2, y2, C, S); x3 = x1; y3 = y1; TURN(x3, y3, C, S); v4 u = C, v = S; TURN(C, S, u, v);
  v4 lo = pack2(x0, x1), hi = pack2(x2, x3); p.xa = left2(lo, hi); p.xb = right2(lo, hi); lo = pack2(y0, y1); hi = pack2(y2, y3); p.ya = left2(lo, hi); p.yb = right2(lo, hi);
  v4 k = wasm_f32x4_demote_f64x2_zero(C), m = wasm_f32x4_demote_f64x2_zero(S); p.ca = wasm_i32x4_shuffle(k, k, 0, 0, 0, 0); p.cb = wasm_i32x4_shuffle(k, k, 1, 1, 1, 1); p.sa = wasm_i32x4_shuffle(m, m, 0, 0, 0, 0); p.sb = wasm_i32x4_shuffle(m, m, 1, 1, 1, 1);
  for (int i = 0; i < 4; i++) { u = C; v = S; TURN(C, S, u, v); } TURN(x0, y0, C, S); *x = x0; *y = y0; return p;      /* where both sines are 64 samples on */
}
#define NEXT(x, y, c, s) { v4 t_ = SUB(MUL(x, c), MUL(y, s)); y = ADD(MUL(x, s), MUL(y, c)); x = t_; }
static inline void steady(Pair p, const float *l, const float *r, float *L, float *R) {      /* fading only by themselves, into two channels */
  v4 la = ALL(l[0]), lb = ALL(l[1]), ra = ALL(r[0]), rb = ALL(r[1]), xa = p.xa, ya = p.ya, xb = p.xb, yb = p.yb;
  for (int k = 0; k < STEP; k += 4) {
    SAVE(L + k, ADD(ADD(LOAD(L + k), MUL(ya, la)), MUL(yb, lb))); SAVE(R + k, ADD(ADD(LOAD(R + k), MUL(ya, ra)), MUL(yb, rb)));
    NEXT(xa, ya, p.ca, p.sa); NEXT(xb, yb, p.cb, p.sb);
  }
}
static const float RAMP[4] = { 0, 1, 2, 3 };
static inline v4 sloped(double g0, double g1, v4 *d) { double s = (g1 - g0) / STEP; *d = ALL((float)(s * 4)); return ADD(ALL((float)g0), MUL(LOAD(RAMP), ALL((float)s))); }
static inline void two(Pair p, const double *g0, const double *g1, const float *l, const float *r, float *L, float *R) {      /* with a loudness that slides, into two channels */
  v4 da, db, ga = sloped(g0[0], g1[0], &da), gb = sloped(g0[1], g1[1], &db), la = ALL(l[0]), lb = ALL(l[1]), ra = ALL(r[0]), rb = ALL(r[1]), xa = p.xa, ya = p.ya, xb = p.xb, yb = p.yb;
  for (int k = 0; k < STEP; k += 4) {
    v4 a = MUL(ya, ga), b = MUL(yb, gb); SAVE(L + k, ADD(ADD(LOAD(L + k), MUL(a, la)), MUL(b, lb))); SAVE(R + k, ADD(ADD(LOAD(R + k), MUL(a, ra)), MUL(b, rb)));
    NEXT(xa, ya, p.ca, p.sa); NEXT(xb, yb, p.cb, p.sb); ga = ADD(ga, da); gb = ADD(gb, db);
  }
}

static float busL[STEP], busR[STEP], quickL[STEP], quickR[STEP], wireL[STEP], wireR[STEP], above[STEP], around[STEP], wash[STEP], far[6][STEP], sumL[STEP], sumR[STEP], low[STEP], combL[STEP], combR[STEP];
static float rows[COMBS][STEP];
static inline void four(Pair p, const double *g0, const double *g1, const float *l, const float *r, const float *u, const float *o) {      /* the same into four: two mics, upward, all round */
  v4 da, db, ga = sloped(g0[0], g1[0], &da), gb = sloped(g0[1], g1[1], &db), la = ALL(l[0]), lb = ALL(l[1]), ra = ALL(r[0]), rb = ALL(r[1]), ua = ALL(u[0]), ub = ALL(u[1]), oa = ALL(o[0]), ob = ALL(o[1]), xa = p.xa, ya = p.ya, xb = p.xb, yb = p.yb;
  for (int k = 0; k < STEP; k += 4) {
    v4 a = MUL(ya, ga), b = MUL(yb, gb); SAVE(busL + k, ADD(ADD(LOAD(busL + k), MUL(a, la)), MUL(b, lb))); SAVE(busR + k, ADD(ADD(LOAD(busR + k), MUL(a, ra)), MUL(b, rb)));
    SAVE(above + k, ADD(ADD(LOAD(above + k), MUL(a, ua)), MUL(b, ub))); SAVE(around + k, ADD(ADD(LOAD(around + k), MUL(a, oa)), MUL(b, ob)));
    NEXT(xa, ya, p.ca, p.sa); NEXT(xb, yb, p.cb, p.sb); ga = ADD(ga, da); gb = ADD(gb, db);
  }
}
/* ---------- Fewer points ----------
   A low sine moves so little from one sample to the next that most samples say nothing new. So the lower ones are added up at every fourth sample only, and the three between are filled in
   afterwards, once for the whole sum however many sines are in it. Each is a weighted sum of the ten nearest points, with the weights that go least wrong for anything up to a twentieth of the sample rate,
   which is 2400 Hz at 48000: nowhere more than 104 dB below the sound itself. Filling in usually means waiting for the points still to come. Not here: where a sine will be is known exactly,
   and so is where it was, so the points run from 16 samples before the block to 20 after it, as if this block's pitch and fading had always been so.
   Four sines at a time. Each point is the one before plus a step, and the step changes by a little of where the sine is: d = R d + K y, y = y + d. That is two products a point, where turning takes four. */
#define TAPS 10
#define POINTS (QUAD + TAPS - 1)
#define SLOW (TAU * .05)                                             /* how far a sine may turn in one sample and still be done this way */
#define ENOUGH 7                                                     /* with fewer sines than this, filling in costs more than it saves */
static v4 thin4[4][POINTS], thinQ[2][POINTS]; static int thinned, thinnedQ, sparse;
static inline void clearThin(int buses) { if (thinned < buses) { blank(thin4[thinned], (buses - thinned) * sizeof thin4[0]); thinned = buses; } }
static inline void clearThinQ(void) { if (!thinnedQ) { blank(thinQ, sizeof thinQ); thinnedQ = 1; } }
/* Sine and cosine again, of angles up to 1.3 */
static ONCE void turnSmall(v4 w, v4 *c, v4 *s) {
  v4 x = MUL2(w, ALL2(.5)), q = MUL2(x, x), S = ALL2(-1. / 39916800.), C = ALL2(1. / 479001600.); static const double a[] = { 1. / 362880., -1. / 5040., 1. / 120., -1. / 6., 1. }, b[] = { -1. / 3628800., 1. / 40320., -1. / 720., 1. / 24., -.5, 1. };
  for (int i = 0; i < 5; i++) S = ADD2(MUL2(S, q), ALL2(a[i])); for (int i = 0; i < 6; i++) C = ADD2(MUL2(C, q), ALL2(b[i])); S = MUL2(S, x); v4 d = MUL2(S, C); *c = SUB2(ALL2(1), MUL2(ALL2(2), MUL2(S, S))); *s = ADD2(d, d);
}
#define SQUARE(c, s) { v4 t_ = MUL2(c, s); c = SUB2(MUL2(c, c), MUL2(s, s)); s = ADD2(t_, t_); }
#define FLOATS(a, b) wasm_i32x4_shuffle(wasm_f32x4_demote_f64x2_zero(a), wasm_f32x4_demote_f64x2_zero(b), 0, 1, 4, 5)
/* Two sines that keep their loudness. c, s: a turn of four samples. y and d where the points begin, k for the steps. Moves x and y a block on. */
static inline void begin2(v4 *x, v4 *y, v4 c, v4 s, v4 *y0, v4 *d0, v4 *k) {
  v4 C = c, S = s; *k = SUB2(ADD2(c, c), ALL2(2)); SQUARE(C, S) SQUARE(C, S) v4 X = ADD2(MUL2(*x, C), MUL2(*y, S)), Y = SUB2(MUL2(*y, C), MUL2(*x, S)); *y0 = Y; *d0 = SUB2(Y, SUB2(MUL2(Y, c), MUL2(X, s)));
  SQUARE(C, S) SQUARE(C, S) TURN(*x, *y, C, S)
}
/* Four or eight of a drum's sines, with a loudness that slides. l, r, u, o as in four(). Without u they go into two channels, quick ones.
   Every point has to wait for the one before, so eight side by side take little longer than four: the waiting for one four is filled with the work of the other. */
static void fewer(int n, v4 *x, v4 *y, const v4 *c, const v4 *s, const double *g0, const double *g1, const float *l, const float *r, const float *u, const float *o) {
  v4 a[4], b[4], k[4], Y[2], D[2], K[2], G[2], dG[2]; for (int i = 0; i < n / 2; i++) begin2(x + i, y + i, c[i], s[i], a + i, b + i, k + i);
  for (int i = 0; i < n / 4; i++) { const v4 was = FLOATS(LOAD(g0 + 4 * i), LOAD(g0 + 4 * i + 2)); Y[i] = FLOATS(a[2 * i], a[2 * i + 1]); D[i] = FLOATS(b[2 * i], b[2 * i + 1]); K[i] = FLOATS(k[2 * i], k[2 * i + 1]); dG[i] = MUL(SUB(FLOATS(LOAD(g1 + 4 * i), LOAD(g1 + 4 * i + 2)), was), ALL(1.f / QUAD)); G[i] = SUB(was, MUL(dG[i], ALL(TAPS / 2 - 1))); }
  #define START(i) v4 y##i = Y[i], d##i = D[i], g##i##_ = G[i]; const v4 k##i = K[i], e##i = dG[i], l##i = LOAD(l + 4 * i), r##i = LOAD(r + 4 * i);
  #define ONWARD(i) d##i = ADD(d##i, MUL(k##i, y##i)); y##i = ADD(y##i, d##i); g##i##_ = ADD(g##i##_, e##i);
  #define INTO(bus, q) bus[q] = ADD(bus[q], 
  if (u) clearThin(4); else clearThinQ(); START(0)
  if (n > 4) {
    START(1) if (u) { const v4 u0 = LOAD(u), u1 = LOAD(u + 4), o0 = LOAD(o), o1 = LOAD(o + 4); for (int p = 0; p < POINTS; p++) { const v4 q = MUL(y0, g0_), w = MUL(y1, g1_); INTO(thin4[0], p) ADD(MUL(q, l0), MUL(w, l1))); INTO(thin4[1], p) ADD(MUL(q, r0), MUL(w, r1))); INTO(thin4[2], p) ADD(MUL(q, u0), MUL(w, u1))); INTO(thin4[3], p) ADD(MUL(q, o0), MUL(w, o1))); ONWARD(0) ONWARD(1) } }
    else for (int p = 0; p < POINTS; p++) { const v4 q = MUL(y0, g0_), w = MUL(y1, g1_); INTO(thinQ[0], p) ADD(MUL(q, l0), MUL(w, l1))); INTO(thinQ[1], p) ADD(MUL(q, r0), MUL(w, r1))); ONWARD(0) ONWARD(1) }
  } else if (u) { const v4 u0 = LOAD(u), o0 = LOAD(o); for (int p = 0; p < POINTS; p++) { const v4 q = MUL(y0, g0_); INTO(thin4[0], p) MUL(q, l0)); INTO(thin4[1], p) MUL(q, r0)); INTO(thin4[2], p) MUL(q, u0)); INTO(thin4[3], p) MUL(q, o0)); ONWARD(0) } }
  else for (int p = 0; p < POINTS; p++) { const v4 q = MUL(y0, g0_); INTO(thinQ[0], p) MUL(q, l0)); INTO(thinQ[1], p) MUL(q, r0)); ONWARD(0) }
}
#define CROSSWAYS(a, b, c, d) { v4 e_ = wasm_i32x4_shuffle(a, b, 0, 4, 1, 5), f_ = wasm_i32x4_shuffle(a, b, 2, 6, 3, 7), g_ = wasm_i32x4_shuffle(c, d, 0, 4, 1, 5), h_ = wasm_i32x4_shuffle(c, d, 2, 6, 3, 7); a = left2(e_, g_); b = right2(e_, g_); c = left2(f_, h_); d = right2(f_, h_); }
/* One whole sum: the four sines side by side added together, then the samples between the points. The weights for the first and the last of the three are each other's mirror image, so they share their products. */
static ONCE void fillIn(const v4 *from, float *to) {
  static const float EVEN[5] = { 0.000947954893f, -0.00757881386f, 0.0326626067f, -0.108788657f, 0.582759225f }, ODD[5] = { 5.17029821e-05f, -0.000535660829f, 0.00324938444f, -0.0180989429f, 0.291335246f }, MID[5] = { 0.00132347749f, -0.0105594671f, 0.0452837823f, -0.14811619f, 0.612071639f }; float at[POINTS + 3];
  for (int p = 0; p < POINTS; p += 4) { v4 a = from[p], b = p + 1 < POINTS ? from[p + 1] : ALL(0), c = p + 2 < POINTS ? from[p + 2] : b, d = p + 3 < POINTS ? from[p + 3] : b; CROSSWAYS(a, b, c, d) SAVE(at + p, ADD(ADD(a, b), ADD(c, d))); }
  for (int q = 0; q < QUAD; q += 4) {
    v4 e = ALL(0), f = ALL(0), m = ALL(0); for (int j = 0; j < 5; j++) { const v4 a = LOAD(at + q + j), b = LOAD(at + q + 9 - j), sum = ADD(a, b); e = ADD(e, MUL(sum, ALL(EVEN[j]))); f = ADD(f, MUL(SUB(a, b), ALL(ODD[j]))); m = ADD(m, MUL(sum, ALL(MID[j]))); }
    v4 a = LOAD(at + q + 4), b = ADD(e, f), c = m, d = SUB(e, f); CROSSWAYS(a, b, c, d) float *t = to + q * 4; SAVE(t, ADD(LOAD(t), a)); SAVE(t + 4, ADD(LOAD(t + 4), b)); SAVE(t + 8, ADD(LOAD(t + 8), c)); SAVE(t + 12, ADD(LOAD(t + 12), d));
  }
}

/* Rounding slowly changes how far a sine swings, so it is set right after every block. */
#define TRUE_UP(x, y) { v4 f_ = SUB2(ALL2(1.5), MUL2(ALL2(.5), ADD2(MUL2(x, x), MUL2(y, y)))); x = MUL2(x, f_); y = MUL2(y, f_); }

/* ---------- What there is ---------- */
typedef struct { int n, on; double size; double *aim, *mid, *g, *x, *y, *c, *s, *fall; float *L, *R, *up, *round; uint8_t *slow; Block all; uint32_t bytes; } Hum;
typedef struct { int id; double left; } Held;
typedef struct {
  int n, on, held, tick, jump, tot, len[COMBS], at[COMBS], start[COMBS]; Held hold[8];
  double k, p, skip, rattle, release, quiet, tune, tuneTo, bent, main, level, levelTo, E[NB], up[NB];
  double *x, *y, *w, *a, *fall, *floor, *j, *u; float *gl, *gr; uint8_t *band; double most;                        /* every sine, in the order they came */
  double *X, *Y, *c, *s, *c64, *s64, *Turn, *J, *U, *Fall, *Rise, *Floor; float *Gl, *Gr; uint16_t *who, *seat; int live, from[NB + 1]; /* the same for those still ringing, band by band: see awake() */
  Block all; uint32_t bytes;      /* alive: which sines are still ringing, live of them, or -1 if that has to be looked up */
  float *buf, g[COMBS], lp[COMBS], z[4][8][4]; double pole, P[NB], K[NB], G1[NB], W[NB], A[NB], loss[NB];
} Plate;
typedef struct { int from, mic, late; float g; } Path;
typedef struct { int used, seated, gone, at, idle, np, no, nn, drum, way, goes, went; double slide; double taut, turn, left, right, near, carry, air, blend, loud, loudTo; float *a, *b; Path P[32], O[32], N[32]; Plate *plate; Hum *hum; } Piece;
typedef struct { double x, y, c, s, w0, a, d, e, g, delay, onset, w, f, big; float L, R, up, round; int begun, low; } Part;
typedef struct { int id, n[4], dead, wires, bytes; Piece *seat, *drum; double t, off, release, glide, energy, choke, choked, loud, size, tune, tuneTo, main; Part *P; } Voice;
typedef struct { double x, y, c, s, a; float L, R; int wait; } Tick;
typedef struct { int n, dead, bytes; double fade; Piece *seat; Tick *P; } Tap;

static Piece piece[PIECES]; static int order[PIECES], pieces, LONG, WRAP, mixed; static Voice voice[MAX_VOICES + LEAVING + 1], *voices[MAX_VOICES + LEAVING + 1]; static int nv; static Tap tap[MAX_VOICES + 1], *taps[MAX_VOICES + 1]; static int nt;
static double level = 1, ring, ringTo, ringWas, SWELL, fader[5] = { 1 }, faderTo[5] = { 1 }, cut[8], thin; static float co[4][4][3][4]; static double leak[NB - FROM][NB];
static double box[8192]; static float outL[STEP], outR[STEP], outT[STEP], heard[PIECES][NB]; static uint8_t what[PIECES];
OUT(box) double *get_box(void) { return box; }
OUT(outL) float *get_L(void) { return outL; }
OUT(outR) float *get_R(void) { return outR; }
OUT(outT) float *get_T(void) { return outT; }
OUT(heard) float *get_heard(void) { return &heard[0][0]; }
OUT(what) uint8_t *get_what(void) { return what; }

/* ---------- Outputs ----------
   Everything usually goes into one mix. On top of that there are outputs for one piece each, with all that its close mic and the overheads hear of it, and a last one for the room mics and the echo.
   way says which output a piece has, from 1, or 0 for none, and open which of them are in use. What has none, or one that is not in use, stays in the mix: so whatever is in use, all of them together are the mix.
   Something that is ringing slides from one to the other over eight blocks, a hundredth of a second, and does not break off. */
#define OWN 12
static float own[OWN + 1][2][STEP], part[OWN][6][STEP], sliding[6][STEP], *ear[6]; static double ownCut[OWN][4], roomWas, roomNow; static int openOnes, filling, tailing, sounding, lately;      /* part: a piece's close mic, left and right, and what the overheads get of it, two ways (see mixTo). ear: where the far mics are added up. lately: how long ago there was a sound */
OUT(own) float *get_own(void) { return &own[0][0][0]; }
OUT(sounding) int get_sounding(void) { return sounding; }            /* which of them have something in them now */

/* box holds, for each comb band, five numbers for each of four filter sections, and then how much of an even noise gets into it from where each of the bands is. They only depend on the sample rate. */
OUT(begin) void begin(double r) {
  rate = r; dt = STEP / r; SWELL = 1 - rise(-STEP / r / .022); thin = 1 - rise(-TAU * 49 / r); LONG = 1; while (LONG < r * .13) LONG *= 2; WRAP = LONG - 1;
  for (int side = 0; side < 2; side++) for (int b = 0; b < NB - FROM; b++) for (int q = 0; q < 4; q++) { const double *c = box + b * 20 + q * 5; float (*t)[4] = co[side * 2 + (b >> 2)][q]; t[0][b & 3] = q ? t[0][b & 3] : c[0] * c[5] * c[10] * c[15]; t[1][b & 3] = c[3]; t[2][b & 3] = c[4]; }
  __builtin_memcpy(leak, box + (NB - FROM) * 20, sizeof leak);
}

/* ---------- Pieces of the kit ---------- */
#ifndef NATIVE
static void endVoice(int), endTap(int);
#endif
static void freeHum(Hum *h) { if (h) { give(h->all, h->bytes); give(h, sizeof(Hum)); } }
/* A piece that was taken out of the kit gives back its place. at: where it stands in order. */
#ifndef NATIVE
static void freePlate(Plate *p);
#endif
static void leave(int at) { Piece *s = piece + order[at]; freePlate(s->plate); s->plate = 0; give(s->a, (LONG + STEP) * 4); give(s->b, (LONG + STEP) * 4); freeHum(s->hum); s->used = 0; for (int k = at; k < pieces - 1; k++) order[k] = order[k + 1]; pieces--; }
OUT(piece) int get_piece(void) {
  int i = 0; while (i < PIECES && piece[i].used) i++;
  if (i == PIECES) {                                                 /* every place taken, by kits still ringing after they were swapped: the one that went first is cut short */
    int k = 0; while (k < pieces && !piece[order[k]].gone) k++; if (k == pieces) return -1; i = order[k];
    for (int q = nv - 1; q >= 0; q--) if (voices[q]->seat == piece + i || voices[q]->drum == piece + i) endVoice(q);
    for (int q = nt - 1; q >= 0; q--) if (taps[q]->seat == piece + i) endTap(q); leave(k);
  }
  blank(&piece[i], sizeof(Piece)); piece[i].used = 1; piece[i].turn = piece[i].left = piece[i].right = piece[i].near = piece[i].carry = piece[i].air = piece[i].loud = piece[i].loudTo = 1; piece[i].idle = LONG; return i;
}
static void sit(Piece *s) { if (s->seated) return; s->seated = 1; uint32_t n = (LONG + STEP) * 4; s->a = take(n); s->b = take(n); blank(s->a, n); blank(s->b, n); order[pieces++] = s - piece; }
#ifndef NATIVE
static void asleep(Plate *p);
#endif
static void freePlate(Plate *p) { if (p) { give(p->all, p->bytes); if (p->buf) give(p->buf, p->tot * 4); give(p, sizeof(Plate)); } }
OUT(drop) void drop(int i) {
  Piece *s = piece + i; if (s->hum) for (int k = 0; k < s->hum->n; k++) s->hum->aim[k] = 0; s->gone = 1; if (s->plate) { if (s->seated && s->plate->on) { s->plate->quiet = 25; s->plate->held = 0; } else { freePlate(s->plate); s->plate = 0; } } if (!s->seated) { freeHum(s->hum); s->used = 0; return; }      /* a cymbal still ringing is caught by hand: gone in a third of a second */
  int k = 0; while (order[k] != i) k++; for (; k < pieces - 1; k++) order[k] = order[k + 1]; order[pieces - 1] = i;      /* those taken out come last, in the order they went */
}
OUT(place) void place(int i, int n, double left, double right, double near, double carry, double air, double blend) {
  /* A mic has moved: slide from the old paths to the new ones. If it moves again before it has got there, the newest place waits in N until it has: turning back half way would break the sound off. */
  Piece *s = piece + i; sit(s); const int busy = s->no && s->idle < LONG; Path *to = busy ? s->N : s->P; if (!busy) { s->no = s->nn = 0; if (s->np && s->idle < LONG) { __builtin_memcpy(s->O, s->P, sizeof s->P); s->no = s->np; s->turn = 0; } }
  if (n > 32) n = 32; for (int k = 0; k < n; k++) { const double *m = box + k * 4; to[k] = (Path){ m[0], m[1], least(LONG - STEP, __builtin_floor(m[2] * rate + .5)), m[3] }; } if (busy) s->nn = n; else s->np = n; s->left = left; s->right = right; s->near = near; s->carry = carry; s->air = air; s->blend = blend;
}
OUT(mics) void mics(double close, double over, double room, double tail, double straight) { double t[5] = { close, over, room, tail, straight }; for (int i = 0; i < 5; i++) { faderTo[i] = t[i]; if (!mixed) fader[i] = t[i]; } mixed = 1; }
OUT(ring) void set_ring(double x) { ringTo = x; }
OUT(level) void set_level(double x) { level = x; }
OUT(loud) void set_loud(int i, double x, int jump) { Piece *s = piece + i; if (!s->used) return; s->loudTo = x; if (jump) s->loud = x; if (s->plate) s->plate->levelTo = x; }

/* ---------- Drums answering each other ---------- */
OUT(hum) void set_hum(int i, int n) {                                /* box: f, a, L, R, up, round, n of each */
  Piece *s = piece + i; Hum *old = s->hum, *h = take(sizeof(Hum)); int m = (n + 1) & ~1; h->n = n; h->on = 0; h->size = 0; h->bytes = m * (8 * 8 + 4 * 4 + 1); double *d = h->all = take(h->bytes); blank(d, h->bytes);
  h->aim = d; h->mid = d + m; h->g = d + 2 * m; h->x = d + 3 * m; h->y = d + 4 * m; h->c = d + 5 * m; h->s = d + 6 * m; h->fall = d + 7 * m; float *f = (float *)(d + 8 * m); h->L = f; h->R = f + m; h->up = f + 2 * m; h->round = f + 3 * m; h->slow = (uint8_t *)(f + 4 * m);
  for (int k = 0; k < n; k++) { double w = TAU * box[k] / rate; h->x[k] = 1; h->slow[k] = w < SLOW; h->c[k] = m_cos(w); h->s[k] = m_sin(w); h->fall[k] = rise(-box[n + k] * STEP / rate); h->L[k] = box[2 * n + k]; h->R[k] = box[3 * n + k]; h->up[k] = box[4 * n + k]; h->round[k] = box[5 * n + k]; }
  if (old && old->n == n) {                                          /* retuned or turned down while it hums: carry on from what is heard now */
    h->on = old->on; for (int k = 0; k < n; k++) { h->aim[k] = old->aim[k]; h->x[k] = old->x[k]; h->y[k] = old->y[k]; double now = mag(box[2 * n + k]) + mag(box[3 * n + k]), q = now > 1e-9 ? (mag(old->L[k]) + mag(old->R[k])) / now : 0; h->mid[k] = old->mid[k] * q; h->g[k] = old->g[k] * q; }
  }
  freeHum(old); s->hum = h;
}
OUT(stir) void stir(int i, int n) { Hum *h = piece[i].hum; if (!h || h->n != n) return; for (int k = 0; k < n; k++) h->aim[k] = root(h->aim[k] * h->aim[k] + box[k] * box[k]); h->on = 1; }
static void quietHum(Hum *h) { h->on = 0; h->size = 0; for (int k = 0; k < h->n; k++) h->aim[k] = h->mid[k] = h->g[k] = 0; }
static void stepHum(Hum *h) {
  int m = 0, use[2], f = 0, few[8]; double size = 0, any = 0, g0[2], g1[2], h0[8], h1[8]; float l[2], r[2], u[2], o[2], fl[8], fr[8], fu[8], fo[8];
  for (int i = 0; i <= h->n; i++) {
    if (i < h->n) {
      h->aim[i] *= h->fall[i]; h->mid[i] += (h->aim[i] - h->mid[i]) * SWELL; double was = h->g[i], now = h->g[i] = was + (h->mid[i] - was) * SWELL, big = mag(h->L[i]) + mag(h->R[i]);
      if (most(most(h->aim[i], h->mid[i]), most(was, now)) * big < 1e-6) continue; any = 1; double q = most(mag(h->L[i]), mag(h->R[i])) * now * ring; size += q * q;
      if (sparse && h->slow[i]) { few[f] = i; h0[f] = was * ringWas; h1[f] = now * ring; fl[f] = h->L[i]; fr[f] = h->R[i]; fu[f] = h->up[i]; fo[f++] = h->round[i]; } else { use[m] = i; g0[m] = was * ringWas; g1[m] = now * ring; l[m] = h->L[i]; r[m] = h->R[i]; u[m] = h->up[i]; o[m++] = h->round[i]; }
    } else if (m) { use[1] = use[0]; g0[1] = g1[1] = 0; l[1] = r[1] = u[1] = o[1] = 0; m = 3; }
    if (f == 8 || (f && i == h->n)) {
      const int n = f, to = f > 4 ? 8 : 4; for (; f < to; f++) { few[f] = few[0]; h0[f] = h1[f] = 0; fl[f] = fr[f] = fu[f] = fo[f] = 0; } v4 x[4], y[4], c[4], s[4]; for (int k = 0; k < to / 2; k++) { const int a = few[2 * k], b = few[2 * k + 1]; x[k] = TWO(h->x[a], h->x[b]); y[k] = TWO(h->y[a], h->y[b]); c[k] = TWO(h->c[a], h->c[b]); s[k] = TWO(h->s[a], h->s[b]); SQUARE(c[k], s[k]) SQUARE(c[k], s[k]) }
      fewer(to, x, y, c, s, h0, h1, fl, fr, fu, fo); double X[8], Y[8]; for (int k = 0; k < to / 2; k++) { TRUE_UP(x[k], y[k]) SAVE(X + 2 * k, x[k]); SAVE(Y + 2 * k, y[k]); } for (int k = 0; k < n; k++) { h->x[few[k]] = X[k]; h->y[few[k]] = Y[k]; } f = 0;
    }
    if (m < 2) continue; int a = use[0], b = use[1]; v4 x = TWO(h->x[a], h->x[b]), y = TWO(h->y[a], h->y[b]); four(spread(&x, &y, TWO(h->c[a], h->c[b]), TWO(h->s[a], h->s[b])), g0, g1, l, r, u, o); TRUE_UP(x, y);
    h->x[a] = wasm_f64x2_extract_lane(x, 0); h->y[a] = wasm_f64x2_extract_lane(y, 0); if (m == 2) { h->x[b] = wasm_f64x2_extract_lane(x, 1); h->y[b] = wasm_f64x2_extract_lane(y, 1); } m = 0;
  }
  h->size = root(size); if (!any) quietHum(h);
}

/* ---------- Taps ---------- */
OUT(tap) void add_tap(int i, int n) {                                /* box: seven numbers for each sine */
  sit(piece + i); if (nt >= MAX_VOICES) { taps[0]->dead = 1; Tap *t = taps[0]; give(t->P, t->bytes); t->P = 0; for (int k = 1; k < nt; k++) taps[k - 1] = taps[k]; nt--; }
  Tap *t = tap; while (t->P) t++; t->bytes = (n + 1) * sizeof(Tick); t->P = take(t->bytes); t->n = 0; t->dead = 0; t->fade = 0; t->seat = piece + i; taps[nt++] = t;
  for (int k = 0; k < n; k++) { const double *d = box + k * 7; double w = TAU * d[0] / rate; if (!(w < 2.9)) continue; double f = rise(-d[1] / rate); t->P[t->n++] = (Tick){ m_cos(d[4]), m_sin(d[4]), m_cos(w) * f, m_sin(w) * f, d[1], d[2], d[3], __builtin_floor(d[5] * rate / STEP + .5) }; }
}
static void stepTap(Tap *t) {
  int any = 0, m = 0; Tick *use[2]; float l[2], r[2]; double f = t->fade ? rise(-t->fade / rate) : 1;
  for (int i = 0; i <= t->n; i++) {
    if (i < t->n) { Tick *q = t->P + i; if (q->wait > 0) { q->wait--; any = 1; continue; } if ((q->x * q->x + q->y * q->y) * ((double)q->L * q->L + (double)q->R * q->R) < FLOOR * FLOOR) continue; any = 1; use[m] = q; l[m] = q->L; r[m] = q->R; m++; }
    else if (m) { use[1] = use[0]; l[1] = r[1] = 0; m = 3; }
    if (m < 2) continue; Tick *a = use[0], *b = use[1]; v4 x = TWO(a->x, b->x), y = TWO(a->y, b->y), k = ALL2(f); steady(spread(&x, &y, MUL2(TWO(a->c, b->c), k), MUL2(TWO(a->s, b->s), k)), l, r, quickL, quickR);
    a->x = wasm_f64x2_extract_lane(x, 0); a->y = wasm_f64x2_extract_lane(y, 0); if (m == 2) { b->x = wasm_f64x2_extract_lane(x, 1); b->y = wasm_f64x2_extract_lane(y, 1); } m = 0;
  }
  t->dead = !any;
}

/* ---------- Drums ---------- */
OUT(hold) void hold(int drum, double k) { for (int i = 0; i < nv; i++) if (voices[i]->drum == piece + drum) voices[i]->choke *= 1 - k; }
OUT(hush) void hush(int i) { Hum *h = piece[i].hum; if (h) for (int k = 0; k < h->n; k++) h->aim[k] = 0; }
static ONCE void endVoice(int i) { give(voices[i]->P, voices[i]->bytes); voices[i]->P = 0; for (int k = i + 1; k < nv; k++) voices[k - 1] = voices[k]; nv--; }
static void endTap(int i) { give(taps[i]->P, taps[i]->bytes); taps[i]->P = 0; for (int k = i + 1; k < nt; k++) taps[k - 1] = taps[k]; nt--; }
OUT(hit) void hit(int seat, int drum, int n, int id, double gate, double release, double glide, double main) {      /* box: eleven numbers for each sine */
  int staying = 0, quietest = -1; for (int i = 0; i < nv; i++) if (voices[i]->choke > 0) { staying++; if (quietest < 0 || voices[i]->loud < voices[quietest]->loud) quietest = i; } if (staying >= MAX_VOICES) voices[quietest]->choke = 0;      /* too many: the quietest fades out */
  if (nv >= MAX_VOICES + LEAVING) { int a = 0; for (int i = 1; i < nv; i++) if (voices[i]->loud < voices[a]->loud) a = i; endVoice(a); }
  Voice *v = voice; while (v->P) v++; int bytes = (n + 1) * sizeof(Part); sit(piece + seat); *v = (Voice){ .id = id, .bytes = bytes, .seat = piece + seat, .drum = piece + drum, .off = gate > 0 ? gate : -1, .release = release, .glide = glide, .energy = 1, .choke = 1, .choked = 1, .loud = 1, .tune = 1, .tuneTo = 1, .main = main }; v->P = take(bytes); voices[nv++] = v;
  /* Sorted by what they need: 0 the skin's own patterns, 1 the crowded top, which bends with it, 2 those with a fixed pitch, 3 the wires. */
  Part *q = v->P; static const uint8_t sort[5] = { 0, 1, 2, 2, 3 };
  for (int g = 0; g < 4; g++) for (int i = 0; i < n; i++) {
    const double *d = box + i * 11; int kind = d[7]; if (sort[kind] != g) continue; double w = TAU * d[0] / rate;
    v4 c, z; const double at = d[4] - TAU * __builtin_nearbyint(d[4] / TAU); turn2(TWO(at, w), &c, &z);
    *q = (Part){ .x = wasm_f64x2_extract_lane(c, 0), .y = wasm_f64x2_extract_lane(z, 0), .w0 = w, .a = d[1], .d = rise(-d[1] * dt), .g = d[5] <= 0 && !(d[6] > 0) ? 1 : 0, .delay = d[5], .onset = d[6], .w = d[8], .f = d[0], .big = most(mag(d[2]), mag(d[3])), .L = d[2], .R = d[3], .up = d[9], .round = d[10], .low = i == 0 };
    if (g == 2) { q->c = wasm_f64x2_extract_lane(c, 1); q->s = wasm_f64x2_extract_lane(z, 1); } q++; v->n[g]++;
  }
  v->wires = v->n[3] > 0;
}
/* A skin has one tension at a time. All the hits still ringing on a drum are bent by the one that pulls hardest, so that an old one moves with a new one and the two never beat against each other. */
static void tighten(void) {
  for (int i = 0; i < nv; i++) voices[i]->drum->taut = 0;
  for (int i = 0; i < nv; i++) { const Voice *v = voices[i]; const double pull = v->glide * m_pow(v->energy * v->choked * v->choked, .6); if (pull > v->drum->taut) v->drum->taut = pull; }
}
static void stepHit(Voice *v) {
  double t1 = v->t + dt, bend = root(1 + v->drum->taut); v->tune += (v->tuneTo - v->tune) * .08; double c0 = v->choked; v->choked += (v->choke - v->choked) * .25; double c1 = v->choked;
  double rel = v->off >= 0 && t1 > v->off ? rise(-6.91 * (t1 - v->off) / v->release) : 1, energy = 0, loud = 0, size = 0, g0[2], g1[2], w[2]; int any = 0, lost = 0, wires = 0, start = 0; float l[2], r[2], u[2], o[2]; Part *few[8]; double h0[8], h1[8], fw[8]; float fl[8], fr[8], fu[8], fo[8];
  if (v->wires) blank(low, sizeof low);
  for (int g = 0; g < 4; start += v->n[g++]) {
    int n = v->n[g], m = 0, f = 0; Part *use[2]; double tuned = g < 2 ? bend * v->tune : 1; float *oL = g == 3 ? wireL : quickL, *oR = g == 3 ? wireR : quickR;
    for (int i = 0; i <= n; i++) {
      if (i < n) {
        Part *q = v->P + start + i; if (q->begun < 0) continue; double W = q->w0 * tuned; if (g == 3) W += TAU * ((rnd() - .5) * 900) / rate;
        if (W > TAU * .46) { any = 1; if (g != 3) { q->begun = -1; lost = 1; } continue; }
        double at = t1 - q->delay, was = q->g, now = 0;
        if (at >= 0) { if (!q->begun) { q->begun = 1; q->e = rise(-q->a * at); } else q->e *= q->d; now = q->e * rel; if (q->onset > 0 && at < q->onset) now *= .5 - .5 * m_cos(TAU / 2 * at / q->onset); }
        q->g = now; energy += q->w * now * now; double b = q->big * now; loud += b; size += b * b;
        if (was == 0 && now == 0) { if (t1 > q->delay + .1) { q->begun = -1; lost = 1; } else any = 1; continue; }
        if (b * c1 < FLOOR && t1 > q->delay + q->onset + .005) { q->begun = -1; lost = 1; continue; }
        any = 1; if (sparse && g < 3 && W < SLOW) { few[f] = q; h0[f] = was * c0; h1[f] = now * c1; fw[f] = W; fl[f] = q->L; fr[f] = q->R; fu[f] = q->up; fo[f++] = q->round; } else { use[m] = q; g0[m] = was * c0; g1[m] = now * c1; w[m] = W; l[m] = q->L; r[m] = q->R; u[m] = q->up; o[m] = q->round; m++; }
        if (q->low && v->wires) {                                    /* the lowest sine, which works the wires */
          v4 x = ALL2(q->x), y = ALL2(q->y), c, s; turn2(ALL2(W), &c, &s); Pair p = spread(&x, &y, c, s); v4 k = ALL((float)now); for (int j = 0; j < STEP; j += 4) { SAVE(low + j, MUL(p.ya, k)); NEXT(p.xa, p.ya, p.ca, p.sa); }
        }
      } else if (m) { use[1] = use[0]; g0[1] = g1[1] = 0; w[1] = w[0]; l[1] = r[1] = u[1] = o[1] = 0; m = 3; }
      if (f == 8 || (f && i == n)) {
        const int full = f, to = f > 4 ? 8 : 4; for (; f < to; f++) { few[f] = few[0]; h0[f] = h1[f] = 0; fw[f] = fw[0]; fl[f] = fr[f] = fu[f] = fo[f] = 0; } v4 x[4], y[4], c[4], s[4];
        for (int k = 0; k < to / 2; k++) { const Part *a = few[2 * k], *b = few[2 * k + 1]; x[k] = TWO(a->x, b->x); y[k] = TWO(a->y, b->y); if (g == 2) { c[k] = TWO(a->c, b->c); s[k] = TWO(a->s, b->s); SQUARE(c[k], s[k]) SQUARE(c[k], s[k]) } else turnSmall(MUL2(LOAD(fw + 2 * k), ALL2(4)), c + k, s + k); }
        fewer(to, x, y, c, s, h0, h1, fl, fr, g ? 0 : fu, fo); double X[8], Y[8]; for (int k = 0; k < to / 2; k++) { TRUE_UP(x[k], y[k]) SAVE(X + 2 * k, x[k]); SAVE(Y + 2 * k, y[k]); } for (int k = 0; k < full; k++) { few[k]->x = X[k]; few[k]->y = Y[k]; } f = 0;
      }
      if (m < 2) continue; Part *a = use[0], *b = use[1]; v4 x = TWO(a->x, b->x), y = TWO(a->y, b->y), c, s; if (g == 2) { c = TWO(a->c, b->c); s = TWO(a->s, b->s); } else turn2(TWO(w[0], w[1]), &c, &s);
      Pair p = spread(&x, &y, c, s); if (g == 0) four(p, g0, g1, l, r, u, o); else { if (g == 3 && !wires) { wires = 1; blank(wireL, sizeof wireL); blank(wireR, sizeof wireR); } two(p, g0, g1, l, r, oL, oR); }
      TRUE_UP(x, y); a->x = wasm_f64x2_extract_lane(x, 0); a->y = wasm_f64x2_extract_lane(y, 0); if (m == 2) { b->x = wasm_f64x2_extract_lane(x, 1); b->y = wasm_f64x2_extract_lane(y, 1); } m = 0;
    }
  }
  /* The wires only touch the lower skin on part of each swing, so the rattle pulses with the lowest sine. */
  if (wires) for (int k = 0; k < STEP; k += 4) { v4 e = ADD(ALL(.8f), MUL(ALL(.5f), LOAD(low + k))); SAVE(quickL + k, ADD(LOAD(quickL + k), MUL(LOAD(wireL + k), e))); SAVE(quickR + k, ADD(LOAD(quickR + k), MUL(LOAD(wireR + k), e))); }
  if (lost) { Part *to = v->P, *q = v->P; for (int g = 0; g < 4; g++) { int n = v->n[g], keep = 0; for (int i = 0; i < n; i++, q++) if (q->begun >= 0) { if (to != q) *to = *q; to++; keep++; } v->n[g] = keep; } }
  v->energy = least(1, energy); v->loud = loud * c1; v->size = root(size) * c1; v->t = t1; v->dead = !any;
}

/* ---------- Cymbals ---------- */
/* What is in the combs grows or fades by keep, and what is on its way through the filters with it, so that nothing steps. Then fresh noise is stirred in. */
static void fill(Plate *p, double keep, double add) {
  float *B = p->buf; const float k = keep; const double a = add * 3.4641; for (int i = 0; i < p->tot; i++) B[i] = B[i] * k + (float)(a * (rnd() - .5));
  for (int c = 0; c < COMBS; c++) p->lp[c] *= k; for (int h = 0; h < 4; h++) for (int i = 0; i < 8; i++) for (int j = 0; j < 4; j++) p->z[h][i][j] *= k;
}
/* box: k, p, skip, rattle, release, main, level, pole, then up, W, A, K, loss (14 each), comb lengths and gains (16 each), then for each sine f, a, gl, gr, band. keep: the combs of the last one ring on. */
OUT(plate) void set_plate(int i, int n, int keep) {
  Piece *s = piece + i; Plate *old = s->plate, *p = take(sizeof(Plate)); blank(p, sizeof(Plate)); const double *d = box; int m = (n + 1) & ~1; p->n = n;
  p->k = d[0]; p->p = d[1]; p->skip = d[2]; p->rattle = d[3]; p->release = d[4]; p->main = d[5]; p->levelTo = d[6]; p->level = old ? old->level : d[6]; p->pole = d[7]; p->tune = p->tuneTo = 1; d += 8;
  for (int b = 0; b < NB; b++) { p->up[b] = d[b]; p->W[b] = d[NB + b]; p->A[b] = d[2 * NB + b]; p->K[b] = d[3 * NB + b]; p->loss[b] = d[4 * NB + b]; } d += 5 * NB;
  for (int c = 0; c < COMBS; c++) { p->start[c] = p->tot; p->len[c] = d[c]; p->tot += p->len[c]; p->g[c] = d[COMBS + c]; } d += 2 * COMBS;
  m += 8; p->bytes = m * (20 * 8 + 4 * 4 + 2 * 2 + 1); p->live = -1; double *f = p->all = take(p->bytes), **to[20] = { &p->x, &p->y, &p->w, &p->a, &p->fall, &p->floor, &p->j, &p->u, &p->X, &p->Y, &p->c, &p->s, &p->c64, &p->s64, &p->Turn, &p->J, &p->U, &p->Fall, &p->Rise, &p->Floor }; blank(f, p->bytes); for (int k = 0; k < 20; k++) { *to[k] = f; f += m; }
  p->gl = (float *)f; p->gr = p->gl + m; p->Gl = p->gr + m; p->Gr = p->Gl + m; p->who = (uint16_t *)(p->Gr + m); p->seat = p->who + m; p->band = (uint8_t *)(p->seat + m);
  for (int k = 0; k < n; k++) { double w = TAU * d[k] / rate, big = mag(d[2 * n + k]) + mag(d[3 * n + k]); p->w[k] = w; p->most = most(p->most, w); p->a[k] = d[n + k]; p->fall[k] = rise(-d[n + k] * 4 / rate); p->gl[k] = d[2 * n + k]; p->gr[k] = d[3 * n + k]; p->floor[k] = big * big; p->band[k] = d[4 * n + k]; }
  if (old) { if (old->live >= 0) asleep(old);
    p->held = old->held; for (int k = 0; k < old->held; k++) p->hold[k] = old->hold[k]; p->quiet = old->quiet; p->on = old->on; for (int b = 0; b < NB; b++) p->E[b] = old->E[b];
    if (old->n == n) for (int k = 0; k < n; k++) { p->x[k] = old->x[k]; p->y[k] = old->y[k]; p->j[k] = old->j[k]; p->u[k] = old->u[k]; }
    else {                                                           /* resized: spread what is still ringing over the new set of sines */
      double many[NB] = { 0 }; for (int k = 0; k < n; k++) many[p->band[k]]++;
      for (int k = 0; k < n; k++) { int b = p->band[k]; double e = root(old->E[b] / many[b]), h = TAU * rnd(); p->x[k] = e * m_cos(h); p->y[k] = e * m_sin(h); p->u[k] = 1; }
    }
    if (keep & 2) {                                                  /* a hi-hat opened or closed. The same swing is heard more or less well in its new state, but what is ringing cannot jump: only how fast it dies changes */
      double q[NB]; for (int b = 0; b < NB; b++) { q[b] = p->W[b] > 1e-9 ? least(8, old->W[b] / p->W[b]) : 0; p->E[b] *= q[b] * q[b]; } for (int k = 0; k < n; k++) { p->x[k] *= q[p->band[k]]; p->y[k] *= q[p->band[k]]; }
    }
  }
  if ((keep & 1) && old) { p->buf = old->buf; old->buf = 0; p->jump = old->jump; for (int c = 0; c < COMBS; c++) { p->at[c] = old->at[c]; p->lp[c] = old->lp[c]; } for (int b = 0; b < NB; b++) { p->P[b] = old->P[b]; p->G1[b] = old->G1[b]; } for (int a = 0; a < 4; a++) for (int b = 0; b < 8; b++) for (int c = 0; c < 4; c++) p->z[a][b][c] = old->z[a][b][c]; }
  else { p->buf = take(p->tot * 4); blank(p->buf, p->tot * 4); if (old) { for (int b = 0; b < NB; b++) p->P[b] = 1; fill(p, 0, 1); } }
  freePlate(old); s->plate = p;
}
static void strikeWash(Plate *p, double keep, const double *E) {
  double old = 0, now = 0, pp = 0; for (int b = FROM; b < NB; b++) { double w = p->W[b] * p->W[b]; old += p->E[b] * keep * keep * w; now += E[b] * w; pp += p->P[b] * p->E[b] * w; p->E[b] = p->E[b] * keep * keep + E[b]; }
  double rho = now / (old + now + 1e-30), avg = pp / (old / (keep * keep) + 1e-30);
  /* The rumble below the bands goes round the combs too, and fades more slowly than they do: P[0] says how much there is. It is never heard, but every soft stroke on a ringing cymbal would turn it up, for ever.
     So no more of the old swing is kept than leaves the rumble a hundred times as strong as the rest, and fresh noise takes the place of what goes. */
  if (p->P[0] * (1 - rho) > 100 * avg) rho = 1 - 100 * avg / p->P[0];
  if (!(avg > 1e-25) || rho > .9999) { for (int b = 0; b < NB; b++) { p->P[b] = 1; p->G1[b] = 0; } fill(p, 0, 1); blank(p->z, sizeof p->z); }
  else { fill(p, root((1 - rho) / avg), root(rho)); for (int b = 0; b < NB; b++) p->P[b] = p->P[b] / avg * (1 - rho) + rho; for (int b = FROM; b < NB; b++) p->G1[b] *= root(avg); }
  p->jump = 1;
}
OUT(strike) void strike(int i, int n, int id, double gate, double keep, double lev) {      /* box: E, then how far each sine is to swing */
  Plate *p = piece[i].plate; if (!p) return; const double *E = box, *amp = box + NB; if (p->live >= 0) asleep(p);
  if (n == p->n) for (int k = 0; k < n; k += 2) { double h0 = TAU * rnd(), h1 = k + 1 < n ? TAU * rnd() : 0; v4 c, s, a = TWO(amp[k], k + 1 < n ? amp[k + 1] : 0), q = ALL2(keep); turn2(TWO(h0, h1), &c, &s); SAVE(p->x + k, ADD2(MUL2(LOAD(p->x + k), q), MUL2(a, c))); SAVE(p->y + k, ADD2(MUL2(LOAD(p->y + k), q), MUL2(a, s))); }
  /* A new level is slid to only while what still rings is louder than the stroke. Otherwise the stroke would start at the old one. */
  double rung = 0, fresh = 0; for (int b = 0; b < NB; b++) { const double w = p->W[b] * p->W[b]; rung += p->E[b] * w; fresh += E[b] * w; } p->levelTo = lev; if (!p->on || rung * p->level * p->level <= fresh * lev * lev) p->level = lev; p->quiet = 0; if (p->held == 8) { for (int k = 1; k < 8; k++) p->hold[k - 1] = p->hold[k]; p->held = 7; } p->hold[p->held++] = (Held){ id, gate > 0 ? gate : 1e300 };
  strikeWash(p, keep, E); for (int b = 0; b < FROM; b++) p->E[b] = 0; for (int k = 0; k < p->n; k++) p->E[p->band[k]] += p->x[k] * p->x[k] + p->y[k] * p->y[k]; p->on = 1;
}
OUT(damp) void damp(int i, double q) { Plate *p = piece[i].plate; if (p) p->quiet = q; }
OUT(tune) void tune(int i, double main) { for (int k = 0; k < nv; k++) if (voices[k]->drum == piece + i) voices[k]->tuneTo = main / voices[k]->main; Plate *p = piece[i].plate; if (p) p->tuneTo = main / p->main; }

/* Sixteen echoes fed back into themselves. No echo is shorter than a few dozen samples, so each can be worked through on its own for that long before what it wrote comes round again. */
static void echoes(Plate *p, double amp) {
  static const uint8_t minus[COMBS] = { 0, 0, 0, 1, 0, 0, 1, 0, 1, 0, 0, 0, 0, 1, 1, 0 }; float noise[STEP]; int shortest = STEP; const float pole = p->pole, one = 1 - p->pole, p2 = pole * pole;
  for (int k = 0; k < STEP; k++) noise[k] = amp ? amp * (rnd() - .5) : 0; for (int i = 0; i < COMBS; i++) if (p->len[i] < shortest) shortest = p->len[i] & ~3;
  const v4 none = ALL(0), VP = ALL(pole), VP2 = ALL(p2), run = wasm_f32x4_make(pole, p2, pole * p2, p2 * p2);
  for (int from = 0, n; from < STEP; from += n) {
    n = STEP - from < shortest ? STEP - from : shortest; float half[2][STEP]; blank(half, sizeof half); blank(combL + from, n * 4); blank(combR + from, n * 4);
    for (int i = 0; i < COMBS; i++) {
      float *B = p->buf + p->start[i], *y = rows[i], *H = half[i >> 3], in[STEP]; int at = p->at[i], first = p->len[i] - at; const float *v = B + at;
      if (first < n) { for (int k = 0; k < first; k++) in[k] = B[at + k]; for (int k = first; k < n; k++) in[k] = B[k - first]; v = in; }
      /* Left and right are the sum and the difference of two halves: the echoes that go the same way into both, and those that go opposite ways. So each is added up only once. */
      float *half2 = (minus[i] ? combR : combL) + from; v4 last = ALL(p->lp[i] * p->g[i]); const v4 g = ALL(p->g[i] * one); const int down = !(i & 1);
      for (int k = 0; k < n; k += 4) {
        v4 x = LOAD(v + k); SAVE(half2 + k, down ? SUB(LOAD(half2 + k), x) : ADD(LOAD(half2 + k), x));
        /* A smoothing filter, four samples in one go: each is part of the new sample and part of the one before. */
        x = MUL(x, g); x = ADD(x, MUL(VP, wasm_i32x4_shuffle(none, x, 0, 4, 5, 6))); x = ADD(x, MUL(VP2, wasm_i32x4_shuffle(none, x, 0, 1, 4, 5))); x = ADD(x, MUL(run, last)); last = wasm_i32x4_shuffle(x, x, 3, 3, 3, 3);
        SAVE(y + k, x); SAVE(H + k, ADD(LOAD(H + k), x));
      }
      p->lp[i] = wasm_f32x4_extract_lane(last, 0) / p->g[i];
    }
    float take[4][STEP]; for (int k = 0; k < n; k += 4) for (int h = 0; h < 2; h++) { const v4 a = MUL(LOAD(half[h] + k), ALL(2.f / (COMBS / 2))), b = LOAD(noise + from + k); SAVE(take[2 * h] + k, ADD(a, b)); SAVE(take[2 * h + 1] + k, SUB(a, b)); }
    for (int i = 0; i < COMBS; i++) {
      float *B = p->buf + p->start[i], *y = rows[i]; const float *T = take[(i >> 3) * 2 + !!(i & 2)]; int at = p->at[i], first = p->len[i] - at;
      for (int k = 0; k < n; k += 4) SAVE(y + k, SUB(LOAD(y + k), LOAD(T + k)));
      if (first >= n) __builtin_memcpy(B + at, y, n * 4); else { for (int k = 0; k < first; k++) B[at + k] = y[k]; for (int k = first; k < n; k++) B[k - first] = y[k]; }
      at += n; p->at[i] = at >= p->len[i] ? at - p->len[i] : at;
    }
  }
  const v4 q = ALL(.25f); for (int k = 0; k < STEP; k += 4) { const v4 a = LOAD(combL + k), b = LOAD(combR + k); SAVE(combL + k, MUL(ADD(a, b), q)); SAVE(combR + k, MUL(SUB(a, b), q)); }      /* one over the root of 16 */
}
/* Four band-pass filters side by side, each of four sections, for left and right at once. Each sum in a filter has to wait for the one before, so two channels in turn take little longer than one.
   All that the sections multiply by at their front is one product, taken together with how loud each band is. What is carried over is kept with its sign turned round, which saves a sum in each. */
static void bandsOf(Plate *p, int which, const float *g0, const float *dg) {
  float (*c)[3][4] = co[which], (*z)[4] = p->z[which], (*w)[4] = p->z[2 + which]; const v4 all = LOAD(c[0][0]), a3 = LOAD(c[0][1]), a4 = LOAD(c[0][2]), b3 = LOAD(c[1][1]), b4 = LOAD(c[1][2]), c3 = LOAD(c[2][1]), c4 = LOAD(c[2][2]), d3 = LOAD(c[3][1]), d4 = LOAD(c[3][2]), d = MUL(LOAD(dg), all);
  v4 p0 = LOAD(z[0]), p1 = LOAD(z[1]), q0 = LOAD(z[2]), q1 = LOAD(z[3]), r0 = LOAD(z[4]), r1 = LOAD(z[5]), s0 = LOAD(z[6]), s1 = LOAD(z[7]), P0 = LOAD(w[0]), P1 = LOAD(w[1]), Q0 = LOAD(w[2]), Q1 = LOAD(w[3]), R0 = LOAD(w[4]), R1 = LOAD(w[5]), S0 = LOAD(w[6]), S1 = LOAD(w[7]), g = MUL(LOAD(g0), all);
  #define SECTION(x, u, s0, s1, k3, k4) const v4 u = SUB(x, s0); s0 = ADD(s1, MUL(k3, u)); s1 = ADD(x, MUL(k4, u));
  for (int k = 0; k < STEP; k++) {
    const v4 x = wasm_v128_load32_splat(combL + k), X = wasm_v128_load32_splat(combR + k); g = ADD(g, d);
    SECTION(x, e, p0, p1, a3, a4) SECTION(X, E, P0, P1, a3, a4) SECTION(e, f, q0, q1, b3, b4) SECTION(E, F, Q0, Q1, b3, b4) SECTION(f, h, r0, r1, c3, c4) SECTION(F, H, R0, R1, c3, c4) SECTION(h, o, s0, s1, d3, d4) SECTION(H, O, S0, S1, d3, d4)
    /* The four bands added together: pairs first, then the two halves. */
    const v4 l = MUL(o, g), r = MUL(O, g), t = ADD(left2(l, r), right2(l, r)), v = ADD(t, wasm_i32x4_shuffle(t, t, 1, 0, 3, 2)); busL[k] += wasm_f32x4_extract_lane(v, 0); busR[k] += wasm_f32x4_extract_lane(v, 2);
  }
  SAVE(z[0], p0); SAVE(z[1], p1); SAVE(z[2], q0); SAVE(z[3], q1); SAVE(z[4], r0); SAVE(z[5], r1); SAVE(z[6], s0); SAVE(z[7], s1); SAVE(w[0], P0); SAVE(w[1], P1); SAVE(w[2], Q0); SAVE(w[3], Q1); SAVE(w[4], R0); SAVE(w[5], R1); SAVE(w[6], S0); SAVE(w[7], S1);
}
static void stepWash(Plate *p, const double *flow) {
  double mix = 0, tot = 1e-30, pa = 0, G[NB]; for (int b = FROM; b < NB; b++) { double w = p->E[b] * p->W[b] * p->W[b]; tot += w; mix += w * least(1, flow[b] * .5); pa += p->P[b] * w; } pa /= tot; if (tot < 1e-13) return;
  double fresh = least(.5, mix / tot) * pa, amp = root(fresh * p->tot / (COMBS * STEP)) * 3.4641; float g0[2][4] = { 0 }, dg[2][4] = { 0 };      /* strong flow keeps stirring the patterns */
  for (int b = 0; b < NB; b++) p->P[b] = p->P[b] * p->loss[b] + fresh;
  for (int b = FROM; b < NB; b++) {
    /* What is lower fades more slowly, and a little of it gets through every filter. When a band has faded so far that this is most of what is in it, turning it up as if it held nothing but its own would make the cymbal swell up again. */
    double all = 0; for (int k = 0; k < NB; k++) all += p->P[k] * leak[b - FROM][k];
    G[b] = p->W[b] * p->level * root(p->E[b] / (most(most(p->P[b], pa * 1e-5) * p->K[b], all * .5) + 1e-30)); if (p->jump) p->G1[b] = G[b]; int j = b - FROM; g0[j >> 2][j & 3] = p->G1[b]; dg[j >> 2][j & 3] = (G[b] - p->G1[b]) / STEP; p->G1[b] = G[b];
  }
  p->jump = 0;
  echoes(p, amp); for (int h = 0; h < 2; h++) bandsOf(p, h, g0[h], dg[h]);
}
/* Most of a cymbal's sines are soon too weak to hear, and only a few ring on. Those still ringing are kept side by side in arrays of their own, in capitals, sorted by band,
   so that all the sums can run straight through them, and what a band's sines have in common is worked out once for the band.
   X and Y there are where a sine stood 16 samples before the block, which is where its points begin. asleep() puts everything back, as it is for a hit or a change of cymbal. */
static void asleep(Plate *p) {
  for (int k = 0; k < p->live; k++) { const int i = p->who[k]; double c = p->c[k], s = p->s[k], t; for (int h = 0; h < 2; h++) { t = c * s; c = c * c - s * s; s = t + t; } p->x[i] = p->X[k] * c - p->Y[k] * s; p->y[i] = p->X[k] * s + p->Y[k] * c; p->j[i] = p->J[k]; p->u[i] = p->U[k]; } p->live = -1;
}
static void upTo8(Plate *p) { for (int k = p->live; k & 7; k++) { p->X[k] = p->Y[k] = p->Gl[k] = p->Gr[k] = p->Turn[k] = p->J[k] = p->U[k] = 0; p->Fall[k] = p->Rise[k] = p->c[k] = p->c64[k] = 1; p->s[k] = p->s64[k] = 0; p->Floor[k] = 1e300 * 1e300; } }      /* empty ones, to make them up to eights */
static inline int rings(Plate *p, int i) { if ((p->x[i] * p->x[i] + p->y[i] * p->y[i]) * p->floor[i] >= 2e-11) return 1; p->x[i] = p->y[i] = 0; return 0; }
static void awake(Plate *p) {
  int at = 0; const int n = p->n; for (int i = 0; i < n; i++) p->seat[i] = rings(p, i);
  for (int b = 0; b < NB; b++) { p->from[b] = at; for (int i = 0; i < n; i++) if (p->band[i] == b && p->seat[i]) { p->X[at] = p->x[i]; p->Y[at] = p->y[i]; p->c[at] = 1; p->s[at] = 0; p->Turn[at] = p->w[i]; p->J[at] = p->j[i]; p->U[at] = p->u[i]; p->Fall[at] = p->fall[i]; p->Rise[at] = 1 / p->fall[i]; p->Floor[at] = p->floor[i]; p->Gl[at] = p->gl[i]; p->Gr[at] = p->gr[i]; p->who[at++] = i; } }
  p->from[NB] = p->live = at; for (int k = 0; k < at; k++) p->seat[p->who[k]] = k + 1; upTo8(p);
}
/* Those that fell silent in the last block give up their place, and the rest move up. */
static void moveUp(Plate *p, const double *e) {
  int at = 0; for (int b = 0; b < NB; b++) { const int from = p->from[b], to = p->from[b + 1]; p->from[b] = at; for (int k = from; k < to; k++) {
    const int i = p->who[k]; if (e[k] * p->Floor[k] < 2e-11) { p->x[i] = p->y[i] = 0; p->j[i] = p->J[k]; p->u[i] = p->U[k]; p->seat[i] = 0; continue; }
    if (at < k) { double *all[12] = { p->X, p->Y, p->c, p->s, p->c64, p->s64, p->Turn, p->J, p->U, p->Fall, p->Rise, p->Floor }; for (int h = 0; h < 12; h++) all[h][at] = all[h][k]; p->Gl[at] = p->Gl[k]; p->Gr[at] = p->Gr[k]; p->who[at] = i; } p->seat[i] = ++at;
  } } p->from[NB] = p->live = at; upTo8(p);
}
/* The same for a cymbal tuned so high, for the moment its size is being changed, that some of its sines turn too far to be done at every fourth sample. */
static void fastPlate(Plate *p, const double *grow, const double *jolt, double extra, double l0, double bend) {
  int two = 0, at[2]; for (int k = 0; k <= p->n; k++) {
    if (k < p->n) { if (!rings(p, k)) continue; if (jolt) { p->j[k] = (rnd() - .5) * jolt[p->band[k]] / STEP; p->u[k] = rnd() * 2; } if (p->w[k] * (1 + bend) > 2.9) continue; at[two++] = k; } else if (two) at[two++] = p->n; if (two < 2) continue; two = 0;
    double d[2], full[2], x[2], y[2]; float l[2], r[2]; for (int h = 0; h < 2; h++) { const int i = at[h]; double g = grow[p->band[i]]; if (g > 0) g *= p->u[i]; d[h] = rise((g - (p->a[i] + extra) * dt) / STEP); full[h] = p->w[i] * (1 + bend) + p->j[i]; x[h] = p->x[i]; y[h] = p->y[i]; l[h] = p->gl[i] * l0; r[h] = p->gr[i] * l0; }
    v4 c, s, xx = LOAD(x), yy = LOAD(y); turn2(LOAD(full), &c, &s); steady(spread(&xx, &yy, MUL2(c, LOAD(d)), MUL2(s, LOAD(d))), l, r, busL, busR); SAVE(x, xx); SAVE(y, yy);
    for (int h = 0; h < 2; h++) if (at[h] < p->n) { const int i = at[h]; p->x[i] = x[h]; p->y[i] = y[h]; p->E[p->band[i]] += x[h] * x[h] + y[h] * y[h]; }
  }
}
static void stepPlate(Plate *p) {
  double *E = p->E, flow[NB], grow[NB] = { 0 }, jolt[NB], tot = 0, climb = 0; for (int b = 0; b < NB; b++) tot += E[b];
  if (tot < 1e-11) { p->on = 0; if (p->live >= 0) asleep(p); for (int k = 0; k < p->n; k++) p->x[k] = p->y[k] = 0; for (int b = 0; b < NB; b++) E[b] = 0; return; }
  /* Each band hands energy to those above it, faster the harder the metal is moving. This is what makes a crash bloom. */
  double push = p->k * m_pow(tot, p->p);
  double rest[NB]; for (int b = 0; b < NB; b += 2) SAVE(rest + b, rise2(wasm_f64x2_pmax(MUL2(LOAD(p->up + b), ALL2(-push * dt)), ALL2(-.5))));
  for (int b = 0; b < NB; b++) { double out = b < NB - 1 ? E[b] * (1 - rest[b]) : 0, into = least((1 - p->skip) * climb, E[b] * .5); grow[b] += into - out; climb = p->skip * climb + out; flow[b] = (out + into) / (E[b] + 1e-20); }
  if (p->rattle > 0) for (int b = 0; b < 6; b++) { double q = least(E[b] * p->rattle * dt / (1 + tot * 40), E[b + 7] * .5 + 1e-13); grow[b] -= q; grow[b + 7] += q; }
  for (int b = 0; b < NB; b++) grow[b] = E[b] > 1e-16 ? least(.5 * grow[b] / E[b], 1) : 0;      /* a band that has all but died cannot come back in one step */
  double extra = p->quiet; if (!p->held && p->release < 19.5) extra += 6.91 / p->release; int h = 0; for (int k = 0; k < p->held; k++) { p->hold[k].left -= dt; if (p->hold[k].left > 0) p->hold[h++] = p->hold[k]; } p->held = h;
  p->tune += (p->tuneTo - p->tune) * .08; double bend = p->tune - 1, l0 = p->level; p->level += (p->levelTo - p->level) * .2;
  const int fresh = p->tick++ % 6 == 0, n = p->n; if (fresh) for (int b = 0; b < NB; b++) jolt[b] = root(least(1, flow[b] * 5)); static double left[1024], e[1024], more[1024]; static float fy[1024], fd[1024], fk[1024], fr[1024];
  if (n > 1000 || p->most * (1 + bend) + .5 / STEP > SLOW) {
    if (p->live >= 0) asleep(p); for (int b = FROM; b < NB; b++) E[b] *= rise(-2 * (p->A[b] + extra) * dt + 2 * grow[b]); stepWash(p, flow); for (int b = 0; b < FROM; b++) E[b] = 0; fastPlate(p, grow, fresh ? jolt : 0, extra, l0, bend); return;
  }
  const int woke = p->live < 0; if (woke) awake(p); const int m = p->live;
  /* Strong flow jostles each sine's pitch and share a little, so a hard crash turns to a roar and a soft one stays clear. How far each turns only changes when that happens, so it is kept from one block to the next. */
  if (fresh) for (int i = 0; i < n; i++) { const int k = p->seat[i] - 1; if (k >= 0) { p->J[k] = (rnd() - .5) * jolt[p->band[i]] / STEP; p->U[k] = rnd() * 2; } }
  if (fresh || woke || mag(bend - p->bent) > 1e-13) {
    p->bent = bend; const v4 B = ALL2(bend); for (int k = 0; k < m; k += 2) {
      /* On to the start of the block at the old pitch, and 16 samples back again at the new one. */
      v4 c = LOAD(p->c + k), s = LOAD(p->s + k), x = LOAD(p->X + k), y = LOAD(p->Y + k); SQUARE(c, s) SQUARE(c, s) TURN(x, y, c, s)
      const v4 w = LOAD(p->Turn + k), v = ADD2(MUL2(w, B), LOAD(p->J + k)); turnSmall(MUL2(ADD2(w, ADD2(v, wasm_v128_and(MUL2(MUL2(v, MUL2(v, v)), ALL2(1. / 6)), wasm_f64x2_le(wasm_f64x2_abs(v), ALL2(.02))))), ALL2(4)), &c, &s); SAVE(p->c + k, c); SAVE(p->s + k, s);
      SQUARE(c, s) SQUARE(c, s) SAVE(p->X + k, ADD2(MUL2(x, c), MUL2(y, s))); SAVE(p->Y + k, SUB2(MUL2(y, c), MUL2(x, s))); SQUARE(c, s) SQUARE(c, s) SAVE(p->c64 + k, c); SAVE(p->s64 + k, s);
    }
  }
  for (int b = FROM - 1; b < NB; b += 2) SAVE(rest + b, rise2(ADD2(MUL2(ADD2(LOAD(p->A + b), ALL2(extra)), ALL2(-2 * dt)), MUL2(LOAD(grow + b), ALL2(2))))); for (int b = FROM; b < NB; b++) E[b] *= rest[b]; stepWash(p, flow);
  /* left: what is left of each after four samples. more: how much more there was four samples ago. Where a band gives energy away all its sines do so alike. Where it takes some in, each gets a share of its own. */
  const v4 one = ALL2(1), L0 = ALL((float)l0); const double D = rise(-extra * 4 / rate), I = 1 / D;
  for (int b = 0; b < NB; b++) {
    const double g = grow[b] * 4 / STEP; const int to = p->from[b + 1]; int k = p->from[b]; if (k >= to) continue;
    if (g <= 0) { const double q = rise(g); const v4 d = ALL2(D * q), i = ALL2(I / q); for (; k < to; k += 2) { SAVE(left + k, MUL2(LOAD(p->Fall + k), d)); SAVE(more + k, MUL2(LOAD(p->Rise + k), i)); } }
    else { const v4 G = ALL2(g), d = ALL2(D), i = ALL2(I); for (; k < to; k += 2) { const v4 z = MUL2(LOAD(p->U + k), G), q = MUL2(z, z), even = ADD2(one, MUL2(q, ADD2(ALL2(.5), MUL2(q, ALL2(1. / 24))))), odd = MUL2(z, ADD2(one, MUL2(q, ALL2(1. / 6)))); SAVE(left + k, MUL2(MUL2(ADD2(even, odd), d), LOAD(p->Fall + k))); SAVE(more + k, MUL2(MUL2(SUB2(even, odd), i), LOAD(p->Rise + k))); } }
  }
  for (int k = m; k & 7; k++) left[k] = more[k] = 1; v4 gone = ALL(0); clearThin(2);
  for (int k = 0; k < m; k += 8) {
    v4 Y[4], S[4], K[4], R[4];
    for (int h = 0; h < 4; h++) {
      const int a = k + 2 * h; const v4 d = LOAD(left + a), i1 = LOAD(more + a), d2 = MUL2(d, d), d4 = MUL2(d2, d2), d8 = MUL2(d4, d4), i2 = MUL2(i1, i1), i4 = MUL2(i2, i2), c = LOAD(p->c + a); v4 x = LOAD(p->X + a), y = LOAD(p->Y + a);
      Y[h] = MUL2(y, i4); S[h] = SUB2(Y[h], MUL2(SUB2(MUL2(y, c), MUL2(x, LOAD(p->s + a))), MUL2(i4, i1))); R[h] = d2; const v4 q = MUL2(d, c); K[h] = SUB2(SUB2(ADD2(q, q), one), d2);
      const v4 C = LOAD(p->c64 + a), T = LOAD(p->s64 + a), D16 = MUL2(d8, d8); TURN(x, y, C, T) x = MUL2(x, D16); y = MUL2(y, D16); SAVE(p->X + a, x); SAVE(p->Y + a, y); x = ADD2(MUL2(x, x), MUL2(y, y)); SAVE(e + a, x); gone = wasm_v128_or(gone, wasm_f64x2_lt(MUL2(x, LOAD(p->Floor + a)), ALL2(2e-11)));
    }
    for (int h = 0; h < 2; h++) { const int a = k + 4 * h; SAVE(fy + a, FLOATS(Y[2 * h], Y[2 * h + 1])); SAVE(fd + a, FLOATS(S[2 * h], S[2 * h + 1])); SAVE(fk + a, FLOATS(K[2 * h], K[2 * h + 1])); SAVE(fr + a, FLOATS(R[2 * h], R[2 * h + 1])); }
  }
  /* Every point has to wait for the one before, so sixteen sines go side by side while there are that many: the waiting for one four is filled with the work of the others. */
  #define FOURTH(n) v4 y##n = LOAD(fy + k + 4 * n), d##n = LOAD(fd + k + 4 * n); const v4 k##n = LOAD(fk + k + 4 * n), r##n = LOAD(fr + k + 4 * n), l##n##_ = MUL(LOAD(p->Gl + k + 4 * n), L0), q##n = MUL(LOAD(p->Gr + k + 4 * n), L0);
  #define MOVE(n) d##n = ADD(MUL(d##n, r##n), MUL(y##n, k##n)); y##n = ADD(y##n, d##n);
  int k = 0; for (; k + 8 < m; k += 16) { FOURTH(0) FOURTH(1) FOURTH(2) FOURTH(3) for (int q = 0; q < POINTS; q++) {
    thin4[0][q] = ADD(thin4[0][q], ADD(ADD(MUL(y0, l0_), MUL(y1, l1_)), ADD(MUL(y2, l2_), MUL(y3, l3_)))); thin4[1][q] = ADD(thin4[1][q], ADD(ADD(MUL(y0, q0), MUL(y1, q1)), ADD(MUL(y2, q2), MUL(y3, q3)))); MOVE(0) MOVE(1) MOVE(2) MOVE(3)
  } }
  if (k < m) { FOURTH(0) FOURTH(1) for (int q = 0; q < POINTS; q++) { thin4[0][q] = ADD(thin4[0][q], ADD(MUL(y0, l0_), MUL(y1, l1_))); thin4[1][q] = ADD(thin4[1][q], ADD(MUL(y0, q0), MUL(y1, q1))); MOVE(0) MOVE(1) } }
  for (int b = 0; b < FROM; b++) { double q = 0; for (int k = p->from[b]; k < p->from[b + 1]; k++) q += e[k]; E[b] = q; }
  if (wasm_v128_any_true(gone)) moveUp(p, e);      /* far below hearing: done with */
}

/* ---------- Letting go ---------- */
OUT(release) void release(int id, int all) {
  for (int i = 0; i < nv; i++) if ((all || voices[i]->id == id) && voices[i]->off < 0) voices[i]->off = voices[i]->t;
  for (int i = 0; i < pieces; i++) { Plate *p = piece[order[i]].plate; if (!p) continue; int h = 0; for (int k = 0; k < p->held; k++) if (!all && p->hold[k].id != id) p->hold[h++] = p->hold[k]; p->held = h; }
}
OUT(silence) void silence(void) {
  for (int i = 0; i < nv; i++) { Voice *v = voices[i]; v->release = .03; v->off = v->off < 0 ? v->t : most(v->off, v->t - .001); v->choke *= .02; } for (int i = 0; i < nt; i++) taps[i]->fade = 200;
  for (int i = 0; i < pieces; i++) { Piece *s = piece + order[i]; if (s->gone) continue; if (s->plate) s->plate->quiet = 40; if (s->hum) hush(order[i]); }
}

/* ---------- Microphones ---------- */
static int silent(const Piece *s) {
  for (int i = 0; i < nt; i++) if (taps[i]->seat == s) return 0; for (int i = 0; i < nv; i++) if (voices[i]->seat == s) return 0; return !(s->plate && s->plate->on) && !(s->hum && s->hum->on) && s->idle >= LONG;
}
static int goal(const Piece *s) { return s->way && openOnes >> (s->way - 1) & 1 ? s->way : 0; }
/* What makes no sound has nothing to slide: its next hit is on the right output from the start. */
static void settle(void) { for (int i = 0; i < PIECES; i++) { Piece *s = piece + i; if (s->used && silent(s)) { s->goes = goal(s); s->slide = 0; } } if (!lately) roomWas = roomNow = openOnes >> OWN & 1; }
OUT(way) void set_way(int i, int o) { piece[i].way = o; settle(); }
OUT(open) void set_open(int which) { openOnes = which; settle(); }
/* The six sums a piece is added to: its close mic, left and right, then the far mics. The room's two are the same for all. */
static void towards(int way, float **to) {
  if (!way) { to[0] = sumL; to[1] = sumR; to[2] = far[0]; to[3] = far[1]; to[4] = far[4]; to[5] = far[5]; return; }
  float (*p)[STEP] = part[way - 1]; if (!(filling >> (way - 1) & 1)) { filling |= 1 << (way - 1); blank(p, sizeof part[0]); } for (int i = 0; i < 6; i++) to[i] = p[i];
}
static void readPaths(Piece *s, const Path *P, int n, int pos, double g0, double slope) {
  for (int i = 0; i < n; i++) {
    const Path *p = P + i; float *M = ear[p->mic]; const float *B = (p->from ? s->b : s->a) + ((pos - p->late) & WRAP);
    if (!slope) { v4 g = ALL((float)(p->g * g0)); if (i + 1 < n && P[i + 1].mic == p->mic) { const Path *q = P + ++i; const float *D = (q->from ? s->b : s->a) + ((pos - q->late) & WRAP); v4 h = ALL((float)(q->g * g0)); for (int k = 0; k < STEP; k += 4) SAVE(M + k, ADD(LOAD(M + k), ADD(MUL(LOAD(B + k), g), MUL(LOAD(D + k), h)))); } else for (int k = 0; k < STEP; k += 4) SAVE(M + k, ADD(LOAD(M + k), MUL(LOAD(B + k), g))); }
    else { double d = p->g * slope / STEP; v4 g = ADD(ALL((float)(p->g * g0)), MUL(LOAD(RAMP), ALL((float)d))), e = ALL((float)(d * 4)); for (int k = 0; k < STEP; k += 4) { SAVE(M + k, ADD(LOAD(M + k), MUL(LOAD(B + k), g))); g = ADD(g, e); } }
  }
}
static void gather(Piece *s, float *toL, float *toR) {
  int d = s->drum, pos = s->at; const v4 half = ALL((float)(.5 * s->air)); for (int k = 0; k < STEP; k += 4) { v4 l = LOAD(quickL + k), r = LOAD(quickR + k); SAVE(busL + k, ADD(LOAD(busL + k), l)); SAVE(busR + k, ADD(LOAD(busR + k), r)); if (d) { v4 q = MUL(ADD(l, r), half); SAVE(above + k, ADD(LOAD(above + k), q)); SAVE(around + k, ADD(LOAD(around + k), q)); } }
  if (!d && s->blend > 0) { const v4 own = ALL((float)root(1 - s->blend * s->blend)), other = ALL((float)s->blend); for (int k = 0; k < STEP; k += 4) { v4 l = LOAD(busL + k), r = LOAD(busR + k); SAVE(busL + k, ADD(MUL(l, own), MUL(r, other))); SAVE(busR + k, ADD(MUL(r, own), MUL(l, other))); } }
  const float *A = d ? above : busL, *B = d ? around : busR; float *a = s->a + pos, *b = s->b + pos; v4 l = ALL((float)(s->left * s->near)), r = ALL((float)(s->right * s->near)), c = ALL((float)s->carry), loud = ALL(0);
  for (int k = 0; k < STEP; k += 4) {
    SAVE(toL + k, ADD(LOAD(toL + k), MUL(LOAD(busL + k), l))); SAVE(toR + k, ADD(LOAD(toR + k), MUL(LOAD(busR + k), r))); v4 x = MUL(LOAD(A + k), c), y = MUL(LOAD(B + k), c); SAVE(a + k, x); SAVE(b + k, y); loud = ADD(loud, ADD(MUL(x, x), MUL(y, y)));
    SAVE(wash + k, ADD(LOAD(wash + k), d ? y : MUL(ADD(x, y), ALL(.7071f))));
  }
  if (!pos) { __builtin_memcpy(s->a + LONG, s->a, STEP * 4); __builtin_memcpy(s->b + LONG, s->b, STEP * 4); }      /* the start again after the end, so that reading never has to stop and go back */
  float q[4]; SAVE(q, loud); s->idle = (double)q[0] + q[1] + q[2] + q[3] > 1e-13 ? 0 : s->idle + STEP; s->at = (pos + STEP) & WRAP; if (!s->np) return;
  if (s->no) { readPaths(s, s->O, s->no, pos, 1 - s->turn, -1. / 8); readPaths(s, s->P, s->np, pos, s->turn, 1. / 8); s->turn += 1. / 8; if (s->turn > .999) { s->no = 0; if (s->nn) { __builtin_memcpy(s->O, s->P, sizeof s->P); __builtin_memcpy(s->P, s->N, sizeof s->N); s->no = s->np; s->np = s->nn; s->nn = 0; s->turn = 0; } } } else readPaths(s, s->P, s->np, pos, 1, 0);
}
static void hear(Piece *s) {
  float *to[6]; const int next = goal(s); if (!(s->slide > 0) && next != s->goes) { s->went = s->goes; s->goes = next; s->slide = 1; } const int moves = s->slide > 0;
  if (moves) { blank(sliding, sizeof sliding); for (int i = 0; i < 6; i++) to[i] = sliding[i]; } else towards(s->goes, to);
  ear[0] = to[2]; ear[1] = to[3]; ear[2] = far[2]; ear[3] = far[3]; ear[4] = to[4]; ear[5] = to[5]; gather(s, to[0], to[1]); if (!moves) return;
  float *a[6], *b[6]; towards(s->went, a); towards(s->goes, b); const v4 e = ALL(-.125f * 4 / STEP);
  for (int i = 0; i < 6; i++) { v4 g = ADD(ALL((float)s->slide), MUL(LOAD(RAMP), ALL(-.125f / STEP))); for (int k = 0; k < STEP; k += 4) { const v4 x = LOAD(sliding[i] + k), y = MUL(x, g); SAVE(a[i] + k, ADD(LOAD(a[i] + k), y)); SAVE(b[i] + k, ADD(LOAD(b[i] + k), SUB(x, y))); g = ADD(g, e); } } s->slide -= .125;
}
/* Overheads miss most of the deepest bass: they are aimed mics hung well above the drums, and get a low cut besides. */
static void lowCut(float *l, float *r, double *z) {
  v4 a = LOAD(z), b = LOAD(z + 2), t = ALL2(thin); for (int k = 0; k < STEP; k++) { v4 x = TWO(l[k], r[k]); a = ADD2(a, MUL2(SUB2(x, a), t)); v4 y = SUB2(x, a); b = ADD2(b, MUL2(SUB2(y, b), t)); y = SUB2(y, b); l[k] = (float)wasm_f64x2_extract_lane(y, 0); r[k] = (float)wasm_f64x2_extract_lane(y, 1); }
  SAVE(z, a); SAVE(z + 2, b); for (int i = 0; i < 4; i++) if (mag(z[i]) < 1e-15) z[i] = 0;
}

/* One drum or cymbal: everything ringing on it, then its microphones. */
static int play(Piece *s) {
  int any = 0, skin = 0, many = 0; Plate *p = s->plate; Hum *h = s->hum; if (silent(s)) { if (p) s->drum = 0; s->goes = goal(s); s->slide = 0; return 0; }
  blank(busL, sizeof busL); blank(busR, sizeof busR); blank(quickL, sizeof quickL); blank(quickR, sizeof quickR); if (p && p->on) { stepPlate(p); any = 1; }
  for (int i = 0; i < nt; i++) if (taps[i]->seat == s) { stepTap(taps[i]); any = 1; }
  #define SKIN if (!skin) { skin = 1; blank(above, sizeof above); blank(around, sizeof around); }
  for (int i = 0; i < nv; i++) if (voices[i]->seat == s) many += voices[i]->n[0] + voices[i]->n[1] + voices[i]->n[2]; if (h && h->on) many += h->n; sparse = many >= ENOUGH;
  for (int i = 0; i < nv; i++) if (voices[i]->seat == s) { SKIN; stepHit(voices[i]); any = 1; }
  if (h && h->on) { if (ring > 0 || ringWas > 0) { SKIN; stepHum(h); any = 1; } else quietHum(h); }
  if (skin) s->drum = 1; else if (p) s->drum = 0; else if (s->drum) { blank(above, sizeof above); blank(around, sizeof around); }
  if (thinnedQ) {                                                    /* the quick ones join the rest, as they do in hear() */
    const int d = s->drum; const v4 half = ALL((float)(.5 * s->air)); clearThin(d ? 4 : 2); for (int p = 0; p < POINTS; p++) { v4 l = thinQ[0][p], r = thinQ[1][p]; thin4[0][p] = ADD(thin4[0][p], l); thin4[1][p] = ADD(thin4[1][p], r); if (d) { v4 q = MUL(ADD(l, r), half); thin4[2][p] = ADD(thin4[2][p], q); thin4[3][p] = ADD(thin4[3][p], q); } } thinnedQ = 0;
  }
  if (thinned) { fillIn(thin4[0], busL); fillIn(thin4[1], busR); if (thinned > 2) { fillIn(thin4[2], above); fillIn(thin4[3], around); } thinned = 0; }
  if (s->drum) { s->loud += (s->loudTo - s->loud) * .2; if (mag(s->loudTo - s->loud) < 1e-5) s->loud = s->loudTo; const v4 g = ALL((float)s->loud); for (int k = 0; k < STEP; k += 4) { SAVE(busL + k, MUL(LOAD(busL + k), g)); SAVE(busR + k, MUL(LOAD(busR + k), g)); SAVE(quickL + k, MUL(LOAD(quickL + k), g)); SAVE(quickR + k, MUL(LOAD(quickR + k), g)); SAVE(above + k, MUL(LOAD(above + k), g)); SAVE(around + k, MUL(LOAD(around + k), g)); } }
  if (any || s->idle < LONG) hear(s); return 1;
}
/* The outputs of single pieces: as in mixTo, but nothing is rounded off. Each is one channel in somebody's own mix, and has all the room above it that it needs. */
static void ownOut(const v4 *g, const v4 *d) {
  const v4 lev = ALL((float)level); for (int o = 0; o < OWN; o++) {
    if (!((filling | tailing) >> o & 1)) continue; float (*p)[STEP] = part[o]; if (!(filling >> o & 1)) blank(p, sizeof part[0]);
    for (int i = 2; i < 4; i++) { v4 g1 = g[1], g4 = g[4]; for (int k = 0; k < STEP; k += 4) { SAVE(p[i] + k, ADD(MUL(LOAD(p[i] + k), g1), MUL(LOAD(p[i + 2] + k), g4))); g1 = ADD(g1, d[1]); g4 = ADD(g4, d[4]); } }
    lowCut(p[2], p[3], ownCut[o]); for (int i = 0; i < 2; i++) { v4 g0 = g[0]; for (int k = 0; k < STEP; k += 4) { SAVE(own[o][i] + k, MUL(ADD(MUL(LOAD(p[i] + k), g0), LOAD(p[i + 2] + k)), lev)); g0 = ADD(g0, d[0]); } }
    int rest = 0; for (int i = 0; i < 4; i++) rest |= ownCut[o][i] != 0; tailing = (tailing & ~(1 << o)) | rest << o; sounding |= 1 << o;
  }
}
static inline double soft(double x) { double a = mag(x); return a < .7 ? x : (x < 0 ? -1 : 1) * (.7 + .3 * m_tanh((a - .7) / .3)); }
static void mixTo(float *out, const float *close, const float *over, const float *room, const float *straight, v4 *g, v4 *d) {
  v4 g0 = g[0], g1 = g[1], g2 = g[2], g4 = g[4], lev = ALL((float)level), over7 = ALL(0);
  for (int k = 0; k < STEP; k += 4) { v4 x = MUL(ADD(ADD(MUL(LOAD(close + k), g0), MUL(LOAD(over + k), g1)), ADD(MUL(LOAD(room + k), g2), MUL(LOAD(straight + k), g4))), lev); SAVE(out + k, x); over7 = wasm_v128_or(over7, wasm_f32x4_ge(wasm_f32x4_abs(x), ALL(.7f))); g0 = ADD(g0, d[0]); g1 = ADD(g1, d[1]); g2 = ADD(g2, d[2]); g4 = ADD(g4, d[4]); }
  if (wasm_v128_any_true(over7)) for (int k = 0; k < STEP; k++) out[k] = soft(out[k]);      /* straight through until 0.7, then rounded off */
}

/* ---------- The echo ----------
   What the kit pours into the room comes back convolved with the room's own echo, left and right. Done sample by sample that would be tens of thousands of products for each one,
   so it is done in blocks, as products of spectra. Four things about a room make it cheaper still:
     Nothing comes back at once. The sound has to reach the walls first, so an echo opens with silence, and a block no longer than that silence can be waited for without anything arriving late.
       A bigger room rings for longer but is silent for longer too, so the work stays about the same.
     The treble dies first. Late in the echo only the lower part of the spectrum is left, so only that part is multiplied: what is left out is 96 dB below the whole.
     Left and right are both plain numbers, so one transform brings both back, one as its real half and the other as its imaginary half.
     Every block but the newest is known one block ahead, so the products are spread evenly over the time there is.
   A spectrum is kept as its lower half. The top and bottom frequencies have no imaginary part, so the top one lives where the bottom one's would be. */
#define SIDE 2048                                                    /* the longest block */
typedef struct { int B, parts, built, at, now, next, live; double gain, step; float *in, *acc, *X, **H, *outL, *outR; uint16_t *top; uint8_t *full; uint32_t bytes; float total; } Room;
static float fre[2 * SIDE], fim[2 * SIDE], fr2[2 * SIDE], fi2[2 * SIDE], twr[2 * SIDE], twi[2 * SIDE]; static Room *rooms[2]; static int turns;                     /* twr, twi: one full turn in 2 SIDE steps */
/* A Fourier transform that sorts itself out as it goes, four points at a time (Stockham's). Back the other way is the same with the two halves swapped. a, b: the numbers. c, d: room to work in. The answer is in *a, *b. */
static void swap(float **a, float **b) { float *t = *a; *a = *b; *b = t; }
static ONCE void spectrum(float **a, float **b, float **c, float **d, int n) {
  if (!turns) { turns = 1; for (int i = 0; i < 2 * SIDE; i++) { twr[i] = m_cos(TAU * i / (2 * SIDE)); twi[i] = -m_sin(TAU * i / (2 * SIDE)); } }
  int m = n, s = 1; const int whole = 2 * SIDE / n; for (; m >= 4; m >>= 2, s <<= 2) {
    const int q = m >> 2; const float *xr = *a, *xi = *b; float *yr = *c, *yi = *d; const int k = whole * (n / m);
    #define FOUR(A, B_, C_, D_, wr1, wi1, wr2, wi2, wr3, wi3) \
      v4 ar = LOAD(xr + A), ai = LOAD(xi + A), br = LOAD(xr + B_), bi = LOAD(xi + B_), cr = LOAD(xr + C_), ci = LOAD(xi + C_), dr = LOAD(xr + D_), di = LOAD(xi + D_); \
      v4 pr = ADD(ar, cr), pi = ADD(ai, ci), mr = SUB(ar, cr), mi = SUB(ai, ci), ur = ADD(br, dr), ui = ADD(bi, di), jr = SUB(di, bi), ji = SUB(br, dr); \
      v4 r0 = ADD(pr, ur), i0 = ADD(pi, ui), er = SUB(mr, jr), ei = SUB(mi, ji), gr = SUB(pr, ur), gi = SUB(pi, ui), hr = ADD(mr, jr), hi = ADD(mi, ji); \
      v4 r1 = SUB(MUL(er, wr1), MUL(ei, wi1)), i1 = ADD(MUL(er, wi1), MUL(ei, wr1)), r2 = SUB(MUL(gr, wr2), MUL(gi, wi2)), i2 = ADD(MUL(gr, wi2), MUL(gi, wr2)), r3 = SUB(MUL(hr, wr3), MUL(hi, wi3)), i3 = ADD(MUL(hr, wi3), MUL(hi, wr3));
    if (s == 1) for (int p = 0; p < q; p += 4) {
      #define PICK4(t, f) wasm_f32x4_make(t[p * f * k], t[(p + 1) * f * k], t[(p + 2) * f * k], t[(p + 3) * f * k])
      FOUR(p, p + q, p + 2 * q, p + 3 * q, PICK4(twr, 1), PICK4(twi, 1), PICK4(twr, 2), PICK4(twi, 2), PICK4(twr, 3), PICK4(twi, 3))
      #define CROSS(o, A, B_, C_, D_) { v4 e = wasm_i32x4_shuffle(A, B_, 0, 4, 1, 5), f = wasm_i32x4_shuffle(A, B_, 2, 6, 3, 7), g = wasm_i32x4_shuffle(C_, D_, 0, 4, 1, 5), h = wasm_i32x4_shuffle(C_, D_, 2, 6, 3, 7); SAVE((o) + 4 * p, left2(e, g)); SAVE((o) + 4 * p + 4, right2(e, g)); SAVE((o) + 4 * p + 8, left2(f, h)); SAVE((o) + 4 * p + 12, right2(f, h)); }
      CROSS(yr, r0, r1, r2, r3) CROSS(yi, i0, i1, i2, i3)
    } else for (int p = 0; p < q; p++) {
      const v4 a1 = ALL(twr[p * k]), b1 = ALL(twi[p * k]), a2 = ALL(twr[2 * p * k]), b2 = ALL(twi[2 * p * k]), a3 = ALL(twr[3 * p * k]), b3 = ALL(twi[3 * p * k]);
      for (int j = 0; j < s; j += 4) { const int from = j + s * p, to = j + s * 4 * p; FOUR(from, from + s * q, from + 2 * s * q, from + 3 * s * q, a1, b1, a2, b2, a3, b3) SAVE(yr + to, r0); SAVE(yi + to, i0); SAVE(yr + to + s, r1); SAVE(yi + to + s, i1); SAVE(yr + to + 2 * s, r2); SAVE(yi + to + 2 * s, i2); SAVE(yr + to + 3 * s, r3); SAVE(yi + to + 3 * s, i3); }
    }
    swap(a, c); swap(b, d);
  }
  if (m == 2) { const float *xr = *a, *xi = *b; float *yr = *c, *yi = *d; for (int j = 0; j < s; j += 4) { v4 ar = LOAD(xr + j), ai = LOAD(xi + j), br = LOAD(xr + j + s), bi = LOAD(xi + j + s); SAVE(yr + j, ADD(ar, br)); SAVE(yi + j, ADD(ai, bi)); SAVE(yr + j + s, SUB(ar, br)); SAVE(yi + j + s, SUB(ai, bi)); } swap(a, c); swap(b, d); }
}
static ONCE void leaveRoom(Room *e) { if (!e) return; for (int p = 1; p < e->parts; p++) if (e->H[p]) give(e->H[p], e->top[p] * 16); give(e->in, e->bytes); give(e, sizeof(Room)); }
/* A new room, n samples long, the first of them silent. Its echo is then handed over a block at a time through box: left, then right. Says how long the blocks are. */
OUT(room) int new_room(int n, int silent) {
  int B = STEP; while (B * 2 <= silent && B < SIDE) B *= 2; if (rooms[1] && rooms[1]->built < rooms[1]->parts) { leaveRoom(rooms[1]); rooms[1] = 0; } if (rooms[1]) { leaveRoom(rooms[0]); rooms[0] = rooms[1]; rooms[1] = 0; }
  Room *e = take(sizeof(Room)); blank(e, sizeof(Room)); e->B = B; e->parts = (n + B - 1) / B; e->built = 1; const int P = e->parts; e->bytes = B * 4 * (2 + 4 + 2) + P * (B * 8 + sizeof(float *) + 2 + 1) + 64; float *f = take(e->bytes); blank(f, e->bytes);
  e->in = f; e->acc = f + 2 * B; e->outL = f + 6 * B; e->outR = f + 7 * B; e->X = f + 8 * B; e->H = (float **)(e->X + P * 2 * B); e->top = (uint16_t *)(e->H + P); e->full = (uint8_t *)(e->top + P); e->next = 2; rooms[1] = e; return B;
}
OUT(fading) int fading(void) { return rooms[0] && rooms[1] && rooms[1]->built >= rooms[1]->parts; }
/* The next block of the newest room's echo. Returns how many are still to come. */
OUT(wall) int next_wall(void) {
  Room *e = rooms[1]; if (!e || e->built >= e->parts) return 0; const int B = e->B, N = 2 * B, p = e->built; const float *l = (float *)box, *r = l + B; float *a = fre, *b = fim, *c = fr2, *d = fi2, all = 0;
  blank(a, N * 4); blank(b, N * 4); __builtin_memcpy(a, l, B * 4); __builtin_memcpy(b, r, B * 4); for (int i = 0; i < B; i++) all += l[i] * l[i] + r[i] * r[i]; e->total += all; spectrum(&a, &b, &c, &d, N);
  const double weak = 2.5e-10 * e->total * N; double left = 0; int top = B;      /* how far up the spectrum it is worth going */
  while (top > 4) { double w = 0; for (int i = top - 4; i < top; i++) w += (double)a[i] * a[i] + (double)b[i] * b[i] + (double)a[N - i] * a[N - i] + (double)b[N - i] * b[N - i]; if ((left += w) * e->parts > weak) break; top -= 4; }
  e->top[p] = top; float *h = e->H[p] = take(top * 16), *lr = h, *li = h + top, *rr = h + 2 * top, *ri = h + 3 * top; const float k = 1.f / N;
  for (int i = 1; i < top; i++) { const float x = a[i], y = b[i], u = a[N - i], v = b[N - i]; lr[i] = .5f * k * (x + u); li[i] = .5f * k * (y - v); rr[i] = .5f * k * (y + v); ri[i] = .5f * k * (u - x); }
  lr[0] = k * a[0]; rr[0] = k * b[0]; li[0] = top == B ? k * a[B] : 0; ri[0] = top == B ? k * b[B] : 0;
  if (++e->built >= e->parts) { if (rooms[0]) { e->gain = 0; e->step = dt / .12; rooms[0]->step = -1; } else { e->gain = 1; e->step = 0; } } return e->parts - e->built;
}
static ONCE void multiply(Room *e, int to, int p) {                       /* what block p of the echo makes of the sound p blocks before block to */
  int from = to - p; if (from < 0) from += e->parts; if (!e->full[from]) return; const int B = e->B, top = e->top[p]; const float *x = e->X + from * 2 * B, *y = x + B, *h = e->H[p]; float *a = e->acc; const float w[4] = { a[0], a[B], a[2 * B], a[3 * B] };
  for (int i = 0; i < top; i += 4) {
    const v4 u = LOAD(x + i), v = LOAD(y + i), lr = LOAD(h + i), li = LOAD(h + top + i), rr = LOAD(h + 2 * top + i), ri = LOAD(h + 3 * top + i);
    SAVE(a + i, ADD(LOAD(a + i), SUB(MUL(u, lr), MUL(v, li)))); SAVE(a + B + i, ADD(LOAD(a + B + i), ADD(MUL(u, li), MUL(v, lr)))); SAVE(a + 2 * B + i, ADD(LOAD(a + 2 * B + i), SUB(MUL(u, rr), MUL(v, ri)))); SAVE(a + 3 * B + i, ADD(LOAD(a + 3 * B + i), ADD(MUL(u, ri), MUL(v, rr))));
  }
  a[0] = w[0] + x[0] * h[0]; a[B] = w[1] + y[0] * h[top]; a[2 * B] = w[2] + x[0] * h[2 * top]; a[3 * B] = w[3] + y[0] * h[3 * top];
}
/* now: which block of sound is being filled. What comes back during the one after it owes nothing to that one, one share to this one, and the rest to older ones, which are multiplied while this one fills. */
static void turnOver(Room *e) {
  const int B = e->B, N = 2 * B; float any = 0; const int was = e->now; for (; e->next < e->parts; e->next++) multiply(e, was + 1, e->next); for (int i = 0; i < N; i += 16) { v4 q = ALL(0); for (int k = 0; k < 16; k += 4) q = wasm_v128_or(q, LOAD(e->in + i + k)); if (wasm_v128_any_true(wasm_i32x4_shl(q, 1))) { any = 1; break; } }
  if ((e->full[was] = any != 0)) {
    float *a = fre, *b = fim, *c = fr2, *d = fi2, *x = e->X + was * N; __builtin_memcpy(a, e->in, N * 4); blank(b, N * 4); spectrum(&a, &b, &c, &d, N); __builtin_memcpy(x, a, B * 4); __builtin_memcpy(x + B, b, B * 4); x[B] = a[B];
  }
  e->now = was + 1 == e->parts ? 0 : was + 1; multiply(e, e->now, 1); __builtin_memcpy(e->in, e->in + B, B * 4);
  int live = 0; for (int p = 0; p < e->parts; p++) live |= e->full[p]; e->live = live; e->full[e->now] = 0;      /* the oldest makes way for the one that fills now */
  if (live) {                                                        /* the two halves of the spectrum of left + i right */
    float *a = fre, *b = fim, *c = fr2, *d = fi2; const float *lr = e->acc, *li = lr + B, *rr = lr + 2 * B, *ri = lr + 3 * B; for (int i = 1; i < B; i++) { a[i] = lr[i] - ri[i]; b[i] = li[i] + rr[i]; a[N - i] = lr[i] + ri[i]; b[N - i] = rr[i] - li[i]; } a[0] = lr[0]; b[0] = rr[0]; a[B] = li[0]; b[B] = ri[0];
    spectrum(&b, &a, &d, &c, N); __builtin_memcpy(e->outL, a + B, B * 4); __builtin_memcpy(e->outR, b + B, B * 4);
  } else blank(e->outL, B * 8);
  blank(e->acc, B * 16); e->next = 2; e->at = 0;
}
static void echo(void) {
  for (int k = 0; k < 2; k++) {
    Room *e = rooms[k]; if (!e || e->built < e->parts) continue; const int B = e->B, at = e->at; float *in = e->in + B + at;
    __builtin_memcpy(in, outT, STEP * 4); const double g0 = e->gain; if (e->step < 0) e->gain = g0 * rise(-dt / .05); else if (e->step) { e->gain = g0 + e->step; if (e->gain >= 1) { e->gain = 1; e->step = 0; } }
    if (e->live && (roomWas > 0 || roomNow > 0)) {                    /* all or part of it goes to the room's own output */
      if (!(sounding >> OWN & 1)) { sounding |= 1 << OWN; blank(own[OWN], sizeof own[OWN]); }
      for (int i = 0; i < 4; i++) { const float *from = (i & 1 ? e->outR : e->outL) + at; float *to = i < 2 ? own[OWN][i] : i & 1 ? outR : outL; const double a = g0 * (i < 2 ? roomWas : 1 - roomWas), b = e->gain * (i < 2 ? roomNow : 1 - roomNow), d = (b - a) / STEP; if (!(a > 0) && !(b > 0)) continue; v4 g = ADD(ALL((float)a), MUL(LOAD(RAMP), ALL((float)d))); const v4 by = ALL((float)(d * 4)); for (int k = 0; k < STEP; k += 4) { SAVE(to + k, ADD(LOAD(to + k), MUL(LOAD(from + k), g))); g = ADD(g, by); } }
    } else if (e->live) { const double d = (e->gain - g0) / STEP; v4 g = ADD(ALL((float)g0), MUL(LOAD(RAMP), ALL((float)d))), by = ALL((float)(d * 4)); for (int i = 0; i < STEP; i += 4) { SAVE(outL + i, ADD(LOAD(outL + i), MUL(LOAD(e->outL + at + i), g))); SAVE(outR + i, ADD(LOAD(outR + i), MUL(LOAD(e->outR + at + i), g))); g = ADD(g, by); } }
    if (e->live) { lately = 2 * SIDE / STEP; int due = 2 + (int)((int64_t)(e->parts - 2) * (at + STEP) / B); for (; e->next < due && e->next < e->parts; e->next++) multiply(e, e->now + 1, e->next); }
    e->at += STEP; if (e->at >= B) turnOver(e); if (e->step < 0 && e->gain < 1e-4) { leaveRoom(e); rooms[k] = 0; }
  }
}

/* 64 samples. Returns how many pieces have rung out since they were taken from the kit, and lists them in box. */
static int kit(void) {
  int active = 0, gone = 0; const double roomTo = openOnes >> OWN & 1; filling = sounding = 0; roomWas = roomNow; roomNow = roomTo > roomNow ? roomNow + .125 : roomTo < roomNow ? roomNow - .125 : roomNow; if (lately) lately--; blank(sumL, sizeof sumL); blank(sumR, sizeof sumR); blank(wash, sizeof wash); blank(far, sizeof far);
  ringWas = ring; ring = mag(ringTo - ring) < 1e-4 ? ringTo : ring + (ringTo - ring) * .12;
  tighten(); for (int i = 0; i < pieces; i++) active |= play(piece + order[i]);
  for (int i = pieces - 1; i >= 0; i--) {
    Piece *s = piece + order[i]; if (!s->gone) break; int busy = s->idle < LONG || (s->plate && s->plate->on); for (int k = 0; k < nv; k++) busy |= voices[k]->seat == s; for (int k = 0; k < nt; k++) busy |= taps[k]->seat == s; if (busy) continue;
    box[gone++] = order[i]; leave(i);
  }
  for (int i = nv - 1; i >= 0; i--) if (voices[i]->dead) endVoice(i);
  for (int i = nt - 1; i >= 0; i--) if (taps[i]->dead) endTap(i);
  for (int i = 0; i < 8; i++) if (cut[i]) active = 1; if (tailing) active = 1; double room[2];
  v4 g[5], d[5]; for (int i = 0; i < 5; i++) { double x = fader[i], to = x + (faderTo[i] - x) * .12; if (mag(faderTo[i] - to) < 1e-5) to = faderTo[i]; fader[i] = to; if (i == 2) { room[0] = x * roomWas; room[1] = to * roomNow; x *= 1 - roomWas; to *= 1 - roomNow; } double e = (to - x) / STEP; g[i] = ADD(ALL((float)x), MUL(LOAD(RAMP), ALL((float)e))); d[i] = ALL((float)(e * 4)); }
  if (!active) { blank(outL, sizeof outL); blank(outR, sizeof outR); blank(outT, sizeof outT); return gone; } lately = 2 * SIDE / STEP;
  lowCut(far[0], far[1], cut); lowCut(far[4], far[5], cut + 4); mixTo(outL, sumL, far[0], far[2], far[4], g, d); mixTo(outR, sumR, far[1], far[3], far[5], g, d);
  if (filling | tailing) ownOut(g, d);
  if (room[0] > 0 || room[1] > 0) { sounding |= 1 << OWN; const double e = (room[1] - room[0]) / STEP; for (int i = 0; i < 2; i++) { v4 q = MUL(ADD(ALL((float)room[0]), MUL(LOAD(RAMP), ALL((float)e))), ALL((float)level)), by = ALL((float)(e * 4 * level)); for (int k = 0; k < STEP; k += 4) { SAVE(own[OWN][i] + k, MUL(LOAD(far[2 + i] + k), q)); q = ADD(q, by); } } }
  v4 t = g[3], lev = ALL((float)level); for (int k = 0; k < STEP; k += 4) { SAVE(outT + k, MUL(MUL(LOAD(wash + k), t), lev)); t = ADD(t, d[3]); } return gone;
}
OUT(step) int step(void) { const int gone = kit(); echo(); return gone; }
/* How strongly each piece is sounding: what says 1 for a cymbal, whose bands are in heard, and 2 for a drum, which has one number. */
OUT(levels) int levels(void) {
  int any = 0; blank(what, sizeof what); for (int i = 0; i < pieces; i++) { int k = order[i]; Plate *p = piece[k].plate; heard[k][0] = 0; if (p && p->on) { what[k] = 1; any = 1; for (int b = 0; b < NB; b++) heard[k][b] = root(p->E[b]); } }
  for (int i = 0; i < nv; i++) { int k = voices[i]->drum - piece; double q = what[k] == 2 ? heard[k][0] : 0; heard[k][0] = root(q * q + voices[i]->size * voices[i]->size); what[k] = 2; any = 1; }
  for (int i = 0; i < pieces; i++) { int k = order[i]; Hum *h = piece[k].hum; if (piece[k].gone || !h || !h->on || !(h->size > 0)) continue; double q = what[k] ? heard[k][0] : 0; heard[k][0] = root(q * q + h->size * h->size); what[k] = 2; any = 1; }
  for (int i = 0; i < pieces; i++) { int k = order[i]; if (what[k] == 2) heard[k][0] *= (float)piece[k].loud; } return any;
}
OUT(count) int count(void) { int n = 0; for (int i = 0; i < pieces; i++) { Plate *p = piece[order[i]].plate; if (p && p->on) { if (p->live >= 0) n += p->live; else for (int k = 0; k < p->n; k++) n += p->x[k] != 0; } } for (int i = 0; i < nv; i++) for (int g = 0; g < 4; g++) n += voices[i]->n[g]; for (int i = 0; i < nt; i++) n += taps[i]->n; return n; }
