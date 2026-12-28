/* A web view inside the host's window. One for each system: pane-mac.cpp, pane-win.cpp, and pane-none.cpp where there is none. */
#pragma once
#include <functional>
#include <memory>
#include <string>
struct Pane {
  virtual ~Pane() {}
  virtual void run(const std::string &script) = 0;
  virtual void size(int w, int h) = 0;
  virtual void typing(bool) = 0;                                      /* only while a name is being typed does the window take the keyboard. Otherwise every key belongs to the host */
  virtual void *frame() { return nullptr; }
  virtual void scale(double) {}                                       /* how many of the screen's own dots to one of the page's. A Mac sees to that itself */
#if defined(_WIN32)
  static double scaleOf(void *parent);                                /* what the screen this is on would like */
#else
  static double scaleOf(void *) { return 1; }
#endif
  static const char *kind();                                          /* what the host must give us: "NSView", "HWND", or "" for nothing we can use */
  static std::unique_ptr<Pane> make(void *parent, int w, int h, std::function<std::string()> page, std::function<void(const std::string &)> heard, std::function<void()> tick);      /* page: asked for again if the page has to be put up again. tick: about 40 times a second, on the window's thread */
};
