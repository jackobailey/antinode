/* What the plugin costs: a busy beat, as a share of one processor core, and memory. */
#include "../plugin/desk.h"
#include <chrono>
#include <cstdio>
#include <cstring>
#include <fstream>
using namespace antinode; using Clock = std::chrono::steady_clock;
static double mb() { std::ifstream f("/proc/self/smaps_rollup"); std::string w; double kb = 0; while (f >> w) if (w == "Private_Dirty:") { f >> kb; break; } return kb / 1024; }
static void beat(std::vector<Desk *> d, double rate, double secs, const char *what, int block = 128) {
  std::vector<float> l(block), r(block); double worst = 0, sum = 0; const int step = (int)(rate / 8); long t = 0; int k = 0; const long n = (long)(secs * rate); while (t < n) { Note q[8]; int c = 0; while ((long)k * step < t + block) { const int at = (int)((long)k * step - t); if (k % 2 == 0) q[c++] = { at, 42, .8 }; if (k % 8 == 0) q[c++] = { at, 36, .9 }; if (k % 8 == 4) q[c++] = { at, 38, .9 }; if (k % 16 == 15) q[c++] = { at, 48, .8 }; if (k % 32 == 0) q[c++] = { at, 49, .9 }; k++; } const auto a = Clock::now(); for (Desk *p : d) p->play(l.data(), r.data(), block, q, c); const double s = std::chrono::duration<double>(Clock::now() - a).count(); sum += s; worst = std::max(worst, s); t += block; }
  printf("%-34s %5.2f%% of a core on average, the worst block %4.1f%% of its time\n", what, 100 * sum / (n / rate), 100 * worst / (block / rate));
}
int main() {
  Store::one().folder = "/nonexistent"; const double m0 = mb(); Desk a; a.activate(48000); beat({ &a }, 48000, 4, "warming up"); beat({ &a }, 48000, 20, "rock"); a.turnFromHost(SPILL, .6); std::this_thread::sleep_for(std::chrono::milliseconds(50)); beat({ &a }, 48000, 20, "rock, spill at 60%"); printf("memory: %.1f MB\n", mb() - m0);
  for (int i : { 8, 16, 12 }) { Desk b; b.activate(48000); b.turnFromHost(KIT_CHOICE, i / 19.); std::this_thread::sleep_for(std::chrono::milliseconds(50)); beat({ &b }, 48000, 15, presets()[i].id.c_str()); } { Desk b; b.activate(96000); beat({ &b }, 96000, 15, "rock in a 96 kHz song", 256); } { Desk b; b.activate(44100); beat({ &b }, 44100, 15, "rock in blocks of 32", 32); }
  { const double m = mb(); std::vector<std::unique_ptr<Desk>> all; std::vector<Desk *> p; for (int i = 0; i < 16; i++) { all.push_back(std::make_unique<Desk>()); all.back()->activate(48000); p.push_back(all.back().get()); } beat(p, 48000, 6, "sixteen at once"); printf("memory: %.1f MB for all sixteen\n", mb() - m); }
  { Desk b; b.activate(48000); std::vector<float> l(128), r(128); Note q{ 0, 36, .9 }; b.play(l.data(), r.data(), 128, &q, 1); for (int i = 0; i < 48000 * 14 / 128; i++) b.play(l.data(), r.data(), 128, nullptr, 0); const auto t = Clock::now(); for (int i = 0; i < 48000 * 60 / 128; i++) b.play(l.data(), r.data(), 128, nullptr, 0); printf("a silent minute: %.4f%% of a core\n", std::chrono::duration<double>(Clock::now() - t).count() / 60 * 100); }
}
