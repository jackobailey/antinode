#include "player.h"
#include <cstring>
namespace antinode {
Player::Player() { parts.reserve(MOST_PARTS); amps.resize(MOST_MODES); stirs.resize(MOST * 256); there.drum.by.reserve(zeros().size()); there.cymbal.h.reserve(MOST_MODES); std::memset(L, 0, sizeof L); std::memset(R, 0, sizeof R); }
Player::~Player() { delete now; delete coming; delete walls; delete done; }
void Player::begin(double r) {
  rate = r; bank = Bank::make(); Filters f; f.make(r); std::memcpy(bank->box, f.co, sizeof f.co); std::memcpy(bank->box + (NB - COMBED) * 20, f.leak, sizeof f.leak); bank->begin(r); delete now; delete coming; delete walls; delete done; now = nullptr; coming = walls = done = nullptr; lives = downs = opened = 0; quiet = 0; restAfter = (long)(6 * r / 64); started = false; zeros(); height(2, 0, .5);      /* the tables are made here, not at the first hit */
}
void Player::put(const double *p, int n, int at) { if (n) std::memcpy(bank->box + at, p, n * sizeof(double)); }
Player::Live *Player::find(uint64_t ch) { for (int i = 0; i < lives; i++) if (live[i].ch == ch) return live + i; return nullptr; }
void Player::sendPlate(Live &v, const Seen &w) { put(w.plate->data(), (int)w.plate->size()); bank->plate(v.slot, (int)w.cm->modes.size(), (v.plate && v.type == w.type && v.crowd == w.cm->crowd ? 1 : 0) | (v.plate && v.type == w.type && v.open != w.open ? 2 : 0)); v.open = w.open; v.plate = w.model; v.crowd = w.cm->crowd; v.type = w.type; }
void Player::sendHum(Live &v, const Seen &w) { const int n = (int)w.hum->list.size(); put(w.hum->box.data(), 6 * n); bank->hum(v.slot, n); }

const Shot *Player::wear(const Shot *s) {
  const Shot *old = now; now = s; quiet = 0;
  for (int i = 0; i < lives;) { bool here = false; for (const Seen &w : s->rows) here |= w.ch == live[i].ch; if (here) { i++; continue; } bank->drop(live[i].slot); live[i] = live[--lives]; }
  for (const Seen &w : s->rows) {
    Live *v = find(w.ch); const bool fresh = !v; if (fresh) { const int slot = bank->piece(); if (slot < 0 || lives >= MOST) continue; v = live + lives++; *v = Live{}; v->ch = w.ch; v->slot = slot; v->model = w.model; v->main = w.main(); }
    if (fresh || std::memcmp(v->paths, w.paths, sizeof w.paths)) { std::memcpy(v->paths, w.paths, sizeof w.paths); for (int i = 0; i < PATHS * 4; i++) bank->box[i] = w.paths[i]; bank->place(v->slot, PATHS, w.left, w.right, w.near, w.carry, w.air, w.blend); }
    if (v->out != w.out) bank->way(v->slot, v->out = w.out);
    if (v->model != w.model) {                                       /* a drum glides to its new note. So does a cymbal of a new size or weight, and takes on its new set of sines at the next hit; any other change it takes on at once */
      if (w.drum) bank->tune(v->slot, w.main()); else if (v->main != w.main()) bank->tune(v->slot, w.main()); else if (v->plate) sendPlate(*v, w); v->model = w.model; v->main = w.main();
    }
  }
  const Faders &f = s->faders; bank->mics(f.close, f.over, f.room, f.tail, f.straight); bank->ring(s->ring); if (!started) { started = true; gain = s->volume * s->volume * 1.5; } return old;
}
const Echo *Player::hang(const Echo *e) { const Echo *old = coming; coming = e; quiet = 0; return old; }
/* A new room's echo waits until the last change of rooms has died down, and is then taken in one block at a time, so that no moment has much to do. */
void Player::build() {
  if (!walls) { if (!coming || bank->fading() || done) return; walls = coming; coming = nullptr; const int n = (int)walls->l.size(); int i = 0; while (i < n - 1 && !walls->l[i] && !walls->r[i]) i++; wallB = bank->room(n, i); wallAt = 0; }
  const int at = wallAt += wallB, n = (int)walls->l.size(); float *to = (float *)bank->box; std::memset(to, 0, 2 * wallB * sizeof(float)); const int k = std::max(0, std::min(wallB, n - at)); if (k) { std::memcpy(to, walls->l.data() + at, k * 4); std::memcpy(to + wallB, walls->r.data() + at, k * 4); } if (!bank->wall()) { done = walls; walls = nullptr; }
}
int Player::hit(int i, double r, double a, double force, const Sitting *at, bool fresh, bool tell) {
  if (!now || i < 0 || i >= (int)now->rows.size()) return 0; const Seen &w = now->rows[i]; force = clamp(force * (.96 + .08 * luck()), .02, std::max(1., force)); if (w.mute) return 0; Live *v = find(w.ch); if (!v) return 0; const int id = next++; quiet = 0; if (!at || (w.drum ? at->drum.by.empty() : at->cymbal.h.size() != w.cm->modes.size())) at = w.at.get();      /* a place worked out for the cymbal as it was a moment ago is no use */
  if (w.drum) {
    const Struck h = strike(*w.dm, { r, a, force, (uint32_t)(luck() * 1e9) }, at->drum, parts); const double root = std::sqrt(w.decay); for (Part &q : parts) q.alpha /= q.kind <= 1 ? w.decay : root;
    int own = v->slot, stirred[MOST], many[MOST], n = 0;
    if (now->ring > 0) {                                             /* what this hit adds to every other drum's hum */
      const double how = std::min(1., w.level / .9); for (size_t k = 0; k < now->keys.size(); k++) { const Seen &q = now->rows[now->keys[k]]; Live *u = find(q.ch); if (!u) continue; if ((int)k == w.key) { own = u->slot; continue; } if (q.mute || !(q.level > 0)) continue;
        const uint32_t mark = q.hum->id; if (u->hum != mark) { sendHum(*u, q); u->hum = mark; } const int c = std::min(256, (int)q.hum->list.size()); double *to = stirs.data() + n * 256; answer(*w.dm, parts, *q.dm, q.hum->list, to); for (int y = 0; y < c; y++) to[y] = (float)(to[y] * how); stirred[n] = u->slot; many[n++] = c; }
    }
    bank->hush(own); for (int k = 0; k < n; k++) { put(stirs.data() + k * 256, many[k]); bank->stir(stirred[k], many[k]); } bank->hold(v->slot, h.hold);
    const int c = pack(parts, w.level, bank->box); bank->hit(v->slot, v->slot, c, id, 0, w.release, h.glide, w.main());
  } else {
    if (v->plate != w.model) sendPlate(*v, w); Crash h; strike(*w.cm, std::min(r, 1.), a, force, 1 + (uint64_t)(luck() * 2e9), at->cymbal, amps.data(), h);
    if (w.type == HAT) for (const Seen &q : now->rows) if (&q != &w && !q.drum && q.type == HAT) if (Live *u = find(q.ch)) if (u->plate) bank->damp(u->slot, 45 * std::pow(1 - w.open, 3));      /* all the hi-hats are one pair of cymbals, so a closed stroke stops an open one */
    const int c = (int)w.cm->modes.size(); put(h.E, NB); put(amps.data(), c, NB); bank->strike(v->slot, c, id, 0, fresh ? .1 : h.keep, w.level); double *o = bank->box; for (const Tick &q : h.tap) { *o++ = (float)q.f; *o++ = (float)q.alpha; *o++ = (float)(q.L * w.level); *o++ = (float)(q.R * w.level); *o++ = 0; *o++ = 0; *o++ = 3; } bank->tap(v->slot, TICKS);
  }
  if (tell) told.put({ w.ch, i, id, (float)force, (float)r, (float)a }); return id;
}
int Player::glow(uint64_t *ch, float *how) {
  if (!now) return 0; const bool any = bank->levels(); int n = 0;
  for (const Seen &w : now->rows) { const Live *v = find(w.ch); ch[n] = w.ch; double q = 0; if (any && v && bank->what[v->slot]) { const float *l = bank->heard + v->slot * NB; if (w.drum) q = (20 * std::log10(l[0] / (w.level > 0 ? w.level : 1) + 1e-6) + 64) / 58; else { double s = 0; for (int b = 0; b < NB; b++) s += l[b] * l[b]; q = (10 * std::log10(s + 1e-12) + 62) / 50; } } how[n++] = (float)clamp(q, 0, 1); }
  return n;
}
void Player::letGo(int id) { if (id) bank->release(id, false); }
void Player::aim(int i, int k, double x, uint64_t move) { if (i < 0 || i >= MOST) return; aims[i].x[k - PLACE] = x; aims[i].move[k - PLACE] = move; }
/* A key always lands on the very spot where the piece is set to be hit, which the host may have changed the moment before. How hard it is played: at 100, where most programs start, just as the force knob says. */
void Player::note(int n, double velocity) {
  if (!now || velocity <= 0 || n < 0 || n > 127) return; const double hard = std::pow(velocity * 1.27, 1.3);
  const auto play = [&](size_t i) { const Seen &w = now->rows[i]; const Aim &q = aims[i]; const double r = q.move[0] > w.moves[0] ? spotAt(w.drum, PLACE, q.x[0]) : w.r, a = q.move[1] > w.moves[1] ? spotAt(w.drum, TOWARDS, q.x[1]) : w.a; const bool moved = r != w.r; if (moved && !w.mute) { if (w.drum) placeOn(r, there.drum); else placeOn(r, *w.cm, there.cymbal); }
    const int id = hit((int)i, r, a, clamp(w.force * hard, .02, 2), moved ? &there : nullptr); if (!id) return; if (downs == 64) { bank->release(down[0].id, false); std::memmove(down, down + 1, 63 * sizeof(Down)); downs--; } down[downs++] = { id, n, 0, false }; };
  const auto all = [&](int n) { bool any = false; for (size_t i = 0; i < now->rows.size(); i++) if (now->rows[i].note == n) { any = true; play(i); } return any; }; if (!all(n) && now->stand[n] >= 0) all(now->rows[now->stand[n]].note);
}
void Player::noteOff(int n) { for (int i = 0; i < downs; i++) if (down[i].note == n) down[i].off = true; }
void Player::silence() { bank->silence(); downs = 0; }
void Player::step() {
  if (coming || walls) build();
  const int least = (int)(.09 * rate / 64); int k = 0; for (int i = 0; i < downs; i++) { Down &q = down[i]; q.blocks++; if (q.off && q.blocks >= least) bank->release(q.id, false); else down[k++] = q; } downs = k;      /* even the shortest note is held for a moment, as a tap on a pad is */
  bank->step(); float top = 0; const float *l = bank->outL, *r = bank->outR;
  if (!master) { std::memcpy(L, l, sizeof L); std::memcpy(R, r, sizeof R); return; }
  /* The volume, sliding to where it is wanted, then a limit: everything below 0.92 is left alone and the rest is rounded off. */
  const double to = now ? now->volume * now->volume * 1.5 : 0, g1 = to + (gain - to) * std::exp(-64 / (.01 * rate)), d = (g1 - gain) / 64; const auto cap = [](float x) { const float a = std::fabs(x); return a < .92f ? x : (x < 0 ? -1 : 1) * (a > 2.5f ? .99f : .92f + .07f * std::tanh((a - .92f) / .07f)); };
  for (int i = 0; i < 64; i++) { const float g = (float)(gain + d * i); L[i] = cap(l[i] * g); R[i] = cap(r[i] * g); top = std::max(top, std::max(std::fabs(l[i]), std::fabs(r[i]))); }
  if (const int some = bank->sounding()) for (int o = 0; o < OUTS; o++) if (some >> o & 1) for (int side = 0; side < 2; side++) { float *x = bank->own + (2 * o + side) * 64; for (int i = 0; i < 64; i++) { top = std::max(top, std::fabs(x[i])); x[i] *= (float)(gain + d * i); } }      /* the volume is the only thing they share with the mix. The limit is for the mix alone */
  gain = g1; quiet = top > 0 || coming || walls ? 0 : quiet + 1;
}
}
