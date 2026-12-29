/* The synthesizer in fast-bank.c, one for every copy of the plugin. The names and numbers are the ones fastBank in tests/reference/fast-bank.js uses.
   Nothing here asks the system for memory once it has been made, so it is safe on the sound's own thread. */
#pragma once
#include <cstdint>
#include <memory>
struct Bank {
  static constexpr int STEP = 64, NB = 14, BOX = 8192, PIECES = 96;
  static std::unique_ptr<Bank> make(size_t memory = size_t(48) << 20);
  virtual ~Bank() {}
  double *box = nullptr; float *outL = nullptr, *outR = nullptr, *outT = nullptr, *heard = nullptr; uint8_t *what = nullptr;
  virtual void begin(double rate) = 0;
  virtual int piece() = 0;
  virtual void drop(int i) = 0;
  virtual void place(int i, int n, double left, double right, double near, double carry, double air, double blend) = 0;
  virtual void mics(double close, double over, double room, double tail, double straight) = 0;
  virtual void ring(double x) = 0;
  virtual void level(double x) = 0;
  virtual void hum(int i, int n) = 0;
  virtual void stir(int i, int n) = 0;
  virtual void tap(int i, int n) = 0;
  virtual void hold(int drum, double k) = 0;
  virtual void hush(int i) = 0;
  virtual void hit(int seat, int drum, int n, int id, double gate, double release, double glide, double main) = 0;
  virtual void plate(int i, int n, int keep) = 0;
  virtual void strike(int i, int n, int id, double gate, double keep, double level) = 0;
  virtual void damp(int i, double q) = 0;
  virtual void tune(int i, double main) = 0;
  virtual void release(int id, bool all) = 0;
  virtual void silence() = 0;
  virtual int room(int n, int silent) = 0;
  virtual bool fading() = 0;
  virtual int wall() = 0;
  virtual int step() = 0;                                          /* 64 samples into outL and outR. Returns how many pieces have rung out and left, listed in box */
  virtual int levels() = 0;
  virtual int count() = 0;
  virtual size_t memory() = 0;
  virtual void chance(uint32_t seed) = 0;
};
