/* The VST3 side as an awkward host would use it, with a stand-in for the window: built with plugin/vst.cpp, on any computer. */
#include "../plugin/pane.h"
#include "../plugin/store.h"
#include "pluginterfaces/base/ibstream.h"
#include "pluginterfaces/gui/iplugview.h"
#include "pluginterfaces/gui/iplugviewcontentscalesupport.h"
#include "pluginterfaces/vst/ivstaudioprocessor.h"
#include "pluginterfaces/vst/ivstcomponent.h"
#include "pluginterfaces/vst/ivsteditcontroller.h"
#include "pluginterfaces/vst/ivstevents.h"
#include "pluginterfaces/vst/ivstparameterchanges.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <vector>
using namespace Steinberg; using namespace Steinberg::Vst; extern "C" IPluginFactory *PLUGIN_API GetPluginFactory();
static int bad = 0; static void check(bool ok, const char *what) { printf("%s %s\n", ok ? "ok " : "BAD", what); bad += !ok; }
#define NOTHING tresult PLUGIN_API queryInterface(const TUID, void **o) override { *o = nullptr; return kNoInterface; } uint32 PLUGIN_API addRef() override { return 1; } uint32 PLUGIN_API release() override { return 1; }
static int panes = 0;
struct Fake : Pane { Fake() { panes++; } ~Fake() override { panes--; } int w = 0; std::function<std::string()> page; std::function<void(const std::string &)> heard; std::function<void()> tick; std::vector<std::string> ran; void run(const std::string &s) override { ran.push_back(s); } void size(int a, int) override { w = a; } void typing(bool) override {} }; static Fake *last = nullptr;
const char *Pane::kind() { return "NSView"; }
std::unique_ptr<Pane> Pane::make(void *, int w, int, std::function<std::string()> page, std::function<void(const std::string &)> heard, std::function<void()> tick) { auto p = std::make_unique<Fake>(); p->w = w; p->page = page; p->heard = heard; p->tick = tick; last = p.get(); return p; }
/* The last piece is shorter than was asked for, and called a failure. */
struct Stream : IBStream { std::vector<char> b; size_t at = 0; NOTHING tresult PLUGIN_API read(void *to, int32 n, int32 *got) override { const int32 m = (int32)std::min<size_t>(n, b.size() - at); std::memcpy(to, b.data() + at, m); at += m; if (got) *got = m; return m < n ? kResultFalse : kResultOk; } tresult PLUGIN_API write(void *f, int32 n, int32 *g) override { b.insert(b.end(), (char *)f, (char *)f + n); if (g) *g = n; return kResultOk; } tresult PLUGIN_API seek(int64, int32, int64 *) override { return kResultFalse; } tresult PLUGIN_API tell(int64 *) override { return kResultFalse; } };
struct Handler : IComponentHandler, IComponentHandler2 { int restarts = 0, dirties = 0; tresult PLUGIN_API queryInterface(const TUID i, void **o) override { *o = nullptr; if (FUnknownPrivate::iidEqual(i, IComponentHandler2_iid)) *o = static_cast<IComponentHandler2 *>(this); return *o ? kResultOk : kNoInterface; } uint32 PLUGIN_API addRef() override { return 1; } uint32 PLUGIN_API release() override { return 1; }
  tresult PLUGIN_API beginEdit(ParamID) override { return kResultOk; } tresult PLUGIN_API performEdit(ParamID, ParamValue) override { return kResultOk; } tresult PLUGIN_API endEdit(ParamID) override { return kResultOk; } tresult PLUGIN_API restartComponent(int32) override { restarts++; return kResultOk; } tresult PLUGIN_API setDirty(TBool) override { dirties++; return kResultOk; } tresult PLUGIN_API requestOpenEditor(FIDString) override { return kResultOk; } tresult PLUGIN_API startGroupEdit() override { return kResultOk; } tresult PLUGIN_API finishGroupEdit() override { return kResultOk; } };
