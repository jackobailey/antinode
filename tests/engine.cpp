/* The sound engine by itself: what must hold when things are changed while they ring. */
#include "../engine/player.h"
#include <cmath>
#include <cstdio>
using namespace antinode;
static int bad = 0; static void check(bool ok, const char *what, double a, double b) { printf("%s %s (%.2f, %.2f)\n", ok ? "ok " : "BAD", what, a, b); bad += !ok; }
static double db(double x) { return 20 * std::log10(x + 1e-12); }
struct Rig {
  Kit kit; Filters f; Player p; Rig(int k = 0) { kit.load(k); f.make(48000); p.begin(48000); p.chance(99); p.master = false; wear(); } void wear() { delete p.wear(new Shot(*kit.shot(f))); }
  double peak(double ms) { double t = 0; for (int i = 0; i < ms * 48 / 64; i++) { p.step(); for (int j = 0; j < 64; j++) t = std::max(t, (double)std::fabs(p.left()[j])); } return t; }
  int row(int type, bool drum, double open = -1) { for (size_t i = 0; i < kit.rows.size(); i++) if (kit.rows[i].drum == drum && kit.rows[i].type() == type && (open < 0 || std::fabs(kit.rows[i].c.open - open) < .3)) return (int)i; return -1; }
  double answer(int i) { uint64_t ch[MOST]; float how[MOST]; const int n = p.glow(ch, how); for (int k = 0; k < n; k++) if (ch[k] == kit.rows[i].ch) return how[k]; return 0; }
};
int main() {
  { Rig a, b; const int h = a.row(HAT, false, 0); a.kit.rows[h].level = .9; a.wear(); a.p.hit(h, .9, .7, .75); a.peak(3000); a.kit.rows[h].level = .09; a.wear(); a.p.hit(h, .9, .7, .75); b.kit.rows[h].level = .09; b.wear(); b.p.hit(h, .9, .7, .75); const double x = db(a.peak(5)), y = db(b.peak(5)); check(std::fabs(x - y) < 4, "a cymbal turned down starts its next stroke at the new level", x, y); }
  { Rig a; a.kit.S.ring = 1; a.wear(); const int t = a.row(TOM, true), s = a.row(SNARE, true); double least = 1, most = 0; for (int n = 1; n <= 30; n++) { for (int k = 0; k <= n % 7; k++) { a.kit.rows[t].d.tight *= (n + k) % 2 ? .99 : 1.0101; a.kit.rows[t].stale = true; a.wear(); a.peak(2); } a.p.hit(s, .15, .7, 1); a.peak(150); const double v = a.answer(t); least = std::min(least, v); most = std::max(most, v); a.peak(1500); } check(least > .8 * most && most > .2, "a drum goes on answering the others however often it is changed", least, most); }
  { Rig a; const int h = a.row(HAT, false, .7); a.p.hit(h, .9, .7, .9); a.peak(80); const double was = db(a.peak(15)); a.kit.rows[h].c.open = 0; a.kit.rows[h].stale = true; a.wear(); const double now = db(a.peak(15)), later = db(a.peak(60)); check(now < was + 1.5 && later < was - 1, "closing a ringing hi-hat does not make it louder", was, now); }
  { Rig a; const int c = a.row(CRASH, false); a.p.hit(c, .95, .7, .9); a.peak(300); const double was = db(a.peak(20)); a.kit.load(3); a.wear(); a.peak(20); const double soon = db(a.peak(20)); a.peak(600); const double end = db(a.peak(20)); check(soon > was - 20 && end < was - 60, "a cymbal taken away fades instead of stopping dead", soon - was, end - was); }
  { Rig a; for (int i = 0; i < 400; i++) { a.kit.load(i % 20); a.wear(); for (size_t k = 0; k < a.kit.rows.size(); k++) a.p.hit((int)k, .3, .7, .8); a.peak(3); } a.peak(3000); const double mb = a.p.synth().memory() / 1048576.; check(mb < 40, "four hundred kits one after another, all ringing, stay within its memory", mb, 40); }
  /* two quick hits on a drum: the old ring and the new one must not beat against each other, which sounds as if the note went out and came back */
  for (int k = 0; k < 18; k++) for (int type : { TOM, FLOOR, KICK }) { Rig a(k); const int t = a.row(type, true); if (t < 0) continue; double most = 0; for (double gap : { 70., 100., 125., 160. }) { a.p.hit(t, .4, .7, .9); a.peak(gap); a.p.hit(t, .4, .7, .9); a.peak(35); double low = 99; for (int i = 0; i < 20; i++) { const double now = db(a.peak(20)); if (now < -50) break; low = std::min(low, now); most = std::max(most, now - low); } a.peak(2500); } check(most < 4, (std::string("two quick hits do not swell afterwards: kit ") + std::to_string(k) + ", drum " + std::to_string(type)).c_str(), most, 4); }
  /* files that no knob could have made */
  { Rig a; Json j = a.kit.state(); for (auto &p : j.all) if (p.first == "rows") for (Json &w : p.second.list) for (auto &q : w.all) if (q.first == "sound" && q.second["cymbal"]) q.second.put("size", 100.).put("thick", .2); size_t most = 0; const bool ok = a.kit.restore(j, false); a.wear(); for (const Row &w : a.kit.rows) if (w.cm) most = std::max(most, w.cm->modes.size()); for (size_t k = 0; k < a.kit.rows.size(); k++) a.p.hit((int)k, .5, .7, 1); const double x = a.peak(200); check(ok && most <= 1024 && x > .01 && x < 50, "a file with a cymbal a metre wide does no harm", (double)most, x); CymbalSound big; big.type = CRASH; big.size = 100; big.thick = .2; check(buildCymbal(big)->modes.size() <= 1024, "nor does one that gets past", 0, 0); }
  /* a place worked out just before the cymbal changed */
  { Rig a; const int c = a.row(CRASH, false); Sitting old = a.kit.rows[c].at->at[0]; a.kit.rows[c].c.size = 60; a.kit.rows[c].c.thick = .6; a.kit.rows[c].stale = true; a.wear(); a.p.hit(c, .5, .7, .8, &old); const double x = a.peak(100); check(x > .001 && x < 5, "nor a hit meant for the cymbal it was a moment ago", x, 0); }
  printf(bad ? "%d BAD\n" : "all well\n", bad); return bad != 0;
}
