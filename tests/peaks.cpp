/* What each kind of hit costs at the moment it lands, in thousandths of a millisecond: working it out, and then the first step of sound. The middle one of many, so that other programs do not count. */
#include "../engine/player.h"
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <vector>
using namespace antinode; using Clock = std::chrono::steady_clock; static double us(Clock::time_point a) { return std::chrono::duration<double, std::micro>(Clock::now() - a).count(); }
int main() {
  for (int k : { 0, 8, 16 }) { Filters F; F.make(48000); Kit kit; kit.load(k); for (double ring : { 0., .6 }) { kit.S.ring = ring; auto p = std::make_unique<Player>(); p->begin(48000); p->wear(new Shot(*kit.shot(F))); auto *e = new Echo; tailOf(kit.house(), 48000, e->l, e->r); p->hang(e); for (int i = 0; i < 2000; i++) p->step(); printf("%s, spill %g\n", presets()[k].id.c_str(), ring); std::vector<int> seen;
    for (size_t i = 0; i < kit.rows.size(); i++) { const Row &w = kit.rows[i]; const int t = w.type() + (w.drum ? 0 : 100); if (std::count(seen.begin(), seen.end(), t)) continue; seen.push_back(t); std::vector<double> a, b, c; for (int n = 0; n < 41; n++) { auto q = Clock::now(); p->hit((int)i, w.r, w.a, .8); a.push_back(us(q)); q = Clock::now(); p->step(); b.push_back(us(q)); for (int j = 0; j < 60; j++) { q = Clock::now(); p->step(); c.push_back(us(q)); } } const auto mid = [](std::vector<double> &v) { std::sort(v.begin(), v.end()); return v[v.size() / 2]; }; printf("  %-8s hit %6.1f (longest %6.1f)   first step %6.1f   later steps %5.1f   of %.0f\n", w.typeId(), mid(a), a.back(), mid(b), mid(c), 64 / .048); } } }
}
