/* The web view on a Mac: the system's own WebKit, reached through the Objective-C runtime, so that this builds without Apple's tools and links to nothing but the system. */
#include "pane.h"
#include <cmath>
#include <cstdio>
#include <dlfcn.h>
#include <map>
typedef struct objc_object *id; typedef struct objc_class *Class; typedef struct objc_selector *SEL; typedef void (*IMP)(); typedef signed char Yes;
struct Point { double x, y; }; struct Size { double w, h; }; struct Rect { Point at; Size size; };
namespace {
/* The host has the runtime loaded already. */
struct Runtime {
  Class (*get)(const char *) = nullptr; SEL (*sel)(const char *) = nullptr; void *send = nullptr; Class (*pair)(Class, const char *, size_t) = nullptr; bool (*method)(Class, SEL, IMP, const char *) = nullptr; void (*enlist)(Class) = nullptr; void *(*push)() = nullptr; void (*pop)(void *) = nullptr; bool ok = false;
  Runtime() {
    void *o = dlopen("/usr/lib/libobjc.A.dylib", RTLD_LAZY | RTLD_GLOBAL); if (!o || !dlopen("/System/Library/Frameworks/WebKit.framework/WebKit", RTLD_LAZY | RTLD_GLOBAL)) return; const auto f = [&](auto &to, const char *name) { to = reinterpret_cast<std::decay_t<decltype(to)>>(dlsym(o, name)); return to != nullptr; };
    ok = f(get, "objc_getClass") && f(sel, "sel_registerName") && f(send, "objc_msgSend") && f(pair, "objc_allocateClassPair") && f(method, "class_addMethod") && f(enlist, "objc_registerClassPair") && f(push, "objc_autoreleasePoolPush") && f(pop, "objc_autoreleasePoolPop") && get("WKWebView");
  }
};
Runtime &rt() { static Runtime r; return r; }
template <class R = id, class T, class... A> R call(T to, const char *what, A... a) { return reinterpret_cast<R (*)(id, SEL, A...)>(rt().send)((id)to, rt().sel(what), a...); }
Class cls(const char *n) { return rt().get(n); }
bool knows(id o, const char *what) { return call<Yes>(o, "respondsToSelector:", rt().sel(what)) != 0; }
id text(const std::string &s) { return call(call(cls("NSString"), "alloc"), "initWithBytes:length:encoding:", (const void *)s.data(), (unsigned long)s.size(), (unsigned long)4); }      /* ours to release */
struct Pool { void *p = rt().push(); ~Pool() { rt().pop(p); } };

struct MacPane; std::map<id, MacPane *> &all() { static std::map<id, MacPane *> m; return m; }      /* only ever used on the main thread */
struct MacPane : Pane {
  id view = nullptr, ear = nullptr, timer = nullptr, words = nullptr; bool keys = false; std::function<void(const std::string &)> heard; std::function<void()> tick; std::function<std::string()> page; int again = 0;
  static Yes first(id me, SEL) { const auto i = all().find(me); return i != all().end() && i->second->keys; }      /* may it take the keyboard? */
  static Yes click(id, SEL, id) { return 1; }                         /* the first click on a window behind others counts */
  static void message(id me, SEL, id, id m) { const auto i = all().find(me); if (i == all().end()) return; id body = call(m, "body"); if (!body || !call<Yes>(body, "isKindOfClass:", cls("NSString"))) return; if (const char *s = call<const char *>(body, "UTF8String")) { const std::string t = s; i->second->heard(t); } }
  static void beat(id me, SEL, id) { const auto i = all().find(me); if (i != all().end()) i->second->tick(); }
  /* The page lives in a program of its own, which a Mac short of memory may end. It is put up again, as things are now, but not for ever. */
  static void ended(id me, SEL, id) { const auto i = all().find(me); if (i != all().end() && i->second->again++ < 5) i->second->show(); }
  void show() { id html = text(page()); call(view, "loadHTMLString:baseURL:", html, (id) nullptr); call<void>(html, "release"); }
  /* Two small classes of our own. Their names hold an address, as two copies of the plugin in one program may not share one. */
  static Class make(const char *base, const char *what, void (*fill)(Class)) { char name[80]; snprintf(name, sizeof name, "Antinode%s_%p", what, (void *)&all); if (Class had = cls(name)) return had; Class c = rt().pair(cls(base), name, 0); if (!c) return cls(base); fill(c); rt().enlist(c); return c; }
  static Class viewClass() { static Class c = make("WKWebView", "View", [](Class k) { rt().method(k, rt().sel("acceptsFirstResponder"), (IMP)first, "c@:"); rt().method(k, rt().sel("acceptsFirstMouse:"), (IMP)click, "c@:@"); }); return c; }
  static Class earClass() { static Class c = make("NSObject", "Ear", [](Class k) { rt().method(k, rt().sel("userContentController:didReceiveScriptMessage:"), (IMP)message, "v@:@@"); rt().method(k, rt().sel("beat:"), (IMP)beat, "v@:@"); rt().method(k, rt().sel("webViewWebContentProcessDidTerminate:"), (IMP)ended, "v@:@"); }); return c; }

