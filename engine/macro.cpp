#include "macro.h"
#include "kit.h"
#include "maths.h"
#include <algorithm>
#include <cmath>
#include <cstring>
namespace antinode {
static const char *kindName(int k) {
  static const char *const N[] = { "", "macro", "knob", "cc", "at", "poly", "bend", "vel" }; return k >= 0 && k <= IN_VEL ? N[k] : "";
}
static int kindOf(const std::string &s) {
  static const char *const N[] = { "", "macro", "knob", "cc", "at", "poly", "bend", "vel" }; for (int i = 1; i <= IN_VEL; i++) if (s == N[i]) return i; return IN_NONE;
}
static double curveEnd(const Json &j) {                               /* an older mapping: how far its curve went from rest */
  if (!j.is(Json::LIST) || (int)j.list.size() < 2) return 1;
  const double y0 = j.list[0].is(Json::LIST) && j.list[0].list.size() > 1 ? j.list[0][1].in(-1, 1, 0) : 0;
  const double y1 = j.list.back().is(Json::LIST) && j.list.back().list.size() > 1 ? j.list.back()[1].in(-1, 1, 1) : 1;
  return clamp(y1 - y0, -1, 1);
}
static bool takeMod(MacroBook &b, int kind, int id, uint64_t body, int knob, double amount) {
  if ((int)b.mods.size() >= MAPS || knob < 0 || knob == KIT_CHOICE_MACRO || isMacro(knob)) return false;
  if (kind == IN_MACRO) { if (id < 0 || id >= MACROS) return false; }
  else if (kind == IN_CC) { if (id < 0 || id > 127) return false; }
  else if (kind != IN_AT && kind != IN_BEND && kind != IN_POLY && kind != IN_VEL) return false;
  Mod m; m.kind = kind; m.id = id; m.body = body; m.knob = knob; m.amount = clamp(amount, -1, 1); b.mods.push_back(m); return true;
}
void macrosClear(MacroBook &b) { b.mods.clear(); for (int i = 0; i < MACROS; i++) { b.macros[i] = Macro{}; b.macros[i].name = "Macro " + std::to_string(i + 1); } }
void macrosRead(const Json &j, MacroBook &b) {
  macrosClear(b); if (!j.is(Json::THING) && !j.is(Json::LIST)) return;
  const Json &macros = j.is(Json::LIST) ? j : j["macros"], &maps = j.is(Json::THING) ? j["maps"] : Json();
  if (macros.is(Json::LIST)) for (int i = 0; i < MACROS && i < (int)macros.list.size(); i++) {
    const Json &m = macros.list[i]; if (m["name"].is(Json::TEXT) && !m["name"].str.empty()) b.macros[i].name = m["name"].str.substr(0, 15);
    b.macros[i].value = m["value"].in(0, 1, 0);
  }
  if (maps.is(Json::LIST)) {
    for (const Json &o : maps.list) {
      const Json &src = o["src"].is(Json::THING) ? o["src"] : o["in"]; int kind = kindOf(src["kind"].str); int id = (int)src["id"].in(0, 4096, 0);
      if (kind == IN_KNOB || kind == IN_NONE) { kind = IN_MACRO; id = 0; }
      takeMod(b, kind, id, (uint64_t)src["body"].in(0, 1e15, 0), (int)o["knob"].in(-1, 4096, -1), o["amount"].in(-1, 1, 1));
    }
    return;
  }
  if (!macros.is(Json::LIST)) return;                                 /* a song from when each macro kept its own input and a curve on every destination */
  for (int i = 0; i < MACROS && i < (int)macros.list.size(); i++) {
    const Json &m = macros.list[i], &in = m["in"]; int kind = kindOf(in["kind"].str); int id = (int)in["id"].in(0, 4096, 0); const uint64_t body = (uint64_t)in["body"].in(0, 1e15, 0);
    if (kind == IN_MACRO || kind == IN_KNOB || kind == IN_NONE) { kind = IN_MACRO; id = i; }
    for (const Json &o : m["outs"].list) takeMod(b, kind, id, body, (int)o["knob"].in(-1, 4096, -1), o["amount"].is(Json::NUMBER) ? o["amount"].in(-1, 1, 1) : curveEnd(o["curve"]));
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
std::string mapsMidiKey(const MacroBook &b) {
  std::string s; for (const Mod &o : b.mods) if (o.kind == IN_CC || o.kind == IN_AT || o.kind == IN_BEND || o.kind == IN_POLY) { s += kindName(o.kind); s += ':'; s += std::to_string(o.id); s += ':'; s += std::to_string(o.body); s += ';'; } return s;
}
bool macrosIdle(const MacroBook &b) { return b.mods.empty(); }
bool macrosNeedMidi(const MacroBook &b, int ctrl) {
  for (const Mod &o : b.mods) { if (ctrl >= 0 && ctrl < 128 && o.kind == IN_CC && o.id == ctrl) return true; if (ctrl == MIDI_AT && o.kind == IN_AT) return true; if (ctrl == MIDI_BEND && o.kind == IN_BEND) return true; } return false;
}
bool macrosNeedVel(const MacroBook &b) { for (const Mod &o : b.mods) if (o.kind == IN_VEL || o.kind == IN_POLY) return true; return false; }
bool perHit(int k) { if (isSpot(k)) return true; if (!isPad(k)) return false; const int n = (k - PAD) % PAD_STEP; return n == FORCE || n == LEVEL || n == DECAY || n == LETGO || n == WIRES || n == DAMP || n == DROP; }
int rowOf(const Kit &k, uint64_t ch) { if (!ch) return -1; for (int i = 0; i < (int)k.rows.size(); i++) if (k.rows[i].ch == ch) return i; return -1; }
void mapsFollow(MacroBook &b, const uint64_t *was, int nwas, const uint64_t *now, int nnow) {
  for (Mod &o : b.mods) if ((o.kind == IN_VEL || o.kind == IN_POLY) && o.body) { int at = -1; for (int i = 0; i < nwas; i++) if (was[i] == o.body) { at = i; break; } if (at >= 0) o.body = at < nnow ? now[at] : 0; }
}

static double sourceOf(const Mod &o, const MacroLive &live, const Kit &kit, int row, bool hit) {
  switch (o.kind) {
    case IN_MACRO: return o.id >= 0 && o.id < MACROS ? live.knob[o.id] : 0;
    case IN_CC: return o.id >= 0 && o.id < 128 ? live.cc[o.id] : 0;
    case IN_AT: return live.at;
    case IN_BEND: return live.bend;
    case IN_POLY: { const int r = o.body ? rowOf(kit, o.body) : row; return r >= 0 && r < MOST ? live.poly[r] : 0; }
    case IN_VEL: { const int r = o.body ? rowOf(kit, o.body) : row; return r >= 0 && r < MOST ? live.vel[r] : 0; }
    default: return 0;
  }
}
static void addTo(double *off, int k, double d) { if (k >= 0 && k < 1300) off[k] += d; }
void applyMacros(Kit &kit, const MacroBook &b, const MacroLive &live) {
  if (macrosIdle(b)) return; double off[1300] = {};                     /* NODE is 1000, twelve pads of 20: 1240 covers every kit knob */
  for (const Mod &o : b.mods) { if ((o.kind == IN_VEL || o.kind == IN_POLY) && perHit(o.knob)) continue; addTo(off, o.knob, sourceOf(o, live, kit, -1, false) * o.amount); }
  for (int k = 0; k < 1300; k++) if (off[k] && kit.has(k)) { const double x = clamp(kit.toTurn(k, kit.get(k)) + off[k], 0, 1); kit.set(k, kit.toValue(k, x)); }
}
void hitMacros(const MacroBook &b, const MacroLive &live, const uint64_t *ch, int rows, int row, double velocity, double *add, int n) {
  std::memset(add, 0, n * sizeof(double)); if (row < 0 || row >= rows) return;
  MacroLive now = live; if (row < MOST) now.vel[row] = (float)clamp(velocity, 0, 1);
  const auto bodyRow = [&](uint64_t body) { if (!body) return row; for (int i = 0; i < rows; i++) if (ch[i] == body) return i; return -1; };
  for (const Mod &o : b.mods) {
    if (o.kind != IN_VEL && o.kind != IN_POLY) continue; const int src = bodyRow(o.body); if (src < 0 || src >= MOST) continue;
    const double in = o.kind == IN_VEL ? now.vel[src] : now.poly[src];
    if (o.knob >= 0 && o.knob < n) add[o.knob] += in * o.amount;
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
void hitHeard(bool drum, double force, double level, double decay, double release, double r, double a, double snares, double muffle, double glide, const double *add, int n, int row, double &oforce, double &olevel, double &odecay, double &orelease, double &or_, double &oa, double &osnares, double &omuffle, double &oglide, bool &place, bool &way) {
  const auto at = [&](int k) { const int id = padKnob(row, k); return id >= 0 && id < n ? add[id] : 0; };
  oforce = valueOf(drum, FORCE, turnOf(drum, FORCE, force) + at(FORCE)); olevel = valueOf(drum, LEVEL, turnOf(drum, LEVEL, level) + at(LEVEL)); odecay = valueOf(drum, DECAY, turnOf(drum, DECAY, decay) + at(DECAY)); orelease = valueOf(drum, LETGO, turnOf(drum, LETGO, release) + at(LETGO));
  osnares = drum ? valueOf(drum, WIRES, turnOf(drum, WIRES, snares) + at(WIRES)) : snares; omuffle = valueOf(drum, DAMP, turnOf(drum, DAMP, muffle) + at(DAMP)); oglide = drum ? valueOf(drum, DROP, turnOf(drum, DROP, glide) + at(DROP)) : glide;
  place = at(PLACE) != 0; way = at(TOWARDS) != 0; or_ = place ? valueOf(drum, PLACE, turnOf(drum, PLACE, r) + at(PLACE)) : r; oa = way ? valueOf(drum, TOWARDS, turnOf(drum, TOWARDS, a) + at(TOWARDS)) : a;
}
}
