#include "store.h"
#include <algorithm>
#include <cctype>
#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <mutex>
#include <sstream>
#include <thread>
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
/* On Windows a file cannot be replaced or deleted while another program has it open, as one that looks for viruses does for a moment. So it is tried again, for half a second. */
template <class F> static bool insist(F &&f, int tries = 50) {
#ifdef _WIN32
  for (int i = 0; i < tries; i++) { std::error_code e; f(e); if (!e) return true; std::this_thread::sleep_for(std::chrono::milliseconds(10)); }
#endif
  std::error_code e; f(e); return !e;
}
/* Written beside the old one first and then put in its place, so that a crash or a full disk never leaves half a kit. */
static bool writeAll(const fs::path &p, const std::string &text, int tries = 50) { std::error_code e; fs::create_directories(p.parent_path(), e); fs::path half = p; half += ".new"; { std::ofstream f(half, std::ios::binary | std::ios::trunc); f << text; f.flush(); if (!f) { f.close(); fs::remove(half, e); return false; } } if (insist([&](std::error_code &no) { fs::rename(half, p, no); }, tries)) return true; fs::remove(half, e); return false; }
static bool goodId(const std::string &s) { if (s.empty() || s.size() > 60) return false; for (char c : s) if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_' || c == '-')) return false; return true; }
/* A file is one kit in the form library.js describes, plus the id and the time. One without an id, from someone else, gets one from its name. */
static std::string idOf(const std::string &stem) { unsigned long long h = 1469598103934665603ull; for (unsigned char c : stem) h = (h ^ c) * 1099511628211ull; return "f" + std::to_string(h); }
static bool readKit(const fs::path &p, Json &out) {
  std::string text; Json j; if (!readAll(p, text) || !Json::read(text, j)) return false; const std::string &f = j["format"].str; if ((f != "antinode-kit" && f != "nodal-drum-kit") || !j["rows"].is(Json::LIST) || j["rows"].list.empty()) return false;
  std::string id = j["id"].str, name = j["name"].str; const std::string stem = p.stem().u8string(); if (!goodId(id)) id = idOf(stem); if (name.empty()) name = stem;
  out = Json::thing(); out.put("id", id).put("name", name).put("at", j["at"].in(0, 1e15, 0)).put("sent", true).put("kit", j); return true;
}
static std::vector<fs::path> files(const std::string &folder) { std::vector<fs::path> l; std::error_code e; for (fs::directory_iterator i(at(folder) / "Kits", e), end; !e && i != end; i.increment(e)) try { if (i->path().extension() == ".json" && !i->path().u8string().empty()) l.push_back(i->path()); } catch (...) {} return l; }      /* catch: Windows lets a file have a name that is not proper text, and then there is no saying it */
static bool same(const fs::path &a, const fs::path &b) { std::error_code e; return a == b || fs::equivalent(a, b, e); }      /* some disks give a name back spelled another way */
/* What a kit's file is called: its name, so that a person can find it and send it to a friend. */
static std::string titled(const std::string &name) {
  std::string n; for (char c : name) n += (unsigned char)c < 32 || std::string("<>:\"/\\|?*").find(c) != std::string::npos ? '-' : c; while (!n.empty() && (n.back() == '.' || n.back() == ' ')) n.pop_back(); if (n.empty() || n[0] == '.') n = "kit " + n;
#ifdef _WIN32
  { std::string low; for (char c : n) { if (c == '.') break; low += (char)std::tolower((unsigned char)c); } while (!low.empty() && low.back() == ' ') low.pop_back(); const bool port = low.size() == 4 && (low.compare(0, 3, "com") == 0 || low.compare(0, 3, "lpt") == 0) && low[3] >= '0' && low[3] <= '9'; if (port || low == "con" || low == "prn" || low == "aux" || low == "nul" || low == "conin$" || low == "conout$") n = "kit " + n; }      /* names Windows keeps for itself */
#endif
  return n;
}
struct File { fs::path p; Json r; const std::string &id() const { return r["id"].str; } };
/* Every kit in the folder. A person may have made a copy of a file, to keep or to change, and then two hold the same id. The copy is a kit of its own: it is given its own id, for good, and goes by its file's name. */
static std::vector<File> all(const std::string &folder) {
  std::vector<File> l; auto found = files(folder); std::sort(found.begin(), found.end()); for (const auto &p : found) { File f{ p, Json() }; if (readKit(p, f.r)) l.push_back(std::move(f)); }
  const auto own = [](const File &f) { return f.p.stem().u8string() == titled(f.r["name"].str); }; const auto taken = [&](const std::string &id) { return std::any_of(l.begin(), l.end(), [&](const File &f) { return f.id() == id; }); };
  for (size_t i = 0; i < l.size(); i++) for (size_t k = i + 1; k < l.size(); k++) if (l[k].id() == l[i].id()) {
    File &copy = own(l[k]) && !own(l[i]) ? l[i] : l[k]; const std::string stem = copy.p.stem().u8string(); std::string id = idOf(stem); for (std::string s = stem; taken(id);) id = idOf(s += "+");
    Json j = copy.r["kit"]; j.put("id", id).put("name", stem); copy.r.put("id", id).put("name", stem).put("kit", j); writeAll(copy.p, j.text() + "\n"); if (&copy == &l[i]) k = i;      /* l[i] has a new id: look again for others with it */
  }
  return l;
}
Json Store::kits() { std::lock_guard<std::mutex> g(lock); Json l = Json::array(); for (const File &f : all(folder)) l.add(f.r); return l; }
bool Store::save(const Json &r) {
  std::lock_guard<std::mutex> g(lock); const std::string id = r["id"].str, name = r["name"].str; if (!goodId(id) || !r["kit"]["rows"].is(Json::LIST)) return false;
  const auto had = all(folder); const std::string n = folder + "/Kits/" + titled(name); fs::path p; for (int i = 1; i < 1000 && p.empty(); i++) { const fs::path q = at(n + (i > 1 ? " " + std::to_string(i) : "") + ".json"); std::error_code e; if (!fs::exists(q, e) || std::any_of(had.begin(), had.end(), [&](const File &f) { return f.id() == id && same(f.p, q); })) p = q; } if (p.empty()) return false;
  Json j = r["kit"]; j.put("format", "antinode-kit").put("version", 1).put("name", name).put("id", id).put("at", r["at"].in(0, 1e15, 0)); if (!writeAll(p, j.text() + "\n")) return false;
  for (const File &f : had) if (f.id() == id && !same(f.p, p)) insist([&](std::error_code &e) { fs::remove(f.p, e); }); changes++; return true;      /* it had another name before */
}
bool Store::remove(const std::string &id) { std::lock_guard<std::mutex> g(lock); bool any = false; for (const File &f : all(folder)) if (f.id() == id) any |= insist([&](std::error_code &e) { fs::remove(f.p, e); }); if (any) changes++; return any; }
Json Store::look() { std::lock_guard<std::mutex> g(lock); std::string text; Json j; return readAll(at(folder) / "window.json", text) && Json::read(text, j) ? j : Json(); }
void Store::keepLook(const Json &j) { std::lock_guard<std::mutex> g(lock); writeAll(at(folder) / "window.json", j.text() + "\n", 3); }      /* not worth holding the window up for: the next change writes it again */
}
