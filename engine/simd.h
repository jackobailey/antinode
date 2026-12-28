/* The browser's vector instructions, for ordinary processors: SSE2 on Intel and AMD, NEON on Apple and other ARM chips.
   Only the ones fast-bank.c uses, each doing exactly what the browser's does, so both make the same sound. Needs clang or gcc. */
#pragma once
#include <cstdint>
#include <cstring>
#if defined(__SSE2__)
#include <emmintrin.h>
#elif defined(__aarch64__)
#include <arm_neon.h>
#endif
typedef int32_t v128_t __attribute__((vector_size(16)));
typedef float simd_f4 __attribute__((vector_size(16)));
typedef double simd_d2 __attribute__((vector_size(16)));
typedef int64_t simd_l2 __attribute__((vector_size(16)));
typedef v128_t simd_any __attribute__((aligned(4), may_alias));
#define SIMD static inline __attribute__((always_inline))
#define F4(a) ((simd_f4)(a))
#define D2(a) ((simd_d2)(a))
#define L2(a) ((simd_l2)(a))
#define V4(a) ((v128_t)(a))
SIMD v128_t wasm_v128_load(const void *p) { return *(const simd_any *)p; }
SIMD void wasm_v128_store(void *p, v128_t a) { *(simd_any *)p = a; }
SIMD v128_t wasm_f32x4_splat(float x) { return V4((simd_f4{ x, x, x, x })); }
SIMD v128_t wasm_f64x2_splat(double x) { return V4((simd_d2{ x, x })); }
SIMD v128_t wasm_i64x2_splat(int64_t x) { return V4((simd_l2{ x, x })); }
SIMD v128_t wasm_f32x4_make(float a, float b, float c, float d) { return V4((simd_f4{ a, b, c, d })); }
SIMD v128_t wasm_f64x2_make(double a, double b) { return V4((simd_d2{ a, b })); }
SIMD v128_t wasm_v128_load32_splat(const void *p) { float x; memcpy(&x, p, 4); return wasm_f32x4_splat(x); }
SIMD v128_t wasm_f32x4_add(v128_t a, v128_t b) { return V4(F4(a) + F4(b)); }
SIMD v128_t wasm_f32x4_sub(v128_t a, v128_t b) { return V4(F4(a) - F4(b)); }
SIMD v128_t wasm_f32x4_mul(v128_t a, v128_t b) { return V4(F4(a) * F4(b)); }
SIMD v128_t wasm_f64x2_add(v128_t a, v128_t b) { return V4(D2(a) + D2(b)); }
SIMD v128_t wasm_f64x2_sub(v128_t a, v128_t b) { return V4(D2(a) - D2(b)); }
SIMD v128_t wasm_f64x2_mul(v128_t a, v128_t b) { return V4(D2(a) * D2(b)); }
SIMD v128_t wasm_i64x2_add(v128_t a, v128_t b) { return V4(L2(a) + L2(b)); }
#define wasm_i64x2_shl(a, n) V4(L2(a) << (n))
#define wasm_i32x4_shl(a, n) ((a) << (n))
SIMD v128_t wasm_v128_or(v128_t a, v128_t b) { return a | b; }
SIMD v128_t wasm_v128_and(v128_t a, v128_t b) { return a & b; }
SIMD v128_t wasm_f32x4_abs(v128_t a) { return a & 0x7fffffff; }
SIMD v128_t wasm_f64x2_abs(v128_t a) { return V4(L2(a) & 0x7fffffffffffffffLL); }
SIMD v128_t wasm_f32x4_ge(v128_t a, v128_t b) { return V4(F4(a) >= F4(b)); }
SIMD v128_t wasm_f64x2_lt(v128_t a, v128_t b) { return V4(D2(a) < D2(b)); }
SIMD v128_t wasm_f64x2_le(v128_t a, v128_t b) { return V4(D2(a) <= D2(b)); }
/* a < b ? b : a */
SIMD v128_t wasm_f64x2_pmax(v128_t a, v128_t b) { v128_t m = wasm_f64x2_lt(a, b); return (m & b) | (~m & a); }
#define wasm_f32x4_extract_lane(a, i) (F4(a)[i])
#define wasm_f64x2_extract_lane(a, i) (D2(a)[i])
#define wasm_i32x4_shuffle(a, b, i, j, k, l) V4(__builtin_shufflevector(V4(a), V4(b), i, j, k, l))
#if defined(__SSE2__)
SIMD bool wasm_v128_any_true(v128_t a) { return _mm_movemask_epi8(_mm_cmpeq_epi32((__m128i)a, _mm_setzero_si128())) != 0xffff; }
SIMD v128_t wasm_f32x4_demote_f64x2_zero(v128_t a) { return V4(_mm_cvtpd_ps((__m128d)a)); }
/* Whole numbers only reach this from the exponential, where they are far inside what 32 bits hold. */
SIMD v128_t wasm_i32x4_trunc_sat_f64x2_zero(v128_t a) { return V4(_mm_cvttpd_epi32((__m128d)a)); }
#elif defined(__aarch64__)
SIMD bool wasm_v128_any_true(v128_t a) { return vmaxvq_u32((uint32x4_t)a) != 0; }
SIMD v128_t wasm_f32x4_demote_f64x2_zero(v128_t a) { return V4(vcombine_f32(vcvt_f32_f64((float64x2_t)a), vdup_n_f32(0))); }
SIMD v128_t wasm_i32x4_trunc_sat_f64x2_zero(v128_t a) { return V4(vcombine_s32(vqmovn_s64(vcvtq_s64_f64((float64x2_t)a)), vdup_n_s32(0))); }
#else
#error "Antinode needs a 64-bit Intel, AMD or ARM processor"
#endif
SIMD v128_t wasm_i64x2_extend_low_i32x4(v128_t a) { return V4((simd_l2{ a[0], a[1] })); }
/* Rounded to the nearest whole number, halves to the even one: added to a number so big that nothing after the point fits, and taken away again. Good for anything below 2^51. */
SIMD v128_t wasm_f64x2_nearest(v128_t a) { const simd_d2 big = { 6755399441055744., 6755399441055744. }; return V4((D2(a) + big) - big); }
