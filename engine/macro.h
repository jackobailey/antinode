/* Macros are host knobs. A mapping is a source, a destination, and an amount from -1 to 1.
   The kit keeps the base of every knob; the sound hears the base plus source times amount, clipped to the knob. */
#pragma once
#include "json.h"
#include <string>
#include <vector>
namespace antinode {
class Kit;
constexpr int MACROS = 8, MACRO = 3000, MAPS = 128, LFOS = 2, ADSRS = 2, SRC = 4000;
constexpr int MIDI_AT = 128, MIDI_BEND = 129;                         /* after the 128 controllers, as VST counts them */
constexpr int KIT_CHOICE_MACRO = 90;
inline int macroKnob(int i) { return MACRO + i; }
inline bool isMacro(int k) { return k >= MACRO && k < MACRO + MACROS; }
inline int macroOf(int k) { return isMacro(k) ? k - MACRO : -1; }
enum { LFO_RATE, LFO_MORPH };                                         /* the knobs of an LFO that a mapping can move */
enum { ADSR_A, ADSR_D, ADSR_S, ADSR_R };
inline int lfoKnob(int i, int n) { return SRC + i * 2 + n; }
inline int adsrKnob(int pad, int env, int n) { return SRC + 10 + pad * 8 + env * 4 + n; }
inline bool isLfoKnob(int k) { return k >= SRC && k < SRC + LFOS * 2; }
inline bool isAdsrKnob(int k) { return k >= SRC + 10 && k < SRC + 10 + 12 * 8; }
inline bool isSrcKnob(int k) { return isLfoKnob(k) || isAdsrKnob(k); }

enum MacroIn { IN_NONE, IN_MACRO, IN_KNOB, IN_CC, IN_AT, IN_POLY, IN_BEND, IN_VEL, IN_LFO, IN_ADSR, IN_RAND };
enum LfoShape { LFO_SINE, LFO_TRI, LFO_SAW, LFO_DOWN, LFO_SQUARE, LFO_RANDOM, LFO_GLIDER };
struct Macro { std::string name; double value = 0; };                 /* value: how far the host's own knob for this macro is turned, 0 to 1 */
struct Mod {
  int kind = IN_MACRO, id = 0; uint64_t body = 0;                    /* source: a macro, a MIDI control, an LFO, an envelope or a random. body: the piece a velocity, a hand, an envelope or a random is about. 0: any */
  int knob = -1; double amount = 1;                                  /* destination, and how far the source moves it, -1 to 1 */
};
struct LfoSet { bool sync = false, retrig = false; double rate = 1, morph = 0; int shape = LFO_SINE; };      /* rate: hertz when free, a division when synced. morph: how far the wave is bent, -1 to 1 */
struct AdsrSet { double a = .001, d = .12, s = .7, r = .25; };       /* seconds, and sustain from 0 to 1 */
struct BodyAdsr { uint64_t ch = 0; AdsrSet env[ADSRS]; };
struct MacroBook { Macro macros[MACROS]; std::vector<Mod> mods; LfoSet lfos[LFOS]; std::vector<BodyAdsr> adsrs; };
struct MacroLive {                                                    /* what the mappings listen to, as the sound last heard it */
  float knob[MACROS] = {}; float cc[128] = {}; float at = 0, bend = .5; float vel[12] = {}; float poly[12] = {};
  float lfo[LFOS] = {}; float adsr[12][ADSRS] = {}; float rand[12] = {};
};
enum { ADSR_IDLE, ADSR_ATTACK, ADSR_DECAY, ADSR_SUSTAIN, ADSR_RELEASE };
struct AdsrRun { int stage = ADSR_IDLE; double level = 0; };
struct ModRun {                                                       /* what the sound's thread keeps for the LFOs, the envelopes and the randoms */
  double phase[LFOS] = {}, raw[LFOS] = {}, off[LFOS] = {}; int cycle[LFOS] = {}; float older[LFOS] = { .5f, .5f }, prev[LFOS] = { .5f, .5f }, hold[LFOS] = { .5f, .5f }, next[LFOS] = { .5f, .5f };
  AdsrRun env[12][ADSRS]; bool gate[12] = {}; float rand[12] = {}; uint32_t luck = 1;
};

void macrosClear(MacroBook &);
void macrosRead(const Json &, MacroBook &);                           /* the song: macros, maps, LFOs and envelopes. An older song that kept curves on each macro still opens */
Json macrosWrite(const MacroBook &);
Json mapsWrite(const MacroBook &);
Json lfosWrite(const MacroBook &);
Json adsrsWrite(const MacroBook &);
std::string mapsMidiKey(const MacroBook &);                           /* which MIDI controls the mappings listen to, so a change of amount or of a macro's place is not a new assignment */
bool macrosIdle(const MacroBook &);
bool macrosNeedMidi(const MacroBook &, int ctrl);                      /* ctrl: 0-127, MIDI_AT, MIDI_BEND */
bool macrosNeedVel(const MacroBook &);
bool macrosNeedFollow(const MacroBook &);                              /* a live source mapped to a knob that is not taken at the hit */
bool perHit(int knob);                                                /* what a hit can take at once: force, place, decay, release, and a drum's wires, damp and drop */
double heardLevel(const MacroBook &, const MacroLive &, const uint64_t *ch, int rows, int row, bool drum, double base);      /* the body's level now, with every mapping on it */
void heardMods(const MacroBook &, const MacroLive &, const uint64_t *ch, int rows, LfoSet *lfos, AdsrSet env[][ADSRS]);      /* the LFOs and envelopes as the mappings leave them */
int rowOf(const Kit &, uint64_t ch);
const AdsrSet &adsrOf(const MacroBook &, uint64_t ch, int i);
void mapsFollow(MacroBook &, const uint64_t *was, int nwas, const uint64_t *now, int nnow);      /* a kit change gives every piece a new number: velocity still belongs to the pad it was on */
double lfoHz(const LfoSet &, double tempo);
double lfoOut(const LfoSet &, double phase, float prev, float hold, float next);      /* the LFO as it stands, after its shape has bent the wave */
void tickLfos(ModRun &, const LfoSet *, double dt, double tempo, double ppq, bool lock);
void retrigLfos(ModRun &, const LfoSet *, double ppq, bool lock);       /* a hit starts a retriggering LFO again */
void tickAdsrs(ModRun &, const AdsrSet env[][ADSRS], double dt);
void gateAdsr(ModRun &, int row, bool on);
void drawRand(ModRun &, int row);
void fillSources(MacroLive &, const ModRun &);
/* Every mapping, including the last velocity of each piece. Model knobs such as tension take this on the next shot. */
void applyMacros(Kit &, const MacroBook &, const MacroLive &);
/* Offsets for one hit, in knob space, added to the values already on the shot. */
void hitMacros(const MacroBook &, const MacroLive &, const uint64_t *ch, int rows, int row, double velocity, double *add, int n);
void hitHeard(bool drum, double force, double level, double decay, double release, double r, double a, double snares, double muffle, double glide, const double *add, int n, int row, double &oforce, double &olevel, double &odecay, double &orelease, double &or_, double &oa, double &osnares, double &omuffle, double &oglide, bool &place, bool &way);
}
