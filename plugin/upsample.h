/* Twice, four or eight times the samples, for songs at 88200 a second and up. The synthesizer always runs near 48000, as in the browser: anything more would be work nobody can hear.
   Each doubling keeps every sample as it is and works out the ones between from those on either side. */
#pragma once
#include <cmath>
#include <cstring>
namespace antinode {
class Doubler {                                                       /* one channel, once */
  static constexpr int MOST_PAIRS = 24, MOST_IN = 256; int pairs = 0; float k[MOST_PAIRS], x[2 * MOST_PAIRS + MOST_IN];
 public:
  /* pairs: how many samples on each side to look at. More makes a sharper cut between what is kept and its mirror image. */
  void make(int n) { pairs = n; const auto i0 = [](double v) { double s = 1, t = 1; for (int i = 1; i < 40; i++) { t *= v / (2 * i) * (v / (2 * i)); s += t; } return s; }; const double beta = 9.6, edge = 2 * n; double sum = 0; for (int i = 0; i < n; i++) { const double at = 2 * i + 1, w = i0(beta * std::sqrt(1 - at * at / (edge * edge))) / i0(beta); k[i] = (float)(w * std::sin(1.5707963267948966 * at) / (1.5707963267948966 * at) * .5); sum += k[i]; } for (int i = 0; i < n; i++) k[i] = (float)(k[i] / (2 * sum)); std::memset(x, 0, sizeof x); }
  int late() const { return 2 * pairs - 1; }                          /* in samples that come out. The sample kept is the first of its pair */
  void run(const float *in, int n, float *out) {                      /* n in, 2n out, n up to 256 */
    std::memcpy(x + 2 * pairs, in, n * sizeof(float));
    for (int i = 0; i < n; i++) { const float *a = x + i + pairs, *b = a + 1; float s = 0; for (int j = 0; j < pairs; j++) s += k[j] * (a[-j] + b[j]); out[2 * i] = s; out[2 * i + 1] = b[0]; }
    std::memmove(x, x + n, 2 * pairs * sizeof(float));
  }
};
class Upsampler { Doubler d[3]; int steps = 0; float a[512], b[512];
 public:
  void make(int times) { steps = times >= 8 ? 3 : times >= 4 ? 2 : times >= 2 ? 1 : 0; for (int i = 0; i < steps; i++) d[i].make(i == 0 ? 22 : i == 1 ? 8 : 6); }
  int late() const { int n = 0; for (int i = 0; i < steps; i++) n = 2 * n + d[i].late(); return n; }
  void run(const float *in, float *out) { const float *from = in; int n = 64; for (int i = 0; i < steps; i++) { float *to = i == steps - 1 ? out : i ? b : a; d[i].run(from, n, to); from = to; n *= 2; } if (!steps) std::memcpy(out, in, 64 * sizeof(float)); }      /* 64 in */
};
}
