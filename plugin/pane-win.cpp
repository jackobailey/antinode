/* The web view on Windows: Microsoft's WebView2, which is part of Windows 11 and of nearly every Windows 10. Its small loader (WebView2Loader.dll) lies beside the plugin. */
#include "pane.h"
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <objbase.h>
#include <shellapi.h>
#include "../third/webview2/WebView2.h"
#include <atomic>
#include <cmath>
namespace {
std::wstring wide(const std::string &s) { const int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), nullptr, 0); std::wstring o((size_t)n, 0); MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), &o[0], n); return o; }
std::string narrow(const wchar_t *s) { const int l = (int)wcslen(s), n = WideCharToMultiByte(CP_UTF8, 0, s, l, nullptr, 0, nullptr, nullptr); std::string o((size_t)n, 0); WideCharToMultiByte(CP_UTF8, 0, s, l, &o[0], n, nullptr, nullptr); return o; }
HMODULE self() { static HMODULE m = [] { HMODULE h = nullptr; GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, (LPCWSTR)&self, &h); return h; }(); return m; }
/* What the web view calls back: an object with one method. */
template <class I, class... A> struct Then : I {
  std::atomic<ULONG> refs{ 1 }; const IID &me; std::function<void(A...)> f; Then(const IID &i, std::function<void(A...)> g) : me(i), f(std::move(g)) {} virtual ~Then() {}
  HRESULT STDMETHODCALLTYPE QueryInterface(REFIID i, void **o) override { if (!o) return E_POINTER; *o = IsEqualIID(i, me) || IsEqualIID(i, IID_IUnknown) ? static_cast<I *>(this) : nullptr; if (!*o) return E_NOINTERFACE; AddRef(); return S_OK; }
  ULONG STDMETHODCALLTYPE AddRef() override { return ++refs; } ULONG STDMETHODCALLTYPE Release() override { const ULONG n = --refs; if (!n) delete this; return n; }
  HRESULT STDMETHODCALLTYPE Invoke(A... a) override { f(a...); return S_OK; }
};
template <class T> void drop(T *&p) { if (p) p->Release(); p = nullptr; }
/* For what only newer web views can do. Without it things look a little worse, no more. */
template <class T, class F> void ifKnown(IUnknown *o, const IID &i, F f) { T *t = nullptr; if (o && SUCCEEDED(o->QueryInterface(i, (void **)&t)) && t) { f(t); t->Release(); } }

const wchar_t *const CLASS = L"AntinodeWindow", *const GET = L"https://developer.microsoft.com/microsoft-edge/webview2/"; int boxes = 0;
struct WinPane : Pane {
  HWND box = nullptr, before = nullptr; int w, h; double zoom = 1; bool keys = false, com = false, resting = false; std::wstring page, sorry; std::function<void(const std::string &)> heard; std::function<void()> tick; ICoreWebView2Controller *frame_ = nullptr; ICoreWebView2 *web = nullptr;
  std::shared_ptr<WinPane *> live = std::make_shared<WinPane *>(this);      /* the web view answers later, by when this may be gone */

