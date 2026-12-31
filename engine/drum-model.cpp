#include "drum-model.h"
#include <limits>
namespace antinode {
namespace {
constexpr double RHO = 1.2, C0 = 343, J_MAX = 23;
const double JP[] = { 0, 1.841, 3.054, 4.201, 5.318, 6.416, 7.501, 8.578, 9.647 };
const int MODE_KEYS[KEYS][2] = { { 0, 1 }, { 1, 1 }, { 2, 1 }, { 0, 2 }, { 3, 1 }, { 1, 2 }, { 4, 1 }, { 2, 2 }, { 0, 3 }, { 5, 1 }, { 3, 2 }, { 6, 1 } };
int keyOf(int m, int n) { for (int i = 0; i < KEYS; i++) if (MODE_KEYS[i][0] == m && MODE_KEYS[i][1] == n) return i; return -1; }
enum { STICK, FELT, HAND, PEDAL };
const Beater BEATERS[] = {
  { 3.6, 1.4, .004, 1, .4, 500, 11000, .022, 1, .04, 0, { { 1130, .10, .035 }, { 2870, .13, .025 }, { 4900, .10, .02 } } },
  { 7, 1.9, .017, .10, 1, 200, 1500, .03, 2, .06, 0, {} },
  { 6, 1.6, .032, .3, 1, 300, 7000, .02, 1.9, .55, .003, {} },
  { 8, 2, .02, .5, .28, 700, 8000, .012, 2.5, .3, 0, {} }
};
const DrumBase BASES[] = {
  { "snare", "Snare", STICK, .356, .14, .36, 104, 2, .16, 1.42, 's', 16, .022, { 9, 0 }, .28, .32, .2, { { 611, .5, .12 }, { 835, .6, .11 }, { 1064, .5, .1 }, { 1710, .7, .08 }, { 2480, .7, .07 }, { 3650, .5, .05 } }, { 0, 0 }, .7, 1.27, 1, 190, { -5.3, -4, -2.8, -19.5, -5.5, -7.5, -4.8, -.5, -2.8 }, 0, 0, { 9, 6, -3, 2 } },
  { "tom", "Rack tom", STICK, .305, .23, .36, 55, 2, .30, 1.06, 's', 3, .0102, { -1.6, 5.25 }, .72, 0, .13, { { 540, .6, .1 }, { 790, .6, .09 }, { 1180, .5, .08 }, { 1830, .6, .06 }, { 2900, .4, .05 } }, { .1, .45 }, 1, 1, .62, 90, { -6, -6, -5.8, -21.2, -5.7, -9.4, -6, -2.2, -6.1 }, .13, 11, { 0, -1.5, -2, 4 } },
  { "floor", "Floor tom", STICK, .406, .40, .40, 49.5, 2, .33, 1.08, 's', 3, .0112, { -1.5, 9 }, .8, 0, .13, { { 390, .6, .12 }, { 580, .6, .1 }, { 920, .5, .09 }, { 1500, .6, .07 }, { 2500, .4, .05 } }, { .62, .05 }, 1, 1, .62, 90, { -5.5, -5.5, -1.5, -25, -5.5, -4.1, 1.8, .5, -4.4 }, -.03, 9, { 0, -2.5, -8, 4 } },
  { "kick", "Bass drum", PEDAL, .56, .45, .46, 39.5, 2, .36, .9, 's', 16.4, .016, { -2.1, -2.2 }, 1.9, 0, .12, { { 260, .5, .1 }, { 410, .5, .09 }, { 680, .4, .08 }, { 1300, .4, .05 } }, { .32, .42 }, .45, 1.18, .3, 36, { 0, 7.1, -10.1, -15.5, -1.1, -1.9, -2.1, -4.9, -2.4 }, 0, 7.5, { 0, 12, 6, 6 } },
  { "timp", "Timpani", FELT, .656, .41, .262, 122, 1, 0, 0, 'c', .7, .0026, { 4, 0 }, .03, 0, .74, { { 330, .2, .3 }, { 720, .2, .25 }, { 1240, .15, .2 } }, { -.3, .95 }, 1 },
  { "conga", "Conga", HAND, .28, .70, 1.15, 142, 1, 0, 0, 'o', 5, .012, { 0, 2 }, .07, 0, .5, { { 470, .5, .1 }, { 880, .5, .07 }, { 1420, .4, .05 } }, { -.75, .1 }, 1 },
  { "frame", "Frame drum", HAND, .46, .07, .55, 78, 1, 0, 0, 'o', 5, .012, { -1, 1 }, .3, 0, .55, { { 360, .4, .08 }, { 640, .4, .06 }, { 1190, .4, .05 } }, { -.6, .5 }, 1 }
};
double skinLoss(const DrumBase &d, double f, double muffle) { return d.b0 + d.b1 * f / (1 + f / 9000) + muffle * muffle * (26 + .09 * f / (1 + f / 4000)); }
double toned(const Drum &D, double f) { const DrumBase &d = BASES[D.p.type]; if (!d.note) return 1; const double top = std::log2(2000), l = std::log2(f), at = l < top ? top - (top - l) * (top - std::log2(d.note)) / (top - std::log2(clamp(D.mainF(), 20, 1000))) : l, u = clamp(at - std::log2(45), 0, 8); const int i = std::min(7, (int)u); return std::pow(10, (d.desk[i] + (d.desk[i + 1] - d.desk[i]) * (u - i)) / 20); }
double gelLoss(const DrumBase &d, double f, double share) { return d.gel * share * f * f / (f * f + 160000); }
double sent(const DrumBase &d, double f) { const double u = clamp(std::log2(f / 100) / 2, 0, 3); const int i = std::min(2, (int)u); return std::pow(10, (d.send[i] + (d.send[i + 1] - d.send[i]) * (u - i)) / 20); }
double beyond(double v, double share) { return v > 1 ? 1 + share * (v - 1) : v; }
}
const DrumBase &drumBase(int t) { return BASES[t]; }
const Beater &beaterOf(int t) { return BEATERS[BASES[t].beater]; }

void besselAll(double x, int M, double *out) {
  for (int i = 0; i <= M; i++) out[i] = 0; if (x < 1e-9) { out[0] = 1; return; }
  const double top = std::max<double>(M, x); int k = 2 * (int)std::ceil((top + 14 + std::sqrt(40 * top)) / 2); double hi = 0, lo = 1e-30, sum = 0;
  for (; k > 0; k--) {
    const double next = 2 * k / x * lo - hi; hi = lo; lo = next; if (k - 1 <= M) out[k - 1] = lo; if ((k - 1) % 2 == 0) sum += (k == 1 ? 1 : 2) * lo;
    if (std::fabs(lo) > 1e200) { lo *= 1e-200; hi *= 1e-200; sum *= 1e-200; for (int i = 0; i <= M; i++) out[i] *= 1e-200; }
  }
  for (int i = 0; i <= M; i++) out[i] /= sum;
}
double besselJ(int m, double x) {
  if (x < 1e-9) return m ? 0 : 1; const double top = std::max<double>(m, x); int k = 2 * (int)std::ceil((top + 14 + std::sqrt(40 * top)) / 2); double hi = 0, lo = 1e-30, sum = 0, val = 0;
  for (; k > 0; k--) { const double next = 2 * k / x * lo - hi; hi = lo; lo = next; if (k - 1 == m) val = lo; if ((k - 1) % 2 == 0) sum += (k == 1 ? 1 : 2) * lo; if (std::fabs(lo) > 1e200) { lo *= 1e-200; hi *= 1e-200; sum *= 1e-200; val *= 1e-200; } }
  return val / sum;
}
const std::vector<Zero> &zeros() {
  static const std::vector<Zero> all = [] {
    const int M = 20; const double step = .4; std::vector<Zero> list; int count[M + 1] = { 0 }; double prev[M + 1], cur[M + 1], v[M + 2]; besselAll(step, M, prev);
    double x0 = step; for (double x = 2 * step; x0 < J_MAX; x0 = x, x += step) {
      besselAll(x, M, cur);
      for (int m = 0; m <= M; m++) if (x > m && prev[m] * cur[m] < 0) {
        double j = x0 + step * prev[m] / (prev[m] - cur[m]), slope = 0; for (int i = 0; i < 5; i++) { besselAll(j, m + 1, v); slope = v[m + 1]; j += v[m] / (slope - m / j * v[m]); }
        if (j < J_MAX) list.push_back({ m, ++count[m], j, slope, slope * slope * (m ? .5 : 1), 0, 0, 0, 0 });
      }
      std::copy(cur, cur + M + 1, prev);
    }
    std::stable_sort(list.begin(), list.end(), [](const Zero &a, const Zero &b) { const double p = std::ceil(a.j * 20), q = std::ceil(b.j * 20); return p != q ? p < q : a.m < b.m; });
    Chance r(77); for (Zero &z : list) { z.axis = r() * TAU; z.split = .0015 + .0035 * r(); z.sign = r() < .5 ? -1 : 1; z.half = besselJ(z.m, z.j * .5); }
    std::stable_sort(list.begin(), list.end(), [](const Zero &a, const Zero &b) { return a.j < b.j; }); return list;
  }(); return all;
}
void placeOn(double r, DrumPlace &at) { r = std::min(r, .985); if (at.r == r) return; const auto &Z = zeros(); at.by.resize(Z.size()); for (size_t i = 0; i < Z.size(); i++) at.by[i] = besselJ(Z[i].m, Z[i].j * r); at.r = r; }

static void answerer(Drum &);
std::shared_ptr<const Drum> buildDrum(const DrumSound &p) {
  auto made = std::make_shared<Drum>(); Drum &D = *made; D.p = p; const DrumBase &base = BASES[p.type]; const Beater &b = BEATERS[base.beater]; const auto &Z = zeros();
  const double a = D.a = p.size / 200, L = D.L = p.depth / 100, c = base.c * p.tight, T1 = base.sigma * c * c, area = D.area = PI * a * a; const bool two = base.heads == 2, open = base.body == 'o'; const double T2 = two ? base.sigma2 * sq(c * base.c2) : 0;
  D.modes.reserve(Z.size() + 16);
  for (size_t zi = 0; zi < Z.size(); zi++) {
    const Zero &z = Z[zi]; const int m = z.m, n = z.n; const double k = z.j / a, outer = RHO / k * (1 + 2.5 / z.j), G = m ? 0 : 4 / (z.j * z.j); const bool side = m && n == 1 && m < 9; const double kd = side ? JP[m] / a : k, slosh = RHO / kd * (kd == k ? 1 : .9);
    double sol[2][3]; int sols = 0;
    if (two && (m == 0 ? n <= 3 : m <= 3 && n == 1)) {
      const double th = std::tanh(kd * L / 2), same = m ? slosh * th : RHO * L / 2 * G, opp = m ? slosh / th : RHO * L / 6 * G, s = (same + opp) / 2, t = (same - opp) / 2, ka = m ? 0 : RHO * C0 * C0 * G / L;
      const double M11 = base.sigma + outer + s, M22 = base.sigma2 + outer + s, M12 = t, K11 = T1 * k * k + ka, K22 = T2 * k * k + ka, K12 = -ka, A = M11 * M22 - M12 * M12, B = K11 * M22 + K22 * M11 - 2 * K12 * M12, DD = K11 * K22 - K12 * K12, q = std::sqrt(std::max(0., B * B - 4 * A * DD));
      for (int i = 0; i < 2; i++) {
        const double lam = (i ? B + q : B - q) / (2 * A), r1[2] = { -(K12 - lam * M12), K11 - lam * M11 }, r2[2] = { K22 - lam * M22, -(K12 - lam * M12) }; const double *v = std::hypot(r1[0], r1[1]) > std::hypot(r2[0], r2[1]) ? r1 : r2;
        const double g = 1 / std::sqrt(M11 * v[0] * v[0] + 2 * M12 * v[0] * v[1] + M22 * v[1] * v[1]) * (v[0] < 0 ? -1 : 1); sol[sols][0] = std::sqrt(lam); sol[sols][1] = v[0] * g; sol[sols++][2] = v[1] * g;
      }
    } else {
      double inner = slosh, ka = 0;
      if (base.body == 'c') { inner = m ? slosh / std::tanh(std::min(20., kd * L)) : RHO * L / 3 * G; ka = m ? 0 : RHO * C0 * C0 * G / L; }
      else if (open) inner = m ? slosh * std::tanh(kd * L) : std::min(RHO * (L + .6 * a) * G, 4.) + RHO / k * .4;
      const double M = base.sigma + outer + inner; sol[0][0] = std::sqrt((T1 * k * k + ka) / M * (1 + 1.5e-5 * z.j * z.j)); sol[0][1] = 1 / std::sqrt(M); sol[0][2] = open ? 1 / std::sqrt(M) : 0; sols = 1;
    }
    for (int pair = 0; pair < sols; pair++) {
      const double w = sol[pair][0], u1 = sol[pair][1], u2 = sol[pair][2], f = w / TAU, k0 = w / C0;
      const auto beam = [&](double th, double *o) { const double x = k0 * a * std::sin(th), Jm = besselJ(m, x), den = z.j * z.j - x * x, h = std::fabs(den) < .4 ? z.slope * z.slope / 2 : z.j * z.slope * Jm / den, q = k0 * L / 2 * std::cos(th); o[0] = a * a * h * (u1 - u2) * std::cos(q); o[1] = a * a * h * (u1 + u2) * std::sin(q); };
      double W = 0, o[2]; const int N = 8; for (int i = 0; i < N; i++) { const double th = (i + .5) * PI / N; beam(th, o); W += (o[0] * o[0] + o[1] * o[1]) * std::sin(th) * PI / N; }
      Mode q; q.z = (int)zi; q.m = m; q.n = n; q.pair = pair; q.j = z.j; q.f = f; q.u1 = u1; q.round = std::sqrt(W * (m ? .5 : 1) / 2 * (open ? .45 : 1)); 
      const auto along = [&](double th) { const double b = k0 * L / 2 * std::cos(th); return o[0] * std::cos(b) + o[1] * std::sin(b); }; const auto across = [&](double th) { const double b = k0 * L / 2 * std::cos(th); return o[1] * std::cos(b) - o[0] * std::sin(b); };
      const double tilt = base.beater == PEDAL ? 1.35 : .5; beam(tilt, o); q.up = std::hypot(o[0], o[1]) * (along(tilt) < 0 ? -1 : 1);
      W *= PI * (m ? .5 : 1) * RHO * w * w / (4 * C0); q.rad = std::min(W / (area * z.norm) * (open ? .45 : 1), 160.);
      const double x2 = 2.2 * a; q.hum = a * a * z.j * z.slope * besselJ(m, x2) / (z.j * z.j - x2 * x2) * u1 * base.reach * f / std::hypot(f, 110);
      const double kz = std::sqrt(std::max(k * k - k0 * k0, 9.)), under = besselJ(m, z.j * .85) / z.slope; beam(.72, o); const double here = along(.72) * .45 + u1 * std::exp(-kz * .03) / kz * z.half; q.near = std::hypot(here, across(.72) * .45) * (here < 0 ? -1 : 1); q.alpha = q.rad + skinLoss(base, f, p.muffle) + gelLoss(base, f, under * under) + (z.j < 4 ? base.low[m] : 0);
      const double x = z.j / a * std::min(b.patch, a * .5); q.wide = x < .05 ? 1 : 2 * besselJ(1, x) / x; const int li = keyOf(m, n); q.lev = li >= 0 ? p.levels[li] : 1; D.modes.push_back(q); D.top = std::max(D.top, f);
    }
  }
  std::vector<Part> parts; parts.reserve(MOST_PARTS); DrumPlace at; placeOn(base.hit, at); Hit probe{ base.hit, 0, .75, 5, true }; strike(D, probe, at, parts); double e = 0; for (const Part &q : parts) e += (q.L * q.L + q.R * q.R) / 2; D.ref = base.lift / std::sqrt(e);
  for (size_t i = 0; i < D.modes.size() && D.main < 0; i++) if (D.modes[i].n == 1 && D.modes[i].m == (p.type == TIMP ? 1 : 0)) D.main = (int)i;
  answerer(D); return made;
}

Struck strike(const Drum &drum, const Hit &hit, const DrumPlace &at, std::vector<Part> &parts, double snares, double muffle, double glide) {
  const DrumSound &set = drum.p; DrumSound p = set; if (snares >= 0) p.snares = snares; if (muffle >= 0) p.muffle = muffle; if (glide >= 0) p.glide = glide; const DrumBase &base = BASES[p.type]; const Beater &b = BEATERS[base.beater]; const double a = drum.a, area = drum.area; Chance rnd(hit.seed); const auto &Z = zeros(); parts.clear(); (void)a;
  const double v = std::max(.02, hit.force), loud = beyond(v, .35), over = std::max(1., v), r = std::min(hit.r, .985); const bool onHoop = hit.r > 1; const double swing = (hit.raw ? 1 : drum.ref * .27) * b.gain * std::pow(loud / .75, 1.25 * base.feel);
  const double contact = b.contact * 1e-3 * std::pow(v / .75, -.2 - base.touch) * std::pow(over, -.35) * (1 - .3 * r * r), fc = .59 / contact; const auto push = [&](double f) { return std::pow(1 + sq(f / fc), -b.order / 2); };
  const double low = drum.mainF(), amp = over > 1 ? swing * std::pow(1 + sq(low / fc * std::pow(over, .35)), -b.order / 2) / push(low) : swing, skin = onHoop ? .3 : 1; const auto late = [&] { return b.scatter ? std::pow(rnd(), 1.6) * b.scatter : 0; }; double E = 0;
  for (size_t qi = 0; qi < drum.modes.size(); qi++) {
    const Mode &q = drum.modes[qi]; const Zero &z = Z[q.z]; const int m = q.m, n = q.n; const double ang = hit.angle, lev = q.lev, drive = amp * skin * at.by[q.z] * q.u1 * push(q.f) * q.wide / (area * z.norm);
    const double loudAt = TAU * q.f * std::sqrt(1 + sq(150 / q.f)) * q.near, carry = lev * TAU * q.f * (1 - .55 / (1 + sq(sq(700 / q.f)))) * (1 + 6.2 / (1 + sq(q.f / 400)));
    const auto add = [&](double (*fn)(double), double ax, double f) {
      const double g = drive * fn(m * (ang - ax)), eng = g * g * z.norm; E += eng; Part o; o.f = f; o.alpha = q.alpha; o.L = g * (loudAt * fn(m * (-.38 - ax))) * lev; o.R = g * (loudAt * fn(m * (.38 - ax))) * lev; o.up = g * carry * q.up * fn(m * (1.1 - ax)); o.round = g * carry * q.round; o.phase = 0; o.delay = late();
      o.onset = std::min(contact * .5, .22 / f); o.sus = 1; o.kind = 0; o.w = eng; o.g = g * lev; o.mode = (int)qi; parts.push_back(o);
    };
    if (m && m <= 5 && n <= 2) { add(std::cos, z.axis, q.f * (1 + z.split)); add(std::sin, z.axis, q.f * (1 - z.split)); } else add(std::cos, m ? ang + z.sign * .12 : 0, q.f);
  }
  for (Part &q : parts) q.w /= E ? E : 1;
  double edge = 0; int cnt = 0; for (const Part &q : parts) if (drum.modes[q.mode].j > J_MAX - 5) { edge += (q.L * q.L + q.R * q.R) / 2; cnt++; } edge = std::sqrt(edge / (cnt ? cnt : 1));
  const double unit = hit.raw ? 0 : .27 * b.gain * std::pow(loud / .75, 1.25 * BASES[p.type].feel + .2), bite = std::pow(over, .7);
  const auto put = [&](double f, double alpha, double L, double R, double phase, double delay, double onset, double sus, int kind) { Part o; o.f = f; o.alpha = alpha; o.L = L; o.R = R; o.up = o.round = (L + R) / 2; o.phase = phase; o.delay = delay; o.onset = onset; o.sus = sus; o.kind = kind; o.w = 0; o.g = 0; o.mode = -1; parts.push_back(o); };
  if (unit) {
    /* The order in which chance is asked matters: one number after another, as they stand in the browser's version. */
    const double lo = drum.top, hi = 9500; const int N = 44;
    if (lo < hi * .8) for (int i = 0; i < N; i++) {
      const double f = lo * std::pow(hi / lo, (i + rnd()) / N), crowd = J_MAX * 1.5 * std::sqrt(std::log(hi / lo) / N / 2), g = edge * crowd * std::pow(lo / f, b.order - .7) / (1 + sq(sq(f / b.hi))) * (.5 + rnd()), pan = rnd() - .5, sg = rnd() < .5 ? -1 : 1;
      put(f, skinLoss(base, f, p.muffle) + gelLoss(base, f, .6), sg * g * (1 - pan * .6), sg * g * (1 + pan * .6), 0, late(), 0, .25, 1);
    }
    const int K = 46; const double near = .75 + .5 * r, tap = onHoop ? 1 : b.tap;
    for (int i = 0; i < K; i++) {
      const double u = (i + rnd()) / K, f = b.lo * std::pow(b.hi / b.lo, u), bell = std::min(1., .35 + 2 * u) * std::min(1., 3.2 * (1 - u) + .25), g = unit * b.click * near * (onHoop ? 1.2 : b.tap) * std::pow(v / .75, .35 + 4 * base.touch) * bite * bell * (.4 + rnd()) * .19, pan = rnd() - .5, sg = rnd() < .5 ? -1 : 1, alpha = 6.9 / b.len * (.8 + .5 * rnd());
      put(f, alpha, sg * g * (1 - pan), sg * g * (1 + pan), 0, late(), 0, 0, 3);
    }
    for (const Ring &o : b.own) put(o.f * (1 + .01 * (rnd() - .5)), 6.9 / o.t, unit * o.g * tap, unit * o.g * tap, 0, 0, 0, .1, 3);
    const double sc = base.d / (p.size / 100), sg = onHoop ? 1.5 * std::min(1.2, .5 + b.click * .6) : .05 + .12 * std::max(0., r - .8) / .2;
    for (const Ring &o : base.shell) { const double ff = o.f * sc; if (ff < 15000) put(ff, 6.9 / o.t * (1 + p.muffle), unit * o.g * sg * .5, unit * o.g * sg * .42, 0, 0, 0, .3, 2); }
    if (p.snares > 0) {
      const int S = 84; const double drive = unit / b.gain * std::min(1., b.gain) * bite * p.snares * (1 - .55 * r * r) * (onHoop ? .8 : .6);
      for (int i = 0; i < S; i++) {
        const double u = (i + rnd()) / S, f = 900 * std::pow(13, u), tilt = std::exp(-sq((u - (onHoop ? .62 : .5)) / .42)), pan = rnd() - .5, g = drive * .182 * (.35 + tilt) * (.5 + rnd()), phase = rnd() * TAU, delay = .001 + .003 * rnd(), onset = .035 * (.6 + .8 * rnd());
        put(f, 6.9 / (.5625 - .18 * u) * (1 + 2.2 * p.muffle), g * (1 - pan), g * (1 + pan), phase, delay, onset, .35, 4);
      }
    }
  }
  if (!hit.raw && base.note) for (Part &q : parts) { const double g = toned(drum, q.f), h = g * sent(base, q.f); q.L *= g; q.R *= g; q.up *= h; q.round *= h; }
  return { base.glide * p.glide * std::pow(beyond(v, .2), 1.2) * std::min(1.1, .5 + b.gain * .5) * (onHoop ? .1 : 1) / (p.tight * p.tight), b.hold, contact };
}
int pack(const std::vector<Part> &parts, double level, double *o) {      /* through floats, as in the browser */
  for (const Part &q : parts) { const float v[STRIDE] = { (float)q.f, (float)q.alpha, (float)(q.L * level), (float)(q.R * level), (float)q.phase, (float)q.delay, (float)q.onset, (float)q.kind, (float)q.w, (float)(q.up * level), (float)(q.round * level) }; for (float x : v) *o++ = x; } return (int)parts.size();
}

static void answerer(Drum &D) {
  const auto &Z = zeros(); for (const Mode &q : D.modes) if (q.f < 500 && q.hum) {
    const Zero &z = Z[q.z]; const int m = q.m; const double w = TAU * q.f, lev = q.lev * toned(D, q.f), pick = lev * w * std::sqrt(1 + sq(150 / q.f)) * q.near, carry = lev * w * (1 - .55 / (1 + sq(sq(700 / q.f)))) * (1 + 6.2 / (1 + sq(q.f / 400)));
    D.answers.push_back({ q.f, q.alpha, pick * std::cos(m * -.38), pick * std::cos(m * .38), carry * q.up * std::cos(m * 1.1), carry * q.round, std::fabs(TAU * q.hum) / (D.area * z.norm) * D.ref });
  }
}
void answer(const Drum &from, const std::vector<Part> &parts, const Drum &to, const std::vector<Answer> &list, double *out) {
  constexpr double NEAR = .08, ANSWER = 3; const DrumBase &A = BASES[from.p.type], &B = BASES[to.p.type]; const double gap = from.p.type == to.p.type ? .5 : std::sqrt(sq(A.spot[0] - B.spot[0]) + sq(A.spot[1] - B.spot[1]) + .09); const int n = (int)list.size();
  double rest = 0; const auto left = [](const Part &q) { return (q.L * q.L + q.R * q.R) * std::exp(-.3 * q.alpha); }; for (const Part &q : parts) if (q.mode >= 0) rest += left(q);
  for (int i = 0; i < n; i++) {
    const Answer &y = list[i]; double e = 0, c = 0;
    for (const Part &q : parts) if (q.mode >= 0) {
      if (q.f < 700) { const double p = RHO / (4 * PI) * TAU * q.f * TAU * from.modes[q.mode].hum * q.g / from.ref; e += sq(p * y.take * ANSWER / gap) / (sq(q.alpha + y.alpha) + sq(TAU * (q.f - y.f))); }
      if (std::fabs(q.f - y.f) < 9 && q.alpha < 1.5 * y.alpha && y.alpha < 1.5 * q.alpha) c += left(q);
    }
    out[i] = (float)std::sqrt(e); if (c < .2 * rest) continue; const double own = y.L * y.L + y.R * y.R, most = NEAR * std::sqrt(c / (own ? own : 1)); if (out[i] > most) out[i] = (float)most;
  }
  double own = 0, back = 0; for (const Part &q : parts) if (q.mode >= 0) own += q.L * q.L + q.R * q.R; for (int i = 0; i < n; i++) back += (list[i].L * list[i].L + list[i].R * list[i].R) * out[i] * out[i];
  const double fit = std::min(1., .23 * std::sqrt(own / (back ? back : 1))); if (fit < 1) for (int i = 0; i < n; i++) out[i] = (float)(out[i] * fit);
}
}
