/* Drum physics, moved over from drum-model.js line by line. Read that one for why anything is as it is: here are only the sums. */
#pragma once
#include "maths.h"
#include <memory>
#include <vector>
namespace antinode {
enum DrumType { SNARE, TOM, FLOOR, KICK, TIMP, CONGA, FRAME, DRUMS };
constexpr int KEYS = 12, STRIDE = 11;                                /* patterns with a knob of their own, and numbers the synthesizer takes for each sine */
struct Zero { int m, n; double j, slope, norm, axis, split, sign, half; };
const std::vector<Zero> &zeros();
struct Ring { double f, g, t; };
struct Beater { double contact, order, patch, click, tap, lo, hi, len, gain, hold, scatter; std::vector<Ring> own; };
struct DrumBase {
  const char *id, *name; int beater; double d, depth, sigma, c; int heads; double sigma2, c2; char body; /* s shell, c closed, o open */
  double b0, b1, low[2], glide, snares, hit; std::vector<Ring> shell; double spot[2], reach, lift = 1, feel = 1, note = 0, desk[9] = { 0 }, touch = 0, gel = 0, send[4] = { 0 };
};
const DrumBase &drumBase(int type);
const Beater &beaterOf(int type);
struct DrumSound { int type = TOM; double size = 30, depth = 20, tight = 1, muffle = 0, snares = 0, glide = 1, levels[KEYS], force = .75, decay = 1, release = 6; DrumSound() { for (double &l : levels) l = 1; } };
struct Mode { int z, m, n, pair; double j, f, u1, hum, near, up, round, alpha, rad, wide, lev; };
struct Part { double f, alpha, L, R, up, round, phase, delay, onset, sus, w, g; int kind, mode; };      /* mode: which of the drum's patterns, or -1 */
/* What a drum's low patterns do when another drum is hit. */
struct Answer { double f, alpha, L, R, up, round, take; };
struct Hit { double r, angle, force; uint32_t seed; bool raw = false; };
struct Struck { double glide, hold, contact; };
struct Drum {
  DrumSound p; double a, L, area, ref = 1, top = 0; std::vector<Mode> modes; int main = -1; std::vector<Answer> answers;
  double mainF() const { return main < 0 ? 0 : modes[main].f; }
};
std::shared_ptr<const Drum> buildDrum(const DrumSound &);
/* How far each pattern swings at one distance from the middle. Worked out once for a place, and used for every hit there. */
struct DrumPlace { double r = -1; std::vector<double> by; };
void placeOn(double r, DrumPlace &);
/* Adds the hit's sines to parts. Asks for no memory if parts has room for MOST_PARTS. */
constexpr int MOST_PARTS = 700;
Struck strike(const Drum &, const Hit &, const DrumPlace &, std::vector<Part> &parts, double snares = -1, double muffle = -1, double glide = -1);      /* below 0: as the drum is set. A hit may take other wires, damp or drop without a new model */
int pack(const std::vector<Part> &, double level, double *out);      /* into the form the synthesizer takes. Returns how many */
/* How far one hit sets another drum's patterns swinging: one number for each of that drum's answers, into out. */
void answer(const Drum &from, const std::vector<Part> &parts, const Drum &to, const std::vector<Answer> &list, double *out);
}
