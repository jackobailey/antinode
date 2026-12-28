#include "pane.h"
const char *Pane::kind() { return ""; }
std::unique_ptr<Pane> Pane::make(void *, int, int, std::function<std::string()>, std::function<void(const std::string &)>, std::function<void()>) { return nullptr; }
