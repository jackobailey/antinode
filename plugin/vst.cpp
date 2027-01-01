/* Antinode as a VST3 instrument. Written straight on Steinberg's interfaces (pluginterfaces, MIT licence), without the rest of their kit, so that it builds anywhere and stays small.
   VST is a registered trademark of Steinberg Media Technologies GmbH. */
#include "desk.h"
#include "page.h"
#include "pane.h"
#include "pluginterfaces/base/ibstream.h"
#include "pluginterfaces/base/ipluginbase.h"
#include "pluginterfaces/gui/iplugview.h"
#include "pluginterfaces/gui/iplugviewcontentscalesupport.h"
#include "pluginterfaces/vst/ivstaudioprocessor.h"
#include "pluginterfaces/vst/ivstcomponent.h"
#include "pluginterfaces/vst/ivsteditcontroller.h"
#include "pluginterfaces/vst/ivstevents.h"
#include "pluginterfaces/vst/ivstparameterchanges.h"
#include "pluginterfaces/vst/ivstprocesscontext.h"
#include "pluginterfaces/vst/vstspeaker.h"
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>
#ifndef VERSION
#define VERSION "0.1.0"
#endif
using namespace Steinberg; using namespace Steinberg::Vst; using antinode::Desk;
static const TUID ANTINODE = INLINE_UID(0x5C2B7E11, 0x9A4D4F0E, 0x8E37A1D3, 0x60F4B29C);      /* never to change: songs find the plugin by it */
#define IS(name) (std::memcmp(iid, name##_iid, sizeof(TUID)) == 0)

/* ---------- Words ---------- */
static std::u16string wide(const std::string &s) { std::u16string o; for (size_t i = 0; i < s.size();) { const unsigned char c = s[i]; unsigned u = c; int n = 1; if (c >= 0xf0) { u = c & 7; n = 4; } else if (c >= 0xe0) { u = c & 15; n = 3; } else if (c >= 0xc0) { u = c & 31; n = 2; } for (int k = 1; k < n && i + k < s.size(); k++) u = u << 6 | (s[i + k] & 63); i += n; if (u >= 0x10000) { u -= 0x10000; o += (char16_t)(0xd800 + (u >> 10)); o += (char16_t)(0xdc00 + (u & 1023)); } else o += (char16_t)u; } return o; }
static std::string narrow(const TChar *s) { std::string o; for (int i = 0; s && s[i] && i < 256; i++) { unsigned u = (char16_t)s[i]; if (u < 0x80) o += (char)u; else if (u < 0x800) { o += (char)(0xc0 | u >> 6); o += (char)(0x80 | (u & 63)); } else { o += (char)(0xe0 | u >> 12); o += (char)(0x80 | ((u >> 6) & 63)); o += (char)(0x80 | (u & 63)); } } return o; }
static void put(const std::string &s, String128 to) { const std::u16string w = wide(s); const size_t n = std::min<size_t>(127, w.size()); for (size_t i = 0; i < n; i++) to[i] = (TChar)w[i]; to[n] = 0; }

