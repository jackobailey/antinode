#include "cymbal-model.h"
#include <mutex>
namespace antinode {
const double BAND[NB] = { std::log2(.16) + .25, std::log2(.16) + .75, std::log2(.16) + 1.25, std::log2(.16) + 1.75, std::log2(.16) + 2.25, std::log2(.16) + 2.75, std::log2(.16) + 3.25, std::log2(.16) + 3.75, std::log2(.16) + 4.25, std::log2(.16) + 4.75, std::log2(.16) + 5.25, std::log2(.16) + 5.75, std::log2(.16) + 6.25, std::log2(.16) + 6.75 };
namespace {
const double ZONES[2][NB] = { { -3, -4.4, -8.3, -12.1, -5.8, -11.7, -3.2, 0, -.4, -3.5, 5.3, 13.8, 16.4, 16.6 }, { -7.9, -13, -5.3, -5.1, .1, -2.9, -3.9, 3.3, 5.2, 3.6, 6.7, 7.1, 7.7, 4.1 } }, LIFT[2] = { -1.3, -3.7 };
const double RIDEZONES[2][NB] = { { -16.6, 8.1, .7, -3.8, -1.2, -4.6, -4.5, -1.6, -2.7, -.3, 3, 3.7, 4.4, 8.5 }, { -17, 2.5, -1.2, .8, -5.4, -1.6, -1.2, -3.8, -2.2, -2.9, 5.7, 8.2, 6.4, 11.8 } }, RIDELIFT[2] = { 2.9, -5.3 };
const CymbalBase BASES[] = {
  { "hat", "Hi-hat", .356, { 20.6, 1.47, 20.6, 1.47 }, .8, .016, {
    { { -38.3, -28.7, -14.3, -7, -5.3, -7.7, -6.9, -5.2, -2.6, 5.8, 10.5, 13, 10.8, 7.1 }, { 6.82, 10.1, 14.8, 21.9, 24.9, 25.9, 27.1, 27.2, 26.3, 25.4, 25.4, 27.9, 30.5, 33.5 }, 7.98, .46, .28, -1.45, .66 },
    { { -50.1, -38.5, -17.3, 4, -6.8, -11.5, -11.7, -10.8, -7.9, -1.4, 3.6, 6.6, 4.2, .1 }, { .69, 2.13, 6.58, 20.4, 15.8, 7.71, 3.77, 2.64, 2.65, 2.66, 3.08, 5.47, 9.72, 17.3 }, .34, .1, -.59, -.91, .61 },
    { { -53.2, -41.4, -31.5, -4.1, -8.4, -15.4, -13.8, -14.4, -10.6, -2, 2.4, 4.6, 3.5, -3.4 }, { .36, 1.12, 3.49, 10.8, 8.3, 3.97, 1.9, 1.45, 1.74, 2.1, 2.66, 3.92, 5.78, 8.52 }, .14, .1, -.58, .35, .31 } }, ZONES, LIFT },
  { "crash", "Crash", .457, { 10.1, 1.75, 14.1, 1.56 }, .96, .016, { { { -28, -24.3, -11.6, -6.4, -7, -15.4, -18.4, -14.1, -2.7, 2.4, 2.7, 2.2, -1.3, -5 }, { .2, .84, 3.52, 14.8, 9.48, 3.26, 1.12, .89, 1.65, 3.06, 5.89, 12.8, 27.7, 60 }, 10.8, .71, .16, .74, .39 } }, ZONES, LIFT },
  { "ride", "Ride", .508, { 11.6, 1.67, 16, 1.46 }, .6, .012, { { { -35.5, -28.1, -18.1, -14, -16.4, -16.7, -11.2, -5.3, 2.1, 5, 6.2, 5.2, 1.3, -12 }, { .32, .56, .97, 1.7, 1.66, 1.33, 1.07, 1.18, 1.76, 2.57, 3.57, 4.36, 5.53, 7.17 }, .51, .19, 1, .16, .23 } }, RIDEZONES, RIDELIFT },
  { "splash", "Splash", .254, { 30, 1.75, 41, 1.56 }, .95, .02, { { { -42.6, -35.7, -31.4, -12.5, -3.9, -7.7, -8.9, -10.6, -1.6, 5.9, 5.3, 5.8, 2.9, -3.8 }, { .2, .84, 3.5, 14.6, 12.1, 5.78, 2.77, 2.64, 4.96, 9.34, 16.1, 21.1, 27.7, 36.3 }, 12.9, .5, .25, .15, .26 } }, ZONES, LIFT },
  { "china", "China", .457, { 10.1, 1.75, 14.1, 1.56 }, .95, .024, { { { -35.1, -33.9, -30.3, -32.9, -21.6, -14.8, -6.9, -3.7, 3.2, 6.9, 7.7, 4, .6, -8.6 }, { 1.38, 1.2, 1.05, .91, 1.15, 1.64, 2.35, 2.95, 3.23, 3.55, 3.9, 4.33, 4.81, 5.34 }, .14, .1, .32, 1, .13 } }, ZONES, LIFT }
};
constexpr double RING = 4.9, BELL = .2;
double curve(const double *A, double x) { const double u = clamp((x - BAND[0]) * 2, 0, NB - 1); const int i = std::min(NB - 2, (int)std::floor(u)); return A[i] + (A[i + 1] - A[i]) * (u - i); }
double smooth(double a, double b, double x) { const double u = clamp((x - a) / (b - a), 0, 1); return u * u * (3 - 2 * u); }
double spread(double x) { return 1 - .6 * smooth(-.6, 2.6, x); }
double even(double v, double expo) { return sign(v) * std::pow(std::fabs(v) + .02, expo); }
double pitch(const double *l, double M) { return std::min(l[0] * std::pow(M, l[1]), l[2] * std::pow(M, l[3])); }
double logI(int m, double x) {
  double hi = 0, lo = 1e-280, sum = 0, val = 0; for (int k = 2 * (int)std::ceil((std::max<double>(m, x) + 30) / 2); k > 0; k--) { const double t = hi + 2 * k / x * lo; hi = lo; lo = t; if (k - 1 == m) val = t; sum += k == 1 ? t : 2 * t; if (lo > 1e200) { hi *= 1e-200; lo *= 1e-200; sum *= 1e-200; val *= 1e-200; } }
  return std::log(val / sum) + x;
}
constexpr double NU = .34;
struct Edge { double err, mix; };
Edge edge(int m, double x) {
  const double j = besselJ(m, x), d = x * (m / x * j - besselJ(m + 1, x)), i = x * (m / x + std::exp(logI(m + 1, x) - logI(m, x))), u = 1 - NU, q = x * x, a = q * j + u * (d - m * m * j), b = q - u * (i - m * m);
  return { a * (q * i - u * m * m * (i - 1)) - b * (q * d + u * m * m * (d - j)), a / b };
}
struct Shape { double x, mix, I; };
/* Every shape that is solved exactly: up to 12 lines and 2 rings. */
const Shape &shape(int m, int n) {
  static const std::vector<Shape> all = [] {
    std::vector<Shape> list; for (int n = 0; n < 3; n++) for (int m = 0; m <= 12; m++) {
      double x = std::max(1.2, m * .98), e = edge(m, x).err; int left = n + (m > 1 ? 1 : 0); Shape out{ 0, 0, 0 }; bool got = false;
      for (int i = 0; i < 4000 && !got; i++) { const double y = x + .06, f = edge(m, y).err; if (e * f < 0 && --left <= 0) { double a = x, b = y, fa = e; for (int k = 0; k < 40; k++) { const double c = (a + b) / 2, fc = edge(m, c).err; if (fa * fc <= 0) b = c; else { a = c; fa = fc; } } out.x = a; out.mix = edge(m, a).mix; got = true; } x = y; e = f; }
      out.I = logI(m, out.x); list.push_back(out);
    } return list;
  }(); return all[n * 13 + m];
}
double cupOf(const CymbalSound &p) { return clamp(p.bell, 0, 2) - 1; }
double near(double x, double mid, double wide) { return std::exp(-sq((x - mid) / wide)); }
double cupTone(double d, double x) { return d ? d * (1.5 + 3 * near(x, .8, .85) - 10 * near(x, 2.35, .75) - 3 * smooth(2.4, 3.2, x)) : 0; }
}
const CymbalBase &cymbalBase(int t) { return BASES[t]; }
double height(int m, int n, double r) { const Shape &s = shape(m, n); const double x = std::max(1e-3, s.x * r); return besselJ(m, x) + s.mix * std::exp(logI(m, x) - s.I); }

std::shared_ptr<const Cymbal> buildCymbal(const CymbalSound &p) {
  auto made = std::make_shared<Cymbal>(); Cymbal &C = *made; C.p = p; const CymbalBase &base = BASES[p.type]; const double grow = std::pow(base.d * 100 / p.size, 2) * p.thick; C.law[0] = base.law[0] * grow; C.law[1] = base.law[1]; C.law[2] = base.law[2] * grow; C.law[3] = base.law[3];
  const int fits = (int)base.fit.size(); const double open = clamp(p.open, 0, 1) * (fits - 1); const int at = std::min(std::max(0, fits - 2), (int)std::floor(open)); const double u = open - at; const Fit &A = base.fit[at], &B = at + 1 < fits ? base.fit[at + 1] : A; Fit &fit = C.fit;
  const auto mix = [&](double a, double b) { return a + (b - a) * u; }; const auto geo = [&](double a, double b) { return std::exp(mix(std::log(a), std::log(b))); };
  for (int i = 0; i < NB; i++) { fit.W[i] = mix(A.W[i], B.W[i]); fit.a[i] = geo(A.a[i], B.a[i]); } fit.k = geo(A.k, B.k); fit.p = mix(A.p, B.p); fit.g = mix(A.g, B.g); fit.til = mix(A.til, B.til); fit.s = mix(A.s, B.s);
  const double cup = cupOf(p), dies = std::pow(2, -.5 * cup), slide = C.slide = .45 * std::log2(grow), top = 160 * std::pow(2, COMBED / 2.) / 1.012; Luck rnd(7 + 97 * p.type); auto &modes = C.modes;
  const auto add = [&](int m, int n, double f, bool twin) { Pattern q{}; q.m = m; q.n = n; q.f = f; q.twin = twin; modes.push_back(q); };
  for (int n = 0; n < 60; n++) for (int m = n ? 0 : 2; m < 400; m++) { const double f = pitch(C.law, m + RING * n); if (f > top) break; add(m, n, f, false); if (m) add(m, n, f, true); }
  std::stable_sort(modes.begin(), modes.end(), [](const Pattern &a, const Pattern &b) { return a.f != b.f ? a.f < b.f : a.m != b.m ? a.m < b.m : a.twin < b.twin; });
  if (modes.size() > (size_t)MOST_MODES) modes.resize(MOST_MODES);
  const size_t n = modes.size(); C.fades.resize(n); C.gl.resize(n); C.gr.resize(n); double hear[2][NB] = { { 0 } }, many[NB] = { 0 };
  const auto bell = [&] { const double a = std::sqrt(-2 * std::log(rnd() + 1e-9)); return a * std::cos(TAU * rnd()); };
  const auto fade = [&](double x) { return curve(fit.a, x - slide) / std::sqrt(p.thick) / p.decay * dies; }; const auto taped = [&](double x) { return p.tape * (3 + 26 * p.tape) * (1 + std::max(0., x + 1) * .6); };
  for (size_t i = 0; i < n; i++) {
    Pattern &q = modes[i]; const double one = 1 + (q.twin ? -1 : 1) * base.split * rnd(), two = 1 + (q.f > 700 ? .02 : .004) * (rnd() - .5); q.f *= one * two; const double x = std::log2(q.f / 1000);
    q.band = (int)clamp(std::floor((x - BAND[0]) * 2 + .5), 0, COMBED - 1); q.axis = rnd() * TAU; q.turn = rnd() * TAU; q.odd = bell(); q.exact = q.m <= 12 && q.n <= 2 && q.f < 1500; q.x = q.exact ? 0 : std::sqrt(q.m * q.m + sq(PI * (q.n + .25)) + 2 * q.m * q.n * 1.9); q.expo = spread(x);
    C.fades[i] = fade(x) * (1 + spread(x) * .5 * (rnd() - .5)) + taped(x); const double both = bell(), l = even(both * .8 + bell() * .6, q.expo), r = even(both * .8 + bell() * .6, q.expo), soft = q.f < 160 ? sq(q.f / 160) : 1; C.gl[i] = l * soft; C.gr[i] = r * soft;
    hear[0][q.band] += C.gl[i] * C.gl[i]; hear[1][q.band] += C.gr[i] * C.gr[i]; many[q.band]++;
  }
  for (size_t i = 0; i < n; i++) {
    const Pattern &q = modes[i]; const double x = std::log2(q.f / 1000), g = SQRT2 * std::pow(10, (curve(fit.W, x - slide * .6) + cupTone(cup, x) + (q.m <= 2 && q.f > 900 ? 5 * cup : 0)) / 20) * p.bands[q.band >> 1];
    C.gl[i] *= g / std::sqrt(hear[0][q.band] / many[q.band]); C.gr[i] *= g / std::sqrt(hear[1][q.band] / many[q.band]);
  }
  const double M5 = std::pow(5000 / C.law[2], 1 / C.law[3]); C.crowd = M5 * M5 / RING * (2 / C.law[3]) / 5000; Luck pick(31 + 97 * p.type); double sum = 0;
  for (int i = 0; i < 8; i++) C.D[i] = std::pow(2.6, (i + .15 + .7 * pick()) / 8); for (int i = 0; i < 8; i++) { const double off = .002 * std::pow(4, 2 * pick() - 1); C.D[i + 8] = C.D[i] * (1 + off * (pick() < .5 ? -1 : 1)); } for (double d : C.D) sum += d; for (double &d : C.D) d = d / sum * C.crowd;
  for (int b = 0; b < NB; b++) { const double x = BAND[b]; C.w[b] = std::pow(10, (curve(fit.W, x - slide * .6) + cupTone(cup, x)) / 20) * p.bands[b >> 1]; C.a[b] = fade(x) + taped(x); C.up[b] = std::pow(2, fit.g * (x - slide)); }
  C.lo = fade(1) + taped(1); C.hi = fade(3.3) + taped(3.3); C.ring = fade(1.58) + taped(1.58); C.k = fit.k * p.bloom * std::pow(p.thick, -3 * fit.p) * std::pow(2, .4 * cup); C.pow = fit.p; C.skip = fit.s; C.rattle = p.rivets * p.rivets * 14; C.main = C.law[0]; return made;
}
void placeOn(double r, const Cymbal &c, CymbalPlace &at) {
  r = clamp(r, .02, 1); at.r = r; at.h.resize(c.modes.size()); for (size_t i = 0; i < c.modes.size(); i++) {
    const Pattern &q = c.modes[i]; if (q.exact) { at.h[i] = height(q.m, q.n, r) * (q.m ? 1.4 : 1); continue; }
    const double u = q.x * r, d = u * u - q.m * q.m; at.h[i] = (d > 1 ? std::pow(d, -.25) * std::sqrt(q.x) * std::cos(std::sqrt(d) - q.m * std::acos(std::min(1., q.m / u)) + q.turn) : .25 * std::exp(-std::min(30., std::sqrt(std::max(0., -d)) * .8))) * .8;
  }
}
void strike(const Cymbal &c, double r, double angle, double force, uint64_t seed, const CymbalPlace &at, double *out, Crash &o) {
  const CymbalSound &p = c.p; const CymbalBase &base = BASES[p.type]; r = clamp(r, .02, 1); const double hard = std::max(.02, force), v = hard > 1 ? 1 + .45 * (hard - 1) : hard; Luck rnd(seed);
  const double cup = cupOf(p), wide = BELL * (1 + cup), onBell = (1 - smooth(wide - .04, wide + .1, r)) * std::min(1., 2 * (1 + cup)), onEdge = smooth(.78, .95, r), onBow = 1 - onBell - onEdge, lower = .8 * std::log2(std::max(.4, 1 + cup)), amp = 25 * std::log10(v) + base.lift[0] * onBow + (base.lift[1] + 3 * cup) * onBell;
  double norm = 0, sum[NB] = { 0 }; for (int b = 0; b < NB; b++) { const double x = BAND[b] - BAND[0]; norm += std::pow(10, -.6 * x); o.E[b] = std::pow(10, (amp + (-6 + c.fit.til * amp / 10) * x + base.zones[0][b] * onBow + (cup ? curve(base.zones[1], BAND[b] + lower) : base.zones[1][b]) * onBell) / 10); }
  const size_t n = c.modes.size(); for (size_t i = 0; i < n; i++) { const Pattern &q = c.modes[i]; const double s = at.h[i] * (q.m ? std::cos(q.m * (angle - q.axis) + (q.twin ? PI / 2 : 0)) : .7) + .06 * q.odd * (.5 + rnd()), e = even(s, q.expo); out[i] = e; sum[q.band] += e * e; }
  double by[NB]; for (int b = 0; b < NB; b++) by[b] = std::sqrt(o.E[b] / norm / (sum[b] + 1e-12)); for (size_t i = 0; i < n; i++) out[i] *= by[c.modes[i].band]; for (double &e : o.E) e /= norm; o.keep = 1 - .05 * onBow - .12 * onEdge * v;
  const double g = .035 * std::pow(v / .75, 1.3) * (1 - .5 * onEdge); static const double wood[3][3] = { { 1130, .5, .03 }, { 2870, .8, .022 }, { 4900, .6, .016 } }; int k = 0;
  for (const auto &w : wood) { const double f = w[0] * (.99 + .02 * rnd()); o.tap[k++] = { f, 6.9 / w[2], g * w[1], g * w[1] }; }
  for (int i = 0; i < 24; i++) { const double f = 2500 * std::pow(4.5, (i + rnd()) / 24), s = rnd() < .5 ? -1 : 1, q = g * .22 * (.4 + rnd()), R = s * q * (.7 + .6 * rnd()); o.tap[k++] = { f, 900, s * q, R }; }
}
}
