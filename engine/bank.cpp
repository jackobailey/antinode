/* fast-bank.c, taken into a class. Everything the browser's one synthesizer keeps in one place becomes a member, so any number can play at once. */
#include "bank.h"
#include "simd.h"
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <new>
#pragma GCC diagnostic ignored "-Wnarrowing"
#pragma GCC diagnostic ignored "-Wpedantic"
#pragma GCC diagnostic ignored "-Wunused-function"
#if defined(__clang__)
#pragma GCC diagnostic ignored "-Wc++11-narrowing"
#pragma GCC diagnostic ignored "-Wc99-designator"
#pragma GCC diagnostic ignored "-Wreorder-init-list"
#endif
namespace {
double (*const m_cos)(double) = std::cos, (*const m_sin)(double) = std::sin, (*const m_tanh)(double) = std::tanh; double (*const m_pow)(double, double) = std::pow;
/* Memory handed out by take(), which C++ will not turn into a pointer to something by itself. */
struct Block { void *p; template <class T> operator T *() const { return (T *)p; } };
#define NATIVE 1
#define OUT(name)
#define static
struct Synth {
  unsigned char *arena = nullptr, *next = nullptr, *end = nullptr;
  /* One stretch of memory, asked for before any sound is made. The system only really gives out the parts that are used. */
  void *more(uint32_t size) { if (next + size > end) return last(size); void *p = next; next += size; return p; }
  /* The last resort is never reached by any kit (tests/memory). Each piece remembers the one before, so that all of them can be given back at the end. */
#ifdef EXACT
  void *exact(uint32_t n) { void *p = nullptr; if (posix_memalign(&p, 64, n)) return nullptr; std::memset(p, 0xa5, n); return p; }      /* for the tests: a block of just the size asked for, full of rubbish, so that a step outside it is caught. They are not all given back at the end */
#endif
  struct alignas(64) Extra { Extra *before; } *extra = nullptr;
  void *last(uint32_t size) { Extra *e = (Extra *)::malloc(sizeof(Extra) + size); if (!e) return nullptr; e->before = extra; extra = e; return e + 1; }
#include "fast-bank.c"
};
#undef static
#undef root
#undef mag

struct Made final : Bank {
  Synth s; size_t all;
  explicit Made(size_t memory) : s(), all(memory) {
    s.arena = (unsigned char *)::calloc(memory + 64, 1); if (!s.arena) throw std::bad_alloc(); s.next = (unsigned char *)(((uintptr_t)s.arena + 63) & ~(uintptr_t)63); s.end = s.next + memory;
    box = s.get_box(); outL = s.get_L(); outR = s.get_R(); outT = s.get_T(); heard = s.get_heard(); own = s.get_own(); what = s.get_what();
  }
  ~Made() override { while (Synth::Extra *e = s.extra) { s.extra = e->before; ::free(e); } ::free(s.arena); }
  void begin(double r) override { s.begin(r); }
  int piece() override { return s.get_piece(); }
  void drop(int i) override { s.drop(i); }
  void place(int i, int n, double l, double r, double near, double carry, double air, double blend) override { s.place(i, n, l, r, near, carry, air, blend); }
  void mics(double a, double b, double c, double d, double e) override { s.mics(a, b, c, d, e); }
  void ring(double x) override { s.set_ring(x); }
  void level(double x) override { s.set_level(x); }
  void loud(int i, double x, bool jump) override { s.set_loud(i, x, jump); }
  void hum(int i, int n) override { s.set_hum(i, n); }
  void stir(int i, int n) override { s.stir(i, n); }
  void tap(int i, int n) override { s.add_tap(i, n); }
  void hold(int i, double k) override { s.hold(i, k); }
  void hush(int i) override { s.hush(i); }
  void hit(int a, int b, int n, int id, double g, double r, double q, double m) override { s.hit(a, b, n, id, g, r, q, m); }
  void plate(int i, int n, int keep) override { s.set_plate(i, n, keep); }
  void strike(int i, int n, int id, double g, double k, double l) override { s.strike(i, n, id, g, k, l); }
  void damp(int i, double q) override { s.damp(i, q); }
  void tune(int i, double m) override { s.tune(i, m); }
  void release(int id, bool a) override { s.release(id, a); }
  void silence() override { s.silence(); }
  int room(int n, int q) override { return s.new_room(n, q); }
  bool fading() override { return s.fading(); }
  int wall() override { return s.next_wall(); }
  void way(int i, int o) override { s.set_way(i, o); }
  void open(int which) override { s.set_open(which); }
  int sounding() override { return s.get_sounding(); }
  int step() override { return s.step(); }
  int levels() override { return s.levels(); }
  int count() override { return s.count(); }
  size_t memory() override { return s.next - s.arena; }
  void chance(uint32_t q) override { s.seed = q; }
};
}
std::unique_ptr<Bank> Bank::make(size_t memory) { return std::unique_ptr<Bank>(new Made(memory)); }