/* ---------- The window ---------- */
#if defined(__APPLE__)
constexpr bool SCALED = false;                                        /* a Mac measures windows in points and sees to the dots itself. A host that says 2 here must not get a window twice the size */
#else
constexpr bool SCALED = true;
#endif
class View : public IPlugView, public IPlugViewContentScaleSupport {
  std::atomic<int> refs{ 1 }; Desk &desk; FUnknown *owner; IPlugFrame *frame = nullptr; std::unique_ptr<Pane> pane; int w = 964, h = 568; float scale = 1; bool shown = false, ready = false, told = false;
  void tick() { if (!ready) return; const std::string n = desk.news(); if (!n.empty() && pane) pane->run("window.antinode&&antinode.told(" + n + ")"); }
  void hear(const std::string &m) {
    if (!pane) return; ready = true; desk.hear(m); const auto q = desk.wish(); if (q.typing >= 0) pane->typing(q.typing != 0);
    if (q.resize) { const int a = (int)(q.w * scale + .5), b = (int)(q.h * scale + .5); if (a != w || b != h) { w = a; h = b; ViewRect r(0, 0, w, h); if (frame) frame->resizeView(this, &r); if (pane) pane->size(w, h); } }
  }
   void rescale(double f) { w = (int)(w / scale * f + .5); h = (int)(h / scale * f + .5); scale = (float)f; }
 public:
  View(Desk &d, FUnknown *o) : desk(d), owner(o) { owner->addRef(); double a, b; desk.windowSize(a, b); w = (int)a; h = (int)b; }
  virtual ~View() { close(); if (frame) frame->release(); owner->release(); }
  /* A second window on the same instrument takes over from the first, as a host may open a new one before it lets the old one go. The old one is empty from then on, and says nothing more. */
  void yield() { if (desk.window != this) return; desk.window = nullptr; pane.reset(); desk.windowGone(); }
  void close() { if (!shown) return; shown = false; yield(); }
  uint32 PLUGIN_API addRef() override { return (uint32)++refs; } uint32 PLUGIN_API release() override { const int n = --refs; if (!n) delete this; return (uint32)n; }
  tresult PLUGIN_API queryInterface(const TUID iid, void **o) override { *o = nullptr; if (IS(FUnknown) || IS(IPlugView)) *o = static_cast<IPlugView *>(this); else if (SCALED && IS(IPlugViewContentScaleSupport)) *o = static_cast<IPlugViewContentScaleSupport *>(this); if (!*o) return kNoInterface; addRef(); return kResultOk; }
  tresult PLUGIN_API isPlatformTypeSupported(FIDString t) override { return t && *Pane::kind() && !std::strcmp(t, Pane::kind()) ? kResultTrue : kResultFalse; }
  tresult PLUGIN_API attached(void *parent, FIDString t) override {
    if (!parent || shown || isPlatformTypeSupported(t) != kResultTrue) return kResultFalse; if (desk.window) static_cast<View *>(desk.window)->yield(); desk.window = this; shown = true; ready = false;      /* nothing is told to the page before it has spoken: it would be lost */
    const int a = w, b = h; if (!told) rescale(Pane::scaleOf(parent));      /* not every host says how big things are here */
    pane = Pane::make(parent, w, h, [this] { ready = false; return antinode::pageWith(desk.boot()); }, [this](const std::string &m) { hear(m); }, [this] { tick(); }); if (pane) { pane->scale(scale); if (frame && (a != w || b != h)) { ViewRect r(0, 0, w, h); frame->resizeView(this, &r); pane->size(w, h); } return kResultOk; } close(); return kResultFalse;
  }
  tresult PLUGIN_API removed() override { close(); return kResultOk; }
  tresult PLUGIN_API onWheel(float) override { return kResultFalse; } tresult PLUGIN_API onKeyDown(char16, int16, int16) override { return kResultFalse; } tresult PLUGIN_API onKeyUp(char16, int16, int16) override { return kResultFalse; } tresult PLUGIN_API onFocus(TBool) override { return kResultOk; }
  tresult PLUGIN_API getSize(ViewRect *r) override { if (!r) return kInvalidArgument; *r = ViewRect(0, 0, w, h); return kResultOk; }
  tresult PLUGIN_API onSize(ViewRect *r) override { if (!r) return kInvalidArgument; if (pane) pane->size(r->getWidth(), r->getHeight()); return kResultOk; }
  tresult PLUGIN_API setFrame(IPlugFrame *f) override { if (f) f->addRef(); if (frame) frame->release(); frame = f; return kResultOk; }
  tresult PLUGIN_API canResize() override { return kResultFalse; }      /* it is resized from its own corner, which asks the host */
  tresult PLUGIN_API checkSizeConstraint(ViewRect *r) override { if (!r) return kInvalidArgument; r->right = r->left + w; r->bottom = r->top + h; return kResultOk; }
  tresult PLUGIN_API setContentScaleFactor(ScaleFactor f) override { if (!SCALED) return kResultFalse; if (!(f > 0)) return kInvalidArgument; told = true; if (f == scale) return kResultOk; rescale(f); if (pane) { pane->scale(f); ViewRect r(0, 0, w, h); if (frame) frame->resizeView(this, &r); pane->size(w, h); } return kResultOk; }
};

/* ---------- The instrument ----------
   One object is both halves that VST knows, the sound and the settings, since both are the same kit. */