  static LRESULT CALLBACK proc(HWND b, UINT m, WPARAM a, LPARAM c) {
    auto *p = (WinPane *)GetWindowLongPtrW(b, GWLP_USERDATA); if (p) switch (m) {
      case WM_TIMER: { const HWND f = GetFocus(); if (f && f != b && !IsChild(b, f)) p->before = f; if (p->web) p->tick(); return 0; }
      case WM_SETFOCUS: if (!p->keys) p->rest(); return 0;
      case WM_LBUTTONUP: if (!p->sorry.empty()) ShellExecuteW(nullptr, L"open", GET, nullptr, nullptr, SW_SHOWNORMAL); return 0;
      case WM_PAINT: { PAINTSTRUCT s; const HDC d = BeginPaint(b, &s); if (!p->sorry.empty()) { RECT r{ 0, 0, p->w, p->h }; HFONT f = CreateFontW(-(int)std::lround(15 * p->zoom), 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Segoe UI"); const HGDIOBJ old = SelectObject(d, f); SetBkMode(d, TRANSPARENT); SetTextColor(d, RGB(235, 235, 232)); InflateRect(&r, -(int)(40 * p->zoom), -(int)(40 * p->zoom)); DrawTextW(d, p->sorry.c_str(), -1, &r, DT_WORDBREAK | DT_NOPREFIX); SelectObject(d, old); DeleteObject(f); } EndPaint(b, &s); return 0; }
    }
    return DefWindowProcW(b, m, a, c);
  }
  void say(const std::wstring &t) { sorry = t; InvalidateRect(box, nullptr, TRUE); }
  WinPane(HWND parent, int a, int b, const std::string &html, std::function<void(const std::string &)> x, std::function<void()> y) : w(a), h(b), page(wide(html)), heard(std::move(x)), tick(std::move(y)) {
    com = SUCCEEDED(CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED)); if (!boxes++) { WNDCLASSW k{}; k.lpfnWndProc = proc; k.hInstance = self(); k.hCursor = LoadCursorW(nullptr, (LPCWSTR)IDC_ARROW); k.hbrBackground = (HBRUSH)GetStockObject(BLACK_BRUSH); k.lpszClassName = CLASS; RegisterClassW(&k); }
    before = GetFocus(); box = CreateWindowExW(0, CLASS, L"Antinode", WS_CHILD | WS_VISIBLE | WS_CLIPCHILDREN | WS_CLIPSIBLINGS, 0, 0, w, h, parent, nullptr, self(), nullptr); if (!box) return; SetWindowLongPtrW(box, GWLP_USERDATA, (LONG_PTR)this); SetTimer(box, 1, 25, nullptr); start();
  }
  /* Where the web view keeps its things: one place for each host, as two hosts that treat big screens differently cannot share one. */
  static std::wstring folder(const wchar_t *data) { wchar_t exe[MAX_PATH * 2] = {}; GetModuleFileNameW(nullptr, exe, MAX_PATH * 2 - 1); std::wstring n(exe), at(data); n.erase(0, n.find_last_of(L"\\/") + 1); if (n.find_last_of(L'.') != std::wstring::npos) n.resize(n.find_last_of(L'.')); for (const std::wstring &d : { std::wstring(L"Antinode"), std::wstring(L"Window"), n.empty() ? std::wstring(L"Host") : n }) { at += L"\\" + d; CreateDirectoryW(at.c_str(), nullptr); } return at; }
  void start() {
    wchar_t at[MAX_PATH * 2] = {}, data[MAX_PATH] = {}; GetModuleFileNameW(self(), at, MAX_PATH * 2 - 1); std::wstring beside(at); beside.resize(beside.find_last_of(L"\\/") + 1); HMODULE m = LoadLibraryExW((beside + L"WebView2Loader.dll").c_str(), nullptr, LOAD_WITH_ALTERED_SEARCH_PATH);
    using Create = HRESULT(STDAPICALLTYPE *)(PCWSTR, PCWSTR, ICoreWebView2EnvironmentOptions *, ICoreWebView2CreateCoreWebView2EnvironmentCompletedHandler *); const auto create = m ? (Create)(void *)GetProcAddress(m, "CreateCoreWebView2EnvironmentWithOptions") : nullptr; if (!create) return say(L"Antinode still plays, but its window cannot open: the file WebView2Loader.dll is missing from the plugin's folder. Please install Antinode again.");
    HMODULE stay; GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_PIN, (LPCWSTR)&self, &stay);      /* an answer may still come after the host has let go of the plugin */
    const std::wstring keep = GetEnvironmentVariableW(L"LOCALAPPDATA", data, MAX_PATH) ? folder(data) : L""; const auto gone = live;
    auto *made = new Then<ICoreWebView2CreateCoreWebView2EnvironmentCompletedHandler, HRESULT, ICoreWebView2Environment *>(IID_ICoreWebView2CreateCoreWebView2EnvironmentCompletedHandler, [gone](HRESULT r, ICoreWebView2Environment *e) { WinPane *p = *gone; if (!p) return; if (FAILED(r) || !e) return p->failed(r); p->place(e); });
    const HRESULT r = create(nullptr, keep.empty() ? nullptr : keep.c_str(), nullptr, made); made->Release(); if (FAILED(r)) failed(r);
  }
  void failed(HRESULT r) { if (r == HRESULT_FROM_WIN32(ERROR_FILE_NOT_FOUND) || r == HRESULT_FROM_WIN32(ERROR_PATH_NOT_FOUND)) return say(L"Antinode still plays, but to show its window it needs Microsoft's WebView2 Runtime, which this computer does not have. It is free. Click here to get it, then open this window again."); wchar_t t[160]; swprintf(t, 160, L"Antinode still plays, but its window could not open (0x%08lX). Close it and open it again.", (unsigned long)r); say(t); }
  void place(ICoreWebView2Environment *e) {
    const auto gone = live; auto *made = new Then<ICoreWebView2CreateCoreWebView2ControllerCompletedHandler, HRESULT, ICoreWebView2Controller *>(IID_ICoreWebView2CreateCoreWebView2ControllerCompletedHandler, [gone](HRESULT r, ICoreWebView2Controller *c) { WinPane *p = *gone; if (!p) { if (c) c->Close(); return; } if (FAILED(r) || !c) return p->failed(r); p->fill(c); });
    const HRESULT r = e->CreateCoreWebView2Controller(box, made); made->Release(); if (FAILED(r)) failed(r);
  }
  void fill(ICoreWebView2Controller *c) {
    frame_ = c; c->AddRef(); if (FAILED(c->get_CoreWebView2(&web)) || !web) return failed(E_FAIL);
    ifKnown<ICoreWebView2Controller2>(c, IID_ICoreWebView2Controller2, [](auto *q) { q->put_DefaultBackgroundColor(COREWEBVIEW2_COLOR{ 0, 0, 0, 0 }); });      /* no white flash before the first picture */
    ifKnown<ICoreWebView2Controller3>(c, IID_ICoreWebView2Controller3, [](auto *q) { q->put_BoundsMode(COREWEBVIEW2_BOUNDS_MODE_USE_RAW_PIXELS); q->put_ShouldDetectMonitorScaleChanges(FALSE); });      /* the host says how big things are */
    ICoreWebView2Settings *s = nullptr; if (SUCCEEDED(web->get_Settings(&s)) && s) { s->put_AreDevToolsEnabled(FALSE); s->put_AreDefaultContextMenusEnabled(FALSE); s->put_IsStatusBarEnabled(FALSE); s->put_IsZoomControlEnabled(FALSE); s->put_IsBuiltInErrorPageEnabled(FALSE); ifKnown<ICoreWebView2Settings3>(s, IID_ICoreWebView2Settings3, [](auto *q) { q->put_AreBrowserAcceleratorKeysEnabled(FALSE); }); ifKnown<ICoreWebView2Settings5>(s, IID_ICoreWebView2Settings5, [](auto *q) { q->put_IsPinchZoomEnabled(FALSE); }); ifKnown<ICoreWebView2Settings6>(s, IID_ICoreWebView2Settings6, [](auto *q) { q->put_IsSwipeNavigationEnabled(FALSE); }); s->Release(); }
    const auto gone = live; EventRegistrationToken t;
    auto *mail = new Then<ICoreWebView2WebMessageReceivedEventHandler, ICoreWebView2 *, ICoreWebView2WebMessageReceivedEventArgs *>(IID_ICoreWebView2WebMessageReceivedEventHandler, [gone](ICoreWebView2 *, ICoreWebView2WebMessageReceivedEventArgs *q) { LPWSTR s = nullptr; if (FAILED(q->TryGetWebMessageAsString(&s)) || !s) return; const std::string m = narrow(s); CoTaskMemFree(s); if (WinPane *p = *gone) { if (m == "rest") p->rest(); else p->heard(m); } }); web->add_WebMessageReceived(mail, &t); mail->Release();
    auto *died = new Then<ICoreWebView2ProcessFailedEventHandler, ICoreWebView2 *, ICoreWebView2ProcessFailedEventArgs *>(IID_ICoreWebView2ProcessFailedEventHandler, [gone](ICoreWebView2 *, ICoreWebView2ProcessFailedEventArgs *q) { COREWEBVIEW2_PROCESS_FAILED_KIND k; WinPane *p = *gone; if (p && SUCCEEDED(q->get_ProcessFailedKind(&k)) && (k == COREWEBVIEW2_PROCESS_FAILED_KIND_BROWSER_PROCESS_EXITED || k == COREWEBVIEW2_PROCESS_FAILED_KIND_RENDER_PROCESS_EXITED)) { p->shut(); p->say(L"Antinode still plays, but its window stopped working. Close it and open it again."); } }); web->add_ProcessFailed(died, &t); died->Release();
    fit(); const HRESULT r = web->NavigateToString(page.c_str()); if (FAILED(r)) { shut(); return failed(r); } page.clear(); page.shrink_to_fit(); frame_->put_IsVisible(TRUE);
  }
  void fit() { if (!frame_) return; ifKnown<ICoreWebView2Controller3>(frame_, IID_ICoreWebView2Controller3, [this](auto *q) { q->put_RasterizationScale(zoom); }); frame_->put_Bounds(RECT{ 0, 0, w, h }); }
  void shut() { if (frame_) frame_->Close(); drop(web); drop(frame_); }
  ~WinPane() override { *live = nullptr; const bool mine = box && (GetFocus() == box || IsChild(box, GetFocus())); shut(); if (box) { KillTimer(box, 1); SetWindowLongPtrW(box, GWLP_USERDATA, 0); if (mine && IsWindow(before)) SetFocus(before); DestroyWindow(box); } if (!--boxes) UnregisterClassW(CLASS, self()); if (com) CoUninitialize(); }
  /* The keyboard goes back to whoever had it. */
  void rest() { if (keys || resting || !box) return; const HWND root = GetAncestor(box, GA_ROOT); if (GetForegroundWindow() != root) return; resting = true; SetFocus(IsWindow(before) && GetAncestor(before, GA_ROOT) == root ? before : GetParent(box)); resting = false; }      /* some hosts hand it straight back: once is enough */
  void run(const std::string &s) override { if (web) web->ExecuteScript(wide(s).c_str(), nullptr); }
  void size(int a, int b) override { w = a; h = b; if (box) SetWindowPos(box, nullptr, 0, 0, w, h, SWP_NOZORDER | SWP_NOACTIVATE | SWP_NOMOVE); fit(); }
  void scale(double z) override { zoom = z; fit(); }
  void typing(bool on) override { keys = on; const HWND f = GetFocus(); if (!on) rest(); else if (frame_ && box && !IsChild(box, f)) frame_->MoveFocus(COREWEBVIEW2_MOVE_FOCUS_REASON_PROGRAMMATIC); }      /* a click has already brought it here, and moving it again makes the page lose it for a moment */
  void *frame() override { return box; }
};
}
const char *Pane::kind() { return "HWND"; }
double Pane::scaleOf(void *parent) { using Ask = UINT(WINAPI *)(HWND); static const Ask ask = (Ask)(void *)GetProcAddress(GetModuleHandleW(L"user32.dll"), "GetDpiForWindow"); const UINT d = ask ? ask((HWND)parent) : 0; return d ? d / 96. : 1; }
std::unique_ptr<Pane> Pane::make(void *parent, int w, int h, std::function<std::string()> page, std::function<void(const std::string &)> heard, std::function<void()> tick) { auto p = std::make_unique<WinPane>((HWND)parent, w, h, page(), std::move(heard), std::move(tick)); if (!p->box) return nullptr; return p; }