struct Notes : IEventList { std::vector<Event> l; NOTHING int32 PLUGIN_API getEventCount() override { return (int32)l.size(); } tresult PLUGIN_API getEvent(int32 i, Event &e) override { e = l[i]; return kResultOk; } tresult PLUGIN_API addEvent(Event &e) override { l.push_back(e); return kResultOk; } };
int main(int, char **argv) {
  antinode::Store::one().folder = std::string(argv[0]) + "-kits"; PClassInfo i; auto *f = GetPluginFactory(); f->getClassInfo(0, &i); IComponent *k = nullptr; f->createInstance(i.cid, IComponent_iid, (void **)&k); k->initialize(nullptr); IEditController *e = nullptr; k->queryInterface(IEditController_iid, (void **)&e); IAudioProcessor *a = nullptr; k->queryInterface(IAudioProcessor_iid, (void **)&a); Handler h; e->setComponentHandler(&h);
  Stream s; k->getState(&s); printf("    a song keeps %zu letters\n", s.b.size()); check(s.b.size() > 1000 && k->setState(&s) == kResultOk, "reads a song from a host that calls the last, shorter piece a failure");
  { bool no = true; for (double r : { 0., 8000., 11025., 15999. }) { ProcessSetup q{ kRealtime, kSample32, 512, r }; no &= a->setupProcessing(q) != kResultOk; } check(no, "rates too low for a cymbal are turned away"); } ProcessSetup p{ kRealtime, kSample32, 512, 48000 }; a->setupProcessing(p); check(a->getTailSamples() == 12 * 48000, "says how long it rings"); k->setActive(true); float l[512], r[512], *ch[2] = { l, r }; AudioBusBuffers b; b.channelBuffers32 = ch; ProcessData d; d.numOutputs = 1; d.outputs = &b; d.symbolicSampleSize = kSample32; const auto play = [&](int n, int channels, int note) { Notes q; if (note) { Event v{}; v.type = Event::kNoteOnEvent; v.noteOn.pitch = (int16)note; v.noteOn.velocity = .9f; q.l.push_back(v); } std::fill(l, l + 512, .5f); std::fill(r, r + 512, .5f); d.numSamples = n; b.numChannels = channels; b.silenceFlags = 0; d.inputEvents = &q; a->process(d); double top = 0; for (int c = 0; c < channels; c++) for (int j = 0; j < n; j++) top = std::max(top, (double)std::fabs(ch[c][j])); return top; };
  check(play(512, 1, 0) == 0 && b.silenceFlags == 1, "one channel, which it never agreed to, is left silent and not as it was"); check(play(512, 2, 0) == 0, "silent at first"); play(0, 2, 36); check(play(512, 2, 0) > .01, "a note in a block with no sound in it is played in the next");
  { const ParamID decay = 100 + 6 * 20 + 8; ParameterInfo q; std::string t; for (int32 n = 0; n < e->getParameterCount(); n++) if (e->getParameterInfo(n, q) == kResultOk && q.id == decay) for (int c = 0; q.title[c]; c++) t += (char)q.title[c]; const double was = e->getParamNormalized(decay); e->setParamNormalized(decay, 1); const uint32 longer = a->getTailSamples(); e->setParamNormalized(decay, was); check(t.find("decay") != std::string::npos && longer > 14 * 48000 && a->getTailSamples() < longer, "and that it rings longer with a longer decay"); }
  IPlugView *v = e->createView("editor"); v->attached(&d, "NSView"); last->heard("{}"); const int w0 = last->w; IPlugViewContentScaleSupport *z = nullptr; const bool offers = v->queryInterface(IPlugViewContentScaleSupport_iid, (void **)&z) == kResultOk;
#if defined(__APPLE__)
  check(!offers, "a Mac window is not scaled by the host");
#else
  check(offers && z->setContentScaleFactor(2) == kResultOk && last->w == 2 * w0, "a window is scaled when the host says so"); if (z) { z->setContentScaleFactor(1); z->release(); }
#endif
  /* automation of a hi-hat's openness: 4 Closed hat is pad 4 of the rock kit */
  int hat = 0; for (int n = 0; n < 12; n++) { ParameterInfo q; e->getParameterInfo(14 + n * 11, q); std::string t; for (int c = 0; q.title[c]; c++) t += (char)q.title[c]; if (t.find("Open hat") != std::string::npos) hat = (int)q.id + 3; } check(hat > 0, "finds the open hat"); h = Handler(); for (int n = 0; n <= 40; n++) { e->setParamNormalized(hat, .7 + n * .005); last->tick(); } check(std::fabs(e->getParamNormalized(hat) - .9) < 1e-6, "its openness is automated"); check(h.restarts == 0 && h.dirties == 0, "without the host being told that every name has changed"); e->setParamNormalized(hat, .3); last->tick(); check(h.restarts == 1 && h.dirties == 0, "until it is no longer an open hat");
  last->ran.clear(); const std::string again = last->page(); e->setParamNormalized(0, .2); last->tick(); check(again.size() > 100000 && last->ran.empty(), "a page put up again is told nothing until it speaks"); last->heard("{}"); e->setParamNormalized(0, .3); for (int n = 0; n < 200 && last->ran.empty(); n++) { last->tick(); struct timespec t { 0, 1000000 }; nanosleep(&t, nullptr); } check(!last->ran.empty(), "and then goes on");
  { IPlugView *v2 = e->createView("editor"); const auto speaks = [&] { last->ran.clear(); for (int n = 0; n < 200 && last->ran.empty(); n++) { e->setParamNormalized(0, .3 + .002 * (n % 9)); last->tick(); struct timespec t { 0, 1000000 }; nanosleep(&t, nullptr); } return !last->ran.empty(); }; const int before = panes; check(v2->attached(&d, "NSView") == kResultOk && panes == before, "a second window takes the place of the first"); last->page(); last->heard("{}"); check(speaks(), "and is told things"); v->removed(); v->release(); check(panes == before && speaks(), "also after the first has gone"); check(v2->removed() == kResultOk && panes == before - 1, "and goes in its turn"); check(v2->attached(&d, "NSView") == kResultOk && panes == before, "and can come back"); v2->removed(); v2->release(); }
  k->setActive(false); e->setComponentHandler(nullptr); k->terminate(); e->release(); a->release(); check(k->release() == 0, "and goes away"); printf(bad ? "%d BAD\n" : "all well\n", bad); return bad != 0;
}
