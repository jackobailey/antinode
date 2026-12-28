/* The Mac window code by itself, in a window behind everything else: messages both ways, clicks, the keyboard, sizes, and leaving nothing behind. Needs Xcode's tools:
   clang++ -std=c++17 -fobjc-arc -framework AppKit -framework WebKit tests/mac-pane.mm pane-mac.o -o mac-pane */
#import <AppKit/AppKit.h>
#import <WebKit/WebKit.h>
#include "../plugin/pane.h"
#include <vector>
static int bad = 0; static void check(bool ok, const std::string &what) { printf("%s %s\n", ok ? "ok " : "BAD", what.c_str()); fflush(stdout); bad += !ok; }
static void wait(double s, NSString *mode = NSDefaultRunLoopMode) { NSDate *end = [NSDate dateWithTimeIntervalSinceNow:s]; while (end.timeIntervalSinceNow > 0) @autoreleasepool { [NSRunLoop.currentRunLoop runMode:mode beforeDate:[NSDate dateWithTimeIntervalSinceNow:.01]]; } }
static const char *PAGE = "<!doctype html><meta charset=utf-8><style>body{margin:0;background:#c33}button{position:absolute;left:20px;top:20px;width:100px;height:60px}input{position:absolute;left:20px;top:120px}</style><button>hit</button><input id=n>"
  "<script>const say=m=>webkit.messageHandlers.antinode.postMessage(m);addEventListener('error',e=>say('error '+e.message));document.querySelector('button').addEventListener('pointerdown',e=>say('down '+e.button));addEventListener('pointerup',()=>say('up'));new ResizeObserver(()=>say('size '+innerWidth+'x'+innerHeight)).observe(document.documentElement);window.got=s=>say('got '+s);say('ready')</script>";
int main() { @autoreleasepool {
  [NSApplication sharedApplication]; [NSApp setActivationPolicy:NSApplicationActivationPolicyAccessory]; [NSApp finishLaunching];
  NSWindow *win = [[NSWindow alloc] initWithContentRect:NSMakeRect(60, 60, 400, 300) styleMask:NSWindowStyleMaskTitled backing:NSBackingStoreBuffered defer:NO]; win.releasedWhenClosed = NO; [win orderBack:nil];
  std::vector<std::string> heard; int ticks = 0; const auto had = [&](const std::string &s) { for (auto &h : heard) if (h == s) return true; return false; };
  check(std::string(Pane::kind()) == "NSView", "the system has what it needs"); CFTimeInterval t = CACurrentMediaTime(); __weak WKWebView *view = nil;
  @autoreleasepool {
    auto p = Pane::make((__bridge void *)win.contentView, 400, 300, [] { return std::string(PAGE); }, [&](const std::string &m) { heard.push_back(m); }, [&] { ticks++; }); check(p != nullptr, "makes a view"); view = win.contentView.subviews.lastObject;
    for (int i = 0; i < 500 && !had("ready"); i++) wait(.01); check(had("ready"), "the page speaks"); printf("    %.0f ms\n", 1000 * (CACurrentMediaTime() - t)); wait(.3); check(had("size 400x300"), "at the right size");
    p->run("got('caf\xc3\xa9 \\'x\\' \xe2\x99\xaa')"); wait(.2); check(had("got caf\xc3\xa9 'x' \xe2\x99\xaa"), "and hears, with every kind of letter"); std::string big(200000, 'a'); p->run("got('" + big + "'.length)"); wait(.2); check(had("got 200000"), "long messages too");
    ticks = 0; wait(1); check(ticks > 28 && ticks < 45, "ticks " + std::to_string(ticks) + " times a second"); ticks = 0; wait(.5, NSEventTrackingRunLoopMode); check(ticks > 12, "also while something is held");
    const auto mouse = [&](NSEventType k, double x, double y) { [win sendEvent:[NSEvent mouseEventWithType:k location:NSMakePoint(x, 300 - y) modifierFlags:0 timestamp:NSProcessInfo.processInfo.systemUptime windowNumber:win.windowNumber context:nil eventNumber:0 clickCount:1 pressure:k == NSEventTypeLeftMouseDown]]; wait(.15); };
    const auto key = [&](NSString *c, unsigned short code) { for (NSEventType k : { NSEventTypeKeyDown, NSEventTypeKeyUp }) [win sendEvent:[NSEvent keyEventWithType:k location:NSZeroPoint modifierFlags:0 timestamp:NSProcessInfo.processInfo.systemUptime windowNumber:win.windowNumber context:nil characters:c charactersIgnoringModifiers:c isARepeat:NO keyCode:code]]; wait(.15); };
    [win makeFirstResponder:win.contentView]; check([view acceptsFirstMouse:nil], "takes the first click on a window behind"); mouse(NSEventTypeLeftMouseDown, 60, 50); mouse(NSEventTypeLeftMouseUp, 60, 50); check(had("down 0") && had("up"), "a real click arrives"); check(win.firstResponder != view, "and does not take the keyboard");
    p->typing(true); check(win.firstResponder == view, "takes it to type a name"); p->run("n.focus()"); wait(.2); key(@"h", 4); key(@"i", 34); p->run("got(n.value)"); wait(.2); check(had("got hi"), "letters arrive"); p->typing(false); check(win.firstResponder != view, "and gives it back");
    [win setContentSize:NSMakeSize(500, 350)]; p->size(500, 350); wait(.3); check(had("size 500x350"), "a new size"); __block bool shot = false, red = false; [view takeSnapshotWithConfiguration:nil completionHandler:^(NSImage *im, NSError *) { if (im) { NSBitmapImageRep *r = [NSBitmapImageRep imageRepWithData:im.TIFFRepresentation]; NSColor *c = [[r colorAtX:r.pixelsWide - 10 y:r.pixelsHigh - 10] colorUsingColorSpace:NSColorSpace.sRGBColorSpace]; red = c.redComponent > .7 && c.greenComponent < .4; } shot = true; }]; for (int i = 0; i < 300 && !shot; i++) wait(.01); check(red, "and draws all of it");
    for (auto &h : heard) if (h.rfind("error", 0) == 0) check(false, h);
  }
  wait(.5); check(win.contentView.subviews.count == 0, "closed, nothing left in the window"); check(view == nil, "and nothing left in memory"); const size_t n = heard.size(); ticks = 0; wait(.3); check(heard.size() == n && !ticks, "and quiet");
  int left = 0; for (int i = 0; i < 20; i++) { __weak NSView *v; @autoreleasepool { auto p = Pane::make((__bridge void *)win.contentView, 400, 300, [] { return std::string(PAGE); }, [](const std::string &) {}, [] {}); v = win.contentView.subviews.lastObject; wait(i % 3 * .05); } wait(.05); left += v != nil; } wait(1); check(win.contentView.subviews.count == 0, "twenty times open and shut, some before it had drawn"); printf("    %d still closing down just after\n", left);
  printf(bad ? "%d BAD\n" : "all well\n", bad); return bad != 0;
} }