class Antinode : public IComponent, public IAudioProcessor, public IProcessContextRequirements, public Desk::Host {
  std::atomic<int> refs{ 1 }; Desk desk; IComponentHandler *handler = nullptr; IComponentHandler2 *handler2 = nullptr; double rate = 48000; bool on = false; std::atomic<bool> telling{ false }; std::atomic<unsigned> open{ 0 }; antinode::Score score;      /* open: which of the other outputs the host has switched on */
  static constexpr int32 BUSES = 1 + antinode::OUTS;
  /* VST has no way to hand a plugin what a drum kit says of its pedal and its hits, except as knobs. So those are knobs too, after all the others, and not for automation: IMidiMapping tells the host which controller goes to which. They could be marked as hidden, but Steinberg says of such a knob that nothing outside may turn it, and a host that takes that at its word would keep the pedal to itself. said: the last value of each, for a host that asks. */
  static constexpr int EXTRA = (int)(sizeof antinode::CONTROLS / sizeof *antinode::CONTROLS); std::atomic<float> said[EXTRA] = {};
  static int extra(ParamID k) { for (int i = 0; i < EXTRA; i++) if ((int)k == antinode::CONTROL + antinode::CONTROLS[i]) return i; return -1; }
  static bool midiKnob(ParamID k) { const int c = (int)k - antinode::CONTROL; return c >= 0 && c <= antinode::MIDI_BEND; }
  struct Settings : IEditController, IMidiMapping { Antinode &p; explicit Settings(Antinode &q) : p(q) {}
    virtual ~Settings() {}
    tresult PLUGIN_API queryInterface(const TUID iid, void **o) override { return p.queryInterface(iid, o); } uint32 PLUGIN_API addRef() override { return p.addRef(); } uint32 PLUGIN_API release() override { return p.release(); }
    tresult PLUGIN_API initialize(FUnknown *) override { return kResultOk; } tresult PLUGIN_API terminate() override { return kResultOk; }
    tresult PLUGIN_API setComponentState(IBStream *) override { return kResultOk; } tresult PLUGIN_API setState(IBStream *) override { return kResultOk; } tresult PLUGIN_API getState(IBStream *) override { return kResultOk; }      /* it is all in the other half's */
    tresult PLUGIN_API getMidiControllerAssignment(int32 bus, int16, CtrlNumber c, ParamID &k) override { if (bus) return kResultFalse; if (c >= 0 && c <= antinode::MIDI_BEND) { k = (ParamID)(antinode::CONTROL + c); return kResultTrue; } return kResultFalse; }
    int32 PLUGIN_API getParameterCount() override { return antinode::KNOBS + antinode::MACROS + EXTRA; }
    tresult PLUGIN_API getParameterInfo(int32 i, ParameterInfo &q) override {
      if (i >= antinode::KNOBS + antinode::MACROS && i < antinode::KNOBS + antinode::MACROS + EXTRA) { static const char *const names[] = { "Hi-hat pedal", "Snare hit place", "Ride hit place", "Tom hit place" }; static_assert(sizeof names / sizeof *names == EXTRA, "a name for each"); i -= antinode::KNOBS + antinode::MACROS; q = {}; q.id = (ParamID)(antinode::CONTROL + antinode::CONTROLS[i]); put(names[i], q.title); put(names[i], q.shortTitle); return kResultOk; }
      if (i >= antinode::KNOBS && i < antinode::KNOBS + antinode::MACROS) { const int k = antinode::macroKnob(i - antinode::KNOBS); q = {}; q.id = (ParamID)k; const std::string name = p.desk.title(k); put(name, q.title); put(name, q.shortTitle); q.defaultNormalizedValue = 0; q.unitId = 0; q.flags = ParameterInfo::kCanAutomate; return kResultOk; }
      if (i < 0 || i >= antinode::KNOBS) return kInvalidArgument; static Desk fresh; const int k = Desk::knobAt(i); q = {}; q.id = (ParamID)k; const std::string name = p.desk.title(k); put(name, q.title); put(name, q.shortTitle); q.stepCount = k == antinode::KIT_CHOICE ? (int32)antinode::presets().size() - 1 : antinode::isPad(k, antinode::MUTE) ? 1 : 0; q.defaultNormalizedValue = fresh.turned(k); q.unitId = 0; q.flags = ParameterInfo::kCanAutomate | (k == antinode::KIT_CHOICE ? ParameterInfo::kIsList : 0); return kResultOk;
    }
    tresult PLUGIN_API getParamStringByValue(ParamID k, ParamValue x, String128 s) override { if (extra(k) >= 0 || midiKnob(k)) { put(std::to_string((int)std::lround(std::min(1., std::max(0., x)) * 127)), s); return kResultOk; } if (Desk::indexOf((int)k) < 0 && !antinode::isMacro((int)k)) return kResultFalse; put(p.desk.text((int)k, x), s); return kResultOk; }
    tresult PLUGIN_API getParamValueByString(ParamID k, TChar *s, ParamValue &x) override { if (extra(k) >= 0 || midiKnob(k)) { const std::string t = narrow(s); char *end = nullptr; const long v = std::strtol(t.c_str(), &end, 10); if (end == t.c_str()) return kResultFalse; x = std::min(127l, std::max(0l, v)) / 127.; return kResultOk; } return (Desk::indexOf((int)k) >= 0 || antinode::isMacro((int)k)) && p.desk.read((int)k, narrow(s), x) ? kResultOk : kResultFalse; }
    static double steps(ParamID k) { return (int)k == antinode::KIT_CHOICE ? (double)antinode::presets().size() - 1 : 1; }
    ParamValue PLUGIN_API normalizedParamToPlain(ParamID k, ParamValue x) override { return x * steps(k); } ParamValue PLUGIN_API plainParamToNormalized(ParamID k, ParamValue v) override { return v / steps(k); }
    ParamValue PLUGIN_API getParamNormalized(ParamID k) override { if (midiKnob(k)) return p.desk.midiHeard((int)k - antinode::CONTROL); return Desk::indexOf((int)k) < 0 && !antinode::isMacro((int)k) ? 0 : p.desk.turned((int)k); }
    tresult PLUGIN_API setParamNormalized(ParamID k, ParamValue x) override { x = std::min(1., std::max(0., x)); if (const int i = extra(k); i >= 0) { p.said[i] = (float)x; p.desk.midi((int)k - antinode::CONTROL, x); return kResultOk; } if (midiKnob(k)) { p.desk.midi((int)k - antinode::CONTROL, x); return kResultOk; } if (Desk::indexOf((int)k) < 0 && !antinode::isMacro((int)k)) return kResultFalse; p.desk.turnFromHost((int)k, x); return kResultOk; }
    tresult PLUGIN_API setComponentHandler(IComponentHandler *h) override { if (h == p.handler) return kResultOk; if (h) h->addRef(); if (p.handler) p.handler->release(); if (p.handler2) p.handler2->release(); p.handler = h; p.handler2 = nullptr; if (h) h->queryInterface(IComponentHandler2_iid, (void **)&p.handler2); return kResultOk; }
    IPlugView *PLUGIN_API createView(FIDString name) override { return name && !std::strcmp(name, ViewType::kEditor) && *Pane::kind() ? new View(p.desk, static_cast<IComponent *>(&p)) : nullptr; }
  } settings{ *this };
 public:
  Antinode() { desk.host = this; }
  virtual ~Antinode() { settings.setComponentHandler(nullptr); desk.host = nullptr; }
  uint32 PLUGIN_API addRef() override { return (uint32)++refs; } uint32 PLUGIN_API release() override { const int n = --refs; if (!n) delete this; return (uint32)n; }
  tresult PLUGIN_API queryInterface(const TUID iid, void **o) override {
    if (!o) return kInvalidArgument; *o = nullptr; if (IS(FUnknown) || IS(IPluginBase) || IS(IComponent)) *o = static_cast<IComponent *>(this); else if (IS(IAudioProcessor)) *o = static_cast<IAudioProcessor *>(this); else if (IS(IProcessContextRequirements)) *o = static_cast<IProcessContextRequirements *>(this); else if (IS(IEditController)) *o = static_cast<IEditController *>(&settings); else if (IS(IMidiMapping)) *o = static_cast<IMidiMapping *>(&settings); if (!*o) return kNoInterface; addRef(); return kResultOk;
  }
  /* what the desk tells the host */
  void begin(int k) override { if (handler) handler->beginEdit((ParamID)k); } void perform(int k, double x) override { if (handler) handler->performEdit((ParamID)k, x); } void end(int k) override { if (handler) handler->endEdit((ParamID)k); }
  void renamed() override { if (!handler || telling.exchange(true)) return; handler->restartComponent(kParamTitlesChanged | kParamValuesChanged); telling = false; } void dirty() override { if (handler2) handler2->setDirty(true); } void midiMapped() override { if (handler) handler->restartComponent(kMidiCCAssignmentChanged); }