  MacPane(id parent, int w, int h, std::function<std::string()> p, std::function<void(const std::string &)> a, std::function<void()> b) : heard(std::move(a)), tick(std::move(b)), page(std::move(p)) {
    const Pool pool; id how = call(call(cls("WKWebViewConfiguration"), "alloc"), "init"); call<void>(how, "setWebsiteDataStore:", call(cls("WKWebsiteDataStore"), "nonPersistentDataStore")); words = call(call(how, "userContentController"), "retain"); ear = call(call(earClass(), "alloc"), "init"); all()[ear] = this; id name = text("antinode"); call<void>(words, "addScriptMessageHandler:name:", ear, name); call<void>(name, "release");
    view = call(call(viewClass(), "alloc"), "initWithFrame:configuration:", Rect{ { 0, 0 }, { (double)w, (double)h } }, how); call<void>(how, "release"); all()[view] = this;
    if (knows(view, "_setDrawsBackground:")) call<void>(view, "_setDrawsBackground:", (Yes)0);      /* no white flash before the first picture */
    call<void>(view, "setNavigationDelegate:", ear); show(); call<void>(parent, "addSubview:", view);
    timer = call(call(cls("NSTimer"), "timerWithTimeInterval:target:selector:userInfo:repeats:", .025, ear, rt().sel("beat:"), (id) nullptr, (Yes)1), "retain"); if (knows(timer, "setTolerance:")) call<void>(timer, "setTolerance:", .008); id mode = text("kCFRunLoopCommonModes"); call<void>(call(cls("NSRunLoop"), "mainRunLoop"), "addTimer:forMode:", timer, mode); call<void>(mode, "release");      /* also while a menu is open or a knob is held */
  }
  ~MacPane() override {
    const Pool pool; call<void>(timer, "invalidate"); call<void>(timer, "release"); id name = text("antinode"); call<void>(words, "removeScriptMessageHandlerForName:", name); call<void>(name, "release"); call<void>(words, "release"); all().erase(ear); all().erase(view); call<void>(view, "setNavigationDelegate:", (id) nullptr); call<void>(view, "stopLoading"); typingOff(); call<void>(view, "removeFromSuperview"); call<void>(view, "release"); call<void>(ear, "release");
  }
  void run(const std::string &s) override { const Pool pool; id t = text(s); call<void>(view, "evaluateJavaScript:completionHandler:", t, (void *)nullptr); call<void>(t, "release"); }
  void size(int w, int h) override { call<void>(view, "setFrame:", Rect{ { 0, 0 }, { (double)w, (double)h } }); }
  void typingOff() { keys = false; id win = call(view, "window"); if (win && call(win, "firstResponder") == view) call<Yes>(win, "makeFirstResponder:", call(view, "superview")); }
  void typing(bool on) override { const Pool pool; if (!on) return typingOff(); keys = true; if (id win = call(view, "window")) call<Yes>(win, "makeFirstResponder:", view); }
};
}
const char *Pane::kind() { return rt().ok ? "NSView" : ""; }
std::unique_ptr<Pane> Pane::make(void *parent, int w, int h, std::function<std::string()> page, std::function<void(const std::string &)> heard, std::function<void()> tick) { if (!rt().ok) return nullptr; auto p = std::make_unique<MacPane>((id)parent, w, h, std::move(page), std::move(heard), std::move(tick)); if (!p->view) return nullptr; return p; }
