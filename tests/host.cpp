/* The plugin with its window held open by another program: one command a line in, one answer a line out. Used by tests/window.js. */
#include "../plugin/desk.h"
#include "../plugin/page.h"
#include <cstdio>
#include <iostream>
#include <sstream>
using namespace antinode;
struct Told : Desk::Host { std::string log; void begin(int k) override { log += "b" + std::to_string(k) + " "; } void perform(int k, double x) override { log += "p" + std::to_string(k) + "=" + std::to_string(x) + " "; } void end(int k) override { log += "e" + std::to_string(k) + " "; } void renamed() override { log += "names "; } void dirty() override { log += "dirty "; } };
int main(int, char **argv) {
  Store::one().folder = argv[1]; Told t; Desk d; d.host = &t; d.activate(48000); std::string line; float l[256], r[256]; const auto say = [](const std::string &s) { std::cout << s << "\n" << std::flush; };
  while (std::getline(std::cin, line)) {
    const size_t at = line.find(' '); const std::string c = line.substr(0, at), a = at == std::string::npos ? "" : line.substr(at + 1); std::istringstream in(a);
    if (c == "hear") { d.hear(a); const auto w = d.wish(); say(w.resize ? "{\"w\":" + std::to_string((int)w.w) + ",\"h\":" + std::to_string((int)w.h) + "}" : w.typing >= 0 ? "{\"typing\":" + std::to_string(w.typing) + "}" : "{}"); }
    else if (c == "news") { const std::string n = d.news(); say(n.empty() ? "null" : n); } else if (c == "page") { std::string p = pageWith(d.boot()); say(Json(p).text()); } else if (c == "gone") { d.windowGone(); say("1"); }
    else if (c == "play") { int n, note = 0; double v = 0; in >> n >> note >> v; double top = 0; Note q{ 0, note, v }; for (int i = 0; i < n; i += 256) { d.play(l, r, 256, &q, i == 0 && note ? 1 : 0); for (float x : l) top = std::max(top, (double)std::fabs(x)); } say(std::to_string(top)); }
    else if (c == "pedal") { double v; in >> v; const Note q{ 0, 0, v / 127, CONTROL + PEDAL }; d.play(l, r, 256, &q, 1); say("1"); }
    else if (c == "midi") { int k; double v; in >> k >> v; d.midi(k, v); say("1"); } else if (c == "poly") { int n; double v; in >> n >> v; d.poly(n, v); say("1"); }
    else if (c == "turn") { int k; double x; in >> k >> x; d.turn(k, x); say("1"); } else if (c == "host") { int k; double x; in >> k >> x; d.turnFromHost(k, x); say("1"); } else if (c == "text") { int k; in >> k; say(Json(d.text(k, d.turned(k))).text()); } else if (c == "at") { int k; in >> k; say(std::to_string(d.turned(k))); } else if (c == "save") say(d.save()); else if (c == "load") say(d.load(a) ? "1" : "0"); else if (c == "log") { say(Json(t.log).text()); t.log.clear(); } else say("null");
  }
}
