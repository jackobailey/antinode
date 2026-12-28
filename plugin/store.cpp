#include "store.h"
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <mutex>
#include <sstream>
#include <vector>
#if defined(__APPLE__)
#include <pwd.h>
#include <unistd.h>
#endif
namespace antinode {
namespace fs = std::filesystem; static std::mutex lock;
static fs::path at(const std::string &s) { return fs::u8path(s); }
static std::string var(const char *k) { const char *v = std::getenv(k); return v ? v : ""; }
Store &Store::one() { static Store s; return s; }
Store::Store() {
  if (!var("ANTINODE_FOLDER").empty()) { folder = var("ANTINODE_FOLDER"); return; }      /* for the tests */
#if defined(__APPLE__)
  /* Programs like GarageBand give what runs in them a home of its own. Kits are shared between programs, so the person's real one comes first, where it may be used. */
  const passwd *me = getpwuid(getuid()); const std::string real = me && me->pw_dir ? std::string(me->pw_dir) + "/Library/Application Support" : ""; folder = (!real.empty() && access(real.c_str(), W_OK) == 0 ? real : var("HOME") + "/Library/Application Support") + "/Antinode";
#elif defined(_WIN32)
  if (const wchar_t *w = _wgetenv(L"APPDATA")) folder = (fs::path(w) / L"Antinode").u8string();
#else
  folder = (var("XDG_DATA_HOME").empty() ? var("HOME") + "/.local/share" : var("XDG_DATA_HOME")) + "/antinode";
#endif
}
static bool readAll(const fs::path &p, std::string &out) { std::ifstream f(p, std::ios::binary); if (!f) return false; std::ostringstream s; s << f.rdbuf(); out = s.str(); return true; }
/* Written beside the old one first and then put in its place, so that a crash or a full disk never leaves half a kit. */
static bool writeAll(const fs::path &p, const std::string &text) { std::error_code e; fs::create_directories(p.parent_path(), e); fs::path half = p; half += ".new"; { std::ofstream f(half, std::ios::binary | std::ios::trunc); f << text; f.flush(); if (!f) { f.close(); fs::remove(half, e); return false; } } fs::rename(half, p, e); if (e) { std::error_code no; fs::remove(half, no); return false; } return true; }
static bool goodId(const std::string &s) { if (s.empty() || s.size() > 60) return false; for (char c : s) if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_' || c == '-')) return false; return true; }
/* A file is one kit in the form library.js describes, plus the id and the time. One without an id, from someone else, gets one from its name. */
static bool readKit(const fs::path &p, Json &out) {
  std::string text; Json j; if (!readAll(p, text) || !Json::read(text, j)) return false; const std::string &f = j["format"].str; if ((f != "antinode-kit" && f != "nodal-drum-kit") || !j["rows"].is(Json::LIST) || j["rows"].list.empty()) return false;
  std::string id = j["id"].str, name = j["name"].str; const std::string stem = p.stem().u8string(); if (!goodId(id)) { unsigned long long h = 1469598103934665603ull; for (unsigned char c : stem) h = (h ^ c) * 1099511628211ull; id = "f" + std::to_string(h); } if (name.empty()) name = stem;
  out = Json::thing(); out.put("id", id).put("name", name).put("at", j["at"].in(0, 1e15, 0)).put("sent", true).put("kit", j); return true;
}
static std::vector<fs::path> files(const std::string &folder) { std::vector<fs::path> l; std::error_code e; for (fs::directory_iterator i(at(folder) / "Kits", e), end; !e && i != end; i.increment(e)) if (i->path().extension() == ".json") l.push_back(i->path()); return l; }
Json Store::kits() { std::lock_guard<std::mutex> g(lock); Json l = Json::array(); std::vector<std::string> seen; for (const auto &p : files(folder)) { Json r; if (!readKit(p, r)) continue; bool twice = false; for (const auto &s : seen) twice |= s == r["id"].str; if (twice) continue; seen.push_back(r["id"].str); l.add(r); } return l; }
std::string Store::pathOf(const std::string &id, const std::string &name) {      /* named after the kit, so that a person can find it and send it to a friend */
  std::string n; for (char c : name) n += (unsigned char)c < 32 || std::string("<>:\"/\\|?*").find(c) != std::string::npos ? '-' : c; while (!n.empty() && (n.back() == '.' || n.back() == ' ')) n.pop_back(); if (n.empty() || n[0] == '.') n = "kit " + n;
#ifdef _WIN32
  { std::string low; for (char c : n) low += (char)std::tolower((unsigned char)c); for (const char *bad : { "con", "prn", "aux", "nul", "com1", "com2", "com3", "com4", "lpt1", "lpt2", "lpt3" }) if (low == bad) n += "_"; }
#endif
  for (int i = 1; i < 1000; i++) { const std::string p = folder + "/Kits/" + n + (i > 1 ? " " + std::to_string(i) : "") + ".json"; std::error_code e; if (!fs::exists(at(p), e)) return p; Json r; if (readKit(at(p), r) && r["id"].str == id) return p; } return "";
}
bool Store::save(const Json &r) {
  std::lock_guard<std::mutex> g(lock); const std::string id = r["id"].str, name = r["name"].str; if (!goodId(id) || !r["kit"]["rows"].is(Json::LIST)) return false; const std::string p = pathOf(id, name); if (p.empty()) return false; Json j = r["kit"]; j.put("format", "antinode-kit").put("version", 1).put("name", name).put("id", id).put("at", r["at"].in(0, 1e15, 0)); if (!writeAll(at(p), j.text() + "\n")) return false;
  for (const auto &q : files(folder)) { Json old; std::error_code e; if (q != at(p) && readKit(q, old) && old["id"].str == id) fs::remove(q, e); } changes++; return true;      /* it had another name before */
}
bool Store::remove(const std::string &id) { std::lock_guard<std::mutex> g(lock); bool any = false; for (const auto &q : files(folder)) { Json old; std::error_code e; if (readKit(q, old) && old["id"].str == id) any |= fs::remove(q, e); } if (any) changes++; return any; }
Json Store::look() { std::lock_guard<std::mutex> g(lock); std::string text; Json j; return readAll(at(folder) / "window.json", text) && Json::read(text, j) ? j : Json(); }
void Store::keepLook(const Json &j) { std::lock_guard<std::mutex> g(lock); writeAll(at(folder) / "window.json", j.text() + "\n"); }
}
