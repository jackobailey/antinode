/* Just enough JSON to read and write a kit. */
#pragma once
#include <string>
#include <utility>
#include <vector>
namespace antinode {
struct Json {
  enum Kind { NOTHING, TRUTH, NUMBER, TEXT, LIST, THING } kind = NOTHING;
  double num = 0; std::string str; std::vector<Json> list; std::vector<std::pair<std::string, Json>> all;
  Json() {} Json(double v) : kind(NUMBER), num(v) {} Json(int v) : Json((double)v) {} Json(bool v) : kind(TRUTH), num(v) {} Json(const char *s) : kind(TEXT), str(s) {} Json(std::string s) : kind(TEXT), str(std::move(s)) {}
  static Json thing() { Json j; j.kind = THING; return j; } static Json array() { Json j; j.kind = LIST; return j; }
  const Json &operator[](const char *key) const;                     /* an empty one if there is none */
  const Json &operator[](int i) const;
  Json &put(const char *key, Json v);                                /* returns itself, to add another */
  Json &add(Json v) { list.push_back(std::move(v)); return *this; }
  explicit operator bool() const { return kind != NOTHING; }
  bool is(Kind k) const { return kind == k; }
  double in(double lo, double hi, double otherwise) const;           /* a number held between two others, or `otherwise` if this is not one */
  std::string text() const;
  static bool read(const std::string &, Json &out);
};
}