  tresult PLUGIN_API initialize(FUnknown *) override { return kResultOk; } tresult PLUGIN_API terminate() override { desk.deactivate(); on = false; settings.setComponentHandler(nullptr); return kResultOk; }
  tresult PLUGIN_API getControllerClassId(TUID) override { return kResultFalse; } tresult PLUGIN_API setIoMode(IoMode) override { return kNotImplemented; } tresult PLUGIN_API getRoutingInfo(RoutingInfo &, RoutingInfo &) override { return kNotImplemented; }
  int32 PLUGIN_API getBusCount(MediaType t, BusDirection d) override { return t == kAudio && d == kOutput ? BUSES : t == kEvent && d == kInput ? 1 : 0; }
  tresult PLUGIN_API getBusInfo(MediaType t, BusDirection d, int32 i, BusInfo &b) override { if (i < 0 || i >= getBusCount(t, d)) return kInvalidArgument; b.mediaType = t; b.direction = d; b.busType = i ? kAux : kMain; b.flags = i ? 0 : BusInfo::kDefaultActive; b.channelCount = t == kAudio ? 2 : 16; put(t != kAudio ? "Notes in" : i ? antinode::OUT_NAMES[i - 1] : "Stereo out", b.name); return kResultOk; }
  tresult PLUGIN_API activateBus(MediaType t, BusDirection d, int32 i, TBool s) override { if (i < 0 || i >= getBusCount(t, d)) return kInvalidArgument; if (i && s) open |= 1u << (i - 1); else if (i) open &= ~(1u << (i - 1)); return kResultOk; }
  tresult PLUGIN_API setActive(TBool s) override { if (!!s == on) return kResultOk; on = !!s; if (on) desk.activate(rate); else desk.deactivate(); return kResultOk; }
  tresult PLUGIN_API setState(IBStream *s) override { if (!s) return kInvalidArgument; std::string t; char b[4096]; for (bool more = true; more && t.size() < (16u << 20);) { int32 n = 0; more = s->read(b, sizeof b, &n) == kResultOk && n > 0; if (n > 0) t.append(b, (size_t)std::min<int32>(n, sizeof b)); }      /* some hosts call the last piece, shorter than was asked for, a failure */
    if (!desk.load(t)) return kResultFalse; if (handler && !telling.exchange(true)) { handler->restartComponent(kParamTitlesChanged | kParamValuesChanged); telling = false; } return kResultOk; }
  tresult PLUGIN_API getState(IBStream *s) override { if (!s) return kInvalidArgument; std::string t = desk.save(); int32 n = 0; return s->write(&t[0], (int32)t.size(), &n) == kResultOk && n == (int32)t.size() ? kResultOk : kResultFalse; }

