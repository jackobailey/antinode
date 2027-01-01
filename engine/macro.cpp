#include "macro.h"
#include "kit.h"
#include "maths.h"
#include <algorithm>
#include <cmath>
#include <cstring>
namespace antinode {
static const char *kindName(int k) {
  static const char *const N[] = { "", "macro", "knob", "cc", "at", "poly", "bend", "vel", "lfo", "adsr", "rand" }; return k >= 0 && k <= IN_RAND ? N[k] : "";
}
static int kindOf(const std::string &s) {
  static const char *const N[] = { "", "macro", "knob", "cc", "at", "poly", "bend", "vel", "lfo", "adsr", "rand" }; for (int i = 1; i <= IN_RAND; i++) if (s == N[i]) return i; return IN_NONE;
}
static const char *shapeName(int s) { static const char *const N[] = { "sine", "triangle", "saw", "down", "square", "random", "glider" }; return s >= 0 && s <= LFO_GLIDER ? N[s] : "sine"; }
static int shapeOf(const std::string &s) { static const char *const N[] = { "sine", "triangle", "saw", "down", "square", "random", "glider" }; for (int i = 0; i <= LFO_GLIDER; i++) if (s == N[i]) return i; return LFO_SINE; }
static double curveEnd(const Json &j) {                               /* an older mapping: how far its curve went from rest */
  if (!j.is(Json::LIST) || (int)j.list.size() < 2) return 1;
  const double y0 = j.list[0].is(Json::LIST) && j.list[0].list.size() > 1 ? j.list[0][1].in(-1, 1, 0) : 0;
  const double y1 = j.list.back().is(Json::LIST) && j.list.back().list.size() > 1 ? j.list.back()[1].in(-1, 1, 1) : 1;
  return clamp(y1 - y0, -1, 1);
}
static bool liveSrc(int kind) { return kind == IN_LFO || kind == IN_ADSR || kind == IN_RAND; }
static bool takeMod(MacroBook &b, int kind, int id, uint64_t body, int knob, double amount) {
  if ((int)b.mods.size() >= MAPS || knob < 0 || knob == KIT_CHOICE_MACRO || isMacro(knob) || knob > 4200) return false;
  if (kind == IN_MACRO) { if (id < 0 || id >= MACROS) return false; }
  else if (kind == IN_CC) { if (id < 0 || id > 127) return false; }
  else if (kind == IN_LFO || kind == IN_ADSR) { if (id < 0 || id >= (kind == IN_LFO ? LFOS : ADSRS)) return false; }
  else if (kind == IN_RAND) { id = 0; }
  else if (kind != IN_AT && kind != IN_BEND && kind != IN_POLY && kind != IN_VEL) return false;
  Mod m; m.kind = kind; m.id = id; m.body = body; m.knob = knob; m.amount = clamp(amount, -1, 1); b.mods.push_back(m); return true;
}
static void readLfo(const Json &j, LfoSet &o) {
  o.sync = j["sync"].num != 0; o.retrig = j["retrig"].num != 0; o.morph = j["morph"].in(-1, 1, 0);
  o.shape = j["shape"].is(Json::TEXT) ? shapeOf(j["shape"].str) : (int)j["shape"].in(0, LFO_GLIDER, LFO_SINE);
  o.rate = o.sync ? j["rate"].in(0, 7, 2) : j["rate"].in(.05, 20, 1);
}
static void readAdsr(const Json &j, AdsrSet &o) {
  o.a = j["a"].in(.001, 8, .001); o.d = j["d"].in(.001, 8, .12); o.s = j["s"].in(0, 1, .7); o.r = j["r"].in(.001, 8, .25);
}
void macrosClear(MacroBook &b) {
  b.mods.clear(); b.adsrs.clear(); for (int i = 0; i < MACROS; i++) { b.macros[i] = Macro{}; b.macros[i].name = "Macro " + std::to_string(i + 1); }
  for (int i = 0; i < LFOS; i++) b.lfos[i] = LfoSet{};
}
void macrosRead(const Json &j, MacroBook &b) {
  macrosClear(b); if (!j.is(Json::THING) && !j.is(Json::LIST)) return;
  const Json &macros = j.is(Json::LIST) ? j : j["macros"], &maps = j.is(Json::THING) ? j["maps"] : Json();
  if (macros.is(Json::LIST)) for (int i = 0; i < MACROS && i < (int)macros.list.size(); i++) {
    const Json &m = macros.list[i]; if (m["name"].is(Json::TEXT) && !m["name"].str.empty()) b.macros[i].name = m["name"].str.substr(0, 15);
    b.macros[i].value = m["value"].in(0, 1, 0);
  }
  if (j.is(Json::THING) && j["lfos"].is(Json::LIST)) for (int i = 0; i < LFOS && i < (int)j["lfos"].list.size(); i++) readLfo(j["lfos"].list[i], b.lfos[i]);
  if (j.is(Json::THING) && j["adsrs"].is(Json::LIST)) for (const Json &o : j["adsrs"].list) {
    BodyAdsr w; w.ch = (uint64_t)o["ch"].in(0, 1e15, 0); if (!w.ch) continue;
    if (o["env"].is(Json::LIST)) for (int i = 0; i < ADSRS && i < (int)o["env"].list.size(); i++) readAdsr(o["env"].list[i], w.env[i]);
    b.adsrs.push_back(w);
  }
  if (maps.is(Json::LIST)) {
    for (const Json &o : maps.list) {
      const Json &src = o["src"].is(Json::THING) ? o["src"] : o["in"]; int kind = kindOf(src["kind"].str); int id = (int)src["id"].in(0, 4096, 0);
      if (kind == IN_KNOB || kind == IN_NONE) { kind = IN_MACRO; id = 0; }
      takeMod(b, kind, id, (uint64_t)src["body"].in(0, 1e15, 0), (int)o["knob"].in(-1, 4200, -1), o["amount"].in(-1, 1, 1));
    }
    return;
  }
  if (!macros.is(Json::LIST)) return;                                 /* a song from when each macro kept its own input and a curve on every destination */
  for (int i = 0; i < MACROS && i < (int)macros.list.size(); i++) {
    const Json &m = macros.list[i], &in = m["in"]; int kind = kindOf(in["kind"].str); int id = (int)in["id"].in(0, 4096, 0); const uint64_t body = (uint64_t)in["body"].in(0, 1e15, 0);
    if (kind == IN_MACRO || kind == IN_KNOB || kind == IN_NONE) { kind = IN_MACRO; id = i; }
    for (const Json &o : m["outs"].list) takeMod(b, kind, id, body, (int)o["knob"].in(-1, 4200, -1), o["amount"].is(Json::NUMBER) ? o["amount"].in(-1, 1, 1) : curveEnd(o["curve"]));
  }
}
Json macrosWrite(const MacroBook &b) {
  Json l = Json::array(); for (int i = 0; i < MACROS; i++) { Json m = Json::thing(); m.put("name", b.macros[i].name).put("value", b.macros[i].value); l.add(m); } return l;
}
Json mapsWrite(const MacroBook &b) {
  Json l = Json::array(); for (const Mod &o : b.mods) {
    Json m = Json::thing(), src = Json::thing(); src.put("kind", kindName(o.kind)).put("id", o.id); if (o.body) src.put("body", (double)o.body);
    m.put("src", src).put("knob", o.knob).put("amount", o.amount); l.add(m);
  } return l;
}
Json lfosWrite(const MacroBook &b) {
  Json l = Json::array(); for (int i = 0; i < LFOS; i++) { Json m = Json::thing(); m.put("sync", b.lfos[i].sync).put("retrig", b.lfos[i].retrig).put("rate", b.lfos[i].rate).put("shape", shapeName(b.lfos[i].shape)).put("morph", b.lfos[i].morph); l.add(m); } return l;
}
Json adsrsWrite(const MacroBook &b) {
  Json l = Json::array(); for (const BodyAdsr &w : b.adsrs) {
    Json o = Json::thing(), env = Json::array(); o.put("ch", (double)w.ch);
    for (int i = 0; i < ADSRS; i++) { Json e = Json::thing(); e.put("a", w.env[i].a).put("d", w.env[i].d).put("s", w.env[i].s).put("r", w.env[i].r); env.add(e); } o.put("env", env); l.add(o);
  } return l;
}
std::string mapsMidiKey(const MacroBook &b) {
  std::string s; for (const Mod &o : b.mods) if (o.kind == IN_CC || o.kind == IN_AT || o.kind == IN_BEND || o.kind == IN_POLY) { s += kindName(o.kind); s += ':'; s += std::to_string(o.id); s += ':'; s += std::to_string(o.body); s += ';'; } return s;
}
bool macrosIdle(const MacroBook &b) { return b.mods.empty(); }
bool macrosNeedMidi(const MacroBook &b, int ctrl) {
  for (const Mod &o : b.mods) { if (ctrl >= 0 && ctrl < 128 && o.kind == IN_CC && o.id == ctrl) return true; if (ctrl == MIDI_AT && o.kind == IN_AT) return true; if (ctrl == MIDI_BEND && o.kind == IN_BEND) return true; } return false;
}
bool macrosNeedVel(const MacroBook &b) { for (const Mod &o : b.mods) if (o.kind == IN_VEL || o.kind == IN_POLY) return true; return false; }
bool macrosNeedFollow(const MacroBook &b) { for (const Mod &o : b.mods) if (liveSrc(o.kind) && !perHit(o.knob) && !isSrcKnob(o.knob)) return true; return false; }
bool perHit(int k) { if (isSpot(k)) return true; if (!isPad(k)) return false; const int n = (k - PAD) % PAD_STEP; return n == FORCE || n == DECAY || n == LETGO || n == WIRES || n == DAMP || n == DROP; }
int rowOf(const Kit &k, uint64_t ch) { if (!ch) return -1; for (int i = 0; i < (int)k.rows.size(); i++) if (k.rows[i].ch == ch) return i; return -1; }
const AdsrSet &adsrOf(const MacroBook &b, uint64_t ch, int i) {
  static const AdsrSet none; if (i < 0 || i >= ADSRS) return none;
  for (const BodyAdsr &w : b.adsrs) if (w.ch == ch) return w.env[i]; return none;
}
static uint64_t followCh(uint64_t ch, const uint64_t *was, int nwas, const uint64_t *now, int nnow) {
  if (!ch) return 0; for (int i = 0; i < nwas; i++) if (was[i] == ch) return i < nnow ? now[i] : 0; return ch;
}
void mapsFollow(MacroBook &b, const uint64_t *was, int nwas, const uint64_t *now, int nnow) {
  for (Mod &o : b.mods) if ((o.kind == IN_VEL || o.kind == IN_POLY || o.kind == IN_ADSR || o.kind == IN_RAND) && o.body) o.body = followCh(o.body, was, nwas, now, nnow);
  for (BodyAdsr &w : b.adsrs) w.ch = followCh(w.ch, was, nwas, now, nnow);
  b.adsrs.erase(std::remove_if(b.adsrs.begin(), b.adsrs.end(), [](const BodyAdsr &w) { return !w.ch; }), b.adsrs.end());
}

static const double DIV[] = { 4, 2, 1, 2. / 3, .5, 1. / 3, .25, .125 };      /* beats in one cycle, longest first: whole, half, quarter, quarter triplet, eighth, eighth triplet, sixteenth, thirty-second */
double lfoHz(const LfoSet &o, double tempo) {
  if (!o.sync) return clamp(o.rate, .05, 20);
  const int i = (int)clamp(std::floor(o.rate + .5), 0, 7); const double bpm = tempo > 1 ? tempo : 120; return (bpm / 60) / DIV[i];
}
static float roll(uint32_t &luck) { luck = luck * 1664525u + 1013904223u; return (luck >> 8) / 16777216.f; }
static double morphOf(double v, double morph) {
  morph = clamp(morph, -1, 1); v = clamp(v, 0, 1); if (std::fabs(morph) < 1e-4) return v;
  const double x = v * 2 - 1; if (morph > 0) { const double k = 1 + 6 * morph; return .5 + .5 * std::tanh(x * k) / std::tanh(k); }
  return .5 + (v - .5) * (1 + morph);
}
static double sineTri(double phase) { if (phase < .25) return .5 + 2 * phase; if (phase < .75) return 1.5 - 2 * phase; return 2 * phase - 1.5; }
static double triSkew(double phase, double morph) {
  const double p = clamp(.5 + .5 * morph, .02, .98); return phase < p ? phase / p : (1 - phase) / (1 - p);
}
static double squareSlew(double phase, double slew) {
  if (slew < 1e-4) return phase < .5 ? 1 : 0;
  if (phase < slew) return phase / slew; if (phase < .5) return 1;
  if (phase < .5 + slew) return 1 - (phase - .5) / slew; return 0;
}
double lfoOut(const LfoSet &s, double phase, float prev, float hold, float next) {
  phase -= std::floor(phase); if (phase < 0) phase += 1;
  const double m = clamp(s.morph, -1, 1), slew = std::fabs(m);
  if (s.shape == LFO_SINE) { const double sine = .5 + .5 * std::sin(TAU * phase); if (m < 0) return sine + (sineTri(phase) - sine) * (-m); return morphOf(sine, m); }
  if (s.shape == LFO_TRI) return triSkew(phase, m);
  if (s.shape == LFO_SAW) return morphOf(phase, m);
  if (s.shape == LFO_DOWN) return morphOf(1 - phase, m);
  if (s.shape == LFO_SQUARE) return squareSlew(phase, slew * .49);
  if (s.shape == LFO_RANDOM) return slew < 1e-4 || phase >= slew ? hold : prev + (hold - prev) * (phase / slew);
  if (s.shape == LFO_GLIDER) { double t = phase; if (slew > 1e-4) { const double e = t * t * (3 - 2 * t); t += (e - t) * slew; } return hold + (next - hold) * t; }
  return .5 + .5 * std::sin(TAU * phase);
}
static void stepHold(ModRun &r, int i, int steps) {
  if (steps > 8) steps = 8; if (steps < -8) steps = -8;
  for (; steps > 0; steps--) { r.older[i] = r.prev[i]; r.prev[i] = r.hold[i]; r.hold[i] = r.next[i]; r.next[i] = roll(r.luck); }
  for (; steps < 0; steps++) { r.next[i] = r.hold[i]; r.hold[i] = r.prev[i]; r.prev[i] = r.older[i]; r.older[i] = roll(r.luck); }
}
void tickLfos(ModRun &r, const LfoSet *lfos, double dt, double tempo, double ppq, bool lock) {
  for (int i = 0; i < LFOS; i++) {
    const LfoSet &o = lfos[i]; const double hz = lfoHz(o, tempo);
    if (!o.retrig) r.off[i] = 0;
    if (lock && o.sync && ppq >= 0) { const int d = (int)clamp(std::floor(o.rate + .5), 0, 7); r.raw[i] = ppq / DIV[d] + r.off[i]; }
    else r.raw[i] += hz * dt;
    const int c = (int)std::floor(r.raw[i]); stepHold(r, i, c - r.cycle[i]); r.cycle[i] = c;
    r.phase[i] = r.raw[i] - c; if (r.phase[i] < 0) { r.phase[i] += 1; }
  }
}
void retrigLfos(ModRun &r, const LfoSet *lfos, double ppq, bool lock) {
  for (int i = 0; i < LFOS; i++) if (lfos[i].retrig) {
    if (lock && lfos[i].sync && ppq >= 0) { const int d = (int)clamp(std::floor(lfos[i].rate + .5), 0, 7); r.off[i] = -ppq / DIV[d]; }
    else r.off[i] = 0;
    r.raw[i] = r.phase[i] = 0; r.cycle[i] = 0; r.older[i] = r.prev[i]; r.prev[i] = r.hold[i]; r.hold[i] = roll(r.luck); r.next[i] = roll(r.luck);
  }
}
static void stepAdsr(AdsrRun &e, const AdsrSet &s, bool gate, double dt) {
  if (gate && (e.stage == ADSR_IDLE || e.stage == ADSR_RELEASE)) e.stage = ADSR_ATTACK;
  if (!gate && e.stage != ADSR_IDLE && e.stage != ADSR_RELEASE) e.stage = ADSR_RELEASE;
  if (e.stage == ADSR_ATTACK) { e.level += dt / std::max(s.a, .001); if (e.level >= 1) { e.level = 1; e.stage = ADSR_DECAY; } }
  else if (e.stage == ADSR_DECAY) { const double t = dt / std::max(s.d, .001); e.level += (s.s - e.level) * std::min(1., t * 4); if (std::fabs(e.level - s.s) < .002 || t >= 1) { e.level = s.s; e.stage = gate ? ADSR_SUSTAIN : ADSR_RELEASE; } }
  else if (e.stage == ADSR_SUSTAIN) e.level = s.s;
  else if (e.stage == ADSR_RELEASE) { e.level -= dt / std::max(s.r, .001) * std::max(e.level, .001); if (e.level <= 0) { e.level = 0; e.stage = ADSR_IDLE; } }
}
void tickAdsrs(ModRun &r, const AdsrSet env[][ADSRS], double dt) {
  for (int i = 0; i < 12; i++) for (int k = 0; k < ADSRS; k++) stepAdsr(r.env[i][k], env[i][k], r.gate[i], dt);
}
void gateAdsr(ModRun &r, int row, bool on) {
  if (row < 0 || row >= 12) return; r.gate[row] = on; if (on) for (int k = 0; k < ADSRS; k++) r.env[row][k].stage = ADSR_ATTACK;
}
void drawRand(ModRun &r, int row) {
  if (row < 0 || row >= 12) return; r.luck = r.luck * 1664525u + 1013904223u; r.rand[row] = (r.luck >> 8) / 16777216.f;
}
void fillSources(MacroLive &live, const ModRun &r) {
  for (int i = 0; i < 12; i++) { live.rand[i] = r.rand[i]; for (int k = 0; k < ADSRS; k++) live.adsr[i][k] = (float)r.env[i][k].level; }
}

static double sourceOf(const Mod &o, const MacroLive &live, const Kit &kit, int row, bool hit) {
  switch (o.kind) {
    case IN_MACRO: return o.id >= 0 && o.id < MACROS ? live.knob[o.id] : 0;
    case IN_CC: return o.id >= 0 && o.id < 128 ? live.cc[o.id] : 0;
    case IN_AT: return live.at;
    case IN_BEND: return live.bend;
    case IN_POLY: { const int r = o.body ? rowOf(kit, o.body) : row; return r >= 0 && r < MOST ? live.poly[r] : 0; }
    case IN_VEL: { const int r = o.body ? rowOf(kit, o.body) : row; return r >= 0 && r < MOST ? live.vel[r] : 0; }
    case IN_LFO: return o.id >= 0 && o.id < LFOS ? live.lfo[o.id] : 0;
    case IN_ADSR: { const int r = o.body ? rowOf(kit, o.body) : row; return r >= 0 && r < MOST && o.id >= 0 && o.id < ADSRS ? live.adsr[r][o.id] : 0; }
    case IN_RAND: { const int r = o.body ? rowOf(kit, o.body) : row; return r >= 0 && r < MOST ? live.rand[r] : 0; }
    default: return 0;
  }
}
static void addTo(double *off, int k, double d) { if (k >= 0 && k < 1300) off[k] += d; }
void applyMacros(Kit &kit, const MacroBook &b, const MacroLive &live) {
  if (macrosIdle(b)) return; double off[1300] = {};                     /* NODE is 1000, twelve pads of 20: 1240 covers every kit knob */
  for (const Mod &o : b.mods) { if (((o.kind == IN_VEL || o.kind == IN_POLY) || liveSrc(o.kind)) && perHit(o.knob)) continue; addTo(off, o.knob, sourceOf(o, live, kit, -1, false) * o.amount); }
  for (int k = 0; k < 1300; k++) if (off[k] && kit.has(k)) { const double x = clamp(kit.toTurn(k, kit.get(k)) + off[k], 0, 1); kit.set(k, kit.toValue(k, x)); }
}
void hitMacros(const MacroBook &b, const MacroLive &live, const uint64_t *ch, int rows, int row, double velocity, double *add, int n) {
  std::memset(add, 0, n * sizeof(double)); if (row < 0 || row >= rows) return;
  MacroLive now = live; if (row < MOST) now.vel[row] = (float)clamp(velocity, 0, 1);
  const auto bodyRow = [&](uint64_t body) { if (!body) return row; for (int i = 0; i < rows; i++) if (ch[i] == body) return i; return -1; };
  for (const Mod &o : b.mods) {
    if (o.kind == IN_VEL || o.kind == IN_POLY) {
      const int src = bodyRow(o.body); if (src < 0 || src >= MOST) continue;
      const double in = o.kind == IN_VEL ? now.vel[src] : now.poly[src];
      if (o.knob >= 0 && o.knob < n) add[o.knob] += in * o.amount;
    } else if (liveSrc(o.kind) && perHit(o.knob)) {
      double in = 0;
      if (o.kind == IN_LFO) in = o.id >= 0 && o.id < LFOS ? now.lfo[o.id] : 0;
      else { const int src = bodyRow(o.body); if (src < 0 || src >= MOST) continue; in = o.kind == IN_RAND ? now.rand[src] : (o.id >= 0 && o.id < ADSRS ? now.adsr[src][o.id] : 0); }
      if (o.knob >= 0 && o.knob < n) add[o.knob] += in * o.amount;
    }
  }
}
/* The same scales as Kit::toTurn / toValue for the knobs a hit can take. */
static double turnOf(bool drum, int n, double v) {
  if (n == FORCE) return clamp((v - .08) / (2 - .08), 0, 1); if (n == LEVEL) return clamp(v / 1.5, 0, 1); if (n == DECAY) return clamp(std::log(std::max(v, .1) / .1) / std::log(8 / .1), 0, 1);
  if (n == LETGO) return clamp(std::log(std::max(v, .03) / .03) / std::log((drum ? 8. : 20.) / .03), 0, 1); if (n == PLACE) return clamp(v / (drum ? 1.08 : 1), 0, 1); if (n == TOWARDS) { if (v < 0 || v > TAU) v -= TAU * std::floor(v / TAU); return clamp(v / TAU, 0, 1); }
  if (n == WIRES) return drum ? clamp(v / .8, 0, 1) : clamp(v, 0, 1); if (n == DAMP || n == DROP) return n == DROP ? clamp(std::pow(std::max(0., v) / 2.5, 1 / 1.6), 0, 1) : clamp(v, 0, 1); return 0;
}
static double valueOf(bool drum, int n, double x) {
  x = clamp(x, 0, 1); if (n == FORCE) return .08 + (2 - .08) * x; if (n == LEVEL) return 1.5 * x; if (n == DECAY) return .1 * std::pow(8 / .1, x); if (n == LETGO) return .03 * std::pow((drum ? 8. : 20.) / .03, x); if (n == PLACE) return (drum ? 1.08 : 1) * x; if (n == TOWARDS) return TAU * x;
  if (n == WIRES) return drum ? .8 * x : x; if (n == DAMP) return x; if (n == DROP) return 2.5 * std::pow(x, 1.6); return 0;
}
double heardLevel(const MacroBook &b, const MacroLive &live, const uint64_t *ch, int rows, int row, bool drum, double base) {
  double off = 0; const int knob = padKnob(row, LEVEL);
  const auto bodyRow = [&](uint64_t body) { if (!body) return row; for (int i = 0; i < rows; i++) if (ch && ch[i] == body) return i; return -1; };
  for (const Mod &o : b.mods) if (o.knob == knob) {
    double in = 0;
    switch (o.kind) {
      case IN_MACRO: in = o.id >= 0 && o.id < MACROS ? live.knob[o.id] : 0; break;
      case IN_CC: in = o.id >= 0 && o.id < 128 ? live.cc[o.id] : 0; break;
      case IN_AT: in = live.at; break;
      case IN_BEND: in = live.bend; break;
      case IN_POLY: { const int r = bodyRow(o.body); in = r >= 0 && r < MOST ? live.poly[r] : 0; break; }
      case IN_VEL: { const int r = bodyRow(o.body); in = r >= 0 && r < MOST ? live.vel[r] : 0; break; }
      case IN_LFO: in = o.id >= 0 && o.id < LFOS ? live.lfo[o.id] : 0; break;
      case IN_ADSR: { const int r = bodyRow(o.body); in = r >= 0 && r < MOST && o.id >= 0 && o.id < ADSRS ? live.adsr[r][o.id] : 0; break; }
      case IN_RAND: { const int r = bodyRow(o.body); in = r >= 0 && r < MOST ? live.rand[r] : 0; break; }
      default: break;
    }
    off += in * o.amount;
  }
  return valueOf(drum, LEVEL, turnOf(drum, LEVEL, base) + off);
}
static double srcIn(const Mod &o, const MacroLive &live, const uint64_t *ch, int rows, int row) {
  const auto bodyRow = [&](uint64_t body) { if (!body) return row; for (int i = 0; i < rows; i++) if (ch && ch[i] == body) return i; return -1; };
  switch (o.kind) {
    case IN_MACRO: return o.id >= 0 && o.id < MACROS ? live.knob[o.id] : 0;
    case IN_CC: return o.id >= 0 && o.id < 128 ? live.cc[o.id] : 0;
    case IN_AT: return live.at;
    case IN_BEND: return live.bend;
    case IN_POLY: { const int r = bodyRow(o.body); return r >= 0 && r < MOST ? live.poly[r] : 0; }
    case IN_VEL: { const int r = bodyRow(o.body); return r >= 0 && r < MOST ? live.vel[r] : 0; }
    case IN_LFO: return o.id >= 0 && o.id < LFOS ? live.lfo[o.id] : 0;
    case IN_ADSR: { const int r = bodyRow(o.body); return r >= 0 && r < MOST && o.id >= 0 && o.id < ADSRS ? live.adsr[r][o.id] : 0; }
    case IN_RAND: { const int r = bodyRow(o.body); return r >= 0 && r < MOST ? live.rand[r] : 0; }
    default: return 0;
  }
}
static double mapOff(const MacroBook &b, const MacroLive &live, const uint64_t *ch, int rows, int row, int knob) {
  double off = 0; for (const Mod &o : b.mods) if (o.knob == knob) off += srcIn(o, live, ch, rows, row) * o.amount; return off;
}
static double rateTurn(const LfoSet &o) { return o.sync ? clamp(o.rate, 0, 7) / 7 : clamp(std::log(std::max(o.rate, .05) / .05) / std::log(20 / .05), 0, 1); }
static double rateOf(const LfoSet &o, double x) { x = clamp(x, 0, 1); return o.sync ? std::floor(x * 7 + .5) : .05 * std::pow(20 / .05, x); }
static double timeTurn(double v) { return clamp(std::log(std::max(v, .001) / .001) / std::log(8 / .001), 0, 1); }
static double timeOf(double x) { return .001 * std::pow(8 / .001, clamp(x, 0, 1)); }
static double susTurn(double v) { return v < .001 ? 0 : clamp(1 + std::log10(v) / 3, 0, 1); }
static double susOf(double x) { x = clamp(x, 0, 1); return x < .002 ? 0 : std::pow(10, -3 * (1 - x)); }
void heardMods(const MacroBook &b, const MacroLive &live, const uint64_t *ch, int rows, LfoSet *lfos, AdsrSet env[][ADSRS]) {
  for (int i = 0; i < LFOS; i++) {
    lfos[i] = b.lfos[i];
    lfos[i].rate = rateOf(lfos[i], rateTurn(lfos[i]) + mapOff(b, live, ch, rows, -1, lfoKnob(i, LFO_RATE)));
    lfos[i].morph = clamp(lfos[i].morph + 2 * mapOff(b, live, ch, rows, -1, lfoKnob(i, LFO_MORPH)), -1, 1);
  }
  for (int i = 0; i < 12; i++) for (int k = 0; k < ADSRS; k++) {
    env[i][k] = adsrOf(b, i < rows && ch ? ch[i] : 0, k); if (i >= rows) continue;
    env[i][k].a = timeOf(timeTurn(env[i][k].a) + mapOff(b, live, ch, rows, i, adsrKnob(i, k, ADSR_A)));
    env[i][k].d = timeOf(timeTurn(env[i][k].d) + mapOff(b, live, ch, rows, i, adsrKnob(i, k, ADSR_D)));
    env[i][k].s = susOf(susTurn(env[i][k].s) + mapOff(b, live, ch, rows, i, adsrKnob(i, k, ADSR_S)));
    env[i][k].r = timeOf(timeTurn(env[i][k].r) + mapOff(b, live, ch, rows, i, adsrKnob(i, k, ADSR_R)));
  }
}
void hitHeard(bool drum, double force, double level, double decay, double release, double r, double a, double snares, double muffle, double glide, const double *add, int n, int row, double &oforce, double &olevel, double &odecay, double &orelease, double &or_, double &oa, double &osnares, double &omuffle, double &oglide, bool &place, bool &way) {
  const auto at = [&](int k) { const int id = padKnob(row, k); return id >= 0 && id < n ? add[id] : 0; };
  oforce = valueOf(drum, FORCE, turnOf(drum, FORCE, force) + at(FORCE)); olevel = valueOf(drum, LEVEL, turnOf(drum, LEVEL, level) + at(LEVEL)); odecay = valueOf(drum, DECAY, turnOf(drum, DECAY, decay) + at(DECAY)); orelease = valueOf(drum, LETGO, turnOf(drum, LETGO, release) + at(LETGO));
  osnares = drum ? valueOf(drum, WIRES, turnOf(drum, WIRES, snares) + at(WIRES)) : snares; omuffle = valueOf(drum, DAMP, turnOf(drum, DAMP, muffle) + at(DAMP)); oglide = drum ? valueOf(drum, DROP, turnOf(drum, DROP, glide) + at(DROP)) : glide;
  place = at(PLACE) != 0; way = at(TOWARDS) != 0; or_ = place ? valueOf(drum, PLACE, turnOf(drum, PLACE, r) + at(PLACE)) : r; oa = way ? valueOf(drum, TOWARDS, turnOf(drum, TOWARDS, a) + at(TOWARDS)) : a;
}
}
