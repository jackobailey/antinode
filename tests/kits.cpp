/* The same hits through the plugin's engine: does it make the same sound as the first one? kits <folder from tests/kits.js> */
#include "../engine/player.h"
#include <cstdio>
#include <fstream>
#include <string>
using namespace antinode;
int main(int, char **argv) {
  int bad = 0; for (int k = 0; k < (int)presets().size(); k++) {
    const std::string at = std::string(argv[1]) + "/" + std::to_string(k); std::ifstream in(at + ".txt"); std::string id; double rate, spill; int n, hits; in >> id >> rate >> spill >> n >> hits; struct H { int b, row; double r, a, f; }; std::vector<H> list(hits); for (H &h : list) in >> h.b >> h.row >> h.r >> h.a >> h.f;
    std::vector<float> want(n * 128); std::ifstream raw(at + ".raw", std::ios::binary); raw.read((char *)want.data(), want.size() * 4);
    Filters F; F.make(rate); Kit kit; if (presets()[k].id != id) { printf("BAD order: %s\n", id.c_str()); return 1; } kit.load(k); kit.S.ring = spill; auto *play = new Player; play->begin(rate); play->master = false; play->wear(new Shot(*kit.shot(F))); auto *echo = new Echo; tailOf(kit.house(), rate, echo->l, echo->r); play->hang(echo);
    std::vector<std::pair<int, int>> gone; size_t e = 0, g = 0; double pk = 0, err = 0, sum = 0, top = 0;
    for (int b = 0; b < n; b++) {
      while (e < list.size() && list[e].b == b) { const H &h = list[e++]; const Seen &w = play->shot()->rows[h.row]; Sitting s; if (w.drum) placeOn(h.r, s.drum); else placeOn(h.r, *w.cm, s.cymbal); const int q = play->hit(h.row, h.r, h.a, h.f, &s); if (q) gone.push_back({ b + (int)std::floor(.09 * rate / 64), q }); }
      while (g < gone.size() && gone[g].first <= b) play->letGo(gone[g++].second);
      play->step(); for (int i = 0; i < 64; i++) for (int c = 0; c < 2; c++) { const double x = want[(b * 64 + i) * 2 + c], d = std::fabs(x - (c ? play->right() : play->left())[i]); if (!(d <= pk)) pk = d; err += d * d; sum += x * x; top = std::max(top, std::fabs(x)); }
    }
    const auto db = [](double v) { return 20 * std::log10(v + 1e-12); }; const bool ok = pk < 3e-5; bad += !ok; printf("%s %-10s %g Hz spill %g: %3d hits, loudest %.0f dB, furthest off %.0f dB, on average %.0f dB below the sound. %.1f MB\n", ok ? "ok " : "BAD", id.c_str(), rate, spill, hits, db(top), db(pk), db(std::sqrt(err / sum)), play->synth().memory() / 1048576.); delete play;
  }
  printf(bad ? "%d BAD\n" : "all the same\n", bad); return bad != 0;
}
