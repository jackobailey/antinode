#include "page.h"
#include <cstring>
namespace antinode {
static const char *const PARTS[] = {
#include "window.inc"
};
/* boot goes where the page leaves room for it. It sits inside a script, so nothing in it may look like the end of one. */
std::string pageWith(const std::string &boot) { std::string o; o.reserve(400000 + boot.size()); for (const char *p : PARTS) { if (std::strcmp(p, "BOOT")) { o += p; continue; } for (char c : boot) { if (c == '<') o += "\\u003c"; else o += c; } } return o; }
}