  tresult PLUGIN_API setBusArrangements(SpeakerArrangement *, int32 in, SpeakerArrangement *o, int32 out) override { if (in || out < 1 || out > BUSES || !o) return kResultFalse; for (int32 i = 0; i < out; i++) if (o[i] != SpeakerArr::kStereo) return kResultFalse; return kResultTrue; }
  tresult PLUGIN_API getBusArrangement(BusDirection d, int32 i, SpeakerArrangement &a) override { if (d != kOutput || i < 0 || i >= BUSES) return kInvalidArgument; a = SpeakerArr::kStereo; return kResultOk; }
  tresult PLUGIN_API canProcessSampleSize(int32 s) override { return s == kSample32 ? kResultTrue : kResultFalse; }
  uint32 PLUGIN_API getLatencySamples() override { return (uint32)Desk::lateAt(rate); } uint32 PLUGIN_API getTailSamples() override { return (uint32)(desk.tail() * rate); } uint32 PLUGIN_API getProcessContextRequirements() override { return kNeedTempo | kNeedProjectTimeMusic | kNeedTransportState; }
  tresult PLUGIN_API setupProcessing(ProcessSetup &s) override { if (s.symbolicSampleSize != kSample32 || !(s.sampleRate >= 16000 && s.sampleRate <= 768000)) return kResultFalse; rate = s.sampleRate; desk.offline(s.processMode == kOffline); return kResultOk; }
  tresult PLUGIN_API setProcessing(TBool s) override { if (!s) desk.silence(); return kResultOk; }
  tresult PLUGIN_API process(ProcessData &d) override {
    score.clear(); if (d.inputEvents) for (int32 i = 0, n = d.inputEvents->getEventCount(); i < n; i++) { Event e; if (d.inputEvents->getEvent(i, e) != kResultOk) continue; if (e.type == Event::kNoteOnEvent) score.note(std::max(0, e.sampleOffset), e.noteOn.pitch, e.noteOn.velocity); else if (e.type == Event::kNoteOffEvent) score.note(std::max(0, e.sampleOffset), e.noteOff.pitch, 0); else if (e.type == Event::kPolyPressureEvent) score.note(std::max(0, e.sampleOffset), e.polyPressure.pitch, e.polyPressure.pressure, antinode::GRAB); else if (e.type == Event::kLegacyMIDICCOutEvent) { const int c = e.midiCCOut.controlNumber; if (c >= 0 && c <= antinode::MIDI_BEND) { const double x = std::min(127, std::max(0, (int)e.midiCCOut.value)) / 127.; desk.midi(c, x); score.place(std::max(0, e.sampleOffset), antinode::CONTROL + c, x); } } }
    /* Where a note lands is changed at the sample the host says, and the pedal moves then. Every other knob takes the last value of the block. A value holds until the next: a host that draws a step sends it, or so it should, as two points side by side, and one that does not is still understood. */
    if (d.inputParameterChanges) for (int32 i = 0, n = d.inputParameterChanges->getParameterCount(); i < n; i++) if (IParamValueQueue *q = d.inputParameterChanges->getParameterData(i)) {
      const int k = (int)q->getParameterId(), more = extra((ParamID)k); const bool midi = midiKnob((ParamID)k), exact = more >= 0 || midi || antinode::isSpot(k); const int32 c = q->getPointCount(); for (int32 j = exact ? 0 : std::max(0, c - 1); j < c; j++) { int32 at; ParamValue x; if (q->getPoint(j, at, x) != kResultTrue) continue; x = std::min(1., std::max(0., x)); if (more >= 0) said[more] = (float)x; if (midi) desk.midi(k - antinode::CONTROL, x); if (midi && more < 0) continue; if (!exact || !score.place(std::max(0, at), k, x)) desk.turn(k, x); }
    }
    const auto unheard = [&] { for (int i = 0; i < score.size(); i++) if (score.all()[i].knob >= antinode::CONTROL) desk.midi(score.all()[i].knob - antinode::CONTROL, score.all()[i].velocity); else if (score.all()[i].knob >= 0) desk.turn(score.all()[i].knob, score.all()[i].velocity); return kResultOk; };      /* nothing will be played, but what was turned stays turned */
    if (d.numSamples <= 0) { float none[1]; if (score.size()) desk.play(none, none, 0, score.all(), score.size()); return kResultOk; } if (d.numOutputs < 1 || !d.outputs || d.symbolicSampleSize != kSample32) return unheard();
    /* An output counts as listened to if the host has switched it on and gives it two channels. Whatever else it hands over is filled with silence, which is better than whatever was there. */
    const auto whole = [](const AudioBusBuffers &o) { return o.channelBuffers32 && o.numChannels >= 2 && o.channelBuffers32[0] && o.channelBuffers32[1]; }; const auto hush = [&](AudioBusBuffers &o, int32 from) { if (o.channelBuffers32) for (int32 c = from; c < o.numChannels; c++) if (o.channelBuffers32[c]) { std::memset(o.channelBuffers32[c], 0, d.numSamples * sizeof(float)); o.silenceFlags |= 1ull << c; } };
    antinode::Outs outs; const unsigned on = open; const int32 last = std::min(d.numOutputs, BUSES); for (int32 i = 1; i < d.numOutputs; i++) { AudioBusBuffers &o = d.outputs[i]; if (i < last && on >> (i - 1) & 1 && whole(o)) { outs.asked |= 1u << (i - 1); outs.to[i - 1][0] = o.channelBuffers32[0]; outs.to[i - 1][1] = o.channelBuffers32[1]; hush(o, 2); } else hush(o, 0); }
    AudioBusBuffers &o = d.outputs[0]; const bool heard = whole(o); if (!heard) hush(o, 0); float *l = heard ? o.channelBuffers32[0] : nullptr, *r = heard ? o.channelBuffers32[1] : nullptr; if (!heard && !outs.asked) return unheard();
    if (d.processContext) { const auto &c = *d.processContext; desk.clock((c.state & ProcessContext::kTempoValid) ? c.tempo : 120, (c.state & ProcessContext::kProjectTimeMusicValid) ? c.projectTimeMusic : -1, (c.state & ProcessContext::kPlaying) != 0); }
    const bool loud = desk.play(l, r, d.numSamples, score.all(), score.size(), &outs); if (heard) { o.silenceFlags = loud ? 0 : 3; hush(o, 2); } for (int32 i = 1; i < last; i++) if (outs.asked >> (i - 1) & 1) d.outputs[i].silenceFlags = (d.outputs[i].silenceFlags & ~3ull) | (outs.loud >> (i - 1) & 1 ? 0 : 3); return kResultOk;
  }
};

