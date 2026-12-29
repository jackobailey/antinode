#include "json.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <locale>
#include <sstream>
namespace antinode {
static const Json none;
const Json &Json::operator[](const char *key) const { if (kind == THING) for (const auto &p : all) if (p.first == key) return p.second; return none; }
const Json &Json::operator[](int i) const { return kind == LIST && i >= 0 && i < (int)list.size() ? list[i] : none; }
Json &Json::put(const char *key, Json v) { for (auto &p : all) if (p.first == key) { p.second = std::move(v); return *this; } all.emplace_back(key, std::move(v)); return *this; }
double Json::in(double lo, double hi, double otherwise) const { return kind == NUMBER && std::isfinite(num) ? std::min(hi, std::max(lo, num)) : otherwise; }
namespace {
void quote(const std::string &s, std::string &o) { o += '"'; for (unsigned char c : s) { if (c == '"' || c == '\\') { o += '\\'; o += (char)c; } else if (c < 32) { char b[8]; snprintf(b, sizeof b, "\\u%04x", c); o += b; } else o += (char)c; } o += '"'; }
/* The shortest way of writing a number that reads back as the same one. Written without the system's own idea of a decimal point: some hosts change it to a comma. */
void number(double v, std::string &o) {
  if (!std::isfinite(v)) { o += "null"; return; } if (v == std::floor(v) && std::fabs(v) < 1e15) { char b[32]; snprintf(b, sizeof b, "%lld", (long long)v); o += b; return; }
  for (int digits : { 15, 17 }) { std::ostringstream s; s.imbue(std::locale::classic()); s.precision(digits); s << v; std::istringstream back(s.str()); back.imbue(std::locale::classic()); double w = 0; back >> w; if (w == v || digits == 17) { o += s.str(); return; } }
}
void write(const Json &j, std::string &o) {
  switch (j.kind) {
    case Json::NOTHING: o += "null"; break; case Json::TRUTH: o += j.num ? "true" : "false"; break; case Json::NUMBER: number(j.num, o); break; case Json::TEXT: quote(j.str, o); break;
    case Json::LIST: { o += '['; bool first = true; for (const Json &v : j.list) { if (!first) o += ','; first = false; write(v, o); } o += ']'; break; }
    case Json::THING: { o += '{'; bool first = true; for (const auto &p : j.all) { if (!first) o += ','; first = false; quote(p.first, o); o += ':'; write(p.second, o); } o += '}'; break; }
  }
}
/* How many bytes the letter here takes, or 0 if it is not proper UTF-8. */
size_t letterAt(const std::string &s, size_t i) {
  const auto at = [&](size_t k) { return i + k < s.size() ? (unsigned)(unsigned char)s[i + k] : 0u; }; const auto more = [&](size_t k, unsigned lo = 0x80, unsigned hi = 0xbf) { return at(k) >= lo && at(k) <= hi; }; const unsigned c = at(0);
  if (c < 0x80) return 1; if (c >= 0xc2 && c < 0xe0) return more(1) ? 2 : 0; if (c >= 0xe0 && c < 0xf0) return more(1, c == 0xe0 ? 0xa0 : 0x80, c == 0xed ? 0x9f : 0xbf) && more(2) ? 3 : 0;
  return c >= 0xf0 && c < 0xf5 && more(1, c == 0xf0 ? 0x90 : 0x80, c == 0xf4 ? 0x8f : 0xbf) && more(2) && more(3) ? 4 : 0;
}
/* A file from somewhere else may hold anything, and a Mac shows no window at all if a single byte of what it is given is not proper text. What is not becomes a question mark in a diamond. */
void mend(std::string &s) { size_t i = 0, n; while (i < s.size() && (n = letterAt(s, i))) i += n; if (i >= s.size()) return; std::string o(s, 0, i); while (i < s.size()) if ((n = letterAt(s, i))) { o.append(s, i, n); i += n; } else { o += "\xef\xbf\xbd"; i++; } s = std::move(o); }
struct Reader {
  const char *p, *end; int deep = 0;
  void space() { while (p < end && (*p == ' ' || *p == '\t' || *p == '\n' || *p == '\r')) p++; }
  bool word(const char *w) { const size_t n = strlen(w); if ((size_t)(end - p) < n || strncmp(p, w, n)) return false; p += n; return true; }
  static void letter(unsigned c, std::string &o) { if (c < 0x80) o += (char)c; else if (c < 0x800) { o += (char)(0xc0 | c >> 6); o += (char)(0x80 | (c & 63)); } else if (c < 0x10000) { o += (char)(0xe0 | c >> 12); o += (char)(0x80 | ((c >> 6) & 63)); o += (char)(0x80 | (c & 63)); } else { o += (char)(0xf0 | c >> 18); o += (char)(0x80 | ((c >> 12) & 63)); o += (char)(0x80 | ((c >> 6) & 63)); o += (char)(0x80 | (c & 63)); } }
  bool hex(unsigned &c) { if (end - p < 4) return false; c = 0; for (int i = 0; i < 4; i++) { const char h = *p++; c = c * 16 + (h >= '0' && h <= '9' ? h - '0' : h >= 'a' && h <= 'f' ? h - 'a' + 10 : h >= 'A' && h <= 'F' ? h - 'A' + 10 : 1u << 20); } return c < 0x10000; }
  bool text(std::string &o) {
    if (p >= end || *p != '"') return false; p++;
    while (p < end && *p != '"') { if (*p != '\\') { o += *p++; continue; } if (++p >= end) return false; const char c = *p++; unsigned u, v; switch (c) { case 'n': o += '\n'; break; case 't': o += '\t'; break; case 'r': o += '\r'; break; case 'b': o += '\b'; break; case 'f': o += '\f'; break; case 'u': if (!hex(u)) return false; if (u >= 0xd800 && u < 0xdc00 && end - p >= 6 && p[0] == '\\' && p[1] == 'u') { const char *q = p; p += 2; if (!hex(v)) return false; if (v >= 0xdc00 && v < 0xe000) u = 0x10000 + ((u - 0xd800) << 10) + (v - 0xdc00); else p = q; } letter(u >= 0xd800 && u < 0xe000 ? 0xfffd : u, o); break; default: o += c; } }
    if (p >= end) return false; p++; mend(o); return true;
  }
  bool value(Json &j) {
    if (++deep > 40) return false; space(); if (p >= end) return false; bool ok = false;
    if (*p == '{') { p++; j.kind = Json::THING; space(); if (p < end && *p == '}') { p++; ok = true; } else for (;;) { space(); std::string k; Json v; if (!text(k)) break; space(); if (p >= end || *p++ != ':' || !value(v)) break; if (k != "__proto__") j.all.emplace_back(std::move(k), std::move(v)); space(); if (p >= end) break; const char c = *p++; if (c == '}') { ok = true; break; } if (c != ',') break; } }
    else if (*p == '[') { p++; j.kind = Json::LIST; space(); if (p < end && *p == ']') { p++; ok = true; } else for (;;) { Json v; if (!value(v)) break; j.list.push_back(std::move(v)); space(); if (p >= end) break; const char c = *p++; if (c == ']') { ok = true; break; } if (c != ',') break; } }
    else if (*p == '"') { j.kind = Json::TEXT; ok = text(j.str); } else if (word("true")) { j = Json(true); ok = true; } else if (word("false")) { j = Json(false); ok = true; } else if (word("null")) ok = true;
    else { const char *q = p; while (q < end && (std::strchr("+-.eE", *q) || (*q >= '0' && *q <= '9')) && *q) q++; if (q > p) { std::istringstream s(std::string(p, q)); s.imbue(std::locale::classic()); double v = 0; if (s >> v) { j = Json(v); ok = true; } p = q; } }
    deep--; return ok;
  }
};
}
std::string Json::text() const { std::string o; write(*this, o); return o; }
bool Json::read(const std::string &s, Json &out) { Reader r{ s.data(), s.data() + s.size() }; Json j; if (!r.value(j)) return false; r.space(); if (r.p != r.end) return false; out = std::move(j); return true; }
}
