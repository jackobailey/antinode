/* Cymbal physics, moved over from cymbal-model.js line by line. Read that one for why anything is as it is. */
#pragma once
#include "maths.h"
#include <memory>
#include <vector>
namespace antinode {
enum CymbalType { HAT, CRASH, RIDE, SPLASH, CHINA, CYMBALS };
constexpr int NB = 14, OCTAVES = 7, COMBED = 7, ECHOES = 16;         /* COMBED: from this band up, comb filters take over from sines */
constexpr double CUP = .2;                                          /* how far out the bell reaches, on a cymbal whose bell is as it was made */
extern const double BAND[NB];                                        /* band centres, octaves above 1 kHz */
struct CymbalSound { int type = CRASH; double size = 45, thick = 1, bell = 1, open = 0, rivets = 0, tape = 0, bloom = 1, bands[OCTAVES], force = .75, decay = 1, release = 20; CymbalSound() { for (double &b : bands) b = 1; } };
struct Fit { double W[NB], a[NB], k, p, g, til, s, rise, stick[3]; };
struct CymbalBase { const char *id, *name; double d, law[4], hit, split; std::vector<Fit> fit; const double (*zones)[NB]; const double *lift; };
const CymbalBase &cymbalBase(int type);
struct Pattern { int m, n, band; double f, axis, turn, odd, x, expo, rough; bool twin, exact; };
struct Cymbal {
  CymbalSound p; double law[4], main, slide, k, pow, skip, up[NB], rattle, ring, crowd, D[ECHOES], w[NB], a[NB], lo, hi; Fit fit;
  std::vector<Pattern> modes; std::vector<double> fades, gl, gr;
};
std::shared_ptr<const Cymbal> buildCymbal(const CymbalSound &);
struct CymbalPlace { double r = -1; std::vector<double> h; };
void placeOn(double r, const Cymbal &, CymbalPlace &);
struct Tick { double f, alpha, L, R; };
constexpr int TICKS = 27, MOST_MODES = 1024;
struct Crash { double E[NB], keep; Tick tap[TICKS]; };
/* amp: how far each sine is to swing, one for each pattern. foot: no stick, but the two halves of a hi-hat clapped together. */
void strike(const Cymbal &, double r, double angle, double force, uint64_t seed, const CymbalPlace &, double *amp, Crash &, bool foot = false);
double height(int m, int n, double r);
}