/* ---------- What a host finds in the file ---------- */
class Factory : public IPluginFactory3 {
 public:
  virtual ~Factory() {}
  uint32 PLUGIN_API addRef() override { return 1; } uint32 PLUGIN_API release() override { return 1; }
  tresult PLUGIN_API queryInterface(const TUID iid, void **o) override { *o = IS(FUnknown) || IS(IPluginFactory) || IS(IPluginFactory2) || IS(IPluginFactory3) ? static_cast<IPluginFactory3 *>(this) : nullptr; return *o ? kResultOk : kNoInterface; }
  tresult PLUGIN_API getFactoryInfo(PFactoryInfo *i) override { if (!i) return kInvalidArgument; *i = PFactoryInfo("Antinode", "", "", PFactoryInfo::kUnicode); return kResultOk; }
  int32 PLUGIN_API countClasses() override { return 1; }
  tresult PLUGIN_API getClassInfo(int32 n, PClassInfo *i) override { if (n || !i) return kInvalidArgument; *i = PClassInfo(ANTINODE, PClassInfo::kManyInstances, kVstAudioEffectClass, "Antinode"); return kResultOk; }
  tresult PLUGIN_API getClassInfo2(int32 n, PClassInfo2 *i) override { if (n || !i) return kInvalidArgument; *i = PClassInfo2(ANTINODE, PClassInfo::kManyInstances, kVstAudioEffectClass, "Antinode", 0, "Instrument|Drum", "Antinode", VERSION, kVstVersionString); return kResultOk; }
  tresult PLUGIN_API getClassInfoUnicode(int32 n, PClassInfoW *i) override { PClassInfo2 q; if (getClassInfo2(n, &q) != kResultOk || !i) return kInvalidArgument; i->fromAscii(q); return kResultOk; }
  tresult PLUGIN_API setHostContext(FUnknown *) override { return kResultOk; }
  tresult PLUGIN_API createInstance(FIDString cid, FIDString want, void **o) override { *o = nullptr; if (!cid || !want || std::memcmp(cid, ANTINODE, sizeof(TUID))) return kNoInterface; try { auto *p = new Antinode; TUID iid; std::memcpy(iid, want, sizeof iid); const tresult r = p->queryInterface(iid, o); p->release(); return r; } catch (...) { return kOutOfMemory; } }
};
#if defined(_WIN32)
#define OUTSIDE extern "C" __declspec(dllexport)
OUTSIDE bool InitDll() { return true; } OUTSIDE bool ExitDll() { return true; }
#else
#define OUTSIDE extern "C" __attribute__((visibility("default")))
#if defined(__APPLE__)
OUTSIDE bool bundleEntry(void *) { return true; } OUTSIDE bool bundleExit() { return true; }
#else
OUTSIDE bool ModuleEntry(void *) { return true; } OUTSIDE bool ModuleExit() { return true; }
#endif
#endif
OUTSIDE IPluginFactory *PLUGIN_API GetPluginFactory() { static Factory one; return &one; }
