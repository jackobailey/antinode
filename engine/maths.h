/* Small sums the models share. Numbers follow the browser's to the last few digits. */
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
namespace antinode {
constexpr double TAU = 6.283185307179586476925286766559, PI = TAU / 2, SQRT2 = 1.4142135623730950488;
inline double clamp(double x, double a, double b) { return std::min(b, std::max(a, x)); }
inline double sq(double x) { return x * x; }
inline double sign(double x) { return x > 0 ? 1 : x < 0 ? -1 : 0; }
/* Math.round: halves go up */
inline double roundUp(double x) { return std::floor(x + .5); }
double besselJ(int m, double x);
void besselAll(double x, int M, double *out);                       /* J_0 to J_M */
/* Chance, two kinds, the same runs of numbers as in the browser. */
struct Chance { uint32_t s; explicit Chance(uint32_t seed) : s(seed ? seed : 1) {} double operator()() { s += 0x6D2B79F5u; uint32_t t = (s ^ (s >> 15)) * (1 | s); t = (t + (t ^ (t >> 7)) * (61 | t)) ^ t; return (t ^ (t >> 14)) / 4294967296.0; } };
struct Luck { uint64_t s; explicit Luck(uint64_t seed) : s(seed) {} double operator()() { s = s * 16807 % 2147483647; return s / 2147483647.0; } };
}
